#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Installe l'APK sur l'appareil ou l'émulateur branché et vérifie qu'il démarre.
#   packaging/android/essayer.sh [fichier.apk]
# L'option « --essai » du programme dessine 20 images, écrit la version
# d'OpenGL ES au journal d'Android, puis s'arrête. Plusieurs appareils
# branchés : choisir par ANDROID_SERIAL.
set -euo pipefail
cd "$(dirname "$0")/../.."
apk="${1:-dist/crocelec-$(packaging/version.sh)-android-universal.apk}"
adb="${ANDROID_HOME:-$HOME/Library/Android/sdk}/platform-tools/adb"
appli=io.github.habib256.crocelec

"$adb" install -r "$apk"
"$adb" shell input keyevent KEYCODE_WAKEUP
"$adb" shell wm dismiss-keyguard
"$adb" shell am force-stop $appli
"$adb" logcat -c
"$adb" shell am start -W -n $appli/.Activite --ez essai true
for _ in $(seq 1 90); do
    journal=$("$adb" logcat -d -s CrocElec:I | tr -d '\r')
    if grep -q "fin de l'essai" <<< "$journal"; then
        grep "CrocElec" <<< "$journal"
        grep -q "essai réussi" <<< "$journal" && exit 0
        exit 1
    fi
    sleep 1
done
echo "CrocElec n'a pas terminé son essai :" >&2
"$adb" logcat -d -t 200 >&2
exit 1
