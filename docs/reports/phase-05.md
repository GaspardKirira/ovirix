# Phase 5 — Procedural World Foundation

29 décembre 2026. **Statut : VALIDATED techniquement sur Pixel 6 Pro API 37.**
Reprise du travail existant ; les phases 0–4 n'ont pas été recommencées.
La directive courante impose l'arrêt après la phase 5 pour l'exploration
manuelle du propriétaire. La phase 6 n'est pas commencée.

![Monde procédural sur le Pixel](evidence/phase-05/procedural-world.png)

## Implémentation et organisation

| Fichiers créés | Rôle |
| --- | --- |
| `app/src/main/cpp/world_generator.hpp/.cpp` | Générateur versionné, seed, échantillonnage global, spawn |
| `app/src/main/cpp/world_stream.hpp/.cpp` | Résidence bornée, file progressive, éviction |
| `scripts/verify_phase5.py` | Qualification réelle, collecte continue, mémoire, reprises, hors ligne |
| `input-tests/build.gradle`, `input-tests/src/main/AndroidManifest.xml` | APK de test distinct, sans dépendance tierce |
| `input-tests/src/main/java/org/ovirix/test/NativeInputInstrumentation.java` | MotionEvent dans la seule file native d'Ovirix |
| `app/src/debug/AndroidManifest.xml` | Métadonnée debug nécessaire à l'instrumentation |

Modifications depuis le snapshot de phase 4 : `CMakeLists.txt`, `math.hpp`,
`voxel_world.hpp/.cpp`, `chunk_mesh.cpp`, `voxel_renderer.hpp/.cpp`,
`egl_graphics.hpp/.cpp`, `native_activity.cpp`, `touch_hud.hpp/.cpp`,
`tests/core_tests.cpp`, `tests/android/TouchDriver.java`,
`scripts/device_support.py`, `settings.gradle`, `.gitignore` et documentation.
Le monde CPU, les entrées, la simulation et les objets GPU restent séparés.
Aucun moteur, framework, bibliothèque procédurale ou système de tâches ajouté.

### Générateur version 1

Seed uint64 connue ou choisie aléatoirement à la création du processus.
Bruit interpolé écrit localement ; champs calculés depuis les coordonnées
mondiales entières, indépendamment des chunks déjà chargés. Calcul en doubles
avec `-ffp-contract=off`. Identité d'un bloc : coordonnées mondiales et ID
explicite ; ajout de `leaves=5` sans renuméroter les matériaux précédents.
Les empreintes de diagnostic des voxels ne sont pas cryptographiques.

Plaines, collines et montagnes initiales, couche d'herbe, trois couches de
terre puis pierre ; cavités souterraines et arbres déterministes avec prise
en compte des racines voisines aux frontières. Limite verticale initiale
**0..95 m** ; hauteurs du générateur bornées à 9..82 m. Échantillonnage CPU
qualifié : **22..80 m**, 9 blocs de tronc et 194 de feuilles dans la région de
test, 372 échantillons de cavité dans le balayage souterrain.

Spawn cherché dans une zone bornée : sol valide, pente voisine raisonnable,
trois blocs dégagés. Les chunks absents restent solides pour la collision,
ce qui évite une chute dans des données non chargées. Les paysages enrichis,
l'eau, les constructions et la persistance n'appartiennent pas à cette phase.

### Chargement et rendu

Chunks 16³, 4096 octets de voxels chacun. Distance horizontale configurable
1..3, avec six chunks verticaux par colonne : limites **54 / 150 / 294 chunks**,
soit **216 / 600 / 1176 Kio** de voxels bruts, hors meshes et métadonnées.
Bootstrap de 54 chunks autour du spawn, puis au plus **une génération par tick**.
Une seule file bornée, réordonnée près du joueur lorsque son chunk change ;
les chunks éloignés et leurs révisions sont retirés. Toute frontière affectée
invalide les meshes voisins. Pas de monde entier préalloué.

Au plus **deux meshes construits/transférés par image**, ressources GPU par
chunk et révision, suppression des meshes évincés, frustum culling AABB.
Les meshes proches sont prioritaires. Toutes les opérations GL restent sur
le looper possédant EGL. Timer de rendu demandé à 60 Hz, physique fixe 120 Hz.
Les FPS mesurés ne sont pas déduits de cette consigne de timer.

