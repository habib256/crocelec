// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Solver.h"

#include "Circuit.h"
#include "Format.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace croc {

using namespace modele;

double resistanceLampe(double tensionNom, double puissanceNom, double puissance)
{
    if (tensionNom <= 0 || puissanceNom <= 0) return 100.0;
    const double rNom = tensionNom * tensionNom / puissanceNom; // 6 V / 0,6 W → 60 Ω
    const double k    = 3.0;                                    // froid = rNom/4
    double x = puissance / puissanceNom;
    if (x < 0)   x = 0;
    if (x > 3.0) x = 3.0;   // au-delà, elle grille de toute façon
    return rNom / (1.0 + k) * (1.0 + k * x);
}

namespace {
// Trop peu de tension : les frottements l'empêchent de démarrer.
bool moteurAlimente(const Elem& e)
{
    return e.kind == Kind::Moteur && std::fabs(e.u) >= 0.3 && std::fabs(e.i) >= 1e-5;
}
} // namespace

bool moteurInadapte(const Elem& e, bool alternatif)
{
    return moteurAlimente(e) && moteurSecteur(e) != alternatif;
}

double vitesseMoteur(const Elem& e, bool alternatif)
{
    if (!moteurAlimente(e) || moteurInadapte(e, alternatif)) return 0.0;
    // 1 tour/s sous 6 V ; bornée, sinon l'œil ne voit plus le sens.
    const double vitesse = std::clamp(std::fabs(e.u) / 6.0, 0.15, 2.0);
    return (alternatif || e.i > 0) ? vitesse : -vitesse;
}

double eclatLampe(const Elem& e)
{
    if (e.kind != Kind::Lampe || e.grillee || !e.allume || e.valeur <= 0) return 0.0;
    return std::fabs(e.u) / e.valeur;
}

namespace {

constexpr double kRTransfo = 0.1;   // enroulements d'un transformateur, vus du secondaire

// Résistance interne prêtée à une pile idéale quand le montage la court-circuite.
// Une pile plate réelle vaut quelques dixièmes d'ohm : c'est ce qui transforme
// un système singulier (courant infini) en un courant énorme mais calculable,
// donc affichable et commentable à l'élève.
constexpr double kRSecours = 0.1;

// Élimination de Gauss avec pivot partiel. A est détruite ; rend false si la
// matrice est singulière — cas qu'on veut signaler à l'élève, pas masquer.
bool resoudreSysteme(std::vector<double>& A, std::vector<double>& x, int n)
{
    if (n == 0) return true;
    auto at = [&](int r, int c) -> double& { return A[(std::size_t)r * n + c]; };

    for (int col = 0; col < n; ++col) {
        int pivot = col;
        double best = std::fabs(at(col, col));
        for (int r = col + 1; r < n; ++r) {
            const double v = std::fabs(at(r, col));
            if (v > best) { best = v; pivot = r; }
        }
        if (best < 1e-18) return false;

        if (pivot != col) {
            for (int c = col; c < n; ++c) std::swap(at(col, c), at(pivot, c));
            std::swap(x[col], x[pivot]);
        }
        const double inv = 1.0 / at(col, col);
        for (int r = col + 1; r < n; ++r) {
            const double f = at(r, col) * inv;
            if (f == 0.0) continue;
            for (int c = col; c < n; ++c) at(r, c) -= f * at(col, c);
            x[r] -= f * x[col];
        }
    }
    for (int r = n - 1; r >= 0; --r) {
        double s = x[r];
        for (int c = r + 1; c < n; ++c) s -= at(r, c) * x[c];
        x[r] = s / at(r, r);
    }
    return true;
}

bool delPassante(const Elem& e);
bool resoudreSysteme(std::vector<double>& A, std::vector<double>& x, int n);

// Un générateur fournit de l'énergie tant qu'il n'est pas coupé : une prise
// dont le disjoncteur a déclenché n'est plus qu'un circuit ouvert.
bool generateurActif(const Elem& e)
{
    return e.kind == Kind::Pile || e.kind == Kind::Gbf || (e.kind == Kind::Prise && !e.grillee);
}

// Résistance interne déclarée. La prise secteur n'en a pas : le réseau tient
// ses 230 V quel que soit l'appareil branché, comme dans les calculs du cours.
double resistanceInterneDeclaree(const Elem& e)
{
    return (e.kind == Kind::Pile) ? e.valeur2 : 0.0;
}

// Force électromotrice, `h` secondes après l'instant présent.
double fem(const Elem& e, double h) { return e.kind == Kind::Gbf ? femGbf(e, h) : e.valeur; }

} // namespace

// Résistance de sortie d'une porte : 1 Ω par défaut, celle de sa famille (TTL,
// CMOS…) quand le fichier d'origine la donne. Elle est rangée dans `calibre`.
static double sortieResistance(const Elem& e)
{
    const bool porte = e.kind == Kind::Porte || e.kind == Kind::Non;
    return porte && e.calibre != 20.0 ? e.calibre : kRSortie;
}

