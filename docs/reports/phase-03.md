# Phase 3 — Voxel Rendering

29 décembre 2026. **Validée sur Pixel 6 Pro, API 37**, avant de commencer
la phase 4. APK ARM64 debug : **314 825 octets**, SHA-256
`9e6f05c4239ab52ba810ca446cf7841ddfa2701d73a6fceed76401f254227950`.

![Terrain statique réel](evidence/phase-03/voxels.png)

## Implémentation

Création de `math.hpp`, `voxel_world.hpp/.cpp`, `chunk_mesh.hpp/.cpp`,
`voxel_renderer.hpp/.cpp`, `tests/core_tests.cpp`, `scripts/device_support.py`
et `scripts/verify_phase3.py`. Adaptation de CMake, du propriétaire EGL,
de l'entrée Android et de l'inspecteur d'APK. Le renderer du triangle reste
archivé dans `build/artifacts/phase02-sources.tar.gz` et son APK est conservé
dans `build/artifacts/ovirix-phase02-debug.apk` ; le rendu courant est voxel.

Mathématiques locales, sans GLM : Vec2/Vec3, produit vectoriel, normalisation,
matrices 4×4 column-major, multiplication, translation, perspective et vue.
Les coordonnées de blocs et chunks ont des types distincts. Les identifiants
occupent un octet. Un chunk de **16×16×16** occupe exactement **4096 octets** :
petit coût de résidence et unité de meshing raisonnable. Les données CPU
ne contiennent aucun identifiant GPU. Les divisions sont arrondies vers
moins l'infini pour que les coordonnées négatives se raccordent correctement.

Neuf chunks composent un terrain statique de 48×48 blocs. Herbe, terre,
pierre et bois sont visibles. Six textures originales de 8×8 texels sont
fabriquées par le code et chargées dans une texture array ES3 : dessus et
côté d'herbe, terre, pierre, écorce et extrémité du bois. Aucun asset externe,
texture empruntée, moteur ou bibliothèque graphique tiers.

Chaque face visible produit quatre sommets et six indices uint32. Le
voisinage est consulté dans le monde complet, y compris dans les chunks
adjacents. Les faces internes entre blocs opaques sont supprimées. Les
matériaux utilisent seulement une modulation constante par orientation.
Projection perspective, VBO/VAO/EBO, `glDrawElements`, depth testing,
buffer de profondeur demandé à 24 bits et back-face culling CCW sont actifs.
Les ressources appartiennent au renderer, sous le contexte EGL existant.
La pause les libère ; la reprise les reconstruit depuis les données CPU.

## Validation avant poursuite

Tests CPU réellement exécutés : matrices de base, normalisation, coordonnées
négatives, orientation extérieure des six faces, cube isolé (6 faces), deux
blocs voisins (10), deux blocs traversant une frontière négative (10), deux
chunks pleins adjacents (2560). Tests avec assertions actives, sans Android.

Le terrain comporte **14 891 blocs opaques**, **6170 faces** contre
**89 346** en naïf, soit **93,09 % de faces supprimées**. Les nombres CPU
et Android concordent. La capture a été inspectée : perspective et occlusion
correctes, côtés et dessus visibles, bois et couches du sol texturés,
pas de trou visible aux coutures entre chunks.

Le script physique a installé et lancé l'APK, capturé le terrain, exécuté
trois cycles Home/reprise, puis détruit/recréé l'activité. PID **17991**
pendant les scénarios. Aucun frame suspendu, erreur GL/EGL, crash ou ANR
observé. Suppression des meshes/textures/programme observée dans Logcat.
Signature debug, ELF AArch64 unique et identité de l'APK installé vérifiés.

Les outils sont ceux de phase 2 : JDK 21, Gradle 9.5.0, AGP 9.3.1, NDK
r27c, CMake 3.28.3, Ninja 1.11.1 ; aucune nouvelle dépendance. Le GPU reste
ARM Mali-G78, ES3 demandé, pilote ES3.2, GLSL ES3.00 utilisé.

```sh
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host
ctest --test-dir build/host --output-on-failure -V
./gradlew --offline --no-daemon --console=plain :app:assembleDebug
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 3
python3 scripts/verify_phase3.py --adb "$HOME/Android/Sdk/platform-tools/adb" \
  --serial 21251FDEE003KB
```

Preuves : [tests CPU](evidence/phase-03/host-tests.log),
[construction](evidence/phase-03/build.log),
[inspection APK](evidence/phase-03/apk-inspection.log),
[scénarios physiques](evidence/phase-03/device-tests.log),
[Logcat](evidence/phase-03/native-logcat.log),
[capture après reprise](evidence/phase-03/voxels-after-resume.png).

Limites de cette étape : terrain fini, vue fixe, aucun contrôleur, génération
procédurale ou interaction avec les blocs. Le test ne constitue pas un
profilage de longue durée ni une reproduction de perte involontaire du
contexte GPU. Aucun échec bloquant ne subsiste ; poursuite autorisée par la
demande utilisateur vers la phase 4. Aucun commit ni push.