Pause/perte de focus : arrêt du timer, annulation des doigts et remise à zéro
de l'horloge. À la pause, libération EGL/GL ; au retour, reconstruction
progressive des meshes depuis les mêmes données CPU. Correction conservée
de la propagation d'une perte de contexte du HUD vers le nettoyage : aucun
objet GL n'est détruit à travers un contexte déjà perdu. Une perte GPU
involontaire n'a toutefois pas été reproduite physiquement.

## Preuves acquises et régressions

[Tests CPU](evidence/phase-05/host-tests.log) et
[ASan/UBSan/LeakSanitizer](evidence/phase-05/sanitizers.log) réussis.
Les tests de mathématiques, orientation et coutures des meshes, collisions,
saut, diagonales, raycast et annulation multitouch des phases 3–4 restent verts.
Nouveaux tests : ordre de génération inversé, seeds distinctes, coordonnées
négatives, échantillonnage aux frontières, arbres/cavités, spawn dégagé,
frustum et streaming. Les trois distances 1/2/3 sont remplies, évincées,
régénérées et comparées au générateur ; résidence bornée et au plus une
génération par mise à jour vérifiées à chaque étape.

Empreinte bootstrap seed 424242, 54 chunks : **1042162865458043970**,
identique sur Linux et le Pixel. Autre région CPU : **1843128652888474448**.
Les tests physiques de même seed, seed 999 distincte et seed aléatoire ont
réussi avant cette reprise ; leurs
[journaux conservés](evidence/phase-05/attempts/before-exclusive-qualification/device-tests.log)
ne sont pas remplacés par une nouvelle supposition. Le passage courant
recontrôle l'empreinte bootstrap connue sur le dernier APK.

### Méthode des interactions automatiques

L'APK de test séparé lance la vraie NativeActivity et lui transmet des
`MotionEvent` avec joystick, regard, course et sauts simultanés. Le chemin est
`NativeActivity.InputQueue → AInputQueue → TouchControls → simulation` ;
chaque événement doit être acquitté et traité par le code natif. L'activité
doit garder le focus. Les IDs de doigts libérés sont réutilisés dans 0..31.
Le dernier trajet tourne régulièrement et replace le doigt du regard dans
l'écran, pour éviter de maintenir la course contre un même obstacle.

Il s'agit d'une **injection locale à la file de l'application**, sans
InputManager global. Elle ne qualifie pas les gestes physiques des doigts,
les gestes système Android ou le confort subjectif. Le chemin InputManager
avec UID imposé a été rejeté sur cet appareil ; aucun repli vers une injection
globale n'a été adopté. La présence de la méthode ciblée, observée dans le
[test de capacité](evidence/phase-05/targeted-injection-capabilities.log),
ne prouvait pas qu'un geste serait accepté.

Android refuse d'instrumenter un paquet `hasCode=false`. L'overlay **debug**
active donc uniquement les DEX générés par Gradle ; le jeu n'a aucune source
Java et son entrée reste `ANativeActivity_onCreate` C++20. L'accès à la file
privée utilise `am instrument --no-hidden-api-checks`, limité au processus
de test ; aucune politique globale du téléphone n'est changée. L'APK de test
est retiré avant de laisser le jeu au propriétaire. Sa fin termine son
processus cible ; le contrôle final utilise un lancement normal distinct.

## Qualification finale sur le Pixel — VALIDATED techniquement

Le script complet a réussi : [transcription ADB](evidence/phase-05/device-tests.log),
[pilote multitouch](evidence/phase-05/touch-exploration.log),
[profil continu](evidence/phase-05/profile-live.log),
[mesures structurées](evidence/phase-05/performance.json).
Seed **424242**, générateur **1**, distance **2**, surface **3120×1440**,
PID instrumenté **11794**. Parcours du 29 décembre 2026,
**16:25:02.052 → 16:30:02.091** (horodatage du téléphone), soit environ 300 s.
Course, rotation et sauts simultanés, trajet courbe avec repositionnement du
doigt de regard ; ce trajet n'est pas une mesure de confort manuel.

