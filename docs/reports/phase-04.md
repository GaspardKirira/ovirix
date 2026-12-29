# Phase 4 — Player Controller

29 décembre 2026. **VALIDATED techniquement sur Pixel 6 Pro API 37**,
après qualification indépendante de la phase 3 et avant la phase 5.
L'ergonomie subjective reste à évaluer personnellement par le propriétaire.

![Vue à la première personne et contrôles](evidence/phase-04/controller-start.png)

## Code et décisions

Nouveaux composants CPU : `player.hpp/.cpp` et `touch_controls.hpp/.cpp`.
Nouveau rendu 2D : `touch_hud.hpp/.cpp`. Adaptation de `native_activity`,
du renderer voxel, d'EGL et de CMake. Ajout de tests au programme CPU et
de `tests/android/TouchDriver.java`, `scripts/build_touch_driver.sh`,
`scripts/verify_phase4.py`. Le Java est uniquement un pilote de test sous
le compte shell ADB, jamais incorporé à l'application native.

Caméra à hauteur d'œil 1,62 m, corps AABB 0,6×1,8 m, position aux pieds.
Yaw horizontal et pitch limité à ±1,45 rad. Vue et projection utilisent les
mathématiques de phase 3. Un bloc représente ici un mètre.

Simulation **120 Hz fixe**, marche 3,2 m/s, course 6 m/s, gravité 20 m/s²,
impulsion verticale 7 m/s. La simulation accumule le temps réel ; le rendu
est demandé par un timerfd à environ 30 Hz sur le looper principal. Au
maximum 0,1 s est intégrée après une longue image afin d'éviter un rattrapage
sans borne. Pause et perte de focus retirent le timer et réinitialisent les
entrées/horloge. La position est conservée pendant la suspension.

Les collisions sont résolues par axes X/Z/Y contre tous les blocs recoupés
par l'AABB, avec normalisation des diagonales et glissement aux murs. Les
zones non chargées sont conservativement solides pour éviter de tomber
dans un chunk absent. Cette étape n'introduit pas un moteur physique général.

Les doigts conservent des rôles stables par identifiant : joystick en bas
à gauche, regard par glissement à droite, saut et course maintenue à droite.
Les événements UP, CANCEL, changement de dimensions et perte de focus
remettent les rôles à zéro. HUD original de formes géométriques, viseur
central et retour de visée. Raycast voxel DDA : bloc, coordonnées, face
et distance ; aucune modification du terrain n'est possible.

## Essais réellement exécutés

Tests CPU : collision murale, normalisation diagonale, saut/gravité/sol,
équivalence des déplacements avec mises à jour à 20 et 120 Hz, limitation
du pitch, raycast et normale de la face, rôles tactiles simultanés et CANCEL.
La suite de phase 3 reste verte.

Sur le téléphone, le pilote injecte de vrais `MotionEvent` Android, y compris
**quatre pointeurs simultanés**, par l'InputManager du compte shell. Il ne
modifie pas directement l'état du contrôleur. Scénarios et observations :

| Scénario | Preuve observée |
| --- | --- |
| Marche contre le mur | z bloqué à −2,687 m, mur à z=−4..−3, compteur de collisions augmenté |
| Multitouch diagonal + regard + course + saut | quatre pointeurs reçus ; x passe de 0,5 à 15,770 m, yaw 0 à 0,450 rad, course active et saut effectué |
| Gravité | saut : y=5,220, vy=6,333 ; retour à y=5,000, vy=0, sol détecté |
| Saut séparé | compteur de sauts 1→2 et atterrissages 3→4 ; y=6,120 observé en vol |
| ACTION_CANCEL | événement reçu ; axes à zéro et course désactivée |
| Voxel raycast | cible `(0,6,-4)`, face `(0,0,1)`, distance relevée |
| Trois cycles Home/reprise | même PID, aucun frame suspendu, position conservée, ressources graphiques recréées |
| Perte de focus | remise à zéro des entrées observée |

PID pendant les essais : **19940**. Aucun crash, ANR ou erreur EGL/GL
observé. Les contrôles et le terrain ont été inspectés par capture ADB.
Une bannière personnelle transitoire a motivé une nouvelle capture, sans
retouche ni modification des notifications du téléphone.

APK debug : **362 303 octets**, AArch64 uniquement, signature debug valide.
SHA-256 : `e53ead301f5c9448a9a705c5bdd0918490765a3ae7bf4000291627c318f792ab`.
L'APK installé a la même empreinte. Aucune nouvelle dépendance ; mêmes
NDK r27c, CMake, Gradle et SDK que les phases précédentes.

```sh
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host
ctest --test-dir build/host -V --output-on-failure
./gradlew --offline --no-daemon --console=plain :app:assembleDebug
bash scripts/build_touch_driver.sh
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 4
python3 scripts/verify_phase4.py --adb "$HOME/Android/Sdk/platform-tools/adb" \
  --serial 21251FDEE003KB
```

Preuves : [CPU](evidence/phase-04/host-tests.log),
[APK](evidence/phase-04/apk-inspection.log),
[scénarios](evidence/phase-04/device-tests.log),
[Logcat](evidence/phase-04/native-logcat.log),
[capture après reprise](evidence/phase-04/controller-after-resume.png).

Limites : terrain de test fini ; pas de terrain modifiable, génération
procédurale ou sauvegarde dans cette phase. Les gestes ont été validés
techniquement par injection ; la commodité du joystick, la sensibilité et
le ressenti de déplacement restent **NOT TESTED par le joueur**. La perte
involontaire du contexte GPU demeure non reproduite. Aucun blocage technique
ne subsiste ; passage à la phase 5. Aucun commit ni push.