// Résistance retenue pour un dipôle à cette itération. Les dipôles non
// linéaires (lampe, DEL) lisent l'état du tour précédent.
double resistanceModele(const Elem& e)
{
    switch (e.kind) {
    case Kind::Fil:          return kRFil;
    case Kind::Interrupteur: return e.ferme ? kRFil : kROuvert;
    case Kind::Resistance:   return e.valeur > 0 ? e.valeur : 1e-3;
    case Kind::Moteur:       return e.valeur > 0 ? e.valeur : 1e-3;
    case Kind::Voltmetre:    return kRVoltmetre;
    case Kind::Amperemetre:  return e.grillee ? kROuvert : kRAmperemetre;
    case Kind::Lampe:        return e.grillee ? kROuvert : e.calibre == 1.0 ? e.valeur * e.valeur / std::max(e.valeur2, 1e-6)
                                              : (e.rEff > 0 ? e.rEff : resistanceLampe(e.valeur, e.valeur2, 0.0));
    case Kind::Thermistance:
    case Kind::Photoresistance: return resistanceCapteur(e);
    case Kind::Buzzer:       return e.valeur > 0 ? e.valeur : 1e-3;
    case Kind::Diode:
    case Kind::Del:          return e.grillee ? kROuvert : (e.rEff > 0 ? e.rEff : kROuvert);
    case Kind::Fusible:      return e.grillee ? kROuvert : kRFil;
    case Kind::Materiau:     return resistanceMateriau((int)e.valeur);
    case Kind::Bobine:       return std::max(e.valeur2, kRFil);   // en régime permanent, un simple fil résistant
    case Kind::Gbf:          return kRFil;                        // éteint : un simple conducteur
    case Kind::Prise:        return e.grillee ? kROuvert : kRFil;   // éteinte : un simple conducteur
    case Kind::Multimetre: {
        // L'impédance dépend de la BORNE où est planté le cordon rouge, pas du
        // sélecteur : c'est le shunt de la borne 10 A qui court-circuite le
        // dipôle quand l'élève laisse le cordon au mauvais endroit — la faute
        // que le cours 4e ch.7 cherche justement à faire vivre.
        if (e.grillee) return kROuvert;                                  // fusible fondu
        if (e.borne == BorneMultimetre::DixAmperes) return kRShunt;      // shunt : quoi qu'affiche le sélecteur
        if (e.mode == ModeMultimetre::Intensite)    return kRShuntMilli; // calibre mA
        if (e.mode == ModeMultimetre::Resistance)   return kROuvert;     // ohmmètre : rien ne passe
        return kRVoltmetre;
    }
    default:                 return kROuvert;
    }
}

