# Ovirix 0.1.0 — Global Development Checklist

**Date de référence :** 29 décembre 2026
**Version cible :** 0.1.0
**Dépôt :** `~/gk/ovirix` — `GaspardKirira/ovirix`
**Statut :** phases 0 à 6 VALIDATED techniquement (PASS dans les scénarios documentés). Mission étendue aux phases6à10, chacune à qualifier puis committer/pousser séparément. Phases7à18 encoreTODO ; arrêt après10, jamais11. Phase5 publiée dans `25b9ea9`.

## 1. Vision et objectif

Ovirix est un jeu personnel de type sandbox voxel en 3D, à la première personne, développé from scratch en C++20 pour Android. Il est entièrement hors connexion, sans compte, serveur, publicité ni microtransaction. Son univers est original : les textures, objets, structures, créatures, règles et histoires propres au jeu ne sont pas des reproductions des éléments d'un autre jeu.

La première version doit être une véritable édition jouable, pas un prototype. Le joueur doit pouvoir explorer un vaste monde naturel, récolter des ressources, façonner le terrain, bâtir des constructions, utiliser des outils, découvrir des lieux secrets et des trésors, suivre des indices et retrouver sa progression lors des sessions suivantes.

Le monde doit surprendre même son créateur : la connaissance des algorithmes ne doit pas impliquer la connaissance préalable du résultat de chaque seed. Les montagnes, vallées, rivières, cascades, forêts, grottes et zones cachées doivent être variées et cohérentes, avec une échelle et une qualité visuelle permettant une réelle immersion.

À long terme, Ovirix évoluera vers un univers vivant : nature dynamique, êtres vivants, comportements autonomes, survie, civilisations, véhicules, robotique, technologies avancées, vaisseaux et exploration interplanétaire. Ces ambitions ne sont pas des fonctionnalités de la 0.1.0.

## 2. Choix techniques et contraintes

| Élément               | Décision                                                                                  |
| --------------------- | ----------------------------------------------------------------------------------------- |
| Plateforme            | Android                                                                                   |
| Appareil de référence | Pixel 6 Pro, API 37                                                                       |
| ABI cible initiale    | `arm64-v8a`                                                                               |
| minSdk initial        | 21, sans prétendre à une qualification sur toutes les versions Android                    |
| Langage               | C++20                                                                                     |
| Compilation           | NDK r27c (27.2.12479018), CMake                                                           |
| Orchestration         | Vix 3.0.2 via le chemin CMake qualifié ; ne pas utiliser le moteur natif Vix pour Android |
| Packaging             | Gradle, APK                                                                               |
| Graphismes            | EGL, OpenGL ES 3.0                                                                        |
| Entrée Android        | NativeActivity                                                                            |
| Distribution          | Installation locale de l'APK                                                              |
| Réseau                | Aucun besoin du réseau à l'exécution, aucune permission Internet nécessaire               |
| Orientation           | Paysage                                                                                   |
| Contrôles             | Tactiles, multitouch                                                                      |
| Framework indépendant | GKVix en attente                                                                          |

### Principes architecturaux

- [ ] Maintenir la séparation entre données du monde, simulation, rendu, entrées et persistance.
- [x] Ne pas faire dépendre les états des blocs, chunks et objets des identifiants GPU.
- [ ] Utiliser des identifiants stables pour matériaux, objets, lieux et découvertes persistantes.
- [ ] Versionner les algorithmes de génération et les futurs formats de sauvegarde.
- [x] Préserver le déterminisme par seed et l'indépendance de l'ordre de génération.
- [x] Assurer une propriété et une durée de vie explicites des ressources (RAII lorsque pertinent).
- [x] Borner le nombre de chunks résidents, les allocations, les files de travail et les transferts GPU.

Preuve conservée de phase5 :54/150/294chunks, file bornée, au plus1génération/tick
et2meshes/image ; testsCPU et mesuresPixel référencés dans le rapportphase5.
La phase6 ajoute des couches verticales sparse :81/225/441chunks,
LOD<=4096nœuds et un transfertLOD/image ; qualification physique dans le rapport6.
- [x] Maintenir les opérations graphiques sur le thread détenant le contexte valide.
- [x] Concevoir les composants uniquement pour répondre aux besoins réels ; aucun module vide destiné aux versions futures.
- [x] Favoriser les tests reproductibles, les diagnostics explicites et les mesures sur le téléphone.
- [x] Ne pas créer de dépendance tierce injustifiée ni de framework de jeu externe.
- [x] Ne modifier ni GKVix ni les sources de Vix pendant le développement d'Ovirix.

## 3. Tableau de suivi

| Phase | Intitulé                      | Statut      |
| ----: | ----------------------------- | ----------- |
|     0 | Android Qualification         | VALIDATED   |
|     1 | Native Application            | VALIDATED   |
|     2 | Graphics Foundation           | VALIDATED   |
|     3 | Voxel Rendering               | VALIDATED   |
|     4 | Player Controller             | VALIDATED   |
|     5 | Procedural World Foundation   | VALIDATED   |
|     6 | Terrain & Natural Environment | VALIDATED   |
|     7 | Water System                  | TODO        |
|     8 | Vegetation System             | TODO        |
|     9 | Material System               | TODO        |
|    10 | Construction System           | TODO        |
|    11 | Tools & Physical Interactions | TODO        |
|    12 | Discoveries & Treasures       | TODO        |
|    13 | Treasure Hunts                | TODO        |
|    14 | Inventory & Journal           | TODO        |
|    15 | World Persistence             | TODO        |
|    16 | User Interface                | TODO        |
|    17 | Audio Foundation              | TODO        |
|    18 | Optimization & Release        | TODO        |

