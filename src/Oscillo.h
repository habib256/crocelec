// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Oscillo.h — l'oscilloscope de paillasse : ses réglages, et ce que trace le spot.
//
// Un appareil analogique à deux voies et deux bases de temps (A, et B retardée).
// Rien ici ne dessine : la face avant est dans FaceOscillo.cpp, et le moteur se teste seul.
#pragma once

#include "Circuit.h"

#include <array>
#include <string>
#include <vector>

namespace croc {

// Composants où l'on peut poser une sonde, et la tension qu'on y lit.
bool mesurable(const Elem& e);
double tensionVoie(const Circuit& c, const std::string& nom);

constexpr const char* kSondeCalibration = "@CAL";       // sortie de l'appareil : créneaux 0 / 0,5 V à 1 kHz
constexpr std::array<double, 13> kVoltsDiv = {2e-3, 5e-3, 1e-2, 2e-2, 5e-2, 0.1, 0.2, 0.5, 1, 2, 5, 10, 20};
constexpr std::array<double, 18> kTempsDiv = {0.5, 0.2, 0.1, 5e-2, 2e-2, 1e-2, 5e-3, 2e-3, 1e-3, 5e-4, 2e-4, 1e-4, 5e-5, 2e-5, 1e-5, 5e-6, 2e-6, 1e-6};

enum class Couplage { CA, Masse, CC };
enum class Voies { Un, Deux, Seconde };                 // voie 1, les deux, voie 2
enum class Partage { Add, Alt, Chop };
enum class Horizontal { A, Alt, B };
enum class ModeDecl { Unique, Auto, Normal };
enum class SourceDecl { Voie1, Vertical, Voie2, Externe, Secteur };
enum class CouplageDecl { CC, CA, RejetHF };

struct VoieOscillo {
    std::string source;                // composant sous la sonde ("" : rien)
    int      calibre = 8;              // rang dans kVoltsDiv
    double   fin = 1.0;                // bouton CAL : 1 = étalonné, jusqu'à 0,4
    double   position = 0.0;           // divisions
    Couplage couplage = Couplage::CC;
    bool     inverse = false;
    bool     sonde10 = false;          // sonde qui divise par 10
};

// Un passage du spot. Abscisses en divisions depuis le départ du balayage, ordonnées en volts.
struct TraceOscillo {
    int    voie = 0;                   // 0, 1 ; 2 : somme ; 3 : signal de déclenchement ; 4 : X-Y
    bool   b = false;                  // base de temps B
    double eclat = 1.0;
    float  debutB = -1, finB = -1;     // partie surlignée par la base de temps B
    std::vector<float> x, v1, v2, vd;
};

struct Oscillo {
    // ── Réglages ─────────────────────────────────────────────────────────
    bool   marche = true;
    double intensite = 0.6, intensiteB = 0.7, focus = 0.5, rotation = 0.0, eclairage = 0.6;
    bool   localiser = false;          // enfoncé : ramène le spot dans l'écran
    VoieOscillo voie[2];
    Voies   voies = Voies::Un;
    Partage partage = Partage::Alt;
    double  separation = -2.0;         // écart entre les traces A et B, en divisions
    bool    voirDeclenchement = false, filtre = false;
    Horizontal horizontal = Horizontal::A;
    double positionX = 0.0;
    int    tempsA = 8, tempsB = 10;    // rangs dans kTempsDiv
    double finT = 1.0;                 // 1 = étalonné, jusqu'à 0,4
    bool   fois10 = false, xy = false;
    double retardB = 3.0;              // divisions de la base A
    double retenue = 0.0;              // 0 à 1
    ModeDecl     mode = ModeDecl::Auto;
    SourceDecl   source = SourceDecl::Vertical;
    CouplageDecl couplage = CouplageDecl::CC;
    std::string  externe;
    double niveau = 0.0, niveauB = 1.0;   // −1 à 1 ; pour B, au maximum : « part après le retard »
    bool   descente = false, descenteB = false;

    // ── État ─────────────────────────────────────────────────────────────
    bool   arme = false;               // balayage unique en attente
    bool   declenche = false;          // voyant
    double temps = 0.0;                // temps simulé écoulé
    std::vector<TraceOscillo> traces;
    bool   vivant = false;             // l'image change : il faut redessiner

    double voltsDiv(int n) const { return kVoltsDiv[voie[n].calibre] * (voie[n].sonde10 ? 10 : 1); }
    bool   etalonne() const { return voie[0].fin == 1 && voie[1].fin == 1 && finT == 1; }
    double dureeA() const { return kTempsDiv[tempsA] / finT; }          // secondes par division
    double dureeB() const { return kTempsDiv[tempsB] / finT; }
    double deviation(int n, double volts) const                         // en divisions, sans la position
    {
        return volts / voltsDiv(n) * voie[n].fin * (voie[n].inverse ? -1 : 1);
    }
    double ordonnee(const TraceOscillo& t, std::size_t k) const;        // divisions au-dessus du milieu
    double abscisse(const TraceOscillo& t, std::size_t k) const;        // divisions depuis la gauche

    void armer();                      // bouton UNIQUE
    void brancher(const Circuit& c);   // oublie les sondes posées sur un composant disparu
    void autoregler(const Circuit& c); // choisit sensibilités et balayage d'après les signaux

    // À chaque image, une fois le montage avancé de `dt` : `touche` si on vient de le
    // modifier, `budget` est le temps de calcul permis, en secondes.
    void suivre(const Circuit& c, double dt, bool touche, double budget);

    // Gardé d'une image à l'autre.
    struct Filtre { double bas = 0, haut = 0, avant = 0; bool pret = false; };
    Circuit vif;                       // le montage à la fin de l'image précédente
    bool    aVif = false;
    std::array<double, 3> dernier{};   // dernières tensions des sondes 1, 2, externe
    Filtre  fVoie[3], fDecl[2];
    std::string cle;                   // réglages de la dernière acquisition
    bool    etabli = false;            // signal périodique, bien synchronisé
    double  attendre = 0;              // temps réel avant la prochaine
    int     phase = 0;                 // balayage lent : 0 attend, 1 balaie, 2 retenue
    double  tPhase = 0;
    int     tour = 0;
    bool    pretAMonter = false;
    double  mini = 0, maxi = 0, creteBas = 0, creteHaut = 0;
    bool    bornes = false;
};

} // namespace croc
