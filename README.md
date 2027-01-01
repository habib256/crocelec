# CrocElec

Simulateur de circuits électriques **pour le collège** — symboles normalisés du
cahier, unités françaises, lois du programme vérifiées à l'écran.

**Utiliser CrocElec dans le navigateur : <https://habib256.github.io/crocelec/>**

> Cahier des charges complet : [`docs/CAHIER-DES-CHARGES.md`](docs/CAHIER-DES-CHARGES.md)

## Versions à télécharger

Chaque version publiée est sur la page
[Releases](https://github.com/habib256/crocelec/releases), avec ses sommes SHA-256 :

| Système | Fichier `crocelec-<version>-…` | Construit par |
|---|---|---|
| macOS 10.15 et plus, Intel et Apple | `macos-universal.dmg` | `packaging/macos/construire.sh` |
| Windows 10 et 11 | `windows-x86_64.zip`, `windows-aarch64.zip` (ARM) | `packaging/windows/construire.sh` |
| Linux : Ubuntu 22.04, Debian 12 et plus | `linux-x86_64.deb`, `.AppImage`, `.tar.gz` | `packaging/linux/conteneur.sh construire linux` |
| Raspberry Pi OS 12 et plus, 64 bits | `raspberry-aarch64.deb`, `.AppImage`, `.tar.gz` | `packaging/linux/conteneur.sh construire raspberry` |
| Android 5.0 et plus | `android-universal.apk` | `packaging/android/construire.sh` |
| Web, à héberger soi-même | `web-wasm.zip` | `packaging/web/construire.sh` |

Les programmes ne sont signés ni auprès d'Apple ni auprès de Microsoft : le système avertit
au premier lancement. Le fichier LISEZ-MOI joint dit comment passer outre.

Chaque script range son résultat dans `dist/` ; un `verifier.sh` ou un `essayer.sh` voisin le
contrôle. GitHub Actions les lance à chaque push (`.github/workflows/ci.yml`) et garde les
paquets 30 jours. Pour publier : mettre à jour la version dans `CMakeLists.txt`, puis
pousser l'étiquette du même numéro, `v0.1.0` par exemple (`release.yml`).

## Construire et lancer

```bash
./setup_imgui.sh            # Dear ImGui (branche docking, commit épinglé) + GLFW
cmake -S . -B build
cmake --build build -j
./build/crocelec
```

Options de CMake, pour un programme à distribuer :

| Option | Effet |
|---|---|
| `-DCROCELEC_GLFW_EMBARQUE=ON` | télécharge GLFW (version épinglée) et le lie en statique ; d'office sous Windows |
| `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` | binaire Mac universel, avec l'option précédente |
| `-DCROCELEC_GLES=ON` | OpenGL ES 2 au lieu d'OpenGL (Raspberry Pi) |
| `-DCROCELEC_MINIAUDIO=OFF` | ne télécharge pas miniaudio : sans son sous Windows et Linux |

`./setup_imgui.sh --sources-seules` ne récupère qu'ImGui, sans rien installer.
`crocelec --essai` ouvre la fenêtre, dessine quelques images et s'arrête.
La disposition des panneaux est gardée dans le dossier de réglages de l'utilisateur,
ou dans `crocelec-v8.ini` s'il existe dans le dossier courant.

### Version web

```bash
./build_wasm.sh             # Emscripten requis ; produit build-web/site/
./build_wasm.sh --servir    # idem, puis http://localhost:8000
```

`packaging/web/construire.sh` construit ce site, le contrôle et en fait l'archive `dist/crocelec-<version>-web-wasm.zip`,
avec la version d'Emscripten fixée par `packaging/web/emscripten.env` ;
`packaging/web/essayer.sh` ouvre cette archive dans Chrome sans écran, puis
recommence serveur éteint.

`build-web/site/` (cinq fichiers, environ 0,4 Mo compressés) se dépose tel quel
sur un hébergement statique. Enregistrer et exporter deviennent des
téléchargements, ouvrir passe par le sélecteur de fichiers du navigateur.
Essayé dans Chrome 159 et dans Chromium 81, la version des tablettes sous
Android 4.4 ; **pas encore sur une vraie Galaxy Tab 4**.

Chaque push sur `main` met le site à jour, si la recette passe
(`.github/workflows/pages.yml`).

### Application Android

```bash
./setup_imgui.sh --sources-seules
packaging/android/construire.sh    # SDK Android et JDK 17 requis ; Gradle se télécharge seul
packaging/android/essayer.sh       # l'installe sur l'appareil branché et vérifie qu'elle démarre
```

Un seul APK pour Android 5.0 et plus (`dist/crocelec-<version>-android-universal.apk`), sans
aucune permission. Enregistrer range le montage dans l'application, Ouvrir les
propose ou passe par le sélecteur d'Android ; un appui long sur un montage permet
de le copier ailleurs ou de le supprimer. **Désinstaller l'application peut
effacer ses montages.** Sans clé de publication (voir l'en-tête de
`construire.sh`), l'APK porte la clé de débogage de la machine : pour installer
celui d'une autre, il faut d'abord désinstaller.

## Recette

```bash
./build/crocelec_tests      # 606 vérifications chiffrées, tirées des cours
```

Chaque test reprend une valeur écrite dans un chapitre : 9 V et cinq lampes en
série → 1,80 V chacune ; R = 60 Ω sous 6 V → 100 mA ; DEL 2 V protégée par
350 Ω sur 9 V → 20 mA ; R = 115 Ω sous 230 V → 2 A. Si l'un tombe, une valeur
montrée à un élève est devenue fausse.

## Où en est le logiciel

| Lot | Contenu | État |
|---|---|---|
| **V0 — socle** | fenêtre dockée, canevas, solveur continu, animation du courant | **fait** |
| **V1 — 5e** | série/dérivation, nœuds, panneau Lois, mode panne, appareils simplifiés | **fait**, sauf la double vue schéma ⟷ paillasse |
| **V2 — 4e** | multimètre à calibres, relevés, export CSV, build tablette | **fait** ; build web à valider sur Galaxy Tab 4, disposition « Tablette » à faire |
| **V3 — 3e** | générateur réglable, caractéristique U = f(I), puissance et énergie | **fait**, sauf le glisser-déposer d'une grandeur vers le graphique |

Déjà utilisable en classe : les dix-huit montages de collège de la **Bibliothèque** —
circuit simple, série, dérivation, TP 9 V / 5 lampes, loi d'Ohm avec voltmètre
et ampèremètre, mesure au multimètre, caractéristique U = f(I) d'une résistance
puis d'une lampe, DEL protégée, guirlande, court-circuit, test conducteur /
isolant, fusible, circuit mixte, applications (lave-linge, smartphone,
bouilloire), ventilateur, puissance et énergie, installation domestique.
Restent à saisir, faute du schéma exact du cours : le circuit mixte du TP
4,50 / 9,00 / 3,00 V, les trois résistances et trois voltmètres, la résistance
270 Ω à code couleurs.

## Ce qui est en place

- **Écran calqué sur Crocodile Clips 3** : menus Fichier, Édition, Affichage,
  Mesure, Options, Fenêtre, ? ; barre d'icônes où chaque famille déroule ses
  composants ; plan de travail blanc sur toute la largeur ; volet du bas à la
  place de l'oscillogramme ; barre d'état et aide F1. Les icônes et le crocodile
  sont dessinés par le code, rien n'est repris du logiciel d'origine.
- **Mêmes gestes** : glisser une icône (ou la cliquer puis cliquer le plan de
  travail) ; cliquer une extrémité pour dérouler un fil, ou le tirer ; cliquer la
  valeur d'un composant pour la changer ; cliquer le bouton sous l'interrupteur,
  ou garder appuyé celui d'un **poussoir** (à fermeture ou à ouverture) ;
  effacer au **crocodile**, qui répare d'abord un composant grillé ; bulle
  verte U / I au survol. R tourne, Ctrl+Z annule, Ctrl+C / X / V copient.
- **Interface complète au démarrage** : tous les panneaux (Multimètre, Relevés,
  Graphique, Énergie, Journal…) et la bascule Électrons. Le **Mode Collège**
  (menu Options, voir plus bas) l'allège pour les élèves.
- **Filtre par niveau** (menu Options) : en 4e, on voit ce qui sert en 6e, 5e et
  4e, pas la prise 230 V de 3e.
- **Solveur** : analyse nodale modifiée, régime continu, permanent (aucun bouton
  « lancer »). Lampe **non ohmique** (sa résistance monte avec la température),
  DEL à tension de seuil, court-circuit calculé au lieu de faire échouer le calcul.
- **Moteur** : il tourne sur lui-même, d'autant plus vite que la tension est
  grande, et une flèche courbe montre son sens de rotation. Inverser la pile
  inverse ce sens. Deux sortes, dans la barre et dans ses réglages : à courant continu
  (sur le secteur, il vibre sans tourner) ou pour le secteur, comme celui d'un
  ventilateur, qui tourne toujours dans le même sens.
- **Lampe** : son éclat suit la tension reçue, de la lueur (sous-tension) à
  l'éblouissement (surtension) ; au-delà de 1,4 fois sa tension nominale elle
  grille, et le message compare tension reçue et tension prévue.
- **Panneau Lois** : unicité de l'intensité en série, additivité des tensions,
  loi des nœuds, unicité de la tension en dérivation, loi d'Ohm — énoncées et
  vérifiées sur le montage de l'élève.
- **Multimètre** (4e ch.7) : le schéma garde les symboles normalisés ; un clic
  sur un voltmètre ou un ampèremètre ouvre le multimètre correspondant, dont on
  tourne le sélecteur. Le composant Multimètre a toutes les fonctions. Bornes COM / V·Ω·mA / 10 A, sélecteur V–A–Ω,
  calibres 2 / 20 / 200 / 1000 V, 2 / 20 / 200 mA et 10 A, affichage **« 1. »**
  au dépassement. L'impédance suit la **borne**, pas le sélecteur : cordon rouge
  sur 10 A en dérivation, et le **fusible fond** avec l'explication. L'ohmmètre
  mesure la résistance vue générateurs éteints, et prévient si le circuit est
  encore alimenté.
- **Relevés et graphique** : bouton « Relever », tableau U/I/R/P, **export CSV**
  (point-virgule, virgule décimale) ouvrable tel quel dans LibreOffice Calc,
  tracé U = f(I) avec droite de régression, coefficient directeur = R et verdict
  « conducteur ohmique » ou non.
- **Puissance et énergie** (3e ch.7, panneau Énergie) :
  wattmètre sur l'appareil choisi, E = P × t en joules et en kWh, coût au
  tarif saisi (0,20 €/kWh par défaut, à ajuster), compteur de l'installation
  en temps accéléré. Le panneau Lois ajoute P = U × I et vérifie que la
  puissance fournie égale la somme des puissances reçues.
- **Secteur** : prise 230 V (ou 220 V) avec disjoncteur réarmable (2 à 32 A),
  bandeau de danger permanent, courant animé en va-et-vient (alternatif).
- **6e ch.13** : matériau test entre deux pinces (cuivre, graphite, eau
  salée, plastique, bois sec, verre) et fusible réarmable.
- **Aides à l'élève** : les fils suivent le composant qu'on déplace ; un
  composant lâché sur un fil s'y insère en série ; les bornes non reliées
  portent un rond rouge et la barre d'état dit quoi faire (Options > Conseils à
  l'élève pour s'en passer) ; Régler / Tourner / Effacer apparaissent dans la
  barre pour le composant choisi ; Annuler et Refaire couvrent aussi les
  réglages ; la Bibliothèque se filtre par classe. Au doigt : appui long pour
  le menu, deux doigts pour zoomer. Dans le navigateur, un montage interrompu
  est proposé à la reprise.
