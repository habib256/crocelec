// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Png.h — écriture d'une image PNG, sans bibliothèque externe.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace croc {

// `rvb` : largeur × hauteur × 3 octets, de haut en bas. `ppp` : points par
// pouce inscrits dans le fichier, d'où le traitement de texte tire la taille.
std::string versPng(const std::vector<std::uint8_t>& rvb, int largeur, int hauteur, int ppp);

} // namespace croc
