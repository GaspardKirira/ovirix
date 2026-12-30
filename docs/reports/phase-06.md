# Phase 6 — Terrain & Natural Environment

**PASS technique — phase6 qualifiée ; appréciation artistique et tactile du propriétaire NOT TESTED.**
La phase5 est publiée dans `25b9ea9`. Le jalon6 porte le titre
`feat(world): implement and qualify terrain system` ; le hash et le résultat
distant sont enregistrés après publication dans le point de reprise.
La mission autorise les phases6→10 avec cinq jalons séparés, puis arrêt avant11.
Aucune fonctionnalité des phases7–10 n’est encore intégrée.

## Candidat et état des preuves

APK debug courant **320744 octets**, SHA256
`6dac2226bc7f73c38a2b32c054b8c0b425dc4b55ad254af440971fcdfe10d9d7`.
Chemin : `app/build/outputs/apk/debug/app-debug.apk` ; archive locale
`build/artifacts/ovirix-phase06-logfix-candidate.apk`.
[Identité](evidence/phase-06/logfix-candidate.json),
[sources](evidence/phase-06/logfix-source-manifest.json).
Les vérifications de ce paquet corrigé sont PASS : installation, parcours,
reprises, offline, destruction normale et lancement sans test.
[Manifest de qualification](evidence/phase-06/publication-manifest.json).

La campagne prolongée et les vingt vues ont été effectuées sur le paquet de
mesure32 Hz **320734 octets**, SHA256
`b3de614a211eb77ec9874b87b2368b97a15e039e1625dec517db8c308875547c`,
archivé sous `build/artifacts/ovirix-phase06-pacing32-candidate.apk`.
[Résumé vérifié de cette campagne](evidence/phase-06/pacing32-qualification-summary.json),
[sources mesurées](evidence/phase-06/pacing32-source-manifest.json).
Ces observations gardent explicitement leur SHA d'origine.

La revue finale a corrigé une seule chaîne de diagnostic du renderer :
`presentation target=40Hz` devient `presentation target=32Hz`. Le timer
était déjà32 Hz. Deux compilations avec les mêmes flagsNDK vérifient des
instructions, données d'exécution et relocations **identiques avant liaison**,
à l'exception des deux octets du message. Les autres sources applicatives
et ressourcesAPK sont identiques. La liaison réorganise le pool de chaînes et
leurs références : les bibliothèques finales ne sont pas déclarées identiques
octet par octet. [Comparaison vérifiée](evidence/phase-06/logfix-code-equivalence.json),
[commandes](evidence/phase-06/logfix-object-commands.json),
[tentative plus stricte rejetée](evidence/phase-06/logfix-linked-layout-differences.json).
La réutilisation du modèleCPU et de la baseline de rendu repose sur cette
comparaison ; les contrôles de packaging, installation et cycle de vie sont
rejoués sur le nouveau SHA. Aucune nouvelle campagne de trente minutes sur
ce successeur n'est prétendue.

| Domaine | État | Preuve |
|---|---|---|
| C++20, NDK/CMake, Gradle, Vix/CMake, ARM64/signature | PASS | Builds et inspection ci-dessous |
| Modèles CPU, déterminisme, coutures, physique, worker | PASS | Debug/Release/sanitizers/TSan et ARM64 |
| Géographie et ressources originales | PASS technique | Relevés CPU, galerie B6 de code graphique identique, captures actuelles |
| Six parcours, cinq seeds, plus de30min actives | PASS |1922,831s,8790 corps contrôlés, tableaux ci-dessous |
| Suspension/reprise pendant les parcours | PASS |3cycles descente +3cycles caverne, même processus, aucune image suspendue observée |
| Galerie finale32 Hz | PASS technique |9 scènes/20 images ouvertes individuellement ; toutes les fenêtres stabilisées>=30 FPS |
| Offline, destruction normale, lancement sans test du paquet de mesure | PASS | Avion restauré, ressources libérées, seed normale aléatoire |
| Paquet avec diagnostic corrigé | PASS | ARM64/signature, comparaison du code, parcours90s/3reprises, offline et remise normale |
| Perte involontaire du contexteGPU | NOT REPRODUCED | Aucun succès inventé |
| Appréciation artistique et gestes physiques du propriétaire | NOT TESTED | Essai personnel nécessaire |

La présence du code n’est pas assimilée à une validation. Les campagnes d’un
ancien SHA restent historiques et ne sont pas agrégées au candidat courant.

## Références et frontière de phase

