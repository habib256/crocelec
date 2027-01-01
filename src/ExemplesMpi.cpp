// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// ExemplesMpi.cpp — montages des TP de Mesures Physiques et Informatique.
//
// D'après le plan de cours de l'ancienne option MPI de seconde
// (orobianco.free.fr/Cours/MPI). Les montages et les valeurs sont ceux des TP,
// les consignes sont réécrites. Chacun est vérifié par tests/test_solveur.cpp.
#include "Exemples.h"

#include "Circuit.h"

#include <initializer_list>
#include <string>

namespace croc {
namespace {

Elem faire(Kind k, Pt a, Pt b, double v = 0, double v2 = 0, const char* nom = "")
{
    Elem e;
    e.kind = k;
    e.a = a;
    e.b = b;
    e.valeur = v;
    e.valeur2 = v2;
    e.nom = nom;
    return e;
}

// Fil passant par tous ces points.
void relie(Circuit& c, std::initializer_list<Pt> pts)
{
    const Pt* avant = nullptr;
    for (const Pt& p : pts) {
        if (avant) c.ajouter(faire(Kind::Fil, *avant, p));
        avant = &p;
    }
}

void pile(Circuit& c, Pt moins, Pt plus, double volts, const char* nom = "") { c.ajouter(faire(Kind::Pile, moins, plus, volts, 0, nom)); }
void resistance(Circuit& c, Pt a, Pt b, double ohms, const char* nom = "") { c.ajouter(faire(Kind::Resistance, a, b, ohms, 0, nom)); }
void volt(Circuit& c, Pt a, Pt b) { c.ajouter(faire(Kind::Voltmetre, a, b)); }
void ampere(Circuit& c, Pt a, Pt b) { c.ajouter(faire(Kind::Amperemetre, a, b)); }
void masse(Circuit& c, Pt p) { c.ajouter(faire(Kind::Masse, p, {p.x, p.y + 1})); }
void point(Circuit& c, Pt p, const char* nom) { c.ajouter(faire(Kind::Point, p, {p.x, p.y - 1}, 0, 0, nom)); }
void sortie(Circuit& c, Pt p, const char* nom) { c.ajouter(faire(Kind::SortieLogique, p, {p.x + 2, p.y}, 0, 0, nom)); }
void del(Circuit& c, Pt a, Pt b, const char* nom = "") { c.ajouter(faire(Kind::Del, a, b, 2.0, 0.03, nom)); }

void entree(Circuit& c, Pt p, const char* nom, bool un = false)
{
    Elem e = faire(Kind::EntreeLogique, p, {p.x - 2, p.y}, 5.0, 0, nom);
    e.ferme = un;
    c.ajouter(e);
}

// Entrées en (x, y − 1) et (x, y + 1), sortie en (x + 4, y).
enum { ET, NON_ET, OU, NON_OU, OU_EX };
void porte(Circuit& c, int fonction, int x, int y) { c.ajouter(faire(Kind::Porte, {x, y - 1}, {x, y + 1}, fonction)); }
// Entrée − en haut, entrée + en bas.
void aop(Circuit& c, int x, int y, double haut = 15.0, double bas = -15.0) { c.ajouter(faire(Kind::Aop, {x, y - 1}, {x, y + 1}, haut, bas)); }

Elem gbf(Pt moins, Pt plus, double amplitude, double frequence, int forme)
{
    Elem e = faire(Kind::Gbf, moins, plus, amplitude, frequence);
    e.calibre = forme;
    return e;
}

// ── N° 1 et 4 : lois de l'électricité ────────────────────────────────────

void serie(Circuit& c)
{
    pile(c, {0, 5}, {0, 3}, 6.0);
    relie(c, {{0, 3}, {0, 0}, {2, 0}});
    resistance(c, {2, 0}, {6, 0}, 47);
    relie(c, {{6, 0}, {8, 0}});
    resistance(c, {8, 0}, {12, 0}, 100);
    relie(c, {{12, 0}, {14, 0}});
    resistance(c, {14, 0}, {18, 0}, 220);
    relie(c, {{18, 0}, {20, 0}, {20, 8}, {12, 8}});
    ampere(c, {12, 8}, {8, 8});
    relie(c, {{8, 8}, {0, 8}, {0, 5}});
    relie(c, {{2, 0}, {2, -4}});
    volt(c, {2, -4}, {6, -4});
    relie(c, {{6, -4}, {6, 0}});
    point(c, {0, 0}, "A");
    point(c, {7, 0}, "B");
    point(c, {13, 0}, "C");
    point(c, {20, 0}, "D");
}

void derivation(Circuit& c)
{
    pile(c, {0, 5}, {0, 3}, 6.0);
    relie(c, {{0, 3}, {0, 0}, {2, 0}});
    c.ajouter(faire(Kind::Interrupteur, {2, 0}, {6, 0}));
    ampere(c, {7, 0}, {11, 0});
    relie(c, {{6, 0}, {7, 0}});
    relie(c, {{11, 0}, {13, 0}, {13, 1}});
    resistance(c, {13, 1}, {13, 5}, 100);
    relie(c, {{13, 5}, {13, 8}});
    relie(c, {{13, 0}, {19, 0}, {19, 1}});
    c.ajouter(faire(Kind::Lampe, {19, 1}, {19, 5}, 6.0, 0.6));
    relie(c, {{19, 5}, {19, 8}, {0, 8}, {0, 5}});
    point(c, {13, 0}, "A");
}

void mixte(Circuit& c)
{
    pile(c, {0, 5}, {0, 3}, 6.0);
    relie(c, {{0, 3}, {0, 0}, {3, 0}});
    resistance(c, {3, 0}, {7, 0}, 47);
    relie(c, {{7, 0}, {11, 0}, {11, 2}});
    resistance(c, {11, 2}, {11, 6}, 100);
    relie(c, {{11, 6}, {11, 8}});
    relie(c, {{11, 0}, {17, 0}, {17, 2}});
    resistance(c, {17, 2}, {17, 6}, 220);
    relie(c, {{17, 6}, {17, 8}, {0, 8}, {0, 5}});
    point(c, {2, 0}, "A");
    point(c, {9, 0}, "B");
    masse(c, {5, 8});
}

// ── N° 5 à 7 : potentiomètre, caractéristiques, capteurs ─────────────────

// Pile et potentiomètre. Le curseur arrive en (10, 4), le retour se fait en y = 8.
void alimentationReglable(Circuit& c, double volts, double ohms)
{
    pile(c, {0, 5}, {0, 3}, volts);
    relie(c, {{0, 3}, {0, 0}, {8, 0}, {8, 2}});
    c.ajouter(faire(Kind::Potentiometre, {8, 2}, {8, 6}, ohms, 0.5));
    relie(c, {{8, 6}, {8, 8}, {0, 8}, {0, 5}});
}

void potentiometre(Circuit& c)
{
    alimentationReglable(c, 6.0, 1000);
    relie(c, {{10, 4}, {15, 4}});
    volt(c, {15, 4}, {15, 8});
    relie(c, {{15, 8}, {8, 8}});
}

void caracteristiqueOhmique(Circuit& c)
{
    alimentationReglable(c, 6.0, 100);
    relie(c, {{10, 4}, {11, 4}});
    ampere(c, {11, 4}, {15, 4});
    relie(c, {{15, 4}, {22, 4}});
    resistance(c, {17, 4}, {17, 8}, 470);
    volt(c, {22, 4}, {22, 8});
    relie(c, {{22, 8}, {8, 8}});
}

void caracteristiqueDiode(Circuit& c)
{
    alimentationReglable(c, 6.0, 100);
    relie(c, {{10, 4}, {11, 4}});
    resistance(c, {11, 4}, {15, 4}, 220);
    relie(c, {{15, 4}, {22, 4}});
    del(c, {17, 4}, {17, 8});
    volt(c, {22, 4}, {22, 8});
    relie(c, {{22, 8}, {8, 8}});
}

void thermistance(Circuit& c)
{
    c.ajouter(faire(Kind::Thermistance, {2, 0}, {6, 0}, 1000, 20));
    Elem m = faire(Kind::Multimetre, {2, 5}, {6, 5});
    m.mode = ModeMultimetre::Resistance;
    m.calibre = 20000;
    c.ajouter(m);
    relie(c, {{2, 0}, {0, 0}, {0, 5}, {2, 5}});
    relie(c, {{6, 0}, {8, 0}, {8, 5}, {6, 5}});
}

// ── N° 8 et 9 : oscilloscope ─────────────────────────────────────────────

void surOscilloscope(Circuit& c, const Elem& g)
{
    c.ajouter(g);
    relie(c, {{0, 2}, {0, 0}, {6, 0}, {6, 2}});
    resistance(c, {6, 2}, {6, 6}, 1000);
    relie(c, {{6, 6}, {6, 8}, {0, 8}, {0, 6}});
    relie(c, {{6, 0}, {12, 0}, {12, 2}});
    volt(c, {12, 2}, {12, 6});
    relie(c, {{12, 6}, {12, 8}, {6, 8}});
}
void tensionContinue(Circuit& c) { surOscilloscope(c, faire(Kind::Pile, {0, 6}, {0, 2}, 6.0)); }
void tensionGbf(Circuit& c)      { surOscilloscope(c, gbf({0, 6}, {0, 2}, 1.2, 2500, 2)); }
void echantillonnage(Circuit& c) { surOscilloscope(c, gbf({0, 6}, {0, 2}, 2.0, 200, 1)); }

// ── N° 11 : conversion numérique-analogique ──────────────────────────────

// Réseau R-2R, un inverseur par bit, le bit de poids faible en haut. La sortie
// est en (14, 6 × (bits − 1)).
void reseauR2R(Circuit& c, int bits, double uref)
{
    const int bas = 6 * (bits - 1);
    pile(c, {-4, 6}, {-4, 2}, uref);
    relie(c, {{-4, 2}, {-4, -2}, {2, -2}, {2, bas}});            // rail Ue
    relie(c, {{-4, 6}, {-4, bas + 2}, {0, bas + 2}, {0, 2}});    // rail 0 V
    masse(c, {0, bas + 2});
    for (int k = 0; k < bits; ++k) {
        const int y = 6 * k;
        Elem e = faire(Kind::Inverseur, {8, y}, {4, y});
        e.nom = "E" + std::to_string(k);
        e.ferme = false;
        c.ajouter(e);
        relie(c, {{4, y}, {2, y}});
        relie(c, {{4, y + 2}, {0, y + 2}});
        resistance(c, {8, y}, {12, y}, 2000);
        relie(c, {{12, y}, {14, y}});
        if (k == bits - 1) break;
        relie(c, {{14, y}, {14, y + 1}});
        resistance(c, {14, y + 1}, {14, y + 5}, 1000);
        relie(c, {{14, y + 5}, {14, y + 6}});
    }
    resistance(c, {14, 0}, {18, 0}, 2000);
    relie(c, {{18, 0}, {20, 0}});
    masse(c, {20, 0});
}

void cna3(Circuit& c)
{
    reseauR2R(c, 3, 5.0);
    relie(c, {{14, 12}, {19, 12}});
    volt(c, {19, 12}, {19, 16});
    masse(c, {19, 16});
}

void cna4(Circuit& c)
{
    reseauR2R(c, 4, 2.0);
    relie(c, {{14, 18}, {18, 18}});
    aop(c, 18, 19);
    masse(c, {18, 20});
    relie(c, {{18, 18}, {18, 14}});
    resistance(c, {18, 14}, {22, 14}, 1000, "R'");
    relie(c, {{22, 14}, {24, 14}, {24, 19}, {22, 19}});
    relie(c, {{24, 19}, {27, 19}});
    volt(c, {27, 19}, {27, 23});
    masse(c, {27, 23});
}

// ── N° 12 : amplificateur opérationnel ───────────────────────────────────

void inverseur(Circuit& c, const Elem& source)
{
    c.ajouter(source);
    relie(c, {{0, 2}, {0, 0}, {2, 0}});
    resistance(c, {2, 0}, {6, 0}, 1000);
    relie(c, {{6, 0}, {8, 0}});
    aop(c, 8, 1);
    relie(c, {{8, 0}, {8, -4}});
    resistance(c, {8, -4}, {12, -4}, 10000);
    relie(c, {{12, -4}, {14, -4}, {14, 1}, {12, 1}});
    relie(c, {{8, 2}, {8, 8}});
    relie(c, {{0, 6}, {0, 8}, {17, 8}, {17, 6}});
    relie(c, {{14, 1}, {17, 1}, {17, 2}});
    relie(c, {{0, 2}, {-5, 2}});
    relie(c, {{0, 6}, {-5, 6}});
    volt(c, {-5, 2}, {-5, 6});
    volt(c, {17, 2}, {17, 6});
    masse(c, {4, 8});
}
void aopInverseur(Circuit& c)    { inverseur(c, faire(Kind::Pile, {0, 6}, {0, 2}, 1.0)); }
void aopInverseurGbf(Circuit& c) { inverseur(c, gbf({0, 6}, {0, 2}, 1.0, 200, 3)); }

void aopNonInverseur(Circuit& c)
{
    relie(c, {{-2, 8}, {-2, 0}, {2, 0}});
    resistance(c, {2, 0}, {6, 0}, 10000);
    relie(c, {{6, 0}, {8, 0}});
    aop(c, 8, 1);
    relie(c, {{8, 0}, {8, -4}});
    resistance(c, {8, -4}, {12, -4}, 10000);
    relie(c, {{12, -4}, {14, -4}, {14, 1}, {12, 1}});
    pile(c, {3, 7}, {3, 3}, 4.0);
    relie(c, {{3, 3}, {3, 2}, {8, 2}, {8, 3}});
    volt(c, {8, 3}, {8, 7});
    relie(c, {{8, 7}, {8, 8}});
    relie(c, {{3, 7}, {3, 8}});
    relie(c, {{14, 1}, {17, 1}, {17, 3}});
    volt(c, {17, 3}, {17, 7});
    relie(c, {{17, 7}, {17, 8}, {-2, 8}});
    masse(c, {5, 8});
}

void suiveur(Circuit& c)
{
    pile(c, {0, 6}, {0, 2}, 6.0);
    relie(c, {{0, 2}, {0, 0}, {4, 0}});
    resistance(c, {4, 0}, {4, 4}, 10000);
    resistance(c, {4, 4}, {4, 8}, 10000);
    relie(c, {{4, 4}, {10, 4}});
    aop(c, 10, 3);
    relie(c, {{10, 2}, {10, 0}, {15, 0}, {15, 3}, {14, 3}});
    relie(c, {{15, 3}, {17, 3}});
    Elem k = faire(Kind::Inverseur, {21, 3}, {17, 3});
    k.ferme = false;
    c.ajouter(k);
    relie(c, {{17, 5}, {7, 5}, {7, 4}});
    relie(c, {{21, 3}, {21, 4}});
    resistance(c, {21, 4}, {21, 8}, 1000, "Rc");
    relie(c, {{21, 4}, {26, 4}});
    volt(c, {26, 4}, {26, 8});
    relie(c, {{0, 6}, {0, 8}, {26, 8}});
    masse(c, {12, 8});
}

// ── N° 13 : comparateur et conversion analogique-numérique ───────────────

void comparateur(Circuit& c)
{
    pile(c, {0, 6}, {0, 2}, 6.0, "Uref");
    relie(c, {{0, 2}, {0, 0}, {8, 0}});
    pile(c, {4, 7}, {4, 3}, 4.0, "Ue");
    relie(c, {{4, 3}, {4, 2}, {8, 2}});
    relie(c, {{4, 7}, {4, 8}});
    aop(c, 8, 1, 15.0, 0.0);
    relie(c, {{12, 1}, {15, 1}, {15, 2}});
    volt(c, {15, 2}, {15, 6});
    relie(c, {{15, 6}, {15, 8}});
    relie(c, {{15, 1}, {17, 1}});
    resistance(c, {17, 1}, {21, 1}, 470);
    relie(c, {{21, 1}, {23, 1}, {23, 2}});
    del(c, {23, 2}, {23, 6});
    relie(c, {{23, 6}, {23, 8}, {0, 8}, {0, 6}});
    masse(c, {10, 8});
}

// Les quatre sorties des comparateurs arrivent en (12, 1), (12, 7), (12, 13) et
// (12, 19) : A, B, C, D.
void decodeur(Circuit& c)
{
    relie(c, {{12, 1}, {14, 1}, {14, 3}, {20, 3}});
    relie(c, {{12, 7}, {14, 7}, {14, 5}, {20, 5}});
    relie(c, {{12, 13}, {14, 13}, {14, 15}, {20, 15}});
    relie(c, {{12, 19}, {14, 19}, {14, 17}, {20, 17}});
    porte(c, OU_EX, 20, 4);
    porte(c, OU_EX, 20, 16);
    porte(c, OU, 28, 10);
    relie(c, {{24, 4}, {26, 4}, {26, 9}, {28, 9}});
    relie(c, {{24, 16}, {26, 16}, {26, 11}, {28, 11}});
    relie(c, {{32, 10}, {33, 10}});
    porte(c, OU_EX, 20, 22);
    relie(c, {{16, 3}, {16, 21}, {20, 21}});
    relie(c, {{18, 15}, {18, 23}, {20, 23}});
    relie(c, {{24, 22}, {33, 22}});
    relie(c, {{16, 3}, {16, -1}, {33, -1}});
    sortie(c, {33, 10}, "E0");
    sortie(c, {33, 22}, "E1");
    sortie(c, {33, -1}, "E2");
}

void decodeurSeul(Circuit& c)
{
    entree(c, {12, 1}, "A");
    entree(c, {12, 7}, "B");
    entree(c, {12, 13}, "C");
    entree(c, {12, 19}, "D");
    decodeur(c);
}

void canFlash(Circuit& c)
{
    pile(c, {0, 12}, {0, 8}, 10.0, "Uref");
    relie(c, {{0, 8}, {0, -6}, {4, -6}, {4, -5}});
    relie(c, {{0, 12}, {0, 24}, {4, 24}, {4, 23}});
    resistance(c, {4, -5}, {4, -1}, 15000);
    relie(c, {{4, -1}, {4, 1}});
    const double pont[] = {10000, 10000, 10000, 5000};
    for (int k = 0; k < 4; ++k) {
        const int y = 6 * k;
        resistance(c, {4, y + 1}, {4, y + 5}, pont[k]);
        if (k < 3) relie(c, {{4, y + 5}, {4, y + 7}});
        relie(c, {{4, y}, {8, y}});
        aop(c, 8, y + 1, 5.0, 0.0);
        relie(c, {{6, y + 2}, {8, y + 2}});
    }
    relie(c, {{6, 2}, {6, 26}});
    pile(c, {6, 30}, {6, 26}, 4.0, "U");
    relie(c, {{6, 30}, {6, 32}, {4, 32}, {4, 24}});
    masse(c, {4, 32});
    decodeur(c);
}

// ── N° 14 : portes logiques ──────────────────────────────────────────────

void porteSeule(Circuit& c)
{
    entree(c, {4, 0}, "E1");
    entree(c, {4, 4}, "E2");
    relie(c, {{4, 0}, {6, 0}, {6, 1}, {8, 1}});
    relie(c, {{4, 4}, {6, 4}, {6, 3}, {8, 3}});
    porte(c, ET, 8, 2);
    relie(c, {{12, 2}, {14, 2}});
    sortie(c, {14, 2}, "S");
}

void quatreNonEt(Circuit& c)
{
    entree(c, {2, 0}, "E1");
    entree(c, {2, 10}, "E2");
    relie(c, {{2, 0}, {20, 0}});
    relie(c, {{2, 10}, {20, 10}});
    relie(c, {{8, 0}, {8, 4}, {10, 4}});
    relie(c, {{8, 10}, {8, 6}, {10, 6}});
    porte(c, NON_ET, 10, 5);
    relie(c, {{14, 5}, {16, 5}});
    relie(c, {{16, 5}, {16, 2}, {20, 2}});
    relie(c, {{16, 5}, {16, 8}, {20, 8}});
    porte(c, NON_ET, 20, 1);
    porte(c, NON_ET, 20, 9);
    relie(c, {{24, 1}, {27, 1}, {27, 4}, {30, 4}});
    relie(c, {{24, 9}, {27, 9}, {27, 6}, {30, 6}});
    porte(c, NON_ET, 30, 5);
    relie(c, {{34, 5}, {36, 5}});
    sortie(c, {36, 5}, "S");
}

// La porte du bas est posée en premier : elle se règle avant l'autre, et la
// bascule s'ouvre alarme éteinte.
void alarmeIntrusion(Circuit& c)
{
    pile(c, {-3, 8}, {-3, 4}, 5.0);
    relie(c, {{-3, 4}, {-3, 0}, {2, 0}});
    relie(c, {{0, 0}, {0, 10}, {2, 10}});
    c.ajouter(faire(Kind::Interrupteur, {2, 0}, {6, 0}, 0, 2));
    c.ajouter(faire(Kind::Interrupteur, {2, 10}, {6, 10}, 0, 2));
    relie(c, {{6, 0}, {12, 0}});
    relie(c, {{6, 10}, {12, 10}});
    porte(c, NON_ET, 12, 9);
    porte(c, NON_ET, 12, 1);
    relie(c, {{16, 1}, {22, 1}});
    relie(c, {{16, 9}, {22, 9}});
    relie(c, {{18, 1}, {18, 6}, {10, 6}, {10, 8}, {12, 8}});
    relie(c, {{17, 9}, {17, 4}, {10, 4}, {10, 2}, {12, 2}});
    del(c, {22, 1}, {26, 1});
    del(c, {22, 9}, {26, 9});
    relie(c, {{26, 1}, {28, 1}, {28, 9}});
    relie(c, {{26, 9}, {28, 9}, {28, 10}});
    resistance(c, {28, 10}, {28, 14}, 300);
    relie(c, {{28, 14}, {28, 16}});
    relie(c, {{20, 1}, {20, -3}, {33, -3}, {33, 4}});
    c.ajouter(faire(Kind::Buzzer, {33, 4}, {33, 8}, 300));
    relie(c, {{33, 8}, {33, 16}, {-3, 16}, {-3, 8}});
    masse(c, {14, 16});
}

void alarmePhotoresistances(Circuit& c)
{
    pile(c, {0, 12}, {0, 8}, 5.0);
    relie(c, {{0, 8}, {0, 0}, {13, 0}, {13, 16}, {26, 16}});
    relie(c, {{4, 0}, {4, 1}});
    relie(c, {{10, 0}, {10, 1}});
    c.ajouter(faire(Kind::Photoresistance, {4, 1}, {4, 5}, 400, 100));
    c.ajouter(faire(Kind::Photoresistance, {10, 1}, {10, 5}, 400, 100));
    relie(c, {{4, 5}, {4, 7}});
    relie(c, {{10, 5}, {10, 9}});
    resistance(c, {4, 7}, {4, 11}, 1000);
    resistance(c, {10, 9}, {10, 13}, 1000);
    relie(c, {{4, 11}, {4, 20}});
    relie(c, {{10, 13}, {10, 20}});
    relie(c, {{4, 6}, {16, 6}});
    relie(c, {{10, 8}, {16, 8}});
    porte(c, NON_ET, 34, 15);                        // la bascule d'abord : alarme éteinte à l'ouverture
    porte(c, NON_ET, 16, 7);
    relie(c, {{20, 7}, {22, 7}});
    relie(c, {{24, 6}, {22, 6}, {22, 8}, {24, 8}});
    porte(c, NON_ET, 24, 7);
    relie(c, {{28, 7}, {34, 7}});
    porte(c, NON_ET, 34, 8);
    relie(c, {{38, 8}, {45, 8}, {45, 9}});
    relie(c, {{40, 8}, {40, 12}, {32, 12}, {32, 14}, {34, 14}});
    relie(c, {{38, 15}, {39, 15}, {39, 11}, {31, 11}, {31, 9}, {34, 9}});
    c.ajouter(faire(Kind::Inverseur, {30, 16}, {26, 16}));
    relie(c, {{30, 16}, {34, 16}});
    relie(c, {{26, 18}, {24, 18}, {24, 20}});
    c.ajouter(faire(Kind::Buzzer, {45, 9}, {45, 13}, 300));
    relie(c, {{45, 13}, {45, 20}, {0, 20}, {0, 12}});
    masse(c, {18, 20});
    point(c, {7, 6}, "A");
    point(c, {15, 8}, "B");
    point(c, {21, 7}, "C");
    point(c, {30, 7}, "D");
    point(c, {42, 8}, "F");
}

void peage(Circuit& c)
{
    entree(c, {2, 2}, "P");
    relie(c, {{2, 2}, {4, 2}});
    relie(c, {{4, 2}, {4, 0}, {14, 0}});
    resistance(c, {14, 0}, {18, 0}, 330);
    del(c, {18, 0}, {22, 0}, "Vert");
    relie(c, {{22, 0}, {24, 0}});
    masse(c, {24, 0});
    relie(c, {{4, 2}, {4, 5}, {8, 5}});
    c.ajouter(faire(Kind::Non, {8, 5}, {12, 5}));
    relie(c, {{12, 5}, {14, 5}});
    resistance(c, {14, 5}, {18, 5}, 330);
    del(c, {18, 5}, {22, 5}, "Rouge");
    relie(c, {{22, 5}, {24, 5}});
    masse(c, {24, 5});
    relie(c, {{4, 5}, {4, 10}, {10, 10}});
    porte(c, NON_OU, 10, 11);
    relie(c, {{14, 11}, {18, 11}});
    c.ajouter(faire(Kind::Buzzer, {18, 11}, {22, 11}, 300, 0, "Alarme"));
    relie(c, {{22, 11}, {24, 11}});
    masse(c, {24, 11});
    pile(c, {-3, 19}, {-3, 15}, 5.0);
    relie(c, {{-3, 15}, {-3, 12}, {1, 12}});
    c.ajouter(faire(Kind::Photoresistance, {1, 12}, {5, 12}, 400, 100, "Cellule"));
    relie(c, {{5, 12}, {10, 12}});
    relie(c, {{8, 12}, {8, 14}});
    resistance(c, {8, 14}, {8, 18}, 1000);
    relie(c, {{8, 18}, {8, 20}, {-3, 20}, {-3, 19}});
    masse(c, {3, 20});
}

// ── N° 15 : additionneur ─────────────────────────────────────────────────

// Un étage : a et b à gauche. Somme des deux en (16, y + 1), retenue en (16, y + 7).
void demi(Circuit& c, int y, const std::string& a, const std::string& b)
{
    entree(c, {2, y}, a.c_str());
    entree(c, {2, y + 6}, b.c_str());
    relie(c, {{2, y}, {12, y}});
    relie(c, {{2, y + 6}, {6, y + 6}, {6, y + 2}, {12, y + 2}});
    relie(c, {{8, y}, {8, y + 6}, {12, y + 6}});
    relie(c, {{6, y + 6}, {6, y + 8}, {12, y + 8}});
    porte(c, OU_EX, 12, y + 1);
    porte(c, ET, 12, y + 7);
}

void demiAdditionneur(Circuit& c)
{
    demi(c, 0, "a", "b");
    relie(c, {{16, 1}, {18, 1}});
    relie(c, {{16, 7}, {18, 7}});
    sortie(c, {18, 1}, "Somme");
    sortie(c, {18, 7}, "r");
}

void additionneur(Circuit& c, int bits)
{
    for (int k = 0; k < bits; ++k) {
        const int y = 14 * k;
        const std::string n = std::to_string(k + 1);
        demi(c, y, "a" + n, "b" + n);
        sortie(c, {42, y + 1}, ("S" + n).c_str());
        if (k == 0) {
            relie(c, {{16, 1}, {42, 1}});
            relie(c, {{16, 7}, {18, 7}, {18, 12}, {22, 12}, {22, 14}});
            continue;
        }
        relie(c, {{16, y + 1}, {20, y + 1}, {20, y + 2}, {24, y + 2}});
        relie(c, {{20, y + 2}, {20, y + 8}, {24, y + 8}});
        relie(c, {{22, y}, {24, y}});                          // retenue de l'étage précédent
        relie(c, {{22, y}, {22, y + 6}, {24, y + 6}});
        porte(c, OU_EX, 24, y + 1);
        porte(c, ET, 24, y + 7);
        relie(c, {{28, y + 1}, {42, y + 1}});
        relie(c, {{28, y + 7}, {31, y + 7}, {31, y + 8}, {34, y + 8}});
        relie(c, {{16, y + 7}, {18, y + 7}, {18, y + 10}, {34, y + 10}});
        porte(c, OU, 34, y + 9);
        relie(c, {{38, y + 9}, {40, y + 9}});
        if (k < bits - 1) relie(c, {{40, y + 9}, {40, y + 12}, {22, y + 12}, {22, y + 14}});
        else {
            relie(c, {{40, y + 9}, {42, y + 9}});
            sortie(c, {42, y + 9}, "r");
        }
    }
}
void additionneur2(Circuit& c) { additionneur(c, 2); }
void additionneur3(Circuit& c) { additionneur(c, 3); }
void additionneur4(Circuit& c) { additionneur(c, 4); }

// ── N° 16 : transistor ───────────────────────────────────────────────────

// Pile à droite, lampe au collecteur ; la base attend en (8, 8), le + en (0, 0).
void etageTransistor(Circuit& c)
{
    pile(c, {16, 8}, {16, 4}, 6.0);
    relie(c, {{0, 0}, {16, 0}, {16, 4}});
    relie(c, {{10, 0}, {10, 1}});
    c.ajouter(faire(Kind::Lampe, {10, 1}, {10, 5}, 6.0, 0.6));
    relie(c, {{10, 5}, {10, 6}});
    c.ajouter(faire(Kind::Transistor, {10, 6}, {10, 10}, 100));
    relie(c, {{10, 10}, {10, 12}, {16, 12}, {16, 8}});
}

// Base alimentée par `commande`, posé entre (0, 1) et (0, 5), et une résistance.
void commandeBase(Circuit& c, Elem commande, double ohms)
{
    etageTransistor(c);
    relie(c, {{0, 0}, {0, 1}});
    commande.a = {0, 1};
    commande.b = {0, 5};
    c.ajouter(commande);
    relie(c, {{0, 5}, {0, 8}, {3, 8}});
    resistance(c, {3, 8}, {7, 8}, ohms);
    relie(c, {{7, 8}, {8, 8}});
}

void transistorInterrupteur(Circuit& c)
{
    Elem k = faire(Kind::Interrupteur, {}, {});
    k.ferme = false;
    commandeBase(c, k, 4700);
}
void transistorLumiere(Circuit& c) { commandeBase(c, faire(Kind::Photoresistance, {}, {}, 400, 0), 1000); }
void transistorEau(Circuit& c)
{
    Elem k = faire(Kind::Resistance, {}, {}, 5000, 0, "Eau");
    commandeBase(c, k, 1000);
}

void transistorGain(Circuit& c)
{
    relie(c, {{10, 0}, {16, 0}, {16, 2}});
    pile(c, {16, 6}, {16, 2}, 6.0);
    relie(c, {{16, 6}, {16, 8}});
    resistance(c, {16, 8}, {16, 12}, 22);
    relie(c, {{16, 12}, {16, 14}, {10, 14}, {10, 10}});
    relie(c, {{10, 0}, {10, 1}});
    c.ajouter(faire(Kind::Lampe, {10, 1}, {10, 5}, 6.0, 0.6));
    relie(c, {{10, 5}, {10, 6}});
    c.ajouter(faire(Kind::Transistor, {10, 6}, {10, 10}, 100));
    pile(c, {0, 13}, {0, 9}, 3.0, "Ub");
    relie(c, {{0, 9}, {0, 8}, {8, 8}});
    relie(c, {{0, 13}, {0, 14}, {3, 14}});
    resistance(c, {3, 14}, {7, 14}, 10000);
    relie(c, {{7, 14}, {10, 14}});
}

void darlington(Circuit& c)
{
    pile(c, {16, 9}, {16, 5}, 6.0);
    relie(c, {{0, 0}, {16, 0}, {16, 5}});
    relie(c, {{12, 0}, {12, 1}});
    c.ajouter(faire(Kind::Lampe, {12, 1}, {12, 5}, 6.0, 0.6));
    relie(c, {{12, 5}, {12, 8}});
    c.ajouter(faire(Kind::Transistor, {12, 8}, {12, 12}, 100));
    c.ajouter(faire(Kind::Transistor, {8, 6}, {8, 10}, 100));
    relie(c, {{8, 6}, {12, 6}});
    relie(c, {{8, 10}, {10, 10}});
    relie(c, {{12, 12}, {12, 14}, {16, 14}, {16, 9}});
    relie(c, {{0, 0}, {0, 1}});
    resistance(c, {0, 1}, {0, 5}, 1e5, "Mains");
    relie(c, {{0, 5}, {0, 8}, {1, 8}});
    resistance(c, {1, 8}, {5, 8}, 4700);
    relie(c, {{5, 8}, {6, 8}});
}

const std::vector<Exemple> kMpi = {
    {"MPI 1 : trois résistances en série", "Lycée — MPI n°1, lois de l'électricité",
     "I = 6 / (47 + 100 + 220) = 16,3 mA partout. UAB = 0,768 V, UBC = 1,63 V, UCD = 3,60 V : leur somme fait 6 V.", serie, nullptr,
     "1. Déplace l'ampèremètre en A, B, C puis D : l'intensité change-t-elle ?\n"
     "2. Déplace le voltmètre pour mesurer UAB, UBC, UCD, puis UAC, UBD et UAD. Quelle relation trouves-tu ?\n"
     "3. Quelle est la tension aux bornes d'un fil ?"},
    {"MPI 1 : résistance et lampe en dérivation", "Lycée — MPI n°1, lois de l'électricité",
     "La résistance et la lampe reçoivent 6 V. I1 = 160 mA se partage en 60 mA dans R1 et 100 mA dans L1.", derivation, nullptr,
     "1. Mesure la tension aux bornes de R1, puis de L1.\n"
     "2. Déplace l'ampèremètre dans chaque branche. Quelle relation lie les trois intensités au nœud A ?"},
    {"MPI 4 : circuit mixte", "Lycée — MPI n°4, simulation en électricité",
     "I1 = 51,8 mA se partage en 35,6 mA et 16,2 mA. UAB = 2,44 V, et 3,56 V sur les deux branches.", mixte, nullptr,
     "1. Mesure les tensions aux bornes de R1, R2 et R3, puis celle d'un fil.\n"
     "2. Mesure les trois intensités et vérifie la loi des nœuds en B."},
    {"MPI 5 : montage potentiométrique", "Lycée — MPI n°5, caractéristique d'un dipôle",
     "Le curseur de P1 donne toute tension entre 0 et 6 V.", potentiometre, nullptr,
     "1. Clique P1 et déplace son curseur. Entre quelles valeurs la tension varie-t-elle ?\n"
     "2. À quoi sert ce montage ?"},
    {"MPI 5 : caractéristique d'un conducteur ohmique", "Lycée — MPI n°5, caractéristique d'un dipôle",
     "Droite passant par l'origine, de coefficient directeur 470 ohm.", caracteristiqueOhmique, "Tracé",
     "1. Règle le curseur de P1, puis clique « Relever » dans le panneau Tracé. Recommence une dizaine de fois.\n"
     "2. Lis le coefficient directeur de la droite : à quoi correspond-il ?", 1.0, "I(R1);U(R1)"},
    {"MPI 5 et 7 : caractéristique d'une DEL et température", "Lycée — MPI n°5 et 7, caractéristique d'une DEL",
     "Aucun courant sous 2 V environ : c'est la tension de seuil. Elle baisse de 2 mV par degré.", caracteristiqueDiode, "Tracé",
     "1. Fais varier le curseur de P1 et relève la caractéristique. Détermine la tension de seuil.\n"
     "2. L'intensité se déduit de la tension aux bornes de R1 : comment ?\n"
     "3. Règle la température de D1 sur 1, 20, 50 puis 80 °C et note U pour I = 6 mA.\n"
     "4. Efface, choisis en abscisse la température de D1 et relève la courbe d'étalonnage. La DEL est-elle un capteur de température linéaire ?",
     1.0, "U(D1);I(D1)"},
    {"MPI 6 : étalonnage d'une thermistance", "Lycée — MPI n°6, capteur de température",
     "La résistance diminue quand la température augmente, et la courbe n'est pas une droite : 1 kohm à 25 °C, environ 3,36 kohm à 0 °C.",
     thermistance, "Tracé",
     "1. Règle la température de CTN1 de 0 à 100 °C, tous les 10 °C, et clique « Relever » à chaque fois.\n"
     "2. Sers-toi de la courbe pour retrouver une température à partir d'une résistance lue à l'ohmmètre.\n"
     "3. Pourquoi un capteur linéaire serait-il plus pratique ?", 1.0, "T(CTN1);R(CTN1)"},
    {"MPI 8 : tension continue à l'oscilloscope", "Lycée — MPI n°8, oscilloscope",
     "Une droite horizontale, 3 divisions au-dessus du zéro avec 2 V par division.", tensionContinue, "Oscilloscope",
     "1. Règle la sensibilité verticale pour que la déviation soit la plus grande possible.\n"
     "2. U = nombre de divisions x sensibilité. Compare à la valeur de la pile.", 1.0, "V1"},
    {"MPI 8 : tension d'un GBF à l'oscilloscope", "Lycée — MPI n°8, oscilloscope",
     "Créneaux de 1,2 V : période 0,4 ms, donc fréquence 2 500 Hz.", tensionGbf, "Oscilloscope",
     "1. Règle la sensibilité et le balayage pour voir deux périodes.\n"
     "2. Mesure la période en divisions, puis calcule-la. Déduis-en la fréquence et compare-la à celle du GBF.\n"
     "3. Recommence avec un sinus, puis avec « voix », qui imite le signal d'un microphone. Ce signal est-il sinusoïdal ?", 1.0, "V1"},
    {"MPI 9 : échantillonnage d'un signal", "Lycée — MPI n°9, oscilloscope numérique",
     "Sinus de 200 Hz et 2 V : sa période est de 5 ms.", echantillonnage, "Oscilloscope",
     "1. Coche « numérique ». Avec 192 points sur 10 ms, calcule la période et la fréquence d'échantillonnage.\n"
     "2. Diminue le nombre de points. À partir de combien de points par période le signal n'est-il plus fidèle ?\n"
     "3. Règle 3 points : quel signal croit-on voir ?", 1.0, "V1"},
    {"MPI 11 : convertisseur numérique-analogique 3 bits", "Lycée — MPI n°11, CNA à réseau R-2R",
     "Us = 5 x N / 8 : le pas vaut 0,625 V et la tension maximale 4,375 V.", cna3, nullptr,
     "1. Chaque inverseur fixe un bit, E0 est celui de poids faible. Relève Us pour les huit nombres de 000 à 111.\n"
     "2. Compare le pas à 5 / 8 et la tension maximale à 5 V moins un pas."},
    {"MPI 11 : CNA 4 bits et amplificateur", "Lycée — MPI n°11, CNA à réseau R-2R",
     "Avec 1111 et R' = 1 kohm : -1,875 V. Avec R' = 8 kohm, la sortie atteint -15 V, son maximum.", cna4, nullptr,
     "1. Mets les quatre bits à 1. Augmente R' jusqu'à ce que la sortie ne varie plus.\n"
     "2. Le réseau R-2R se comporte comme une seule résistance : de quel montage amplificateur s'agit-il ?\n"
     "3. Relève la sortie pour 0000, 0101, 0110, 1100, 1010, 1110 et 0011."},
    {"MPI 12 : amplificateur inverseur", "Lycée — MPI n°12, amplificateur opérationnel",
     "Us = -10 x Ue tant que la sortie reste entre -15 V et +15 V.", aopInverseur, "Tracé",
     "1. V1 mesure Ue, V2 mesure Us. Règle la pile de -3 V à +3 V et relève.\n"
     "2. Repère les trois parties de la courbe : où le régime est-il linéaire, où est-il saturé ?\n"
     "3. Que vaut Us / Ue ? Compare à R2 / R1.", 1.0, "U(V1);U(V2)"},
    {"MPI 12 : amplificateur inverseur et GBF", "Lycée — MPI n°12, amplificateur opérationnel",
     "Deux triangles de même période, en opposition. Au-delà de 1,5 V d'amplitude, la sortie est écrêtée à 15 V.", aopInverseurGbf, "Oscilloscope",
     "1. Compare les périodes et les amplitudes des deux voies.\n"
     "2. Augmente l'amplitude du GBF au-delà de 1,5 V : que devient la sortie ?", 1.0, "V1;V2"},
    {"MPI 12 : amplificateur non inverseur", "Lycée — MPI n°12, amplificateur opérationnel",
     "Us = 2 x Ue, jusqu'à la saturation à 15 V.", aopNonInverseur, "Tracé",
     "1. Règle la pile de -12 V à +12 V et relève Us.\n"
     "2. Que vaut Us / Ue ? Compare à 1 + R2 / R1.", 1.0, "U(V1);U(V2)"},
    {"MPI 12 : montage suiveur", "Lycée — MPI n°12, amplificateur opérationnel",
     "Rc branchée directement : 0,500 V. À travers le suiveur : 3,00 V, comme sans charge.", suiveur, nullptr,
     "1. Quelle tension prévois-tu entre R1 et R2, sans Rc ?\n"
     "2. Lis la tension aux bornes de Rc, branchée directement sur le pont.\n"
     "3. Bascule K1 : Rc passe derrière le suiveur. À quoi sert ce montage ?"},
    {"MPI 13 : comparateur", "Lycée — MPI n°13, conversion analogique-numérique",
     "Ue < 6 V : la sortie vaut 0 V, la DEL est éteinte. Ue > 6 V : elle vaut 15 V, la DEL s'allume.", comparateur, nullptr,
     "1. Règle Ue en dessous, puis au-dessus de Uref. Note la tension de sortie et l'état de la DEL.\n"
     "2. Combien de valeurs la sortie peut-elle prendre ?"},
    {"MPI 13 : convertisseur analogique-numérique flash", "Lycée — MPI n°13, conversion analogique-numérique",
     "Seuils à 1, 3, 5 et 7 V. Avec U = 4 V, la sortie E2 E1 E0 vaut 010.", canFlash, nullptr,
     "1. Passe la souris sur le pont de résistances et lis le potentiel de chaque seuil.\n"
     "2. Fais varier U de 0 à 8 V et note les sorties des comparateurs, puis E2, E1 et E0.\n"
     "3. Quelle est la résolution ? Comment l'améliorer ?"},
    {"MPI 14 : table de vérité d'une porte", "Lycée — MPI n°14, portes logiques",
     "ET : la sortie ne vaut 1 que si les deux entrées valent 1.", porteSeule, nullptr,
     "1. Essaie les quatre combinaisons de E1 et E2 et remplis la table de vérité.\n"
     "2. Clique la porte et change sa fonction : NON-ET, OU, NON-OU, OU exclusif."},
    {"MPI 14 : quatre portes NON-ET", "Lycée — MPI n°14, portes logiques",
     "Cet assemblage fait un OU exclusif.", quatreNonEt, nullptr,
     "1. Établis la table de vérité. Quelle fonction reconnais-tu ?\n"
     "2. Règle les quatre portes sur NON-OU : que devient la table ?\n"
     "3. Relie les deux entrées d'une seule porte NON-ET : quelle fonction obtiens-tu ?"},
    {"MPI 14 : circuit logique du CAN", "Lycée — MPI n°14, portes logiques",
     "Entrées A B C D : 0001 donne 001, 0011 donne 010, 0111 donne 011, 1111 donne 100.", decodeurSeul, nullptr,
     "1. Établis la table de vérité pour 0000, 0001, 0011, 0111 et 1111.\n"
     "2. Compare-la à celle du convertisseur flash (MPI 13)."},
    {"MPI 14 : alarme anti-intrusion", "Lycée — MPI n°14, applications des portes",
     "K1 (la porte) déclenche l'alarme, qui continue une fois K1 relâché. K2, caché, l'arrête.", alarmeIntrusion, nullptr,
     "1. Quelle DEL est allumée au départ ? L'alarme sonne-t-elle ?\n"
     "2. Appuie sur K1, puis relâche. Pourquoi dit-on que le montage mémorise l'intrusion ?\n"
     "3. À quoi sert K2 ? Pourquoi appelle-t-on ces deux portes une bascule ?"},
    {"MPI 14 : alarme à photorésistances", "Lycée — MPI n°14, applications des portes",
     "Masquer une photorésistance déclenche l'alarme, même si on la rallume ensuite.", alarmePhotoresistances, nullptr,
     "1. Passe la souris en A : compare le potentiel au calcul, 5 x 1000 / 1400.\n"
     "2. Clique LDR1 et mets son éclairement à 0. Comment évoluent A, C, D et F ?\n"
     "3. Rétablis l'éclairement : l'alarme s'arrête-t-elle ? Bascule K1 vers le bas, puis vers le haut. Conclus."},
    {"MPI 14 : péage d'autoroute", "Lycée — MPI n°14, applications des portes",
     "P = 1 quand on a payé : feu vert. Sinon feu rouge, et l'alarme sonne si une voiture masque la cellule.", peage, nullptr,
     "1. Établis la table de vérité : entrées P et cellule ; sorties vert, rouge, alarme.\n"
     "2. Quelle fonction logique commande chaque sortie ?"},
    {"MPI 15 : demi-additionneur", "Lycée — MPI n°15, additionneur binaire",
     "1 + 1 = 10 en binaire : somme 0, retenue 1.", demiAdditionneur, nullptr,
     "1. Établis la table de vérité. Quelle fonction donne la somme ? Et la retenue ?"},
    {"MPI 15 : additionneur 2 bits", "Lycée — MPI n°15, additionneur binaire",
     "Le résultat se lit r S2 S1. 10 + 10 = 100 et 11 + 11 = 110.", additionneur2, nullptr,
     "1. Repère les trois demi-additionneurs et la porte OU.\n"
     "2. Calcule 10 + 10, puis 11 + 11. Vérifie en posant l'addition."},
    {"MPI 15 : additionneur 3 bits", "Lycée — MPI n°15, additionneur binaire",
     "Le résultat se lit r S3 S2 S1. 100 + 110 = 1010.", additionneur3, nullptr,
     "Calcule 100 + 110, 111 + 111, 101 + 110 et 101 + 011. Vérifie en posant l'addition."},
    {"MPI 15 : additionneur 4 bits", "Lycée — MPI n°15, additionneur binaire",
     "Le résultat se lit r S4 S3 S2 S1. 1010 + 1110 = 11000.", additionneur4, nullptr,
     "Calcule 1010 + 1110, 1011 + 1011, 1001 + 1111 et 0011 + 1011. Vérifie en posant l'addition."},
    {"MPI 16 : le transistor en interrupteur", "Lycée — MPI n°16, transistor",
     "K1 ouvert : la lampe est éteinte. Fermé : un courant d'environ 1 mA dans la base allume la lampe.", transistorInterrupteur, nullptr,
     "1. Ferme K1. Compare le courant dans la base (dans R1) à celui de la lampe.\n"
     "2. À quoi sert R1 ? Que se passerait-il sans elle ?"},
    {"MPI 16 : éclairage commandé par la lumière", "Lycée — MPI n°16, transistor",
     "Dans l'ombre, la lampe est éteinte. Éclaire LDR1 : elle s'allume.", transistorLumiere, nullptr,
     "1. Clique LDR1 et augmente son éclairement. À partir de quand la lampe s'allume-t-elle ?\n"
     "2. À quoi ce dispositif peut-il servir ?"},
    {"MPI 16 : gain du transistor", "Lycée — MPI n°16, transistor",
     "IC = 100 x IB, puis IC plafonne vers 92 mA : le transistor est saturé.", transistorGain, "Tracé",
     "1. Règle Ub de 0 à 15 V et relève IC en fonction de IB.\n"
     "2. Repère les deux parties de la courbe. Que vaut le coefficient directeur de la première ?\n"
     "3. Retrouve IB et IC à partir des tensions aux bornes des deux résistances.", 1.0, "IB(T1);IC(T1)"},
    {"MPI 16 : détecteur de niveau d'eau", "Lycée — MPI n°16, transistor",
     "L'eau du robinet conduit trop mal pour allumer la lampe directement, mais assez pour commander le transistor.", transistorEau, nullptr,
     "1. « Eau » représente l'eau entre deux fils dénudés. Supprime-la : c'est le niveau bas.\n"
     "2. Branche-la directement en série avec la pile et la lampe : la lampe s'allume-t-elle ?"},
    {"MPI 16 : montage Darlington", "Lycée — MPI n°16, transistor",
     "Le très faible courant qui traverse deux personnes suffit à allumer la lampe.", darlington, nullptr,
     "1. « Mains » représente deux élèves qui se tiennent la main. Quel courant les traverse ?\n"
     "2. Compare avec un seul transistor (montage en interrupteur) et R1 réglée sur 100 kohm : pourquoi en faut-il deux ?"},
};

} // namespace

const std::vector<Exemple>& exemplesMpi() { return kMpi; }

} // namespace croc