namespace {

bool delPassante(const Elem& e)
{
    return !e.grillee && e.rEff > 0 && e.rEff < kROuvert / 2;
}

// Une passe complète : assemblage MNA + itérations de point fixe pour les
// dipôles non linéaires. `rSecours` > 0 donne une résistance interne aux piles
// idéales (voir kRSecours). Rend false si le système est singulier.
//
// Condensateur et bobine sont remplacés par leur équivalent sur un pas de temps
// `h` (méthode d'Euler implicite), de la forme i = g × u + j : une tension uC
// derrière une petite résistance, ou un courant iL qui ne varie que lentement.
// Avec h = 0, c'est le circuit vu à l'instant même.
struct Norton { double g, j; };

// Potentiomètre : les deux morceaux de piste, de part et d'autre du curseur.
double pisteHaute(const Elem& e) { return std::max(e.valeur * (1.0 - std::clamp(e.valeur2, 0.0, 1.0)), 1e-2); }
double pisteBasse(const Elem& e) { return std::max(e.valeur * std::clamp(e.valeur2, 0.0, 1.0), 1e-2); }

// Les portes se règlent l'une après l'autre, dans l'ordre de la pose, jusqu'à ce
// que plus rien ne bouge : une bascule garde ainsi son état. Rend faux si elles
// n'en finissent pas (un nombre impair de NON en boucle).
template <class Potentiel>
bool reglerPortes(Circuit& c, Potentiel potentiel, bool& change)
{
    std::vector<int> source(c.net.nbNoeuds, -1);     // la porte qui commande ce nœud
    for (int k = 0; k < (int)c.elems.size(); ++k) {
        if (c.elems[k].kind == Kind::Porte) source[c.elems[k].nc] = k;
        if (c.elems[k].kind == Kind::Non)   source[c.elems[k].nb] = k;
    }
    double haut = kVLogique;
    auto niveau = [&](int nd) { return source[nd] >= 0 ? c.elems[source[nd]].etat != 0 : potentiel(nd) > haut * 0.5; };
    for (std::size_t tour = 0; tour <= c.elems.size() + 2; ++tour) {
        bool bouge = false;
        for (Elem& e : c.elems) {
            if (e.kind != Kind::Porte && e.kind != Kind::Non) continue;
            haut = niveauHaut(e);
            const bool s = e.kind == Kind::Non ? !niveau(e.na) : calculPorte(variante(e), niveau(e.na), niveau(e.nb));
            if (s != (e.etat != 0)) { e.etat = s; bouge = change = true; }
        }
        if (!bouge) return true;
    }
    return false;
}

Norton equivalent(const Elem& e, double h)
{
    const double valeur = std::max(e.valeur, 1e-12);
    if (e.kind == Kind::Condensateur) {
        const double g = 1.0 / (kRCondensateur + h / valeur);
        return {g, -g * e.uC};
    }
    if (h <= 0.0) return {0.0, e.iL};
    const double g = 1.0 / (e.valeur2 + valeur / h);
    return {g, g * valeur / h * e.iL};
}

constexpr double kFuite = 3e-12, kAttache = 1e-3;

// Un circuit que rien ne relie au 0 V (le second d'un relais ou d'un transformateur) a
// pour origine la borne − de son premier générateur. Rend ces bornes : les attacher au
// 0 V n'y fait passer aucun courant.
std::vector<int> circuitsSepares(const Circuit& c, int ref)
{
    const int n = c.net.nbNoeuds;
    std::vector<int> parent(n + 1);                  // n : le 0 V
    for (int k = 0; k <= n; ++k) parent[k] = k;
    auto racine = [&](int x) { while (parent[x] != x) x = parent[x] = parent[parent[x]]; return x; };
    auto unir = [&](int a, int b) { parent[racine(a < 0 ? n : a)] = racine(b < 0 ? n : b); };
    if (ref >= 0) unir(ref, -1);
    for (const Elem& e : c.elems) {
        if (e.na < 0) continue;
        if (e.kind == Kind::Boitier) {
            for (const Branche& b : branches(e)) unir(b.p < 0 ? -1 : e.noeuds[b.p], b.q < 0 ? -1 : e.noeuds[b.q]);
            if (e.modele == Modele::Transformateur) { unir(e.noeuds[0], e.noeuds[1]); unir(e.noeuds[2], e.noeuds[3]); }
            continue;
        }
        if (e.kind == Kind::EntreeLogique || e.kind == Kind::Porte || e.kind == Kind::Non || e.kind == Kind::Aop) unir(e.nc >= 0 ? e.nc : e.nb, -1);
        if (e.kind == Kind::Porte || e.kind == Kind::Non) { unir(e.na, -1); unir(e.nb, -1); }
        if (e.kind == Kind::Porte || e.kind == Kind::Non || e.kind == Kind::Aop) continue;
        unir(e.na, e.nb);
        if (e.nc >= 0) unir(e.na, e.nc);
    }
    std::vector<int> v;
    for (const Elem& e : c.elems)
        if (estGenerateur(e.kind) && e.na >= 0 && racine(e.na) != racine(n)) { v.push_back(e.na); unir(e.na, -1); }
    return v;
}

bool passe(Circuit& c, Diagnostic& diag, double rSecours, double h)
{
    const int nbNoeuds = c.net.nbNoeuds;
    c.net.potentiel.resize(nbNoeuds, 0.0);

    // Électronique : la référence est la masse. Sans masse ni générateur, tous les
    // nœuds sont inconnus et les potentiels se comptent depuis un 0 V sous-entendu.
    const bool elec = electronique(c);
    int ref = 0;
    std::vector<int> piles;
    for (std::size_t k = 0; k < c.elems.size(); ++k)
        if (generateurActif(c.elems[k])) piles.push_back((int)k);
    if (elec) ref = c.net.masse;
    else if (!piles.empty()) ref = c.elems[piles[0]].na;

    auto resistanceInterne = [&](const Elem& e) {
        const double r = resistanceInterneDeclaree(e);
        return (r > 1e-9) ? r : rSecours;
    };

    // Une pile de résistance interne nulle est une source de tension idéale :
    // elle réclame une inconnue de branche. Avec r > 0, l'équivalent de Norton
    // suffit et le système reste plus petit.
    std::vector<int> pilesIdeales;
    for (int k : piles)
        if (resistanceInterne(c.elems[k]) <= 1e-9) pilesIdeales.push_back(k);

    const int nNode = ref < 0 ? nbNoeuds : nbNoeuds - 1;
    const int nSrc  = (int)pilesIdeales.size();
    const int n     = nNode + nSrc;
    diag.taille = n;
    if (n <= 0) {
        // Un seul nœud : le générateur est relié à lui-même par un fil, rien
        // d'autre. Aucun système à résoudre, seulement sa résistance interne.
        for (int k : piles) {
            Elem& e = c.elems[k];
            e.u = 0.0;
            e.i = fem(e, h) / resistanceInterne(e);
            e.p = 0.0;
        }
        return true;
    }

    auto idx = [&](int noeud) {
        if (noeud < 0 || noeud == ref) return -1;
        return (ref < 0 || noeud < ref) ? noeud : noeud - 1;
    };

    const std::vector<int> attaches = circuitsSepares(c, ref);

    std::vector<double> A, rhs, x;
    bool convergence = false;

    for (int iter = 0; iter < (elec ? 200 : 60) && !convergence; ++iter) {
        diag.iterations = iter + 1;
        A.assign((std::size_t)n * n, 0.0);
        rhs.assign(n, 0.0);

        auto stampG = [&](int na, int nb, double g) {
            // Un dipôle bouclé sur un seul nœud (un fil posé en l'air) ne
            // porte aucune équation. L'estampiller ajouterait puis retirerait
            // g sur la diagonale, et l'arrondi de ce va-et-vient effacerait
            // la conductance de fuite : matrice singulière pour un simple fil.
            if (na == nb) return;
            const int ia = idx(na), ib = idx(nb);
            if (ia >= 0) A[(std::size_t)ia * n + ia] += g;
            if (ib >= 0) A[(std::size_t)ib * n + ib] += g;
            if (ia >= 0 && ib >= 0) {
                A[(std::size_t)ia * n + ib] -= g;
                A[(std::size_t)ib * n + ia] -= g;
            }
        };
        // Source de courant : `courant` ampères injectés dans na, repris en nb.
        auto stampI = [&](int na, int nb, double courant) {
            const int ia = idx(na), ib = idx(nb);
            if (ia >= 0) rhs[ia] += courant;
            if (ib >= 0) rhs[ib] -= courant;
        };

        // Conductance de fuite sur chaque nœud : un montage inachevé comporte
        // toujours des nœuds flottants, et sans elle la matrice serait
        // singulière alors que la réponse physique (aucun courant) est claire.
        // Elle l'emporte sur un interrupteur ouvert : comme dans Crocodile Clips, un
        // fil en l'air est donc à 0 V, et non à mi-chemin entre ses voisins.
        for (int i = 0; i < nNode; ++i) A[(std::size_t)i * n + i] += kFuite;
        for (int nd : attaches) if (idx(nd) >= 0) A[(std::size_t)idx(nd) * n + idx(nd)] += kAttache;

        for (const Elem& e : c.elems) {
            if (e.na < 0 || e.nb < 0) continue;
            if (e.kind == Kind::Boitier) {
                auto nd = [&](int k) { return k < 0 ? -1 : e.noeuds[k]; };
                for (const Branche& b : branches(e)) {
                    stampG(nd(b.p), nd(b.q), b.g);
                    stampI(nd(b.p), nd(b.q), -b.j);
                }
                if (e.modele == Modele::Transformateur) {      // i = g × (U1/n − U2), et I1 = I2/n
                    const double w[] = {1.0 / e.valeur, -1.0 / e.valeur, -1.0, 1.0};
                    for (int p = 0; p < 4; ++p)
                        for (int q = 0; q < 4; ++q)
                            if (idx(nd(p)) >= 0 && idx(nd(q)) >= 0) A[(std::size_t)idx(nd(p)) * n + idx(nd(q))] += w[p] * w[q] / kRTransfo;
                }
                continue;
            }
            if (generateurActif(e)) {
                const double r = resistanceInterne(e);
                if (r > 1e-9) {                     // Norton : E/r en parallèle sur 1/r
                    const double g = 1.0 / r;
                    stampG(e.na, e.nb, g);
                    stampI(e.nb, e.na, fem(e, h) * g);  // courant sortant de la borne +
                }
                continue;                               // sinon : inconnue de branche, plus bas
            }
            // Courant commandé : g × (V(p) − V(m)) ampères de na vers nb.
            auto stampCommande = [&](int na, int nb, int p, int m, double g) {
                for (int sens : {1, -1}) {
                    const int l = idx(sens > 0 ? na : nb);
                    if (l < 0) continue;
                    if (idx(p) >= 0) A[(std::size_t)l * n + idx(p)] += sens * g;
                    if (idx(m) >= 0) A[(std::size_t)l * n + idx(m)] -= sens * g;
                }
            };
            // Sortie d'un composant alimenté à part : une tension, comptée depuis la masse.
            auto stampSortie = [&](int nd, double volts) {
                const double rs = sortieResistance(e);
                stampG(nd, -1, 1.0 / rs);
                stampI(nd, -1, volts / rs);
            };
            switch (e.kind) {
            case Kind::Masse: case Kind::SortieLogique: case Kind::Point: break;
            case Kind::EntreeLogique: stampSortie(e.na, e.ferme ? e.valeur : 0.0); break;
            case Kind::Porte:
                stampG(e.na, -1, 1.0 / kREntree);
                stampG(e.nb, -1, 1.0 / kREntree);
                stampSortie(e.nc, e.etat ? niveauHaut(e) : 0.0);
                break;
            case Kind::Non:
                stampG(e.na, -1, 1.0 / kREntree);
                stampSortie(e.nb, e.etat ? niveauHaut(e) : 0.0);
                break;
            case Kind::Aop:
                if (e.etat == 0) {
                    stampG(e.nc, -1, 1.0 / kRSortie);
                    stampCommande(-1, e.nc, e.nb, e.na, kGainAop / kRSortie);
                } else {
                    stampSortie(e.nc, e.etat > 0 ? e.valeur : e.valeur2);
                }
                break;
            case Kind::Potentiometre:
                stampG(e.na, e.nc, 1.0 / pisteHaute(e));
                stampG(e.nc, e.nb, 1.0 / pisteBasse(e));
                break;
            case Kind::Inverseur:
                stampG(e.na, e.nb, 1.0 / (e.ferme ? kRFil : kROuvert));
                stampG(e.na, e.nc, 1.0 / (e.ferme ? kROuvert : kRFil));
                break;
            case Kind::Transistor: {
                if (e.etat == 0 || e.grillee) { stampG(e.na, e.nb, 1.0 / kROuvert); break; }
                const double s = variante(e) ? -1.0 : 1.0;      // PNP : mêmes équations, tensions et courants inversés
                const double g = 1.0 / kRBase;
                stampG(e.nc, e.nb, g);
                stampI(e.nc, e.nb, s * kSeuilBase * g);
                if (e.etat == 1) {
                    stampCommande(e.na, e.nb, e.nc, e.nb, e.valeur * g);
                    stampI(e.na, e.nb, s * e.valeur * kSeuilBase * g);
                } else {
                    stampG(e.na, e.nb, 1.0 / kRSaturation);
                    stampI(e.na, e.nb, s * kVSaturation / kRSaturation);
                }
                break;
            }
            case Kind::Diode:
            case Kind::Del: {
                if (delPassante(e)) {
                    // Seuil modélisé en source de Norton : i = (u − Useuil)/Ron,
                    // donc Useuil/Ron ampères injectés du côté de l'anode.
                    const double g = 1.0 / e.rEff;
                    stampG(e.na, e.nb, g);
                    stampI(e.na, e.nb, seuilDiode(e) * g);
                } else {
                    stampG(e.na, e.nb, 1.0 / (e.grillee ? kROuvert : kRBloquee));
                }
                break;
            }
            case Kind::Condensateur:
            case Kind::Bobine: {
                const Norton eq = equivalent(e, h);
                stampG(e.na, e.nb, eq.g + (e.kind == Kind::Bobine ? 1.0 / kRFuiteBobine : 0.0));
                stampI(e.na, e.nb, -eq.j);
                break;
            }
            default:
                stampG(e.na, e.nb, 1.0 / resistanceModele(e));
                break;
            }
        }

        for (int s = 0; s < nSrc; ++s) {
            const Elem& e = c.elems[pilesIdeales[s]];
            const int ligne = nNode + s;
            const int ip = idx(e.nb);   // borne +
            const int in = idx(e.na);   // borne −
            if (ip >= 0) { A[(std::size_t)ip * n + ligne] += 1.0; A[(std::size_t)ligne * n + ip] += 1.0; }
            if (in >= 0) { A[(std::size_t)in * n + ligne] -= 1.0; A[(std::size_t)ligne * n + in] -= 1.0; }
            rhs[ligne] = fem(e, h);
        }

        x = rhs;
        if (!resoudreSysteme(A, x, n)) return false;

        auto potentiel = [&](int noeud) { const int i = idx(noeud); return i < 0 ? 0.0 : x[i]; };

        double ecartMax = 0.0;
        if (elec) {
            bool change = false;
            if (!reglerPortes(c, potentiel, change)) diag.instable = true;
            if (change) ecartMax = 1.0;
        }
        int srcCourant = 0;
        Elem* aBasculer = nullptr;
        int nouvelEtat = 0;
        auto rang = [&](const Elem* e) { return (std::size_t)(e - c.elems.data() + iter) % c.elems.size(); };
        for (Elem& e : c.elems) {
            if (e.na < 0 || e.nb < 0) continue;
            e.u = potentiel(e.na) - (nbBornes(e.kind) == 1 ? 0.0 : potentiel(e.nb));
            if (e.kind == Kind::Boitier) {
                e.iPattes.assign(e.noeuds.size(), 0.0);
                auto v = [&](int k) { return k < 0 ? 0.0 : potentiel(e.noeuds[k]); };
                for (const Branche& b : branches(e)) {
                    const double i = b.g * (v(b.p) - v(b.q)) + b.j;
                    if (b.p >= 0) e.iPattes[b.p] += i;
                    if (b.q >= 0) e.iPattes[b.q] -= i;
                }
                if (e.modele == Modele::Transformateur) {
                    const double i2 = ((v(0) - v(1)) / e.valeur - (v(2) - v(3))) / kRTransfo;
                    e.iPattes = {i2 / e.valeur, -i2 / e.valeur, -i2, i2};
                }
                e.i = e.iPattes[0];
                e.p = 0.0;
                for (std::size_t k = 0; k < e.noeuds.size(); ++k) e.p += v((int)k) * e.iPattes[k];
                continue;
            }
            if (nbBornes(e.kind) == 3 || e.kind == Kind::Non || nbBornes(e.kind) == 1) {
                const double va = potentiel(e.na), vb = potentiel(e.nb), vc = e.nc >= 0 ? potentiel(e.nc) : 0.0;
                e.i = e.ic = e.rEff = 0.0;
                int etat = e.etat;
                switch (e.kind) {
                case Kind::EntreeLogique: e.i = (va - (e.ferme ? e.valeur : 0.0)) / kRSortie; break;
                case Kind::Potentiometre:
                    e.i = (va - vc) / pisteHaute(e);
                    e.ic = (vc - vb) / pisteBasse(e) - e.i;
                    break;
                case Kind::Inverseur:
                    e.i = (va - (e.ferme ? vb : vc)) / kRFil;
                    e.ic = e.ferme ? 0.0 : -e.i;
                    break;
                case Kind::Porte: e.ic = (vc - (e.etat ? niveauHaut(e) : 0.0)) / sortieResistance(e); break;
                case Kind::Non:   e.i  = -(vb - (e.etat ? niveauHaut(e) : 0.0)) / sortieResistance(e); break;
                case Kind::Aop: {
                    const double voulu = kGainAop * (vb - va);
                    e.ic = (vc - (etat == 0 ? voulu : etat > 0 ? e.valeur : e.valeur2)) / kRSortie;
                    // On repasse toujours par le régime linéaire : c'est lui qui dit où est l'équilibre.
                    const int vise = voulu > e.valeur ? 1 : voulu < e.valeur2 ? -1 : 0;
                    etat = (etat == 0 || vise == etat) ? vise : 0;
                    break;
                }
                case Kind::Transistor: {
                    if (e.grillee) { etat = 0; break; }
                    const double s = variante(e) ? -1.0 : 1.0;
                    const double ib = (s * (vc - vb) - kSeuilBase) / kRBase, uce = s * (va - vb);
                    if (etat > 0) {
                        e.ic = s * ib;
                        e.i = s * (etat == 1 ? e.valeur * ib : (uce - kVSaturation) / kRSaturation);
                    }
                    if (ib <= 0.0)                                          etat = 0;
                    else if (etat == 0)                                     etat = 1;
                    else if (etat == 1 && uce < kVSaturation)               etat = 2;
                    else if (etat == 2 && s * e.i > e.valeur * ib * (1 + 1e-9)) etat = 1;
                    break;
                }
                default: break;
                }
                if (etat != e.etat) {
                    ecartMax = 1.0;
                    // Les transistors changent d'état chacun leur tour : ensemble, deux
                    // étages qui se commandent oscilleraient sans fin.
                    if (e.kind != Kind::Transistor) e.etat = etat;
                    else if (!aBasculer || rang(&e) < rang(aBasculer)) { aBasculer = &e; nouvelEtat = etat; }
                }
                e.p = (va - vb) * e.i + (vc - vb) * e.ic;
                continue;
            }

            if (generateurActif(e)) {
                const double r = resistanceInterne(e);
                if (r > 1e-9) e.i = (fem(e, h) + e.u) / r;   // (E − U aux bornes) / r
                else          e.i = -x[nNode + srcCourant++];
            } else if (estDiode(e.kind)) {
                if (delPassante(e)) e.i = (e.u - seuilDiode(e)) / e.rEff;
                else                e.i = e.u / (e.grillee ? kROuvert : kRBloquee);
            } else if (e.kind == Kind::Condensateur || e.kind == Kind::Bobine) {
                const Norton eq = equivalent(e, h);
                e.i = eq.g * e.u + eq.j;
            } else {
                e.i = e.u / resistanceModele(e);
            }
            e.p = e.u * e.i;

            if (e.kind == Kind::Lampe && !e.grillee && e.calibre != 1.0) {
                // Au premier tour, la lampe est encore froide : le courant
                // calculé est celui de l'allumage, pas celui du régime établi.
                // Il faut donc forcer un tour de plus, sinon on déclarerait la
                // convergence sur l'appel de courant — et la lampe grillerait
                // à chaque mise sous tension.
                const bool premiere = (e.rEff <= 0);
                const double cible = resistanceLampe(e.valeur, e.valeur2, std::fabs(e.p));
                const double avant = premiere ? cible : e.rEff;
                const double neuf  = 0.5 * avant + 0.5 * cible;   // amortissement
                ecartMax = premiere ? 1.0
                                    : std::max(ecartMax, std::fabs(neuf - avant) / std::max(1.0, avant));
                e.rEff = neuf;
            } else if (estDiode(e.kind) && !e.grillee) {
                // Modèle linéaire par morceaux : passante tant que le courant
                // reste positif, bloquée tant que la tension n'atteint pas le seuil.
                const bool avant = delPassante(e);
                const bool apres = avant ? (e.i > 0) : (e.u > seuilDiode(e));
                e.rEff = apres ? kRDelPassante : kROuvert;
                if (apres != avant) ecartMax = 1.0;               // l'état a basculé
            } else {
                e.rEff = resistanceModele(e);
            }
        }
        if (aBasculer) aBasculer->etat = nouvelEtat;
        convergence = (ecartMax < 1e-5);
        c.net.potentiel.assign(nbNoeuds, 0.0);
        for (int nd = 0; nd < nbNoeuds; ++nd) c.net.potentiel[nd] = potentiel(nd) - (c.net.masse >= 0 ? potentiel(c.net.masse) : 0.0);
    }
    if (elec && !convergence) diag.instable = true;
    return true;
}

// Une passe, avec les secours prévus pour les piles court-circuitées.
bool passeSimple(Circuit& c, Diagnostic& diag, double h)
{
    // Un générateur dont les deux bornes tombent sur le même nœud est
    // court-circuité : plus aucune équation ne le tient. On lui prête sa
    // résistance interne réelle plutôt que de rendre « circuit impossible ».
    for (const Elem& e : c.elems)
        if (generateurActif(e) && e.na == e.nb && resistanceInterneDeclaree(e) <= 1e-9)
            return passe(c, diag, kRSecours, h);
    return passe(c, diag, 0.0, h) || passe(c, diag, kRSecours, h);   // seconde chance : piles réelles
}

// Relais, compteurs, 555 : chaque changement d'état en appelle un nouveau calcul,
// jusqu'à ce que plus rien ne bouge.
bool passeAvecSecours(Circuit& c, Diagnostic& diag, double h)
{
    for (int tour = 0; tour < 60; ++tour) {
        if (!passeSimple(c, diag, h)) return false;
        if (!evoluer(c)) return true;
    }
    diag.instable = true;
    return true;
}

} // namespace