Checklist Downloads, maquette phase6 et direction artistique des blocs lues
intégralement avant modification. Les5+16pages rendues et7 images de game/
ont été examinées : [manifest](evidence/phase-06/reference-manifest.json).
Les quatre PDF7–10 ont également été lus, leurs87pages rendues examinées :
[manifest](new-reference-manifest.json). Leur implémentation attend la clôture6.
Les originaux Downloads et les271exigences de la checklist sont préservés.
Aucune texture, illustration, construction ou ressource distinctive des
références n’est importée dans le jeu.

Cette phase couvre terrain, textures naturelles, lumière fixe, atmosphère,
LOD et streaming. Pas d’eau, végétation avancée, registre complet de matériaux,
construction, outils, inventaire, persistance, audio ou autre phase future.

## Échelle, géographie et déterminisme

Un voxel vaut environ1m. Joueur : largeur0,6m, hauteur1,8m, yeux1,62m ;
marche3,2m/s, course6m/s, saut7m/s, gravité20m/s². Simulation fixe120 Hz.
Positions, collisions et raycasts en double précision ; sommets/matrices GPU
flottants relatifs à une origine entière commune, multiple de16m. Le test à
un million de mètres est CPU, pas une qualification physique à cette distance.

Le générateur **v3** dépend des coordonnées globales et de la seed ; les
versions1 et2 restent explicitement reproductibles. V3 affine seulement les
sols exposés de v2 : hauteurs, cavernes, arbres et solides sont préservés.
L’identité du monde est `(version, seed)` ; aucune migration de sauvegarde ici.

Provinces kilométriques déformées, crêtes à730/230m, collines, plateaux adoucis,
vallées et incisions de canyons composent le relief. Domaine vertical0..1535m,
hauteurs bornées18..1180m. Les trois relevés de16641 colonnes sur des carrés de
16,384km de côté atteignent940..962m. Une altitude maximale n’est pas le
dénivelé d’un trajet. La montée historique réelle fait428m ; la descente
courante rejoint le bassin à68m depuis un départ à544m, soit476m.

Granite/calcaire/ardoise/basalte suivent provinces et strates de36m décalées,
avec socle basaltique profond. Sols selon pente, humidité et altitude ;
argile/humus exposés en plages de9–12m. Neige selon climat/altitude/pente,
glace statique. Chambres et conduits souterrains en3D ; arbres simples existants
conservés. Aucune bibliothèque procédurale externe.

| Seed v3 | Min/max du relevé(m) | Empreinte bootstrap | Apparition sûre |
|---|---:|---:|---|
|999|18/957|7499355091650377831|0,5;116,01;0,5|
|424242|18/962|5844892356974558757|−575,5;190,01;−831,5|
|20261229|18/940|8254874196294424936|1089,5;184,01;831,5|

[Cartes CPU](evidence/phase-06/geographic-surveys.svg),
[profil de route](evidence/phase-06/mountain-route-profile.svg).
Ce sont des figures de calcul, pas des captures du jeu.
L’ascension historique de428m :910,688s actives,1545,478m échantillonnés,
102centres, moyenne55,827/min35,20 FPS sur un ancien rendu. Seul ce segment
est qualifié, pas la suite interrompue. [Trace](evidence/phase-06/mountain-traverse-02-live.log),
[sommet](evidence/phase-06/mountain-traverse-02-summit.png).
Les contrôles de solides v2/v3 sont conservés ; ce résultat n’est pas présenté
comme une nouvelle ascension sur le SHA32 Hz.

## Textures, lumière et atmosphère

[54PNG RGBA originaux32×32](../../art/textures/natural/README.md),18bases de
faces ×3variantes, issus des mêmes pixels que ceux transférés au GPU.
`terrain_textures.cpp` est la source canonique ; empreinte
`17738599072251752477`,221184 octets. Herbe, terre, humus, argile, sable,
gravier, granite, calcaire, ardoise, basalte, neige, glace ; bois/feuilles
minimaux conservés. Faces herbe/neige/bois adaptées, grains et strates distincts,
variations stables, texels proches et mipmaps au loin. Aucun décodeur tiers.

Soleil fixe, ambiance0,43 +direction0,57, ombrage des faces, AO voxel légère,
ciel à gradient/soleil/voiles fixes, brouillard et perspective atmosphérique.
Pas de cycle jour/nuit ou météo. La glace est translucide et solide, statique.

## Streaming, LOD et ressources

