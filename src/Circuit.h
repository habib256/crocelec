// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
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
#include <utility>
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
    Condensateur,   // ces trois-là : mode Lycée
    Bobine,
    Gbf,            // générateur basse fréquence
    // Électronique (mode Lycée).
    Potentiometre,  // a et b : extrémités de la piste ; c : curseur
    Inverseur,      // a : commun ; b et c : les deux positions
    Diode,
    Thermistance,   // CTN
    Photoresistance,
    Buzzer,
    Transistor,     // NPN. a : collecteur ; b : émetteur ; c : base
    Aop,            // a : entrée − ; b : entrée + ; c : sortie
    Porte,          // a et b : entrées ; c : sortie
    Non,            // a : entrée ; b : sortie
    Masse,          // ces quatre-là n'ont qu'une borne, a
    EntreeLogique,
    SortieLogique,
    Point,          // nom donné à un endroit du montage
    Boitier,        // composant à bornes quelconques, lu dans un fichier Crocodile Clips (voir Modele)
    COUNT
};

// Ce qu'est un Boitier. Le numéro est écrit dans les fichiers : toujours ajouter à
// la fin. Entre crochets, l'ordre des bornes.
enum class Modele {
    Inerte,             // dessiné, mais pas simulé : poulies, chariots, ressorts…
    Texte,              // le texte est dans Elem::nom
    Cadre,
    Source,             // [borne] tension fixe comptée depuis le 0 V
    Horloge,            // [sortie] ou [sortie, retour] : créneaux
    Inverseur,          // [commun, repos, travail]
    InverseurDouble,    // [commun, repos, travail] deux fois
    InterrupteurDouble, // [entrée, sortie] deux fois
    Relais,             // [bobine, bobine, commun, repos, travail]
    Transformateur,     // [primaire, primaire, secondaire, secondaire]
    Thyristor,          // [anode, gâchette, cathode]
    Ne555,              // [Vcc, remise à 0, décharge, seuil, déclenchement, masse, contrôle, sortie]
    HautParleur,        // [borne, borne]
    Reseau,             // résistances égales : la borne k va à la borne n − 1 − k
    Afficheur,          // [g, f, e, d, cathode commune, point, c, b, a]
    Compteur10,         // [validation, horloge, remise à 0, D, C, B, A]
    Compteur16,
    Decade,             // [validation, horloge, remise à 0, sorties 9 à 0]
    Decodeur,           // [A, B, C, D, sorties 9 à 0]
    Decodeur7,          // [A, B, C, D, essai, extinction, mémoire, d, e, f, g, a, b, c]
    BasculeD,           // [D, horloge, Q barre, Q]
    BasculeJK,          // [mise à 1, J, horloge, K, remise à 0, Q barre, Q]
    BasculeRS,          // [S, R, Q barre, Q]
    NonEt3,             // [entrée, entrée, entrée, sortie]
    // Mécanique (Mecanique.cpp). Toutes ces bornes sont des tiges ou des axes, sauf mention.
    Force,              // [tige]
    Masse,              // [gauche, droite]
    Ressort,            // [tige], l'autre bout est fixé
    Chariots,           // [tige du premier]
    Poulie,             // [tige] une masse pend au bout du fil
    Volant,             // [axe, axe]
    Engrenages,         // [axe gauche, axe gauche, axe droit, axe droit]
    Chaine,             // les mêmes
    Cremaillere,        // [tige, tige, axe du pignon, axe du pignon]
    MoteurVitesse,      // [axe]
    MoteurCC,           // [borne électrique, borne électrique, axe]
    Microrupteur,       // [tige, borne électrique, borne électrique]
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

// Pile, prise secteur et GBF : les dipôles qui fournissent l'énergie.
inline bool estGenerateur(Kind k) { return k == Kind::Pile || k == Kind::Prise || k == Kind::Gbf; }

// Ceux qui reçoivent cette énergie : on les étudie, on en relève les mesures.
inline bool estRecepteur(Kind k)
{
    return k == Kind::Lampe || k == Kind::Resistance || k == Kind::Moteur ||
           k == Kind::Del || k == Kind::Materiau || k == Kind::Diode || k == Kind::Thermistance ||
           k == Kind::Photoresistance || k == Kind::Buzzer;
}

// Diode et DEL : même comportement, un seuil puis le courant passe.
inline bool estDiode(Kind k) { return k == Kind::Diode || k == Kind::Del; }

// Nombre de bornes reliables. Avec une seule, `b` ne sert qu'à orienter le dessin.
inline int nbBornes(Kind k)
{
    switch (k) {
    case Kind::Potentiometre: case Kind::Inverseur: case Kind::Transistor: case Kind::Aop: case Kind::Porte: return 3;
    case Kind::Masse: case Kind::EntreeLogique: case Kind::SortieLogique: case Kind::Point: return 1;
    case Kind::Boitier: return 0;       // autant que dans Elem::pattes
    default: return 2;
    }
}

// Composants dont les tensions se comptent à partir de la masse.
inline bool estElectronique(Kind k) { return nbBornes(k) != 2 || k == Kind::Non; }

// Appareils de mesure : un clic sur leur symbole ouvre un multimètre.
inline bool estAppareil(Kind k)
{
    return k == Kind::Voltmetre || k == Kind::Amperemetre || k == Kind::Multimetre;
}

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
void recentrer(Elem& boitier, Pt coin1, Pt coin2, int finesse);   // le remet où il était avant de tourner, d'après ses anciens coins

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
    //   Interrupteur valeur2 = 1 : poussoir, 2 : poussoir à ouverture, 0 : à bascule
    //   Moteur       valeur = R (Ω)            valeur2 = 1 : moteur pour le secteur, 0 : courant continu
    //   Lampe        valeur = tension nominale  valeur2 = puissance nominale
    //   Del          valeur = tension de seuil  valeur2 = intensité maximale
    //   Prise        valeur = tension (V)       valeur2 = calibre du disjoncteur (A)
    //   Fusible      valeur = intensité maximale (A)
    //   Materiau     valeur = indice du matériau (voir nomMateriau)
    //   Condensateur valeur = capacité C (F)
    //   Bobine       valeur = inductance L (H)  valeur2 = sa résistance r (Ω)
    //   Gbf          valeur = amplitude (V)     valeur2 = fréquence (Hz)
    //                calibre = 1 sinus, 2 carré, 3 triangle, 4 voix (voir formeGbf)
    //   Diode, Del   valeur = tension de seuil à 20 °C   valeur2 = intensité maximale
    //                calibre = température (°C) : le seuil baisse de 2 mV par degré
    //   Potentiometre valeur = R totale (Ω)     valeur2 = position du curseur, 0 côté b, 1 côté a
    //   Inverseur    valeur = 1 : couplé (tous les inverseurs couplés basculent ensemble)
    //                ferme = vrai : a relié à b ; faux : a relié à c
    //   Thermistance valeur = R à 25 °C (Ω)     valeur2 = température (°C)
    //   Photoresistance valeur = R en pleine lumière (Ω)  valeur2 = éclairement (%)
    //   Buzzer       valeur = R (Ω)
    //   Lampe        calibre = 1 : résistance constante, comme celle de Crocodile Clips
    //   Transistor   valeur = gain en courant   valeur2 = 1 : PNP, 0 : NPN
    //   Aop          valeur, valeur2 = tensions de saturation haute et basse (V)
    //   Porte        valeur = fonction (voir nomPorte)   valeur2 = tension du niveau 1, 0 : 5 V
    //   Non          valeur2 = tension du niveau 1, 0 : 5 V
    //   Boitier      selon le modèle : Source, tension ; Horloge, tension et fréquence (Hz) ;
    //                Relais, résistance de la bobine et tension de collage ; Transformateur,
    //                rapport primaire / secondaire ; HautParleur et Reseau, résistance ;
    //                circuits logiques, valeur2 = tension du niveau 1 (0 : 5 V)
    //                mécanique : Force (N), etat = 1 elle pousse, 3 elle tire, 0 ou 2 rien ;
    //                Masse, Poulie (kg) ; Ressort (N/m) ; Chariots, les deux masses,
    //                etat = 0 choc élastique, 1 mou, 2 ressort entre eux ; Volant (kg·m²) ;
    //                Engrenages, Chaine, les deux nombres de dents ; MoteurVitesse (tr/min) ;
    //                pour tous, calibre = millimètres par demi-pas de grille
    //   EntreeLogique valeur = niveau haut (V)  ferme = vrai : 1
    // Trois bornes : `borne` à DixAmperes place la troisième de l'autre côté.
    double valeur  = 0;
    double valeur2 = 0;