double resistanceEntre(const Circuit& c, int na, int nb)
{
    if (na < 0 || nb < 0 || na == nb || c.net.nbNoeuds < 2) return 0.0;

    // Réseau passif : une pile éteinte est un simple morceau de fil (sa f.é.m.
    // tombe à zéro, il ne reste que sa résistance interne).
    const int ref = na;
    const int n = c.net.nbNoeuds - 1;
    auto idx = [&](int noeud) {
        if (noeud < 0 || noeud == ref) return -1;
        return noeud < ref ? noeud : noeud - 1;
    };

    std::vector<double> A((std::size_t)n * n, 0.0), x(n, 0.0);
    auto stampG = [&](int p, int q, double g) {
        if (p == q) return;                    // voir passe() : dipôle bouclé sur un nœud
        const int ia = idx(p), ib = idx(q);
        if (ia >= 0) A[(std::size_t)ia * n + ia] += g;
        if (ib >= 0) A[(std::size_t)ib * n + ib] += g;
        if (ia >= 0 && ib >= 0) {
            A[(std::size_t)ia * n + ib] -= g;
            A[(std::size_t)ib * n + ia] -= g;
        }
    };

    for (int i = 0; i < n; ++i) A[(std::size_t)i * n + i] += 1e-12;
    for (const Elem& e : c.elems) {
        if (e.na < 0 || e.nb < 0) continue;
        if (e.kind == Kind::Potentiometre || e.kind == Kind::Inverseur) {
            const bool poti = e.kind == Kind::Potentiometre;
            stampG(e.na, e.nc, 1.0 / (poti ? pisteHaute(e) : e.ferme ? kROuvert : kRFil));
            stampG(poti ? e.nc : e.na, e.nb, 1.0 / (poti ? pisteBasse(e) : e.ferme ? kRFil : kROuvert));
            continue;
        }
        if (estElectronique(e.kind)) continue;
        double r;
        if (e.kind == Kind::Pile)
            r = (e.valeur2 > 1e-9) ? e.valeur2 : kRFil;
        else if (e.kind == Kind::Multimetre)
            r = kROuvert;                      // l'appareil ne se mesure pas lui-même
        else
            r = resistanceModele(e);
        stampG(e.na, e.nb, 1.0 / r);
    }

    // 1 ampère injecté dans nb, repris en na : la tension lue vaut la résistance.
    const int ib = idx(nb);
    if (ib < 0) return 0.0;
    x[ib] = 1.0;
    if (!resoudreSysteme(A, x, n)) return kROuvert;
    return std::fabs(x[ib]);
}