**Progression actualisée : 7/19 phases techniquement validées (36,8 %).** Ce pourcentage mesure le nombre de phases, et non la quantité de travail réalisée. Les phases 3, 4 et 5 ont été qualifiées séparément ; la validation personnelle du propriétaire reste NOT TESTED. La directive courante autorise les phases6à10 avec cinq jalons Git indépendants après qualification ; la phase11 reste exclue.

---

## Bloc I — Fondations techniques

### Phase 0 — Android Qualification

**Statut : VALIDATED**

- [x] Inventaire des outils Linux, Vix, CMake, SDK et NDK Android.
- [x] Compilation croisée NDK ARM64 : exécutable, archive statique et bibliothèque partagée.
- [x] Validation du C++20.
- [x] Qualification du parcours Vix + CMake + NDK.
- [x] Vérification AArch64 et ABI Android des artefacts par inspection ELF.
- [x] Séparation et réutilisation des contextes CMake Linux et Android.
- [x] Relevé des limites du moteur natif Vix et du faux succès `--platform`.
- [x] Résolution et matérialisation d'un package du Registry ; compilation Android avec adaptation CMake explicite.
- [x] Exécution réelle des programmes NDK direct et Vix/CMake sur Pixel 6 Pro, API 37.

**Preuves acquises :** `android-ndk-audit: value=42 cpp=202002`, code de retour distant 0 pour les deux exécutables. L'intégration automatique des packages Registry en compilation croisée native n'est pas qualifiée. L'audit est conservé dans `~/gk/gkvix/experiments/android-ndk/`.

### Phase 1 — Native Application

**Statut : VALIDATED**

- [x] Structure minimale du projet Android.
- [x] Application NativeActivity en C++20.
- [x] Configuration CMake et Gradle.
- [x] Création et signature de l'APK debug.
- [x] Vérification de la bibliothèque native AArch64 uniquement.
- [x] Installation et lancement sur Pixel 6 Pro en paysage.
- [x] Exécution native confirmée : `__cplusplus=202002`, somme 43, résultat PASS.
- [x] Cycle de vie Android vérifié.
- [x] Absence de crash et d'ANR observé pendant les scénarios testés.
- [x] Rapport de qualification et commandes reproductibles.

**Preuve acquise :** APK de 51 239 octets ; signature valide. Rapport attendu : `docs/reports/phase-01.md`.

### Phase 2 — Graphics Foundation

**Statut : VALIDATED**

- [x] Initialisation et libération EGL.
- [x] Contexte et surface OpenGL ES 3.0.
- [x] Identification des capacités graphiques.
- [x] Compilation et liaison des shaders.
- [x] VBO, VAO et rendu du triangle coloré.
- [x] Présentation de l'image et configuration du viewport.
- [x] Capture ADB confirmant le rendu.
- [x] Trois cycles suspension/reprise, redimensionnement et régression de la phase 1.
- [x] Absence de crash, ANR ou erreur EGL/OpenGL observé pendant les scénarios testés.
- [x] Rapport incluant les limitations et scénarios non reproduits.

**Preuve acquise :** APK debug de 166 632 octets, AArch64, signature valide. La perte involontaire du contexte GPU n'a pas été reproduite ; elle ne doit pas être considérée qualifiée. Rapport attendu : `docs/reports/phase-02.md`.

---

## Bloc II — Infrastructure du monde

### Phase 3 — Voxel Rendering

**Statut : VALIDATED**

- [x] Vecteurs 2D/3D, matrices 4x4, transformations, produit vectoriel et normalisation.
- [x] Projection perspective et matrice de vue.
- [x] Représentation compacte et indépendante du GPU des blocs, matériaux et coordonnées.
- [x] Identifiants de matériaux stables, dimensions de chunks choisies et documentées.
- [x] Géométrie du cube, rendu indexé et textures originales simples.
- [x] Depth testing et back-face culling.
- [x] Génération des meshes à partir des données voxel.
- [x] Suppression des faces internes entre blocs opaques.
- [x] Gestion des faces aux frontières des chunks.
- [x] Gestion explicite des ressources CPU/GPU et recréation des ressources requises lors du cycle de vie graphique.
- [x] Terrain statique de test : herbe, terre, pierre et bois.
- [x] Vérification des orientations, de la profondeur, des textures, des frontières et du nombre de faces.
- [x] Capture d'écran sur Pixel 6 Pro et rapport `docs/reports/phase-03.md`.

**Critère de validation :** terrain voxel statique correctement rendu sur le téléphone, sans trous involontaires aux frontières des chunks.

**Qualification technique acquise :** [rapport phase 3](reports/phase-03.md), [tests CPU](reports/evidence/phase-03/host-tests.log), [preuve sur Pixel](reports/evidence/phase-03/device-tests.log), [capture](reports/evidence/phase-03/voxels.png). Validation subjective prolongée : NOT TESTED.

### Phase 4 — Player Controller

**Statut : VALIDATED**

- [x] Caméra à la première personne, position et orientation.
- [x] Rotations horizontale et verticale ; limitation cohérente de la rotation verticale.
- [x] Joystick virtuel, glissement tactile, saut et course.
- [x] Gestion multitouch, annulation des événements et perte de focus.
- [x] Marche, course, saut, gravité et détection du sol.
- [x] Collisions avec les blocs solides, murs, angles et déplacements diagonaux.
- [x] Mise à jour stable de la simulation indépendante du rendu.
- [x] Viseur et raycast voxel : bloc, face et coordonnées visés.
- [x] Terrain de test avec obstacles et différences de hauteur.
- [x] Vérification des commandes simultanées et de la reprise après suspension.
- [x] Aucun placement ni destruction de blocs à cette phase.
- [x] Rapport `docs/reports/phase-04.md`.

