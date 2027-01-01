// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Fenetre.h — la fenêtre, ses évènements et son contexte OpenGL.
//
// main.cpp ne connaît que ces fonctions. FenetreGlfw.cpp les fournit sur le
// bureau et sur le web, Android.cpp sur les tablettes.
#pragma once

#include <string>

namespace croc::fenetre {

extern const char* const kBibliotheque;      // pour « À propos »

bool  ouvrir();                  // faux si l'écran ou OpenGL manque ; le motif est sur stderr
float echelle();                 // grossissement des textes et des marges
void  brancherImGui();           // après ImGui::CreateContext()
void  fermer();

bool   evenements();             // faux si rien n'est à l'écran : inutile de dessiner
void   attendre(double secondes);    // rend la main plus tôt s'il se passe quelque chose
double temps();                  // en secondes
void   taille(int& largeur, int& hauteur);   // en pixels

void commencerImage();           // juste avant ImGui::NewFrame()
void presenter();                // juste après ImGui::Render()

void titre(const std::string& texte);
void demanderFermeture();
bool fermee();
std::string pilote();            // version d'OpenGL

extern std::string fichierDepose;    // glissé sur la fenêtre, ou donné au lancement

} // namespace croc::fenetre