namespace {

// Un calcul complet suivi de sa lecture pédagogique. Rend vrai si une
// protection vient de s'ouvrir (disjoncteur, fusible, lampe ou DEL qui
// grille) : le montage a changé, il faut le recalculer.
//
// `aussitot` : on vient de toucher au montage. Un condensateur ou une bobine
// donne alors un pic trop bref pour griller quoi que ce soit ; ce qu'il alimente
// n'est jugé qu'après le premier pas de temps, si le courant dure.
bool resoudreUneFois(Circuit& c, Diagnostic& diag, bool aussitot)
{
    for (Elem& e : c.elems) { e.u = e.i = e.ic = e.p = 0; e.allume = false; }
    diag.instable = false;
    diag.boucleFermee = diag.courtCircuit = diag.singulier = false;
    diag.branchement.clear();
    bool coupure = false;

    if (c.net.nbNoeuds >= 1 && !passeAvecSecours(c, diag, 0.0)) {
        diag.singulier = true;
        diag.messages.push_back("Ce montage ne peut pas être résolu : vérifie qu'aucun dipôle n'est posé deux fois au même endroit.");
    }

    auto picDeCourant = [&](const Elem& e) {
        if (!aussitot) return false;
        for (const Elem& x : c.elems)
            if ((x.kind == Kind::Condensateur || x.kind == Kind::Bobine) && std::fabs(x.i) > 0.5 * std::fabs(e.i)) return true;
        return false;
    };

    // Lecture pédagogique du résultat.
    for (Elem& e : c.elems) {
        if (std::fabs(e.i) > 1e-6) diag.boucleFermee = true;

        if (e.kind == Kind::Lampe && !e.grillee) {
            e.allume = std::fabs(e.p) > 0.02 * std::max(1e-9, e.valeur2);
            if (std::fabs(e.u) > kSurtensionLampe * e.valeur && !picDeCourant(e)) {
                e.grillee = true;
                e.allume  = false;
                coupure   = true;
                diag.messages.push_back(e.nom + " a grillé : elle a reçu " + fmtTension(std::fabs(e.u)) +
                                        " alors qu'elle est prévue pour " + fmtTension(e.valeur) + ".");
            }
        }
        if (e.kind == Kind::Buzzer) e.allume = std::fabs(e.u) >= kUBuzzer;
        if (e.kind == Kind::SortieLogique) e.allume = e.u > (e.valeur2 > 0 ? e.valeur2 * 0.5 : kSeuilLogique);
        if (e.kind == Kind::Transistor && !e.grillee && std::fabs(e.ic) > kIBaseMax && !picDeCourant(e)) {
            e.grillee = true;
            coupure   = true;
            diag.messages.push_back(e.nom + " a grillé : il faut une résistance de plusieurs kilo-ohms pour limiter le courant dans sa base.");
        }
        if (e.kind == Kind::Aop && std::fabs(e.ic) > kIAopMax)
            diag.messages.push_back(e.nom + " débite " + fmtIntensite(std::fabs(e.ic)) + " : un vrai amplificateur opérationnel ne peut pas en fournir autant.");
        if (estDiode(e.kind) && !e.grillee) {
            e.allume = e.i > 1e-4;
            if (e.i > e.valeur2 && !picDeCourant(e)) {
                e.grillee = true;
                e.allume  = false;
                coupure   = true;
                diag.messages.push_back(e.nom + " a grillé : une diode demande une résistance de protection en série.");
            }
        }
        if (e.kind == Kind::Fusible && !e.grillee && std::fabs(e.i) > e.valeur && !picDeCourant(e)) {
            e.grillee = true;
            coupure   = true;
            diag.messages.push_back(e.nom + " a fondu : " + fmtIntensite(std::fabs(e.i)) + " pour un fusible de " +
                                    fmtIntensite(e.valeur) + ". Il a ouvert le circuit et protégé les autres dipôles.");
        }
        if (e.kind == Kind::Prise && !e.grillee && std::fabs(e.i) > e.valeur2 && !picDeCourant(e)) {
            e.grillee = true;
            coupure   = true;
            const bool courtCircuit = std::fabs(e.i) > 10.0 * e.valeur2;
            diag.messages.push_back(
                "Disjoncteur de " + e.nom + " déclenché : " +
                (courtCircuit ? std::string("court-circuit") : fmtIntensite(std::fabs(e.i))) +
                " pour un calibre de " + fmtIntensite(e.valeur2) +
                (courtCircuit ? ". Sans lui, les fils chaufferaient jusqu'à l'incendie."
                              : ". Trop d'appareils en marche : il coupe avant que les fils ne chauffent."));
        }
        if (e.kind == Kind::Multimetre) {
            if (e.grillee) {
                e.lecture = 0.0;
                e.depassement = false;
            } else {
                switch (e.mode) {
                case ModeMultimetre::Tension:    e.lecture = std::fabs(e.u); break;
                case ModeMultimetre::Intensite:  e.lecture = std::fabs(e.i); break;
                case ModeMultimetre::Resistance: e.lecture = resistanceEntre(c, e.na, e.nb); break;
                }
                // « 1. » : le calibre choisi est trop petit, il faut passer au
                // calibre supérieur. C'est la manipulation du TP 4e ch.7.
                e.depassement = (e.lecture > e.calibre);

                const double fusible = (e.borne == BorneMultimetre::DixAmperes) ? kIFusible : kIFusibleMilli;
                const bool enShunt = (e.borne == BorneMultimetre::DixAmperes ||
                                      e.mode == ModeMultimetre::Intensite);
                if (enShunt && std::fabs(e.i) > fusible && !picDeCourant(e)) {
                    e.grillee = true;
                    coupure   = true;
                    e.lecture = 0.0;
                    diag.messages.push_back(
                        e.nom + " : fusible fondu. Un ampèremètre se branche EN SÉRIE ; "
                                "en dérivation il court-circuite le dipôle.");
                }
                if (e.mode == ModeMultimetre::Tension && e.borne == BorneMultimetre::DixAmperes) {
                    diag.messages.push_back(
                        e.nom + " : sélecteur sur V mais cordon rouge sur la borne 10 A — "
                                "le shunt court-circuite le dipôle mesuré.");
                }
                if (e.mode == ModeMultimetre::Resistance && std::fabs(e.u) > 0.1) {
                    diag.messages.push_back(
                        e.nom + " : un ohmmètre se branche HORS CIRCUIT, courant coupé. "
                                "La valeur affichée ne veut rien dire.");
                }
            }
        }

        if (e.kind == Kind::Amperemetre && !e.grillee && std::fabs(e.i) > kIFusible && !picDeCourant(e)) {
            e.grillee = true;
            coupure   = true;
            diag.messages.push_back(e.nom + " : fusible fondu. Un ampèremètre se branche EN SÉRIE avec un récepteur ; "
                                            "en dérivation il court-circuite le dipôle.");
        }
    }

    // Une protection vient de s'ouvrir : le courant qu'on lit n'existe déjà
    // plus. Accuser la pile ferait oublier la vraie cause, on recalcule d'abord.
    if (coupure) return true;

    const bool elec = electronique(c);
    for (std::size_t k = 0; k < c.elems.size(); ++k) {
        const Elem& e = c.elems[k];
        if (!elec && estVoltmetre(e) && !(e.kind == Kind::Multimetre && e.mode == ModeMultimetre::Resistance) &&
            std::fabs(e.u) > 0.1 && enSerieAvecUnRecepteur(c, (int)k))
            diag.branchement = e.nom + " est branché en série : il ne laisse presque pas passer le courant. "
                                       "Un voltmètre se branche EN DÉRIVATION, aux bornes du dipôle.";
        if (estAmperemetre(e) && !e.grillee && std::fabs(e.i) > 1e-6)
            for (const Elem& r : c.elems)
                if (estRecepteur(r.kind) && !r.grillee &&
                    ((r.na == e.na && r.nb == e.nb) || (r.na == e.nb && r.nb == e.na)))
                    diag.branchement = e.nom + " est en dérivation sur " + r.nom + " : il le court-circuite. "
                                               "Un ampèremètre se branche EN SÉRIE.";

        if (e.kind == Kind::Boitier && e.modele == Modele::Source && std::fabs(e.i) > kSeuilCourtCircuit && !picDeCourant(e)) {
            diag.courtCircuit = true;
            diag.messages.push_back("Court-circuit : une alimentation de " + fmtTension(e.valeur) + " débite " + fmtIntensite(std::fabs(e.i)) + ".");
        }
        if (e.kind == Kind::Pile && std::fabs(e.i) > kSeuilCourtCircuit && !picDeCourant(e)) {
            diag.courtCircuit = true;
            diag.messages.push_back("Court-circuit : " + e.nom + " débite " + fmtIntensite(std::fabs(e.i)) +
                                    ". Ne jamais relier directement le + au − d'une pile.");
        }
    }
    if (dependDuTemps(c)) {
        const std::vector<char> secteur = surSecteur(c);
        for (std::size_t k = 0; k < c.elems.size(); ++k)
            if (estDynamique(c.elems[k].kind) && secteur[k])
                diag.branchement = c.elems[k].nom + " est branché sur le secteur : CrocElec n'y calcule pas l'effet du courant "
                                                    "alternatif. Utilise une pile ou un GBF.";
    }
    if (diag.instable)
        diag.messages.push_back("Ce montage n'a pas d'état stable : une sortie revient sur sa propre entrée et la contredit.");
    if (!diag.branchement.empty()) diag.messages.push_back(diag.branchement);
    return false;
}

} // namespace

