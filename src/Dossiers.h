// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
// Dossiers.h — où CrocElec lit et écrit sur un ordinateur (versions de bureau).
//
// Lancé depuis le Finder, un menu ou une AppImage, un logiciel démarre dans « / »
// ou dans un dossier où il n'a pas le droit d'écrire : les réglages et les
// montages doivent trouver leur place tout seuls.
#pragma once

#include <string>

namespace croc {

// Chemin du fichier de disposition. Celui du dossier courant s'il existe déjà,
// sinon celui du dossier de réglages de l'utilisateur, créé au besoin.
std::string fichierReglages(const char* nom);

// Passe dans « Documents » si le dossier courant ne convient pas à des
// montages. Un fichier donné au lancement est d'abord rendu absolu.
void choisirDossierDeTravail(std::string& fichierDonne);

// Le chemin à montrer : complet si c'est CrocElec qui a choisi le dossier, tel
// quel sinon.
std::string cheminAffiche(const std::string& chemin);

} // namespace croc
