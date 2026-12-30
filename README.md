# Ovirix 0.1.0

Jeu sandbox voxel Android en C++20, entièrement offline, développé sans moteur
ou framework de jeu tiers. La version 0.1.0 complète est en cours de réalisation.

La [checklist officielle](docs/OVIRIX-0.1.0-GLOBAL-CHECKLIST.md) est la source de
vérité. Le [point de reprise](docs/DEVELOPMENT-STATE.md) indique le travail en
cours, les preuves et le prochain scénario à exécuter.

## État actuel

- Phases 0–4 : VALIDATED techniquement, avec rapports et tests indépendants.
- Phase 5 : VALIDATED techniquement sur le Pixel. Parcours de cinq minutes :
  1640,71 m, 56,09 FPS moyens, minimum 45,40 FPS par fenêtre ; résidence CPU/GPU
  au plus 150/150 chunks et PSS mesuré 121,04..126,77 Mio. Trois reprises,
  mode avion et lancement normal sans instrumentation réussis, aucun crash/ANR observé.
- Phase6 : PASS technique. Grands reliefs, textures originales32², ciel,
  atmosphère, LOD et cavernes qualifiés. Campagne de mesure32Hz :1967,911s
  actives sur cinq seeds, minimum31,04FPS ; vingt vues examinées. APK final
  corrigé320744octets, régression90s/3reprises/offline/remise PASS ; comparaison
  explicite du correctif de diagnostic avec le paquet mesuré. Voir le
  [rapport6](docs/reports/phase-06.md) pour la provenance des deuxSHA.
- Phases 7–18 : TODO. Aucun achèvement de la 0.1.0 n'est déclaré.
- L'ergonomie et l'appréciation du jeu restent à valider par le propriétaire.

L'APK historique de phase 5 est archivé sous `build/artifacts/ovirix-phase05-debug.apk`
(324229 octets), avec son code publié dans `25b9ea9`. La mission courante
porte sur les phases 6 à 10, dans l'ordre, avec qualification, commit et push
indépendants après chaque phase. L'arrêt est fixé après la phase 10 ; la phase 11
reste exclue. Voir le [rapport de phase 5](docs/reports/phase-05.md) et le
[suivi de restauration](docs/reports/evidence/phase-05/pending-device-restoration.json).

Le code courant affiche un monde procédural et des commandes tactiles. Il ne
comprend pas encore les phases d'eau, construction, outils, trésors, inventaire,
persistance, menus complets ou audio.

## Outils réutilisés

Linux x86-64, JDK 21, Gradle Wrapper 9.5.0, AGP 9.3.1, plateforme SDK 36,
Build Tools 36.0.0, NDK r27c 27.2.12479018, CMake 3.28.3, Ninja 1.11.1.
Vix 3.0.2 peut orchestrer le parcours CMake ; son moteur natif Android n'est
pas utilisé. Aucun NDK n'a été dupliqué et aucune source Vix/GKVix n'est modifiée.

Application `com.gaspardkirira.ovirix`, version 0.1.0 / code 1,
ABI `arm64-v8a` uniquement, `minSdk=21`, `targetSdk=35`, `compileSdk=36`.
NativeActivity système, EGL et API OpenGL ES 3.0, shaders GLSL ES 3.00.
Le Pixel de qualification est un Pixel 6 Pro API 37 ; cela ne qualifie pas
tous les appareils API 21–37. Aucune permission Internet ni réseau à l'exécution.

## Compiler

Depuis la racine, adapter les chemins locaux une première fois :

```sh
cp local.properties.example local.properties
# Modifier sdk.dir, cmake.dir et ovirix.ndk.dir selon l'hôte.
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
python3 scripts/check_resources.py && \
CMAKE_BUILD_PARALLEL_LEVEL=1 nice -n 10 ionice -c 2 -n 7 \
  ./gradlew --offline --no-daemon --console=plain --max-workers=1 :app:assembleDebug
```

`cmake.dir=/usr` réutilise CMake/Ninja système. `ovirix.ndk.dir` pointe vers
le NDK de phase 0 ; `ANDROID_NDK_HOME`, s'il existe, prend priorité.
Sur une nouvelle machine sans caches, préparer et signaler les dépendances
manquantes puis omettre `--offline` pour les premiers téléchargements Gradle.
L'application reste hors ligne indépendamment de la préparation des outils.

APK : `app/build/outputs/apk/debug/app-debug.apk`, signature de développement
Gradle (`~/.android/debug.keystore`). Les clés, APK, caches et chemins locaux
sont ignorés par Git. Les APK et snapshots source des phases 2, 3 et 4 sont
conservés localement sous `build/artifacts/`. L'APK courant teste la phase 6,
pas l'intégralité de la roadmap 0.1.0.

