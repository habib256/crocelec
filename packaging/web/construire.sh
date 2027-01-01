#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Construit la version web, la contrôle et en fait une archive à déposer sur
# n'importe quel hébergement statique :
#   build-web/site/                          le site, tel que le publie GitHub Pages
#   dist/crocelec-<version>-web-wasm.zip     le même, avec un mode d'emploi
# Il faut ./setup_imgui.sh --sources-seules et Emscripten (installer_emscripten.sh).
set -euo pipefail
cd "$(dirname "$0")/../.."
source packaging/web/emscripten.env
version=$(packaging/version.sh)
site=build-web/site

erreur() { echo "Version web : $*" >&2; exit 1; }

command -v emcc >/dev/null || erreur "Emscripten absent (packaging/web/installer_emscripten.sh <dossier>)"
presente=$(emcc -dumpversion)
[[ "${presente%%-*}" == "$EMSDK_VERSION" ]] || erreur "Emscripten $presente au lieu de $EMSDK_VERSION (emscripten.env)"

./build_wasm.sh

# ─── Contrôles ────────────────────────────────────────────────────────────
fichiers=(index.html sw.js crocelec.js crocelec.wasm licences.txt)
for f in "${fichiers[@]}"; do [[ -s "$site/$f" ]] || erreur "$f absent ou vide"; done
[[ $(head -c 4 "$site/crocelec.wasm" | od -An -tx1 | tr -d ' \n') == 0061736d ]] || erreur "crocelec.wasm n'est pas du WebAssembly"
if grep -l '@VERSION@' "$site/index.html" "$site/sw.js"; then erreur "empreinte non remplacée"; fi
empreinte=$(sed -n "s/^var version = '\([0-9]*\)';.*/\1/p" "$site/sw.js")
[[ -n "$empreinte" ]] || erreur "empreinte introuvable dans sw.js"
grep -qF "crocelec.js?v=$empreinte" "$site/index.html" || erreur "index.html et sw.js n'ont pas la même empreinte"
# Chromium 81 ne connaît pas ces affectations : le site y resterait muet.
if grep -qE '\?\?=|\|\|=|&&=' "$site/crocelec.js"; then erreur "JavaScript trop récent pour Chromium 81"; fi

# ─── Archive ──────────────────────────────────────────────────────────────
mkdir -p dist
archive="$PWD/dist/crocelec-$version-web-wasm.zip"
rm -f "$archive"
(cd "$site" && zip -q -9 -X "$archive" "${fichiers[@]}")
(cd packaging/web && zip -q -9 -X "$archive" LISEZ-MOI.txt)
unzip -tq "$archive"
echo "Archive prête : dist/$(basename "$archive") ($(du -k "$archive" | cut -f1) Ko)"