GPU relevé directement : **ARM Mali-G78**, EGL **1.5 Android META-EGL**,
OpenGL ES **3.2** obtenu pour une demande ES 3.0, GLSL pilote **3.20**
(shaders du jeu en **3.00**). `GL_MAX_TEXTURE_SIZE=16383`,
`GL_MAX_VERTEX_ATTRIBS=32`. Version du pilote :
`v1.r54p3-01eac0.8acd90adf601ed5e7c6df1066c9b17c1`.
Ces valeurs figurent dans le [Logcat natif](evidence/phase-05/native-logcat.log).

| Mesure réelle | Résultat |
| --- | --- |
| Fenêtres FPS publiées pendant le trajet | 297, d'environ une seconde |
| FPS moyenne / médiane | 56.09 / 58.06 |
| FPS minimum / percentile 5 / maximum | 45.40 / 48.92 / 60.95 |
| Objectif initial ≥30 FPS par fenêtre | atteint dans les 297 fenêtres mesurées |
| Distance horizontale cumulée échantillonnée | 1640.71 m |
| Centres XZ de chunk distincts | 96, coordonnées positives et négatives |
| Générations cumulées / déchargements observés | 4061 / 3911 (incluent les régénérations) |
| Maximum chunks CPU / GPU | 150 / 150, limite configurée 150 |
| Chunks dessinés parmi le cache | 12..35 par fenêtre échantillonnée |
| PSS pendant le test, 19 relevés | 123940..129813 Kio, soit 121.04..126.77 Mio |
| Dernier PSS de parcours | 127813 Kio (124.82 Mio) |
| Génération / meshing / transfert, maximum échantillonné | 5.533 / 32.803 / 0.114 ms |
| Plus grand intervalle de tick / plus grand p95 local | 83.857 / 41.082 ms |

FPS = images présentées avec succès via EGL divisées par le temps écoulé,
mesuré dans le code natif. La moyenne du tableau est celle des fenêtres publiées.
Les pointes à environ 84 ms montrent que chaque image n'est pas garantie sous
33,3 ms, malgré l'objectif de débit soutenu atteint sur ce parcours. Les temps
CPU de génération/meshing/transfert sont la dernière opération connue relevée
chaque seconde : leurs maxima **échantillonnés** ne sont pas les maxima de toutes
les opérations. L'intervalle de tick inclut l'attente et le travail précédent ;
il ne mesure pas un temps GPU isolé. Aucun lissage ni exclusion des mauvaises
fenêtres. Pas d'optimisation complexe ajoutée à partir d'un FPS supposé.

Le PSS monte pendant l'échauffement puis fluctue ; par exemple 129813 Kio à
165,7 s, 127833 à 182,24 s, 129729 à 248,28 s, 127813 à 297,82 s. Ces relevés
n'établissent pas une fuite croissant sans borne sur le scénario testé. Ils
incluent le processus instrumenté et ne constituent pas une mesure complète
de la VRAM. Le lancement normal au spawn, après retrait du test, relève
**121081 Kio de PSS** ; scène et instrumentation différentes, pas une comparaison
contrôlée de performances. [Mémoire normale](evidence/phase-05/standalone-memory.log).

### Cycle de vie, hors ligne et rendu

Trois cycles Home/reprise après le trajet : même PID **11794**, aucune nouvelle
présentation pendant les pauses, EGL recréé en générations **2, 3 et 4**.
Libération des meshes et du contexte enregistrée à chaque pause. Position
**(133.531, 29.000, 106.526)** et yaw **−2.561** conservés après les reprises,
entrées relâchées à zéro. Les meshes sont reconstruits progressivement au retour.

Démarrage froid et parcours automatique de **15 s en mode avion** réussis :
[journal hors ligne](evidence/phase-05/airplane-exploration.log). État initial **0**,
activation **1**, restauration **0** confirmée dans les commandes et dans le
[fichier de restauration](evidence/phase-05/pending-device-restoration.json).
Aucune permission réseau dans l'APK. Aucun crash natif/Java, ANR ou erreur
EGL/GL observé dans les journaux et l'historique des sorties de l'application
pour les scénarios exécutés ; les fins imposées par l'instrumentation sont
identifiées comme telles.

Captures ADB originales, inspectées :

- [Monde au départ](evidence/phase-05/procedural-world.png),
  [fin du parcours](evidence/phase-05/exploration-final.png).