double puissanceFournie(const Circuit& c)
{
    // Convention de Elem : pour un générateur qui débite, le courant entre
    // par la borne − (a) et ressort par la borne + (b), donc u × i < 0.
    double p = 0.0;
    for (const Elem& e : c.elems)
        if (estGenerateur(e.kind)) p -= e.p;
    return p;
}

namespace {

Diagnostic calculer(Circuit& c, bool aussitot)
{
    const auto t0 = std::chrono::steady_clock::now();
    Diagnostic diag;

    // Un disjoncteur qui déclenche ou une lampe qui grille change le montage :
    // on le recalcule aussitôt, sinon l'élève verrait encore le courant
    // d'avant la coupure. Chaque tour ouvre au moins un dipôle : la boucle s'arrête forcément.
    for (std::size_t tour = 0; tour <= c.elems.size(); ++tour)
        if (!resoudreUneFois(c, diag, aussitot)) break;

    // Les tours successifs répètent les avertissements permanents (ohmmètre
    // alimenté…) : on n'en garde qu'un exemplaire.
    std::vector<std::string> uniques;
    for (const std::string& m : diag.messages)
        if (std::find(uniques.begin(), uniques.end(), m) == uniques.end()) uniques.push_back(m);
    diag.messages.swap(uniques);

    const auto t1 = std::chrono::steady_clock::now();
    diag.dureeMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return diag;
}

} // namespace

