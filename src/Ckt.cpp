// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

#include "Ckt.h"

#include "Solver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>

namespace croc {
namespace {

// ── Lecture ──────────────────────────────────────────────────────────────
//
// Le fichier est une archive MFC (CArchive) : chaque objet est précédé d'une
// étiquette de 16 bits. 0xFFFF annonce une classe nouvelle et son nom ; 0x8000 + n,
// la classe déjà vue au rang n ; n seul, un objet déjà lu ; 0, rien. Vient ensuite la
// liste de ses enfants, finie par 0, puis son rectangle à l'écran et ses données.

struct Objet {
    std::string classe;
    std::vector<Objet*> enfants;
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;    // en pixels ; x2 et y2 exclus
    int sens = 0;
    std::string texte;
    double v = 0, m = 1, amplitude = 0;
    int position = 0;                      // curseur, levier, touche
    int noeud = 0;
    double volts = 0, amperes = 0;
    int etat = 0;
    std::string queue;                     // octets propres à la classe
};

struct Illisible : std::runtime_error { using std::runtime_error::runtime_error; };

bool parmi(const std::string& s, std::initializer_list<const char*> l)
{
    return std::any_of(l.begin(), l.end(), [&](const char* x) { return s == x; });
}

struct Lecteur {
    const std::string& b;
    std::size_t p = 0;
    int version = 0;
    int profondeur = 0;
    // Classes et objets partagent la même numérotation, à partir de 1.
    struct Entree { std::string classe; Objet* objet = nullptr; };
    std::vector<Entree> table{{}};
    std::vector<std::unique_ptr<Objet>> objets;

    explicit Lecteur(const std::string& octets) : b(octets) {}

    void exiger(std::size_t n) const { if (n > b.size() - p) throw Illisible("il est incomplet"); }
    int octet() { exiger(1); return (std::uint8_t)b[p++]; }
    int mot() { const int bas = octet(); return bas | octet() << 8; }
    int motSigne() { const int v = mot(); return v >= 0x8000 ? v - 0x10000 : v; }
    std::string brut(std::size_t n) { exiger(n); p += n; return b.substr(p - n, n); }
    double reel()
    {
        std::uint64_t n = 0;
        for (int k = 0; k < 8; ++k) n |= (std::uint64_t)octet() << (8 * k);
        double v;
        std::memcpy(&v, &n, sizeof v);
        return std::isfinite(v) ? v : 0.0;
    }

    std::string classeNouvelle()
    {
        mot();                              // numéro de version de la classe
        const int n = mot();
        if (n > 60) throw Illisible("son contenu n'est pas celui attendu");
        const std::string nom = brut(n);
        if (nom.empty() || nom[0] != 'C') throw Illisible("son contenu n'est pas celui attendu");
        table.push_back({nom, nullptr});
        return nom;
    }