Chunks CPU **16³,4096 octets**, aucun identifiantGPU dans le monde. Quatre
couches de surface et cinq autour du joueur, dédupliquées : distances1/2/3,
maximums81/225/441 chunks. En profondeur, rayon horizontal augmenté de2,
sept couches verticales :343/567/847 chunks. Hystérésis de couverture32/16m.
Les cellules non résidentes sont échantillonnées par le même générateur pour
préserver les collisions pendant le chargement. Halo18³ commun au meshing/AO ;
charger/évincer un voisin immuable ne provoque plus de remaillage identique.

Le paysage lointain vient du même relief :25racines de4096m, plafond4096 nœuds,
parents conservés tant que les quatre enfants ne sont pas prêts. Priorité de
famille proche, frustum et horizon conservateur256bins. Détail métrique jusqu’à
environ128m, puis grille32² et jupes de raccord. Masque3D des seuls chunksGPU
frais. Les transitions sont progressives en chargement mais restent des
changements de résolution, sans prétendre à un geomorph continu.
Projection9000m, brouillard3300→7600m ; aucune montagne photographique/décorative.

Au plus1chunk généré par itération Android,2meshes proches et1LOD construits/
transférés par image. Le lot proche s’arrête après4 ms après une première
opération : une opération unique peut dépasser4 ms, ce n’est pas une garantie
absolue de temps réel. Le volume souterrain ajoute occasionnellement deux
textures,903168 octets ; ne pas le confondre avec le plafond de trois meshes.
Sommets32 octets ; les couleurs/lumières filtrées rejoignent les textures
entre48 et112m. Origine entière commune et faces fines sur une grille1m
conforme corrigent les microfissures observées dans les falaises.

Cavernes : volumeCPU96³, pas4m, étendue384m, échantillonnant la même v3 ;
DDA GPU bornée289cellules, brume souterraine explicite96–152m. Le cache proche
reste exact pour collisions et détails. Un seul worker CPU est justifié par
les générations mesurées183 ms Linux/135 ms ARM : demande coalescée, annulation
par colonne, résultat immuable publié seulement avec la bonne révision.
Priorité réduite, aucun GL sur le worker ; pause/arrêt/join explicites.

Une copieRGBA8 détachée de la couverture proche rejette les pixels déjà
représentés avant la DDA, sans feedback du framebuffer. Elle coûte6,8MB à
1920×886 ; allocations/libérations et redimensionnement vérifiés. Les
ressources suivies sont des estimations de buffers/textures possédés, pas
l’ensemble de la mémoire interne du pilote.

## Cadence, cycle de vie et plateforme

Présentation visée **32 Hz**, physique120 Hz. Le candidat40 Hz a échoué
thermiquement ; le correctif change seulement le timer25→31,25 ms. La résolution
et le relief sont préservés. Une réduction de20% des présentations visées
n’est pas une mesure de réduction électrique.

La3D utilise un FBO RGBA8+D24S8, maximum1920×1080, réellement1920×886 sur
la surface3120×1440 du Pixel. Resolve interpolé puis HUD à résolution native.
Timer et worker suspendus sans focus/reprise/fenêtre/contexte valides.
Les ressourcesGL sont libérées avant EGL avec contexte valide, sinon leurs
noms sont abandonnés avec le contexte perdu. Une seule tentative de reprise
après perte de contexte ; pas de boucle active persistante sur erreur.

Pixel6Pro/API37/ARM64/pages4Kio : EGL1.5, ARM Mali-G78,
OpenGL ES3.2 `v1.r54p3-01eac0.8acd90adf601ed5e7c6df1066c9b17c1`,
GLSL ES3.20, GL_MAX_TEXTURE_SIZE16383, GL_MAX_VERTEX_ATTRIBS32.
Contexte demandé3.0 et shaders300es. Données réellement relevées dans
[Logcat courant](evidence/phase-06/pacing32-descent-01-live.log).

## Tests CPU et compilation

[Linux Debug](evidence/phase-06/volume-final-host.log),
[Release](evidence/phase-06/volume-final-release.log),
[ASan/UBSan/LSan](evidence/phase-06/volume-final-sanitizers.log),
[TSan](evidence/phase-06/volume-final-tsan.log) : PASS.
[Core ARM64](evidence/phase-06/android-final-core_tests.log),
[terrain ARM64](evidence/phase-06/android-final-terrain_tests.log) : PASS,
[empreintes Linux/ARM64 identiques](evidence/phase-06/cross-platform-final.json).

