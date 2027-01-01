#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Essaie les paquets de dist/ sur un système neuf : chacun doit ouvrir sa fenêtre.
#   packaging/linux/verifier.sh [linux | raspberry]
# Installe des paquets (en root) : à lancer dans un conteneur, voir conteneur.sh.
set -euo pipefail
cd "$(dirname "$0")/../.."

plateforme="${1:-linux}"
paquet="$PWD/dist/crocelec-$(packaging/version.sh)-$plateforme-$(uname -m)"
essais=$(mktemp -d)

export DEBIAN_FRONTEND=noninteractive
apt-get -o Acquire::Retries=3 update
# Le .deb seul d'abord : ses dépendances doivent suffire, y compris les
# bibliothèques que GLFW ne cherche qu'au lancement.
apt-get -o Acquire::Retries=3 install -y --no-install-recommends "$paquet.deb"
connues=$(ldconfig -p)
case "$plateforme" in
    raspberry) opengl=libEGL.so.1 ;;
    *)         opengl=libGL.so.1 ;;
esac
for b in "$opengl" libX11.so.6 libXrandr.so.2 libXinerama.so.1 libXcursor.so.1 libXi.so.6 libXext.so.6; do
    grep -q "$b" <<<"$connues" || { echo "$b absente : dépendance oubliée dans le .deb" >&2; exit 1; }
done

apt-get -o Acquire::Retries=3 install -y --no-install-recommends \
    xvfb xauth libgl1-mesa-dri shared-mime-info desktop-file-utils
desktop-file-validate /usr/share/applications/crocelec.desktop
test -f /usr/share/mime/application/x-crocelec.xml

essayer() {
    echo "── $1"
    shift
    LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1600x1000x24" "$@" --essai
}
essayer ".deb" crocelec
tar -xzf "$paquet.tar.gz" -C "$essais"
essayer ".tar.gz" "$essais/$(basename "$paquet")/bin/crocelec"
essayer "AppImage" "$paquet.AppImage" --appimage-extract-and-run     # pas de FUSE dans un conteneur