    // Chaîne précédée de sa longueur, en Windows-1252, rendue en UTF-8.
    std::string chaine()
    {
        static const unsigned haut[32] = {
            0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
            0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178};
        std::size_t n = octet();
        if (n == 255) n = mot();
        std::string s;
        for (char brute : brut(n)) {
            unsigned c = (std::uint8_t)brute;
            if (c >= 0x80 && c < 0xA0) c = haut[c - 0x80];
            if (c < 0x20) { if (c == '\n') s += '\n'; else if (c == '\t') s += ' '; }
            else if (c < 0x80) s += (char)c;
            else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
            else { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
        }
        return s;
    }

    // Octets propres à chaque classe, après ce qui est commun à toutes.
    std::size_t tailleQueue(const Objet& o, bool composant) const
    {
        struct Cas { const char* classe; int v3, v4; };
        static const Cas cas[] = {
            {"CCrossOver", 2, 2}, {"CSineValue", 20, 20}, {"COpampSupply", 4, 49}, {"CProbe", 8, 16}, {"CGroupBox", 1, 11},
            {"CCapacitor", 8, 18}, {"CCapacitorH", 8, 18}, {"CECapacitorU", 8, 18}, {"CNPN", 8, 10}, {"CPNP", 8, 10},
            {"CLoudSpeaker", 8, 30}, {"CSevenSegmentDisplay", 16, 26}, {"CVPulse", 0, 12}, {"CMotorEM", 0, 58}, {"CMotorEMH", 0, 58},
            {"CResize", 2, 12}, {"CKnob", 2, 12}, {"CDirectionKey", 2, 6}, {"CForce", 2, 12}, {"CMassComp", 16, 90},
            {"CSpringFixed", 16, 98}, {"CTrolleys", 0, 48}, {"CPulley", 0, 66}, {"CFlywheel", 42, 52}, {"CTwoCogs", 84, 94},
            {"CChain", 84, 94}, {"CRackPin", 58, 68}, {"CVelSource", 2, 12}};
        for (const Cas& c : cas) if (o.classe == c.classe) return version >= 4 ? c.v4 : c.v3;
        return composant && version >= 4 ? 10 : 0;
    }

    Objet* lire()
    {
        const int etiquette = mot();
        if (etiquette == 0) return nullptr;
        std::string classe;
        if (etiquette == 0xFFFF) classe = classeNouvelle();
        else {
            const std::size_t rang = etiquette & 0x7FFF;
            if (rang >= table.size()) throw Illisible("son contenu n'est pas celui attendu");
            if (!(etiquette & 0x8000)) {
                if (!table[rang].objet) throw Illisible("son contenu n'est pas celui attendu");
                return table[rang].objet;
            }
            if (table[rang].objet || table[rang].classe.empty()) throw Illisible("son contenu n'est pas celui attendu");
            classe = table[rang].classe;
        }
        if (++profondeur > 60) throw Illisible("son contenu n'est pas celui attendu");

        objets.push_back(std::make_unique<Objet>());
        Objet& o = *objets.back();
        o.classe = classe;
        table.push_back({"", &o});
        const bool v4 = version >= 4;

        if (classe == "CMechTerm") { o.queue = brut(32); lire(); brut(8); }
        while (Objet* enfant = lire()) o.enfants.push_back(enfant);
        o.x1 = motSigne(); o.y1 = motSigne(); o.x2 = motSigne(); o.y2 = motSigne();
        if (o.x2 < o.x1 || o.y2 < o.y1) throw Illisible("il contient un élément inconnu (" + classe + ")");
        mot();                                                  // ordre de superposition
        if (v4) o.sens = mot();

        bool composant = false;
        if (parmi(classe, {"CPart"})) { --profondeur; return &o; }
        if (parmi(classe, {"CText", "CMeter", "CTextLabel", "CTextCallsParent"})) {
            o.texte = chaine();
            brut(6);
        } else if (parmi(classe, {"CValue", "CDummyValue", "CValueBigUnits", "CSineValue", "CFixedValue", "CThermValue"})) {
            o.texte = chaine();
            brut(6);
            o.v = reel();
            o.m = reel();
            octet();                                            // préfixe : k, m, µ…
            if (v4) { chaine(); mot(); } else octet();          // unité
            if (!v4 && classe == "CValueBigUnits") chaine();
            if (classe == "CSineValue") {
                o.amplitude = reel();
                if (v4) { reel(); octet(); chaine(); mot(); }
            }
        } else if (parmi(classe, {"CTerminal", "CMechTerm"})) {
            mot();
            if (!v4) o.sens = mot();
            o.noeud = mot();
            mot();
            o.volts = reel();
            o.amperes = reel();
            if (v4) mot();
            --profondeur;
            return &o;
        } else if (classe == "CWire") {
            mot();
            if (!v4) o.sens = mot();
            o.noeud = mot();
        } else if (parmi(classe, {"CKey", "CToggle", "CLatchKey", "CSlider", "CLamp", "CMercury", "CWaterLevel"})) {
            o.position = mot();
            lire();
            if (v4) mot();
        } else if (std::any_of(o.enfants.begin(), o.enfants.end(), [](const Objet* e) { return parmi(e->classe, {"CTerminal", "CMechTerm"}); })) {
            brut(6);
            o.etat = mot();
            composant = true;
        }
        o.queue = brut(tailleQueue(o, composant));
        --profondeur;
        return &o;
    }

    // Légendes, composants, fils, sondes.
    std::vector<std::vector<Objet*>> tout()
    {
        for (const char* attendu : {"CCircuit", "CSerializeHack"}) {
            if (mot() != 0xFFFF || classeNouvelle() != attendu) throw Illisible("ce n'est pas un montage Crocodile Clips");
            table.push_back({});
        }
        brut(10);
        version = mot();
        if (version != 3 && version != 4) throw Illisible("sa version (" + std::to_string(version) + ") est inconnue");
        std::vector<std::vector<Objet*>> listes;
        for (int k = 0; k < 4; ++k) {
            const Objet* tete = lire();
            if (!tete || tete->classe != "CPart") throw Illisible("son contenu n'est pas celui attendu");
            listes.push_back(tete->enfants);
        }
        return listes;
    }
};

// ── Traduction ───────────────────────────────────────────────────────────

enum { Haut, Droite, Bas, Gauche };

// Portes et puces de la famille 74ACT : 0,4 V perdus sous 24 mA.
constexpr double kRSortieCmos = 17.0;
constexpr int kPas = 8;          // toutes les bornes sont sur une grille de 8 pixels

int division(int a) { return (int)std::floor((double)a / kPas + 0.5); }

Pt pointDe(const Objet& t, int version)
{
    static const int v3[] = {Haut, Bas, Gauche, Droite};
    // Axe d'une roue : dessiné en biais, vers le haut à droite ou vers le bas à gauche.
    if (t.classe == "CMechTerm" && t.sens >= 4)
        return version < 4 && t.sens == 6 ? Pt{division(t.x1), division(t.y2 - 1)} : Pt{division(t.x2 - 1), division(t.y1)};
    const int sens = version >= 4 ? t.sens & 3 : v3[t.sens & 3];
    const int x = sens == Droite ? t.x2 - 1 : t.x1, y = sens == Bas ? t.y2 - 1 : t.y1;
    return {division(x), division(y)};
}

Pt versLExterieur(const Objet& t, int version)
{
    static const int v3[] = {Haut, Bas, Gauche, Droite};
    static const Pt d[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    return d[version >= 4 ? t.sens & 3 : v3[t.sens & 3]];
}

double reel(const std::string& octets, std::size_t ou)
{
    double v = 0;
    if (ou + 8 <= octets.size()) std::memcpy(&v, octets.data() + ou, 8);
    return std::isfinite(v) && std::fabs(v) < 1e9 ? v : 0.0;
}

// Objets mécaniques, et leur nom en français.
const char* nomMecanique(const std::string& classe)
{
    static const std::map<std::string, const char*> noms = {
        {"CForce", "Force"}, {"CMassComp", "Masse"}, {"CSpringFixed", "Ressort"}, {"CTrolleys", "Chariots"}, {"CFlywheel", "Volant"},
        {"CTwoCogs", "Engrenage"}, {"CPulley", "Poulie"}, {"CVelSource", "Moteur mécanique"}, {"CChain", "Chaîne"}, {"CRackPin", "Crémaillère"}};
    const auto it = noms.find(classe);
    return it == noms.end() ? nullptr : it->second;
}

struct Traducteur {
    int version;
    RapportCkt& rapport;
    Circuit c;
    std::map<std::string, int> inertes;
    std::map<int, int> numeros;            // par type : 1, 2, 3…
    int rang = -1;                         // du composant en cours
    double niveau = 5.0;                   // tension du niveau logique 1
    double rInterne = 0.0;                 // des piles
    std::set<int> entraine;                // nœuds mécaniques où une roue est fixée

    static const Objet* enfant(const Objet& o, std::initializer_list<const char*> classes)
    {
        for (const Objet* e : o.enfants) if (parmi(e->classe, classes)) return e;
        return nullptr;
    }
    static double valeurDe(const Objet& o, double defaut)
    {
        const Objet* v = enfant(o, {"CValue", "CDummyValue", "CValueBigUnits", "CFixedValue", "CThermValue"});
        return v ? v->v * v->m : defaut;
    }

    Elem& ajouter(Kind k, Pt a, Pt b, double valeur = 0, double valeur2 = 0)
    {
        Elem e;
        e.kind = k;
        e.a = a;
        e.b = b;
        e.valeur = valeur;
        e.valeur2 = valeur2;
        // Même numérotation pour les types qui partagent leur lettre (diode et DEL…).
        if (*prefixeKind(k)) {
            int famille = 0;
            while (std::string(prefixeKind((Kind)famille)) != prefixeKind(k)) ++famille;
            e.nom = prefixeKind(k) + std::to_string(++numeros[famille]);
        }
        c.elems.push_back(e);
        return c.elems.back();
    }
    void fil(Pt a, Pt b) { if (a != b) ajouter(Kind::Fil, a, b); }

    Elem& boitier(Modele m, const Objet& o, const std::vector<Pt>& p, double valeur = 0, double valeur2 = 0)
    {
        const Pt a = p.empty() ? Pt{division(o.x1), division(o.y1)} : p[0];
        Elem& e = ajouter(Kind::Boitier, a, {a.x + 1, a.y}, valeur, valeur2);
        e.modele = m;
        for (Pt q : p) e.pattes.push_back({q.x - a.x, q.y - a.y});
        auto demi = [](int px, int origine) { return (int)std::lround(2.0 * px / kPas) - 2 * origine; };
        e.coin1 = {demi(o.x1, a.x), demi(o.y1, a.y)};
        e.coin2 = {demi(o.x2, a.x), demi(o.y2, a.y)};
        return e;
    }

    // Composant à trois bornes du catalogue, plus petit que l'original : il prend sa
    // place au milieu, et des fils rejoignent les bornes d'origine.
    Elem& troisBornes(Kind k, Pt a, Pt b, Pt troisieme, double valeur, double valeur2)
    {
        const Pt d{(b.x > a.x) - (b.x < a.x), (b.y > a.y) - (b.y < a.y)};
        const int longueur = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
        Pt a2 = a, b2 = b;
        if (k == Kind::Porte || k == Kind::Aop) {          // on avance vers la sortie
            const Pt m{(a.x + b.x) / 2, (a.y + b.y) / 2};
            const Pt v{(troisieme.x > m.x) - (troisieme.x < m.x), (troisieme.y > m.y) - (troisieme.y < m.y)};
            const int reste = std::max(0, (d.x ? std::abs(troisieme.y - m.y) : std::abs(troisieme.x - m.x)) - 4) / 2;
            const Pt pas = d.x ? Pt{0, v.y * reste} : Pt{v.x * reste, 0};
            a2 = {a.x + pas.x, a.y + pas.y};
            b2 = {b.x + pas.x, b.y + pas.y};
        } else {
            const int s = std::max(0, longueur - 4) / 2;
            a2 = {a.x + d.x * s, a.y + d.y * s};
            b2 = {b.x - d.x * s, b.y - d.y * s};
        }
        const int rang = (int)c.elems.size();
        Elem& e = ajouter(k, a2, b2, valeur, valeur2);
        auto ecart = [&](Pt p) { return std::abs(p.x - troisieme.x) + std::abs(p.y - troisieme.y); };
        const int direct = ecart(troisiemeBorne(e));
        e.borne = BorneMultimetre::DixAmperes;
        if (direct < ecart(troisiemeBorne(e))) e.borne = BorneMultimetre::VOhm;
        const Pt t = troisiemeBorne(e);
        fil(a, a2);
        fil(b, b2);
        if (t.x != troisieme.x && t.y != troisieme.y) { fil(t, {troisieme.x, t.y}); fil({troisieme.x, t.y}, troisieme); }
        else fil(t, troisieme);
        return c.elems[rang];
    }

    void inerte(const Objet& o, const std::string& nom, const std::vector<Pt>& p)
    {
        boitier(Modele::Inerte, o, p).nom = nom;
        ++inertes[nom];
    }

    void composant(const Objet& o);
    bool mecanique(const Objet& o);
    void legende(const Objet& o);
    void sonde(const Objet& o, const Objet* cible);
};

// Forces, masses, roues… Les bornes sont rangées comme le veut Modele, et la pièce reprend
// la position et la vitesse qu'elle avait quand le fichier a été enregistré.
bool Traducteur::mecanique(const Objet& o)
{
    static const struct { const char* classe; Modele m; std::vector<int> ordre; } pieces[] = {
        {"CForce", Modele::Force, {0}}, {"CMassComp", Modele::Masse, {0, 1}}, {"CSpringFixed", Modele::Ressort, {0}},
        {"CTrolleys", Modele::Chariots, {0}}, {"CPulley", Modele::Poulie, {0}}, {"CFlywheel", Modele::Volant, {1, 0}},
        {"CTwoCogs", Modele::Engrenages, {2, 1, 3, 0}}, {"CChain", Modele::Chaine, {2, 1, 3, 0}}, {"CRackPin", Modele::Cremaillere, {1, 3, 2, 0}},
        {"CVelSource", Modele::MoteurVitesse, {0}}, {"CMotorEM", Modele::MoteurCC, {0, 1, 2}}, {"CMotorEMH", Modele::MoteurCC, {0, 1, 2}},
        {"CMicroSwitch", Modele::Microrupteur, {1, 0, 2}}};
    std::vector<const Objet*> t;
    for (const Objet* e : o.enfants) if (parmi(e->classe, {"CTerminal", "CMechTerm"})) t.push_back(e);
    for (const auto& piece : pieces) {
        if (o.classe != piece.classe || t.size() != piece.ordre.size()) continue;
        // Un moteur qui n'entraîne rien reste le moteur du catalogue.
        if (piece.m == Modele::MoteurCC && !entraine.count(t[2]->noeud)) return false;
        std::vector<Pt> p;
        for (int k : piece.ordre) p.push_back(pointDe(*t[k], version));
        Elem& e = boitier(piece.m, o, p);
        e.calibre = 1.0;                                   // 4 pixels par millimètre
        if (piece.m == Modele::Force) e.coin1.x -= 8;      // ses deux flèches, à gauche
        const Objet& axe = *t[piece.m == Modele::MoteurCC ? 2 : piece.ordre[0]];
        e.v = reel(axe.queue, 0) != 0 ? reel(axe.queue, 0) : std::isfinite(axe.volts) && std::fabs(axe.volts) < 1e6 ? axe.volts : 0.0;
        e.x = reel(axe.queue, 8);
        const bool v4 = version >= 4;
        const auto [bas, haut] = butees(e);
        auto dents = [](double inertie) { return inertie < 5e-9 ? 8 : inertie < 5e-8 ? 16 : inertie < 3e-7 ? 24 : 40; };
        auto entier = [&](std::size_t ou) { return ou + 2 <= o.queue.size() ? (std::uint8_t)o.queue[ou] : 0; };
        switch (piece.m) {
        case Modele::Force:
            e.valeur = valeurDe(o, 1.0);
            e.etat = entier(v4 ? 10 : 0) & 3;
            break;
        case Modele::Masse:
            e.valeur = reel(o.queue, v4 ? 10 : 0);
            e.x = v4 ? reel(o.queue, 26) : e.x + 0.5 * haut;   // la version 3 compte depuis le milieu
            break;
        case Modele::Ressort:
            e.valeur = valeurDe(o, 1.0);
            if (v4) e.x = reel(o.queue, 18);
            break;
        case Modele::Poulie:
            e.valeur = reel(o.queue, 10);
            e.x = reel(o.queue, 26);
            break;
        case Modele::Volant:   e.valeur = reel(o.queue, 0); break;
        case Modele::Engrenages:
        case Modele::Chaine:
            e.valeur = dents(reel(o.queue, 0));
            e.valeur2 = dents(reel(o.queue, 16));
            break;
        case Modele::MoteurVitesse: e.valeur = valeurDe(o, 1.0); break;
        case Modele::Chariots: {
            std::vector<double> masses;
            for (const Objet* f : o.enfants) if (f->classe == "CValue") masses.push_back(f->v * f->m / 1000.0);
            e.valeur = masses.size() > 0 ? masses[0] : 1.0;
            e.valeur2 = masses.size() > 1 ? masses[1] : 1.0;
            e.x2 = std::clamp(reel(o.queue, 18), 0.0, haut);
            e.etat = std::min(entier(42), 2);
            break;
        }
        default: break;
        }
        if (parmi(o.classe, {"CMassComp", "CPulley", "CFlywheel"}) && e.valeur <= 0) e.valeur = 1.0;
        e.x = std::clamp(e.x, bas, haut);
        return true;
    }
    return false;
}

void Traducteur::composant(const Objet& o)
{
    std::vector<const Objet*> t;
    std::vector<Pt> p;
    ++rang;
    for (const Objet* e : o.enfants)
        if (e->classe == "CTerminal") {
            t.push_back(e);
            p.push_back(pointDe(*e, version));
            rapport.bornes.push_back({p.back(), rang, e->noeud, e->volts, e->amperes});
        }
    const std::string& k = o.classe;
    const std::size_t n = p.size();
    if (mecanique(o)) return;
    if (const char* nom = nomMecanique(k)) { inerte(o, nom, p); return; }

    auto volts = [&](std::size_t x) { return t[x]->volts; };
    auto haut = [&](std::size_t x) { return volts(x) > niveau * 0.5; };
    auto ordre = [&](std::initializer_list<int> rangs) {
        std::vector<Pt> v;
        for (int r : rangs) v.push_back(p[r]);
        return v;
    };
    const Objet* curseur = enfant(o, {"CSlider"});
    const double course = curseur ? std::clamp((23.0 - curseur->position) / 20.0, 0.0, 1.0) : 0.5;

    // ── Une borne ──
    if (n == 1) {
        const Pt s = versLExterieur(*t[0], version), a = p[0];
        const Pt dedans{a.x - 3 * s.x, a.y - 3 * s.y};
        if (k == "CEarth")    { ajouter(Kind::Masse, a, {a.x - s.x, a.y - s.y}); return; }
        if (k == "CLogicIn")  { ajouter(Kind::EntreeLogique, a, dedans, niveau).ferme = o.etat != 0; return; }
        if (k == "CLogicOut") { ajouter(Kind::SortieLogique, a, dedans, 0, niveau == 5.0 ? 0 : niveau); return; }
        if (k == "CRailEnd")  return;                       // l'embout d'un fil
        if (k == "CClock")    { Elem& e = boitier(Modele::Horloge, o, p, niveau, 1.0); e.phase = haut(0) ? 0.5 : 0.0; return; }
        if (parmi(k, {"CVPos", "CVNeg", "CVZero", "CVoltRail", "CVSlide"})) {
            const double v = valeurDe(o, 0.0);
            boitier(Modele::Source, o, p, std::fabs(v) < 1e-9 ? 0.0 : v);
            return;
        }
    }

    // ── Deux bornes ──
    if (n == 2) {
        const Pt a = p[0], b = p[1];
        const double u = volts(0) - volts(1), i = std::fabs(t[0]->amperes);
        if (parmi(k, {"CResistor", "CResistorH", "CVResistor"})) { ajouter(Kind::Resistance, a, b, valeurDe(o, 100.0)); return; }
        if (parmi(k, {"CBulb", "CBulbH"})) { ajouter(Kind::Lampe, a, b, 9.0, 0.81).calibre = 1.0; return; }     // toujours 100 ohms
        if (k == "CFilament") { ajouter(Kind::Lampe, a, b, 3.5, 1.0); return; }
        if (k.rfind("CBattery", 0) == 0) {
            const bool plusEnB = std::fabs(u) > 0.01 ? u < 0 : k == "CBattery9V";
            ajouter(Kind::Pile, plusEnB ? a : b, plusEnB ? b : a, valeurDe(o, 9.0), rInterne);
            return;
        }
        if (parmi(k, {"CSPST", "CSPSTV"})) { ajouter(Kind::Interrupteur, a, b).ferme = o.etat != 0; return; }
        if (parmi(k, {"CMicroSwitch", "CFloatSwitch"})) { ajouter(Kind::Interrupteur, a, b).ferme = o.etat != 0; return; }
        if (parmi(k, {"CPushMake", "CPushMakeV"})) { ajouter(Kind::Interrupteur, a, b, 0, 1).ferme = false; return; }
        if (k == "CPushBreak") { ajouter(Kind::Interrupteur, a, b, 0, 2).ferme = true; return; }
        if (parmi(k, {"CVoltmeter", "CVoltmeterH"})) { ajouter(Kind::Voltmetre, a, b); return; }
        if (parmi(k, {"CAmmeter", "CAmmeterH"}))     { ajouter(Kind::Amperemetre, a, b); return; }
        if (parmi(k, {"CCapacitor", "CCapacitorH", "CECapacitorU"})) { ajouter(Kind::Condensateur, a, b, valeurDe(o, 1e-6)).uC = u; return; }
        if (k == "CInductor") { ajouter(Kind::Bobine, a, b, valeurDe(o, 0.1)).iL = t[0]->amperes; return; }
        if (k.rfind("CDiode", 0) == 0) { ajouter(Kind::Diode, a, b, 0.7, 1.0); return; }
        if (k.rfind("CLED", 0) == 0) {
            const char teinte = k.back();
            ajouter(Kind::Del, a, b, teinte == 'G' ? 2.1 : 1.9, 0.05);
            return;
        }
        if (parmi(k, {"CMotorEM", "CMotorEMH"})) { ajouter(Kind::Moteur, a, b, 19.6); return; }
        if (k == "CBuzzer")      { ajouter(Kind::Buzzer, a, b, 240.0); return; }
        if (k == "CLoudSpeaker") { boitier(Modele::HautParleur, o, p, 8.0); return; }
        if (k == "CFuse")        { ajouter(Kind::Fusible, a, b, valeurDe(o, 1.0)); return; }
        if (k == "CRailThru")    { fil(a, b); return; }
        if (parmi(k, {"CLDR", "CLDR_Lamp"})) {
            // Sa résistance est connue : on en déduit l'éclairement.
            double r = valeurDe(o, i > 1e-9 ? std::fabs(u) / i : 1e6);
            r = std::clamp(r, 400.0, 1e6);
            ajouter(Kind::Photoresistance, a, b, 400.0, 100.0 * (1.0 - std::log(r / 400.0) / std::log(1e6 / 400.0)));
            return;
        }
        if (k == "CThermistor") {
            const Objet* v = enfant(o, {"CThermValue"});
            const double r25 = v && v->v > 0 ? v->v : 1000.0, rapportR = v && v->m > 0 ? v->m : 1.0;
            ajouter(Kind::Thermistance, a, b, r25, 1.0 / (1.0 / 298.15 + std::log(rapportR) / 3950.0) - 273.15);
            return;
        }
        if (parmi(k, {"CVSine", "CVPulse"})) {
            const Objet* v = enfant(o, {"CSineValue"});
            const double amplitude = v && v->amplitude != 0 ? std::fabs(v->amplitude) : 5.0, f = v ? std::max(v->v * v->m, 1e-3) : 1.0;
            if (k == "CVPulse" && (version < 4 || o.etat == 1)) {
                boitier(Modele::Horloge, o, p, amplitude, f).phase = u > amplitude * 0.5 ? 0.5 : 0.0;
                return;
            }
            Elem& e = ajouter(Kind::Gbf, b, a, amplitude, f);          // la borne + est en b
            e.calibre = 1;
            e.phase = std::asin(std::clamp(u / amplitude, -1.0, 1.0)) / 6.283185307179586;
            e.phase -= std::floor(e.phase);
            return;
        }
        if (k == "CInverter") { Elem& e = ajouter(Kind::Non, a, b, 0, niveau == 5.0 ? 0 : niveau); e.etat = haut(1); e.calibre = kRSortieCmos; return; }
    }

    // ── Trois bornes ──
    if (n == 3) {
        static const std::map<std::string, int> portes = {{"CAND", 0}, {"CNAND", 1}, {"COR", 2}, {"CNOR", 3}, {"CXOR", 4}};
        if (const auto it = portes.find(k); it != portes.end()) {
            Elem& e = troisBornes(Kind::Porte, p[0], p[1], p[2], it->second, niveau == 5.0 ? 0 : niveau);
            e.etat = haut(2);
            e.calibre = kRSortieCmos;
            return;
        }
        if (k.rfind("C741", 0) == 0) {
            double plus = 15, moins = -15;
            if (const Objet* a = enfant(o, {"COpampSupply"})) {
                auto mot = [&](std::size_t q) { return (double)(std::uint8_t)a->queue[q] + 256.0 * (std::uint8_t)a->queue[q + 1]; };
                auto reel = [&](std::size_t q) { double v; std::memcpy(&v, a->queue.data() + q, sizeof v); return std::isfinite(v) ? v : 0.0; };
                if (a->queue.size() == 4) { plus = mot(0); moins = -mot(2); }
                else if (a->queue.size() == 49) { plus = reel(7) * reel(15); moins = reel(28) * reel(36); }
            }
            if (!(plus > moins) || plus > 100 || moins < -100) { plus = 15; moins = -15; }
            if (plus - moins > 5) { plus -= 2; moins += 2; }      // un 741 s'arrête 2 V avant son alimentation
            troisBornes(Kind::Aop, p[0], p[1], p[2], plus, moins);
            return;
        }
        if (k == "CNPN") {
            double gain = 100;
            if (version < 4 && o.queue.size() == 8) std::memcpy(&gain, o.queue.data(), sizeof gain);
            gain = valeurDe(o, gain);
            troisBornes(Kind::Transistor, p[0], p[2], p[1], gain > 0 && gain < 1e6 ? gain : 100.0, 0);
            return;
        }
        if (k == "CPNP") { troisBornes(Kind::Transistor, p[2], p[0], p[1], valeurDe(o, 100.0), 1); return; }   // émetteur en premier
        if (k == "CPot") { troisBornes(Kind::Potentiometre, p[0], p[1], p[2], valeurDe(o, 1000.0), course); return; }
        if (parmi(k, {"CSPDT", "CSPDTX"})) {
            // Trois bornes en ligne : le commun est au milieu. Sinon, à l'opposé des deux autres.
            const bool enLigne = (p[0].x == p[1].x && p[1].x == p[2].x) || (p[0].y == p[1].y && p[1].y == p[2].y);
            const std::vector<Pt> v = k == "CSPDTX" ? ordre({2, 0, 1}) : enLigne ? ordre({1, 2, 0}) : ordre({0, 2, 1});
            boitier(Modele::Inverseur, o, v).ferme = o.etat != 0;
            return;
        }
        if (k == "CThyristor") { boitier(Modele::Thyristor, o, p).etat = volts(0) - volts(2) < 1.5 && t[0]->amperes > 1e-3; return; }
    }

    // ── Davantage ──
    if (k == "CDPST" && n == 4) { boitier(Modele::InterrupteurDouble, o, ordre({0, 3, 1, 2})).ferme = o.etat != 0; return; }
    if (k == "CDPDT" && n == 6) { boitier(Modele::InverseurDouble, o, ordre({0, 5, 4, 1, 3, 2})).ferme = o.etat != 0; return; }
    if (k == "CRelaySPDT" && n == 5) {
        boitier(Modele::Relais, o, ordre({1, 2, 0, 4, 3}), 100.0, 3.0).etat = std::fabs(volts(1) - volts(2)) >= 3.0;
        return;
    }
    if (k == "CTransformer" && n == 4) { boitier(Modele::Transformateur, o, ordre({1, 2, 0, 3}), std::max(valeurDe(o, 1.0), 1e-3)); return; }
    if (k == "C555" && n == 8) { boitier(Modele::Ne555, o, p).etat = volts(7) - volts(5) > 0.4 * (volts(0) - volts(5)) && volts(0) > volts(5) + 1; return; }
    if (k == "CResistors" && n >= 2 && n % 2 == 0) { boitier(Modele::Reseau, o, p, valeurDe(o, 220.0)); return; }
    if (k == "CSevenSegmentDisplay" && n == 9) {
        Elem& e = boitier(Modele::Afficheur, o, p);
        for (int q = 0; q < 9; ++q) if (q != 4 && t[q]->amperes > 1e-4) e.etat |= 1 << q;
        return;
    }
    static const struct { const char* classe; Modele m; std::size_t n; } puces[] = {
        {"CCounter10", Modele::Compteur10, 7}, {"CCounter16", Modele::Compteur16, 7}, {"CCounter10B", Modele::Decade, 13},
        {"CDecoder", Modele::Decodeur, 14}, {"C4511", Modele::Decodeur7, 14}, {"CDtype", Modele::BasculeD, 4},
        {"CJK", Modele::BasculeJK, 7}, {"CRS", Modele::BasculeRS, 4}, {"CNAND3", Modele::NonEt3, 4}};
    for (const auto& puce : puces) {
        if (k != puce.classe || n != puce.n) continue;
        Elem& e = boitier(puce.m, o, p, 0, niveau == 5.0 ? 0 : niveau);
        e.calibre = kRSortieCmos;
        switch (puce.m) {                                  // reprendre là où le montage en était
        case Modele::Compteur10:
        case Modele::Compteur16: for (int q = 3; q < 7; ++q) e.etat |= haut(q) << (6 - q); break;
        case Modele::Decade: for (int q = 3; q < 13; ++q) if (haut(q)) e.etat = 12 - q; break;
        case Modele::BasculeD: case Modele::BasculeRS: case Modele::NonEt3: e.etat = haut(3); break;
        case Modele::BasculeJK: e.etat = haut(6); break;
        default: break;
        }
        return;
    }
    // Jamais rencontré : on le montre sans le simuler, plutôt que de refuser le fichier.
    inerte(o, k.substr(1), p);
}

void Traducteur::legende(const Objet& o)
{
    if (o.classe == "CGroupBox") { boitier(Modele::Cadre, o, {}).nom.clear(); return; }
    if (o.texte.find_first_not_of(" \n") == std::string::npos) return;
    boitier(Modele::Texte, o, {}).nom = o.texte;
}

// La pointe de la sonde est au coin bas gauche de son icône.
void Traducteur::sonde(const Objet& o, const Objet* cible)
{
    if (!cible) return;
    Pt p{division(o.x1 - 1), division(o.y2)};
    if (cible->classe == "CTerminal") p = pointDe(*cible, version);
    else if (cible->classe == "CWire") {
        const Pt a{division(cible->x1), division(cible->y1)}, b{division(cible->x2 - 1), division(cible->y2 - 1)};
        p = {std::clamp(p.x, a.x, b.x), std::clamp(p.y, a.y, b.y)};
    } else return;                          // sonde d'un objet mécanique
    const int n = ++numeros[-1];
    ajouter(Kind::Point, p, {p.x, p.y - 1}).nom = "Sonde " + std::to_string(n);
}

} // namespace

bool estCkt(const std::string& b)
{
    return b.size() > 48 && (std::uint8_t)b[0] == 0xFF && (std::uint8_t)b[1] == 0xFF && b.compare(6, 8, "CCircuit") == 0;
}

bool depuisCkt(Circuit& c, const std::string& octets, RapportCkt& rapport, std::string& erreur)
{
    rapport = RapportCkt{};
    if (!estCkt(octets)) { erreur = "ce n'est pas un montage Crocodile Clips"; return false; }
    try {
        Lecteur lecteur(octets);
        const std::vector<std::vector<Objet*>> listes = lecteur.tout();
        rapport.version = lecteur.version;
        Traducteur t{lecteur.version, rapport, {}, {}, {}, -1, 5.0, 0.0, {}};
        t.c.finesse = 2;

        // Deux réglages que le montage laisse deviner : la tension du niveau 1, et la
        // résistance interne des piles.
        double niveau = 0;
        std::vector<double> internes;
        for (const Objet* o : listes[1]) {
            std::vector<const Objet*> b;
            for (const Objet* e : o->enfants) if (e->classe == "CTerminal") b.push_back(e);
            if (b.empty()) continue;
            if (parmi(o->classe, {"CLogicIn", "CAND", "CNAND", "COR", "CNOR", "CXOR", "CInverter", "CClock", "CCounter10B", "CNAND3"}))
                if (b.back()->volts > 2.5) niveau = std::max(niveau, b.back()->volts);
            if (o->classe.rfind("CBattery", 0) == 0 && b.size() == 2 && std::fabs(b[0]->amperes) > 1e-3)
                internes.push_back((t.valeurDe(*o, 9.0) - std::fabs(b[0]->volts - b[1]->volts)) / std::fabs(b[0]->amperes));
        }
        if (niveau > 0) t.niveau = std::round(niveau * 100) / 100;
        if (!internes.empty()) {
            std::sort(internes.begin(), internes.end());
            t.rInterne = std::clamp(std::round(internes[internes.size() / 2] * 100) / 100, 0.0, 100.0);
        }

        for (const Objet* o : listes[1])
            if (!parmi(o->classe, {"CMotorEM", "CMotorEMH"}))
                for (const Objet* e : o->enfants) if (e->classe == "CMechTerm") t.entraine.insert(e->noeud);
        for (const Objet* o : listes[0]) if (o->classe == "CGroupBox") t.legende(*o);      // les cadres dessous
        std::set<std::pair<int, int>> bouts;
        std::vector<std::pair<Pt, Pt>> biais;
        for (const Objet* o : listes[1])
            for (const Objet* e : o->enfants)
                if (parmi(e->classe, {"CTerminal", "CMechTerm"})) { const Pt p = pointDe(*e, t.version); bouts.insert({p.x, p.y}); }
        for (const Objet* o : listes[2]) {
            if (o->classe != "CWire") continue;
            const Pt a{division(o->x1), division(o->y1)}, b{division(o->x2 - 1), division(o->y2 - 1)};
            if (a.x != b.x && a.y != b.y) { biais.push_back({a, b}); continue; }
            t.fil(a, b);
            bouts.insert({a.x, a.y});
            bouts.insert({b.x, b.y});
        }
        // En biais : un axe ou une tige entre pièces mécaniques. Le fichier n'en donne que le
        // rectangle ; de ses deux diagonales, c'est celle qui touche quelque chose.
        for (const auto& [a, b] : biais) {
            const int descend = (int)bouts.count({a.x, a.y}) + (int)bouts.count({b.x, b.y});
            const int monte = (int)bouts.count({a.x, b.y}) + (int)bouts.count({b.x, a.y});
            if (descend > monte) t.fil(a, b); else t.fil({a.x, b.y}, {b.x, a.y});
        }
        for (const Objet* o : listes[1]) t.composant(*o);
        for (const Objet* o : listes[3]) {
            const Objet* cible = nullptr;
            if (o->queue.size() >= 6) {
                const std::size_t rang = (std::uint8_t)o->queue[4] | (std::uint8_t)o->queue[5] << 8;
                if (rang < lecteur.table.size()) cible = lecteur.table[rang].objet;
            }
            t.sonde(*o, cible);
        }
        for (const Objet* o : listes[0]) if (o->classe != "CGroupBox") t.legende(*o);

        for (const auto& [nom, combien] : t.inertes)
            rapport.nonSimules.push_back(combien > 1 ? nom + " (" + std::to_string(combien) + ")" : nom);
        t.c.construireNetlist();
        c = std::move(t.c);
        return true;
    } catch (const Illisible& e) {
        erreur = std::string("fichier Crocodile Clips illisible, ") + e.what();
    } catch (const std::bad_alloc&) {
        erreur = "fichier Crocodile Clips illisible, il est trop gros";
    }
    return false;
}

} // namespace croc
