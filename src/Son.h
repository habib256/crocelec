// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Son.h — fait entendre les haut-parleurs et les buzzers du montage.
#pragma once

#include <vector>

namespace croc {

struct Circuit;
struct App;

constexpr int kTauxSon = 22050;              // échantillons par seconde, comme Crocodile Clips

// Signal.cpp : ce que jouent les haut-parleurs, en volts et sans composante continue, sur un
// nombre entier de périodes. Vide s'il n'y a rien d'audible. `budget` : temps de calcul, en s.
std::vector<float> boucleSonore(const Circuit& c, int taux, double budget);

// Son.cpp : à appeler à chaque image.
void sonoriser(App& app, double maintenant);

// Coupe la sortie quand l'application quitte l'écran (Android), puis la reprend.
void suspendreSon(bool oui);

} // namespace croc
