// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Boitier.cpp — les composants à bornes quelconques qu'on trouve dans les fichiers de
// Crocodile Clips : relais, 555, compteurs, afficheur… Le solveur n'en voit que des
// conductances (branches) et des changements d'état (evoluer).
#include "Circuit.h"
#include "Solver.h"

#include <algorithm>
#include <cmath>

namespace croc {

using namespace modele;

namespace {

struct Fiche { const char* nom; const char* aide; };
const Fiche kFiches[] = {
    {"Objet non simulé", "CrocElec le dessine pour que le document reste lisible, mais ne calcule pas son mouvement."},
    {"Texte", "Une légende du montage."},
    {"Cadre", "Un simple cadre."},
    {"Alimentation", "Maintient sa borne à une tension fixe, comptée depuis le 0 V."},
    {"Générateur d'impulsions", "Sa sortie passe de 0 au niveau 1 et recommence, à la fréquence choisie."},
    {"Inverseur", "Relie sa borne commune à l'une ou à l'autre de ses deux positions. Clique-le pour le basculer."},
    {"Inverseur double", "Deux inverseurs commandés par le même levier. Clique-le pour le basculer."},
    {"Interrupteur double", "Deux interrupteurs commandés par le même levier. Clique-le pour le manœuvrer."},
    {"Relais", "Un électroaimant bascule l'inverseur quand sa bobine est alimentée."},
    {"Transformateur", "Change la valeur d'une tension alternative. Il est supposé parfait."},
    {"Thyristor", "Un courant dans sa gâchette le rend conducteur ; il le reste tant que du courant le traverse."},
    {"Circuit 555", "Minuterie : sa sortie monte quand l'entrée de déclenchement passe sous 1/3 de l'alimentation, et redescend quand le seuil atteint 2/3."},
    {"Haut-parleur", "Transforme le courant variable en son. On l'entend entre 16 Hz et 10 kHz."},
    {"Réseau de résistances", "Plusieurs résistances égales dans un seul boîtier : chaque borne est reliée à celle d'en face."},
    {"Afficheur 7 segments", "Huit DEL dans un boîtier. Toutes leurs cathodes sont reliées à la borne du bas."},
    {"Compteur décimal", "Compte de 0 à 9 les impulsions de son horloge, et donne le résultat en binaire."},
    {"Compteur binaire", "Compte de 0 à 15 les impulsions de son horloge, et donne le résultat en binaire."},
    {"Compteur à 10 sorties", "Chaque impulsion d'horloge fait avancer d'un cran la sortie qui est à 1."},
    {"Décodeur", "Met à 1 la sortie dont le numéro est écrit en binaire sur ses entrées."},
    {"Décodeur 7 segments", "Traduit un nombre binaire en chiffre pour l'afficheur."},
    {"Bascule D", "Recopie D sur Q à chaque front montant de l'horloge, et le garde en mémoire."},
    {"Bascule JK", "À chaque front montant : J met Q à 1, K le met à 0, les deux ensemble le changent."},
    {"Bascule RS", "S met Q à 1, R le met à 0 ; sinon Q ne change pas."},
    {"NON-ET à 3 entrées", "Sortie à 0 seulement si les trois entrées sont à 1."},
    {"Force", "Pousse ou tire la tige reliée à elle. Clique sa flèche de gauche ou de droite."},
    {"Masse", "Un chariot qui roule sans frottement. Une force l'accélère : a = F / m. On peut aussi le tirer à la souris."},
    {"Ressort", "Il résiste d'autant plus qu'on le comprime ou qu'on l'étire : F = k x. Son extrémité droite est fixe."},
    {"Chariots", "Deux chariots qui peuvent se heurter. Lance-les à la souris."},
    {"Poulie", "Une masse pend au bout du fil, et tire la tige vers la droite avec son poids."},
    {"Volant", "Une roue lourde : il faut du temps pour la lancer, et pour l'arrêter."},
    {"Engrenage", "Deux roues dentées tournent en sens contraire. La plus petite tourne plus vite."},
    {"Chaîne", "Comme sur un vélo : les deux roues tournent dans le même sens."},
    {"Crémaillère", "Change une rotation en déplacement, ou l'inverse."},
    {"Moteur à vitesse constante", "Il fait tourner son axe à la vitesse choisie, quoi qu'on y accroche."},
    {"Moteur et son axe", "Un moteur électrique dont l'axe entraîne des roues. Plus il force, plus il prend de courant."},
    {"Microrupteur", "Un contact qui se ferme quand sa tige est poussée à fond vers la droite."},
};
static_assert(sizeof kFiches / sizeof kFiches[0] == (std::size_t)Modele::COUNT, "une fiche par modèle");

constexpr double kVSegment = 1.85, kRSegment = 20.0;    // une DEL de l'afficheur
constexpr double kR555 = 12.0, kRDecharge = 10.0;       // sorties du 555
constexpr double kRSource = 1e-3, kRPuce = 17.0;
constexpr double kSeuilGachette = 0.65, kRGachette = 50.0, kIGachette = 2e-4, kIMaintien = 1e-3, kVThyristor = 0.8;

int bitA(int n, int rang) { return (n >> rang) & 1; }

// Segments d'un chiffre, dans l'ordre des sorties du décodeur : d e f g a b c.
bool segmentDuChiffre(int chiffre, int rang)
{
    static const char* eteints[] = {"g", "adefg", "cf", "ef", "ade", "be", "b", "defg", "", "e"};
    if (chiffre > 9) return false;
    const char s = "defgabc"[rang];
    for (const char* p = eteints[chiffre]; *p; ++p) if (*p == s) return false;
    return true;
}

} // namespace

const char* nomModele(Modele m) { return kFiches[std::clamp((int)m, 0, (int)Modele::COUNT - 1)].nom; }
const char* aideModele(Modele m) { return kFiches[std::clamp((int)m, 0, (int)Modele::COUNT - 1)].aide; }

bool pattesCorrectes(const Elem& e)
{
    static const int voulu[] = {-1, 0, 0, 1, -1, 3, 6, 4, 5, 4, 3, 8, 2, -1, 9, 7, 7, 13, 14, 14, 4, 7, 4, 4,
                                1, 2, 1, 1, 1, 2, 4, 4, 4, 1, 3, 3};
    static_assert(sizeof voulu / sizeof voulu[0] == (std::size_t)Modele::COUNT, "un nombre par modèle");
    const int n = (int)e.pattes.size(), m = (int)e.modele;
    if (m < 0 || m >= (int)Modele::COUNT || (n > 0 && e.pattes[0] != Pt{0, 0})) return false;
    if (e.modele == Modele::Horloge) return n == 1 || n == 2;
    return voulu[m] < 0 || voulu[m] == n;
}

// Formes des boîtiers pris dans la barre, en demi-carreaux d'un montage neuf. Les bornes
// sont sur des nombres pairs, donc toujours sur la grille, et deux puces posées côte à
// côte se font face : sorties d'un compteur et entrées d'un décodeur, par exemple.
Elem boitierNeuf(Modele m, int finesse)
{
    struct Forme { Modele modele; double valeur, valeur2; Pt coin1, coin2; std::vector<Pt> bornes; };
    static const std::vector<Forme> formes = {
        {Modele::Source, 9, 0, {-3, -1}, {-1, 1}, {{0, 0}}},
        {Modele::Horloge, 5, 1, {-5, -1}, {-2, 1}, {{0, 0}}},
        {Modele::InverseurDouble, 0, 0, {2, -3}, {6, 9}, {{0, 0}, {8, -2}, {8, 2}, {0, 6}, {8, 4}, {8, 8}}},
        {Modele::InterrupteurDouble, 0, 0, {2, -1}, {6, 5}, {{0, 0}, {8, 0}, {0, 4}, {8, 4}}},
        {Modele::Relais, 100, 4, {-1, 2}, {9, 6}, {{0, 0}, {0, 8}, {6, 0}, {8, 8}, {4, 8}}},
        {Modele::Transformateur, 10, 0, {0, 2}, {4, 6}, {{0, 0}, {0, 8}, {4, 0}, {4, 8}}},
        {Modele::Thyristor, 0, 0, {-2, 2}, {2, 6}, {{0, 0}, {-4, 4}, {0, 8}}},
        {Modele::Ne555, 0, 0, {-6, 2}, {2, 10}, {{0, 0}, {-4, 0}, {-8, 4}, {-8, 6}, {-8, 8}, {-4, 12}, {0, 12}, {4, 6}}},
        {Modele::HautParleur, 8, 0, {2, -1}, {6, 3}, {{0, 0}, {0, 2}}},
        {Modele::Reseau, 220, 0, {2, -1}, {6, 15}, {{0, 0}, {0, 2}, {0, 4}, {0, 6}, {0, 8}, {0, 10}, {0, 12}, {0, 14},
                                                   {8, 14}, {8, 12}, {8, 10}, {8, 8}, {8, 6}, {8, 4}, {8, 2}, {8, 0}}},
        {Modele::Afficheur, 0, 0, {2, -1}, {10, 9}, {{0, 0}, {0, 2}, {0, 4}, {0, 6}, {6, 10}, {12, 6}, {12, 4}, {12, 2}, {12, 0}}},
        {Modele::Compteur10, 0, 0, {2, -1}, {8, 7}, {{0, 0}, {0, 4}, {4, 8}, {10, 6}, {10, 4}, {10, 2}, {10, 0}}},
        {Modele::Compteur16, 0, 0, {2, -1}, {8, 7}, {{0, 0}, {0, 4}, {4, 8}, {10, 6}, {10, 4}, {10, 2}, {10, 0}}},
        {Modele::Decade, 0, 0, {2, -5}, {8, 15}, {{0, 0}, {0, 4}, {0, 8}, {10, 14}, {10, 12}, {10, 10}, {10, 8}, {10, 6},
                                                  {10, 4}, {10, 2}, {10, 0}, {10, -2}, {10, -4}}},
        {Modele::Decodeur, 0, 0, {2, -5}, {8, 15}, {{0, 0}, {0, 2}, {0, 4}, {0, 6}, {10, 14}, {10, 12}, {10, 10}, {10, 8},
                                                    {10, 6}, {10, 4}, {10, 2}, {10, 0}, {10, -2}, {10, -4}}},
        {Modele::Decodeur7, 0, 0, {2, -1}, {8, 13}, {{0, 0}, {0, 2}, {0, 4}, {0, 6}, {0, 8}, {0, 10}, {0, 12},
                                                     {10, 12}, {10, 10}, {10, 8}, {10, 6}, {10, 4}, {10, 2}, {10, 0}}},
        {Modele::BasculeD, 0, 0, {2, -1}, {6, 3}, {{0, 0}, {0, 2}, {8, 2}, {8, 0}}},
        {Modele::BasculeJK, 0, 0, {-2, 1}, {4, 7}, {{0, 0}, {-4, 2}, {-4, 4}, {-4, 6}, {0, 8}, {6, 6}, {6, 2}}},
        {Modele::BasculeRS, 0, 0, {2, -1}, {6, 3}, {{0, 0}, {0, 2}, {8, 2}, {8, 0}}},
        {Modele::NonEt3, 0, 0, {2, -1}, {7, 5}, {{0, 0}, {0, 2}, {0, 4}, {10, 2}}},
        {Modele::Force, 0.1, 0, {-6, -1}, {-1, 1}, {{0, 0}}},
        {Modele::Masse, 1, 0, {1, -2}, {23, 2}, {{0, 0}, {24, 0}}},
        {Modele::Ressort, 1, 0, {1, -1}, {15, 1}, {{0, 0}}},
        {Modele::Chariots, 1, 1, {-2, -2}, {36, 2}, {{0, 0}}},
        {Modele::Poulie, 0.01, 0, {1, -1}, {4, 15}, {{0, 0}}},
        {Modele::Volant, 1e-5, 0, {0, -4}, {4, 0}, {{0, 0}, {4, -4}}},
        {Modele::Engrenages, 8, 16, {0, -6}, {12, 2}, {{0, 0}, {4, -4}, {4, 2}, {12, -6}}},
        {Modele::Chaine, 8, 24, {0, -6}, {16, 2}, {{0, 0}, {4, -4}, {8, 2}, {16, -6}}},
        {Modele::Cremaillere, 0, 0, {1, -6}, {27, 1}, {{0, 0}, {28, 0}, {12, 0}, {16, -6}}},
        {Modele::MoteurVitesse, 60, 0, {-4, 0}, {0, 4}, {{0, 0}}},
        {Modele::MoteurCC, 0, 0, {-2, 2}, {2, 6}, {{0, 0}, {0, 8}, {2, 2}}},
        {Modele::Microrupteur, 0, 0, {1, -2}, {13, 2}, {{0, 0}, {12, -4}, {12, 4}}},
    };
    Elem e;
    e.kind = Kind::Boitier;
    e.modele = m;
    if (estMecanique(m)) e.calibre = 2.0 / finesse;
    e.b = {1, 0};
    e.ferme = false;
    for (const Forme& f : formes) {
        if (f.modele != m) continue;
        e.valeur = f.valeur;
        e.valeur2 = f.valeur2;
        e.coin1 = {f.coin1.x * finesse, f.coin1.y * finesse};
        e.coin2 = {f.coin2.x * finesse, f.coin2.y * finesse};
        for (Pt p : f.bornes) e.pattes.push_back({p.x * finesse / 2, p.y * finesse / 2});
    }
    if (m == Modele::Chariots) e.x2 = butees(e).second;
    return e;
}

bool estLogique(Modele m) { return m >= Modele::Compteur10 && m <= Modele::NonEt3; }

int segments(const Elem& e)
{
    int s = 0;
    for (std::size_t k = 0; k < e.pattes.size(); ++k)
        if (k != 4 && (e.etat >> k & 1) && k < e.iPattes.size() && e.iPattes[k] > 1e-4) s |= 1 << k;
    return s;
}

int sortieLogique(const Elem& e, int k)
{
    const int n = (int)e.pattes.size();
    switch (e.modele) {
    case Modele::Compteur10:
    case Modele::Compteur16: return k < 3 ? -1 : bitA(e.etat, 6 - k);
    case Modele::Decade:     return k < 3 ? -1 : e.etat == n - 1 - k;
    case Modele::Decodeur:   return k < 4 ? -1 : e.etat == n - 1 - k;
    case Modele::Decodeur7:
        if (k < 7) return -1;
        if (!bitA(e.etat, 4)) return 1;              // essai des segments : tout s'allume
        return bitA(e.etat, 5) && segmentDuChiffre(e.etat & 15, k - 7);
    case Modele::BasculeD:
    case Modele::BasculeRS:  return k < 2 ? -1 : k == 3 ? e.etat : !e.etat;
    case Modele::BasculeJK:  return k < 5 ? -1 : k == 6 ? e.etat : !e.etat;
    case Modele::NonEt3:     return k < 3 ? -1 : e.etat;
    default:                 return -1;
    }
}

std::vector<Branche> branches(const Elem& e)
{
    std::vector<Branche> v;
    const int n = (int)e.pattes.size();
    auto relier = [&](int p, int q, double r) { v.push_back({p, q, 1.0 / std::max(r, kRFil), 0.0}); };
    auto contact = [&](int p, int q, bool ferme) { relier(p, q, ferme ? kRFil : kROuvert); };
    auto tenir = [&](int p, int q, double volts, double r) { v.push_back({p, q, 1.0 / r, -volts / r}); };
    switch (e.modele) {
    case Modele::Source:  tenir(0, -1, e.valeur, kRSource); break;
    case Modele::Horloge: tenir(0, n > 1 ? 1 : -1, e.phase < 0.5 ? 0.0 : e.valeur, kRSortie); break;
    case Modele::Inverseur:
    case Modele::InverseurDouble:
        for (int k = 0; k + 2 < n; k += 3) { contact(k, k + 1, !e.ferme); contact(k, k + 2, e.ferme); }
        break;
    case Modele::InterrupteurDouble:
        for (int k = 0; k + 1 < n; k += 2) contact(k, k + 1, e.ferme);
        break;
    case Modele::Relais:
        relier(0, 1, e.valeur);
        contact(2, 3, !e.etat);
        contact(2, 4, e.etat);
        break;
    case Modele::Thyristor:                      // etat : 1, conducteur ; 2, la gâchette conduit
        if (e.etat & 2) tenir(1, 2, kSeuilGachette, kRGachette); else contact(1, 2, false);
        if (e.etat & 1) tenir(0, 2, kVThyristor, 1.0);           else contact(0, 2, false);
        break;
    case Modele::Ne555:
        relier(0, 6, 500.0);
        relier(6, 5, 1000.0);
        contact(2, 5, false);
        if (!e.etat) relier(2, 5, kRDecharge);
        relier(7, e.etat ? 0 : 5, kR555);
        for (int k : {1, 3, 4}) contact(k, 5, false);
        break;
    case Modele::HautParleur: relier(0, 1, e.valeur); break;
    case Modele::MoteurCC:                       // etat : sens du courant ; en tournant, il s'oppose à la pile
        if (e.etat) tenir(0, 1, moteur::kBalais * e.etat - moteur::kFcem * e.v, moteur::kR); else contact(0, 1, false);
        break;
    case Modele::Microrupteur: contact(1, 2, rupteurFerme(e)); break;
    case Modele::Reseau:
        for (int k = 0; k < n / 2; ++k) relier(k, n - 1 - k, e.valeur);
        break;
    case Modele::Afficheur:
        for (int k = 0; k < n; ++k) {
            if (k == 4) continue;
            if (e.etat >> k & 1) tenir(k, 4, kVSegment, kRSegment); else contact(k, 4, false);
        }
        break;
    default:
        if (!estLogique(e.modele)) break;
        for (int k = 0; k < n; ++k) {
            const int s = sortieLogique(e, k);
            if (s < 0) relier(k, -1, kREntree);
            else       tenir(k, -1, s ? niveauHaut(e) : 0.0, e.calibre == 20.0 ? kRPuce : e.calibre);
        }
        break;
    }
    return v;
}

bool evoluer(Circuit& c)
{
    // Tous lisent les potentiels d'avant le changement : deux bascules sur la même
    // horloge ne se courent pas après.
    bool change = false;
    for (Elem& e : c.elems) {
        if (e.kind != Kind::Boitier || e.noeuds.empty()) continue;
        auto v = [&](int k) { return c.net.potentiel[e.noeuds[k]]; };
        auto haut = [&](int k) { return v(k) > niveauHaut(e) * 0.5; };
        auto courant = [&](int k) { return k < (int)e.iPattes.size() ? e.iPattes[k] : 0.0; };
        // Front sur l'entrée d'horloge. La première lecture n'en est pas un.
        auto front = [&](int k, bool montant) {
            const int niveau = haut(k), avant = e.horloge;
            e.horloge = niveau;
            return avant >= 0 && niveau != avant && (niveau == 1) == montant;
        };
        int etat = e.etat;
        switch (e.modele) {
        case Modele::Relais: {
            const double u = std::fabs(v(0) - v(1));
            etat = u >= e.valeur2 ? 1 : u < 0.5 * e.valeur2 ? 0 : etat;   // il décolle plus bas qu'il ne colle
            break;
        }
        case Modele::Thyristor: {
            const double ug = v(1) - v(2), ua = v(0) - v(2);
            const double ig = (ug - kSeuilGachette) / kRGachette;
            const bool gachette = ig > 0;
            const bool passe = (etat & 1) ? ua - kVThyristor > kIMaintien : ua > kVThyristor && (etat & 2) && ig > kIGachette;
            etat = (passe ? 1 : 0) | (gachette ? 2 : 0);
            break;
        }
        case Modele::Ne555: {
            const double masse = v(5), vcc = v(0) - masse, controle = v(6) - masse;
            if (vcc < 2.0 || v(1) - masse < 0.7)      etat = 0;
            else if (v(4) - masse < controle * 0.5)   etat = 1;
            else if (v(3) - masse > controle)         etat = 0;
            break;
        }
        case Modele::MoteurCC: {
            const double reste = v(0) - v(1) + moteur::kFcem * e.v;
            etat = etat * reste > moteur::kBalais ? etat : reste > moteur::kBalais ? 1 : reste < -moteur::kBalais ? -1 : 0;
            break;
        }
        case Modele::Afficheur:
            for (int k = 0; k < (int)e.pattes.size(); ++k) {
                if (k == 4) continue;
                const bool on = (etat >> k & 1) ? courant(k) > 0 : v(k) - v(4) > kVSegment;
                etat = on ? etat | (1 << k) : etat & ~(1 << k);
            }
            break;
        case Modele::Compteur10:
        case Modele::Compteur16:
        case Modele::Decade: {
            const int modulo = e.modele == Modele::Compteur16 ? 16 : 10;
            // Front descendant : la sortie d'un compteur peut alors commander le suivant.
            if (front(1, false) && haut(0)) etat = (etat + 1) % modulo;
            if (haut(2)) etat = 0;
            break;
        }
        case Modele::Decodeur: etat = haut(0) + 2 * haut(1) + 4 * haut(2) + 8 * haut(3); break;
        case Modele::Decodeur7: {
            const int chiffre = haut(6) ? etat & 15 : haut(0) + 2 * haut(1) + 4 * haut(2) + 8 * haut(3);
            etat = chiffre | haut(4) << 4 | haut(5) << 5;
            break;
        }
        case Modele::BasculeD: if (front(1, true)) etat = haut(0); break;
        case Modele::BasculeJK:
            if (front(2, true)) etat = etat ? !haut(3) : haut(1);
            if (haut(0)) etat = 1;
            if (haut(4)) etat = 0;
            break;
        case Modele::BasculeRS:
            if (haut(0)) etat = 1;
            if (haut(1)) etat = 0;
            break;
        case Modele::NonEt3: etat = !(haut(0) && haut(1) && haut(2)); break;
        default: break;
        }
        change = change || etat != e.etat;
        e.etat = etat;
    }
    return change;
}

} // namespace croc
