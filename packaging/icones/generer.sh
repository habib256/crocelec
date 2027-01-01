#!/bin/bash
# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Régénère les images de ce dossier à partir de crocelec.svg (sur Mac : rsvg-convert
# et iconutil). Les fichiers produits sont versionnés : la CI ne lance pas ce script.
set -euo pipefail
cd "$(dirname "$0")"

for n in 16 32 48 64 72 96 128 144 192 256 512 1024; do
    rsvg-convert -w $n -h $n crocelec.svg -o crocelec-$n.png
done

# .ico : une table des matières, puis les images. Le format ne prévoit le PNG qu'en
# 256 × 256 ; en dessous, des pixels bruts, que tous les outils de Windows savent lire.
python3 - <<'P'
import struct, zlib

def brut(png, n):
    """PNG en couleurs sur 8 bits avec transparence, tel que l'écrit rsvg-convert -> image d'icône."""
    donnees, p = b"", 8
    while p < len(png):
        longueur, nom = struct.unpack(">I4s", png[p:p + 8])
        if nom == b"IHDR": assert png[p + 8:p + 21] == struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)
        if nom == b"IDAT": donnees += png[p + 8:p + 8 + longueur]
        p += 12 + longueur
    donnees, lignes, haut = zlib.decompress(donnees), [], bytearray(4 * n)
    for y in range(n):
        filtre, *ligne = donnees[y * (4 * n + 1):(y + 1) * (4 * n + 1)]
        for k in range(4 * n):
            a, b, c = (ligne[k - 4], haut[k], haut[k - 4]) if k >= 4 else (0, haut[k], 0)
            paeth = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            ligne[k] = (ligne[k] + (0, a, b, (a + b) // 2, paeth)[filtre]) & 255
        haut = ligne
        lignes.append(b"".join(bytes((ligne[k + 2], ligne[k + 1], ligne[k], ligne[k + 3])) for k in range(0, 4 * n, 4)))
    masque = bytes((n + 31) // 32 * 4 * n)      # vide : la transparence est dans les pixels
    return struct.pack("<IiiHHIIiiII", 40, n, 2 * n, 1, 32, 0, 0, 0, 0, 0, 0) + b"".join(reversed(lignes)) + masque

tailles = [16, 32, 48, 64, 128, 256]
images = [open(f"crocelec-{n}.png", "rb").read() for n in tailles]
images = [png if n == 256 else brut(png, n) for n, png in zip(tailles, images)]
table, position = struct.pack("<HHH", 0, 1, len(images)), 6 + 16 * len(images)
for n, image in zip(tailles, images):
    table += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(image), position)
    position += len(image)
open("crocelec.ico", "wb").write(table + b"".join(images))
P

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/crocelec.iconset"
for n in 16 32 128 256 512; do
    cp crocelec-$n.png "$tmp/crocelec.iconset/icon_${n}x${n}.png"
    cp crocelec-$((2 * n)).png "$tmp/crocelec.iconset/icon_${n}x${n}@2x.png"
done
iconutil -c icns "$tmp/crocelec.iconset" -o crocelec.icns
