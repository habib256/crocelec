// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Couleurs.h"

#include <algorithm>
#include <cmath>

namespace croc {
namespace {

const struct { const char* nom; unsigned int teinte; } kCouleurs[] = {
    {"argent", 0xC0C4C8}, {"or",    0xCFA23A}, {"noir",  0x141414}, {"marron", 0x7A4420},
    {"rouge",  0xD8261C}, {"orange", 0xF5851F}, {"jaune", 0xFFE11A}, {"vert",   0x1E9E3E},
    {"bleu",   0x2257D0}, {"violet", 0x8A3FC0}, {"gris",  0x8A8D92}, {"blanc",  0xFFFFFF},
};

int rang(int chiffre) { return std::clamp(chiffre, -2, 9) + 2; }

} // namespace

const char*  nomCouleur(int chiffre)    { return kCouleurs[rang(chiffre)].nom; }
unsigned int teinteCouleur(int chiffre) { return kCouleurs[rang(chiffre)].teinte; }

double valeurDe(const Anneaux& a)
{
    int n = 0;
    for (int k = 0; k < a.nb; ++k) n = 10 * n + a.chiffre[k];
    // Diviser par 10 tombe juste (4,7) là où multiplier par 0,1 laisse une poussière.
    return a.multiplicateur < 0 ? n / std::pow(10.0, -a.multiplicateur) : n * std::pow(10.0, a.multiplicateur);
}

Anneaux anneauxDe(double ohms)
{
    Anneaux a;
    ohms = std::clamp(ohms, 0.1, 9.9e10);
    for (int nb : {2, 3}) {
        Anneaux essai;
        essai.nb = nb;
        essai.multiplicateur = (int)std::floor(std::log10(ohms) + 1e-12) - (nb - 1);
        if (essai.multiplicateur < -2 || essai.multiplicateur > 9) continue;
        long n = std::lround(ohms / std::pow(10.0, essai.multiplicateur));
        if (n >= (nb == 2 ? 100 : 1000)) { n /= 10; ++essai.multiplicateur; }   // 99,9 s'arrondit à 100
        for (int k = nb - 1; k >= 0; --k) { essai.chiffre[k] = (int)(n % 10); n /= 10; }
        essai.exact = std::fabs(valeurDe(essai) - ohms) < 1e-6 * ohms;
        a = essai;
        if (a.exact) break;
    }
    return a;
}

} // namespace croc
