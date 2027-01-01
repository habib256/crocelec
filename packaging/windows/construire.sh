#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Archive ZIP de CrocElec pour Windows : un seul .exe, sans DLL à côté.
# À lancer dans Git Bash, avec Visual Studio (C++) et CMake.
#   packaging/windows/construire.sh             x86_64
#   packaging/windows/construire.sh aarch64     Windows sur ARM
#   ... --sans-tests                            si cette machine ne peut pas exécuter le résultat
# Construction croisée par mingw-w64 (contrôle depuis un Mac ou Linux) :
#   CMAKE_TOOLCHAIN_FILE=mingw.cmake LDFLAGS=-static packaging/windows/construire.sh --sans-tests
set -euo pipefail
cd "$(dirname "$0")/../.."

arch=x86_64
tests=oui
for a in "$@"; do
    case "$a" in
        x86_64|aarch64) arch=$a ;;
        --sans-tests)   tests=non ;;
        *) echo "Argument inconnu : $a" >&2; exit 1 ;;
    esac
done

version=$(packaging/version.sh)
nom="crocelec-$version-windows-$arch"
construction="build-windows-$arch"
options=(-DCMAKE_BUILD_TYPE=Release)
if [[ -z "${CMAKE_TOOLCHAIN_FILE:-}" ]]; then
    [[ $arch == aarch64 ]] && options+=(-A ARM64) || options+=(-A x64)
    export CL="-MP ${CL:-}"          # Visual Studio : compiler les fichiers en parallèle
fi

[[ -f imgui/imgui.cpp ]] || ./setup_imgui.sh --sources-seules

cmake -S . -B "$construction" "${options[@]}"
cmake --build "$construction" --config Release --parallel 4
if [[ $tests == oui ]]; then
    ctest --test-dir "$construction" -C Release --output-on-failure
fi

rm -rf "dist/$nom" "dist/$nom.zip"
mkdir -p "dist/$nom"
cmake --install "$construction" --config Release --prefix "$PWD/dist/$nom"
# LISEZMOI.txt remplace le README, écrit pour GitHub. Marque UTF-8 et CRLF : tout Bloc-notes le lit.
rm -f "dist/$nom/README.md"
{ printf '\xEF\xBB\xBF'; tr -d '\r' < packaging/windows/LISEZMOI.txt | sed "s/@VERSION@/$version/g" | awk '{ printf "%s\r\n", $0 }'; } > "dist/$nom/LISEZMOI.txt"

# Pas Compress-Archive : sous PowerShell 5.1, il écrit des « \ » dans les noms.
(cd dist && cmake -E tar cf "$nom.zip" --format=zip "$nom")
rm -rf "dist/$nom"
echo "dist/$nom.zip"