    bool ferme   = true;    // interrupteur : fermé ?
    bool grillee = false;   // lampe / DEL détruite, fusible fondu, disjoncteur déclenché

    // Multimètre : réglages de la face avant et état de l'afficheur.
    ModeMultimetre  mode  = ModeMultimetre::Tension;
    BorneMultimetre borne = BorneMultimetre::VOhm;
    // Voltmètre et ampèremètre n'ont qu'une fonction : pour eux, `mode` à
    // Intensite veut dire « calibre choisi par l'élève ». À Tension, comme dans
    // les anciens fichiers, l'appareil prend de lui-même le calibre adapté.
    double calibre     = 20.0;    // pleine échelle, dans l'unité du mode
    double lecture     = 0.0;     // ce que montre l'afficheur (rempli au calcul)
    bool   depassement = false;   // « 1. » : la mesure dépasse le calibre

    // Résultats du dernier calcul. Convention unique : u = V(a) − V(b), et i
    // est le courant qui entre en `a` et ressort en `b`. Le signe porte le
    // sens du courant, l'affichage collège en prend la valeur absolue.
    double u = 0, i = 0, p = 0;
    double rEff = 0;        // résistance réellement retenue (lampe : elle varie)
    bool   allume = false;  // lampe/DEL qui éclaire

