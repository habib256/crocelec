# TODO — CrocElec

État au 01/01/2027, établi en comparant le [cahier des charges](docs/CAHIER-DES-CHARGES.md)
(« § » ci-dessous) au code. Les priorités vont de haut en bas.

**[prof]** : demande une décision, un document ou un essai du professeur.

## 1. Fait : ce que l'élève lisait de faux

Corrigé le 31/12/2026, avec un test de recette pour ce qui relève du calcul.

- [x] Un voltmètre ou un composant laissé en l'air ne fait plus croire à une dérivation.
- [x] Lois vérifiées circuit par circuit : plus de « Les intensités diffèrent » à tort.
- [x] Ampèremètre en dérivation et voltmètre en série : signalés, nommés et expliqués ;
      l'ampèremètre a un fusible de 10 A.
- [x] Virgule décimale dans les réglages, à l'affichage comme à la saisie.
- [x] Consignes de la Bibliothèque à jour ; les TP qui en ont besoin ouvrent leur panneau, même en mode Collège.
- [x] « Relever » note le récepteur étudié, même quand on vient de régler la pile.
- [x] Fichiers `.croc` relus exactement ; réglage de multimètre invalide refusé.
- [x] Un fil en l'air est à 0 V, et non à mi-chemin entre ses voisins.
- [x] Fichiers `.CKT` de Crocodile Clips 3 : les 167 montages de la version 3.5 s'ouvrent.
- [x] Une étiquette ne cache plus le composant voisin si l'autre côté est libre.

## 2. En classe sur les tablettes

Essayé le 31/12/2026 sur une Galaxy Tab A 10.1 (SM-T580, Android 8.1, Chrome 138).

- [x] Fluidité : 30 images/s ou plus avec 26 dipôles ; chargement en 5 s environ.
- [x] Un seul appui pour changer d'onglet ; un composant lâché près d'un fil s'y insère.
- [x] Hors ligne après la première visite ; fichiers versionnés. (critère 17)
- [x] Écran redessiné seulement si quelque chose change. (§ 8.1)
- [x] Tenue debout : un panneau à la fois, réglages en bas ; suit la rotation.
- [x] Pavé numérique pour les réglages (bouton « 123 »).
- [ ] À essayer au doigt : zoom à deux doigts, enregistrer et rouvrir un montage,
      saisie du nom du CSV, de la durée et du prix du kWh.
- [ ] **[prof]** Un vrai montage complet, par un élève. (critère 18)
- [ ] **[prof]** Essai sur une Galaxy Tab 4, plus ancienne, si le collège en a.
- [ ] **[prof]** Vérifier que le réseau du collège laisse passer `github.io`.
- [ ] Boutons d'au moins 44 px, onglets compris. (§ 7)
- [ ] Reprise après rechargement : elle garde le montage, mais perd les relevés.

## 3. Finir les lots 5e, 4e et 3e

### Édition
- [ ] **Double vue schéma ⟷ paillasse**, fonction centrale du cahier des charges.
      Seul le réglage `vuePaillasse` existe, sans effet. (§ 5.1, critère 19)
