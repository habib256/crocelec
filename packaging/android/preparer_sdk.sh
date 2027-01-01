#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Installe dans ANDROID_HOME ce que demande android/app/build.gradle (pour la CI :
# les versions de la machine changent sans prévenir, pas celles-ci).
set -euo pipefail
cd "$(dirname "$0")/../.."
[[ -d "${ANDROID_HOME:-}" ]] || { echo "ANDROID_HOME absent" >&2; exit 1; }

lire() { sed -n "s/^ *$1 = '\{0,1\}\([0-9.]*\)'\{0,1\}.*/\1/p" android/app/build.gradle; }
paquets=("platforms;android-$(lire compileSdk)" "build-tools;$(lire buildToolsVersion)"
         "ndk;$(lire ndkVersion)" "cmake;$(lire version)" platform-tools "$@")
echo "Paquets : ${paquets[*]}"
sdk="$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager"
"$sdk" --licenses < <(yes) > /dev/null
"$sdk" --install "${paquets[@]}" > /dev/null
