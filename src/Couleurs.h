// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Couleurs.h — code couleurs des résistances (4e ch.9).
//
// Une couleur est un chiffre : noir 0, marron 1… blanc 9. Comme multiplicateur,
// c'est une puissance de dix ; l'or et l'argent y valent 0,1 et 0,01.
#pragma once

namespace croc {

struct Anneaux {
    int  chiffre[3] = {1, 0, 0};
    int  nb = 2;               // chiffres : 2 (quatre anneaux) ou 3 (cinq anneaux)
    int  multiplicateur = 0;   // puissance de dix, de −2 (argent) à 9 (blanc)
    bool exact = true;         // faux : la valeur a trop de chiffres, c'est la plus proche
};

Anneaux anneauxDe(double ohms);
double  valeurDe(const Anneaux& a);

const char*  nomCouleur(int chiffre);       // −2 argent, −1 or, 0 noir … 9 blanc
unsigned int teinteCouleur(int chiffre);    // 0xRRGGBB

} // namespace croc