- [Reprise du monde parcouru](evidence/phase-05/world-after-resume.png) : capture
  durant la rotation système Home/paysage, matrice PNG 1440×3120, conservée
  sans retouche. Ce n'est pas la preuve d'un affichage paysage stabilisé.
- [Jeu normal prêt à explorer](evidence/phase-05/ready-to-explore.png) : 3120×1440,
  capturé après une reprise normale supplémentaire. Le collecteur vérifie
  désormais les dimensions paysage et réessaie au plus trois fois pendant
  une transition d'orientation.
- [Diagnostics désactivés](evidence/phase-05/diagnostics-disabled.png) : contrôles
  et viseur conservés, panneau FPS absent ; aucun message Perf dans ce processus.

L'APK de test **com.gaspardkirira.ovirix.inputtests a été désinstallé**.
Le jeu tourne normalement, sans instrumentation, PID **14784** lors du contrôle
final ; une reprise supplémentaire conserve ce PID. L'empreinte installée égale
celle de l'APK construit. [Contrôle final indépendant](evidence/phase-05/final-standalone-check.log),
[Logcat normal](evidence/phase-05/standalone-native-logcat.log),
[historique des sorties](evidence/phase-05/standalone-exit-info.log).

### Remise au propriétaire après interruption de session

À **17:55**, contrôle complémentaire de remise : nouvelle session normale,
PID **32247**, seed aléatoire **569098877928066776**, générateur 1, distance 2.
L'ancienne session PID 14784 avait été fermée à **16:55:10.156** avec raison
Android **USER REQUESTED / REMOVE TASK**, sans crash ni ANR. Ce renouvellement
ne remplace pas les mesures du parcours connu de cinq minutes. Aucun scénario
long n'est prétendu pour cette nouvelle seed. APK inchangé, test désinstallé,
mode avion toujours 0 et rendu actif au premier plan confirmés.
[Contrôle de remise](evidence/phase-05/handoff-check.log),
[état final](evidence/phase-05/handoff.json),
[capture de la session remise](evidence/phase-05/handoff-ready.png).

### APK qualifié

**324229 octets**, version 0.1.0 / code 1, application **Ovirix**,
`com.gaspardkirira.ovirix`, entrée NativeActivity visible dans le lanceur.
Une seule bibliothèque native : `lib/arm64-v8a/libovirix.so`, ELF64 AArch64,
C++20/API21 dans les commandes NDK. Aucun x86-64, Vix natif ou Kotlin runtime.
Signature Android Debug et alignement contrôlés dans
[apk-inspection.log](evidence/phase-05/apk-inspection.log).

```text
app/build/outputs/apk/debug/app-debug.apk
build/artifacts/ovirix-phase05-debug.apk
SHA-256 61db0d669d33fc8855ee8b46245dc8690893f24f25256989755387a473f9d977
```

Snapshot local : `build/artifacts/phase05-sources.tar.gz`. L'APK couvre les
phases 0–5 ; il n'est pas présenté comme la version 0.1.0 complète.

## Incidents rencontrés et corrections

- Ancienne perte USB pendant le test en mode avion : cause physique non
  établie. Reconnexion effectuée et état initial restauré. Les tentatives
  [interrompues](evidence/phase-05/attempts/adb-disconnected/device-tests.log)
  et l'[ancien rapport](evidence/phase-05/attempts/report-before-final-qualification.md)
  restent conservés. Tout nouveau scénario relève puis restaure l'état courant.
- L'ancien pilote shell a produit `Touch injection rejected`, puis RuntimeInit
  a terminé ce pilote. Ce signal ne démontrait ni OOM ni crash d'Ovirix.
  Le nouveau pilote utilise exclusivement la file propre à l'activité.
- Premier parcours de 180 s : 994,75 m échantillonnés, 72 centres de chunks,
  moyenne 56,26 FPS, minimum 46,26. Le contrôle de reprise a ensuite comparé
  des nombres de messages dans un tampon Logcat circulaire : faux échec.
  Il compare désormais le dernier message frais du PID. Collecte continue
  conservée pour ne pas perdre le profil lors de la rotation du tampon.