```sh
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
python3 scripts/check_resources.py && \
nice -n 10 ionice -c 2 -n 7 cmake --build build/host --parallel 1
python3 scripts/check_resources.py && \
nice -n 10 ionice -c 2 -n 7 ctest --test-dir build/host -j1 -V --output-on-failure
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 6
```

Les tests CPU sont indépendants d'Android : mathématiques, données voxel,
coutures de meshes, simulation, raycast, entrées tactiles, génération,
spawn et résidence. Les assertions restent actives. ASan/UBSan/LSan ont été
exécutés sur l'hôte ; LeakSanitizer nécessite ici une exécution sans ptrace.

Vix.cpp a priorité sur cette machine partagée. Avant chaque tâche lourde,
consulter le contrôle de ressources : il faut reporter le travail si
`heavy_task_allowed` vaut `false`, utiliser un seul job si `workers` vaut 1,
et ne pas lancer plusieurs compilations ou suites lourdes Ovirix simultanément.
Le contrôle rapporte mémoire disponible, swap/pagination, charge, pressions
mémoire/CPU/I/O, disque et processus visibles. La visibilité des processus peut
être limitée par l'espace de noms ; les pressions et la charge restent à prendre
en compte. Les pools CMake bornent également la compilation à deux jobs maximum.

## Installer et lancer

Les scripts de qualification relèvent et restaurent l'état initial du mode
avion ; ils ne doivent pas écraser une préférence changée depuis par le propriétaire :

```sh
export ADB="$HOME/Android/Sdk/platform-tools/adb"
export OVIRIX_SERIAL=21251FDEE003KB
"$ADB" devices -l
"$ADB" -s "$OVIRIX_SERIAL" shell settings get global airplane_mode_on
"$ADB" -s "$OVIRIX_SERIAL" install -r app/build/outputs/apk/debug/app-debug.apk
"$ADB" -s "$OVIRIX_SERIAL" shell am start -W \
  --es ovirix.seed 424242 --es ovirix.distance 2 --es ovirix.diagnostics 1 \
  -n com.gaspardkirira.ovirix/android.app.NativeActivity
"$ADB" -s "$OVIRIX_SERIAL" logcat -d -v threadtime -s Ovirix:V '*:S'
```

Sans `ovirix.seed`, une seed est choisie aléatoirement. Distance : 1..3.
`ovirix.diagnostics=0` désactive les mesures et l'affichage FPS. Un lancement
depuis le lanceur conserve la session si le processus existe encore. Après sa
terminaison, le prochain démarrage natif crée un nouveau monde ; la sauvegarde
et la sélection de mondes relèvent des phases 15 et 16, non encore réalisées.

Joystick en bas à gauche ; glisser à droite pour regarder ; flèche haute
pour sauter ; double chevron à maintenir pour courir. Chaque doigt garde son
rôle jusqu'à sa levée ou annulation. Le terrain n'est pas modifiable à ce stade.

## Qualification physique

La qualification de phase6 est documentée ; les outils ci-dessous permettent de la rejouer. Les gestes
automatiques nécessitent un téléphone laissé sans manipulation simultanée.
Les images stationnaires ne comptent pas dans la durée d’exploration.
Avant un parcours, `scripts/wait_device_cooldown.py --adb "$ADB" --serial
"$OVIRIX_SERIAL" --label refroidissement-unique` attend deux relevés thermiques
au plus modérés et une température de peau HAL<=43°C. Les parcours s’arrêtent dès le niveau Android3 pour refroidissement.
Ces pauses restent distinctes du temps actif mesuré.

```sh
python3 scripts/check_resources.py && \
CMAKE_BUILD_PARALLEL_LEVEL=1 nice -n 10 ionice -c 2 -n 7 \
  ./gradlew --offline --no-daemon --console=plain --max-workers=1 \
  :app:assembleDebug :input-tests:assembleDebug
python3 scripts/qualify_terrain_walk.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --label essai-unique --route docs/reports/evidence/phase-06/descent-beach-999.csv \
  --position=1504.5,544.01,-95.5 --look=-1.8,-0.12 \
  --seconds 1800 --warmup 60 --postwait 65 --lifecycle
python3 scripts/analyze_terrain_walk.py essai-unique
python3 scripts/capture_terrain_scenes.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --label vues-uniques --scene plain --scene summit --scene cave
```

