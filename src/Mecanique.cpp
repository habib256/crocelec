// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Mecanique.cpp — forces, masses, ressorts, engrenages… comme dans Crocodile Clips.
//
// Chaque pièce n'a qu'une façon de bouger : elle glisse de x mètres vers la droite, ou
// tourne de x radians. Un fil entre deux bornes mécaniques est une tige ou un axe : ce qu'il
// relie bouge ensemble. Un engrenage relie aussi, avec un rapport. Il reste donc une seule
// vitesse par groupe de pièces, et F = m·a à résoudre pour elle.
#include "Circuit.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace croc {

namespace {

constexpr double kPesanteur = 9.81;
constexpr double kRayonPignon = 0.004;              // crémaillère : pignon de 8 dents
constexpr double kMasseCremaillere = 0.00084;
constexpr double kFrottementDents = 1e-7;           // N·m·s
constexpr double kButeeRupteur = 0.0025;            // course au bout de laquelle le contact se ferme
constexpr double kRaideurRupteur = 0.5 / kButeeRupteur;   // 0,5 N pour le fermer
constexpr double kLongueurTampon = 0.010, kRaideurTampon = 100.0;   // ressort entre deux chariots

double largeur(const Elem& e) { return std::abs(e.coin2.x - e.coin1.x) * e.calibre * 1e-3; }

double inertieRoue(double dents)
{
    return dents <= 8 ? 1.12e-9 : dents <= 16 ? 1.792e-8 : dents <= 24 ? 9.072e-8 : 7.0e-7;
}

// Ce que la pièce apporte à son groupe, pour sa propre coordonnée x.
struct Apport { double inertie = 0, force = 0, raideur = 0, frottement = 0; };

Apport apport(const Elem& e)
{
    switch (e.modele) {
    case Modele::Force:       return {0, e.etat & 1 ? (e.etat & 2 ? -e.valeur : e.valeur) : 0.0, 0, 0};
    case Modele::Masse:       return {e.valeur, 0, 0, 0};
    case Modele::Ressort:     return {0, -e.valeur * e.x, e.valeur, 0};
    case Modele::Poulie:      return {e.valeur, e.valeur * kPesanteur, 0, 0};
    case Modele::Volant:      return {e.valeur, 0, 0, 0};
    case Modele::Engrenages:
    case Modele::Chaine: {
        const double r = e.valeur / e.valeur2;
        return {inertieRoue(e.valeur) + r * r * inertieRoue(e.valeur2), 0, 0, kFrottementDents * (1 + r * r)};
    }
    case Modele::Cremaillere:
        return {kMasseCremaillere + inertieRoue(8) / (kRayonPignon * kRayonPignon), 0, 0, kFrottementDents / (kRayonPignon * kRayonPignon)};
    case Modele::MoteurCC: {
        Apport a{1e-7, 0, 0, 1.2e-6};
        if (e.etat == 0 || e.iPattes.empty()) return a;
        a.force = -moteur::kCouple * e.iPattes[0];   // + en haut : il tourne dans le sens des aiguilles
        a.frottement += moteur::kCouple * moteur::kFcem / moteur::kR;   // plus il va vite, moins il prend de courant
        a.force += moteur::kCouple * moteur::kFcem / moteur::kR * e.uC; // ce courant-là est déjà compté
        return a;
    }
    case Modele::Microrupteur: return {0, e.x > 0 ? -kRaideurRupteur * e.x : 0.0, e.x > 0 ? kRaideurRupteur : 0.0, 0};
    case Modele::Chariots: {
        const double ecart = e.x2 - e.x;
        return {e.valeur, e.etat == 2 && ecart < kLongueurTampon ? -kRaideurTampon * (kLongueurTampon - ecart) : 0.0, 0, 0};
    }
    default: return {};
    }
}

// Rapport entre le mouvement de la borne k et celui de la pièce.
double rapport(const Elem& e, int k)
{
    switch (e.modele) {
    case Modele::Engrenages:  return k < 2 ? 1.0 : -e.valeur / e.valeur2;
    case Modele::Chaine:      return k < 2 ? 1.0 : e.valeur / e.valeur2;
    case Modele::Cremaillere: return k < 2 ? 1.0 : 1.0 / kRayonPignon;
    default:                  return 1.0;
    }
}

// Le second chariot, et le choc entre les deux. `m` est la masse de tout ce que pousse le
// premier, `ecart` leur distance au début du pas, celle qui a servi pour le premier.
void rouler(Elem& e, double m, double& w, double f, double h, double ecart)
{
    const double fin = butees(e).second;
    if (e.etat == 2 && ecart < kLongueurTampon) e.v2 += h * kRaideurTampon * (kLongueurTampon - ecart) / e.valeur2;
    if (e.tenu == 2) e.v2 = (std::clamp(e.cible, 0.0, fin) - e.x2) / 0.06;
    e.x2 += e.v2 * h;
    if (e.x2 > fin) { e.x2 = fin; e.v2 = std::min(e.v2, 0.0); }
    if (e.x2 < e.x) {
        const double m2 = e.tenu == 2 ? 1e9 : e.valeur2, m1 = e.tenu == 1 ? 1e9 : m;
        const double v1 = e.v, v2 = e.v2, commune = (m1 * v1 + m2 * v2) / (m1 + m2);
        if (v1 > v2) {
            const double rebond = e.etat == 1 ? 0.0 : 1.0;         // mou : ils repartent ensemble
            e.v = commune - rebond * m2 * (v1 - v2) / (m1 + m2);
            e.v2 = commune + rebond * m1 * (v1 - v2) / (m1 + m2);
            w = e.v / f;
        }
        e.x2 = e.x;
        if (e.x2 >= fin && e.tenu != 1) { e.v = std::min(e.v, 0.0); w = e.v / f; }
    }
}

} // namespace