Tests : diversité, cavernes, spawn, ordre/éviction, limitesCPU/LOD/files,
coutures hauteurs/normales/couleurs, orientation, pixels originaux, précision à
1Mm, physique20/60/120 Hz, chutes/plafond, régressions maths/meshes/multitouch/
raycast, worker/annulation/publication obsolète/recouvrement identique.
Ces suites sont réutilisées sur comparaison exacte des sources inchangées,
pas sur une supposition : [preuve](evidence/phase-06/pacing32-core-regression-reuse.json).

JDK21, Gradle9.5.0, AGP9.3.1, SDK36/BuildTools36.0.0, NDKr27c27.2.12479018,
CMake3.28.3, Ninja1.11.1,Vix3.0.2 existants réutilisés. Matplotlib3.9.4/NumPy
servent aux figures hôte uniquement. Aucun NDK dupliqué ou sourceVix/GKVix modifiée.
[Gradle32 Hz](evidence/phase-06/pacing32-gradle.log),
[Vix/CMake](evidence/phase-06/pacing32-vix.log),
[artefact AArch64](evidence/phase-06/pacing32-vix-artifact.json),
[inspection APK](evidence/phase-06/apk-inspection.log) : PASS.
Bibliothèque native AArch64 seule, signaturedebug valide, C++20/minSdk21,
aucune permissionInternet. BuildAPI21/alignement16Kio ne signifie pas test
physique sur un appareilAPI21 ou à pages16Kio.

## Six parcours réels sur le même APK de mesure

Gestes MotionEvent dans l’InputQueue privée avecACK ; aucun fallback global.
Poses initiales de qualification vérifiées corps/support ; aucun trajet
n’est téléporté. Warmup, pauses, postwait et galerie stationnaire exclus.

| Cas | Seed | Secondes actives | Mètres échantillonnés | FPS moyen/min | Centres XZ |
|---|---:|---:|---:|---:|---:|
|[descent-01](evidence/phase-06/pacing32-descent-01-analysis.json)|999|772.587|1667.118|31.999/31.04|109|
|[424242-01](evidence/phase-06/pacing32-424242-01-analysis.json)|424242|250.069|531.916|32.000/31.94|21|
|[20261229-01](evidence/phase-06/pacing32-20261229-01-analysis.json)|20261229|250.029|959.224|32.000/31.85|57|
|[random-01](evidence/phase-06/pacing32-random-01-analysis.json)|10703795107636200819|250.059|1322.429|32.000/31.68|72|
|[random-02](evidence/phase-06/pacing32-random-02-analysis.json)|15540725818634039094|250.055|1340.953|32.000/31.73|90|
|[cavern-walk-01](evidence/phase-06/pacing32-cavern-walk-01-analysis.json)|999|150.032|381.990|32.000/31.89|27|

Sur les six parcours : **1922,831s actives,6203,630m échantillonnés,8790 corps contrôlés** contrev3,
avec tolérance1cm pour les logs arrondis au millimètre. Toutes les fenêtres
relevées sont>=30 FPS ; minimum global31,04. Budgets de résidence, files et
uploads PASS ; maximumGPU possédé273976904 octets, draw calls max échantillonné477.
Trois cyclesHome/reprise sur descente et caverne : processus conservé,
aucune image pendant suspension, ressources recréées. Aucun crash/ANR/
erreurEGL/GL observé dans ces scénarios. La régression et la remise du paquet avec diagnostic corrigé sont
également terminées ; les deux identités de paquet restent explicites.

[Courbes descente](evidence/phase-06/pacing32-descent-01-performance.svg),
[thermique](evidence/phase-06/pacing32-descent-01-thermal.svg),
[revue réelle des captures de parcours](evidence/phase-06/pacing32-route-visual-review.json).

![Plaine et chaînes sur la seed aléatoire10703795107636200819, capture réelle32 Hz](evidence/phase-06/pacing32-random-01-end.png)

Le parcours hors connexion ajoute45,080s actives et241,861m échantillonnés.
Campagne de mesure complète : **1967,911s actives,6445,491m,1932 fenêtres**,
moyenne31,99955FPS, minimum31,04, aucune fenêtre sous30.
PSS actif après préchauffage :288652..523980Kio (281,89..511,70Mio).
TempératuresHAL actuelles des parcours : peau42,566..44,917°C,
batterie40,5..42,4°C, G3D47..53°C ; étatsAndroid1/2.
Ce sont des plages observées, pas des garanties pour toute seed ou tout appareil.

