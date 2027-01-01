#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Affiche la version du projet, lue dans CMakeLists.txt (seule source).
#   packaging/version.sh           0.1.0
#   packaging/version.sh v0.1.0    idem, mais échoue si l'étiquette ne correspond pas
set -euo pipefail
version=$(sed -n 's/^project(crocelec VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../CMakeLists.txt" | tr -d '\r')
[[ -n "$version" ]] || { echo "Version introuvable dans CMakeLists.txt" >&2; exit 1; }
if [[ $# -gt 0 && "${1#v}" != "$version" ]]; then
    echo "L'étiquette $1 ne correspond pas à la version $version de CMakeLists.txt" >&2
    exit 1
fi
echo "$version"
