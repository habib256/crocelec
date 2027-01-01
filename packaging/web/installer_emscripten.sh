#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Installe Emscripten, à la version épinglée dans emscripten.env, dans un dossier à lui.
#   packaging/web/installer_emscripten.sh <dossier>
# Ensuite : source <dossier>/emsdk_env.sh. Dans GitHub Actions c'est inutile :
# les étapes suivantes du job trouvent emcmake d'elles-mêmes.
set -euo pipefail
[[ $# -eq 1 ]] || { echo "Usage : $0 <dossier>" >&2; exit 2; }
source "$(dirname "$0")/emscripten.env"

if [[ ! -x "$1/emsdk" ]]; then
    git clone --depth 1 --branch "$EMSDK_VERSION" https://github.com/emscripten-core/emsdk.git "$1"
fi
dossier=$(cd "$1" && pwd)
"$dossier/emsdk" install "$EMSDK_VERSION"
"$dossier/emsdk" activate "$EMSDK_VERSION"

if [[ -n "${GITHUB_PATH:-}" ]]; then
    printf '%s\n' "$dossier" "$dossier/upstream/emscripten" >> "$GITHUB_PATH"
fi
echo "Emscripten $EMSDK_VERSION prêt dans $dossier"
