// Solver.h — analyse nodale modifiée (MNA) en régime continu.
//
// Taille du problème : (nœuds − 1) + (piles idéales). Une trentaine de dipôles
// donne une matrice d'une vingtaine de lignes — résolue par élimination de
// Gauss avec pivot partiel, sans dépendance externe, en quelques microsecondes
// même sur le Cortex-A7 de la Galaxy Tab 4 (§ 8.1 du cahier des charges).
//
// Deux dipôles ne sont pas linéaires et imposent une boucle de point fixe :
// la lampe (sa résistance monte avec la température, c'est ce qui rend sa
// caractéristique U(I) non rectiligne — 3e ch.6) et la DEL (tension de seuil).
#pragma once

#include <string>
#include <vector>

namespace croc {

struct Circuit;
struct Elem;

struct Diagnostic {
    bool boucleFermee  = false;  // un courant circule quelque part
    bool courtCircuit  = false;  // une pile débite au-delà du raisonnable
    bool singulier     = false;  // montage que le solveur ne sait pas résoudre
    int  iterations    = 0;      // tours de point fixe (lampes, DEL)
    int  taille        = 0;      // dimension du système résolu
    double dureeMs     = 0;
    std::string branchement;     // appareil de mesure mal branché ("" : rien à redire)
    std::vector<std::string> messages; // pour le panneau Journal
};

// Résout le circuit et écrit u, i, p, rEff dans chaque dipôle.
Diagnostic resoudre(Circuit& c);

// Résistances de modélisation, exposées pour les tests et l'interface.
namespace modele {
constexpr double kRFil          = 1e-4;   // 0,1 mΩ : invisible à 3 chiffres
constexpr double kROuvert       = 1e12;   // interrupteur ouvert, lampe grillée
constexpr double kRVoltmetre    = 1e7;    // 10 MΩ, comme un vrai multimètre
constexpr double kRAmperemetre  = 1e-4;
constexpr double kRDelPassante  = 0.5;   // la DEL tient son seuil (cf. § 11 critère 7)
constexpr double kSeuilCourtCircuit = 10.0; // A
constexpr double kRShunt        = 0.01;  // shunt derrière la borne 10 A
constexpr double kRShuntMilli   = 0.1;   // shunt du calibre mA, sur la borne V/Ω
constexpr double kIFusible      = 10.0;  // fusible de la borne 10 A
constexpr double kIFusibleMilli = 0.5;   // fusible du calibre mA
constexpr double kSurtensionLampe = 1.4; // une lampe grille au-delà de 1,4 fois sa tension nominale
} // namespace modele

// Éclat d'une lampe : tension reçue / tension nominale. 0 = éteinte ou
// grillée, 1 = éclat normal, moins = sous-tension, plus = surtension.
double eclatLampe(const Elem& e);

// Moteur : vitesse à l'écran en tours par seconde, positive dans le sens des
// aiguilles d'une montre (courant entrant par la borne a), 0 à l'arrêt. Elle
// suit la tension reçue. Un moteur pour le secteur ne tourne qu'en alternatif,
// toujours dans le même sens ; un moteur à courant continu, qu'en continu.
double vitesseMoteur(const Elem& e, bool alternatif);

// Alimenté, mais pas par le courant qui lui convient : à courant continu sur
// le secteur il vibre sur place, pour le secteur sur une pile il reste immobile.
bool moteurInadapte(const Elem& e, bool alternatif);

// Résistance d'une lampe à la puissance dissipée donnée. Sortie du modèle :
// à froid elle vaut le quart de sa résistance nominale, ce qui reproduit
// l'appel de courant à l'allumage et la courbure de la caractéristique.
double resistanceLampe(double tensionNom, double puissanceNom, double puissance);

// Résistance que le solveur retient pour un dipôle dans son état courant.
double resistanceModele(const Elem& e);

// Résistance vue entre deux nœuds, générateurs éteints — c'est exactement ce
// que lit un ohmmètre posé sur un circuit hors tension (4e ch.7). Rend une
// valeur très grande si les deux nœuds ne communiquent pas.
double resistanceEntre(const Circuit& c, int na, int nb);

// Puissance et énergie (3e ch.7). E = P × t, dans les deux jeux d'unités du
// cours : watts et secondes pour les joules, kilowatts et heures pour le kWh.
inline double energieJoules(double watts, double secondes) { return watts * secondes; }
inline double energieKWh(double watts, double heures) { return watts / 1000.0 * heures; }

// Puissance que les générateurs fournissent au montage : c'est ce que compte
// le compteur électrique de la maison, tous appareils confondus.
double puissanceFournie(const Circuit& c);

} // namespace croc
