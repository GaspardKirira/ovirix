# Ovirix 0.1.0 — Phase 2 : fondation graphique

Date : **29 décembre 2026**. Projet : `/home/softadastra/gk/ovirix`.
Résultat : **triangle coloré affiché et vérifié sur le Pixel 6 Pro physique,
API 37**. La phase 2 est terminée. Aucune phase 3 n'est commencée.

![Triangle OpenGL ES capturé sur le Pixel 6 Pro](evidence/phase-02/triangle-final.png)

## Critères d'acceptation

- [x] Phase 1 toujours fonctionnelle : test de régression physique terminé avec code 0.
- [x] EGL initialisé ; contexte ES3 demandé, actif et contrôlé.
- [x] Shaders GLSL ES 3.00 compilés, programme lié et validé.
- [x] Triangle à trois couleurs visible sur fond sombre.
- [x] Captures PNG ADB inspectées visuellement, sans retouche.
- [x] Libération GL/EGL observée à la pause et à la destruction.
- [x] Trois cycles Home/reprise réussis, avec recréation des ressources.
- [x] Redimensionnement réel puis restauration de la surface réussis.
- [x] Aucun crash, ANR ou erreur EGL/OpenGL observé pendant les scénarios.
- [x] Commandes, capacités GPU, preuves et limites documentées.

Le journal graphique couvre **14:56:49 à 14:57:08**, heure du
téléphone, avec le PID **15294**. La régression de phase 1, exécutée ensuite
avec le même APK, a réussi avec le PID **16252**. Les PID sont propres à
cette exécution. L'application est laissée au premier plan à la fin des tests.

## Existant et outils

Les sources et le [rapport de phase 1](phase-01.md) ont été examinés.
L'entrée reste `ANativeActivity_onCreate` et les callbacks directs de
`android.app.NativeActivity`. La preuve C++20 (`std::span`, `consteval`,
`__cplusplus=202002`, somme 43 sur API 37) et le traitement de la file
d'entrée Android sont conservés.

