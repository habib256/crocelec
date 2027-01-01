#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# CrocElec — application Android (APK universel : arm64-v8a, armeabi-v7a, x86_64).
#   packaging/android/construire.sh    construit dist/crocelec-<version>-android-universal.apk
#
# Il faut un JDK 17 ou plus récent, le SDK Android (ANDROID_HOME) et Dear ImGui
# (./setup_imgui.sh --sources-seules). Gradle se télécharge tout seul, à la
# version et à l'empreinte de android/gradle/wrapper/gradle-wrapper.properties.
#
# Signature de publication, facultative :
#   CROCELEC_ANDROID_COFFRE_BASE64   le fichier .jks ou .p12, en base64
#   CROCELEC_ANDROID_COFFRE          ou son chemin
#   CROCELEC_ANDROID_COFFRE_MDP      mot de passe du fichier
#   CROCELEC_ANDROID_CLE             nom de la clé
#   CROCELEC_ANDROID_CLE_MDP         mot de passe de la clé, s'il est différent
# Sinon, l'APK porte la clé de débogage de la machine.
set -euo pipefail
cd "$(dirname "$0")/../.."
version=$(packaging/version.sh)

[[ -f imgui/imgui.cpp ]] || { echo "Dear ImGui absent : lance ./setup_imgui.sh --sources-seules d'abord." >&2; exit 1; }
if [[ -z "${ANDROID_HOME:-}" ]]; then
    for d in "${ANDROID_SDK_ROOT:-}" "$HOME/Library/Android/sdk" "$HOME/Android/Sdk"; do
        [[ -n "$d" && -d "$d" ]] && { export ANDROID_HOME="$d"; break; }
    done
fi
[[ -d "${ANDROID_HOME:-}" ]] || { echo "SDK Android introuvable : renseigne ANDROID_HOME." >&2; exit 1; }

if [[ -n "${CROCELEC_ANDROID_COFFRE_BASE64:-}" ]]; then
    dossier=$(mktemp -d)
    trap 'rm -rf "$dossier"' EXIT
    (umask 077; printf '%s' "$CROCELEC_ANDROID_COFFRE_BASE64" | openssl base64 -d -A > "$dossier/coffre")
    export CROCELEC_ANDROID_COFFRE="$dossier/coffre"
fi
if [[ -n "${CROCELEC_ANDROID_COFFRE:-}" ]]; then
    [[ -s "$CROCELEC_ANDROID_COFFRE" ]] || { echo "Clé de publication illisible." >&2; exit 1; }
    echo "Signature : clé de publication"
else
    unset CROCELEC_ANDROID_COFFRE
    echo "Signature : clé de débogage (ne met pas à jour un APK construit ailleurs)"
fi

mkdir -p build-android dist
android/gradlew --project-dir android --project-cache-dir "$PWD/build-android/gradle" --no-daemon --console=plain :app:assembleRelease

apk="dist/crocelec-$version-android-universal.apk"
cp build-android/app/outputs/apk/release/app-release.apk "$apk"

# ─── Contrôles sur le fichier livré ───────────────────────────────────────
outils="$ANDROID_HOME/build-tools/$(sed -n "s/^ *buildToolsVersion = '\(.*\)'.*/\1/p" android/app/build.gradle)"
"$outils/apksigner" verify --verbose --print-certs "$apk" | grep -E '^Verified using|certificate DN|SHA-256 digest'
"$outils/zipalign" -c -P 16 4 "$apk" || { echo "APK mal aligné" >&2; exit 1; }
infos=$("$outils/aapt2" dump badging "$apk")
grep -q "versionName='$version'" <<< "$infos" || { echo "Version inattendue dans l'APK" >&2; exit 1; }
contenu=$(unzip -l "$apk")
for f in lib/arm64-v8a/libcrocelec.so lib/armeabi-v7a/libcrocelec.so lib/x86_64/libcrocelec.so assets/licences.txt; do
    grep -q "$f" <<< "$contenu" || { echo "Absent de l'APK : $f" >&2; exit 1; }
done
echo "Application Android prête : $apk ($(du -h "$apk" | cut -f1 | tr -d ' '))"