**Critère de validation :** le joueur peut parcourir naturellement un terrain de test sur le téléphone, sans traverser les obstacles lors des scénarios normaux testés.

**Qualification technique :** [rapport phase 4](reports/phase-04.md), [tests CPU](reports/evidence/phase-04/host-tests.log), [vrais gestes à quatre pointeurs](reports/evidence/phase-04/device-tests.log). Ergonomie subjective : NOT TESTED par le propriétaire.

### Phase 5 — Procedural World Foundation

**Statut : VALIDATED (qualification technique ; appréciation manuelle NOT TESTED)**

- [x] Seed aléatoire et possibilité de fournir une seed connue pour les tests.
- [x] Identité de version du générateur de monde.
- [x] Déterminisme pour une même seed et une même version, indépendant de l'ordre de génération.
- [x] Gestion des coordonnées positives, négatives et des frontières de chunks.
- [x] Génération from scratch des reliefs, plaines, collines et montagnes initiales.
- [x] Couches d'herbe, de terre et de pierre.
- [x] Forêts simples et grottes déterministes.
- [x] Distribution initiale des matériaux.
- [x] Position d'apparition sûre : hors des blocs solides et du vide.
- [x] Détection du chunk courant du joueur.
- [x] Chargement progressif des chunks proches et déchargement des chunks éloignés.
- [x] Distance de rendu configurable et mémoire résidente bornée.
- [x] Budget de génération et de transfert des meshes.
- [x] Frustum culling.
- [x] Affichage des contrôles, du viseur et de diagnostics désactivables.
- [x] Tests de reproductibilité, d'ordre de chargement, de continuité et de plusieurs seeds.
- [x] Exploration prolongée, mesure des FPS, de la mémoire et du temps de génération.
- [x] Validation de la suspension/reprise et du fonctionnement en mode avion.
- [x] Rapport `docs/reports/phase-05.md`.

**Critère de validation :** un premier monde procédural explorable sur le téléphone. L'enrichissement visuel et géographique fait l'objet des phases suivantes ; il ne faut pas qualifier le monde minimal comme paysage final de la version.

