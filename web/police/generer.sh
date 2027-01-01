#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Régénère src/PoliceWeb.h depuis un DejaVuSans.ttf complet.
#   ./web/police/generer.sh /chemin/DejaVuSans.ttf
# Demande python3 avec fontTools (pip install fonttools) et ./setup_imgui.sh.
# À relancer si l'interface emploie un caractère absent de la liste ci-dessous.
set -euo pipefail
source_ttf="$(cd "$(dirname "${1:?chemin de DejaVuSans.ttf attendu}")" && pwd)/$(basename "$1")"
cd "$(dirname "$0")/../.."
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

"${PYTHON:-python3}" -m fontTools.subset "$source_ttf" --output-file="$tmp/police.ttf" \
    --no-hinting --layout-features='' \
    --unicodes="20-7E,A0-FF,152,153,178,2C6,2DC,394,3A9,3BC,3C1,2013,2014,2018-201A,201C-201E,2020,2022,2026,2030,20AC,2126,2190-2194,2212,221E,2248,2260,2264,2265"
c++ -O1 -o "$tmp/b2c" imgui/misc/fonts/binary_to_compressed_c.cpp
"$tmp/b2c" -u8 "$tmp/police.ttf" policeWeb > "$tmp/police.h"
{ sed -n '1,/^#pragma once/p' src/PoliceWeb.h; echo; grep -v '^// ' "$tmp/police.h"; } > "$tmp/sortie.h"
mv "$tmp/sortie.h" src/PoliceWeb.h