bool estMecanique(Modele m) { return m >= Modele::Force && m <= Modele::Microrupteur; }

bool patteMecanique(const Elem& e, int k)
{
    if (e.kind != Kind::Boitier || !estMecanique(e.modele)) return false;
    return e.modele == Modele::MoteurCC ? k == 2 : e.modele == Modele::Microrupteur ? k == 0 : true;
}

bool patteTournante(const Elem& e, int k)
{
    switch (e.modele) {
    case Modele::Volant: case Modele::Engrenages: case Modele::Chaine: case Modele::MoteurVitesse: case Modele::MoteurCC: return true;
    case Modele::Cremaillere: return k >= 2;
    default: return false;
    }
}

std::pair<double, double> butees(const Elem& e)
{
    const double l = largeur(e), libre = 1e30;
    switch (e.modele) {
    case Modele::Masse:        return {0.0, std::max(l - 0.020, 0.001)};
    case Modele::Ressort:      return {std::min(-0.0125 - 0.5 * (l - 0.027), -0.001), std::max(0.006 + 0.375 * (l - 0.027), 0.001)};
    case Modele::Poulie:       return {0.0, std::max(std::abs(e.coin2.y - e.coin1.y) * e.calibre * 1e-3 - 0.006, 0.001)};
    case Modele::Chariots:     return {0.0, std::max(l - 0.0185, 0.001)};
    case Modele::Cremaillere:  return {-0.009, 0.009};
    case Modele::Microrupteur: return {-0.020, kButeeRupteur};
    default:                   return {-libre, libre};
    }
}

// Pièce qui glisse : on trace sa position et sa vitesse.
bool glisse(const Elem& e)
{
    return e.kind == Kind::Boitier && (e.modele == Modele::Masse || e.modele == Modele::Ressort || e.modele == Modele::Chariots ||
                                       e.modele == Modele::Poulie || e.modele == Modele::Cremaillere);
}

bool rupteurFerme(const Elem& e) { return e.x > kButeeRupteur * 0.995; }

bool enMouvement(const Circuit& c)
{
    return std::any_of(c.elems.begin(), c.elems.end(), [](const Elem& e) {
        return e.kind == Kind::Boitier && estMecanique(e.modele) &&
               (e.tenu || std::fabs(e.v) > 1e-6 || std::fabs(e.v2) > 1e-6 || (e.modele == Modele::MoteurCC && e.etat));
    });
}

std::vector<char> noeudsMecaniques(const Circuit& c)
{
    std::vector<char> v(c.net.nbNoeuds, 0);
    for (const Elem& e : c.elems)
        for (int k = 0; k < (int)e.noeuds.size(); ++k)
            if (patteMecanique(e, k) && e.noeuds[k] >= 0 && e.noeuds[k] < (int)v.size()) v[e.noeuds[k]] = 1;
    return v;
}

