// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Web.h — ce que le navigateur, ou Android, fait à la place du disque.
//
// Une page n'a pas accès aux fichiers : enregistrer devient un téléchargement,
// ouvrir passe par le sélecteur du navigateur, et le contenu arrive plus tard.
// Une application Android n'en voit guère plus : mêmes fonctions, même interface
// au doigt (Web.cpp pour le navigateur, Android.cpp pour l'application).
#pragma once

#include <string>

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
#define CROC_SANS_DISQUE

namespace croc::web {

#ifdef __ANDROID__
inline const std::string kMontageRange = "Montage enregistré : ";
inline const std::string kExporte = "à enregistrer : ";          // l'élève choisit encore l'endroit
#else
inline const std::string kMontageRange = "Montage téléchargé : ";
inline const std::string kExporte = "téléchargé : ";
#endif

// Faux si l'appareil n'a pas pu écrire.
bool telecharger(const std::string& nom, const std::string& contenu, const char* typeMime);

void telechargerOctets(const std::string& nom, const std::string& octets, const char* typeMime);   // image

// Ouvre le sélecteur de fichiers. À appeler juste après un clic ou une touche,
// sinon le navigateur le refuse.
void demanderFichier();

// Vrai une seule fois par fichier choisi.
bool fichierRecu(std::string& nom, std::string& contenu);

// Demande un nom de fichier. Vide si l'élève renonce.

// Copie de secours du montage dans le navigateur ("" pour l'effacer).
void        ecrireSecours(const std::string& texte);
std::string lireSecours();

// Geste à deux doigts depuis le dernier appel : écartement, milieu, décalage.
// Vrai si le dernier geste vient d'un doigt : il faut alors passer par
// demander() pour toute saisie, seule façon d'ouvrir le clavier de la tablette.
bool tactile();

// Ouvre un champ de saisie dans la page. La réponse arrive quelques images plus
// tard : reponse() la rend une seule fois, à qui présente la même clé.
void demander(const std::string& cle, const std::string& question, const std::string& valeur, bool nombre);
bool reponse(const std::string& cle, std::string& valeur);

// Évite que l'affichage interroge la puce graphique à chaque image.
void preparerAffichage();

struct Pince { float facteur = 1, x = 0, y = 0, dx = 0, dy = 0; };
bool pincement(Pince& p);
bool gesteEnAttente();     // un geste ou un fichier attend d'être traité

} // namespace croc::web
#endif
