#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Contrôle l'archive telle que l'élève la reçoit (Git Bash, Visual Studio).
#   packaging/windows/verifier.sh dist/crocelec-0.1.0-windows-x86_64.zip
#   ... --fenetre     ouvre aussi la fenêtre, avec le rendu logiciel de Mesa :
#                     les machines de la CI n'ont pas de pilote OpenGL (x86_64 seulement)
set -euo pipefail
archive=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
fenetre=${2:-}
version=$("$(dirname "$0")/../version.sh")
nom=$(basename "$archive" .zip)

MESA_VERSION=26.3.1
MESA_SHA256=64e84cf13d67dd354640bf443ed0445e6a83afd06a5729f0750b3744d633b3f1

echec() { echo "ÉCHEC : $*" >&2; exit 1; }

temp=$(mktemp -d)
trap 'cd /; rm -rf "$temp"' EXIT
cd "$temp"
cmake -E tar xf "$archive"

# Exactement ces trois fichiers, donc aucune DLL.
contenu=$(cd "$nom" && printf '%s ' *)
[[ "$contenu" == "LISEZMOI.txt crocelec.exe licences.txt " || "$contenu" == "crocelec.exe licences.txt LISEZMOI.txt " ]] \
    || echec "contenu inattendu : $contenu"
for l in "CrocElec" "Dear ImGui" "Police DejaVu" "GLFW" "miniaudio"; do
    grep -qF "════ $l ════" "$nom/licences.txt" || echec "licence absente : $l"
done

# Programme fenêtré, de la bonne architecture, sans dépendance à installer.
# Visual Studio a un dumpbin par couple de processeurs, hôte et cible. S'ils diffèrent, il
# lui manque des DLL : on ne garde que les couples identiques, puis le premier qui démarre.
candidats=$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" \
            -latest -products '*' -find 'VC\Tools\MSVC\**\dumpbin.exe' | tr -d '\r' \
            | grep -iE 'host(x64.x64|arm64.arm64|x86.x86).dumpbin' || true)
dumpbin=
while IFS= read -r d; do
    [[ -n "$d" ]] || continue
    if entetes=$("$d" -headers "$nom/crocelec.exe" < /dev/null 2> /dev/null); then dumpbin=$d; break; fi
done <<< "$candidats"
[[ -n "$dumpbin" ]] || echec "aucun dumpbin utilisable parmi : $candidats"
machine=x64; [[ "$nom" == *aarch64 ]] && machine=ARM64
grep -qF "machine ($machine)" <<< "$entetes" || echec "architecture inattendue"
grep -qF "subsystem (Windows GUI)" <<< "$entetes" || echec "le programme ouvrirait une console"
dll=$("$dumpbin" -dependents "$nom/crocelec.exe")
echo "$dll"
if grep -iE 'vcruntime|msvcp|ucrtbase|api-ms-win-crt|glfw|libgcc|libstdc|winpthread' <<< "$dll"; then
    echec "DLL à fournir"
fi

ressource=$(powershell -NoProfile -Command "(Get-Item '$nom/crocelec.exe').VersionInfo.ProductVersion" | tr -d '\r')
[[ "$ressource" == "$version" ]] || echec "version des ressources : $ressource"
timeout 60 "$nom/crocelec.exe" --version > version.txt 2>&1 || echec "--version : code $?"
grep -qF "CrocElec $version" version.txt || echec "version affichée : $(cat version.txt)"

if [[ "$fenetre" == --fenetre ]]; then
    curl -fsSL --retry 4 --retry-delay 10 -o mesa.7z \
        "https://github.com/pal1000/mesa-dist-win/releases/download/$MESA_VERSION/mesa3d-$MESA_VERSION-release-msvc.7z"
    sha256sum -c - <<< "$MESA_SHA256  mesa.7z"
    7z e -y mesa.7z 'x64\opengl32.dll' 'x64\libgallium_wgl.dll' > /dev/null
    cp "$nom/crocelec.exe" essai.exe         # à côté de Mesa, jamais dans l'archive
    # llvmpipe : le rendu par le processeur, sans essayer d'abord Direct3D 12 ou Vulkan.
    GALLIUM_DRIVER=llvmpipe timeout 120 ./essai.exe --essai > essai.txt 2>&1 || { code=$?; cat essai.txt; echec "--essai : code $code"; }
    cat essai.txt
    grep -qF "Mesa" essai.txt || echec "la fenêtre n'a pas été dessinée par Mesa"
fi
echo "Archive correcte : $nom.zip"
