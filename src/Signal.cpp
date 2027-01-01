// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Signal.cpp — le signal qu'un haut-parleur reçoit, calculé assez finement pour l'entendre.
#include "Circuit.h"
#include "Solver.h"
#include "Son.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace croc {

std::vector<float> boucleSonore(const Circuit& montage, int taux, double budget)
{
    std::vector<int> hp;
    double frequence = 0;
    int sources = 0;
    for (int k = 0; k < (int)montage.elems.size(); ++k) {
        const Elem& e = montage.elems[k];
        if (e.kind == Kind::Boitier && e.modele == Modele::HautParleur) hp.push_back(k);
        if (e.kind == Kind::Gbf || (e.kind == Kind::Boitier && e.modele == Modele::Horloge)) { ++sources; frequence = e.valeur2; }
    }
    if (hp.empty() || !dependDuTemps(montage)) return {};

    // Une copie avance à part : le temps de l'écran n'est pas touché.
    Circuit c = montage;
    const auto debut = std::chrono::steady_clock::now();
    const int voulu = taux / 16;             // 1/16 s : une période entière du son le plus grave
    std::vector<double> u;
    for (int n = 0; n < voulu; ++n) {
        avancer(c, 1.0 / taux);
        double s = 0;
        for (int k : hp) s += c.elems[k].u;
        u.push_back(s);
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count() > budget) break;
    }
    const auto [bas, haut] = std::minmax_element(u.begin(), u.end());
    const double ecart = *haut - *bas, milieu = 0.5 * (*haut + *bas);
    if (ecart < 5e-3) return {};

    // Instants où le signal remonte par son milieu.
    std::vector<double> passages;
    bool dessous = false;
    for (std::size_t n = 1; n < u.size(); ++n) {
        if (u[n - 1] < milieu - 0.1 * ecart) dessous = true;
        if (dessous && u[n] >= milieu) {
            passages.push_back(n - 1 + (u[n] > u[n - 1] ? std::clamp((milieu - u[n - 1]) / (u[n] - u[n - 1]), 0.0, 1.0) : 0.0));
            dessous = false;
        }
    }
    if (passages.empty()) return {};
    const double t0 = passages.front();
    double t1 = passages.back();
    if (sources == 1 && frequence > 0) {     // un seul générateur : la période est connue
        const double periode = taux / frequence;
        t1 = t0 + std::floor((u.size() - 1.0 - t0) / periode) * periode;
    }
    const int n = (int)std::lround(t1 - t0);
    if (n < 4) return {};

    // Rééchantillonnée pour que la fin rejoigne exactement le début.
    std::vector<float> s(n);
    double moyenne = 0;
    for (int k = 0; k < n; ++k) {
        const double x = t0 + (t1 - t0) * k / n;
        const std::size_t i = std::min((std::size_t)x, u.size() - 2);
        s[k] = (float)(u[i] + (u[i + 1] - u[i]) * (x - i));
        moyenne += s[k] / n;
    }
    for (float& v : s) v -= (float)moyenne;
    return s;
}

} // namespace croc
