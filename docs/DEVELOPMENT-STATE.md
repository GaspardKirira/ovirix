# Point de reprise — Ovirix 0.1.0

Source de vérité : [checklist officielle](OVIRIX-0.1.0-GLOBAL-CHECKLIST.md).
Directive utilisateur actuelle : terminer la qualification de **phase 5 seulement**,
puis laisser le Pixel disponible pour exploration manuelle. **Ne pas commencer
la phase 6. Aucun commit ni push.** La poursuite continue ancienne est suspendue.

## État au 29 décembre 2026

Phases 0–4 : VALIDATED techniquement ; rapports, preuves et snapshots conservés.
Ergonomie subjective : NOT TESTED par le propriétaire.
Phase 5 : VALIDATED techniquement. Tests CPU et ASan/UBSan/LSan réussis,
y compris distances 1/2/3 et régénération après éviction. Passage final complet
de 300 s sur le Pixel : 1640,71 m, 96 centres XZ, 4061 générations cumulées,
3911 déchargements, CPU/GPU au plus 150/150 chunks. 297 fenêtres mesurées :
moyenne 56,09 FPS, minimum 45,40 ; PSS 121,04..126,77 Mio, pointes de tick
83,86 ms. Trois reprises, mode avion/restauration à 0, diagnostics désactivés,
absence de crash/ANR et identité de l'APK installé vérifiés. APK de test retiré ;
jeu normal au premier plan, PID 14784 au contrôle de 16:32. Reprise supplémentaire
sans instrumentation réussie. Contrôles/capture paysage stabilisé vérifiés.
Phases 6–18 : TODO ; ne pas les entamer.

APK qualifié : `build/artifacts/ovirix-phase05-debug.apk` (égal au fichier
`app/build/outputs/apk/debug/app-debug.apk`), 324229 octets,
SHA-256 `61db0d669d33fc8855ee8b46245dc8690893f24f25256989755387a473f9d977`.
Bibliothèque AArch64 seule, signature debug, aucune permission Internet.
[Rapport phase 5](reports/phase-05.md),
[preuves](reports/evidence/phase-05/device-tests.log),
[profil continu](reports/evidence/phase-05/profile-live.log).

## Architecture et tests

CPU C++20 : math, monde, meshing, joueur, entrées, générateur version 1,
streaming. Chunks 16³, 4096 octets, six couches verticales, monde 0..95 m.
Distances 1/2/3 : plafonds 54/150/294 chunks ; une génération par tick,
deux meshes par image ; ressources GPU séparées. Physique fixe 120 Hz,
rendu demandé à 60 Hz. Pause : timer retiré, doigts annulés et EGL/GL libérés ;
reprise : monde/joueur CPU conservés et meshes reconstruits progressivement.

Le module `input-tests` est un APK de test distinct. Il envoie des MotionEvent
à la seule InputQueue de NativeActivity et attend l'acquittement natif. Aucune
injection InputManager globale. La métadonnée debug `hasCode=true` permet
l'instrumentation ; le jeu reste sans source Java. L'accès aux API privées
est limité au processus instrumenté. Fin d'instrumentation : processus cible
terminé, puis lancement normal séparé. Retirer cet APK de test à la fin.

```sh
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host
ctest --test-dir build/host -V --output-on-failure
./gradlew --offline --no-daemon --console=plain :app:assembleDebug :input-tests:assembleDebug
python3 scripts/verify_phase5.py --adb "$HOME/Android/Sdk/platform-tools/adb" \
  --serial 21251FDEE003KB --seconds 300 --resume-qualification
```

SDK `~/Android/Sdk`, NDK existant
`~/gk/gkvix/experiments/android-ndk/android-ndk-r27c` uniquement lu.
Pixel série 21251FDEE003KB, API 37, EGL 1.5, ARM Mali-G78.
Ne modifier ni GKVix/Vix, ni les données personnelles. Le mode avion initial
est restauré après chaque test ; consulter
[pending-device-restoration.json](reports/evidence/phase-05/pending-device-restoration.json).
L'original de checklist dans Downloads est conservé et inchangé.

## Prochaine action — exploration manuelle du propriétaire

La qualification technique de phase 5 est terminée. Rapport final et checklist
actualisés : 6/19 phases, 82/271 cases. Aucun développement de phase 6. Aucun
commit ni push. Sources archivées dans `build/artifacts/phase05-sources.tar.gz`.
Ne pas relancer les tests automatiques pendant son exploration sauf demande.

Joystick gauche : déplacement ; glissement droit : regard ; flèche : saut ;
chevrons maintenus : course. Le propriétaire doit évaluer le confort multitouch,
la lisibilité, les obstacles et le plaisir d'exploration. La sauvegarde entre
processus est hors de la phase 5 ; Home/reprise conserve seulement la session
en mémoire. Capture initiale : [prêt à explorer](reports/evidence/phase-05/ready-to-explore.png).
Dernière remise à 17:55 : PID 32247, seed aléatoire 569098877928066776,
distance 2, rendu actif ; [état final](reports/evidence/phase-05/handoff.json),
[capture courante](reports/evidence/phase-05/handoff-ready.png). Ancienne tâche
fermée à 16:55 par REMOVE TASK, sans crash/ANR. Ne pas confondre cette nouvelle
session avec le benchmark de seed 424242, dont les preuves restent intactes.
Commande pour ramener la session normale au premier plan, sans test :

```sh
"$HOME/Android/Sdk/platform-tools/adb" -s 21251FDEE003KB shell am start -W \
  -n com.gaspardkirira.ovirix/android.app.NativeActivity
```

## Limites

Perte GPU involontaire non reproduite ; distances 1/3 testées sur CPU seulement.
API 21 et pages 16 Kio non qualifiées physiquement. Pas encore de sauvegarde
entre processus. Confort tactile et appréciation des paysages à faire évaluer
par le propriétaire. Les scénarios techniques ne constituent pas son avis.
