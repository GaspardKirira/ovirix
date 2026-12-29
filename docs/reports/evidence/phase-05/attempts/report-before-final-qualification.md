# Phase 5 — Procedural World Foundation

29 décembre 2026. **Statut : PARTIAL. Qualification physique à terminer.**
Les phases 3 et 4 ont été qualifiées séparément avant cette implémentation.
La roadmap complète jusqu'à la phase 18 est autorisée, mais la phase 6
n'est pas commencée tant que la qualification bloquante de phase 5 ne peut
pas être terminée.

![Premier monde procédural capturé avant la déconnexion](evidence/phase-05/procedural-world.png)

## Fonctionnalités implémentées

Création de `world_generator.hpp/.cpp`, `world_stream.hpp/.cpp` et
`scripts/verify_phase5.py`. Adaptations des données CPU, du meshing, du
renderer, de l'entrée Android, des diagnostics, des tests et du pilote tactile.

Générateur **version 1**, seed uint64, seed aléatoire à défaut de valeur
connue. Bruit interpolé écrit localement, reliefs initiaux, plaines, collines,
montagnes, herbe/terre/pierre, arbres simples et cavités souterraines.
Les champs dépendent des coordonnées globales ; les racines d'arbres des
cellules voisines sont prises en compte aux frontières. Les IDs existants
sont explicitement conservés ; ajout de `leaves=5`.

Le calcul du générateur utilise des doubles IEEE et `-ffp-contract=off`.
Les empreintes de diagnostic ne sont pas des mécanismes cryptographiques.
La région de bootstrap de référence est identique entre le test Linux et
le Pixel pour la seed connue.

Le monde initial couvre verticalement **0..95 m**. La recherche de spawn
teste le sol, les différences de hauteur proches et trois blocs dégagés.
Les grandes montagnes, paysages lointains et enrichissements restent la
phase 6 ; le paysage ci-dessus n'est pas le rendu final de la 0.1.0.

Streaming CPU progressif, une génération de chunk par tick. Distance
horizontale configurable de 1 à 3 chunks ; six chunks verticaux par colonne.
Limites calculées : 54, 150 ou 294 chunks, soit 216, 600 ou 1176 Kio de
données voxel brutes. Les meshes et métadonnées s'y ajoutent. Déchargement
des chunks éloignés, révisions des voisins et invalidation des frontières.

Le renderer met à jour au maximum deux meshes par image, conserve des
ressources GPU séparées, supprime celles des chunks déchargés et applique
un frustum culling AABB. Un timer vise 60 demandes de rendu par seconde ;
**cela ne constitue pas une mesure de 60 FPS ni la qualification de 30 FPS**.
Le pas physique reste à 120 Hz. Les diagnostics incluent FPS, générations,
meshing, transfert, résidence, dessin et coordonnées. Ils peuvent être
désactivés par une option de lancement ; ce scénario reste à retester
physiquement.

## Validations acquises

La suite CPU des phases 3 et 4 reste verte. Nouveaux tests :

- génération identique dans différents ordres ; plusieurs seeds distinctes ;
- correspondance entre échantillonnage global et données aux coins/frontières ;
- coordonnées négatives, continuité des hauteurs et présence de couches ;
- présence de bois, feuilles et cavités ; plage de hauteur échantillonnée **22..80 m** ;
- apparition sans collision avec sol valide ;
- chargement/déchargement à des coordonnées négatives, résidence bornée ;
- frustum : boîte visible et boîte extérieure rejetée.

La scène de référence contient notamment **9 échantillons de tronc, 194
de feuilles et 372 échantillons de cavité** dans les régions des tests.
Empreinte de la région de bootstrap (54 chunks, seed 424242) :
`1042162865458043970`. Empreinte de l'autre région de test ordonnée :
`1843128652888474448`.

Sur le Pixel, avant l'interruption, le script a confirmé :

- installation et lancement natif ; preuve C++20 conservée ;
- empreinte bootstrap **exactement égale** à la référence CPU ;
- même seed reproduisant le bootstrap après recréation du processus ;
- seed 999 produisant un monde différent ;
- seed aléatoire produite lorsqu'aucune seed n'est fournie ;
- premier rendu du monde, capture ADB inspectée visuellement.

Le compteur FPS affiché dans la capture est une observation ponctuelle de
l'application. Il n'est pas utilisé pour conclure à un objectif soutenu.

Les tests CPU ont également réussi avec AddressSanitizer, UBSan et
LeakSanitizer sur l'hôte. La première tentative LeakSanitizer dans le bac
à sable a échoué car celui-ci utilise ptrace ; l'exécution hors de ce bac
à sable a ensuite réussi. Aucun défaut mémoire n'a été détecté dans les
scénarios CPU exécutés.

## Blocage physique et restauration requise

L'état initial du mode avion était **désactivé**. Le scénario l'a activé
pour vérifier un démarrage et une exploration hors ligne. Le démarrage
a réussi, puis le transport ADB a disparu pendant le pilote tactile.
L'appareil n'apparaît ensuite ni dans `adb devices -l`, ni dans `lsusb`.
La cause physique de la déconnexion n'est pas établie.

