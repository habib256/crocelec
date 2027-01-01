#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# CrocElec pour Mac : binaire universel (arm64 et x86_64), CrocElec.app et image disque.
#   packaging/macos/construire.sh    produit dist/crocelec-<version>-macos-universal.dmg
# GLFW est compilé depuis les sources : celui de Homebrew n'a qu'une architecture
# et resterait introuvable sur les autres Mac.
set -euo pipefail
cd "$(dirname "$0")/../.."

version=$(packaging/version.sh)
macos_min=10.15
construction=build-macos
etape=$construction/dmg
app=$etape/CrocElec.app
dmg=dist/crocelec-$version-macos-universal.dmg

[[ -f imgui/imgui.cpp ]] || ./setup_imgui.sh --sources-seules

cmake -S . -B "$construction" -DCMAKE_BUILD_TYPE=Release -DCROCELEC_GLFW_EMBARQUE=ON \
      -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET="$macos_min"
cmake --build "$construction" -j 4

# ─── CrocElec.app ─────────────────────────────────────────────────────────
remplir() { sed -e "s/@VERSION@/$version/g" -e "s/@MACOS_MIN@/$macos_min/g" "$1"; }

rm -rf "$etape"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" dist
cp "$construction/crocelec" "$app/Contents/MacOS/"
strip -x "$app/Contents/MacOS/crocelec"
cp packaging/icones/crocelec.icns "$construction/licences.txt" "$app/Contents/Resources/"
remplir packaging/macos/Info.plist.in > "$app/Contents/Info.plist"
plutil -lint "$app/Contents/Info.plist"

# Signature ad hoc : sans elle, une puce Apple refuse d'exécuter le programme.
# Ce n'est pas une notarisation, qui demande un compte Apple payant.
codesign --force --sign - "$app"

# ─── Image disque ─────────────────────────────────────────────────────────
ln -s /Applications "$etape/Applications"
remplir packaging/macos/LISEZ-MOI.txt > "$etape/LISEZ-MOI.txt"
cp "$construction/licences.txt" "$etape/"
# hdiutil échoue parfois sans raison durable (« Resource busy ») : on insiste un peu.
for essai in 1 2 3 4; do
    rm -f "$dmg"
    hdiutil create -volname "CrocElec $version" -srcfolder "$etape" -fs HFS+ -format UDZO "$dmg" && break
    [[ $essai -lt 4 ]] || { echo "Image disque impossible à créer" >&2; exit 1; }
    sleep $((essai * 5))
done
echo "Paquet prêt : $dmg"
