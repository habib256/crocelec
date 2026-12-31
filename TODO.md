# TODO — CrocElec

État au 31/12/2026, établi en comparant le [cahier des charges](docs/CAHIER-DES-CHARGES.md)
(« § » ci-dessous) au code. Les priorités vont de haut en bas.

**[prof]** : demande une décision, un document ou un essai du professeur.

## 1. Fait : ce que l'élève lisait de faux

Corrigé le 31/12/2026, avec un test de recette pour ce qui relève du calcul.

- [x] Un voltmètre ou un composant laissé en l'air ne fait plus croire à une dérivation.
- [x] Lois vérifiées circuit par circuit : plus de « Les intensités diffèrent » à tort.
- [x] Ampèremètre en dérivation et voltmètre en série : signalés, nommés et expliqués ;
      l'ampèremètre a un fusible de 10 A.
- [x] Virgule décimale dans les réglages, à l'affichage comme à la saisie.
- [x] Consignes de la Bibliothèque à jour ; les TP qui en ont besoin ouvrent le mode complet.
- [x] « Relever » note le récepteur étudié, même quand on vient de régler la pile.
- [x] Fichiers `.croc` relus exactement ; réglage de multimètre invalide refusé.
- [x] Une étiquette ne cache plus le composant voisin si l'autre côté est libre.

## 2. En classe sur les tablettes

- [ ] **[prof] Essai sur une vraie Galaxy Tab 4** : fluidité avec 25 dipôles
      (30 images/s visées), chargement en moins de 10 s, montage complet au doigt,
      texte lisible. (critères 16 à 18)
- [ ] **[prof]** Vérifier que le réseau du collège laisse passer `github.io`.
- [ ] **Hors ligne après la première visite** (service worker). En profiter pour
      versionner les fichiers : juste après une mise à jour, le navigateur peut
      mélanger ancien et nouveau. (critère 17)
- [ ] **Ne redessiner que si quelque chose change** ; aujourd'hui l'écran est
      redessiné en permanence, ce qui coûte de la batterie. (§ 8.1)
- [ ] **Disposition « Tablette »** : un panneau à la fois, onglets en bas, boutons
      d'au moins 44 px, automatique sous 1 300 px de large. À ajuster après l'essai. (§ 7)
- [ ] **Clavier virtuel** : il ne s'ouvre pas pour le nom du CSV, la durée ni le prix
      du kWh. Le nom du montage passe déjà par la saisie du navigateur.
- [ ] Reprise après rechargement : elle garde le montage, mais perd les relevés.

## 3. Finir les lots 5e, 4e et 3e

### Édition
- [ ] **Double vue schéma ⟷ paillasse**, fonction centrale du cahier des charges.
      Seul le réglage `vuePaillasse` existe, sans effet. (§ 5.1, critère 19)
- [ ] Renommer un composant (la saisie manque).
- [ ] Sélection multiple, déplacement et copie en bloc.
- [ ] Signaler deux composants superposés (aucun avertissement aujourd'hui).
- [ ] Annuler / Refaire pour les réglages du multimètre.
- [ ] Demander confirmation avant de perdre un montage non enregistré (bureau).

### Composants (§ 6.2)
- [ ] Résistance : **code couleurs** affiché et modifiable.
- [ ] Résistance variable (potentiomètre) et diode.
- [ ] Buzzer ; moteur qui tourne à l'écran, avec force contre-électromotrice.
- [ ] Couleur de la DEL ; fil résistant (exercice du fil de 100 m).
- [ ] Bonus : photorésistance et thermistance.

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

- [ ] **Export PNG et SVG du schéma**, pour les cours et les évaluations.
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
- [ ] Paquets macOS, Windows et Linux. La version Windows n'a jamais été compilée.
- [ ] Bureau : vrai sélecteur de fichiers, ouverture par double-clic ou dépôt,
      copie de secours automatique (elle n'existe que sur le web). (§ 6.10)
- [ ] Fiche prof et fiches élèves.
- [ ] Recette : seuil de temps de calcul (3 ms pour 25 dipôles) et manipulation
      aléatoire prolongée sans plantage. (§ 9, critère 14)
- [ ] Solveur : prévenir quand le calcul ne converge pas (silencieux aujourd'hui). (§ 6.4)
- [ ] Automatiser l'essai du site dans un navigateur, y compris Chromium 81.
- [ ] Emscripten : `-sWASM_BIGINT=0` est annoncé obsolète, mais indispensable à
      Chrome 81. Ne pas changer de version sans refaire l'essai.
- [ ] Mettre à jour le cahier des charges : la lampe grille sur la tension (1,4 × U
      nominale), pas sur la puissance ; le `.croc` est du texte, pas du JSON.

## Ordre conseillé

1. L'essai sur tablette, pendant que se font le hors ligne et le redessin à la demande.
2. La disposition « Tablette », d'après cet essai.
3. L'export PNG/SVG et le code couleurs.
4. La double vue, puis les activités guidées : les deux plus gros morceaux.

## Hors périmètre

Alternatif et oscilloscope, condensateurs, bobines, transistors, logique ; comptes,
cloud, notes vers l'ENT. (§ 12)
