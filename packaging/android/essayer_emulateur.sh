#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Pour la CI (Linux x86_64) : lance un émulateur Android, puis essayer.sh.
#   packaging/android/essayer_emulateur.sh [fichier.apk]
# NIVEAU choisit la version d'Android (34 par défaut, soit Android 14).
set -euo pipefail
cd "$(dirname "$0")/../.."
image="system-images;android-${NIVEAU:-34};default;x86_64"
packaging/android/preparer_sdk.sh emulator "$image"

export ANDROID_AVD_HOME="$PWD/build-android/avd" ANDROID_SERIAL=emulator-5580
mkdir -p "$ANDROID_AVD_HOME"
"$ANDROID_HOME/cmdline-tools/latest/bin/avdmanager" create avd --force --name essai --package "$image" --device pixel_tablet <<< no
"$ANDROID_HOME/emulator/emulator" -avd essai -port 5580 -cores 2 -memory 3072 -no-window -no-audio -no-boot-anim \
    -no-snapshot -no-metrics -gpu swiftshader_indirect > build-android/emulateur.log 2>&1 &
emulateur=$!
trap 'kill $emulateur 2>/dev/null || true' EXIT

adb="$ANDROID_HOME/platform-tools/adb"
pret=
for _ in $(seq 1 150); do
    kill -0 $emulateur 2>/dev/null || break
    pret=$("$adb" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r' || true)
    [[ "$pret" == 1 ]] && break
    sleep 2
done
[[ "$pret" == 1 ]] || { echo "L'émulateur n'a pas démarré :" >&2; tail -50 build-android/emulateur.log >&2; exit 1; }
packaging/android/essayer.sh "$@"
