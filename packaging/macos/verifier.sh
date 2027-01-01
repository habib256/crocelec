#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Contrôle l'image disque telle qu'un élève la reçoit : montée, copiée, lancée.
#   packaging/macos/verifier.sh             tout, fenêtre comprise
#   packaging/macos/verifier.sh --paquet    le paquet seul, sans ouvrir de fenêtre
#   packaging/macos/verifier.sh --fenetre   l'ouverture de la fenêtre seule
set -euo pipefail
cd "$(dirname "$0")/../.."

paquet=oui; fenetre=oui
case "${1:-}" in
    --paquet)  fenetre=non ;;
    --fenetre) paquet=non ;;
    "") ;;
    *) echo "Option inconnue : $1" >&2; exit 2 ;;
esac

version=$(packaging/version.sh)
dmg=dist/crocelec-$version-macos-universal.dmg
echouer() { echo "ÉCHEC : $*" >&2; exit 1; }
[[ -f "$dmg" ]] || echouer "$dmg absent, lancer packaging/macos/construire.sh"

travail=$(mktemp -d)
montage=$travail/volume
nettoyer() {
    if [[ -d "$montage/CrocElec.app" ]]; then
        hdiutil detach -quiet "$montage" || { sleep 3; hdiutil detach -force -quiet "$montage"; } || return 0
    fi
    rm -rf "$travail"
}
trap nettoyer EXIT

mkdir "$montage"
hdiutil attach -quiet -readonly -nobrowse -mountpoint "$montage" "$dmg"
ditto "$montage/CrocElec.app" "$travail/CrocElec.app"
app=$travail/CrocElec.app
exe=$app/Contents/MacOS/crocelec

# La tranche Intel ne tourne sur une puce Apple que si Rosetta est installé.
tranches=""
for a in arm64 x86_64; do
    if arch "-$a" /usr/bin/true 2>/dev/null; then tranches="$tranches $a"; else echo "Tranche $a : non exécutable sur cette machine"; fi
done

if [[ $paquet == oui ]]; then
    [[ -L "$montage/Applications" && -s "$montage/licences.txt" && -s "$montage/LISEZ-MOI.txt" ]] || echouer "image disque incomplète"
    [[ -s "$app/Contents/Resources/crocelec.icns" && -s "$app/Contents/Resources/licences.txt" ]] || echouer "application incomplète"
    lipo "$exe" -verify_arch arm64 x86_64 || echouer "binaire non universel"
    echo "Architectures : $(lipo -archs "$exe")"
    codesign --verify --deep --strict --verbose=2 "$app"
    [[ "$(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")" == "$version" ]] || echouer "version de l'Info.plist"
    # Rien d'autre que les bibliothèques du système.
    for a in arm64 x86_64; do
        intruses=$(otool -arch "$a" -L "$exe" | tail -n +2 | awk '{print $1}' | grep -vE '^(/System/Library/|/usr/lib/)' || true)
        [[ -z "$intruses" ]] || echouer "bibliothèques absentes des autres Mac ($a) : $intruses"
        echo "macOS minimal ($a) : $(otool -arch "$a" -l "$exe" | awk '$1=="minos" || (v && $1=="version") {print $2; exit} /LC_VERSION_MIN_MACOSX/ {v=1}')"
    done
    for a in $tranches; do
        lu=$(arch "-$a" "$exe" --version)
        [[ "$lu" == *"$version"* ]] || echouer "--version ($a) répond « $lu »"
        echo "$a : $lu"
    done
fi

if [[ $fenetre == oui ]]; then
    for a in $tranches; do arch "-$a" "$exe" --essai || echouer "la fenêtre ne s'ouvre pas ($a)"; done
fi
echo "Contrôle réussi : $dmg"