Sur le successeur avec diagnostic corrigé : [régression de90,046s](evidence/phase-06/logfix-regression-01-analysis.json),
246,656m échantillonnés,17centres,412positions vérifiées, moyenne32,00/
minimum31,76FPS, aucun budget dépassé. Trois cyclesHome/reprise PASS, processus
conservé et aucune image suspendue observée. Ces mesures propres au nouveau
SHA restent séparées de la campagne longue du prédécesseur.

## Temps de présentation et conditions de baseline

SurfaceFlinger v4, `actualPresentTime` (deuxième colonne), poll0,25s,
instantanés bruts conservés et timestamps triés après récupération des fences.
Sur le parcours424242 :7873 intervalles/246,033s observées, moyenne31,2502 ms,
**P50=33,2576 ms /P95=41,5819 ms /P99=41,6533 ms**, maximum58,2658 ms.
246 secondes complètes : moyenne32,0041 présentations/s, minimum31.
814 snapshots tous recouvrants (minimum7timestamps communs), aucun trou de
collecte détecté.1000 intervalles dépassent33,333 ms : le débit soutenu ne
garantit pas chaque image sous ce seuil.
[Analyse](evidence/phase-06/pacing32-metrics-01-analysis.json).

Les durées utilisent l’horloge monotone du téléphone ; l’ancrage des fenêtres
utilise un décalage estimé2,0148s, bornes1,4995..2,5301s, marges de2s aux
frontières. Ce n’est pas une trace exhaustiveCPU/GPU de toute la campagne.
Les temps de génération/meshing/upload sont des maxima échantillonnés ;
l’upload est une soumissionCPU, pas un transfert matériel chronométré.
Quatre queriesGPU asynchrones non bloquantes, lots disjoints invalidés.
PSS/GLmtrack/EGLmtrack ne sont pas à additionner naïvement aux buffers possédés.

Protocole de référence pour les phases suivantes : Pixel/paramètres ci-dessus,
distance2, diagnostics1, préchauffage60s, parcours courbe250s sur424242,
présentation32 Hz/physique120 Hz, même résolution et collecteSF0,25s. Les
conditions thermiques et d’alimentation doivent être relevées à chaque reprise.

## Thermique, consommation et données manquantes

Reprise : deux relevés espacés60s, étatAndroid<=2 ET peauHAL<=43°C ; arrêt des
essais dès3. Les pauses ne comptent pas dans l’exploration. Après plus de dix
minutes Ovirix arrêté, le repos converge vers43°C/niveau2 : le premier seuil<=1
a été recalibré explicitement, sans changement de protections ou réglages.
Les températures proviennent de«Current temperatures from HAL», pas du cache.

B6/40 Hz a été arrêté au niveau3 après621,822s depuis lancement, peau44,96°C,
FPS encore40 : FAIL thermique, parcours incomplet conservé.
[Observations](evidence/phase-06/coverage-final-descent-01-observations.json).
La descente32 Hz complète reste au maximum observé2, peau42,566..44,917°C.
Aucune absence générale de chauffe ou confort subjectif n’est revendiquée.
StayAwake15 et luminositémode0/valeur20 préservés ; aucun réglage de fréquence,
sécurité ou protection thermique modifié.

20 observations batterie/1144,50s sous alimentation externe, cas et repos inclus :
SOC32→31%, batterie40,6..41,3°C, charge2/4observée, ACdéclaré vrai à chaque relevé.
Ce n’est pas une mesure de puissance propre au jeu ou d’autonomie débranchée.
[Synthèse](evidence/phase-06/pacing32-power-summary.json).
Une mesurePSS postterminaison est absente («No process found»,342,858s) ;
le plotter utilise une lacuneNaN, sans inventer zéro. Figures régénérées avec
succès ; aucune donnée active n’est remplacée.

## Galerie et comparaison visuelle

La galerie finale32 Hz est terminée : neuf scènes, vingt imagesADB réellement
ouvertes individuellement, tous les cadrages stabilisés>=30 FPS.
[Collecte](evidence/phase-06/pacing32-views-01.json),
[revue de chaque image](evidence/phase-06/pacing32-visual-review.json).
Deux relevés de refroidissement entre scènes, état thermique observé<=2.
Les panoramas stationnaires ne sont pas comptés dans les trente minutes actives.

| Scène | Vues | FPS minimum stabilisé | Maximum GPU échantillonné(ms) |
|---|---:|---:|---:|
|plain|2|31.99|13.829|
|cliff|2|32.00|24.054|
|summit|2|32.00|13.747|
|snow|2|31.99|12.612|
|ice|2|31.99|20.065|
|beach|2|31.99|9.278|
|canyon|2|31.98|10.469|
|cave|4|31.98|22.130|
|highland|2|31.99|20.649|