L’état, les autres scénarios requis et les résultats effectivement acquis sont
dans le [rapport 6](docs/reports/phase-06.md). Chaque nom d’essai doit être unique.
Le générateur courant est la version 3 ; les versions 1 et 2 restent explicites
pour les empreintes et expériences historiques. Les hauteurs, cavernes et
arbres de v2 sont conservés en v3 ; les sols exposés sont affinés.

Le terrain conserve des voxels métriques et une projection à9km. Après mesure
du goulot GPU, le rendu3D est borné à1920×1080maximum (1920×886 sur lePixel),
avec commandes à la résolution native3120×1440. Présentation visant32Hz (qualification technique documentée), simulation
120Hz ; cette configuration laisse une marge pour l'objectif30FPS soutenus.
Les résultats réels et la distinction entre essais rejetés et qualifiés sont
dans le rapport. Les poses `ovirix.position=x,y,z` et `ovirix.look=yaw,pitch`
servent aux scènes de qualification initiales ; aucune position n'est réécrite
pendant les parcours tactiles.

Les scripts historiques `verify_phase1.py` à `verify_phase5.py` ciblent leurs
sources/APK archivés. Exemple pour le snapshot de phase 5 uniquement :

```sh
python3 scripts/verify_phase5.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --seconds 300 --resume-qualification
"$ADB" -s "$OVIRIX_SERIAL" uninstall com.gaspardkirira.ovirix.inputtests
```

Le script effectue un parcours de cinq minutes par MotionEvent dans la file
native propre à Ovirix, avec plusieurs pointeurs simultanés, captures mémoire,
FPS, trois reprises et test temporaire en mode avion. Le module `input-tests`
est un APK distinct ; il ne fournit aucun code au jeu. Son accès aux API privées
est limité au processus instrumenté. L'overlay debug `hasCode=true` permet
uniquement de l'instrumenter ; l'entrée du jeu reste en C++20. Cette méthode
ne remplace pas l'essai manuel des gestes physiques et du confort tactile.
Omettre `--resume-qualification` pour rejouer aussi les tests de seeds acquis.
Le script restaure le réglage initial en
`finally` lorsque le téléphone est joignable. Si le câble est débranché, une
intervention physique est indispensable ; aucun résultat n'est alors inventé.
Ne pas interagir avec le téléphone pendant les scénarios automatiques.

Les scripts `verify_phase3.py` et `verify_phase4.py` qualifient leurs scènes
historiques et doivent être utilisés avec les sources/APK correspondants,
pas supposés compatibles avec la scène procédurale courante. L'ancien pilote
`TouchDriver` sous `app_process`, conservé pour leurs essais, impose désormais
l'UID-cible ; son injection est rejetée sur le Pixel actuel et aucun repli
vers une injection globale n'est utilisé. Le parcours de phase 5 utilise
exclusivement le module `input-tests` et la file propre à l'activité.

## Propriété et durée de vie

Le monde CPU ne contient aucun ID GPU. Les chunks 16³ occupent 4096 octets de
blocs. Le contrôleur utilise une simulation fixe 120 Hz, distincte du rendu.
Un timer du looper principal demande des images au premier plan ; il est
retiré à la pause, à la perte de focus ou à la destruction de fenêtre.
Le renderer possède ses shaders, textures et buffers sous le contexte EGL.
Leur reconstruction conserve le monde et le joueur en mémoire pendant une
suspension. La perte involontaire du contexte GPU reste non reproduite.

## Parcours CMake autonome / Vix

```sh
export ANDROID_NDK_HOME="$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c"
cmake -S . -B build/ndk -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 \
  -DANDROID_STL=c++_static -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON
python3 scripts/check_resources.py
nice -n 10 ionice -c 2 -n 7 cmake --build build/ndk --parallel 2
python3 scripts/check_resources.py
nice -n 10 ionice -c 2 -n 7 vix build --verbose -j 2 \
  -m=-DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -m=-DANDROID_ABI=arm64-v8a -m=-DANDROID_PLATFORM=android-21 \
  -m=-DANDROID_STL=c++_static -m=-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON
```

Ces commandes produisent la bibliothèque native. Gradle construit et signe
l'APK. Ne pas ajouter `--platform` au parcours Vix ni employer son moteur natif.

Rapports : [phase 1](docs/reports/phase-01.md), [phase 2](docs/reports/phase-02.md),
[phase 3](docs/reports/phase-03.md), [phase 4](docs/reports/phase-04.md),
[phase 5](docs/reports/phase-05.md), [phase 6](docs/reports/phase-06.md).
