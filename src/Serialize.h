// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Serialize.h — format de fichier .croc
//
// Texte, une ligne par dipôle, lisible et versionnable : un montage doit
// pouvoir être diffé, corrigé à la main et ouvert par toutes les versions
// ultérieures (§ 6.10 du cahier des charges). Pas de binaire, pas de
// dépendance JSON.
#pragma once

#include <string>

namespace croc {

struct Circuit;

// Le format lui-même, sans fichier : la version web n'a pas de disque.
std::string versTexte(const Circuit& c);
bool depuisTexte(Circuit& c, const std::string& texte, std::string& erreur);

// Le contenu d'un fichier, .croc ou .CKT de Crocodile Clips. `note` reçoit ce que
// l'utilisateur doit savoir de la conversion ("" : rien).
bool depuisOctets(Circuit& c, const std::string& octets, std::string& erreur, std::string& note);

bool enregistrer(const Circuit& c, const std::string& chemin, std::string& erreur);
bool ouvrir(Circuit& c, const std::string& chemin, std::string& erreur, std::string& note);
bool ouvrir(Circuit& c, const std::string& chemin, std::string& erreur);

} // namespace croc
