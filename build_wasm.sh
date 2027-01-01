#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# CrocElec — version web (WebAssembly), à servir depuis n'importe quel hébergement statique.
#   ./build_wasm.sh           construit build-web/site/
#   ./build_wasm.sh --servir  construit puis ouvre un serveur local
set -euo pipefail
cd "$(dirname "$0")"

command -v emcmake >/dev/null || { echo "Emscripten absent (brew install emscripten, ou emsdk)."; exit 1; }
[[ -f imgui/imgui.cpp ]] || { echo "Dear ImGui absent : lance ./setup_imgui.sh d'abord."; exit 1; }

emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-web -j 4

mkdir -p build-web/site
# L'empreinte des fichiers sert de numéro de version (voir web/sw.js).
version=$(cat web/page.html web/sw.js build-web/crocelec.js build-web/crocelec.wasm | cksum | cut -d' ' -f1)
sed "s/@VERSION@/$version/g" web/page.html > build-web/site/index.html
sed "s/@VERSION@/$version/g" web/sw.js > build-web/site/sw.js
cp build-web/crocelec.js build-web/crocelec.wasm build-web/site/
# Les licences accompagnent le site : CrocElec, ImGui et la police.
{
    echo "CrocElec — © 2026 Arnaud Verhille — GNU GPL version 3"
    echo "Code source : https://github.com/habib256/crocelec"
    for f in LICENSE imgui/LICENSE.txt web/police/LICENSE-DejaVu.txt; do printf '\n\n════ %s ════\n\n' "$f"; cat "$f"; done
} > build-web/site/licences.txt
echo "Version web prête : build-web/site/"

if [[ "${1:-}" == "--servir" ]]; then
    echo "http://localhost:8000 (Ctrl+C pour arrêter)"
    python3 -m http.server 8000 --bind 127.0.0.1 --directory build-web/site
fi