- Deuxième parcours de 180 s : 436,73 m, 31 centres, moyenne 58,40 FPS,
  minimum 47,99. Trois reprises et mode avion réussis, mais trajet resté
  longtemps contre un obstacle. Correction du trajet de test, sans modifier
  les collisions du jeu. Une capture finale ADB a renvoyé 255 ; cause non
  déterminée, nouvel essai réussi avec le même processus vivant. Le collecteur
  conserve désormais stderr et accepte au plus trois tentatives de capture.
- Premier LeakSanitizer sous bac à sable : ptrace incompatible. Nouvelle
  exécution hors de ce bac réussie ; aucun défaut détecté dans les cas CPU testés.

Les deux parcours précédents sont des observations techniques partielles,
pas des exécutions intégralement réussies du script. Résumé et sources :
[previous-trials.json](evidence/phase-05/previous-trials.json).

## Commandes reproductibles

Outils réutilisés : JDK 21, Gradle 9.5.0, AGP 9.3.1, SDK 36, Build Tools 36.0.0,
NDK r27c 27.2.12479018, CMake 3.28.3, Ninja 1.11.1. NDK existant uniquement lu,
aucune duplication ni modification de Vix/GKVix. Parcours Vix 3.0.2 + CMake
[conservé](evidence/phase-05/vix-cmake.log). Aucune dépendance téléchargée
pour cette reprise. Device : Pixel 6 Pro raven, série 21251FDEE003KB, API 37.

```sh
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host
ctest --test-dir build/host -V --output-on-failure
cmake -S . -B build/host-sanitized -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host-sanitized
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/host-sanitized -V --output-on-failure
./gradlew --offline --no-daemon --console=plain :app:assembleDebug :input-tests:assembleDebug
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 5
export ADB="$HOME/Android/Sdk/platform-tools/adb"
export OVIRIX_SERIAL=21251FDEE003KB
python3 scripts/verify_phase5.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --seconds 300 --resume-qualification
# Omettre --resume-qualification pour rejouer également les seeds déjà acquises.
"$ADB" -s "$OVIRIX_SERIAL" uninstall com.gaspardkirira.ovirix.inputtests
"$ADB" -s "$OVIRIX_SERIAL" install -r build/artifacts/ovirix-phase05-debug.apk
"$ADB" -s "$OVIRIX_SERIAL" shell am start -W \
  --es ovirix.seed 424242 --es ovirix.distance 2 --es ovirix.diagnostics 0 \
  -n com.gaspardkirira.ovirix/android.app.NativeActivity
```

La qualification change temporairement le mode avion puis restaure son état
initial. En cas de perte physique du câble, le script documente une restauration
à effectuer ; ne pas substituer un résultat supposé à la reconnexion nécessaire.

## Limites et validation personnelle

VALIDATED signifie qualification technique dans les scénarios documentés.
Le propriétaire doit encore évaluer personnellement la lisibilité, le confort
multitouch, la liberté des déplacements et le plaisir d'explorer. Marcher avec
le joystick gauche, regarder en glissant à droite, maintenir les chevrons pour
courir, utiliser la flèche pour sauter ; combiner plusieurs doigts. Contourner
les parois trop hautes. Passer brièvement par Home puis revenir pour vérifier
son propre ressenti de reprise. Les captures n'attestent pas cette appréciation.

Pas de sauvegarde complète à cette phase : Home/reprise garde le monde et le
joueur en mémoire, mais la mort du processus recrée un monde et la position
initiale. Une seed connue reproduit le terrain, pas une progression sauvegardée.
Le lancement sans seed explicite choisit une seed au démarrage natif ; ramener
une activité existante au premier plan conserve sa session courante.

Les distances 1 et 3 sont qualifiées par tests CPU ; le benchmark réel porte
sur la distance 2. Pas de garantie pour une exploration illimitée, toutes les
seeds, des coordonnées extrêmement grandes, API 21 ou des pages de 16 Kio.
La perte GPU involontaire reste NOT TESTED ; les recréations contrôlées EGL
sont distinctes. Aucun long essai thermique de plusieurs heures n'est prétendu.
Les frontières des données et les faces partagées sont testées ; l'absence de
tout trou transitoire lors d'un transfert progressif n'est pas démontrée pour
toutes les directions. Aucune validation subjective ni validation de phase 6
n'est déduite de ces preuves. Aucun commit ni push.