    // Condensateur : tension entre ses armatures, V(a) − V(b). C'est un état et
    // non un résultat : elle ne change qu'avec le temps (voir avancer()). La
    // charge est q = C × uC. Un montage ouvert ou posé commence déchargé.
    double uC = 0;
    double iL = 0;          // bobine : intensité, qui ne change elle aussi qu'avec le temps
    int    etat = 0;        // porte : sortie à 1 ; AOP : −1, 0, +1 (saturé, linéaire, saturé) ; transistor : bloqué, actif, saturé
    double ic = 0;          // courant qui entre par la troisième borne
    double phase = 0;       // GBF : avancement dans la période, de 0 à 1

    double angle = 0;       // moteur : position du rotor à l'écran (radians)

    // Boitier : `b` est un pas à droite de `a`, pour donner l'échelle au dessin. Ses bornes, comptées depuis `a` (la première est toujours en a), et
    // les deux coins de son dessin, comptés en demi-pas de grille.
    Modele modele = Modele::Inerte;
    std::vector<Pt> pattes;
    Pt     coin1, coin2;
    int    horloge = -1;    // dernier niveau vu sur son entrée d'horloge (-1 : aucun encore)
    std::vector<int>    noeuds;     // un par patte
    std::vector<double> iPattes;    // courant qui entre par chaque patte

    // Pièce mécanique : position (m, vers la droite, ou rad) et vitesse. Les chariots sont deux.
    double x = 0, v = 0, x2 = 0, v2 = 0;
    int    tenu = 0;        // l'élève tient la pièce (1), ou le second chariot (2)…
    double cible = 0;       // …et l'amène là

    int na = -1, nb = -1, nc = -1;   // nœuds attribués par la netlist
    int circuit = -1;       // circuit fermé dont il fait partie, -1 : aucun
};

// Bornes réellement reliables, dans l'ordre a, b, c.
Pt troisiemeBorne(const Elem& e);
std::vector<Pt> bornes(const Elem& e);

int         nbPortes();
const char* nomPorte(int fonction);               // « NON-ET »
bool        calculPorte(int fonction, bool e1, bool e2);

// Résistance d'une CTN à sa température, d'une photorésistance à son éclairement.
double resistanceCapteur(const Elem& e);
double seuilDiode(const Elem& e);                 // corrigé de la température