- **Sécurité et pannes** : clic droit (ou appui long) sur un dipôle pour le faire griller, le
  remplacer, inverser une pile ; lampe et DEL qui grillent ; court-circuit
  signalé et commenté.
- **Code couleurs** des résistances, affiché et modifiable anneau par anneau.
- **Export du schéma** en PNG ou SVG (Fichier > Exporter une image), sans les
  mesures pour une évaluation, sur fond blanc pour l'imprimante.
- **Mode Collège** (menu Options, éteint au démarrage) : coché, il ne garde que le
  programme du collège dans une interface allégée : texte et boutons agrandis,
  panneaux Bibliothèque, Lois, Mesures et Multimètre (calibres et branchements
  restent au programme). Un montage de la Bibliothèque qui a besoin d'un autre
  panneau (Énergie, Graphique) l'ouvre de lui-même. Sans ce mode, tout est proposé : condensateur, bobine, GBF,
  potentiomètre, inverseur, diode, thermistance, photorésistance, buzzer,
  transistor NPN, amplificateur opérationnel, portes logiques, masse et points
  nommés. Trois panneaux s'y ajoutent : **Courbe** (q, u, i en fonction du temps),
  **Oscilloscope** (deux voies, V/div, s/div, échantillonnage) et **Tracé** (une
  grandeur en fonction d'une autre, point par point, avec coefficient directeur et
  CSV). Quarante montages : piles et inverseurs, TP RC, RLC, filtre, et les TP
  d'électricité de l'option MPI (n° 1, 4 à 9, 11 à 16).
  Modèles simplifiés : seuil net pour les diodes, AOP et portes alimentés
  d'office, buzzer muet (il dessine des ondes).
