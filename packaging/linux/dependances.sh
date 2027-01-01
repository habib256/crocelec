#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Paquets Debian ou Ubuntu nécessaires à construire.sh (à lancer en root).
#   packaging/linux/dependances.sh [linux | raspberry]
set -euo pipefail
case "${1:-linux}" in
    linux)     opengl=(libgl1-mesa-dev) ;;
    raspberry) opengl=(libgles2-mesa-dev libegl1-mesa-dev) ;;
    *) echo "Usage : $0 [linux | raspberry]" >&2; exit 2 ;;
esac
export DEBIAN_FRONTEND=noninteractive
apt-get -o Acquire::Retries=3 update
apt-get -o Acquire::Retries=3 install -y --no-install-recommends \
    build-essential cmake ca-certificates curl git file squashfs-tools \
    libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev \
    "${opengl[@]}"