// Nom et aide précis : un moteur et un interrupteur existent en plusieurs
// variantes, rangées dans Elem::valeur2.
const char* nomComposant(Kind k, int variante);
const char* aideComposant(Kind k, int variante);
inline int variante(const Elem& e)
{
    if (e.kind == Kind::Porte) return (int)(e.valeur + 0.5);
    if (e.kind == Kind::Transistor) return e.valeur2 > 0.5 ? 1 : 0;
    if (e.kind == Kind::Boitier) return (int)e.modele;
    return (e.kind == Kind::Interrupteur || e.kind == Kind::Moteur) ? (int)(e.valeur2 + 0.5) : 0;
}

// Bouton poussoir : il revient tout seul quand on le lâche. Ouvert au repos,
// ou fermé pour le poussoir à ouverture.
inline bool estPoussoir(const Elem& e) { return e.kind == Kind::Interrupteur && variante(e) > 0; }
inline bool fermeAuRepos(const Elem& e) { return estPoussoir(e) ? variante(e) == 2 : e.ferme; }

// Moteur prévu pour le courant alternatif du secteur (ventilateur, perceuse).
inline bool moteurSecteur(const Elem& e) { return e.kind == Kind::Moteur && e.valeur2 > 0.5; }

// Voltmètre ou ampèremètre dont l'élève a réglé le calibre.
inline bool calibreChoisi(const Elem& e)
{
    return (e.kind == Kind::Voltmetre || e.kind == Kind::Amperemetre) && e.mode != ModeMultimetre::Tension;
}

// Voltmètre, ou multimètre réglé en voltmètre ou en ohmmètre : il ne laisse
// presque rien passer, et ne compte donc pas comme une branche du circuit.
bool estVoltmetre(const Elem& e);

// Ampèremètre, ou multimètre dont le shunt est en service : presque un fil.
bool estAmperemetre(const Elem& e);

// Netlist : le circuit vu comme un graphe. Reconstruite à chaque modification
// du montage (c'est instantané à cette échelle, et ça évite tout cache faux).
struct Netlist {
    int nbNoeuds = 0;
    std::vector<Pt>  position;   // un point représentatif par nœud
    std::vector<double> potentiel; // par rapport à la masse (rempli au calcul)
    int masse = -1;              // nœud de la masse : celle posée, sinon la borne − du premier générateur
    std::vector<int> degre;      // nombre d'extrémités de dipôles (fils exclus)
    int nbCircuits = 0;          // circuits fermés indépendants posés sur le plan de travail
    std::vector<char> derivation; // le courant se divise à ce nœud (voltmètres exclus)
    std::vector<int> degreTotal; // fils compris — sert au dessin du point de jonction
};

struct Circuit {
    std::vector<Elem> elems;
    int finesse = 1;        // 2 : grille deux fois plus serrée (montages de Crocodile Clips)
    Netlist net;

    int  ajouter(const Elem& e);            // rend l'indice, nomme le dipôle
    void supprimer(int index);
    void vider();
    void construireNetlist();               // remplit net et les na/nb

    // Un nœud est un « nœud » au sens du cours (5e ch.8) quand au moins trois
    // branches d'un même circuit s'y rejoignent : c'est là que le courant se
    // divise. Un voltmètre ou un composant laissé en l'air ne sont pas des branches.
    bool estNoeudDeDerivation(int noeud) const;
    int  nbNoeudsDeDerivation() const;
    bool estJonction(int noeud) const;      // trois dipôles s'y touchent : point plein du schéma

    // Vrai quand le montage ne comporte aucun nœud de dérivation : une seule
    // boucle, donc « circuit en série » dans les mots du programme.
    bool estEnSerie() const;

    // Dipôles branchés entre les deux mêmes nœuds : les branches en
    // dérivation dont le cours dit qu'elles ont la même tension.
    std::vector<std::vector<int>> groupesParalleles() const;

