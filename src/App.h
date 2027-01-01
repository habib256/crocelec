// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// App.h — état de l'application et panneaux.
//
// Un seul objet App porte tout : le montage, le dernier résultat de calcul,
// l'outil courant, la vue et les réglages d'affichage. Les panneaux sont des
// fonctions libres qui prennent App& — pas d'héritage, pas de singleton :
// à cette échelle, une structure et des fonctions se lisent mieux.
#pragma once

#include "Circuit.h"
#include "Exemples.h"
#include "Oscillo.h"
#include "Solver.h"

#include "imgui.h"
#include "imgui_internal.h"   // ImRect

#include <deque>
#include <string>
#include <vector>

namespace croc {

// Les composants ne sont plus des outils : on les prend en main dans la barre
// (App::enMain) et on les pose, comme dans Crocodile Clips.
enum class Outil {
    Selection,
    Gomme,          // le crocodile : efface ce qu'il touche
};

struct Reglages {
    bool afficherValeurs = false;  // U et I mesurés, accrochés aux dipôles
    bool bulles          = true;   // bulle verte U / I sous le pointeur
    bool afficherGrille  = false;
    bool conseils        = true;   // barre d'état et ronds rouges sur les bornes libres
    bool afficherNoms    = true;
    bool afficherNoeuds  = true;   // pastille sur les nœuds de dérivation
    bool animerCourant   = true;
    bool sensElectrons   = false;  // false = sens conventionnel (+ vers −)
    bool vuePaillasse    = false;  // réservé au lot V1 (bascule schéma/paillasse)
    int  niveau          = 0;      // filtre de la barre de composants : 6, 5, 4, 3, 2 (lycée), ou 0 pour tout
    bool son             = true;   // haut-parleurs et buzzers
    // Tout le logiciel : électronique, mécanique, GBF, oscilloscope, panneaux Courbe
    // et Tracé. C'est l'état de départ. Le mode Collège (menu Options) le met à
    // false : il ne reste que le programme du collège, dans une interface allégée
    // (gros boutons, gros texte, panneaux Bibliothèque, Lois, Mesures et
    // Multimètre ; ni relevés, ni graphique, ni journal). C'est la disposition
    // « Élève » du § 7 du cahier des charges.
    bool lycee           = true;
};

// Une ligne du tableau de relevés : ce que l'élève recopierait sur son cahier
// avant de le porter au tableur (§ 6.6 du cahier des charges).
struct Releve {
    std::string dipole;
    double u = 0, i = 0, r = 0, p = 0;
};

// Un point de la courbe du temps (mode Lycée).
struct PointCourbe {
    double t = 0;
    double q = 0, u = 0, i = 0;    // dipôle étudié : charge, tension, intensité
    double g = 0;                  // tension du générateur
    double x = 0, v = 0;           // pièce mécanique : position (m) et vitesse (m/s)
    double x2 = 0, v2 = 0;         // second chariot
    bool   rupture = false;        // on vient de toucher au montage : la courbe peut changer de pente
};
enum class Grandeur { Charge, Tension, Intensite, Position, Vitesse };

struct App {
    Circuit    circuit;
    Diagnostic diag;
    Reglages   reglages;

    Outil outil     = Outil::Selection;
    int   selection = -1;

    // Vue : origine (en pixels écran) et échelle du quadrillage.
    ImVec2 pan  = ImVec2(0, 0);
    float  zoom = 1.0f;
    // Deux doigts sur l'écran (web) : écartement et déplacement à appliquer.
    bool   pincement = false;
    float  pinceFacteur = 1.0f;
    ImVec2 pinceCentre = ImVec2(0, 0), pinceDecalage = ImVec2(0, 0);

    float  facteurZoom = 1.0f;      // demandé par le menu Affichage
    bool   vueInitialisee = false;
    bool   ajusterVue     = true;   // recadrer sur le montage au prochain rendu