![Depuis la plaine, massif dominant réellement généré](evidence/phase-06/pacing32-views-01-plain-2.png)

![Sommet froid, neige sur les faces supérieures et vallées éloignées](evidence/phase-06/pacing32-views-01-snow-2.png)

![Galerie souterraine avec plafond et volume lointain](evidence/phase-06/pacing32-views-01-cave-3.png)

Les deux maquettes demandent une échelle métrique lisible, des textures32²
propres aux faces, des strates, de grands dénivelés et une séparation des plans.
Les captures montrent ces propriétés : arbres minimaux comme échelle, marches
proches, falaises, crêtes froides, bassins sableux secs, vallées et chaînes.
Les terrains sont réellement générés ; aucun décor photographique ne remplace
les montagnes. Les vues lointaines restent une approximationLOD avec changement
de résolution au raffinement, sans geomorph continu. Les parents restent
présents pendant le chargement ; leur silhouette peut évoluer ensuite.
L'appréciation artistique personnelle, le confort et le plaisir d'exploration
restent NOT TESTED par le propriétaire. Ce contrôle technique ne les remplace pas.

La galerie historiqueB6 et ses vingt vues>=39,93 FPS est conservée comme
preuve d'un candidat antérieur, sans mélange des SHA dans la qualification finale.

## Défauts corrigés et preuves historiques

- Contact vertical : le rollback laissait le joueur déclaré au sol au-dessus
  du support. Résolution sur le plan franchi ; chutes/plafond/coordonnées négatives PASS.
- Surdessin/coûtGPU : ordre proche/lointain, budgets, FBO borné puis cadence
  introduits après mesures. La géographie n’est pas réduite.
- Neige : mélange de couleur seul insuffisant, ajout de la lumière du même
  heightfield pour réduire la frontière de contrasteLOD.
- Microfissures canyon : sondes rencontrant du calcaire solide à46–73m ; origine
  entière commune puis faces sur grille métrique conforme.
  [Sondes](evidence/phase-06/canyon-blue-pixel-cpu-probe.log),
  [contrôle d’image](evidence/phase-06/volume-final-canyon-pixel-check.json).
- Caverne : faux rideau extérieur au-delà du cache proche, corrigé par volume3D.
  Stencil seul :40–53msGPU/19–24 FPS sur d516dd57, FAIL. Copie détachée de
  couverture proche avantDDA, puis cadragesB6 réussis. Les quatre vues32 Hz réussissent ensuite à>=31,98FPS.
- Motifs sombres de la falaise424242 contrôlés : neuf rayons rencontrent de
  l’ardoise, un du calcaire, RGBsombres distincts du ciel clair ; aucun nouveau
  trou de ciel identifié sur ces points. [Sondes](evidence/phase-06/pacing32-cliff-dark-pixel-probe.log).
- CollecteurSF v1/v2 : timestamps perdus entre snapshots, écarts non attribuables
  au jeu sans preuve ; version4 et analyse des recouvrements corrigent la collecte.
- Des superviseurs hôte ont reçu SIGTERM143 après environ dix minutes, cause
  non établie. Les jobs détachés conservent statut/deadline/SHA et ne contrôlent
  que les groupes qu’ils créent. Aucun processusVix contrôlé.

L’ancienne campagne dd2979 (1763,188s actives sur cinq seeds) reste historique :
les défauts visuels ont été détectés ensuite. Ses mesures ne remplacent pas le
candidat32 Hz. Les données rejetées sont conservées sans PASS rétroactif.

## Commandes reproductibles

Vix autre session prioritaire. Précontrôle avant chaque charge ;1job dans les
recettes ci-dessous, au plus2si les ressources le permettent. Tâches lourdes
séquentielles,nice10/ionice2:7. Reporter sous4Gio disponibles ou pression/
pagination soutenue. Aucun nouveau NDK ou dépendance téléchargé.

```sh
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
export ANDROID_NDK_HOME="$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c"
export ADB="$HOME/Android/Sdk/platform-tools/adb"
export OVIRIX_SERIAL=21251FDEE003KB
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
python3 scripts/check_resources.py && \
  nice -n 10 ionice -c 2 -n 7 cmake --build build/host --parallel 1
python3 scripts/check_resources.py && \
  nice -n 10 ionice -c 2 -n 7 ctest --test-dir build/host -j1 -V --output-on-failure
python3 scripts/check_resources.py && \
  CMAKE_BUILD_PARALLEL_LEVEL=1 nice -n 10 ionice -c 2 -n 7 \
  ./gradlew --offline --no-daemon --console=plain --max-workers=1 :app:assembleDebug :input-tests:assembleDebug
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" --ndk "$ANDROID_NDK_HOME" --phase 6
"$ADB" -s "$OVIRIX_SERIAL" install -r app/build/outputs/apk/debug/app-debug.apk
```

