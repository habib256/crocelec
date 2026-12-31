// App.h — état de l'application et panneaux.
//
// Un seul objet App porte tout : le montage, le dernier résultat de calcul,
// l'outil courant, la vue et les réglages d'affichage. Les panneaux sont des
// fonctions libres qui prennent App& — pas d'héritage, pas de singleton :
// à cette échelle, une structure et des fonctions se lisent mieux.
#pragma once

#include "Circuit.h"
#include "Exemples.h"
#include "Solver.h"

#include "imgui.h"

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
    // Mode simple (élève) : gros boutons, gros texte, panneaux essentiels
    // (Bibliothèque, Lois, Mesures). Le mode complet (professeur) ajoute
    // Multimètre, Relevés, Graphique, Énergie et Journal.
    // C'est la disposition « Élève » du § 7 du cahier des charges.
    bool modeSimple = true;

    bool afficherValeurs = false;  // U et I mesurés, accrochés aux dipôles
    bool bulles          = true;   // bulle verte U / I sous le pointeur
    bool afficherGrille  = false;
    bool conseils        = true;   // barre d'état et ronds rouges sur les bornes libres
    bool afficherNoms    = true;
    bool afficherNoeuds  = true;   // pastille sur les nœuds de dérivation
    bool animerCourant   = true;
    bool sensElectrons   = false;  // false = sens conventionnel (+ vers −)
    bool vuePaillasse    = false;  // réservé au lot V1 (bascule schéma/paillasse)
    int  niveau          = 0;      // filtre de la barre de composants : 6, 5, 4, 3, ou 0 pour tout
};

// Une ligne du tableau de relevés : ce que l'élève recopierait sur son cahier
// avant de le porter au tableur (§ 6.6 du cahier des charges).
struct Releve {
    std::string dipole;
    double u = 0, i = 0, r = 0, p = 0;
};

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
    bool enMainVertical = false;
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
    std::string panneauDemande;     // panneau du mode complet à ouvrir (montages du TP)
    std::string cheminCsv = "releves.csv";

    // Énergie (3e ch.7) : calcul E = P × t sur l'appareil choisi, et compteur
    // de l'installation qui tourne en temps accéléré.
    double prixKWh          = 0.20;   // €/kWh — à ajuster au tarif en vigueur
    double dureeMinutes     = 60.0;   // durée du calcul E = P × t
    bool   compteurEnMarche = false;
    double compteurJoules   = 0.0;
    double compteurSecondes = 0.0;    // temps simulé, pas le temps réel
    double acceleration     = 60.0;   // 1 s à l'écran = 1 min au compteur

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
void dessineSymbole(ImDrawList* dl, const Elem& e, ImVec2 A, ImVec2 B, float zoom, ImU32 col);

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

} // namespace croc