- **Fichiers** : format `.croc` texte, lisible et versionnable.
- **Oscilloscope de paillasse** (Mesure > Oscilloscope de paillasse) : un appareil
  analogique complet dans sa fenêtre, dont chaque bouton agit. Deux voies, AC/GND/DC,
  inversion, ADD/ALT/CHOP, X-Y ; bases de temps A et B retardée, ×10 ; déclenchement
  auto, normal ou unique, pente, niveau, source, retenue ; sortie de calibration.
- **Mécanique** : forces, masses, ressorts, chariots, poulie, volant, engrenages, chaîne,
  crémaillère, moteurs et microrupteur, calculés avec le circuit. Panneau **Courbe** :
  position et vitesse.
- **Son** des haut-parleurs et des buzzers, à couper dans Affichage.
- **Fichiers `.CKT` de Crocodile Clips 3** (versions 3 et 4 du format) : Fichier >
  Ouvrir, glisser-déposer sur la fenêtre, ou `./build/crocelec PONT.CKT`. Textes,
  composants, mécanique et réglages sont repris. Relais, 555, compteurs, bascules,
  décodeurs, afficheur, transformateur, thyristor, PNP… sont aussi dans la barre
  d'icônes en mode Lycée. L'enregistrement se fait en `.croc` : l'original n'est
  jamais modifié.