Le `finally` a tenté de désactiver le mode avion, mais ADB a répondu
`device not found`. **La restauration n'a pas pu être confirmée et le mode
avion peut encore être actif.** Une demande de reconnexion USB, déverrouillage
et restauration a été adressée au propriétaire. Aucun redémarrage USB,
effacement de données personnelles ou contournement de permission n'a été fait.

Après reconnexion, la restauration a été exécutée et la valeur **0** a été
confirmée. L'uptime de plus de 711 000 secondes exclut un redémarrage récent.
Le fichier de restauration indique désormais `restoration_required=false`.
Les commandes de contrôle sont :

```sh
ADB="$HOME/Android/Sdk/platform-tools/adb"
"$ADB" devices -l
"$ADB" -s 21251FDEE003KB shell cmd connectivity airplane-mode disable
"$ADB" -s 21251FDEE003KB shell settings get global airplane_mode_on
# Résultat attendu de la dernière commande : 0
```

État suivi : [restauration confirmée](evidence/phase-05/pending-device-restoration.json).
Preuve : [inventaire ADB/USB](evidence/phase-05/device-disconnection.log).
La tentative interrompue et l'identité de son APK sont conservées dans
[attempts/adb-disconnected](evidence/phase-05/attempts/adb-disconnected).

## APK courant et reprise

L'APK testé partiellement portait l'empreinte
`75a79c6af9c3fc166a4224830b6f81bee54cdd8614a37793ff896f194a9d36ec`.
Il est archivé dans `build/artifacts/ovirix-phase05-attempt1-debug.apk`.

Une revue pendant l'attente a corrigé la propagation d'une perte de contexte
signalée par le HUD vers le nettoyage du renderer : aucun objet GL ne doit
être supprimé à travers un contexte perdu. Ce cas de pilote n'a pas été
provoqué physiquement. L'APK corrigé est reconstruit, inspecté, réinstallé après reconnexion et
les scénarios de seeds ont de nouveau réussi. Sa qualification longue
reste incomplète :

```text
app/build/outputs/apk/debug/app-debug.apk
420 755 octets
SHA-256 5df86cb20572c3121b5450b00677401e3b4b292f60f7816de439b91fcf69f059
```

Bibliothèque AArch64 unique, signature debug valide, aucune permission
Internet. Ce fichier est un APK intermédiaire, pas l'APK final 0.1.0.

```sh
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host
ctest --test-dir build/host -V --output-on-failure
./gradlew --offline --no-daemon --console=plain :app:assembleDebug
bash scripts/build_touch_driver.sh
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 5
python3 scripts/verify_phase5.py --adb "$HOME/Android/Sdk/platform-tools/adb" \
  --serial 21251FDEE003KB --seconds 180
```

Le pilote prévoit une exploration réelle multitouch de trois minutes,
des captures mémoire espacées de 15 secondes, les métriques FPS, la
surveillance des erreurs, trois suspensions et le test sans diagnostics.
**Ces étapes ne sont pas déclarées validées : elles n'ont pas été atteintes.**
Le script consigne une restauration en attente plutôt que de masquer
le premier échec lorsque le téléphone devient inaccessible.

## Reprise et durcissement du pilote tactile

La reprise a confirmé les seeds avec le dernier APK, puis le pilote shell
s'est arrêté. Les logs de son PID montrent `Touch injection rejected`, suivi
du traitement d'exception de RuntimeInit ; le texte `Killed` n'est donc pas
une preuve de manque mémoire ni de crash du jeu. Le téléphone a ensuite
été observé au premier plan hors d'Ovirix. Aucun contenu des autres
applications n'est une cible de test.

Le pilote est corrigé pour imposer l'UID d'Ovirix par l'overload à trois
arguments de `InputManagerGlobal.injectInputEvent`, sans repli vers une
injection globale. Les scripts vérifient aussi Ovirix au premier plan et
arrêtent l'exploration si cette condition disparaît. Le service Android
[rejette les fenêtres appartenant à un autre UID](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-qpr2-release/services/core/java/com/android/server/input/InputManagerService.java).
La capacité a été vérifiée sans envoyer de geste ; l'essai complet attend
une fenêtre de disponibilité du téléphone. Une question asynchrone a été
posée au propriétaire. Aucune nouvelle injection dans une autre application
n'est autorisée par le pilote.

## Preuves et limites

[Tests CPU](evidence/phase-05/host-tests.log),
[sanitizers](evidence/phase-05/sanitizers.log),
[build](evidence/phase-05/build.log),
[APK courant](evidence/phase-05/apk-inspection.log),
[tentative physique](evidence/phase-05/device-tests.log),
[capture](evidence/phase-05/procedural-world.png).

L'exploration prolongée, les FPS soutenus, la mémoire sur l'appareil,
le streaming pendant un parcours réel, le mode avion complet et la qualification de reprise
avec le dernier APK sont **NOT TESTED / interrompus**. Aucune absence de
crash ou d'ANR n'est déduite pour l'intervalle dont les logs n'ont pas pu
être récupérés. La sauvegarde, les grands reliefs, l'eau et les enrichissements
sont des phases ultérieures autorisées, non encore implémentées.

Ne pas passer la phase 5 à VALIDATED avant reprise et achèvement de ces
essais. Aucun commit ni push.