    std::string nomDisponible(Kind k) const;

private:
    void trouverCircuits();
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

// Un drapeau par dipôle : vrai s'il est alimenté par une prise (courant
// alternatif), faux s'il l'est par une pile.
std::vector<char> surSecteur(const Circuit& c);

// Composant dont l'état dépend du temps : le montage doit être avancé à chaque image.
inline bool estDynamique(Kind k) { return k == Kind::Condensateur || k == Kind::Bobine || k == Kind::Gbf; }
bool estMecanique(Modele m);
inline bool estMecanique(const Elem& e) { return e.kind == Kind::Boitier && estMecanique(e.modele); }
inline bool estDynamique(const Elem& e) { return estDynamique(e.kind) || (e.kind == Kind::Boitier && e.modele == Modele::Horloge) || estMecanique(e); }
bool dependDuTemps(const Circuit& c);

// Montage à trois bornes ou à masse : les lois « série / dérivation » n'y suffisent plus.
bool electronique(const Circuit& c);

// ── Boîtiers (Boitier.cpp) ───────────────────────────────────────────────

const char* nomModele(Modele m);
const char* aideModele(Modele m);
inline bool estDecor(const Elem& e) { return e.kind == Kind::Boitier && (e.pattes.empty() || e.modele == Modele::Inerte); }
bool estLogique(Modele m);
Elem boitierNeuf(Modele m, int finesse);          // tel qu'on le prend dans la barre, première borne en (0, 0)
bool pattesCorrectes(const Elem& e);              // assez de bornes pour son modèle, et la première en a
inline double niveauHaut(const Elem& e) { return e.valeur2 > 0 ? e.valeur2 : 5.0; }   // Porte, Non et boîtiers logiques
// Ce que l'élève manœuvre d'un clic.
inline bool estManoeuvrable(const Elem& e)
{
    return e.kind == Kind::Interrupteur || e.kind == Kind::Inverseur || e.kind == Kind::EntreeLogique ||
           (e.kind == Kind::Boitier && (e.modele == Modele::Inverseur || e.modele == Modele::InverseurDouble || e.modele == Modele::InterrupteurDouble));
}
int  sortieLogique(const Elem& e, int patte);     // 0 ou 1 ; -1 si cette patte n'est pas une sortie
int  segments(const Elem& e);                     // Afficheur : un bit par patte allumée

// Un boîtier vu du solveur : des conductances, i = g × (V(p) − V(q)) + j de p vers q.
// Ce sont des rangs de pattes, -1 pour le 0 V.
struct Branche { int p, q; double g, j; };
std::vector<Branche> branches(const Elem& e);

// Relais, 555, compteurs… changent d'état d'après les potentiels qui viennent d'être
// calculés. Vrai si l'un d'eux a changé : il faut recalculer.
bool evoluer(Circuit& c);

// ── Mécanique (Mecanique.cpp) ────────────────────────────────────────────

namespace moteur {                                // petit moteur de 6 V, d'après l'aide de Crocodile Clips
constexpr double kR = 2.85, kBalais = 0.7;        // Ω, et V perdus dans les balais
constexpr double kCouple = 3.65e-3, kFcem = 5.0e-3;   // N·m/A, V·s
}
bool patteMecanique(const Elem& e, int k);        // tige ou axe ; faux : borne électrique
bool patteTournante(const Elem& e, int k);
std::pair<double, double> butees(const Elem& e);  // positions extrêmes, en mètres
bool glisse(const Elem& e);                       // pièce dont on peut tracer la position et la vitesse
bool rupteurFerme(const Elem& e);
bool enMouvement(const Circuit& c);
std::vector<char> noeudsMecaniques(const Circuit& c);   // un drapeau par nœud : les fils y sont des tiges
void mouvoir(Circuit& c, double dt);              // avance toutes les pièces ; la netlist doit être à jour

// Endroits où trois conducteurs se touchent : les points pleins du schéma.
std::vector<Pt> pointsDeJonction(const Circuit& c);

inline int formeGbf(const Elem& e) { return e.calibre == 2.0 ? 2 : e.calibre == 3.0 ? 3 : e.calibre == 4.0 ? 4 : 1; }

// Manœuvre un interrupteur, un inverseur ou une entrée logique.
void basculer(Circuit& c, int index);

// Le temps ne recule pas quand on annule ou qu'on déplace un composant : les
// condensateurs, bobines et GBF d'`apres` reprennent leur état dans `avant`.
void garderEtats(const Circuit& avant, Circuit& apres);

// Vrai si l'appareil n'est relié au reste qu'à travers un récepteur : un
// voltmètre placé ainsi est en série avec lui, et l'empêche de fonctionner.
bool enSerieAvecUnRecepteur(const Circuit& c, int index);

} // namespace croc