Les callbacks restent sur le thread principal, conformément au contrat
[NativeActivity du NDK](https://developer.android.com/ndk/reference/group/native-activity).
Aucun worker ni système d'ordonnancement supplémentaire n'est introduit.

| Outil | Version utilisée |
| --- | --- |
| JDK | OpenJDK `21.0.13.1` |
| Gradle / AGP | Wrapper `9.5.0` / plugin Android `9.3.1` |
| SDK / Build Tools | plateforme `android-36` / `36.0.0` |
| NDK | r27c, `27.2.12479018`, réutilisé à son emplacement de phase 0 |
| Clang NDK | `18.0.3`, build Android `12470979` |
| CMake / Ninja | `3.28.3` / `1.11.1`, versions système existantes |
| ADB | SDK `37.0.3-16887417` |
| Téléphone | Pixel 6 Pro `raven`, série `21251FDEE003KB`, API 37 |

Le NDK est référencé par `local.properties` :
`/home/softadastra/gk/gkvix/experiments/android-ndk/android-ndk-r27c`.
Les fichiers `EGL/egl.h`, `GLES3/gl3.h`, ainsi que les stubs AArch64 API 21
`libEGL.so` et `libGLESv3.so`, ont été contrôlés dans son sysroot.
Les stubs servent à la liaison ; les pilotes graphiques sont fournis par
Android sur le téléphone. Ils ne sont pas recopiés dans l'APK.

Aucune dépendance ni aucun outil supplémentaire n'a été installé.
La compilation Gradle est passée hors ligne avec les caches existants.
Preuves : [environment.log](evidence/phase-02/environment.log).

Le rapport et les journaux historiques de phase 1 sont conservés. Son APK
original de 51 239 octets a été sauvegardé localement dans
`build/artifacts/ovirix-phase01-debug.apk` avant la première reconstruction.
Son empreinte reste
`a1ef2fa484eb4fb5f956b477a35096c3a9d5aa4d302ca0a52485b81f4196bab5`.
Ce dossier de compilation est ignoré par Git.

## Fichiers créés et modifiés

Chemins relatifs à la racine Ovirix ; « modifié » désigne l'état fourni par
la phase 1, dont les fichiers n'avaient pas encore été commités.

| Fichier | État et rôle |
| --- | --- |
| `app/src/main/cpp/egl_graphics.hpp` | Créé : propriétaire non copiable des ressources EGL/GL |
| `app/src/main/cpp/egl_graphics.cpp` | Créé : initialisation, capacités, présentation, dimensions et nettoyage |
| `app/src/main/cpp/gl_triangle.hpp` | Créé : objets GL du triangle, détenus par le contexte |
| `app/src/main/cpp/gl_triangle.cpp` | Créé : shaders embarqués, VBO, VAO, validation et dessin |
| `app/src/main/cpp/native_activity.cpp` | Modifié : état de l'activité et callbacks graphiques ; preuve C++20 conservée |
| `CMakeLists.txt` | Modifié : trois sources C++20 et liaison système `EGL`, `GLESv3` |
| `app/src/main/AndroidManifest.xml` | Modifié : exigence OpenGL ES 3.0 et traitement des changements de taille/orientation |
| `scripts/inspect_apk.py` | Modifié : option `--phase`, vérification des dépendances EGL/GLES et preuves séparées |
| `scripts/verify_phase1.py` | Modifié : option de dossier de preuve pour préserver les archives |
| `scripts/verify_phase2.py` | Créé : installation, tests graphiques physiques, captures et restauration de l'affichage |
| `README.md` | Modifié : état courant de phase 2 et procédures reproductibles |
| `docs/reports/phase-02.md` | Créé : présent rapport |
| `docs/reports/evidence/phase-02/` | Créé : journaux, capacités, captures et régression de phase 1 |

Les configurations Gradle, le Wrapper, le NDK, l'identifiant
`com.gaspardkirira.ovirix`, la version `0.1.0` / code 1, l'ABI `arm64-v8a`,
`minSdk=21`, `targetSdk=35`, `compileSdk=36`, l'orientation paysage et
l'absence de permission Internet sont conservés.

## Décisions techniques

**Rendu statique à la demande.** Une image est présentée sur les événements
de création, redimensionnement, redessin, reprise, focus et configuration.
Aucun timer, boucle active ou rythme de simulation n'est nécessaire pour
ce triangle. Le looper Android attend les événements en dehors des callbacks.
Le callback de redessin présente l'image avant de rendre la main au système.

**Propriété des ressources.** L'état d'activité possède `EglGraphics` et une
référence explicite `ANativeWindow_acquire/release`. `EglGraphics` possède
le display, le contexte, la surface et les objets du triangle. Il est non
copiable et son destructeur appelle un nettoyage idempotent. La fenêtre
n'est plus utilisée après le retour de `onNativeWindowDestroyed`.

**Initialisation EGL.** Le code contrôle successivement `eglGetDisplay`,
`eglInitialize`, `eglQueryString`, `eglBindAPI`, `eglChooseConfig` et le
nombre de configurations, puis `eglGetConfigAttrib` et le résultat de
`ANativeWindow_setBuffersGeometry`. La configuration demande une surface
fenêtre, ES3 et RGBA8, sans besoin de profondeur ou stencil.
`eglCreateContext` reçoit `EGL_CONTEXT_CLIENT_VERSION=3`, puis la surface
est créée et le contexte activé. `eglSwapInterval(1)` et
`eglQueryContext(EGL_CONTEXT_CLIENT_VERSION)` sont contrôlés.

**Triangle.** Trois sommets NDC sont stockés dans un VBO, avec positions et
couleurs entrelacées. Un VAO décrit les deux attributs. Les shaders ont
`#version 300 es`, sans ressource externe. Les statuts de compilation,
de liaison et de validation sont lus ; les journaux d'erreur sont conservés
en cas d'échec, avec une limite de 2047 octets pour les diagnostics.
Chaque image configure le viewport, efface le framebuffer en
`(0.025, 0.035, 0.055, 1)`, appelle `glDrawArrays(GL_TRIANGLES, 0, 3)` et
présente avec `eglSwapBuffers`. Les erreurs GL et les retours EGL sont
contrôlés après les opérations concernées.

**Pause, resize et reconstruction.** La pause désactive d'abord le rendu,
libère les shaders/programme/VBO/VAO avec le contexte courant, détache le
contexte, détruit surface et contexte, termine EGL et libère son état de
thread. La reprise reconstruit les ressources lorsque la fenêtre existe.
Les changements de taille sont traités dans la même activité ; les
dimensions utilisées par `glViewport` proviennent de `eglQuerySurface`,
jamais d'une résolution supposée. Une surface de taille nulle ne dessine pas.

**Erreurs et initialisation partielle.** Les handles commencent à zéro ou
à `EGL_NO_*`. Tout échec d'initialisation passe par le même nettoyage,
qui ne libère que les ressources acquises. Aucun appel GL de dessin n'est
fait sans surface et contexte courants valides. Lorsqu'une perte de contexte
est signalée par EGL ou GL, les noms GL sont abandonnés sans appeler leur
suppression dans le contexte perdu ; sa destruction EGL reprend les
ressources. Lors d'une perte détectée au dessin, une seule tentative
immédiate de reconstruction est autorisée. Un échec persistant attend un
autre événement Android, sans boucle de tentatives.

Le code reste spécifique à cette phase : aucune interface multi-backend,
gestion de scène, gestion de ressources générique ou abstraction de moteur.

## Capacités relevées sur le téléphone

Valeurs obtenues par EGL/OpenGL au lancement, sans déduction depuis le
modèle du téléphone : [gpu-capabilities.txt](evidence/phase-02/gpu-capabilities.txt).

| Propriété | Valeur constatée |
| --- | --- |
| EGL | `1.5 (1.5 Android META-EGL)` |
| `EGL_CONTEXT_CLIENT_VERSION` | `3` |
| `GL_VENDOR` | `ARM` |
| `GL_RENDERER` | `Mali-G78` |
| `GL_VERSION` | `OpenGL ES 3.2 v1.r54p3-01eac0.8acd90adf601ed5e7c6df1066c9b17c1` |
| `GL_SHADING_LANGUAGE_VERSION` | `OpenGL ES GLSL ES 3.20` |
| `GL_MAX_TEXTURE_SIZE` | `16383`, valeur directement renvoyée par `glGetIntegerv` |
| `GL_MAX_VERTEX_ATTRIBS` | `32` |
| Surface initiale et restaurée | `3120 × 1440` |
| Surface après override d'affichage | `2340 × 1080` |

Le pilote fournit un contexte **ES 3.2 compatible avec la demande ES 3.0**.
Le code utilise uniquement les API ES 3.0 et des shaders GLSL ES 3.00 ;
il ne suppose pas que les autres téléphones possèdent les mêmes capacités.

## Compilation, APK et installation

Depuis `/home/softadastra/gk/ovirix`, avec les chemins déjà configurés dans
`local.properties` :

```sh
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
./gradlew --offline --no-daemon --console=plain :app:assembleDebug

python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c" --phase 2
```

Résultat : **BUILD SUCCESSFUL**, 14 secondes pour la dernière construction.
La configuration CMake reste Android ARM64, C++20 sans extensions, avec la
toolchain officielle NDK, libc++ statique et pages flexibles activées.
Les commandes enregistrées contiennent `-std=c++20` et
`--target=aarch64-none-linux-android21` pour les trois sources.
Preuves : [build.log](evidence/phase-02/build.log),
[apk-inspection.log](evidence/phase-02/apk-inspection.log).

APK inspecté, installé et testé :

```text
/home/softadastra/gk/ovirix/app/build/outputs/apk/debug/app-debug.apk
Taille : 166 632 octets
SHA-256 : 3e3223ce8c02751694ebf407d0e168e214bf47447616cd6ad3940831ab46e312
```

Il contient seulement `lib/arm64-v8a/libovirix.so` comme bibliothèque native,
identifiée ELF64 AArch64. Aucune bibliothèque x86/x86-64 n'est empaquetée.
Les dépendances natives sont les bibliothèques système Android, Logcat,
EGL, GLESv3, libc, libm et libdl. Aucun moteur, runtime Vix ou framework tiers.

`apksigner verify --verbose --print-certs` confirme une signature debug
valide, schémas v1 et v2, certificat `CN=Android Debug`. `zipalign -c -P 16`
réussit. `aapt` confirme le nom, l'ID, la version et l'ABI, sans permission
déclarée. L'empreinte SHA-256 de `base.apk` installé sur le téléphone est
identique à celle de l'APK inspecté.

```sh
export ADB="$HOME/Android/Sdk/platform-tools/adb"
export OVIRIX_SERIAL=21251FDEE003KB
"$ADB" devices -l
"$ADB" -s "$OVIRIX_SERIAL" install -r app/build/outputs/apk/debug/app-debug.apk
"$ADB" -s "$OVIRIX_SERIAL" shell am start -W \
  -n com.gaspardkirira.ovirix/android.app.NativeActivity
"$ADB" -s "$OVIRIX_SERIAL" shell pidof com.gaspardkirira.ovirix
"$ADB" -s "$OVIRIX_SERIAL" logcat -d -v threadtime -s Ovirix:V '*:S'
"$ADB" -s "$OVIRIX_SERIAL" exec-out screencap -p > /tmp/ovirix-triangle.png
```

## Scénarios physiques et résultats

Rejeu complet, installation comprise :

```sh
python3 scripts/verify_phase2.py --adb "$ADB" --serial "$OVIRIX_SERIAL"

python3 scripts/verify_phase1.py --adb "$ADB" --serial "$OVIRIX_SERIAL" \
  --evidence-dir docs/reports/evidence/phase-02/regression-phase-01
```

Le script graphique vérifie l'activité réellement reprise et les images
présentées. Il ne se contente ni d'un code de compilation, ni du statut
`am start`. Les retours, commandes et observations sont conservés dans
[device-tests.log](evidence/phase-02/device-tests.log).

| Scénario réellement exécuté | Résultat |
| --- | --- |
| Démarrage à froid | C++20 `PASS`, EGL 1.5, contexte ES3 courant, shaders compilés, programme lié/validé, image présentée |
| Trois cycles Home/reprise | Trois pauses et reprises, même PID, recréation du contexte et du triangle à chaque reprise |
| Fenêtre Android | Destruction et création de nouvelles fenêtres réellement observées pendant les cycles |
| Suspension | Compteur de présentations inchangé pendant chaque intervalle suspendu de 1,5 seconde ; aucun frame entre pause et reprise dans l'ensemble du journal |
| Inactivité au premier plan | Aucune nouvelle présentation pendant 2 secondes, 0 tick CPU de processus ajouté sur l'intervalle |
| Redimensionnement | `wm size 1080x2340`, callback `onNativeWindowResized`, surface EGL passant de 3120×1440 à 2340×1080, triangle visible |
| Restauration | `wm size reset`, surface à nouveau 3120×1440 et triangle visible |
| Destruction/recréation d'activité | `am start -W -f 0x10008000 -n ...`, `onDestroy` observé puis nouveau triangle |
| Retour et relancement | Pause, nettoyage, nouvelle activité/reprise et triangle présenté |
| Régression phase 1 | Installation, icône réelle dans le tiroir Pixel, C++20, paysage, Home, toucher, Retour et destruction/recréation réussis |
| Surveillance | Aucun signal fatal, exception fatale, CRASH, CRASH_NATIVE ou ANR dans les journaux/historiques consultés |

Sur l'ensemble du test graphique : **6 créations de contexte/surface,
5 nettoyages EGL et 40 présentations**. Le sixième contexte reste actif à
la fin pour afficher le triangle. Les logs montrent les suppressions GL
avec contexte courant avant les libérations EGL. Les fenêtres changent de
taille dans la même activité, sans nouvelle ligne `Native application started`
pendant les deux changements de dimensions.

Les observations CPU en arrière-plan donnent **8, 1 et 1 ticks** pour les
trois intervalles de 1,5 seconde. Elles incluent les threads Android du
processus et les événements de transition ; elles ne signifient pas une
consommation CPU absolument nulle. Le code applicatif n'a aucune boucle
de rendu active et aucun dessin n'est effectué durant ces pauses.

Le changement de résolution est temporaire. Le script mémorise l'override
initial et le restaure dans `finally`, y compris en cas d'échec du scénario.
L'appareil qualifié n'avait pas d'override initial ; `wm size reset` l'a
restauré. Une interruption brutale du processus hôte peut empêcher ce
nettoyage : la commande de restauration doit alors être exécutée manuellement.

Captures ADB originales conservées :

- [triangle.png](evidence/phase-02/triangle.png) : premier rendu du test, 3120×1440.
- [triangle-after-resumes.png](evidence/phase-02/triangle-after-resumes.png) : après les trois reprises.
- [triangle-resized.png](evidence/phase-02/triangle-resized.png) : rendu à 2340×1080.
- [triangle-restored.png](evidence/phase-02/triangle-restored.png) : résolution restaurée.
- [triangle-final.png](evidence/phase-02/triangle-final.png) : après destruction/recréation et Retour.
- [triangle-pilot.png](evidence/phase-02/triangle-pilot.png) : première capture exploratoire.

Les captures initiale, finale et redimensionnée ont été inspectées
visuellement : le triangle possède un sommet bleu, une base rouge/verte,
un dégradé interpolé et un fond sombre. La barre de navigation est celle
d'Android, pas un élément dessiné par Ovirix.

Journaux : [natif/graphique](evidence/phase-02/native-logcat.log),
[processus complet](evidence/phase-02/process-logcat.log),
[buffer crash](evidence/phase-02/crash-logcat.log),
[régression phase 1](evidence/phase-02/regression-phase-01/device-tests.log).

## Erreurs rencontrées et limites

Aucun échec de compilation, de shader, de liaison du programme, de
présentation EGL ou erreur GL n'a été observé dans les scénarios exécutés.
Les journaux complets contiennent deux avertissements système : un chemin
de classloader vide et `InteractionJankMonitor` désactivé faute de
`READ_DEVICE_CONFIG`. Aucun ne provoque d'échec et aucune permission
supplémentaire n'a été ajoutée.

Au premier lancement exploratoire après mise à jour, Android API 37 a
temporairement renvoyé `PackageUpdateActivity` dans la réponse de `am start`.
Ovirix s'est ensuite affiché. Le test final attend explicitement l'activité
Ovirix au premier plan et sa présentation native avant de conclure.

**Non reproduit sur le téléphone :** perte involontaire du contexte par le
pilote (`EGL_CONTEXT_LOST` ou erreur GL de contexte perdu). La destruction
volontaire et la reconstruction du contexte à chaque pause sont validées,
mais elles ne constituent pas un test de cette erreur de pilote. Le chemin
de récupération est implémenté et relu, sans être déclaré validé physiquement.

Les échecs artificiels à chaque étape d'initialisation partielle, les erreurs
de compilation de shader forcées et une fenêtre de taille nulle n'ont pas
été injectés sur le téléphone. Les chemins correspondants ont un nettoyage
explicite ; le rapport ne les présente pas comme des essais matériels réussis.
L'absence de fuite à très longue durée n'a pas été profilée.

La qualification couvre ce Pixel API 37, pages de 4 Kio, sur ces scénarios
courts. Aucun autre GPU, appareil API 21, appareil à pages 16 Kio ou essai de
longue durée n'est qualifié. La mémoire GPU disponible n'a pas été estimée.
Le rendu est statique et ne constitue pas un benchmark de fréquence d'images.

Aucun cube, texture, caméra, monde voxel, gameplay, audio, Vulkan, GKVix ou
framework tiers n'est introduit. Les sources de Vix sont inchangées. Aucun
commit ni push n'a été effectué. Le développement s'arrête à la phase 2.
