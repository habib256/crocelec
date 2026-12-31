// Circuit.h — le montage : dipôles posés sur la grille, et la netlist qu'on
// en extrait (nœuds, degrés, branches parallèles).
//
// Modèle volontairement minimal, dicté par le § 8.1 du cahier des charges :
// tout doit tenir dans 128 Mo et se résoudre en quelques millisecondes sur un
// Cortex-A7. Un dipôle = deux extrémités sur des points entiers de la grille ;
// deux extrémités au même point sont électriquement le même nœud. C'est le
// modèle de la paillasse : on relie en posant les bornes au même endroit.
#pragma once

#include <string>
#include <vector>

namespace croc {

enum class Kind {
    Fil,
    Pile,
    Interrupteur,
    Lampe,
    Resistance,
    Moteur,
    Del,
    Voltmetre,
    Amperemetre,
    Multimetre,
    // Ajoutés après coup : toujours en fin de liste, le numéro du type est
    // écrit tel quel dans les fichiers .croc.
    Prise,          // prise secteur 230 V et son disjoncteur (3e)
    Fusible,        // 6e / 4e
    Materiau,       // matériau test conducteur / isolant (6e ch.13)
    COUNT
};

// Modes du multimètre — trois appareils en un, comme le dit le cours 4e ch.7.
enum class ModeMultimetre { Tension = 0, Intensite = 1, Resistance = 2 };

// Bornes où l'élève enfonce le cordon rouge. Le cordon noir est toujours sur
// COM. Se tromper de borne fait partie de l'apprentissage : l'appareil ne
// mesure alors rien, et le dit.
enum class BorneMultimetre { VOhm = 0, DixAmperes = 1 };

const char* nomKind(Kind k);        // "Résistance", pour l'interface
const char* prefixeKind(Kind k);    // "R", pour l'étiquetage automatique
const char* aideKind(Kind k);       // une ligne d'explication pour l'élève

// Pile et prise secteur : les deux dipôles qui fournissent l'énergie.
inline bool estGenerateur(Kind k) { return k == Kind::Pile || k == Kind::Prise; }

// Matériaux du test conducteur / isolant (6e ch.13). L'indice est rangé dans
// Elem::valeur, ce qui garde le format de fichier inchangé.
int         nbMateriaux();
const char* nomMateriau(int index);
double      resistanceMateriau(int index);   // échantillon entre les deux pinces
bool        estConducteur(int index);

struct Pt {
    int x = 0, y = 0;
};
inline bool operator==(Pt a, Pt b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Pt a, Pt b) { return !(a == b); }

struct Elem;

// Quart de tour dans le sens horaire autour du milieu du dipôle, sans quitter
// la grille (touche R, § 6.1). Quatre quarts de tour rendent le dipôle intact.
void tourner(Elem& e);

// Tracé orthogonal d'un fil (§ 6.1) : un segment s'il est droit, sinon deux,
// horizontal puis vertical. Rend le point du coude, ou `b` s'il n'y en a pas.
Pt coudeDuFil(Pt a, Pt b);

struct Elem {
    Kind kind = Kind::Fil;
    Pt   a, b;              // extrémités, en coordonnées de grille
    std::string nom;        // L1, R2, G…  (attribué à la pose)

    // Paramètres. Le sens de chaque champ dépend du dipôle :
    //   Pile         valeur = f.é.m. E (V)      valeur2 = résistance interne r
    //   Resistance   valeur = R (Ω)
    //   Moteur       valeur = R (Ω)
    //   Lampe        valeur = tension nominale  valeur2 = puissance nominale
    //   Del          valeur = tension de seuil  valeur2 = intensité maximale
    //   Prise        valeur = tension (V)       valeur2 = calibre du disjoncteur (A)
    //   Fusible      valeur = intensité maximale (A)
    //   Materiau     valeur = indice du matériau (voir nomMateriau)
    double valeur  = 0;
    double valeur2 = 0;

    bool ferme   = true;    // interrupteur : fermé ?
    bool grillee = false;   // lampe / DEL détruite, fusible fondu, disjoncteur déclenché

    // Multimètre : réglages de la face avant et état de l'afficheur.
    ModeMultimetre  mode  = ModeMultimetre::Tension;
    BorneMultimetre borne = BorneMultimetre::VOhm;
    double calibre     = 20.0;    // pleine échelle, dans l'unité du mode
    double lecture     = 0.0;     // ce que montre l'afficheur (rempli au calcul)
    bool   depassement = false;   // « 1. » : la mesure dépasse le calibre

    // Résultats du dernier calcul. Convention unique : u = V(a) − V(b), et i
    // est le courant qui entre en `a` et ressort en `b`. Le signe porte le
    // sens du courant, l'affichage collège en prend la valeur absolue.
    double u = 0, i = 0, p = 0;
    double rEff = 0;        // résistance réellement retenue (lampe : elle varie)
    bool   allume = false;  // lampe/DEL qui éclaire

    int na = -1, nb = -1;   // nœuds attribués par la netlist
};

// Netlist : le circuit vu comme un graphe. Reconstruite à chaque modification
// du montage (c'est instantané à cette échelle, et ça évite tout cache faux).
struct Netlist {
    int nbNoeuds = 0;
    std::vector<Pt>  position;   // un point représentatif par nœud
    std::vector<int> degre;      // nombre d'extrémités de dipôles (fils exclus)
    std::vector<int> degreTotal; // fils compris — sert au dessin du point de jonction
};

struct Circuit {
    std::vector<Elem> elems;
    Netlist net;

    int  ajouter(const Elem& e);            // rend l'indice, nomme le dipôle
    void supprimer(int index);
    void vider();
    void construireNetlist();               // remplit net et les na/nb

    // Un nœud est un « nœud » au sens du cours (5e ch.8) quand au moins trois
    // fils s'y rejoignent : c'est là que le courant se divise.
    bool estNoeudDeDerivation(int noeud) const;
    int  nbNoeudsDeDerivation() const;

    // Vrai quand le montage ne comporte aucun nœud de dérivation : une seule
    // boucle, donc « circuit en série » dans les mots du programme.
    bool estEnSerie() const;

    // Dipôles branchés entre les deux mêmes nœuds : les branches en
    // dérivation dont le cours dit qu'elles ont la même tension.
    std::vector<std::vector<int>> groupesParalleles() const;

    std::string nomDisponible(Kind k) const;
};

// ── Gestes d'édition ─────────────────────────────────────────────────────

// Déplace un dipôle sans le débrancher : les fils attachés s'étirent, à angle
// droit. Rend son nouvel indice (des fils peuvent apparaître ou disparaître).
int deplacer(Circuit& c, int index, int dx, int dy);

// Pose un dipôle. S'il tombe le long d'un fil, le fil est coupé pour l'insérer
// en série : posé par-dessus, il serait court-circuité. Rend son indice.
int poser(Circuit& c, const Elem& e);

// Extrémités qui ne touchent rien : ce que l'élève a oublié de relier.
std::vector<Pt> extremitesLibres(const Circuit& c);

} // namespace croc
