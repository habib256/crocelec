// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Ckt.h — ouverture des fichiers .CKT de Crocodile Clips 3.
//
// Le format n'est pas documenté : il a été reconstitué en comparant des fichiers
// entre eux. Le montage garde sa disposition ; ce que CrocElec ne sait pas simuler
// (la mécanique) est dessiné, et signalé.
#pragma once

#include "Circuit.h"

#include <string>
#include <vector>

namespace croc {

// Une borne telle que le fichier la décrit : de quoi vérifier une importation.
struct BorneCkt {
    Pt p;
    int composant = 0;         // rang dans le fichier
    int noeud = 0;             // numéro de nœud écrit par Crocodile Clips
    double v = 0, i = 0;       // potentiel et intensité au moment de l'enregistrement
};

struct RapportCkt {
    int version = 0;
    std::vector<std::string> nonSimules;   // « Chariot (3) »
    std::vector<BorneCkt> bornes;
};

bool estCkt(const std::string& octets);

// Ne touche pas à `c` en cas d'échec.
bool depuisCkt(Circuit& c, const std::string& octets, RapportCkt& rapport, std::string& erreur);

} // namespace croc