```sh
cmake -S . -B build/ndk-tests -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_static \
  -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON -DOVIRIX_BUILD_DEVICE_TESTS=ON
python3 scripts/check_resources.py && \
  nice -n 10 ionice -c 2 -n 7 cmake --build build/ndk-tests --parallel 1
# Hors de toute campagne ADB active ; le helper ne retire que ses exécutables Ovirix.
python3 scripts/wait_device_cooldown.py --adb "$ADB" --serial "$OVIRIX_SERIAL" --label avant-cpu-unique
python3 scripts/check_resources.py && \
  nice -n 10 ionice -c 2 -n 7 python3 scripts/qualify_terrain_cpu_device.py \
  --adb "$ADB" --serial "$OVIRIX_SERIAL" --host-log volume-final-host.log
```

Vix orchestre CMake officiel NDK, jamais son moteur natif Android non qualifié.

```sh
python3 scripts/check_resources.py && \
CCACHE_DIR="$PWD/build/ccache" CCACHE_TEMPDIR="$PWD/build/ccache-tmp" \
  nice -n 10 ionice -c 2 -n 7 vix build --verbose -j 1 \
  "-m=-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -m=-DANDROID_ABI=arm64-v8a -m=-DANDROID_PLATFORM=android-21 \
  -m=-DANDROID_STL=c++_static -m=-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON
```

```sh
python3 scripts/wait_device_cooldown.py --adb "$ADB" --serial "$OVIRIX_SERIAL" --label avant-trajet-unique
python3 scripts/phase06_job.py --detach --label trajet-unique --timeout 2200 -- \
  python3 scripts/qualify_terrain_walk.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --label trajet-unique --seed 999 --route docs/reports/evidence/phase-06/descent-beach-999.csv \
  --position=1504.5,544.01,-95.5 --look=-1.8,-0.12 --seconds 1800 --warmup 60 --postwait 90 --lifecycle
# Attendre completed/code0 avant analyse ou nouveau contrôle ADB.
python3 scripts/analyze_terrain_walk.py trajet-unique --require-30-fps
python3 scripts/plot_terrain_walk.py trajet-unique
```

Chaque label doit être neuf. Autres parcours :424242,20261229,deux `--seed random`
sans route,250s ; caverne999 à2240,5/356,01/−639,5,150s. Les commandes exactes
sont conservées dans les `*-job.json`. La galerie s’exécute avec
`capture_terrain_scenes.py --cool-between-scenes` ; remise via
`qualify_terrain_final.py`, rejoué sur chaque paquet de remise.
Un nouveau lancement exige Ovirix ou le lanceur au repos ; aucune fenêtre
personnelle étrangère n’est remplacée par un test. Les gestes restent privés.

## Baseline conservée et reproduction du correctif de diagnostic

| Qualification | Conditions | FPS moyen/min | PSS actif observé |
|---|---|---:|---:|
| Phase5 historique | monde96m, rendu historique et autre parcours300s |56,09/45,40|121,04..126,77Mio|
| Phase6, campagne de mesure | monde1536m/LOD9km,3D1920×886,32Hz,6parcours+offline |31,99955/31,04|281,89..511,70Mio|
| Phase6, nouveau paquet corrigé | régression424242,90,046s,3reprises |32,00/31,76|voir relevés bruts propres au cas|

Ces scènes/cadences/résolutions diffèrent ; aucune amélioration ou régression
causale n'est calculée entre5 et6. Pour7–10, réutiliser la recette424242/250s,
32Hz/distance2/résolution identique et les conditions thermiques documentées.
[Build final](evidence/phase-06/logfix-gradle.log),
[packaging frais](evidence/phase-06/logfix-repackage.log),
[Vix final](evidence/phase-06/logfix-vix.log),
[ELF Vix](evidence/phase-06/logfix-vix-artifact.json).
Le packaging incrémental conservait de l'espace libre ; la recréation des seules
sorties de packaging ramène593378 à320744octets, bibliothèque native identique.
[Preuve](evidence/phase-06/logfix-packaging-size.json).

