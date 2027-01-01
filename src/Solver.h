// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Solver.h — analyse nodale modifiée (MNA) en régime continu, et pas à pas dans
// le temps quand le montage contient un condensateur,
// une bobine ou un GBF.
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
    bool instable      = false;  // bouclage logique sans état stable
    int  iterations    = 0;      // tours de point fixe (lampes, DEL)
    int  taille        = 0;      // dimension du système résolu
    double dureeMs     = 0;
    int  pas           = 0;      // pas de temps utilisés par avancer()
    std::string branchement;     // appareil de mesure mal branché ("" : rien à redire)
    std::vector<std::string> messages; // pour le panneau Journal
};

// Résout le circuit et écrit u, i, p, rEff dans chaque dipôle. C'est une photo à
// un instant donné : un condensateur y garde sa charge, une bobine son intensité.
Diagnostic resoudre(Circuit& c);

// Laisse passer `dt` secondes : condensateurs, bobines et GBF évoluent, puis tout
// est recalculé à l'instant d'arrivée. La netlist doit être à jour.
Diagnostic avancer(Circuit& c, double dt);

// Tension que le GBF fournit, `h` secondes après l'instant présent.
double femGbf(const Elem& e, double h = 0.0);

// Résistances de modélisation, exposées pour les tests et l'interface.
namespace modele {
constexpr double kRFil          = 1e-4;   // 0,1 mΩ : invisible à 3 chiffres
constexpr double kROuvert       = 1e15;   // interrupteur ouvert, lampe grillée
constexpr double kRVoltmetre    = 1e7;    // 10 MΩ, comme un vrai multimètre
constexpr double kRAmperemetre  = 1e-4;
constexpr double kRDelPassante  = 0.5;   // la DEL tient son seuil (cf. § 11 critère 7)
constexpr double kSeuilCourtCircuit = 10.0; // A
constexpr double kRShunt        = 0.01;  // shunt derrière la borne 10 A
constexpr double kRShuntMilli   = 0.1;   // shunt du calibre mA, sur la borne V/Ω
constexpr double kRCondensateur = 0.01;  // résistance série du condensateur : évite un courant infini
constexpr double kRFuiteBobine  = 1e5;   // en parallèle sur la bobine : borne la surtension à l'ouverture
constexpr double kGainAop       = 2e4;   // celui du 741
constexpr double kRBloquee      = 2e9;   // diode bloquée : le courant de fuite d'un interrupteur ouvert ne l'amorce pas
constexpr double kRSortie       = 1.0;   // sortie d'un AOP, d'une porte ou d'une entrée logique
constexpr double kREntree       = 1e9;   // entrée de porte laissée en l'air : elle lit 0
constexpr double kVLogique      = 5.0;   // alimentation des portes
constexpr double kSeuilLogique  = 2.5;
constexpr double kIAopMax       = 0.04;  // au-delà, un vrai AOP ne suit plus
constexpr double kSeuilBase     = 0.65;  // transistor : tension base-émetteur
constexpr double kRBase         = 50.0;
constexpr double kVSaturation   = 0.1;   // tension collecteur-émetteur, transistor saturé
constexpr double kRSaturation   = 1.0;
constexpr double kIBaseMax      = 0.05;  // la base grille au-delà
constexpr double kUBuzzer       = 2.0;   // il sonne à partir de là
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