void mouvoir(Circuit& c, double dt)
{
    // Qui bouge avec quoi : les bornes posées au même nœud, glissantes ou tournantes.
    struct Attache { int elem; double rapport; };
    std::map<std::pair<int, bool>, std::vector<Attache>> noeuds;
    std::vector<int> pieces;
    for (int i = 0; i < (int)c.elems.size(); ++i) {
        Elem& e = c.elems[i];
        if (e.kind != Kind::Boitier || !estMecanique(e.modele) || e.noeuds.size() != e.pattes.size()) continue;
        e.uC = e.v;                                        // vitesse pour laquelle le courant du moteur a été calculé
        pieces.push_back(i);
        for (int k = 0; k < (int)e.noeuds.size(); ++k)
            if (patteMecanique(e, k)) noeuds[{e.noeuds[k], patteTournante(e, k)}].push_back({i, rapport(e, k)});
    }
    std::vector<double> facteur(c.elems.size(), 0.0);      // vitesse de la pièce / vitesse du groupe
    for (int depart : pieces) {
        if (facteur[depart] != 0.0) continue;
        std::vector<int> groupe{depart};
        facteur[depart] = 1.0;
        bool bloque = false;                               // deux engrenages qui se contredisent
        for (std::size_t n = 0; n < groupe.size(); ++n) {
            const Elem& e = c.elems[groupe[n]];
            for (int k = 0; k < (int)e.noeuds.size(); ++k) {
                if (!patteMecanique(e, k)) continue;
                const double vitesse = facteur[groupe[n]] * rapport(e, k);
                for (const Attache& a : noeuds[{e.noeuds[k], patteTournante(e, k)}]) {
                    const double f = vitesse / a.rapport;
                    if (facteur[a.elem] == 0.0) { facteur[a.elem] = f; groupe.push_back(a.elem); }
                    else if (std::fabs(facteur[a.elem] - f) > 1e-9 * std::fabs(f)) bloque = true;
                }
            }
        }

        // Vitesse commune de départ. Une roue arrêtée qu'on vient d'accrocher ralentit les autres.
        double w = 0, elan = 0, masse = 0;
        for (int i : groupe) {
            const double m = apport(c.elems[i]).inertie, f = facteur[i];
            elan += m * f * c.elems[i].v;
            masse += m * f * f;
            if (std::fabs(c.elems[i].v / f) > std::fabs(w)) w = c.elems[i].v / f;
        }
        if (masse > 0) w = elan / masse;
        const int tours = std::clamp((int)std::ceil(dt / 1e-3), 1, 400);
        const double h = dt / tours;
        for (int tour = 0; tour < tours; ++tour) {
            double m = 0, force = 0, raideur = 0, frottement = 0;
            const Elem* impose = nullptr;
            double vImposee = 0;
            for (int i : groupe) {
                const Elem& e = c.elems[i];
                const double f = facteur[i];
                const Apport a = apport(e);
                m += f * f * a.inertie;
                force += f * a.force;
                raideur += f * f * a.raideur;
                frottement += f * f * a.frottement;
                if (e.modele == Modele::MoteurVitesse) { impose = &e; vImposee = -e.valeur * 6.283185307179586 / 60.0 / f; }
            }
            for (int i : groupe) {
                const Elem& e = c.elems[i];
                const auto [bas, haut] = butees(e);
                if (e.tenu == 1) { impose = &e; vImposee = (std::clamp(e.cible, bas, haut) - e.x) / 0.06 / facteur[i]; }
            }
            if (bloque)      w = 0;
            else if (impose) w = impose->tenu ? vImposee : w + (vImposee - w) * (1.0 - std::exp(-h / 0.05));
            else if (m <= 0) w = raideur > 0 ? force / raideur * (1.0 - std::exp(-h / 0.05)) / h : force > 0 ? 0.05 : force < 0 ? -0.05 : 0.0;
            else if (h * h * raideur < 0.05 * m) w = (w + h * force / m) / (1.0 + h * frottement / m);   // symplectique : un ressort n'y perd pas d'énergie
            else w = (m * w + h * force) / (m + h * frottement + h * h * raideur);                         // très raide : implicite

            // La première pièce arrivée en butée arrête tout le groupe.
            double pas = w * h;
            for (int i : groupe) {
                const auto [bas, haut] = butees(c.elems[i]);
                double a = (bas - c.elems[i].x) / facteur[i], b = (haut - c.elems[i].x) / facteur[i];
                if (a > b) std::swap(a, b);
                if (pas < a || pas > b) { pas = std::clamp(pas, a, b); w = 0; }
            }
            std::vector<double> ecarts;
            for (int i : groupe) ecarts.push_back(c.elems[i].x2 - c.elems[i].x);
            for (int i : groupe) { c.elems[i].x += pas * facteur[i]; c.elems[i].v = w * facteur[i]; }
            for (std::size_t n = 0; n < groupe.size(); ++n)
                if (Elem& e = c.elems[groupe[n]]; e.modele == Modele::Chariots)
                    rouler(e, m / (facteur[groupe[n]] * facteur[groupe[n]]), w, facteur[groupe[n]], h, ecarts[n]);
            for (int i : groupe) c.elems[i].v = w * facteur[i];
        }
        for (int i : groupe) if (patteTournante(c.elems[i], 0)) c.elems[i].x = std::remainder(c.elems[i].x, 6.283185307179586 * 120.0);
    }
}

} // namespace croc
