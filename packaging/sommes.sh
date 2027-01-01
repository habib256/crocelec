#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Avant publication : dist/ contient chaque paquet de cette version et rien
# d'autre, puis écrit dist/SHA256SUMS.txt. Un nouveau paquet s'ajoute à la liste.
#   packaging/sommes.sh [dossier]     dist/ à défaut
set -euo pipefail
version=$("$(dirname "$0")/version.sh")
[[ $# -gt 0 ]] || cd "$(dirname "$0")/.."
cd "${1:-dist}"

attendus=(
    macos-universal.dmg
    windows-x86_64.zip windows-aarch64.zip
    linux-x86_64.AppImage linux-x86_64.deb linux-x86_64.tar.gz
    raspberry-aarch64.AppImage raspberry-aarch64.deb raspberry-aarch64.tar.gz
    android-universal.apk
    web-wasm.zip
)
attendus=("${attendus[@]/#/crocelec-$version-}")

rm -f SHA256SUMS.txt
for f in "${attendus[@]}"; do
    [[ -s "$f" ]] || { echo "Paquet absent ou vide : $f" >&2; exit 1; }
done
presents=(*)
[[ ${#presents[@]} -eq ${#attendus[@]} ]] || { echo "Fichiers inattendus dans $PWD :" >&2; printf '  %s\n' "${presents[@]}" >&2; exit 1; }

if command -v sha256sum > /dev/null; then sommer=(sha256sum); else sommer=(shasum -a 256); fi
"${sommer[@]}" "${attendus[@]}" > SHA256SUMS.txt
cat SHA256SUMS.txt
