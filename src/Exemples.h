// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Exemples.h — bibliothèque de montages du cours.
//
// Volontairement séparée d'App.h : ces montages sont aussi le banc d'essai du
// solveur (tests/test_solveur.cpp), qui doit pouvoir tourner sans interface.
#pragma once

#include <vector>

namespace croc {

struct Circuit;

struct Exemple {
    const char* titre;
    const char* chapitre;
    const char* attendu;
    void (*construire)(Circuit&);
    const char* panneau = nullptr;   // panneau indispensable au montage
    const char* consigne = nullptr;  // étapes du TP, affichées sous le montage ouvert
    double vitesse = 1.0;            // écoulement du temps à l'ouverture (0,1 : dix fois ralenti)
    const char* axes = nullptr;      // Tracé : « I(R1);U(R1) » (abscisse ; ordonnée). Oscilloscope : « V1;V2 »
};

const std::vector<Exemple>& exemples();
const std::vector<Exemple>& exemplesMpi();    // ExemplesMpi.cpp, déjà compris dans exemples()

} // namespace croc