- [ ] Renommer un composant (la saisie manque).
- [ ] Sélection multiple, déplacement et copie en bloc.
- [ ] Signaler deux composants superposés (aucun avertissement aujourd'hui).
- [ ] Demander confirmation avant de perdre un montage non enregistré (bureau).

### Composants (§ 6.2)
- [x] Résistance : **code couleurs** affiché et modifiable.
- [x] Potentiomètre, diode, buzzer, photorésistance et thermistance (en mode Lycée seulement).
- [ ] **[prof]** Lesquels montrer aussi au collège ? (§ 6.2 les y prévoit)
- [x] Son du buzzer et des haut-parleurs (sous Windows et Linux : construit, jamais écouté).
- [ ] Force contre-électromotrice du moteur simple (celui « avec son axe » l'a).
- [ ] Couleur de la DEL ; fil résistant (exercice du fil de 100 m).

### Mesures et lois
- [ ] Panneau Lois : additivité des tensions dans un circuit mixte, et branches
      de plusieurs composants (seuls les dipôles isolés sont comparés).
- [ ] Relevés : tension du générateur sur chaque ligne ; copie en tableau Markdown. (§ 6.6)
- [ ] Graphique : glisser une grandeur dessus, jusqu'à quatre courbes, axes
      I = f(U) et P = f(U).
- [ ] Comparaison résistance / lampe sur le même graphique (3e ch.6).
- [ ] Bascule mA ↔ A et Ω ↔ kΩ en un clic. (§ 5.3)

### Affichage
- [ ] Taille du texte réglable jusqu'à ×2 ; vérifier contrastes et daltonisme. (§ 8)
- [ ] Court-circuit : échauffement animé de la pile. (§ 6.7)
- [ ] Options : potentiel en couleur, épaisseur du fil selon I. (§ 6.5)

### Montages du cours qui manquent
- [ ] **[prof]** Circuit mixte du TP 4,50 / 9,00 / 3,00 V : schéma à fournir. (critère 2)
- [ ] **[prof]** Trois résistances et trois voltmètres : photo du cours.
- [ ] **[prof]** Résistance 270 Ω rouge / violet / marron / or : photo du cours,
      après le code couleurs.

## 4. Pédagogie (V4)

- [x] **Export PNG et SVG du schéma**, pour les cours et les évaluations.
- [ ] **Mode élève réel** : bulles, Mesures et Lois masquables et verrouillées par le
      professeur. Aujourd'hui l'élève peut tout rouvrir par les menus.
- [ ] Valeurs affichées : tout / sélection / aucune (aujourd'hui : tout ou rien).
- [ ] Mode leçon : textes et flèches sur le schéma, composants verrouillés.
- [ ] Mode dépannage : une panne cachée à trouver au multimètre.
- [ ] Activités guidées : énoncé, questions, indices, correction automatique,
      dans un fichier que le professeur écrit lui-même. (§ 6.8)
- [ ] Bilan de séance exportable, sans compte ni envoi.
- [ ] Distribuer un montage par simple lien (idée hors cahier des charges).

## 5. Diffusion et entretien (V5)

- [x] Licence : GNU GPL version 3, auteur Arnaud Verhille.
- [ ] **[prof] Confirmer le nom** « CrocElec » au regard de la marque Crocodile Clips. (§ 13 G)
- [ ] Paquets macOS, Windows, Linux, Raspberry Pi, Android et web : scripts et CI écrits ;
      reste à voir la CI passer, Windows surtout, jamais compilé avec Visual Studio.
- [ ] **[prof]** Clé de signature Android, à ranger dans les secrets du dépôt (voir
      `packaging/android/construire.sh`) avant la première publication : sans elle, chaque
      mise à jour oblige à désinstaller, donc à perdre ses montages.
- [ ] Essayer les paquets sur de vraies machines : Windows, Raspberry Pi, tablette, Mac Intel.
- [ ] Bureau : vrai sélecteur de fichiers, ouverture par double-clic ou dépôt,
      copie de secours automatique (elle n'existe que sur le web). (§ 6.10)
- [ ] Fiche prof et fiches élèves.
- [ ] Recette : seuil de temps de calcul (3 ms pour 25 dipôles) et manipulation
      aléatoire prolongée sans plantage. (§ 9, critère 14)
- [ ] Solveur : prévenir quand le calcul ne converge pas (silencieux aujourd'hui). (§ 6.4)
- [x] Fichiers `.CKT` : mécanique animée, haut-parleur, boîtiers dans la barre d'icônes.
- [x] Oscilloscope de paillasse, avec tous ses boutons ; essayé au doigt sur la Tab A.
- [ ] Oscilloscope : sur la tablette, à-coup d'environ 0,4 s avec la base B sur un signal
      lent mêlé au 1 kHz de la calibration.
- [ ] Fichiers `.CKT` : 5 montages sur 167 gardent un écart de tension : PR0007, RADIO, SENSORS, Tr0002
      (0,3 à 0,9 V) et ETAA_P69 (6 V, enregistré juste avant une bascule).
- [ ] Automatiser l'essai du site dans un navigateur, y compris Chromium 81.
- [ ] Emscripten : `-sWASM_BIGINT=0` est annoncé obsolète, mais indispensable à
      Chrome 81. Ne pas changer de version sans refaire l'essai.
- [ ] Mettre à jour le cahier des charges : la lampe grille sur la tension (1,4 × U
      nominale), pas sur la puissance ; le `.croc` est du texte, pas du JSON.

## Ordre conseillé

1. Un essai en classe, avec des élèves.
2. Ce que cet essai aura montré.
3. La double vue, puis les activités guidées : les deux plus gros morceaux.

## Mode Lycée

- [x] TP Pierron « dipôle RC », RLC, filtre RC.
- [x] TP d'électricité de l'option MPI (n° 1, 4 à 9, 11 à 16).
- [ ] **[prof]** Relire les consignes de ces TP, réécrites pour CrocElec.
- [ ] Retenir le mode Collège d'une séance à l'autre.
- [ ] Inverseur double (bipolaire) en un seul composant ; aujourd'hui, deux inverseurs couplés.

## Hors périmètre

Triphasé, analyse fréquentielle, mécanique (engrenages) ; comptes, cloud, notes vers
l'ENT. (§ 12)
