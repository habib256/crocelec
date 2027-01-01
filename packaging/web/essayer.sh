#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Ouvre l'archive web dans Chrome sans écran et vérifie que CrocElec y démarre,
# puis qu'il se rouvre une fois le serveur éteint (copie locale de sw.js).
#   packaging/web/essayer.sh [archive.zip]     à défaut, celle de dist/
# Chrome est cherché aux endroits usuels ; sinon, CHROME=<programme>.
set -euo pipefail
cd "$(dirname "$0")/../.."
archive=${1:-dist/crocelec-$(packaging/version.sh)-web-wasm.zip}
[[ -f "$archive" ]] || { echo "Archive absente : $archive" >&2; exit 1; }

chrome=${CHROME:-}
for c in google-chrome chromium chromium-browser "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"; do
    [[ -n "$chrome" ]] || chrome=$(command -v "$c" || true)
done
[[ -n "$chrome" ]] || { echo "Chrome introuvable" >&2; exit 1; }

travail=$(mktemp -d)
serveur=
arreter() { [[ -z "$serveur" ]] || { kill "$serveur" 2>/dev/null || true; wait "$serveur" 2>/dev/null || true; serveur=; }; }
trap 'arreter; rm -rf "$travail" 2>/dev/null || true' EXIT
unzip -q "$archive" -d "$travail/site"

port=$(python3 -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
python3 -m http.server "$port" --bind 127.0.0.1 --directory "$travail/site" > "$travail/serveur.log" 2>&1 &
serveur=$!
adresse="http://127.0.0.1:$port/?horsligne"
for _ in $(seq 50); do curl -fs -o /dev/null "$adresse" && break; sleep 0.2; done

# La page cache son message de chargement quand le programme a démarré (onRuntimeInitialized).
# --dump-dom rend la page sans attendre le programme, sauf en temps simulé (10 s ici).
ouvrir() {
    "$chrome" --headless=new --no-first-run --user-data-dir="$travail/profil" \
        --use-angle=swiftshader --enable-unsafe-swiftshader \
        --virtual-time-budget=10000 --dump-dom "$adresse" > "$travail/page.html" 2> "$travail/chrome.log" || true
    if ! grep -q '<div id="message" style="display: none;">' "$travail/page.html"; then
        echo "CrocElec n'a pas démarré ($1) :" >&2
        grep '<div id="message"' "$travail/page.html" >&2 || tail -20 "$travail/chrome.log" >&2
        exit 1
    fi
    echo "CrocElec démarre ($1)"
}
ouvrir "avec le serveur"
arreter
ouvrir "serveur éteint"