    // Composant pris dans la barre, en attente d'être posé (COUNT : aucun).
    Kind enMain = Kind::COUNT;
    int  enMainVariante = 0;        // poussoir, moteur pour le secteur…
    int  enMainVertical = 0;        // 1 : vertical ; pour un boîtier, nombre de quarts de tour
    int  familleOuverte = 0;
    bool demanderValeur = false;    // ouvrir la fenêtre de réglage du composant choisi
    std::string aideBarre;          // aide de l'icône survolée, pour la barre d'état

    // Fil en cours de tracé. `bobine` : on a cliqué une extrémité sans tirer,
    // le fil suit le pointeur jusqu'au clic suivant.
    bool trace = false;
    bool bobine = false;
    Pt   traceDepart;
    Pt   traceFin;

    double tempsAnim = 0.0;   // horloge de l'animation du courant
    bool   moteurTourne = false;   // au moins un : l'image doit être redessinée
    bool   pause = false;     // fige le mouvement du courant et le compteur

    std::vector<Releve> releves;
    std::string dipoleSuivi;        // dernier récepteur choisi : c'est lui qu'on relève
    std::string panneauDemande;     // panneau à ouvrir, même en mode Collège (montages du TP)
    std::string cheminCsv = "releves.csv";

    // Énergie (3e ch.7) : calcul E = P × t sur l'appareil choisi, et compteur
    // de l'installation qui tourne en temps accéléré.
    double prixKWh          = 0.20;   // €/kWh — à ajuster au tarif en vigueur
    double dureeMinutes     = 60.0;   // durée du calcul E = P × t
    bool   compteurEnMarche = false;
    double compteurJoules   = 0.0;
    double compteurSecondes = 0.0;    // temps simulé, pas le temps réel
    double acceleration     = 60.0;   // 1 s à l'écran = 1 min au compteur

    // Courbe en fonction du temps (Courbe.cpp, mode Lycée).
    std::vector<PointCourbe> courbe;
    std::string dipoleCourbe;            // nom du dipôle étudié ("" : choisi tout seul)
    Grandeur grandeur       = Grandeur::Charge;
    bool   courbeGenerateur = false;     // tracer aussi la tension du générateur
    double vitesseTemps     = 1.0;       // 0,01 : cent fois ralenti
    double tempsCourbe      = 0.0;
    double picCondensateur  = 0.0, picBobine = 0.0;   // plus grands i et u rencontrés : repère du régime permanent
    double signeCourbe      = 0.0;
    bool   tangente         = false;
    double tangenteT        = 0.0;
    bool   transitoire      = false;     // quelque chose évolue : l'image doit être redessinée
    int    tropRapide       = 0;         // images de suite où le calcul a peiné à suivre

    // Panneaux Oscilloscope et Tracé (Labo.cpp, mode Lycée). Une grandeur s'écrit
    // « U(V1) », « IC(T1) »… ; une voie d'oscilloscope est le nom d'un composant.
    std::string voieA, voieB;
    double sensA = 2.0, sensB = 2.0;     // volts par division
    double balayage = 1e-3;              // secondes par division
    bool   numerique = false;            // ne montrer que les points échantillonnés
    int    nbPoints = 192;
    std::string axeX, axeY;
    std::vector<std::pair<double, double>> trace_xy;

    // Oscilloscope de paillasse (FaceOscillo.cpp, mode Lycée).
    Oscillo oscillo;
    bool   oscilloOuvert = false;
    bool   oscilloLibre  = false;        // l'élève a déjà posé ses sondes : ne plus les choisir pour lui
    double tempsSimule   = 0.0;          // temps écoulé dans le montage
    std::string signatureMontage() const;   // change dès qu'on modifie le montage ou un interrupteur

    // Export du schéma en image.
    bool   masquerMesures    = false;    // vrai pendant l'export d'une évaluation
    bool   exportSansCouleur = false;

    std::deque<std::string> journal;
    std::vector<Elem>       pressePapier;
    std::vector<Circuit>    historique;   // pile d'annulation
    std::vector<Circuit>    refaits;      // ce qu'on a annulé, pour Refaire
    std::string             fichierCourant;