Reproduire le résumé de la campagne mesurée depuis son archive :

```sh
python3 scripts/summarize_terrain_qualification.py --cpu-prefix volume-final \
  --apk build/artifacts/ovirix-phase06-pacing32-candidate.apk \
  --candidate pacing32-candidate.json --gallery pacing32-views-01 \
  --review pacing32-visual-review.json --presentation pacing32-metrics-01 \
  --handoff pacing32-handoff-01 \
  --walk-label pacing32-descent-01 --walk-label pacing32-424242-01 \
  --walk-label pacing32-20261229-01 --walk-label pacing32-random-01 \
  --walk-label pacing32-random-02 --walk-label pacing32-cavern-walk-01
```

La comparaison du correctif se reproduit avec les deux objets compilés par
les commandes complètes dans `logfix-object-commands.json` : mêmes flags et
compilateur, sources avant/après. La source avant est reconstructible depuis
la source courante par le remplacement inverse exact32Hz→40Hz de ce seul
message, puis son empreinte est vérifiée contre le manifest de mesure.

```sh
python3 scripts/verify_diagnostic_successor.py \
  --before-apk build/artifacts/ovirix-phase06-pacing32-candidate.apk \
  --after-apk app/build/outputs/apk/debug/app-debug.apk \
  --before-source build/phase06-renderer-before-logfix.cpp \
  --manifest docs/reports/evidence/phase-06/pacing32-source-manifest.json \
  --before-object build/logfix-renderer-before.o \
  --after-object build/logfix-renderer-after.o \
  --output build/logfix-comparison-reproduced.json
```

## Fichiers et limites

Géographie : `natural_terrain.cpp`, `world_generator.*` ; données/streaming/
précision/contacts : `voxel_world.*`, `world_stream.*`, `math.hpp`, `player.cpp` ;
meshes/LOD/AO : `terrain_lod.*`, `terrain_visibility.hpp`, `chunk_mesh.*` ;
volume/worker : `terrain_volume.*` ; pixels : `terrain_textures.*`,art/ ;
GL/FBO/cycle de vie : `voxel_renderer.*`, `egl_graphics.*`, `native_activity.cpp`.
Tests dans tests/, outilsCPU dans tools/, instrumentation séparée input-tests/,
collecte/analyse/export dans scripts/. Aucune bibliothèque de jeu tierce ajoutée.

Un seul appareil physique qualifié, domaines et LOD bornés décrits ci-dessus.
Pas de sauvegarde durable : la session dépend de la survie du processus,
persistance prévue phase15. Perte involontaire du contexteGPU non reproduite.

## Remise et essai manuel

Sur le paquet de mesure, avion activé et confirmé avant lancement natif,
45s de vrais déplacements, puis état initial0 restauré. Destruction normale :
libérationGL, pause et destruction natives confirmées. APK de test retiré,
lancement normal avec diagnostics0 et seed aléatoire**260325315116967185**.
StayAwake15 et luminositémode0/valeur20 inchangés ; aucun crash/ANR/erreurGL.
[Preuve](evidence/phase-06/pacing32-handoff-01.json).
La première capture, recouverte d'une notification personnelle, est conservée
uniquement dans le stockage local ignoré et exclue de la publication. Une
nouvelle captureADB sans retouche a été prise après sa disparition naturelle,
sans interaction avec la notification ni changement de réglages.
[Capture propre](evidence/phase-06/pacing32-handoff-01-ready-clean.png).
Sur le paquet corrigé, [remise finale PASS](evidence/phase-06/logfix-handoff-01.json) :
45s de vrais inputs hors connexion, avion initial restauré, destruction normale,
APK de test retiré, lancement sans diagnostic et identité installée vérifiée.
Seed normale aléatoire**107238363176937397** ; préférences15/0/20
préservées, états thermiques observés[1], aucun crash/ANR/erreurGL.
[Capture réellement examinée](evidence/phase-06/logfix-handoff-01-ready.png).
L'APK320744octets est laissé installé. La mission continue ensuite vers7–10,
chaque étape publiée séparément ; aucun démarrage de11 autorisé.

Joystick gauche ; glisser à droite pour regarder ; flèche pour sauter ; double
chevron maintenu pour courir, plusieurs doigts simultanés. Évaluer l'échelle
et l'approche des montagnes, les textures, raccords en déplacement, panorama,
ascension, confort tactile et thermique, plaisir d'exploration. Les gestesADB
et captures techniques ne remplacent pas l'essai personnel du propriétaire.
