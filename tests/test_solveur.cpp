// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// test_solveur.cpp — recette chiffrée du solveur.
//
// Chaque cas reprend une valeur écrite noir sur blanc dans mes cours ou dans
// le § 11 du cahier des charges. Si l'un d'eux tombe, une valeur affichée à
// l'élève est devenue fausse : c'est le seul test qui compte vraiment.
#include "Circuit.h"
#include "Ckt.h"
#include "Couleurs.h"
#include "Exemples.h"
#include "Format.h"
#include "Oscillo.h"
#include "Serialize.h"
#include "Solver.h"
#include "Son.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace croc;

namespace {

int echecs = 0;
int total  = 0;

void verifie(const std::string& intitule, double obtenu, double attendu, double tolerance,
             const char* unite = "")
{
    ++total;
    const bool ok = std::fabs(obtenu - attendu) <= tolerance;
    if (!ok) ++echecs;
    std::printf("%s %-58s %10.4f %-3s (attendu %.4f +/- %.4f)\n",
                ok ? "  ok  " : " ECHEC", intitule.c_str(), obtenu, unite, attendu, tolerance);
}

void verifieVrai(const std::string& intitule, bool obtenu, bool attendu)
{
    ++total;
    const bool ok = (obtenu == attendu);
    if (!ok) ++echecs;
    std::printf("%s %-58s %10s     (attendu %s)\n", ok ? "  ok  " : " ECHEC", intitule.c_str(),
                obtenu ? "vrai" : "faux", attendu ? "vrai" : "faux");
}

Elem faire(Kind k, Pt a, Pt b, double v = 0, double v2 = 0)
{
    Elem e;
    e.kind = k; e.a = a; e.b = b; e.valeur = v; e.valeur2 = v2;
    return e;
}

// Écrit un petit fichier .CKT, avec les seuls enregistrements dont les tests ont besoin.
struct EcrivainCkt {
    int version;
    std::string s;
    void mot(int v) { s += (char)(v & 255); s += (char)(v >> 8 & 255); }
    void reel(double v) { char o[8]; std::memcpy(o, &v, 8); s.append(o, 8); }
    void vide(int n) { s.append(n, '\0'); }
    void texte(const std::string& t) { s += (char)t.size(); s += t; }
    void classe(const char* nom) { mot(0xFFFF); mot(1); mot((int)std::strlen(nom)); s += nom; }
    void cadre(int x1, int y1, int x2, int y2, bool enfants = true) { if (enfants) mot(0); mot(x1); mot(y1); mot(x2); mot(y2); mot(0); if (version >= 4) mot(0); }
    void debut() { classe("CCircuit"); classe("CSerializeHack"); vide(10); mot(version); }
    void borne(int x, int y, double volts, double amperes = 0)          // tournée vers le haut, en cases
    {
        classe("CTerminal");
        cadre(x * 8, y * 8, x * 8 + 1, y * 8 + 8);
        mot(0); if (version < 4) mot(0); mot(0); mot(0);
        reel(volts); reel(amperes);
        if (version >= 4) mot(0);
    }
    void axe(int x, int y, int sens, double vitesse, double position)   // borne mécanique, en pixels
    {
        classe("CMechTerm");
        reel(0); reel(position); reel(0); reel(0); mot(0); vide(8); mot(0);
        cadre(x, y, x + 5, y + 5, false);
        mot(sens); if (version < 4) mot(0); mot(0); mot(0);
        reel(vitesse); reel(0);
        if (version >= 4) mot(0);
    }
    void valeur(double v, double m)
    {
        classe("CValue");
        cadre(0, 0, 8, 8);
        texte("x"); vide(6); reel(v); reel(m); vide(1);
        if (version >= 4) { texte("ohm"); mot(0); } else vide(1);
    }
    void finComposant(int etat = 0) { cadre(0, 0, 80, 80); vide(6); mot(etat); if (version >= 4) vide(10); }
    void fil(int x1, int y1, int x2, int y2) { classe("CWire"); cadre(x1 * 8, y1 * 8, x2 * 8 + 1, y2 * 8 + 1); mot(0); if (version < 4) mot(0); mot(0); }
    void legende(const std::string& t) { classe("CText"); cadre(0, 0, 80, 16); texte(t); vide(6); }
};

// Une pile de 9 V, une résistance de 450 ohms, un interrupteur ouvert suivi d'un fil en l'air.
std::string petitCkt(int version)
{
    EcrivainCkt f{version, {}};
    f.debut();
    f.classe("CPart"); f.legende("  Loi d'Ohm\n\xE9l\xE8ve"); f.cadre(0, 0, 0, 0);
    f.classe("CPart");
    f.classe("CBattery9V"); f.borne(10, 10, 9); f.borne(10, 20, 0); f.valeur(9, 1); f.finComposant();
    f.classe("CResistor"); f.borne(20, 10, 9); f.borne(20, 20, 0); f.valeur(0.45, 1000); f.finComposant();
    f.classe("CSPST"); f.borne(20, 10, 9); f.borne(30, 10, 0); f.finComposant(0);
    f.classe("CMystere"); f.borne(50, 50, 0); f.borne(60, 50, 0); f.finComposant();
    f.cadre(0, 0, 0, 0);
    f.classe("CPart");
    f.fil(10, 10, 20, 10); f.fil(10, 20, 20, 20); f.fil(30, 10, 40, 10);
    f.cadre(0, 0, 0, 0);
    f.classe("CPart"); f.cadre(0, 0, 0, 0);
    return f.s;
}

// Force de 2 N, active vers la droite, sur une masse de 4 kg (version 3).
std::string cktMecanique()
{
    EcrivainCkt f{3, {}};
    f.debut();
    f.classe("CPart"); f.cadre(0, 0, 0, 0);
    f.classe("CPart");
    f.classe("CForce"); f.axe(100, 80, 3, 0.01, 0); f.valeur(2, 1); f.cadre(72, 68, 96, 92); f.vide(8); f.mot(1);
    f.classe("CMassComp"); f.axe(104, 80, 2, 0.01, 0); f.axe(348, 80, 3, 0.01, 0); f.cadre(108, 66, 348, 94); f.vide(8); f.reel(4); f.reel(0.01);
    f.cadre(0, 0, 0, 0);
    f.classe("CPart"); f.cadre(0, 0, 0, 0);
    f.classe("CPart"); f.cadre(0, 0, 0, 0);
    return f.s;
}

// Boîtier de la barre, posé à cet endroit.
Elem neuf(Modele m, Pt ou, double v = -1)
{
    Elem e = boitierNeuf(m, 1);
    e.a = ou;
    e.b = {ou.x + 1, ou.y};
    if (v >= 0) e.valeur = v;
    return e;
}
void laisser(Circuit& c, double duree) { for (int k = 0; k < (int)std::lround(duree * 60); ++k) avancer(c, 1.0 / 60); }

Elem puce(Modele m, const std::vector<Pt>& pattes, double v = 0, double v2 = 0)
{
    Elem e = faire(Kind::Boitier, pattes[0], {pattes[0].x + 1, pattes[0].y}, v, v2);
    e.modele = m;
    for (Pt p : pattes) e.pattes.push_back({p.x - pattes[0].x, p.y - pattes[0].y});
    e.coin2 = {4, 4};
    return e;
}

// Un composant logique seul, chaque entrée tenue par sa propre alimentation.
struct Banc {
    Circuit c;
    Banc(Modele m, int pattes, int entrees)
    {
        std::vector<Pt> p;
        for (int k = 0; k < pattes; ++k) p.push_back({4 * k, 0});
        c.ajouter(puce(m, p));
        for (int k = 0; k < entrees; ++k) c.ajouter(puce(Modele::Source, {{4 * k, 0}}, 0));
        resoudre(c);
    }
    void met(int entree, bool un) { c.elems[1 + entree].valeur = un ? 5 : 0; resoudre(c); }
    void impulsion(int entree) { met(entree, true); met(entree, false); }
    int etat() const { return c.elems[0].etat; }
};

// Boucle minimale : une pile et un dipôle, reliés par deux fils.
Circuit boucle(double tension, Kind kind, double valeur, double valeur2 = 0)
{
    Circuit c;
    c.ajouter(faire(Kind::Pile, {0, 2}, {0, 0}, tension, 0.0));
    c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
    c.ajouter(faire(kind, {4, 0}, {4, 2}, valeur, valeur2));
    c.ajouter(faire(Kind::Fil, {4, 2}, {0, 2}));
    return c;
}

const Elem* premier(const Circuit& c, Kind k, int rang = 0)
{
    int vu = 0;
    for (const Elem& e : c.elems)
        if (e.kind == k && vu++ == rang) return &e;
    return nullptr;
}

void construire(const char* titre, Circuit& c)
{
    for (const Exemple& ex : exemples())
        if (std::string(ex.titre).find(titre) != std::string::npos) { ex.construire(c); return; }
    std::printf(" ECHEC montage introuvable : %s\n", titre);
    ++echecs;
}

} // namespace

static Elem ouvert(Elem e) { e.ferme = false; return e; }

// Pile 6 V, lampe et eau du robinet en série, sans transistor.
static void pileSimple(Circuit& c)
{
    c.ajouter(faire(Kind::Pile, {0, 2}, {0, 0}, 6.0));
    c.ajouter(faire(Kind::Lampe, {0, 0}, {4, 0}, 6.0, 0.6));
    c.ajouter(faire(Kind::Resistance, {4, 0}, {4, 2}, 5000.0));
    c.ajouter(faire(Kind::Fil, {4, 2}, {0, 2}));
}

