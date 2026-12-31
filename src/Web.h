// Web.h — ce que le navigateur fait à la place du disque (version web seule).
//
// Une page n'a pas accès aux fichiers : enregistrer devient un téléchargement,
// ouvrir passe par le sélecteur du navigateur, et le contenu arrive plus tard.
#pragma once

#include <string>

namespace croc::web {

void telecharger(const std::string& nom, const std::string& contenu, const char* typeMime);

// Ouvre le sélecteur de fichiers. À appeler juste après un clic ou une touche,
// sinon le navigateur le refuse.
void demanderFichier();

// Vrai une seule fois par fichier choisi.
bool fichierRecu(std::string& nom, std::string& contenu);

// Demande un nom de fichier. Vide si l'élève renonce.
std::string demanderNom(const std::string& propose);

// Copie de secours du montage dans le navigateur ("" pour l'effacer).
void        ecrireSecours(const std::string& texte);
std::string lireSecours();

// Geste à deux doigts depuis le dernier appel : écartement, milieu, décalage.
struct Pince { float facteur = 1, x = 0, y = 0, dx = 0, dy = 0; };
bool pincement(Pince& p);

} // namespace croc::web