**État des preuves :** [rapport phase 5](reports/phase-05.md), [tests CPU](reports/evidence/phase-05/host-tests.log), [sanitizers](reports/evidence/phase-05/sanitizers.log), [qualification complète sur Pixel](reports/evidence/phase-05/device-tests.log), [profil continu](reports/evidence/phase-05/profile-live.log) et [mesures](reports/evidence/phase-05/performance.json). Parcours de 300 s : 1640,71 m échantillonnés, 96 centres de chunk, 3911 déchargements, résidence CPU/GPU au plus 150/150 ; 297 fenêtres, 56,09 FPS moyens, minimum 45,40 FPS. PSS 121,04..126,77 Mio. Trois suspensions/reprises, mode avion puis restauration à 0, diagnostics désactivés et lancement normal réussis ; aucun crash/ANR/erreur EGL ou GL observé. [Jeu prêt pour exploration manuelle](reports/evidence/phase-05/ready-to-explore.png), [contrôle après retrait de l'APK de test](reports/evidence/phase-05/final-standalone-check.log). Les interactions automatiques passent par la file native propre à Ovirix ; elles ne remplacent pas l'essai des gestes physiques et du confort par le propriétaire. Pointes d'intervalle de tick à 83,86 ms : l'objectif de débit est mesuré par fenêtre, pas une garantie de chaque image sous 33,3 ms. Distances 1/3 : tests CPU ; benchmark physique : distance 2.

---

## Bloc III — Enrichissement de l'environnement naturel

### Phase 6 — Terrain & Natural Environment

**Statut : VALIDATED — PASS technique ; avis artistique/tactile du propriétaire NOT TESTED.**

Preuves : [ascension réelle de 428 m](reports/evidence/phase-06/mountain-traverse-02-live.log),
[capture au sommet](reports/evidence/phase-06/mountain-traverse-02-summit.png),
[panorama et atmosphère](reports/evidence/phase-06/summit-early-depth-03.png),
[tests CPU](reports/evidence/phase-06/host-tests.log).
La montée historique est qualifiée indépendamment de l'interruption suivante.
Le panorama critique a été rejoué sur le rendu v3 corrigé :
[capture](reports/evidence/phase-06/summit-filtered-04.png),120s à cadrage
identique,55,95FPS moyens/min42,86. La reprise après perte de focus est
[validée physiquement](reports/evidence/phase-06/focus-recovery-01-analysis.json).
Le candidat32 Hz a terminé six parcours sur cinq seeds :1922,831s actives,
6203,630m échantillonnés et8790 contrôles de corps, toutes les fenêtres>=30FPS,
minimum31,04. [Preuves des parcours](reports/phase-06.md#six-parcours-réels-sur-le-même-apk-de-mesure).
Galerie finale PASS technique :9scènes/20images réellement ouvertes,
minimum stabilisé31,98FPS, aucun trou identifié dans les cadrages contrôlés.
[Revue](reports/evidence/phase-06/pacing32-visual-review.json). Les coutures CPU
et les six parcours étayent la continuité ; les résolutions changent au
raffinement, sans geomorph continu. Remise offline/destruction/lancement normal PASS sur le paquet de mesure
et sur le successeur corrigé. [Manifest final](reports/evidence/phase-06/publication-manifest.json).
Les mesures longues restent associées au SHA du paquet de mesure ; la
comparaison de code justifie uniquement la réutilisation du rendu inchangé.
Appréciation artistique et tactile personnelle NOT TESTED.

- [x] Définir une échelle cohérente pour les blocs, le joueur et les paysages.
- [x] Générer des montagnes de grande hauteur, potentiellement de plusieurs centaines de mètres selon les mesures et le rendu retenus.
- [x] Sommets, crêtes, falaises, vallées profondes et plateaux.
- [x] Canyons, plages et cavernes profondes.
- [x] Régions froides et sommets enneigés ; neige et glace statiques, sans météo dynamique.
- [x] Formations rocheuses variées et distribution géologique cohérente.
- [x] Ciel, lumière ambiante et atmosphère visuelle naturelle à éclairage fixe.
- [x] Brouillard de distance et séparation des détails proches et lointains.
- [x] Level of Detail (LOD) pour les paysages éloignés.
- [x] Continuité visuelle entre les niveaux de détail, sans trous ou ruptures gênants.
- [x] Limiter la génération et le rendu selon les budgets du téléphone.
- [x] Tester une variété de seeds et capturer des panoramas depuis plusieurs positions.
- [x] Rapport `docs/reports/phase-06.md`.

**Critère de validation :** grands paysages cohérents, panoramas impressionnants et profondeur géographique réelle, sans compromettre les limites de ressources définies pour l'appareil.

### Phase 7 — Water System

**Statut : TODO**

- [ ] Ruisseaux, rivières et lacs.
- [ ] Grandes étendues d'eau et zones côtières lorsque la génération s'y prête.
- [ ] Lits de rivières, berges naturelles et cascades.
- [ ] Génération géographique cohérente des cours d'eau (relief, continuité et écoulement apparent).
- [ ] Transparence de l'eau et rendu différencié des surfaces aquatiques.
- [ ] Animation de surface, courants visuels et reflets compatibles avec le matériel mobile.
- [ ] Particules et effets visuels des cascades.
- [ ] Comportement minimal et cohérent du joueur dans l'eau, sans système de survie ou noyade.
- [ ] Sons des rivières, lacs et cascades.
- [ ] Tester l'affichage, les transitions eau/terre et les performances.
- [ ] Rapport `docs/reports/phase-07.md`.

**Critère de validation :** l'eau enrichit l'exploration et s'intègre naturellement au relief. La simulation intégrale des fluides, la météo dynamique et les inondations sont exclues.

### Phase 8 — Vegetation System

**Statut : TODO**

- [ ] Chênes, bouleaux et pins, avec designs originaux.
- [ ] Variations de taille, de forme et de densité des arbres.
- [ ] Troncs, écorces, branches, feuilles et aiguilles.
- [ ] Buissons, fougères, herbes basses et hautes, fleurs et champignons.
- [ ] Roseaux et plantes aquatiques.
- [ ] Distribution naturelle selon les caractéristiques du sol, l'altitude et la distance à l'eau.
- [ ] Modèles végétaux non cubiques lorsque cela améliore le rendu.
- [ ] Textures transparentes et traitement correct de la transparence.
- [ ] Animation visuelle légère de l'herbe et du feuillage, sans météo simulée.
- [ ] Optimisation de la végétation dense, des meshes et de la visibilité.
- [ ] Validation des forêts, sous-bois, berges et panoramas végétalisés.
- [ ] Rapport `docs/reports/phase-08.md`.

**Critère de validation :** environnement naturel riche, diversifié et crédible ; aucun emprunt des textures ou modèles distinctifs d'un jeu existant.

---

## Bloc IV — Matériaux, construction et interactions

### Phase 9 — Material System

**Statut : TODO**

Le système doit distinguer matériau, forme et état du bloc. Il enrichit les données minimales déjà construites pendant les phases 3 à 8, sans les remplacer par une abstraction sans besoin.

#### Propriétés

- [ ] Identité stable et nom du matériau.
- [ ] Catégorie et forme compatible.
- [ ] Solidité, collision, transparence et dureté.
- [ ] Texture et variations visuelles originales.
- [ ] Outil approprié et durée/progression d'extraction.
- [ ] Son d'impact et son d'interaction.
- [ ] Particules ou fragments et ressource obtenue après destruction.
- [ ] Méthode de collecte cohérente avec les règles du jeu.
- [ ] Tests des propriétés, identifiants et correspondances matériau/forme.

#### Catalogue initial

| Catégorie        | Matériaux                                                 |
| ---------------- | --------------------------------------------------------- |
| Sols             | Terre, herbe, humus, argile, sable, gravier               |
| Roches           | Granite, calcaire, ardoise, basalte                       |
| Bois             | Chêne, bouleau, pin, écorces, branches, planches, poutres |
| Construction     | Briques, verre, métal, céramique                          |
| Froid            | Neige, glace                                              |
| Minerais         | Charbon, fer, cuivre, or, argent                          |
| Ressources rares | Cristaux, pierres précieuses                              |

- [ ] Implémenter et qualifier le catalogue initial, avec textures, comportements et distribution adaptés.
- [ ] Rapport `docs/reports/phase-09.md`.

**Critère de validation :** bois, roche, verre, terre et autres matériaux se comportent conformément à leurs propriétés et ne sont pas simplement des cubes de couleurs différentes.

### Phase 10 — Construction System

**Statut : TODO**

#### Formes constructibles

- [ ] Cubes pleins.
- [ ] Demi-blocs et dalles.
- [ ] Escaliers.
- [ ] Murs fins.
- [ ] Piliers et poutres.
- [ ] Portes et fenêtres.
- [ ] Clôtures.
- [ ] Échelles.
- [ ] Éléments de toiture.

#### Interaction avec le monde

- [ ] Placement, orientation et sélection des éléments constructibles.
- [ ] Barre de sélection rapide.
- [ ] Validation des placements, y compris à proximité du joueur.
- [ ] Destruction de blocs et modification du terrain.
- [ ] Collecte, stockage minimal et consommation des matériaux de construction.
- [ ] Mise à jour des meshes affectés et des frontières de chunks.
- [ ] Collisions adaptées aux formes non cubiques ; interaction minimale avec portes et échelles.
- [ ] Conservation des modifications d'un chunk lorsqu'il est déchargé et rechargé pendant une session.
- [ ] Tests de placement, destruction, orientation et construction à plusieurs échelles.
- [ ] Construire une maison avec fondations, murs, portes, fenêtres, plancher, escalier et toiture.
- [ ] Rapport `docs/reports/phase-10.md`.

**Critère de validation :** le joueur peut récolter des matériaux, transformer le terrain et construire librement des bâtiments crédibles.

### Phase 11 — Tools & Physical Interactions

**Statut : TODO**

#### Outils

- [ ] Marteau (construction/démolition), pioche (roches/minerais), hache (bois), pelle (sols).
- [ ] Modèles originaux des outils équipés.
- [ ] Sélection et utilisation tactile des outils.
- [ ] Fabrication élémentaire des outils et des matériaux constructibles à partir des ressources nécessaires.

#### Effets physiques et sensoriels

- [ ] Animation de frappe et retour visuel de l'interaction.
- [ ] Résistance des matériaux, progression de la destruction et effet de l'outil approprié.
- [ ] Fissures ou marques d'impact.
- [ ] Particules et fragments du matériau détruit.
- [ ] Sons d'impact distincts selon les matériaux.
- [ ] Collecte de la ressource produite par la destruction.
- [ ] Effets visuels et sonores lors du placement/construction.
- [ ] Vérification de la cohérence des interactions pour tous les outils.
- [ ] Rapport `docs/reports/phase-11.md`.

**Critère de validation :** fabriquer au moins les outils initiaux, les équiper, extraire les ressources, observer des réactions distinctes des matériaux et les utiliser pour construire.

La fabrication simple est incluse pour permettre les outils et matériaux voulus ; il ne s'agit pas encore d'un arbre technologique, d'une industrie automatisée ou d'un système de crafting complexe.

---

## Bloc V — Exploration et découvertes

### Phase 12 — Discoveries & Treasures

**Statut : TODO**

- [ ] Petites ruines et structures abandonnées originales.
- [ ] Passages secrets et grottes spéciales.
- [ ] Coffres cachés, artefacts, ressources et objets rares.
- [ ] Génération procédurale des emplacements et contenus, indépendante de l'ordre de chargement.
- [ ] Identité stable des découvertes, coffres et objets persistants.
- [ ] Système de rareté : commun, peu commun, rare, épique et légendaire.
- [ ] Distribution des raretés à qualifier par les tests de gameplay ; aucun taux figé prématurément.
- [ ] Interaction avec les objets et collecte des trésors.
- [ ] Lampe d'exploration et éclairage local nécessaire à l'exploration des grottes.
- [ ] Non-duplication des découvertes au rechargement des chunks.
- [ ] Validation sur plusieurs seeds, sans divulguer systématiquement les positions au joueur.
- [ ] Rapport `docs/reports/phase-12.md`.

**Critère de validation :** partir à l'aventure et découvrir des lieux et objets que le joueur ne connaît pas à l'avance, y compris lorsqu'il est le développeur.

### Phase 13 — Treasure Hunts

**Statut : TODO**

- [ ] Génération des destinations cachées.
- [ ] Indices textuels ou géographiques générés à partir des emplacements réels.
- [ ] Parchemins et fragments de cartes.
- [ ] Chaînes d'indices simples.
- [ ] Association rigoureuse entre indice et destination.
- [ ] Validation de la cohérence, de l'accessibilité et de l'existence des trésors.
- [ ] Suivi des chasses découvertes et terminées.
- [ ] Tests reproductibles avec des seeds de référence.
- [ ] Rapport `docs/reports/phase-13.md`.

**Critère de validation :** trouver un indice inconnu, suivre sa piste et atteindre le trésor correspondant sans avoir besoin de connaître le code ou la position de génération.

### Phase 14 — Inventory & Journal

**Statut : TODO**

- [ ] Inventaire des ressources et quantités disponibles.
- [ ] Inventaire et équipement des outils.
- [ ] Barre de sélection rapide et cohérence avec les données de construction.
- [ ] Collection des trésors et affichage des raretés.
- [ ] Journal des découvertes, indices et chasses au trésor.
- [ ] Historique des lieux découverts.
- [ ] Interface de fabrication élémentaire.
- [ ] Interfaces tactiles originales, lisibles et adaptées au paysage.
- [ ] Gestion des cas d'inventaire vide, de ressources insuffisantes et d'interactions invalides.
- [ ] Rapport `docs/reports/phase-14.md`.

**Critère de validation :** gérer les ressources, outils et trésors de la partie, consulter les indices et reprendre une aventure entamée.

---

## Bloc VI — Persistance et expérience utilisateur

### Phase 15 — World Persistence

**Statut : TODO**

- [ ] Format de sauvegarde local, versionné et documenté.
- [ ] Identité du monde, seed et version du générateur.
- [ ] Position et orientation du joueur.
- [ ] Persistance des modifications des chunks, du terrain et des constructions.
- [ ] Persistance des ressources, outils, inventaire et sélection.
- [ ] Persistance des découvertes, coffres ouverts, trésors collectés et indices.
- [ ] Sauvegarde de l'état des chasses au trésor.
- [ ] Sauvegarde automatique à des moments définis.
- [ ] Protection contre l'écriture interrompue et gestion d'un fichier invalide.
- [ ] Reprise après fermeture de l'application et après recréation du processus.
- [ ] Vérification qu'un coffre ouvert ne produit pas une nouvelle récompense après rechargement.
- [ ] Vérification qu'une construction reste intacte après déchargement, fermeture puis reprise.
- [ ] Gestion explicite des versions incompatibles du format ou du générateur ; pas de promesse non testée de compatibilité future.
- [ ] Rapport `docs/reports/phase-15.md`.

**Critère de validation :** fermer Ovirix et retrouver son monde cohérent, ses constructions, ses ressources et ses découvertes dans une nouvelle session hors ligne.

### Phase 16 — User Interface

**Statut : TODO**

- [ ] Identité visuelle originale d'Ovirix.
- [ ] Menu principal.
- [ ] Création d'un nouveau monde.
- [ ] Sélection et reprise d'un monde existant.
- [ ] Suppression d'un monde avec confirmation.
- [ ] Menu pause et retour à la partie.
- [ ] Paramètres graphiques et distance de rendu.
- [ ] Sensibilité des commandes tactiles.
- [ ] Volume sonore.
- [ ] Viseur, barre de sélection et retours d'interaction cohérents.
- [ ] Messages d'erreur utiles concernant la sauvegarde, le chargement et les réglages.
- [ ] Interface adaptée au mode paysage, aux dimensions de l'écran et aux zones tactiles.
- [ ] Rapport `docs/reports/phase-16.md`.

**Critère de validation :** lancer Ovirix depuis le téléphone, créer un monde, jouer, configurer l'expérience, mettre en pause et reprendre sans recourir à ADB.

### Phase 17 — Audio Foundation

**Statut : TODO**

- [ ] Lecture native des effets sonores Android.
- [ ] Sons originaux ou ressources audio dûment autorisées.
- [ ] Sons de marche et de déplacement selon le terrain.
- [ ] Sons des outils, impacts, matériaux, destruction et construction.
- [ ] Ambiance des forêts et des grottes.
- [ ] Sons des rivières et cascades.
- [ ] Positionnement spatial lorsque nécessaire.
- [ ] Contrôle du volume et paramètres audio.
- [ ] Gestion des ressources audio, suspension et reprise.
- [ ] Tester la charge et les interruptions de lecture sans compromettre le rendu.
- [ ] Rapport `docs/reports/phase-17.md`.

**Dépendance :** la fondation audio minimale pourra être introduite dès la phase 7 si nécessaire, puis enrichie en phases 11 et 17. La phase 17 consolide et qualifie globalement l'audio.

**Critère de validation :** les actions et l'environnement possèdent des retours sonores cohérents, sans dépendance réseau ni interruption incorrecte du cycle de vie Android.

---

## Bloc VII — Qualification finale

### Phase 18 — Optimization & Release

**Statut : TODO**

- [ ] Optimisation des meshes, textures, LOD, visibilité et végétation.
- [ ] Optimisation de la génération, du streaming et des mises à jour de chunks.
- [ ] Vérification des limites mémoire et de la stabilité du nombre de ressources résidentes.
- [ ] Mesure des FPS et des temps d'image sur des scénarios définis.
- [ ] Mesure de la RAM, des temps de génération et des transferts graphiques.
- [ ] Évaluation énergétique et thermique sur le téléphone.
- [ ] Premier objectif de performance : 30 FPS soutenus sur un scénario d'exploration défini, sous réserve de mesures ; viser une expérience encore plus fluide lorsque possible.
- [ ] Tests prolongés de l'exploration, de la construction et des chasses au trésor.
- [ ] Tests de création, sauvegarde et reprise de plusieurs mondes.
- [ ] Tests de suspension/reprise, retour au premier plan et recréation de la surface.
- [ ] Retester les scénarios graphiques non qualifiés ou les documenter explicitement.
- [ ] Tests en mode avion et vérification de l'absence de dépendance réseau à l'exécution.
- [ ] Tests de régression des phases 0 à 17 dans leur périmètre applicable.
- [ ] Vérification de l'architecture AArch64 et de la signature de l'APK.
- [ ] Production de l'APK final Ovirix 0.1.0 et installation sur Pixel 6 Pro.
- [ ] Documentation des commandes reproductibles, des paramètres et des limitations connues.
- [ ] Rapport `docs/reports/phase-18.md`.

**Critère de validation :** disposer d'un jeu personnel installé, agréable et stable dans le périmètre testé, capable de fonctionner entièrement hors ligne et de conserver durablement la progression du joueur.

---

## 4. Hors périmètre de la version 0.1.0

Ces éléments appartiennent à la vision future mais ne doivent pas être implémentés pendant la 0.1.0 :

- Horloge du monde, calendrier et cycle jour/nuit dynamique.
- Saisons, température, météo dynamique, pluie, vent simulé, orages, éclairs, tonnerre et tempêtes.
- Simulation complète des fluides et inondations.
- Croissance biologique et écosystèmes autonomes.
- Animaux, monstres et personnages non joueurs.
- Intelligence artificielle autonome, perception et mémoire des personnages.
- Santé, faim, survie, noyade, combats et mort du personnage.
- Civilisations, communautés et économie complexe.
- Véhicules, systèmes industriels et automatisation.
- Robots, cyborgs et technologies avancées.
- Vaisseaux et exploration d'autres planètes.
- Multijoueur, comptes, serveurs, synchronisation cloud, publicité et microtransactions.
- Éditeur généraliste, architecture ECS ou système de plugins anticipés.
- Développement indépendant de GKVix et correction du moteur natif Vix.

Les effets visuels statiques (ciel, brouillard, neige, eau, éclairage, végétation animée) et les effets physiques limités aux déplacements et interactions sont bien inclus dans la 0.1.0 ; ils ne constituent pas une simulation dynamique complète de la nature.

## 5. Discipline de qualification

Pour chaque phase :

- [ ] Examiner l'existant et le rapport précédent.
- [ ] Définir précisément le périmètre et les critères d'acceptation.
- [ ] Implémenter uniquement les besoins de la phase ou les dépendances minimales explicitement documentées.
- [ ] Compiler et exécuter les tests automatisés applicables.
- [ ] Produire un APK, installer et tester sur le téléphone lorsque la phase comporte un comportement visible ou une régression Android possible.
- [ ] Capturer les preuves pertinentes : images, Logcat, inspections des artefacts, résultats de tests, temps et mesures.
- [ ] Documenter les erreurs, limitations et scénarios non testés.
- [ ] Produire un rapport distinct dans `docs/reports/`.
- [ ] Marquer la phase VALIDATED seulement lorsque les critères sont effectivement satisfaits.
- [ ] Ne pas effectuer de commit ou push sans autorisation explicite du propriétaire du projet.

Les phases peuvent être exécutées en lots, comme les phases 3 à 5, mais leurs validations restent indépendantes. En cas d'échec bloquant, arrêter la progression et qualifier la correction avant de continuer. Ne fixer aucune date artificielle pour la version : la qualité de l'expérience, les preuves et le périmètre déterminent son achèvement.

## 6. Critère global de réussite de la 0.1.0

- [ ] Je peux lancer Ovirix depuis mon Pixel 6 Pro, sans Internet.
- [ ] Je peux créer un monde dont je ne connais pas le contenu à l'avance.
- [ ] Je peux parcourir de grandes montagnes, des vallées, des forêts, des rivières et des grottes.
- [ ] Je peux récolter des matériaux, fabriquer des outils et observer des interactions physiques et sonores crédibles.
- [ ] Je peux modifier le terrain et construire une maison avec des formes et matériaux variés.
- [ ] Je peux découvrir des ruines, des coffres, des artefacts et des trésors rares.
- [ ] Je peux suivre un indice menant à une découverte qui existe réellement dans le monde.
- [ ] Je peux gérer mes ressources, mon inventaire et mon journal.
- [ ] Je peux quitter le jeu et retrouver mon univers intact lors de la session suivante.
- [ ] Le jeu est suffisamment fluide et stable dans les scénarios qualifiés pour servir de divertissement quotidien.

**Ovirix 0.1.0 est la première édition d'un univers destiné à évoluer, et non la date limite de sa vision.**

## Historique de réconciliation

- 29 décembre 2026 : import du document officiel depuis Downloads, original conservé. SHA-256 original : `3be99dbe449dbe18d1e10ac4837f4711a90d5a124a6255854e109ac45350c4ff`.
- Phase 3 rapprochée des exigences officielles et qualifiée avant le passage à la phase 4. Phases 4 à 18 restent non cochées à ce stade.
- Les critères globaux exprimés à la première personne restent à valider personnellement par le propriétaire ; aucune appréciation subjective n'est supposée.

- Phase 4 qualifiée techniquement : vrais gestes multitouch à quatre pointeurs, collisions, saut/gravité, annulation et trois reprises.
- Phase 5 PARTIAL : fondation implémentée et tests CPU/sanitizers réussis ; téléphone absent d'ADB et d'USB pendant le test en mode avion. Intervention physique requise, progression qualifiée vers la phase 6 suspendue. Aucun achèvement artificiel ni validation subjective déclaré.

**Progression des cases : 95/271 éléments cochés (35.1 %).** Comptage non pondéré ; ne remplace pas le statut des phases ni les validations manuelles en attente.

- Reconnexion du Pixel confirmée ; mode avion rétabli à 0. Une reprise a identifié un défaut du pilote tactile (cible de fenêtre insuffisamment contrôlée). L'overload UID-ciblée a été vérifiée sans envoyer de geste. Les tests tactiles attendent une fenêtre de disponibilité du téléphone ; aucune progression de validation artificielle.

- 29 décembre 2026, clôture phase 5 : reprise exclusive autorisée, APK de test local à InputQueue pour ne pas envoyer de gestes à d'autres applications. Deux essais intermédiaires conservés ; contrôle Logcat circulaire, trajet et capture stabilisée corrigés. Passage final de cinq minutes intégralement réussi, qualification normale après retrait du test confirmée. Mode avion initial restauré. Phases 0–4 préservées ; aucun commit/push. Directive la plus récente : arrêt après phase 5, phase 6 non commencée, propriétaire invité à explorer manuellement. Les entrées historiques PARTIAL ci-dessus décrivent les tentatives antérieures.

- Remise finale à 17:55 : [nouvelle session normale](reports/evidence/phase-05/handoff.json), même APK qualifié ; l'ancienne tâche avait été explicitement retirée, sans crash/ANR. Les mesures de seed 424242 restent celles du benchmark documenté. Aucune case supplémentaire cochée.

- Nouvelle directive : phase 5 committée/poussée (`25b9ea9`), puis implémentation et qualification complètes de phase 6 seulement. Trois documents lus et 21 pages PDF/sept images examinées ; [manifest des références](reports/evidence/phase-06/reference-manifest.json). Aucune nouvelle fonctionnalité cochée à ce stade.

- Phase 6 : échelle et hauteur vérifiées sur Pixel ; ciel, atmosphère et LOD observés dans l'APK précédent, régression encore à effectuer ; deux cases indépendantes du nouveau renderer documentées. Ascension de 428 m réelle, trajet interrompu par ScreenshotUI, quelques fenêtres <30 FPS au sommet. Correction GPU et raffinement des sols en requalification ; aucune validation complète ou subjective prétendue. Coordination du téléphone sans manipulation demandée avant les prochains parcours automatiques.

- Reprise phase6 : panorama v3 corrigé et focus validés ; descente et exploration multiseed actives. Priorité LOD proche testée, aucune phase ultérieure commencée.

- Phase6, descente-final-04 :777,649s actifs,1663,953m,−476m,109centres ; moyenne39,980/min33,18FPS. Contacts et budgetsPASS, trois reprisesPASS. Parcours424242 :250,060s/707,988m,min38,05FPS ; autresseeds et galerie encore en cours.

- Directive nocturne : poursuivre phases6→10 avec commit/push indépendant après chaque qualification. Hôte redémarré : random02interrompu, preuves conservées, remplacement random03encours. Vixprioritaire ; précontrôle ressources, max2jobs/workers, tâches lourdes séquentielles et priorités réduites. Aucun nouveau résultat coché sans preuve.

- 30 décembre 2026, requalification du candidat dd2979 : descente complète762,955s,1662,079m,108centres ;39,990FPS moyens/min38,00,3reprisesPASS. [Analyse réelle](reports/evidence/phase-06/lod-final-descent-01-analysis.json). Résidence178/225chunks,LOD1509/4096,files et transferts bornés ; testsLinuxDebug/Release/sanitizersPASS. Case des budgets validée ; campagne multiseed/galerie/offline encore en cours. Aucun achèvement global ou avis artistique prétendu.

- 30 décembre, correction visuelle complémentaire : microfissures du canyon ramenées de31pixels détectés à0 après origine entière commune et arêtes métriques conformes. Détection de plafonds de caverne hors volume chargé ; extension bornée en cours de qualification. Case budgets remise enPARTIAL sur le nouveau code, sans supprimer les preuves du cache extérieur précédent. Aucun jalon publié avant validation.

- 30 décembre02:14 : correction des cavernes et du coûtGPU. Stencilseul
  insuffisant(d516dd57,19–24FPS) ; copie de couverture détachée testée à
 39,99–40FPS sur4orientations, étatthermique2. CPU/Tsan/ARM PASS. NouvelAPK
 B6 figé320739octets en qualification complète, galerie et exploration
 prolongée suivies indépendamment ; phase6toujoursINPROGRESS, aucune nouvelle
 case cochée avant les preuves finales. Aucun commit6 ni phase7commencée.

- 30 décembre, galerie B6 terminée :20captures réellement examinées,20cadrages stabilisés>=39,93FPS ([revue](reports/evidence/phase-06/coverage-final-visual-review.json)). Pause thermique volontaire au niveau3 ; premier parcours cavern-walk-01 interrompu et non validé. Reprise avec refroidissement préalable<=1 et arrêt dès3 ; aucune nouvelle case cochée sur la seule présence du code.

- Validation partielle B6 : quatre exigences géographiques cochées sur les relevés CPU déterministes et la galerie réelle complète : sommets/crêtes/falaises/vallées/plateaux ; canyons/plages/cavernes ; régions froides/neige/glace ; formations et strates. Phase6 reste IN PROGRESS : continuité en exploration, campagne multiseed prolongée et rapport final encore à achever. La revue de captures ne remplace pas ces parcours.

- 30 décembre03:07 : B6descente interrompue automatiquement au niveau thermique3 après621,822s depuis lancement, FPS encore40 ; aucunachèvement. Correctif limité à32Hz de présentation, physique120Hz et rendu inchangés, nouveauSHA b3de614a en qualification. SuitesCPUréutilisées sur empreintes inchangées ; aucune nouvelle case cochée pour une compilation seule.

- 30 décembre 04:14 : variété de seeds qualifiée sur le même APK32Hz :999,424242,20261229,10703795107636200819,15540725818634039094. Cinq parcours PASS et captures réelles examinées,1772,799s actives ; les30minutes, la caverne, la galerie finale et la remise restent à compléter. Références dans le rapport6. Une seule case indépendante supplémentaire cochée.

- 30 décembre 04:25 : six parcours32Hz terminés sur le même SHA,1922,831s actives,CPU/GPU bornés et contrôles de corps/appuis PASS. Cache profond567chunks,LOD<=4096,files et transferts vérifiés ; une case de budgets supplémentaires cochée. Galerie et remise horsligne/normale encore en cours ; phase6non clôturée.

- 30 décembre04:49 : galerie32Hz complète et examinée,20vues/9scènes, minimum stabilisé31,98FPS ; état thermique observé<=2. Coutures CPU et régression canyon PASS, continuité technique cochée dans les scénarios documentés. Mode avion/destruction normale en cours ; avis artistique et confort tactile du propriétaire NOT TESTED.

- 30 décembre05:08 : clôture technique6 PASS. Campagne de mesure1967,911s actives/5seeds/20vues et>=30FPS, CPU/ARM/sanitizers/TSan PASS, ressources bornées, six reprises et offline/destruction normaux. Dernier paquet320744octets : unique correction de texte32Hz vérifiée avant liaison ; régression90s/3reprises et remise offline/normale propres à son SHA réussies. Aucun mélange de mesures entre SHA. Rapport et manifest final complets ; publication Git séparée à vérifier, propriétaire artistique/tactile NOT TESTED.