int main()
{
    std::printf("CrocElec — recette du solveur\n\n");

    // ── Loi d'Ohm, les valeurs exactes du cours ──────────────────────────
    {
        Circuit c = boucle(6.0, Kind::Resistance, 60.0);   // 4e ch.9
        resoudre(c);
        verifie("R = 60 ohm sous 6 V : I", std::fabs(premier(c, Kind::Resistance)->i), 0.1, 1e-4, "A");
    }
    {
        Circuit c = boucle(5.0, Kind::Resistance, 20.0);   // smartphone, 4e ch.10
        resoudre(c);
        verifie("R = 20 ohm sous 5 V : I", std::fabs(premier(c, Kind::Resistance)->i), 0.25, 1e-4, "A");
    }
    {
        Circuit c = boucle(230.0, Kind::Resistance, 115.0); // bouilloire, 4e ch.10
        resoudre(c);
        const Elem* r = premier(c, Kind::Resistance);
        verifie("R = 115 ohm sous 230 V : I", std::fabs(r->i), 2.0, 1e-3, "A");
        verifie("R = 115 ohm sous 230 V : U", std::fabs(r->u), 230.0, 1e-2, "V");
    }
    {
        Circuit c = boucle(230.0, Kind::Resistance, 23.0);  // fer a repasser, 4e ch.10
        resoudre(c);
        verifie("Fer a repasser 23 ohm / 230 V : P", std::fabs(premier(c, Kind::Resistance)->p),
                2300.0, 1.0, "W");
    }
    {
        Circuit c = boucle(220.0, Kind::Resistance, 1000.0); // ventilateur, 3e ch.6
        resoudre(c);
        verifie("R = 1 kohm sous 220 V : I", std::fabs(premier(c, Kind::Resistance)->i), 0.22, 1e-4, "A");
    }

    // ── TP de référence : 9 V et cinq lampes en série ────────────────────
    {
        Circuit c;
        construire("cinq lampes", c);
        resoudre(c);
        for (int k = 0; k < 5; ++k)
            verifie("9 V / 5 lampes en serie : U aux bornes de L" + std::to_string(k + 1),
                    std::fabs(premier(c, Kind::Lampe, k)->u), 1.80, 0.01, "V");
        verifieVrai("9 V / 5 lampes : le circuit est bien vu en serie", c.estEnSerie(), true);
    }

    // ── Deux lampes en série : la tension se partage ─────────────────────
    {
        Circuit c;
        construire("Deux lampes en série", c);
        resoudre(c);
        const double u1 = std::fabs(premier(c, Kind::Lampe, 0)->u);
        const double u2 = std::fabs(premier(c, Kind::Lampe, 1)->u);
        const double i1 = std::fabs(premier(c, Kind::Lampe, 0)->i);
        const double i2 = std::fabs(premier(c, Kind::Lampe, 1)->i);
        verifie("Deux lampes en serie : U1", u1, 4.5, 0.01, "V");
        verifie("Deux lampes en serie : U1 + U2 = 9 V", u1 + u2, 9.0, 0.02, "V");
        verifie("Deux lampes en serie : meme intensite", i1 - i2, 0.0, 1e-9, "A");
    }

    // ── Deux lampes en dérivation : même tension, loi des nœuds ──────────
    {
        Circuit c;
        construire("dérivation", c);
        resoudre(c);
        const Elem* l1 = premier(c, Kind::Lampe, 0);
        const Elem* l2 = premier(c, Kind::Lampe, 1);
        const Elem* g  = premier(c, Kind::Pile);
        verifie("Derivation : U aux bornes de L1", std::fabs(l1->u), 9.0, 0.01, "V");
        verifie("Derivation : U aux bornes de L2", std::fabs(l2->u), 9.0, 0.01, "V");
        verifie("Derivation : I = I1 + I2 (loi des noeuds)",
                std::fabs(g->i) - (std::fabs(l1->i) + std::fabs(l2->i)), 0.0, 1e-6, "A");
        verifieVrai("Derivation : le circuit n'est pas vu en serie", c.estEnSerie(), false);
        verifieVrai("Derivation : deux noeuds detectes", c.nbNoeudsDeDerivation() == 2, true);
    }

    // ── DEL et sa résistance de protection ───────────────────────────────
    {
        Circuit c;
        construire("DEL", c);
        resoudre(c);
        const Elem* del = premier(c, Kind::Del);
        verifie("DEL 2 V + 350 ohm sur 9 V : I", std::fabs(del->i) * 1000.0, 20.0, 0.3, "mA");
        verifieVrai("DEL : elle est allumee", del->allume, true);
    }
    {
        // Même montage, résistance de protection retirée : la DEL grille.
        Circuit c;
        construire("DEL", c);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Resistance) e.valeur = 0.5;   // presque un fil
        resoudre(c);
        verifieVrai("DEL sans protection : elle grille", premier(c, Kind::Del)->grillee, true);
    }

    // ── Circuit ouvert et court-circuit ──────────────────────────────────
    {
        Circuit c;
        construire("Circuit simple", c);
        Diagnostic d = resoudre(c);
        verifieVrai("Interrupteur ferme : le courant circule", d.boucleFermee, true);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Interrupteur) e.ferme = false;
        d = resoudre(c);
        verifieVrai("Interrupteur ouvert : plus aucun courant", d.boucleFermee, false);
        verifie("Interrupteur ouvert : I dans la lampe",
                std::fabs(premier(c, Kind::Lampe)->i), 0.0, 1e-6, "A");
    }
    {
        Circuit c;
        construire("Court-circuit", c);
        const Diagnostic d = resoudre(c);
        verifieVrai("Court-circuit detecte", d.courtCircuit, true);
        verifieVrai("Court-circuit : la pile debite plus de 10 A",
                    std::fabs(premier(c, Kind::Pile)->i) > 10.0, true);
    }

    // ── Appareils de mesure ──────────────────────────────────────────────
    {
        Circuit c;
        construire("Loi d'Ohm", c);
        resoudre(c);
        verifie("Amperemetre en serie : lecture", std::fabs(premier(c, Kind::Amperemetre)->i) * 1000.0,
                100.0, 0.5, "mA");
        verifie("Voltmetre en derivation : lecture", std::fabs(premier(c, Kind::Voltmetre)->u),
                6.0, 0.02, "V");
    }

    // ── Guirlande : une lampe grillée éteint toute la série ──────────────
    {
        Circuit c;
        construire("Guirlande", c);
        resoudre(c);
        verifieVrai("Guirlande : toutes les lampes brillent", premier(c, Kind::Lampe, 3)->allume, true);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Lampe) { e.grillee = true; break; }
        const Diagnostic d = resoudre(c);
        verifieVrai("Guirlande : une lampe grillee eteint tout", d.boucleFermee, false);
    }

    // ── Lampe : conducteur non ohmique ───────────────────────────────────
    {
        const double froid = resistanceLampe(6.0, 0.6, 0.0);
        const double chaud = resistanceLampe(6.0, 0.6, 0.6);
        verifie("Lampe 6 V / 0,6 W : resistance a chaud", chaud, 60.0, 0.01, "ohm");
        verifieVrai("Lampe : la resistance a froid est bien plus faible", froid < chaud * 0.5, true);
    }

    // ── Écriture française des grandeurs ─────────────────────────────────
    {
        ++total;
        const std::string i = fmtIntensite(0.19);
        const std::string u = fmtTension(1.8);
        const bool ok = (i == "190 mA") && (u == "1,80 V");
        if (!ok) { ++echecs; std::printf(" ECHEC format : \"%s\" / \"%s\"\n", i.c_str(), u.c_str()); }
        else       std::printf("  ok   %-58s %10s\n", "Ecriture francaise : 0,19 A et 1,8 V", "190 mA");
    }

    // ── Multimètre : calibres, bornes, fusible, ohmmètre ─────────────────
    {
        Circuit c;
        construire("Mesure au multimètre", c);
        resoudre(c);
        const Elem* mm = premier(c, Kind::Multimetre);
        verifie("Multimetre en serie (10 A) : lecture", mm->lecture * 1000.0, 190.0, 3.0, "mA");
        verifieVrai("Multimetre : pas de depassement sur le calibre 10 A", mm->depassement, false);
        verifieVrai("Multimetre : fusible intact", mm->grillee, false);
    }
    {
        // Calibre 2 V choisi pour mesurer 12,8 V : l'ecran doit afficher « 1. »
        Circuit c;
        c.ajouter(faire(Kind::Pile, {0, 2}, {0, 0}, 12.8, 0.0));
        c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
        c.ajouter(faire(Kind::Resistance, {4, 0}, {4, 2}, 100.0));
        c.ajouter(faire(Kind::Fil, {4, 2}, {0, 2}));
        Elem mm = faire(Kind::Multimetre, {4, 0}, {4, 2});
        mm.mode = ModeMultimetre::Tension;
        mm.borne = BorneMultimetre::VOhm;
        mm.calibre = 2.0;
        c.ajouter(mm);
        resoudre(c);
        const Elem* lu = premier(c, Kind::Multimetre);
        verifie("Voltmetre : tension mesuree", lu->lecture, 12.8, 0.02, "V");
        verifieVrai("Calibre 2 V pour 12,8 V : affichage « 1. »", lu->depassement, true);
    }
    {
        // Amperemetre branche EN DERIVATION aux bornes de la pile : fusible.
        Circuit c;
        c.ajouter(faire(Kind::Pile, {0, 2}, {0, 0}, 4.5, 0.0));
        c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
        c.ajouter(faire(Kind::Lampe, {4, 0}, {4, 2}, 6.0, 0.6));
        c.ajouter(faire(Kind::Fil, {4, 2}, {0, 2}));
        Elem mm = faire(Kind::Multimetre, {4, 0}, {4, 2});
        mm.mode = ModeMultimetre::Intensite;
        mm.borne = BorneMultimetre::DixAmperes;
        mm.calibre = 10.0;
        c.ajouter(mm);
        resoudre(c);
        verifieVrai("Amperemetre en derivation : le fusible fond", premier(c, Kind::Multimetre)->grillee, true);
        resoudre(c);
        verifie("Fusible fondu : plus aucun courant dans l'appareil",
                std::fabs(premier(c, Kind::Multimetre)->i), 0.0, 1e-6, "A");
    }
    {
        // Ohmmetre hors circuit sur une resistance de 82 ohm.
        Circuit c;
        c.ajouter(faire(Kind::Resistance, {0, 0}, {4, 0}, 82.0));
        Elem mm = faire(Kind::Multimetre, {0, 0}, {4, 0});
        mm.mode = ModeMultimetre::Resistance;
        mm.calibre = 2000.0;
        c.ajouter(mm);
        resoudre(c);
        verifie("Ohmmetre hors circuit : lecture", premier(c, Kind::Multimetre)->lecture, 82.0, 0.1, "ohm");
    }
    {
        // Deux resistances en parallele vues par l'ohmmetre : 100 // 100 = 50.
        Circuit c;
        c.ajouter(faire(Kind::Resistance, {0, 0}, {4, 0}, 100.0));
        c.ajouter(faire(Kind::Resistance, {0, 0}, {4, 0}, 100.0));
        Elem mm = faire(Kind::Multimetre, {0, 0}, {4, 0});
        mm.mode = ModeMultimetre::Resistance;
        mm.calibre = 2000.0;
        c.ajouter(mm);
        resoudre(c);
        verifie("Ohmmetre : deux resistances de 100 ohm en derivation",
                premier(c, Kind::Multimetre)->lecture, 50.0, 0.1, "ohm");
    }

    // ── Secteur, puissance et énergie (3e ch.6, 3e ch.7, 4e ch.10) ───────
    {
        Circuit c;
        construire("Ventilateur", c);
        resoudre(c);
        verifie("Ventilateur 1 kohm sous 220 V : I", std::fabs(premier(c, Kind::Moteur)->i), 0.22, 1e-4, "A");
    }
    {
        Circuit c;
        construire("Applications", c);
        resoudre(c);
        verifie("Lave-linge 46 ohm sous 230 V : I", std::fabs(premier(c, Kind::Resistance, 0)->i), 5.0, 1e-3, "A");
        verifie("Smartphone 20 ohm sous 5 V : I", std::fabs(premier(c, Kind::Resistance, 1)->i) * 1000.0,
                250.0, 0.1, "mA");
        verifie("Bouilloire 115 ohm sous 230 V : I", std::fabs(premier(c, Kind::Resistance, 2)->i), 2.0, 1e-3, "A");
    }
    {
        Circuit c;
        construire("Puissance, énergie", c);
        resoudre(c);
        const double p = std::fabs(premier(c, Kind::Resistance, 0)->p);
        verifie("Seche-cheveux sur 230 V : P (wattmetre)", p, 2000.0, 0.5, "W");
        verifie("Seche-cheveux seul : P fournie par la prise", puissanceFournie(c), 2000.0, 0.5, "W");
        verifie("Seche-cheveux 15 min : E en kWh", energieKWh(p, 0.25), 0.5, 1e-3, "kWh");
        verifie("Seche-cheveux 15 min : E en joules", energieJoules(p, 900.0) / 1e6, 1.8, 1e-3, "MJ");
        verifie("Seche-cheveux 15 min : cout a 0,20 euro/kWh", energieKWh(p, 0.25) * 0.20, 0.10, 1e-3, "EUR");
        for (Elem& e : c.elems)
            if (e.kind == Kind::Interrupteur) e.ferme = true;
        resoudre(c);
        verifie("Trois appareils en marche : P fournie = somme", puissanceFournie(c), 3010.0, 1.0, "W");
    }
    {
        ++total;
        const std::string e = fmtEnergie(1.8e6);
        const std::string eur = fmtEuros(0.10);
        const std::string centime = fmtEuros(0.002);
        const bool ok = (e == "0,500 kWh") && (eur == "0,10 \xE2\x82\xAC") && (centime == "0,002 \xE2\x82\xAC");
        if (!ok) { ++echecs; std::printf(" ECHEC format : \"%s\" / \"%s\" / \"%s\"\n", e.c_str(), eur.c_str(), centime.c_str()); }
        else       std::printf("  ok   %-58s %10s\n", "Ecriture : 1,8 MJ = 0,500 kWh, 0,10 euro", "0,500 kWh");
    }
    {
        Circuit c;
        construire("Installation domestique", c);
        resoudre(c);
        verifie("Installation : intensite totale au disjoncteur", std::fabs(premier(c, Kind::Prise)->i),
                7.26, 0.02, "A");
        verifie("Installation : le plafonnier recoit 230 V", std::fabs(premier(c, Kind::Lampe)->u), 230.0, 0.01, "V");
        verifieVrai("Installation : le disjoncteur tient a 7,26 A", premier(c, Kind::Prise)->grillee, false);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Interrupteur) e.ferme = true;   // le radiateur en plus
        const Diagnostic d = resoudre(c);
        verifieVrai("Radiateur en plus (18 A) : le disjoncteur declenche", premier(c, Kind::Prise)->grillee, true);
        verifieVrai("Disjoncteur declenche : plus aucun courant", d.boucleFermee, false);
    }
    {
        Circuit c;                                   // prise en court-circuit franc
        c.ajouter(faire(Kind::Prise, {0, 2}, {0, 0}, 230.0, 16.0));
        c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
        c.ajouter(faire(Kind::Fil, {4, 0}, {4, 2}));
        c.ajouter(faire(Kind::Fil, {4, 2}, {0, 2}));
        const Diagnostic d = resoudre(c);
        verifieVrai("Prise en court-circuit : le disjoncteur declenche", premier(c, Kind::Prise)->grillee, true);
        verifieVrai("Prise en court-circuit : calcul resolu", d.singulier, false);
    }

    // ── Conducteurs et isolants, fusible (6e ch.13) ──────────────────────
    {
        Circuit c;
        construire("Test conducteur", c);
        Elem* materiau = nullptr;
        for (Elem& e : c.elems)
            if (e.kind == Kind::Materiau) materiau = &e;
        double iCuivre = 0;
        for (int k = 0; k < nbMateriaux(); ++k) {
            materiau->valeur = k;
            resoudre(c);
            const Elem* lampe = premier(c, Kind::Lampe);
            const std::string nom = nomMateriau(k);
            if (k == 0) iCuivre = std::fabs(lampe->i);
            verifieVrai("Materiau " + nom + " : la lampe brille", lampe->allume, estConducteur(k));
            if (!estConducteur(k))
                verifie("Materiau " + nom + " : aucun courant", std::fabs(lampe->i) * 1000.0, 0.0, 1e-3, "mA");
            if (nom == "graphite")
                verifieVrai("Graphite : moins de courant qu'avec le cuivre", std::fabs(lampe->i) < iCuivre, true);
        }
    }
    {
        Circuit c;
        construire("Fusible contre", c);
        resoudre(c);
        verifieVrai("Fusible 1 A : la lampe brille, le fusible tient",
                    premier(c, Kind::Lampe)->allume && !premier(c, Kind::Fusible)->grillee, true);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Interrupteur) e.ferme = true;
        const Diagnostic d = resoudre(c);
        verifieVrai("Court-circuit par K2 : le fusible fond", premier(c, Kind::Fusible)->grillee, true);
        verifie("Fusible fondu : la pile ne debite plus", std::fabs(premier(c, Kind::Pile)->i), 0.0, 1e-6, "A");
        verifieVrai("Fusible fondu : le circuit est ouvert", d.boucleFermee, false);
    }

    // ── Circuit mixte et caractéristique de la lampe ─────────────────────
    {
        Circuit c;
        construire("Circuit mixte", c);
        resoudre(c);
        verifie("Mixte : U aux bornes de R1", std::fabs(premier(c, Kind::Resistance, 0)->u), 4.5, 0.01, "V");
        verifie("Mixte : U aux bornes de R2", std::fabs(premier(c, Kind::Resistance, 1)->u), 4.5, 0.01, "V");
        verifie("Mixte : I dans R1", std::fabs(premier(c, Kind::Resistance, 0)->i) * 1000.0, 45.0, 0.1, "mA");
        verifie("Mixte : I dans R2", std::fabs(premier(c, Kind::Resistance, 1)->i) * 1000.0, 22.5, 0.1, "mA");
    }
    {
        Circuit c;
        construire("d'une lampe", c);
        Elem* pile = nullptr;
        for (Elem& e : c.elems)
            if (e.kind == Kind::Pile) pile = &e;
        pile->valeur = 1.0;
        resoudre(c);
        const Elem* lampe = premier(c, Kind::Lampe);
        const double rFaible = std::fabs(lampe->u / lampe->i);
        pile->valeur = 6.0;
        resoudre(c);
        const double rNominal = std::fabs(lampe->u / lampe->i);
        verifie("Lampe sous 6 V : R = 60 ohm", rNominal, 60.0, 0.5, "ohm");
        verifieVrai("Lampe : R sous 1 V bien plus faible (non ohmique)", rFaible < 0.6 * rNominal, true);
    }

    // ── Montage en cours de construction : jamais « impossible à résoudre » ─
    {
        Circuit c;
        construire("Circuit simple", c);
        c.ajouter(faire(Kind::Fil, {20, 0}, {24, 0}));     // fil posé, pas encore raccordé
        c.ajouter(faire(Kind::Fil, {24, 0}, {24, 3}));
        const Diagnostic d = resoudre(c);
        verifieVrai("Fil en l'air : le montage reste calculable", d.singulier, false);
        verifieVrai("Fil en l'air : la lampe brille toujours", premier(c, Kind::Lampe)->allume, true);
    }

    // ── Édition : quart de tour et fil orthogonal (§ 6.1) ────────────────
    {
        int defauts = 0;
        for (int ax = -2; ax <= 2; ++ax) for (int ay = -2; ay <= 2; ++ay)
        for (int bx = -3; bx <= 3; ++bx) for (int by = -3; by <= 3; ++by) {
            Elem e = faire(Kind::Resistance, {ax, ay}, {bx, by});
            Elem f = e;
            const int l2 = (bx - ax) * (bx - ax) + (by - ay) * (by - ay);
            for (int k = 0; k < 4; ++k) {
                tourner(f);
                const int dx = f.b.x - f.a.x, dy = f.b.y - f.a.y;
                if (dx * dx + dy * dy != l2) ++defauts;
            }
            if (f.a != e.a || f.b != e.b) ++defauts;
        }
        verifie("Quart de tour : longueur gardee, 4 quarts = identite", defauts, 0, 0);

        Elem h = faire(Kind::Lampe, {0, 0}, {4, 0});
        tourner(h);
        verifieVrai("Quart de tour : une lampe horizontale devient verticale",
                    h.a.x == h.b.x && std::abs(h.b.y - h.a.y) == 4, true);

        const Pt coude = coudeDuFil({0, 0}, {3, 2});
        verifieVrai("Fil de (0,0) a (3,2) : coude en (3,0)", coude == Pt{3, 0}, true);
        verifieVrai("Fil droit : pas de coude", coudeDuFil({0, 0}, {0, 5}) == Pt{0, 5}, true);
    }

    // ── Aller-retour sur disque : un montage rouvert doit être identique ──
    {
        Circuit avant;
        construire("cinq lampes", avant);
        Elem materiau = faire(Kind::Materiau, {30, 0}, {34, 0}, 4);      // bois sec
        Elem prise    = faire(Kind::Prise, {30, 4}, {34, 4}, 220.0, 10.0);
        Elem fusible  = faire(Kind::Fusible, {30, 8}, {34, 8}, 0.5);
        avant.ajouter(materiau);
        avant.ajouter(prise);
        avant.ajouter(fusible);
        std::string erreur;
        ++total;
        Circuit apres;
        const std::string fichier = (std::filesystem::temp_directory_path() / "crocelec_test.croc").string();
        if (!enregistrer(avant, fichier, erreur) ||
            !ouvrir(apres, fichier, erreur)) {
            ++echecs;
            std::printf(" ECHEC enregistrement/ouverture : %s\n", erreur.c_str());
        } else {
            bool identique = (avant.elems.size() == apres.elems.size());
            for (std::size_t k = 0; identique && k < avant.elems.size(); ++k) {
                const Elem& x = avant.elems[k];
                const Elem& y = apres.elems[k];
                identique = (x.kind == y.kind && x.a == y.a && x.b == y.b && x.nom == y.nom &&
                             std::fabs(x.valeur - y.valeur) < 1e-9 &&
                             std::fabs(x.valeur2 - y.valeur2) < 1e-9 &&
                             x.ferme == y.ferme && x.grillee == y.grillee);
            }
            if (!identique) { ++echecs; std::printf(" ECHEC montage rouvert different de l'original\n"); }
            else std::printf("  ok   %-58s %10s\n", "Montage .croc enregistre puis rouvert a l'identique", "identique");
        }
        Circuit relu;
        verifieVrai("Montage relu depuis son texte (version web)",
                    depuisTexte(relu, versTexte(avant), erreur) && versTexte(relu) == versTexte(avant), true);
        verifieVrai("Un fichier qui n'est pas un montage est refuse",
                    depuisTexte(relu, "bonjour", erreur), false);
        verifieVrai("Le refus laisse le montage intact", versTexte(relu) == versTexte(avant), true);
        resoudre(apres);
        verifie("Montage rouvert : U aux bornes de L1", std::fabs(premier(apres, Kind::Lampe)->u),
                1.80, 0.01, "V");
    }

    // ── Calibre d'un voltmètre : automatique, puis choisi par l'élève ────
    {
        Circuit c, relu;
        std::string erreur;
        construire("Loi d'Ohm", c);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Voltmetre) {
                verifieVrai("Voltmetre pose : calibre automatique", calibreChoisi(e), false);
                e.mode = ModeMultimetre::Intensite;
                e.calibre = 2.0;
            }
        verifieVrai("Calibre de voltmetre conserve dans le fichier",
                    depuisTexte(relu, versTexte(c), erreur) && calibreChoisi(*premier(relu, Kind::Voltmetre)) &&
                    premier(relu, Kind::Voltmetre)->calibre == 2.0, true);
        resoudre(c);
        resoudre(relu);
        verifieVrai("Le calibre ne change pas la mesure",
                    std::fabs(premier(c, Kind::Voltmetre)->u) == std::fabs(premier(relu, Kind::Voltmetre)->u) &&
                    estVoltmetre(*premier(relu, Kind::Voltmetre)), true);
    }

    // ── Boutons poussoirs ────────────────────────────────────────────────
    for (double sorte : {1.0, 2.0}) {
        Circuit c, relu;
        std::string erreur;
        construire("Circuit simple", c);
        for (Elem& e : c.elems)
            if (e.kind == Kind::Interrupteur) { e.valeur2 = sorte; e.ferme = fermeAuRepos(e); }
        const std::string nom = nomComposant(Kind::Interrupteur, (int)sorte);
        resoudre(c);
        verifieVrai(nom + " au repos : la lampe brille", premier(c, Kind::Lampe)->allume, sorte == 2.0);
        for (Elem& e : c.elems) if (e.kind == Kind::Interrupteur) e.ferme = !e.ferme;
        resoudre(c);
        verifieVrai(nom + " appuye : la lampe brille", premier(c, Kind::Lampe)->allume, sorte == 1.0);
        verifieVrai(nom + " enregistre pendant l'appui : rouvert au repos",
                    depuisTexte(relu, versTexte(c), erreur) &&
                    premier(relu, Kind::Interrupteur)->ferme == (sorte == 2.0), true);
    }

    // ── Moteur : sens et vitesse de rotation ─────────────────────────────
    {
        auto tours = [&](Kind source, double tension, bool inverse, double secteur = 0.0) {
            Circuit c;
            Elem g = faire(source, {0, 4}, {0, 0}, tension, source == Kind::Prise ? 16.0 : 0.0);
            if (inverse) std::swap(g.a, g.b);
            c.ajouter(g);
            c.ajouter(faire(Kind::Fil, {0, 0}, {6, 0}));
            c.ajouter(faire(Kind::Moteur, {6, 0}, {6, 4}, 20.0, secteur));
            c.ajouter(faire(Kind::Fil, {6, 4}, {0, 4}));
            resoudre(c);
            return vitesseMoteur(c.elems[2], surSecteur(c)[2]);
        };
        verifie("Moteur sous 6 V : sens horaire", tours(Kind::Pile, 6.0, false), 1.0, 0.01, "tr/s");
        verifie("Pile inversee : sens contraire", tours(Kind::Pile, 6.0, true), -1.0, 0.01, "tr/s");
        verifie("Moteur sous 3 V : deux fois moins vite", tours(Kind::Pile, 3.0, false), 0.5, 0.01, "tr/s");
        verifie("Moteur sous 0,1 V : a l'arret", tours(Kind::Pile, 0.1, false), 0.0, 1e-9, "tr/s");
        verifieVrai("Sur le secteur, le sens ne depend pas du branchement",
                    tours(Kind::Prise, 230.0, false, 1.0) == tours(Kind::Prise, 230.0, true, 1.0) &&
                    tours(Kind::Prise, 230.0, false, 1.0) > 0, true);
        verifie("Moteur a courant continu sur le secteur : ne tourne pas", tours(Kind::Prise, 230.0, false), 0.0, 1e-9, "tr/s");
        verifie("Moteur de ventilateur sur une pile : ne tourne pas", tours(Kind::Pile, 9.0, false, 1.0), 0.0, 1e-9, "tr/s");
        Circuit v;
        construire("Ventilateur", v);
        resoudre(v);
        for (size_t k = 0; k < v.elems.size(); ++k)
            if (v.elems[k].kind == Kind::Moteur)
                verifieVrai("Le ventilateur de la bibliotheque tourne", vitesseMoteur(v.elems[k], surSecteur(v)[k]) > 0, true);
    }

    // ── Lampe : l'éclat suit la tension reçue, jusqu'à griller ───────────
    {
        std::printf("\nLampe 6 V sous une tension croissante\n");
        double precedent = 0.0;
        for (double tension : {1.5, 3.0, 4.5, 6.0, 7.5, 9.0, 12.0}) {
            Circuit c;
            exemples()[0].construire(c);
            for (Elem& e : c.elems) if (e.kind == Kind::Pile) e.valeur = tension;
            resoudre(c);
            const Elem& l = *premier(c, Kind::Lampe);
            const std::string sous = " sous " + std::to_string((int)tension) + " V et plus";
            verifieVrai("Lampe 6 V" + sous + " : grillee", l.grillee, tension > 8.4);
            if (l.grillee) {
                verifie("Lampe grillee : eclat", eclatLampe(l), 0.0, 1e-9, "");
            } else {
                verifie("Lampe" + sous + " : eclat", eclatLampe(l), tension / 6.0, 0.01, "");
                verifieVrai("Lampe" + sous + " : plus brillante qu'avant", eclatLampe(l) > precedent, true);
                precedent = eclatLampe(l);
            }
        }
        for (const Exemple& ex : exemples()) {
            Circuit c;
            ex.construire(c);
            resoudre(c);
            bool intactes = true;
            for (const Elem& e : c.elems) if (e.kind == Kind::Lampe && e.grillee) intactes = false;
            verifieVrai(std::string("Lampes intactes a l'ouverture : ") + ex.titre, intactes, true);
        }
    }

    // ── Gestes de l'élève : déplacer, insérer, oublier une borne ─────────
    {
        std::printf("\nGestes d'edition\n");
        auto indice = [](const Circuit& c, Kind k) {
            for (int i = 0; i < (int)c.elems.size(); ++i) if (c.elems[i].kind == k) return i;
            return -1;
        };
        auto droits = [](const Circuit& c) {
            for (const Elem& e : c.elems) if (e.a.x != e.b.x && e.a.y != e.b.y) return false;
            return true;
        };
        // Chaque dipôle de chaque montage, poussé d'une case dans les quatre
        // directions : sa tension et son intensité ne doivent pas changer.
        int essais = 0, casses = 0, obliques = 0;
        for (const Exemple& ex : exemples()) {
            Circuit ref;
            ex.construire(ref);
            for (int k = 0; k < (int)ref.elems.size(); ++k) {
                if (ref.elems[k].kind == Kind::Fil) continue;
                for (Pt d : {Pt{1, 0}, Pt{-1, 0}, Pt{0, 1}, Pt{0, -1}}) {
                    Circuit avant = ref, apres = ref;
                    const int n = deplacer(apres, k, d.x, d.y);
                    resoudre(avant);
                    resoudre(apres);
                    ++essais;
                    const Elem &x = avant.elems[k], &y = apres.elems[n];
                    if (x.nom != y.nom || std::fabs(x.u - y.u) > 0.02 * std::max(1.0, std::fabs(x.u)) ||
                        std::fabs(x.i - y.i) > 0.02 * std::max(1e-3, std::fabs(x.i))) {
                        ++casses;
                        std::printf("       %s, %s (%d,%d) : %.3f V -> %.3f V\n", ex.titre, x.nom.c_str(), d.x, d.y, x.u, y.u);
                    }
                    if (!droits(apres)) ++obliques;
                }
            }
        }
        std::printf("       %d deplacements essayes\n", essais);
        verifie("Deplacer d'une case : montages casses", casses, 0, 0.1, "");
        verifie("Deplacer d'une case : fils obliques", obliques, 0, 0.1, "");

        Circuit c;
        exemples()[0].construire(c);
        const std::size_t avant = c.elems.size();
        int l = indice(c, Kind::Lampe);
        l = deplacer(c, l, 3, 0);
        l = deplacer(c, l, -3, 0);
        verifie("Aller-retour d'un dipole : pas de fil en trop", (double)c.elems.size(), (double)avant, 0.1, "");

        // Une seconde lampe lâchée sur le fil du bas : en série, pas court-circuitée.
        Circuit s;
        s.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 4.5, 0.0));
        s.ajouter(faire(Kind::Lampe, {0, 0}, {10, 0}, 6.0, 0.6));
        s.ajouter(faire(Kind::Fil, {10, 0}, {10, 4}));
        s.ajouter(faire(Kind::Fil, {10, 4}, {0, 4}));
        const int m = poser(s, faire(Kind::Lampe, {3, 4}, {7, 4}, 6.0, 0.6));
        resoudre(s);
        verifie("Lampe lachee sur un fil : inseree en serie", std::fabs(s.elems[m].u), 2.25, 0.01, "V");
        verifie("Circuit complet : aucune extremite libre", (double)extremitesLibres(s).size(), 0, 0.1, "");
        s.ajouter(faire(Kind::Lampe, {20, 0}, {24, 0}, 6.0, 0.6));
        verifie("Lampe posee a part : deux extremites libres", (double)extremitesLibres(s).size(), 2, 0.1, "");
    }

    // ── Ce que l'élève lit : série ou dérivation, erreurs de branchement ─
    {
        std::printf("\nLecture du circuit\n");
        const struct { const char* titre; int circuits; int noeuds; } attendus[] = {
            {"Loi d'Ohm", 1, 0}, {"conducteur ohmique", 1, 0}, {"Mesure au multim", 1, 0},
            {"Applications", 3, 0}, {"Deux lampes en d", 1, 2}, {"Circuit mixte", 1, 2},
        };
        for (const auto& a : attendus) {
            Circuit c;
            construire(a.titre, c);
            resoudre(c);
            verifie(std::string(a.titre) + " : circuits fermes", c.net.nbCircuits, a.circuits, 0.1, "");
            verifie(std::string(a.titre) + " : noeuds", c.nbNoeudsDeDerivation(), a.noeuds, 0.1, "");
        }
        // Dans chaque montage livré : même intensité partout dans une boucle
        // simple, et aucun reproche sur les branchements.
        int inegaux = 0, reproches = 0;
        for (const Exemple& ex : exemples()) {
            Circuit c;
            ex.construire(c);
            reproches += !resoudre(c).branchement.empty();
            if (electronique(c)) continue;      // trois bornes : le panneau Lois n'y cherche pas de série
            for (const Elem& x : c.elems) for (const Elem& y : c.elems) {
                if (x.circuit < 0 || x.circuit != y.circuit) continue;
                bool serie = true;
                for (const Elem& z : c.elems)
                    if (z.circuit == x.circuit && (c.net.derivation[z.na] || c.net.derivation[z.nb])) serie = false;
                if (serie && std::fabs(std::fabs(x.i) - std::fabs(y.i)) > 1e-3 * std::fabs(x.i) + 1e-9) ++inegaux;
            }
        }
        verifie("Montages livres : intensites inegales en serie", inegaux, 0, 0.1, "");
        verifie("Montages livres : appareils mal branches", reproches, 0, 0.1, "");

        // Pile, lampe et un appareil dans la même boucle ; un second sur la lampe.
        auto montage = [&](Elem enSerie) {
            Circuit c;
            c.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 4.5, 0.0));
            c.ajouter(faire(Kind::Lampe, {0, 0}, {4, 0}, 6.0, 0.6));
            enSerie.a = {4, 0};
            enSerie.b = {8, 0};
            c.ajouter(enSerie);
            c.ajouter(faire(Kind::Fil, {8, 0}, {8, 4}));
            c.ajouter(faire(Kind::Fil, {8, 4}, {0, 4}));
            return c;
        };
        auto contient = [](const std::string& s, const char* m) { return s.find(m) != std::string::npos; };
        const Elem fil = faire(Kind::Fil, {}, {});
        {
            Circuit c = montage(fil);
            c.ajouter(faire(Kind::Lampe, {20, 0}, {24, 0}, 6.0, 0.6));       // posée à part
            c.ajouter(faire(Kind::Lampe, {4, 0}, {4, -4}, 6.0, 0.6));        // reliée d'un seul côté
            resoudre(c);
            verifieVrai("Lampes non reliees : le circuit reste en serie", c.estEnSerie() && c.net.nbCircuits == 1, true);
            verifieVrai("Lampe non reliee : dans aucun circuit", c.elems[5].circuit == -1 && c.elems[6].circuit == -1, true);
        }
        for (Kind k : {Kind::Voltmetre, Kind::Multimetre}) {
            const std::string nom = nomKind(k);
            Circuit c = montage(faire(k, {}, {}));
            verifieVrai(nom + " en serie : signale", contient(resoudre(c).branchement, "EN DÉRIVATION"), true);
            Circuit d = montage(fil);
            d.ajouter(faire(k, {0, 0}, {4, 0}));                             // sur la lampe
            verifieVrai(nom + " en derivation : rien a redire", resoudre(d).branchement.empty(), true);
            Circuit p;                                                       // sur la pile seule
            p.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 4.5, 0.0));
            p.ajouter(faire(k, {0, 0}, {0, 4}));
            verifieVrai(nom + " sur une pile seule : rien a redire", resoudre(p).branchement.empty(), true);
            Circuit o = montage(ouvert(faire(Kind::Interrupteur, {}, {})));
            o.ajouter(faire(k, {4, 0}, {8, 0}));                             // sur l'interrupteur ouvert
            verifieVrai(nom + " sur un interrupteur ouvert : rien a redire", resoudre(o).branchement.empty(), true);
        }
        {
            Circuit c = montage(fil);
            const int a = c.ajouter(faire(Kind::Amperemetre, {0, 0}, {4, 0}));
            const Diagnostic d = resoudre(c);
            std::string tout;
            for (const std::string& m : d.messages) tout += m;
            verifieVrai("Amperemetre en derivation : son fusible fond", c.elems[a].grillee, true);
            verifieVrai("Amperemetre en derivation : le message le nomme", contient(tout, "A1") && !contient(tout, "G1"), true);
            verifieVrai("Amperemetre en derivation : la lampe se rallume", c.elems[1].allume && !d.courtCircuit, true);
        }
        {
            // Une autre lampe limite le courant : rien ne fond, mais c'est une erreur.
            Circuit c = montage(faire(Kind::Lampe, {}, {}, 6.0, 0.6));
            c.ajouter(faire(Kind::Amperemetre, {0, 0}, {4, 0}));
            verifieVrai("Amperemetre court-circuitant une lampe : signale", contient(resoudre(c).branchement, "L1"), true);
        }
        {
            Circuit c = montage(faire(Kind::Resistance, {}, {}, 1234567.8));
            Circuit relu;
            std::string erreur;
            depuisTexte(relu, versTexte(c), erreur);
            verifie("Valeur a 8 chiffres relue exactement", relu.elems[2].valeur, 1234567.8, 0.0, "ohm");
            verifieVrai("Reglage de multimetre invalide : refuse",
                        depuisTexte(relu, "crocelec 2\ndipole 9 0 4 0 0 1 0 1 0 77 9 20 MM1\n", erreur), false);
        }
        verifieVrai("Arrondi : 99,99999 mA s'ecrit 100 mA", fmtIntensite(0.09999999) == fmtIntensite(0.1), true);
        double lu = 0;
        verifieVrai("Virgule ecrite et relue", fmtCourt(4.5, 2) == "4,5" && fmtCourt(6.0, 2) == "6" &&
                                               lireNombre("0,25", lu) && lu == 0.25 && !lireNombre("abc", lu), true);
    }

    // ── Mode Lycée : circuit RC ──────────────────────────────────────────
    {
        std::printf("\nCondensateur et circuit RC\n");
        auto indice = [](const Circuit& c, const char* nom) {
            for (int k = 0; k < (int)c.elems.size(); ++k) if (c.elems[k].nom == nom) return k;
            return -1;
        };
        auto laisser = [](Circuit& c, double duree, double pas) {
            const int n = (int)std::lround(duree / pas);
            for (int k = 0; k < n; ++k) avancer(c, duree / n);
        };
        auto charge = [&](const Circuit& c) { const Elem& e = c.elems[indice(c, "C1")]; return e.valeur * e.uC * 1e6; };
        const double e1 = std::exp(-1.0);

        Circuit tp;
        construire("Circuit RC", tp);
        resoudre(tp);
        laisser(tp, 5.0, 0.02);
        verifie("K1 ouvert : le condensateur reste decharge", charge(tp), 0.0, 1e-3, "uC");
        tp.elems[indice(tp, "K1")].ferme = true;
        resoudre(tp);
        verifie("A la fermeture : I = U / R", tp.elems[indice(tp, "R1")].i * 1e6, 10.0, 0.001, "uA");
        // Le résultat ne doit pas dépendre de la cadence d'affichage.
        for (double pas : {0.008, 0.033, 0.5}) {
            Circuit c = tp;
            laisser(c, 4.0, pas);
            verifie("Charge a t = RC = 4 s (63 %)", charge(c), 40.0 * (1 - e1), 0.02, "uC");
        }
        laisser(tp, 40.0, 0.02);
        verifie("Charge maximale : q = C x U", charge(tp), 40.0, 0.01, "uC");
        {
            Circuit c = tp;                                    // étape 4 : K1 ouvert, 0 V, K1 refermé
            c.elems[indice(c, "K1")].ferme = false;
            resoudre(c);
            laisser(c, 30.0, 0.5);
            verifie("K1 ouvert : il garde sa charge", charge(c), 40.0, 0.01, "uC");
            c.elems[indice(c, "G1")].valeur = 0.0;
            c.elems[indice(c, "K1")].ferme = true;
            resoudre(c);
            verifie("Decharge : le courant change de sens", c.elems[indice(c, "R1")].i * 1e6, -10.0, 0.001, "uA");
            laisser(c, 4.0, 0.016);
            verifie("Decharge a t = RC = 4 s (37 %)", charge(c), 40.0 * e1, 0.02, "uC");
        }
        {
            Circuit c = tp;                                    // K2 : décharge immédiate
            c.elems[indice(c, "K2")].ferme = true;
            resoudre(c);
            const Diagnostic d = avancer(c, 0.016);
            verifie("K2 ferme : decharge d'un coup", charge(c), 0.0, 0.01, "uC");
            verifieVrai("K2 ferme : pas d'alerte de court-circuit", d.courtCircuit || !d.messages.empty(), false);
        }
        {
            Circuit c;
            construire("Circuit RC", c);
            c.elems[indice(c, "K1")].ferme = true;
            c.elems[indice(c, "C1")].valeur = 10e-6;
            resoudre(c);
            laisser(c, 100.0, 0.05);
            verifie("C = 10 uF : charge maximale", charge(c), 100.0, 0.02, "uC");
            c.elems[indice(c, "C1")].valeur = 4e-6;
            c.elems[indice(c, "C1")].uC = 0;
            c.elems[indice(c, "R1")].valeur = 5e6;
            resoudre(c);
            laisser(c, 20.0, 0.033);
            verifie("R = 5 Mohm : 63 % a t = 20 s", charge(c), 40.0 * (1 - e1), 0.02, "uC");
        }
        {
            Circuit c;
            construire("Circuit RC", c);
            c.elems[indice(c, "K1")].ferme = true;
            c.ajouter(faire(Kind::Voltmetre, {11, 0}, {11, 4}));
            verifieVrai("Voltmetre sur le condensateur : rien a redire", resoudre(c).branchement.empty(), true);
            laisser(c, 60.0, 0.05);
            verifie("Voltmetre 10 Mohm : la tension plafonne", c.elems[indice(c, "V1")].u, 100.0 / 11.0, 0.005, "V");
        }
        {
            // Sans résistance : ni valeur folle, ni alerte, ni fusible fondu.
            Circuit c = boucle(9.0, Kind::Condensateur, 1e-3);
            Diagnostic d = resoudre(c);
            verifieVrai("Condensateur seul sur une pile : pas d'alerte", d.courtCircuit || !d.messages.empty(), false);
            d = avancer(c, 0.016);
            verifie("Condensateur seul sur une pile : U = E", premier(c, Kind::Condensateur)->uC, 9.0, 0.001, "V");
            verifieVrai("... et toujours pas d'alerte", d.courtCircuit || !d.messages.empty(), false);
        }
        {
            // Les deux bornes reliées par un fil, et un condensateur laissé en l'air.
            Circuit c;
            c.ajouter(faire(Kind::Condensateur, {0, 0}, {4, 0}, 1e-2));
            c.elems[0].uC = 9.0;
            verifieVrai("Condensateur en l'air : resolu", resoudre(c).singulier, false);
            avancer(c, 1.0);
            verifie("Condensateur en l'air : il garde sa charge", c.elems[0].uC, 9.0, 1e-6, "V");
            c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
            resoudre(c);
            avancer(c, 0.016);
            verifie("Bornes reliees par un fil : decharge", c.elems[0].uC, 0.0, 1e-9, "V");
        }
        {
            // Une protection ne cède pas au pic, mais bien à un courant qui dure.
            Circuit c;
            c.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 9.0));
            c.ajouter(faire(Kind::Fusible, {0, 0}, {4, 0}, 0.1));
            c.ajouter(faire(Kind::Resistance, {4, 0}, {8, 0}, 10.0));
            c.ajouter(faire(Kind::Condensateur, {8, 0}, {8, 4}, 1e-2));
            c.ajouter(faire(Kind::Fil, {8, 4}, {0, 4}));
            resoudre(c);
            verifieVrai("Fusible et condensateur : intact a l'instant meme", c.elems[1].grillee, false);
            avancer(c, 0.016);
            verifieVrai("Fusible et condensateur : il fond si le courant dure", c.elems[1].grillee, true);
        }
        {
            Circuit relu;
            std::string erreur;
            verifieVrai("Condensateur enregistre et relu", depuisTexte(relu, versTexte(tp), erreur) &&
                        relu.elems[indice(relu, "C1")].valeur == 4e-6 && relu.elems[indice(relu, "C1")].uC == 0.0, true);
        }
        verifieVrai("Ecriture : 4,00 uF, 1000 uF, 40,0 uC",
                    fmtCapacite(4e-6) == "4,00 \xC2\xB5" "F" && fmtCapacite(1e-3) == "1000 \xC2\xB5" "F" &&
                    fmtCharge(4e-5) == "40,0 \xC2\xB5" "C", true);
    }

    // ── Mode Lycée : bobine et GBF ───────────────────────────────────────
    {
        std::printf("\nBobine et GBF\n");
        const double pi = 3.14159265358979;
        Circuit c;
        c.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 10.0));
        c.ajouter(faire(Kind::Resistance, {0, 0}, {4, 0}, 90.0));
        c.ajouter(faire(Kind::Bobine, {4, 0}, {4, 4}, 1.0, 10.0));
        c.ajouter(faire(Kind::Fil, {4, 4}, {0, 4}));
        resoudre(c);
        verifie("RL : aucun courant a l'instant de la fermeture", c.elems[1].i, 0.0, 2e-4, "A");
        for (int k = 0; k < 10; ++k) avancer(c, 0.001);              // L / (R + r) = 10 ms
        verifie("RL : 63 % du courant a t = L / R", c.elems[1].i, 0.1 * (1 - std::exp(-1.0)), 2e-4, "A");
        for (int k = 0; k < 100; ++k) avancer(c, 0.016);
        verifie("RL : courant permanent U / (R + r)", c.elems[1].i, 0.1, 1e-4, "A");

        // Décharge oscillante : comparée à la solution exacte du cours.
        Circuit o;
        o.ajouter(faire(Kind::Condensateur, {0, 0}, {0, 4}, 1e-3));
        o.ajouter(faire(Kind::Bobine, {4, 0}, {4, 4}, 1.0, 5.0));
        o.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
        o.ajouter(faire(Kind::Fil, {0, 4}, {4, 4}));
        o.elems[0].uC = 10.0;
        resoudre(o);
        const double a = 2.5, w = std::sqrt(1000.0 - a * a), periode = 2 * pi / w;
        for (int k = 0; k < 40; ++k) avancer(o, periode / 20.0);
        verifie("RLC : tension apres deux oscillations", o.elems[0].uC, 10.0 * std::exp(-a * 2 * periode), 0.06, "V");

        Circuit f;
        construire("Filtre RC", f);
        resoudre(f);
        double haut = 0;
        for (int k = 0; k < 300; ++k) {                              // 1 Hz, RC = 0,1 s
            avancer(f, 0.01);
            if (k >= 200) haut = std::max(haut, std::fabs(premier(f, Kind::Condensateur)->u));
        }
        verifie("Filtre RC a 1 Hz : amplitude", haut, 5.0 / std::sqrt(1 + 0.04 * pi * pi), 0.02, "V");
        Elem g = faire(Kind::Gbf, {}, {}, 5.0, 1.0);
        g.phase = 0.25;
        g.calibre = 1; verifie("GBF sinus : sommet au quart de periode", femGbf(g), 5.0, 1e-9, "V");
        g.calibre = 3; verifie("GBF triangle : sommet au quart de periode", femGbf(g), 5.0, 1e-9, "V");
        g.calibre = 2; verifie("GBF carre : seconde moitie negative", femGbf(g, 0.5), -5.0, 1e-9, "V");
    }

    // ── Code couleurs des résistances (4e ch.9) ──────────────────────────
    {
        std::printf("\nCode couleurs\n");
        auto lit = [](double r) {
            const Anneaux a = anneauxDe(r);
            std::string s;
            for (int k = 0; k < a.nb; ++k) s += std::string(nomCouleur(a.chiffre[k])) + " ";
            return s + nomCouleur(a.multiplicateur) + (a.exact ? "" : " ?");
        };
        verifieVrai("270 ohm : rouge, violet, marron", lit(270) == "rouge violet marron", true);
        verifieVrai("1 kohm : marron, noir, rouge", lit(1000) == "marron noir rouge", true);
        verifieVrai("4,7 ohm : jaune, violet, or", lit(4.7) == "jaune violet or", true);
        verifieVrai("5 Mohm : vert, noir, vert", lit(5e6) == "vert noir vert", true);
        verifieVrai("115 ohm : cinq anneaux", lit(115) == "marron marron vert noir", true);
        verifieVrai("1234 ohm : valeur approchee", lit(1234) == "marron rouge orange marron ?", true);
        int faux = 0;
        for (double m = 0.1; m < 2e6; m *= 10)
            for (int n = 10; n < 100; ++n) {
                const Anneaux a = anneauxDe(n * m);
                if (!a.exact || a.nb != 2 || std::fabs(valeurDe(a) - n * m) > 1e-9 * n * m) ++faux;
            }
        verifie("Toutes les valeurs a deux chiffres relues", faux, 0, 0.1, "");
    }

    // ── TP de MPI (électronique, mode Lycée) ─────────────────────────────
    {
        auto de = [](Circuit& c, const std::string& nom) -> Elem& {
            for (Elem& e : c.elems) if (e.nom == nom) return e;
            std::printf(" ECHEC composant introuvable : %s\n", nom.c_str());
            ++echecs;
            return c.elems[0];
        };
        auto ouvre = [&](const char* titre) { Circuit c; construire(titre, c); resoudre(c); return c; };

        // Tout montage livré est entièrement relié, sans avertissement ni court-circuit.
        for (const Exemple& ex : exemplesMpi()) {
            Circuit c;
            ex.construire(c);
            const Diagnostic d = resoudre(c);
            verifie(std::string(ex.titre) + " : bornes libres", (double)extremitesLibres(c).size(), 0, 0.1);
            verifieVrai(std::string(ex.titre) + " : aucun avertissement", d.messages.empty() && !d.instable, true);
            if (!d.messages.empty()) std::printf("        %s\n", d.messages[0].c_str());
            Circuit relu;
            std::string err;
            verifieVrai(std::string(ex.titre) + " : relu a l'identique", depuisTexte(relu, versTexte(c), err) && versTexte(relu) == versTexte(c), true);
        }
        {
            Circuit c = ouvre("MPI 1 : trois");
            verifie("MPI 1 : I en serie (mA)", 1e3 * std::fabs(de(c, "A1").i), 16.349, 0.01);
            verifie("MPI 1 : UAB", de(c, "V1").u, 0.768, 0.001);
            c = ouvre("MPI 1 : résistance et lampe");
            verifie("MPI 1 : I1 en derivation (mA)", 1e3 * std::fabs(de(c, "A1").i), 160, 0.5);
            c = ouvre("MPI 4");
            verifie("MPI 4 : I1 (mA)", 1e3 * std::fabs(de(c, "R1").i), 51.8, 0.05);
            verifie("MPI 4 : I3 (mA)", 1e3 * std::fabs(de(c, "R3").i), 16.2, 0.05);
            verifie("MPI 4 : potentiel de B", c.net.potentiel[de(c, "B").na], 3.563, 0.002);
        }
        {
            Circuit c = ouvre("MPI 5 : montage");
            for (double x : {0.0, 0.25, 1.0}) {
                de(c, "P1").valeur2 = x;
                resoudre(c);
                verifie("MPI 5 : curseur du potentiometre", de(c, "V1").u, 6 * x, 0.001, "V");
            }
            c = ouvre("MPI 5 : caractéristique");
            verifie("MPI 5 : U / I", de(c, "R1").u / de(c, "R1").i, 470, 0.1);
            c = ouvre("MPI 5 et 7");
            de(c, "P1").valeur2 = 0.2;
            resoudre(c);
            verifie("MPI 5 : DEL bloquee sous le seuil (mA)", 1e3 * de(c, "D1").i, 0, 1e-3);
            de(c, "P1").valeur2 = 0.9;
            resoudre(c);
            const double u20 = de(c, "D1").u, i20 = de(c, "D1").i;
            verifieVrai("MPI 5 : DEL passante au-dessus", i20 > 5e-3, true);
            de(c, "D1").calibre = 70;
            resoudre(c);
            verifie("MPI 7 : -2 mV par degre", 1e3 * (de(c, "D1").u - u20), -100, 2, "mV");
        }
        {
            Circuit c = ouvre("MPI 6");
            de(c, "CTN1").valeur2 = 25;
            resoudre(c);
            verifie("MPI 6 : CTN a 25 degres, a l'ohmmetre", de(c, "MM1").lecture, 1000, 1);
            de(c, "CTN1").valeur2 = 0;
            resoudre(c);
            verifie("MPI 6 : CTN a 0 degre", de(c, "MM1").lecture, 3360, 20);
        }
        {
            Circuit c = ouvre("MPI 11 : convertisseur");
            for (int n = 0; n < 8; ++n) {
                for (int b = 0; b < 3; ++b) de(c, "E" + std::to_string(b)).ferme = (n >> b) & 1;
                resoudre(c);
                verifie("MPI 11 : CNA 3 bits, N = " + std::to_string(n), de(c, "V1").u, 5.0 * n / 8, 0.002, "V");
            }
            c = ouvre("MPI 11 : CNA 4 bits");
            for (int b = 0; b < 4; ++b) de(c, "E" + std::to_string(b)).ferme = true;
            resoudre(c);
            verifie("MPI 11 : 1111, R' = 1 kohm", de(c, "V1").u, -1.875, 0.002, "V");
            de(c, "R'").valeur = 8000;
            resoudre(c);
            verifie("MPI 11 : 1111, R' = 8 kohm", de(c, "V1").u, -15, 0.01, "V");
            de(c, "R'").valeur = 20000;
            resoudre(c);
            verifie("MPI 11 : sature", de(c, "V1").u, -15, 0.03, "V");
        }
        {
            Circuit c = ouvre("MPI 12 : amplificateur inverseur");
            for (double ue : {-3.0, -1.2, 0.0, 0.5, 1.5, 2.0}) {
                de(c, "G1").valeur = ue;
                resoudre(c);
                verifie("MPI 12 : inverseur, Ue = " + std::to_string(ue), de(c, "V2").u, std::clamp(-10 * ue, -15.0, 15.0), 0.03, "V");
            }
            c = ouvre("MPI 12 : amplificateur non");
            for (double ue : {-10.0, -4.0, 2.0, 6.0, 12.0}) {
                de(c, "G1").valeur = ue;
                resoudre(c);
                verifie("MPI 12 : non inverseur, Ue = " + std::to_string(ue), de(c, "V2").u, std::clamp(2 * ue, -15.0, 15.0), 0.03, "V");
            }
            c = ouvre("MPI 12 : montage suiveur");
            verifie("MPI 12 : charge directe", de(c, "V1").u, 0.5, 0.001, "V");
            de(c, "K1").ferme = true;
            resoudre(c);
            verifie("MPI 12 : derriere le suiveur", de(c, "V1").u, 3.0, 0.005, "V");
            c = ouvre("MPI 12 : amplificateur inverseur et GBF");
            double haut = 0;
            for (int k = 0; k < 100; ++k) { avancer(c, 5e-5); haut = std::max(haut, std::fabs(de(c, "V2").u)); }
            verifie("MPI 12 : triangle amplifie", haut, 10, 0.1, "V");
        }
        {
            Circuit c = ouvre("MPI 13 : comparateur");
            verifieVrai("MPI 13 : Ue < Uref, DEL allumee", de(c, "D1").allume, false);
            de(c, "Ue").valeur = 7;
            resoudre(c);
            verifieVrai("MPI 13 : Ue > Uref, DEL allumee", de(c, "D1").allume, true);
            verifie("MPI 13 : sortie haute", de(c, "V1").u, 15, 0.05, "V");

            Circuit can = ouvre("MPI 13 : convertisseur"), dec = ouvre("MPI 14 : circuit logique");
            for (int n = 0; n < 5; ++n) {
                de(can, "U").valeur = 2.0 * n;
                resoudre(can);
                const char* abcd[] = {"D", "C", "B", "A"};
                for (int b = 0; b < 4; ++b) de(dec, abcd[b]).ferme = b < n;
                resoudre(dec);
                for (Circuit* x : {&can, &dec})
                    verifie("MPI 13 et 14 : conversion de " + std::to_string(2 * n) + " V",
                            de(*x, "E2").allume * 4 + de(*x, "E1").allume * 2 + de(*x, "E0").allume, n, 0.1);
            }
        }
        {
            const int tables[5] = {0b1000, 0b0111, 0b1110, 0b0001, 0b0110};
            Circuit c = ouvre("MPI 14 : table"), x = ouvre("MPI 14 : quatre");
            for (int n = 0; n < 4; ++n) {
                for (Circuit* m : {&c, &x}) { de(*m, "E1").ferme = n & 1; de(*m, "E2").ferme = n & 2; }
                for (int f = 0; f < 5; ++f) {
                    de(c, "U1").valeur = f;
                    resoudre(c);
                    verifieVrai(std::string("MPI 14 : ") + nomPorte(f) + " " + std::to_string(n), de(c, "S").allume, (tables[f] >> n) & 1);
                }
                resoudre(x);
                verifieVrai("MPI 14 : quatre NON-ET font un OU exclusif", de(x, "S").allume, n == 1 || n == 2);
            }
        }
        {
            Circuit c = ouvre("MPI 14 : alarme anti");
            auto sonne = [&](bool k1, bool k2) { de(c, "K1").ferme = k1; de(c, "K2").ferme = k2; resoudre(c); return de(c, "BZ1").allume; };
            verifieVrai("MPI 14 : alarme eteinte a l'ouverture", sonne(true, true), false);
            verifieVrai("MPI 14 : K1 appuye", sonne(false, true), true);
            verifieVrai("MPI 14 : K1 relache, elle memorise", sonne(true, true), true);
            verifieVrai("MPI 14 : K2 l'arrete", sonne(true, false), false);
            verifieVrai("MPI 14 : K2 relache", sonne(true, true), false);

            c = ouvre("MPI 14 : alarme à photo");
            auto eclaire = [&](double lumiere, bool haut) { de(c, "LDR1").valeur2 = lumiere; de(c, "K1").ferme = haut; resoudre(c); return de(c, "BZ1").allume; };
            verifieVrai("MPI 14 : LDR, alarme eteinte", eclaire(100, true), false);
            verifie("MPI 14 : potentiel de A", c.net.potentiel[de(c, "A").na], 5.0 * 1000 / 1400, 0.01, "V");
            verifieVrai("MPI 14 : LDR masquee", eclaire(0, true), true);
            verifieVrai("MPI 14 : LDR rallumee, elle sonne encore", eclaire(100, true), true);
            verifieVrai("MPI 14 : inverseur en bas", eclaire(100, false), false);
            verifieVrai("MPI 14 : inverseur en haut", eclaire(100, true), false);

            c = ouvre("MPI 14 : péage");
            for (int n = 0; n < 4; ++n) {
                de(c, "P").ferme = n & 1;
                de(c, "Cellule").valeur2 = (n & 2) ? 100 : 0;
                resoudre(c);
                verifieVrai("MPI 14 : peage, vert", de(c, "Vert").allume, n & 1);
                verifieVrai("MPI 14 : peage, rouge", de(c, "Rouge").allume, !(n & 1));
                verifieVrai("MPI 14 : peage, alarme", de(c, "Alarme").allume, n == 0);
            }
        }
        {
            Circuit c = ouvre("Deux piles en série");
            verifie("Piles en serie : les tensions s'ajoutent", std::fabs(de(c, "L1").u), 9, 0.01, "V");
            c = ouvre("Deux piles en dérivation");
            verifie("Piles en derivation : I moitie", std::fabs(de(c, "G1").i / de(c, "L1").i), 0.5, 0.01);
            c = ouvre("Va-et-vient");
            const int k1 = (int)(&de(c, "K1") - c.elems.data()), k2 = (int)(&de(c, "K2") - c.elems.data());
            bool etat = de(c, "L1").allume, alterne = true;
            for (int k : {k1, k2, k2, k1, k2}) {
                basculer(c, k);
                resoudre(c);
                alterne = alterne && de(c, "L1").allume != etat;
                etat = !etat;
            }
            verifieVrai("Va-et-vient : chaque commande change la lampe", alterne, true);
            c = ouvre("Inverser le sens");
            const double v = vitesseMoteur(de(c, "M1"), false);
            basculer(c, (int)(&de(c, "K2") - c.elems.data()));
            resoudre(c);
            verifieVrai("Inverseurs couples : le moteur change de sens", v != 0 && std::fabs(vitesseMoteur(de(c, "M1"), false) + v) < 1e-6, true);
        }
        for (int bits = 1; bits <= 4; ++bits) {
            const char* titres[] = {"MPI 15 : demi", "MPI 15 : additionneur 2", "MPI 15 : additionneur 3", "MPI 15 : additionneur 4"};
            Circuit c = ouvre(titres[bits - 1]);
            int faux = 0, lent = 0;
            for (int a = 0; a < 1 << bits; ++a)
                for (int b = 0; b < 1 << bits; ++b) {
                    for (int k = 0; k < bits; ++k) {
                        const std::string n = bits == 1 ? "" : std::to_string(k + 1);
                        de(c, "a" + n).ferme = (a >> k) & 1;
                        de(c, "b" + n).ferme = (b >> k) & 1;
                    }
                    lent = std::max(lent, resoudre(c).iterations);
                    int r = de(c, "r").allume << bits;
                    for (int k = 0; k < bits; ++k) r += de(c, bits == 1 ? "Somme" : "S" + std::to_string(k + 1)).allume << k;
                    faux += (r != a + b);
                }
            verifie("MPI 15 : toutes les additions sur " + std::to_string(bits) + " bit(s)", faux, 0, 0.1);
            verifieVrai("MPI 15 : vite stabilise", lent <= 6, true);
        }
        {
            Circuit c = ouvre("MPI 16 : le transistor");
            verifieVrai("MPI 16 : K1 ouvert", de(c, "L1").allume, false);
            de(c, "K1").ferme = true;
            resoudre(c);
            verifieVrai("MPI 16 : K1 ferme", de(c, "L1").allume, true);
            verifie("MPI 16 : courant de base (mA)", 1e3 * de(c, "T1").ic, 1.1, 0.05);
            de(c, "R1").valeur = 1;
            resoudre(c);
            verifieVrai("MPI 16 : sans resistance, la base grille", de(c, "T1").grillee, true);
            c = ouvre("MPI 16 : éclairage");
            verifieVrai("MPI 16 : dans l'ombre", de(c, "L1").allume, false);
            de(c, "LDR1").valeur2 = 100;
            resoudre(c);
            verifieVrai("MPI 16 : en pleine lumiere", de(c, "L1").allume, true);
            c = ouvre("MPI 16 : gain");
            verifie("MPI 16 : gain", de(c, "T1").i / de(c, "T1").ic, 100, 0.01);
            de(c, "Ub").valeur = 15;
            resoudre(c);
            verifie("MPI 16 : IC plafonne (mA)", 1e3 * de(c, "T1").i, 92, 1);
            c = ouvre("MPI 16 : détecteur");
            verifieVrai("MPI 16 : eau", de(c, "L1").allume, true);
            Circuit direct;
            pileSimple(direct);
            resoudre(direct);
            verifieVrai("MPI 16 : eau sans transistor", premier(direct, Kind::Lampe)->allume, false);
            c = ouvre("MPI 16 : montage Darlington");
            verifieVrai("MPI 16 : Darlington", de(c, "L1").allume, true);
            c = ouvre("MPI 16 : le transistor");
            de(c, "K1").ferme = true;
            de(c, "R1").valeur = 1e5;
            resoudre(c);
            verifieVrai("MPI 16 : un seul transistor a 100 kohm, lampe faible", eclatLampe(de(c, "L1")) < 0.2, true);
        }
        {
            // Quatre quarts de tour, un déplacement : le composant à trois bornes reste branché.
            Circuit c = ouvre("MPI 12 : amplificateur inverseur");
            int k = 0;
            while (c.elems[k].kind != Kind::Aop) ++k;
            Elem e = c.elems[k];
            for (int t = 0; t < 4; ++t) tourner(e);
            verifieVrai("AOP : quatre quarts de tour", e.a == c.elems[k].a && e.b == c.elems[k].b && troisiemeBorne(e) == troisiemeBorne(c.elems[k]), true);
            deplacer(c, k, 1, 0);
            resoudre(c);
            verifie("AOP deplace : toujours branche", de(c, "V2").u, -10, 0.01, "V");
            // Trois NON en boucle : pas d'état stable, et on le dit.
            Circuit o;
            o.ajouter(faire(Kind::Non, {0, 0}, {4, 0}));
            o.ajouter(faire(Kind::Fil, {4, 0}, {4, 4}));
            o.ajouter(faire(Kind::Fil, {4, 4}, {0, 4}));
            o.ajouter(faire(Kind::Fil, {0, 4}, {0, 0}));
            verifieVrai("Porte NON rebouclee : instable", resoudre(o).instable, true);
        }
    }

    std::printf("\n-- Fichiers de Crocodile Clips --\n");
    for (int version : {3, 4}) {
        const std::string v = "CKT v" + std::to_string(version) + " : ", octets = petitCkt(version);
        Circuit c;
        std::string erreur, note;
        verifieVrai(v + "s'ouvre", depuisOctets(c, octets, erreur, note), true);
        verifieVrai(v + "le composant inconnu est signale", note.find("Mystere") != std::string::npos, true);
        resoudre(c);
        const Elem* r = premier(c, Kind::Resistance);
        const Elem* k = premier(c, Kind::Interrupteur);
        const Elem* t = nullptr;
        for (const Elem& e : c.elems) if (e.kind == Kind::Boitier && e.modele == Modele::Texte) t = &e;
        verifieVrai(v + "tous les composants", r && k && t, true);
        if (!r || !k || !t) continue;
        verifie(v + "courant dans R", std::fabs(r->i) * 1e3, 20, 1e-3, "mA");
        verifie(v + "fil en l'air a 0 V", std::fabs(k->u), 9, 1e-2, "V");
        verifieVrai(v + "texte et accents", t->nom == "  Loi d'Ohm\nélève", true);
        Circuit relu;
        verifieVrai(v + "enregistre en .croc puis relu", depuisTexte(relu, versTexte(c), erreur) && versTexte(relu) == versTexte(c) &&
                    relu.elems.size() == c.elems.size() && relu.finesse == 2, true);
        const std::string avant = versTexte(c);
        bool refuse = true;
        for (std::size_t n = 0; n < octets.size(); ++n) refuse = refuse && !depuisOctets(c, octets.substr(0, n), erreur, note);
        verifieVrai(v + "fichier coupe : refuse, montage intact", refuse && versTexte(c) == avant, true);
    }
    {
        Banc n(Modele::Compteur10, 7, 3);
        n.met(0, true);
        for (int k = 0; k < 12; ++k) n.impulsion(1);
        verifie("Compteur decimal : 12 impulsions", n.etat(), 2, 0);
        n.met(2, true);
        verifie("Compteur decimal : remise a zero", n.etat(), 0, 0);
        Banc b(Modele::Compteur16, 7, 3);
        b.met(0, true);
        for (int k = 0; k < 12; ++k) b.impulsion(1);
        verifie("Compteur binaire : 12 impulsions", b.etat(), 12, 0);
        Banc d(Modele::BasculeD, 4, 2);
        d.met(0, true);
        verifie("Bascule D : attend l'horloge", d.etat(), 0, 0);
        d.impulsion(1);
        d.met(0, false);
        verifie("Bascule D : memorise", d.etat(), 1, 0);
        Banc j(Modele::BasculeJK, 7, 5);
        j.met(1, true); j.met(3, true);
        j.impulsion(2);
        verifie("Bascule JK : J = K = 1, change", j.etat(), 1, 0);
        j.impulsion(2);
        verifie("Bascule JK : rechange", j.etat(), 0, 0);
        Banc r(Modele::BasculeRS, 4, 2);
        r.impulsion(0);
        verifie("Bascule RS : S memorise", r.etat(), 1, 0);
        r.impulsion(1);
        verifie("Bascule RS : R efface", r.etat(), 0, 0);
    }
    {
        Circuit c;                                         // bobine, bobine, commun, repos, travail
        c.ajouter(puce(Modele::Relais, {{0, 0}, {0, 8}, {8, 0}, {12, 0}, {16, 0}}, 100, 4));
        c.ajouter(puce(Modele::Source, {{0, 0}}, 9));
        c.ajouter(puce(Modele::Source, {{0, 8}}, 0));
        resoudre(c);
        verifie("Relais : colle a 9 V", c.elems[0].etat, 1, 0);
        c.elems[1].valeur = 0;
        resoudre(c);
        verifie("Relais : retombe", c.elems[0].etat, 0, 0);
    }
    {
        Circuit c;
        c.ajouter(puce(Modele::Transformateur, {{0, 0}, {0, 8}, {8, 0}, {8, 8}}, 2));
        c.ajouter(puce(Modele::Source, {{0, 0}}, 10));
        c.ajouter(puce(Modele::Source, {{0, 8}}, 0));
        c.ajouter(faire(Kind::Resistance, {8, 0}, {8, 8}, 100));
        resoudre(c);
        verifie("Transformateur 2:1", std::fabs(c.elems[3].u), 5, 0.01, "V");
    }
    {
        Circuit c;                                         // anode, gâchette, cathode
        c.ajouter(puce(Modele::Thyristor, {{0, 0}, {4, 4}, {0, 8}}));
        c.ajouter(puce(Modele::Source, {{0, -8}}, 9));
        c.ajouter(faire(Kind::Resistance, {0, -8}, {0, 0}, 100));
        c.ajouter(puce(Modele::Source, {{0, 8}}, 0));
        c.ajouter(puce(Modele::Source, {{12, 4}}, 0));
        c.ajouter(faire(Kind::Resistance, {12, 4}, {4, 4}, 1000));
        resoudre(c);
        verifieVrai("Thyristor : bloque", std::fabs(c.elems[2].i) < 1e-4, true);
        c.elems[4].valeur = 9;
        resoudre(c);
        c.elems[4].valeur = 0;
        resoudre(c);
        verifieVrai("Thyristor : reste amorce sans gachette", std::fabs(c.elems[2].i) > 0.05, true);
    }
    {
        // V+, RAZ, décharge, seuil, déclenchement, 0 V, commande, sortie.
        Circuit c;
        c.ajouter(puce(Modele::Ne555, {{0, 0}, {4, 0}, {8, 0}, {12, 0}, {16, 0}, {20, 0}, {24, 0}, {28, 0}}));
        c.ajouter(puce(Modele::Source, {{0, 0}}, 9));
        c.ajouter(faire(Kind::Fil, {0, 0}, {4, 0}));
        c.ajouter(puce(Modele::Source, {{20, 0}}, 0));
        c.ajouter(faire(Kind::Resistance, {4, 0}, {8, 0}, 1e4));
        c.ajouter(faire(Kind::Resistance, {8, 0}, {12, 0}, 1e4));
        c.ajouter(faire(Kind::Fil, {12, 0}, {16, 0}));
        c.ajouter(faire(Kind::Condensateur, {16, 0}, {20, 0}, 1e-5));
        resoudre(c);
        int montees = 0, avant = c.elems[0].etat;
        for (int k = 0; k < 2150; ++k) {
            avancer(c, 1e-3);
            montees += c.elems[0].etat && !avant;
            avant = c.elems[0].etat;
        }
        verifie("555 astable : 0,29 s puis 0,69 (R1+2 R2) C par periode", montees, 9, 0);
    }
    {
        Circuit c;                                         // PNP : émetteur (b) au +, base tirée vers le 0 V
        Elem q = faire(Kind::Transistor, {0, 4}, {0, 0}, 100, 1);
        const Pt base = troisiemeBorne(q);
        c.ajouter(q);
        c.ajouter(puce(Modele::Source, {{0, 0}}, 9));
        c.ajouter(faire(Kind::Resistance, {0, 4}, {0, 12}, 100));
        c.ajouter(puce(Modele::Source, {{0, 12}}, 0));
        c.ajouter(faire(Kind::Resistance, base, {base.x - 8, base.y}, 1e5));
        c.ajouter(puce(Modele::Source, {{base.x - 8, base.y}}, 0));
        resoudre(c);
        verifie("PNP : IC = 100 IB", std::fabs(c.elems[2].i) * 1e3, 8.3, 0.1, "mA");
    }

    std::printf("\nBoîtiers de la barre\n");
    {
        int faux = 0, combien = 0;
        for (int m = (int)Modele::Source; m < (int)Modele::COUNT; ++m) {
            if ((Modele)m == Modele::Inverseur) continue;            // il a son propre dipôle
            for (int finesse : {1, 2}) {
                const Elem e = boitierNeuf((Modele)m, finesse);
                ++combien;
                if (!pattesCorrectes(e) || e.pattes.empty() || e.coin1 == e.coin2) ++faux;
                for (std::size_t i = 0; i < e.pattes.size(); ++i)
                    for (std::size_t j = 0; j < i; ++j) if (e.pattes[i] == e.pattes[j]) ++faux;
            }
        }
        verifie("Tous ont leurs bornes, toutes distinctes", faux, 0, 0);
        verifieVrai("Il y en a une trentaine", combien >= 60, true);
        int derive = 0, retour = 0;                        // tourner sur place, et revenir après quatre quarts de tour
        for (int m = (int)Modele::Source; m < (int)Modele::COUNT; ++m) {
            if ((Modele)m == Modele::Inverseur) continue;
            Elem e = boitierNeuf((Modele)m, 1);
            const Pt depart = e.a;
            auto centre = [&]() { return std::pair<int, int>{4 * e.a.x + e.coin1.x + e.coin2.x, 4 * e.a.y + e.coin1.y + e.coin2.y}; };
            const auto c0 = centre();
            for (int k = 0; k < 4; ++k) {
                const Pt c1 = e.coin1, c2 = e.coin2;
                tourner(e);
                recentrer(e, c1, c2, 1);
                derive = std::max({derive, std::abs(centre().first - c0.first), std::abs(centre().second - c0.second)});
            }
            if (e.a != depart) ++retour;
        }
        verifieVrai("Tourner : chacun reste sur place, a un pas pres", derive <= 4, true);
        verifie("Tourner : quatre fois, retour au depart", retour, 0, 0);
    }
    {
        Circuit c;                                         // l'aide de l'original : 4 V pour coller, 2 V pour décoller
        c.ajouter(neuf(Modele::Relais, {0, 0}));
        c.ajouter(puce(Modele::Source, {{0, 0}}, 0));
        c.ajouter(puce(Modele::Source, {{0, 4}}, 0));
        const double essais[][2] = {{3.9, 0}, {4.1, 1}, {2.1, 1}, {1.9, 0}};
        for (const auto& x : essais) {
            c.elems[1].valeur = x[0];
            resoudre(c);
            verifie("Relais neuf a " + fmtTension(x[0]), c.elems[0].etat, x[1], 0);
        }
    }

    std::printf("\nMécanique\n");
    {
        Circuit c;                                         // F = m a, puis plus de force : vitesse constante
        c.ajouter(neuf(Modele::Masse, {0, 0}, 2));
        Elem f = neuf(Modele::Force, {0, 0}, 0.01);
        f.etat = 1;
        c.ajouter(f);
        resoudre(c);
        laisser(c, 1);
        verifie("Masse : v = F t / m", c.elems[0].v * 1e3, 5.0, 0.01, "mm/s");
        verifie("Masse : x = F t2 / 2 m", c.elems[0].x * 1e3, 2.5, 0.02, "mm");
        c.elems[1].etat = 0;
        laisser(c, 1);
        verifie("Masse : sans force, elle garde sa vitesse", c.elems[0].v * 1e3, 5.0, 0.01, "mm/s");
        laisser(c, 20);
        verifie("Masse : arretee par la butee", c.elems[0].v, 0, 1e-12);
        verifie("Masse : au bout de sa course", c.elems[0].x, butees(c.elems[0]).second, 1e-9);
        Circuit lu;
        std::string erreur;
        c.elems[0].v = 0.0125;
        verifieVrai("Masse : le .croc se relit", depuisTexte(lu, versTexte(c), erreur), true);
        verifieVrai("Masse : position et vitesse gardees", lu.elems.size() == 2 && lu.elems[0].x == c.elems[0].x && lu.elems[0].v == 0.0125, true);
        const std::string t = versTexte(c);
        std::string casse = t;
        casse.replace(casse.find(" 2 0 "), 5, " 0 0 ");
        verifieVrai("Masse nulle : fichier refuse", depuisTexte(lu, casse, erreur), false);
    }
    {
        Circuit c;                                         // ressort et masse : T = 2 pi racine(m / k)
        c.ajouter(neuf(Modele::Masse, {0, 0}, 1));
        c.ajouter(neuf(Modele::Ressort, {12, 0}, 40));
        c.elems[0].x = 0.012;
        c.elems[1].x = 0.004;
        resoudre(c);
        double maxi = 0;
        int passages = 0;
        double avant = c.elems[1].x;
        for (int k = 0; k < 600; ++k) {
            avancer(c, 1.0 / 60);
            passages += avant < 0 && c.elems[1].x >= 0;
            avant = c.elems[1].x;
            if (k > 500) maxi = std::max(maxi, c.elems[1].x);
        }
        verifie("Ressort : 10 oscillations en 10 s (T = 0,993 s)", passages, 10, 0);
        verifie("Ressort : il ne perd pas d'energie", maxi * 1e3, 4.0, 0.1, "mm");
    }
    {
        Circuit c;                                         // loi de Hooke, sans masse
        c.ajouter(neuf(Modele::Ressort, {0, 0}, 2));
        Elem f = neuf(Modele::Force, {0, 0}, 0.01);
        f.etat = 3;
        c.ajouter(f);
        resoudre(c);
        laisser(c, 2);
        verifie("Ressort : x = F / k, etire", c.elems[0].x * 1e3, -5.0, 0.01, "mm");
    }
    for (int choc = 0; choc < 3; ++choc) {
        Circuit c;
        c.ajouter(neuf(Modele::Chariots, {0, 0}, 2));
        Elem& e = c.elems[0];
        e.etat = choc;
        e.x2 = 0.03;
        e.v = 0.03;
        resoudre(c);
        laisser(c, 1.35);
        const double p = 2 * c.elems[0].v + c.elems[0].v2, ec = c.elems[0].v * c.elems[0].v + 0.5 * c.elems[0].v2 * c.elems[0].v2;
        const std::string nom = choc == 0 ? "Choc elastique" : choc == 1 ? "Choc mou" : "Choc sur ressort";
        verifie(nom + " : quantite de mouvement gardee", p * 1e3, 60, 0.1, "g.m/s");
        verifie(nom + " : energie", ec * 1e6, choc == 1 ? 600 : 900, 10, "uJ");
    }
    {
        Circuit c;                                         // moteur à 60 tr/min, petite roue 8 dents, grande roue 16
        c.ajouter(neuf(Modele::Engrenages, {0, 0}));
        c.ajouter(neuf(Modele::MoteurVitesse, {0, 0}, 60));
        const Elem roue = c.elems[0];
        c.ajouter(neuf(Modele::Volant, {roue.pattes[3].x, roue.pattes[3].y}));
        resoudre(c);
        laisser(c, 2);
        verifie("Engrenage : la grande roue tourne deux fois moins vite, en sens contraire", c.elems[2].v / c.elems[1].v, -0.5, 1e-9);
        verifie("Engrenage : 30 tr/min", std::fabs(c.elems[2].v) * 60 / 6.283185, 30, 0.01, "tr/min");
    }
    {
        Circuit c;                                         // moteur de 6 V à vide
        c.ajouter(neuf(Modele::MoteurCC, {0, 0}));
        c.ajouter(puce(Modele::Source, {{0, 0}}, 6));
        c.ajouter(puce(Modele::Source, {{0, 4}}, 0));
        resoudre(c);
        verifie("Moteur : 1,86 A au demarrage", c.elems[0].iPattes[0], 1.86, 0.01, "A");
        laisser(c, 5);
        verifie("Moteur a vide : environ 0,3 A", c.elems[0].iPattes[0], 0.3, 0.02, "A");
        verifie("Moteur a vide : environ 9000 tr/min", -c.elems[0].v * 60 / 6.283185 / 1000, 9.0, 0.7, "milliers");
        c.ajouter(neuf(Modele::Volant, {1, 1}, 1e-4));
        c.ajouter(neuf(Modele::Microrupteur, {20, 20}));
        resoudre(c);
        laisser(c, 1);
        verifieVrai("Moteur et volant : meme axe, meme vitesse", c.elems[3].v == c.elems[0].v, true);
        verifieVrai("Moteur qui force : il prend plus de courant", c.elems[0].iPattes[0] > 0.3, true);
    }
    {
        Circuit c;                                         // microrupteur poussé par une force
        c.ajouter(neuf(Modele::Microrupteur, {0, 0}));
        Elem f = neuf(Modele::Force, {0, 0}, 1);
        c.ajouter(f);
        c.ajouter(puce(Modele::Source, {{6, -2}}, 5));
        c.ajouter(faire(Kind::Resistance, {6, 2}, {6, 6}, 100));
        c.ajouter(puce(Modele::Source, {{6, 6}}, 0));
        resoudre(c);
        laisser(c, 1);
        verifie("Microrupteur : ouvert", c.elems[3].i, 0, 1e-9, "A");
        c.elems[1].etat = 1;
        laisser(c, 2);
        verifie("Microrupteur pousse : ferme", std::fabs(c.elems[3].i) * 1e3, 50, 0.1, "mA");
        c.elems[1].etat = 0;
        laisser(c, 2);
        verifie("Microrupteur lache : il se rouvre", c.elems[3].i, 0, 1e-9, "A");
    }
    {
        Circuit c;
        RapportCkt r;
        std::string erreur;
        verifieVrai("CKT mecanique : lu", depuisCkt(c, cktMecanique(), r, erreur), true);
        verifieVrai("CKT mecanique : plus rien d'ignore", r.nonSimules.empty(), true);
        verifieVrai("CKT mecanique : force de 2 N vers la droite", c.elems.size() == 2 && c.elems[0].valeur == 2 && c.elems[0].etat == 1, true);
        verifie("CKT mecanique : la masse part du milieu", c.elems.size() == 2 ? c.elems[1].x * 1e3 : -1, 20, 1e-6, "mm");
        laisser(c, 0.2);
        verifie("CKT mecanique : elle accelere de 0,5 m/s2", c.elems.back().v * 1e3, 110, 0.5, "mm/s");
    }

    std::printf("\nSon\n");
    {
        Circuit c;
        c.ajouter(neuf(Modele::HautParleur, {0, 0}));
        c.ajouter(faire(Kind::Gbf, {0, 1}, {0, 0}, 2, 440));
        c.elems[1].calibre = 1;
        resoudre(c);
        const std::vector<float> s = boucleSonore(c, kTauxSon, 5.0);
        double e = 0;
        int passages = 0;
        for (std::size_t k = 0; k < s.size(); ++k) { e += s[k] * s[k]; passages += s[k] < 0 && s[(k + 1) % s.size()] >= 0; }
        verifie("La 440 : sa hauteur", s.empty() ? 0 : (double)passages * kTauxSon / s.size(), 440, 1.5, "Hz");
        verifie("La 440 : sa force", s.empty() ? 0 : std::sqrt(e / s.size()), 1.414, 0.02, "V");
        verifieVrai("La 440 : la boucle se referme sans saut", !s.empty() && std::fabs(s.front() - s.back()) < 0.3, true);
        c.elems[1].valeur2 = 1;
        resoudre(c);
        verifieVrai("1 Hz : trop grave, rien a jouer", boucleSonore(c, kTauxSon, 5.0).empty(), true);
    }

    std::printf("\nOscilloscope de paillasse\n");
    {
        // Lecture d'une trace : sa tension à une abscisse, et la durée entre deux montées.
        auto lu = [](const TraceOscillo& t, double x) {
            for (std::size_t k = 1; k < t.x.size(); ++k)
                if (t.x[k] >= x && t.x[k] > t.x[k - 1]) return t.v1[k - 1] + (t.v1[k] - t.v1[k - 1]) * (x - t.x[k - 1]) / (t.x[k] - t.x[k - 1]);
            return -99.0;
        };
        auto periode = [](const TraceOscillo& t, double milieu) {
            std::vector<double> m;
            for (std::size_t k = 2; k < t.x.size(); ++k) if (t.v1[k - 1] < milieu && t.v1[k] >= milieu) m.push_back(t.x[k]);
            return m.size() < 2 ? 0.0 : (m.back() - m.front()) / (double)(m.size() - 1);
        };
        auto montage = [](double volts, double hertz, int forme) {
            Circuit c;
            c.ajouter(faire(Kind::Gbf, {0, 4}, {0, 0}, volts, hertz));
            c.elems[0].calibre = forme;
            c.ajouter(faire(Kind::Resistance, {0, 0}, {0, 4}, 1000));
            c.construireNetlist();
            resoudre(c);
            avancer(c, 0.000137);
            return c;
        };
        {
            Oscillo o;
            Circuit vide;
            o.voie[0].source = kSondeCalibration;
            o.tempsA = 10;                                  // 0,2 ms/div
            o.suivre(vide, 0.0003, true, 1);
            verifie("Calibration : une trace", (double)o.traces.size(), 1, 0);
            verifieVrai("Calibration : synchronisee", o.declenche, true);
            verifie("Calibration : 1 kHz, soit 5 div", o.traces.empty() ? 0 : periode(o.traces[0], 0.25), 5, 0.03, "div");
            verifie("Calibration : 0,5 V juste apres la montee", o.traces.empty() ? 0 : lu(o.traces[0], 0.1), 0.5, 1e-6, "V");
            o.voie[0].couplage = Couplage::CA;
            o.suivre(vide, 0.0003, false, 1);
            verifie("Couplage CA : centree sur zero", lu(o.traces[0], 0.1), 0.25, 0.01, "V");
            o.voie[0].couplage = Couplage::Masse;
            o.suivre(vide, 0.0003, false, 1);
            verifie("Couplage GND : ligne de zero", lu(o.traces[0], 0.1), 0, 1e-9, "V");
            verifieVrai("Couplage GND : plus de synchronisation", o.declenche, false);
        }
        {
            Circuit c = montage(2, 1000, 1);
            Oscillo o;
            o.voie[0].source = c.elems[0].nom;
            o.tempsA = 10;
            o.suivre(c, 0, true, 1);
            verifie("Sinusoide : part de zero", lu(o.traces[0], 0.0001), 0, 0.01, "V");
            verifie("Sinusoide : en montant", lu(o.traces[0], 1.25), 2, 0.01, "V");
            verifie("Sinusoide : 5 div par periode", periode(o.traces[0], 0), 5, 0.02, "div");
            verifie("Sinusoide : 2 div de haut a 1 V/div", o.ordonnee(o.traces[0], 63), 2, 0.05, "div");
            o.descente = true;
            o.suivre(c, 0, false, 1);
            verifie("Pente descendante", lu(o.traces[0], 1.25), -2, 0.01, "V");
            o.descente = false;
            o.niveau = 0.5;
            o.suivre(c, 0, false, 1);
            verifie("Niveau a mi-hauteur : part de 1 V", lu(o.traces[0], 0.0001), 0.98, 0.01, "V");
            o.niveau = 0;
            o.tempsA = 7;
            o.finT = 0.5;                                   // 2 ms/div non etalonne : 4 ms
            o.suivre(c, 0, false, 1);
            verifie("Base de temps non etalonnee", periode(o.traces[0], 0), 0.25, 0.01, "div");
            o.finT = 1;
            o.tempsA = 8;
            o.fois10 = true;
            o.positionX = 0.2;
            o.suivre(c, 0, false, 1);
            {
                std::vector<double> m;
                const TraceOscillo& t = o.traces[0];
                for (std::size_t k = 3; k < t.x.size(); ++k) if ((t.v1[k] < 0) != (t.v1[k - 1] < 0)) m.push_back(o.abscisse(t, k));
                verifie("x10 : une demi-periode occupe 5 div", m.size() == 2 ? m[1] - m[0] : 0, 5, 0.05, "div");
            }
            o.positionX = 0;
            o.fois10 = false;
            o.horizontal = Horizontal::Alt;
            o.retardB = 2.25;
            o.tempsB = 11;                                  // B : 0,1 ms/div
            o.suivre(c, 0, false, 1);
            verifie("Base B : deux traces", (double)o.traces.size(), 2, 0);
            verifie("Base B : part 2,25 div plus loin, au sommet", o.traces.size() == 2 ? lu(o.traces[1], 0.01) : 0, 2, 0.01, "V");
            verifie("Base B : dix fois plus etalee", o.traces.size() == 2 ? periode(o.traces[1], 0) : 1, 0, 0);
            o.niveauB = 0;                                  // B attend elle aussi un declenchement
            o.suivre(c, 0, false, 1);
            verifie("Base B declenchee : part au passage suivant par zero", o.traces.size() == 2 ? lu(o.traces[1], 0.01) : 9, 0, 0.02, "V");
            verifie("Base B declenchee : a 3 div", o.traces.size() == 2 ? o.traces[0].debutB : 0, 3, 0.03, "div");
            o.horizontal = Horizontal::A;
            o.mode = ModeDecl::Normal;
            o.niveau = 0.5;                                 // 4 div : jamais atteint
            o.suivre(c, 0, false, 1);
            verifie("Normal, niveau trop haut : ecran vide", (double)o.traces.size(), 0, 0);
            o.mode = ModeDecl::Auto;
            o.source = SourceDecl::Externe;
            o.suivre(c, 0, false, 1);
            verifieVrai("Source externe debranchee : defile", o.declenche, false);
            verifieVrai("Source externe debranchee : trace visible", !o.traces.empty(), true);
            o.source = SourceDecl::Vertical;
            o.marche = false;
            o.suivre(c, 0, false, 1);
            verifieVrai("Eteint : plus rien", o.traces.empty(), true);
        }
        {
            Circuit c = montage(2, 1000, 1);
            c.ajouter(faire(Kind::Gbf, {40, 4}, {40, 0}, 1, 370));
            c.elems[2].calibre = 1;
            c.ajouter(faire(Kind::Resistance, {40, 0}, {40, 4}, 1000));
            resoudre(c);
            Oscillo o;
            o.voie[0].source = c.elems[0].nom;
            o.voie[1].source = c.elems[2].nom;
            o.voies = Voies::Deux;
            o.suivre(c, 0, true, 1);
            bool stable = true;
            for (int k = 0; k < 5; ++k) {
                avancer(c, 0.0171);
                o.suivre(c, 1, false, 1);
                for (const TraceOscillo& t : o.traces) if (t.eclat > 0.5 && std::fabs(t.voie ? t.v2[1] : t.v1[1]) > 0.05) stable = false;
            }
            verifieVrai("ALT, source verticale : deux frequences sans rapport, stables", stable && o.declenche, true);
            o.voie[1].source = o.voie[0].source;
            o.partage = Partage::Add;
            o.suivre(c, 1, false, 1);
            verifie("ADD : 2 V + 2 V", o.traces.empty() ? 0 : *std::max_element(o.traces.back().v1.begin(), o.traces.back().v1.end()) * 2, 4, 0.01, "V");
            double sommet = 0;
            for (std::size_t k = 0; !o.traces.empty() && k < o.traces.back().x.size(); ++k) sommet = std::max(sommet, o.ordonnee(o.traces.back(), k));
            verifie("ADD : 4 div a 1 V/div", sommet, 4, 0.01, "div");
            o.voie[1].inverse = true;
            o.suivre(c, 1, false, 1);
            double pire = 0;
            for (const TraceOscillo& t : o.traces) if (t.eclat > 0.5) for (std::size_t k = 0; k < t.x.size(); ++k) pire = std::max(pire, std::fabs(o.ordonnee(t, k)));
            verifie("ADD et INV : la difference est nulle", pire, 0, 1e-6, "div");
            o.xy = true;
            o.voie[1].inverse = false;
            o.suivre(c, 1, false, 1);
            double ecart = 0;
            for (const TraceOscillo& t : o.traces) for (std::size_t k = 0; k < t.x.size(); ++k) ecart = std::max(ecart, std::fabs(o.abscisse(t, k) - 5 - o.ordonnee(t, k)));
            verifie("X-Y de deux signaux egaux : une diagonale", ecart, 0, 1e-6, "div");
        }
        {
            Circuit c = montage(2, 1000, 4);                // une voix : plusieurs montees par periode
            Oscillo o;
            o.voie[0].source = c.elems[0].nom;
            o.tempsA = 11;
            o.niveau = 0.3;
            bool simple = false, multiple = false;
            for (int k = 0; k <= 20; ++k) {
                o.retenue = k / 20.0;
                o.suivre(c, 1, false, 1);
                (o.traces.size() > 1 ? multiple : simple) = true;
            }
            verifieVrai("Retenue : elle peut rendre l'image simple", simple, true);
            verifieVrai("Retenue : mal reglee, l'image se dedouble", multiple, true);
        }
        {
            Circuit c;                                      // charge d'un condensateur, balayage unique
            c.ajouter(faire(Kind::Pile, {0, 4}, {0, 0}, 5));
            Elem k = faire(Kind::Interrupteur, {0, 0}, {4, 0});
            k.ferme = false;
            c.ajouter(k);
            c.ajouter(faire(Kind::Resistance, {4, 0}, {8, 0}, 1000));
            c.ajouter(faire(Kind::Condensateur, {8, 0}, {8, 4}, 1e-6));
            c.ajouter(faire(Kind::Fil, {8, 4}, {0, 4}));
            resoudre(c);
            Oscillo o;
            o.voie[0].source = c.elems[3].nom;
            o.tempsA = 9;                                   // 0,5 ms/div, tau = 1 ms
            o.niveau = 0.0625;                              // 0,5 V
            o.armer();
            for (int i = 0; i < 5; ++i) { avancer(c, 0.016); o.suivre(c, 0.016, i == 0, 1); }
            verifieVrai("Unique : arme, rien ne se passe", o.arme && o.traces.empty(), true);
            c.elems[1].ferme = true;
            resoudre(c);
            o.suivre(c, 0.016, true, 1);
            verifieVrai("Unique : parti a la fermeture", !o.arme && o.traces.size() == 1, true);
            const double t0 = -std::log(1 - 0.1);           // instant ou uC = 0,5 V, en ms
            verifie("Unique : uC une constante de temps plus loin", o.traces.empty() ? 0 : lu(o.traces[0], 2), 5 * (1 - std::exp(-t0 - 1)), 0.02, "V");
            for (int i = 0; i < 20; ++i) { avancer(c, 0.016); o.suivre(c, 0.016, false, 1); }
            verifieVrai("Unique : l'image reste", o.traces.size() == 1, true);
        }
        {
            Circuit c = montage(3, 2, 1);                   // 2 Hz a 0,1 s/div : le spot se suit a l'oeil
            Oscillo o;
            o.voie[0].source = c.elems[0].nom;
            o.tempsA = 2;
            for (int k = 0; k < 190; ++k) { avancer(c, 1.0 / 60); o.suivre(c, 1.0 / 60, k == 0, 1); }
            const TraceOscillo* pleine = nullptr;
            for (const TraceOscillo& t : o.traces) if (!t.x.empty() && t.x.back() >= 9.9) pleine = &t;
            verifieVrai("Balayage lent : un passage complet, synchronise", pleine && o.declenche, true);
            verifie("Balayage lent : 5 div par periode", pleine ? periode(*pleine, 0) : 0, 5, 0.06, "div");
        }
        {
            Circuit c = montage(2, 1000, 1);
            Oscillo o;
            o.voie[0].source = c.elems[0].nom;
            o.autoregler(c);
            verifie("Reglage automatique : 1 V/div", o.voltsDiv(0), 1, 0, "V");
            verifie("Reglage automatique : 0,5 ms/div", o.dureeA() * 1e3, 0.5, 1e-9, "ms");
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < 10; ++k) { o.descente = k % 2; o.suivre(c, 0, false, 1); }
            std::printf("        -> acquisition : %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 10);
        }
    }

    std::printf("\n%d verifications, %d echec(s)\n", total, echecs);
    return echecs == 0 ? 0 : 1;
}