double femGbf(const Elem& e, double h)
{
    double x = e.phase + e.valeur2 * h;
    x -= std::floor(x);
    switch (formeGbf(e)) {
    case 2:  return x < 0.5 ? e.valeur : -e.valeur;
    case 3:  return e.valeur * (x < 0.25 ? 4.0 * x : x < 0.75 ? 2.0 - 4.0 * x : 4.0 * x - 4.0);
    case 4: {                // un son de voix : une somme de sinus, qui se répète
        double s = 0;
        for (int k : {1, 2, 3, 5, 8}) s += std::sin(6.283185307179586 * k * x + 0.7 * k) / (k == 3 ? 1.5 : k);
        return e.valeur * s / 2.2;
    }
    default: return e.valeur * std::sin(6.283185307179586 * x);
    }
}

Diagnostic resoudre(Circuit& c)
{
    c.construireNetlist();
    return calculer(c, true);
}

Diagnostic avancer(Circuit& c, double dt)
{
    // L'état du montage : tension d'un condensateur, intensité d'une bobine,
    // et avancement des GBF.
    std::vector<int> dyn;
    for (int k = 0; k < (int)c.elems.size(); ++k)
        if (estDynamique(c.elems[k]) && !estMecanique(c.elems[k])) dyn.push_back(k);
    const std::size_t nb = dyn.size();
    auto etat = [&](std::size_t n) -> double& {
        Elem& e = c.elems[dyn[n]];
        return e.kind == Kind::Condensateur ? e.uC : e.kind == Kind::Bobine ? e.iL : e.phase;
    };
    auto lire = [&]() {
        std::vector<double> v;
        for (std::size_t n = 0; n < nb; ++n) v.push_back(etat(n));
        for (const Elem& e : c.elems) if (e.kind == Kind::Boitier) { v.push_back(e.etat); v.push_back(e.horloge); }
        return v;
    };
    auto fixer = [&](const std::vector<double>& v) {
        for (std::size_t n = 0; n < nb; ++n) etat(n) = v[n];
        std::size_t n = nb;
        for (Elem& e : c.elems) if (e.kind == Kind::Boitier) { e.etat = (int)v[n++]; e.horloge = (int)v[n++]; }
    };

    Diagnostic ignore;
    auto pas = [&](double h) {
        if (!passeAvecSecours(c, ignore, h)) return false;
        for (int k : dyn) {
            Elem& e = c.elems[k];
            if (e.kind == Kind::Gbf)         e.phase += e.valeur2 * h;
            else if (e.kind == Kind::Boitier) { e.phase += e.valeur2 * h; e.phase -= std::floor(e.phase); }
            else if (e.kind == Kind::Bobine) e.iL = e.i;
            // Bornes reliées par un fil : il se décharge aussitôt.
            else e.uC = (e.na == e.nb) ? 0.0 : e.uC + e.i * h / std::max(e.valeur, 1e-12);
        }
        return true;
    };

    // Chaque pas est fait deux fois, d'un coup puis en deux moitiés. L'écart
    // donne l'erreur, dont on déduit la taille du pas ; il sert aussi à la
    // corriger (extrapolation de Richardson, précise au second ordre et stable
    // même quand la constante de temps est bien plus courte que le pas).
    const double hMini = dt / 256.0;
    double h = dt, reste = dt;
    double hMaxi = dt;                       // ne sauter aucune impulsion d'horloge
    for (int k : dyn) if (c.elems[k].kind == Kind::Boitier) hMaxi = std::min(hMaxi, std::max(0.2 / std::max(c.elems[k].valeur2, 1e-3), dt / 1000.0));
    int nbPas = 0;
    while (nb > 0 && reste > 1e-9 * dt) {
        h = std::min({h, reste, hMaxi});
        const std::vector<double> v0 = lire();
        if (!pas(h)) break;
        const std::vector<double> v1 = lire();
        fixer(v0);
        if (!pas(h * 0.5) || !pas(h * 0.5)) { fixer(v0); break; }
        std::vector<double> v2 = lire();
        bool precis = true;
        for (std::size_t n = 0; n < nb; ++n) {
            const Kind k = c.elems[dyn[n]].kind;
            if (k == Kind::Gbf || k == Kind::Boitier) continue;
            const double absolue = (k == Kind::Bobine) ? 1e-6 : 2e-4;      // A, ou V
            const double relative = (k == Kind::Bobine) ? 2e-4 : 5e-5;
            if (std::fabs(v2[n] - v1[n]) > absolue + relative * std::fabs(v2[n])) precis = false;
            v2[n] = 2.0 * v2[n] - v1[n];
        }
        if (!precis && h > hMini) { fixer(v0); h *= 0.5; continue; }
        fixer(v2);
        reste -= h;
        h *= 2.0;
        ++nbPas;
    }
    for (int k : dyn) c.elems[k].phase -= std::floor(c.elems[k].phase);
    mouvoir(c, dt);
    Diagnostic diag = calculer(c, false);
    diag.pas = nbPas;
    return diag;
}

} // namespace croc