## Structure

```
src/Circuit.*     dipôles, netlist (nœuds, branches, dérivations)
src/Solver.*      MNA + point fixe pour la lampe et la DEL + résolution LU
src/Schematic.cpp canevas : symboles normalisés, courant animé, édition
src/Barre.cpp     barre d'icônes par familles, barre d'état, crocodile
src/Panels.cpp    Propriétés, Mesures, Lois, Journal, Bibliothèque
src/Multimetre.*  multimètre : boîtier, écran, sélecteur, bornes
src/Instruments.* tableau de relevés, tracé U = f(I)
src/Courbe.cpp    grandeurs en fonction du temps (mode Lycée)
src/Labo.cpp      oscilloscope, tracé d'une grandeur selon une autre (mode Lycée)
src/Export.cpp    schéma en PNG et SVG ; Png.* écrit le fichier, Toile.h le dessin
src/Couleurs.*    code couleurs des résistances
src/Exemples.cpp  montages du cours livrés avec le logiciel
src/ExemplesMpi.cpp  montages des TP de l'option MPI (mode Lycée)
src/Format.*      écriture française des grandeurs (virgule, mA, kΩ)
src/Serialize.*   fichiers .croc
src/Ckt.*         lecture des fichiers .CKT de Crocodile Clips 3
src/Boitier.cpp   relais, 555, compteurs, bascules…
src/Mecanique.cpp masses, ressorts, engrenages, moteurs
src/Oscillo.*     moteur de l'oscilloscope de paillasse ; FaceOscillo.cpp : sa face avant
src/Signal.cpp    signal des haut-parleurs ; Son.* : sa sortie audio
src/Dossiers.*    dossiers de réglages et de travail sur un ordinateur
src/Web.*         téléchargement et ouverture de fichiers dans le navigateur
web/              page d'accueil de la version web, police embarquée
tests/            recette chiffrée, sans interface
cmake/            GLFW et miniaudio, versions épinglées
packaging/        icônes, scripts et fichiers propres à chaque système
```

Dear ImGui n'est pas versionné : `setup_imgui.sh` le récupère au commit épinglé
dans `imgui_pin.env`.

## Auteur et licence

© 2026 Arnaud Verhille, professeur de physique-chimie.

CrocElec est un logiciel libre, distribué sous licence
[GNU GPL version 3](LICENSE), sans aucune garantie. Dear ImGui (MIT), GLFW (zlib),
miniaudio (domaine public ou MIT-0) et la police DejaVu gardent leurs propres licences.