    void note(const std::string& message);
    void memoriser();          // à appeler AVANT toute modification du montage
    void memoriser(const Circuit& avant);
    void annuler();
    void refaire();
    std::string conseil() const;   // ce que l'élève peut faire maintenant ("" : rien à dire)
    void recalculer();
    int  indiceSuivi();        // récepteur étudié ; régler la pile ne le change pas (-1 : aucun)
    void relever();            // fige une ligne de mesures sur ce récepteur
    void avancerCompteur(double dtReel);
    void tournerMoteurs(double dtReel);
    void avancerTemps(double dtReel);  // condensateurs, bobines, GBF, et leur courbe
    void noterCourbe(double dt);       // dt = 0 : le montage vient de changer
    void effacerCourbe();
    void recommencer();                // tout décharger et reprendre à t = 0
    int  indiceCourbe() const;         // dipôle étudié (-1 : aucun)
    void reglerAxes(const std::string& axes);   // d'après Exemple::axes
    bool ouvrirOctets(const std::string& octets, const std::string& nom);   // fichier .croc ou .CKT ; faux s'il est illisible
    std::string avis;                  // à montrer dans une fenêtre, puis effacé
    void montageOuvert();              // après l'ouverture d'un fichier ou d'un exemple
    void prendre(Kind k, bool vertical, int variante = 0);
    void lacher();             // repose le composant en main, abandonne le fil
    void nouveau();
    void supprimerSelection();
    void mordre(int index);    // crocodile : répare un composant grillé, efface les autres
    std::string rechute;       // montage laissé par une réparation qui n'a pas tenu
    void copier();
    void coller();
    void tournerSelection();   // quart de tour du dipôle choisi (touche R)
};

// Barres et dessin (Barre.cpp, Schematic.cpp)
void barreOutils(App& app);
void barreEtat(App& app);
void dessineCrocodile(ImDrawList* dl, ImVec2 centre, float rayon, bool mord);
struct Toile;
void dessineSymbole(Toile* dl, const Elem& e, ImVec2 A, ImVec2 B, float zoom, ImU32 col);

// Export (Export.cpp, Schematic.cpp)
inline constexpr const char* kDangerSecteur = "230 V : DANGER DE MORT. Simulation seulement, ne jamais reproduire à la maison.";
std::string schemaSvg(App& app);                // contenu du fichier
std::string schemaPng(App& app);
ImRect etendueMontage(const App& app);          // place occupée, étiquettes comprises
void dessineMontage(Toile& t, const App& app);

// Multimètre (Multimetre.cpp) : dessiné comme le vrai, `coin` en haut à gauche.
// Sert au voltmètre, à l'ampèremètre et au multimètre.
Elem vueMultimetre(const Elem& e);              // l'appareil vu comme un multimètre réglé
constexpr float kHauteurMultimetre = 1.5f;      // hauteur / largeur du boîtier
void dessineMultimetre(ImDrawList* dl, const Elem& e, ImVec2 coin, float largeur, ImU32 contour, int cran = -1);
bool reglerMultimetre(Elem& e);                 // face avant en grand ; vrai si un réglage a changé
std::string lectureMultimetre(const Elem& e);   // ce qu'affiche l'écran, avec l'unité

// Panneaux (Schematic.cpp, Panels.cpp, Instruments.cpp)
void panneauSchema(App& app);
void contenuProprietes(App& app);
void panneauProprietes(App& app);
void panneauMesures(App& app);
void panneauLois(App& app);
void panneauJournal(App& app);
void panneauBibliotheque(App& app);
void panneauMultimetre(App& app);
void panneauReleves(App& app);
void panneauGraphique(App& app);
void panneauEnergie(App& app);
void panneauCourbe(App& app);
void panneauOscilloscope(App& app);
void panneauTrace(App& app);
void fenetreOscilloscope(App& app);              // à appeler après le schéma

} // namespace croc
