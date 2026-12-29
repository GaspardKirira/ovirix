# Ovirix 0.1.0 — Phase 1 : application Android native

Date : **29 décembre 2026**. Répertoire : `/home/softadastra/gk/ovirix`.
Résultat : **phase 1 validée sur le Pixel 6 Pro physique**, avec l'APK final
décrit ci-dessous. Le développement s'arrête à cette phase.

## Résultat expérimental

- [x] Compilation Android ARM64 en C++20 avec la toolchain officielle NDK.
- [x] APK debug produit et signature vérifiée.
- [x] Bibliothèque native AArch64 présente, aucune bibliothèque x86-64.
- [x] Installation effective sur le Pixel 6 Pro.
- [x] Ovirix visible dans le tiroir du lanceur Pixel.
- [x] Lancement réussi et activité au premier plan en paysage.
- [x] Exécution effective de la preuve C++20 dans le processus Android.
- [x] Démarrage, reprise, pause et destruction observés dans Logcat.
- [x] Aucun crash natif, exception fatale ou ANR observé pendant les scénarios.
- [x] Compilation, inspection, installation et tests documentés et rejouables.

Le script physique final est terminé avec le code **0**. L'application est
laissée active ; son PID lors de la validation finale était **10578**.
Les numéros de processus changent à chaque exécution.

## Dépôt et périmètre

État initial : branche `main`, liée à `origin/main`, commit
`301772d` (`Initial commit`), arbre propre, seulement `LICENSE` et `README.md`.
Tous les fichiers du projet et les preuves de cette phase sont dans Ovirix.
Le NDK de la phase 0 est seulement référencé, jamais recopié ni modifié.
Aucun développement GKVix, modification des sources Vix, commit ou push.

L'application n'a aucune source Java ou Kotlin. Elle utilise la classe
Android système `android.app.NativeActivity`, qui charge `libovirix.so`
et appelle `ANativeActivity_onCreate`, exporté en C depuis une source C++20.
Les callbacks s'exécutent sur le thread principal Android. La file d'entrée
est attachée au looper système et vidée avec acquittement des événements,
pour que les entrées tactiles et Retour ne restent pas bloquées.

Il n'y a aucun moteur, framework de jeu tiers, boucle de jeu ou de rendu,
appel OpenGL ES/EGL, monde voxel, gameplay, réseau ou abstraction future.
La fenêtre est vide et le code natif ne dessine aucun pixel. L'icône du
lanceur est une simple ressource vectorielle Android.

## Environnement effectivement utilisé

Preuve : [environment.log](evidence/phase-01/environment.log).

| Élément | Version / emplacement |
| --- | --- |
| Hôte | Linux x86-64, noyau `7.0.0-44-generic` |
| Java / javac | OpenJDK `21.0.13.1`, `/usr/lib/jvm/java-21-openjdk-amd64` |
| Gradle utilisé | `9.5.0`, distribution déjà en cache, puis `./gradlew` |
| Gradle sur le PATH | Snap `8.14.8`, identifié mais non utilisé pour construire |
| Android Gradle Plugin | `9.3.1`, déjà présent dans le cache Gradle |
| SDK Android | `/home/softadastra/Android/Sdk` |
| Plateforme de compilation | `android-36`, révision 2 |
| Autres plateformes présentes | `android-35` et `android-37.0`, révision 2 |
| Build Tools utilisés | `36.0.0` ; `35.0.0` et `35.0.1` également présents |
| NDK | r27c, `27.2.12479018`, `/home/softadastra/gk/gkvix/experiments/android-ndk/android-ndk-r27c` |
| Compilateur NDK | Clang `18.0.3`, build Android `12470979` |
| CMake | `/usr/bin/cmake`, `3.28.3` |
| Ninja | `/usr/bin/ninja`, `1.11.1` |
| Vix facultatif | `3.0.2`, `/home/softadastra/.local/bin/vix` |
| ADB utilisé | SDK `37.0.3-16887417`, protocole `1.0.41` |
| Autre ADB identifié | `/usr/bin/adb`, `34.0.4-debian`, non utilisé pour les essais |
| Python des vérifications | `3.9.9`, uniquement bibliothèque standard |
| Téléphone | Pixel 6 Pro (`raven`), série `21251FDEE003KB`, état ADB `device` |
| Système du téléphone | API `37`, ABI `arm64-v8a`, pages mémoire de `4096` octets |

AGP 9.3 demande Gradle 9.5.0, Build Tools 36.0.0 et JDK 17 minimum :
[compatibilité officielle](https://developer.android.com/build/releases/agp-9-3-0-release-notes).
JDK 21 et le NDK r27c explicitement sélectionné ont été validés par la
compilation et l'exécution décrites ici. Aucun numéro de version n'est déduit
d'un exemple sans vérification locale.

Le SDK, CMake, Ninja, Java, le NDK et Gradle ont été réutilisés.
La résolution initiale hors ligne a révélé des entrées manquantes pour
`kotlin-gradle-plugin` et `kotlin-gradle-plugin-api` **2.2.10**, dépendances
transitives d'AGP. Ce besoin a été signalé avant téléchargement par Gradle.
Aucun SDK, NDK ou outil système supplémentaire n'a été installé.

AGP active Kotlin par défaut. `enableKotlin=false` le désactive dans ce
module C++ et retire sa dépendance automatique à la bibliothèque standard :
[configuration officielle](https://developer.android.com/build/migrate-to-built-in-kotlin).
Le graphe `debugRuntimeClasspath` final est vide :
[runtime-dependencies.log](evidence/phase-01/runtime-dependencies.log).

## Fichiers du projet

`README.md` a été enrichi ; `LICENSE` est inchangé. Structure des fichiers
sources, configurations, scripts et preuves conservés :

```text
ovirix/
├── .gitignore
├── LICENSE
├── README.md
├── CMakeLists.txt
├── settings.gradle
├── build.gradle
├── gradle.properties
├── gradlew
├── gradlew.bat
├── gradle/wrapper/
│   ├── gradle-wrapper.jar
│   └── gradle-wrapper.properties
├── local.properties.example
├── app/
│   ├── build.gradle
│   └── src/main/
│       ├── AndroidManifest.xml
│       ├── cpp/native_activity.cpp
│       └── res/
│           ├── drawable/ic_launcher.xml
│           └── values/strings.xml
├── scripts/
│   ├── inspect_apk.py
│   └── verify_phase1.py
└── docs/reports/
    ├── phase-01.md
    └── evidence/phase-01/
        ├── environment.log
        ├── wrapper.log
        ├── build.log
        ├── apk-inspection.log
        ├── runtime-dependencies.log
        ├── vix-cmake.log
        ├── device-tests.log
        ├── launcher-ovirix.txt
        ├── native-logcat.log
        ├── crash-logcat.log
        └── attempts/
            ├── build-initial-apk.log
            ├── device-tests-initial-apk.log
            ├── device-tests-initial.log
            ├── device-tests-second.log
            ├── device-tests-third.log
            └── device-tests-landscape-gestures.log
```

Fichiers locaux/générés, ignorés par Git : `local.properties`, `.gradle/`,
`.vix/`, `app/.cxx/`, `app/build/`, `build/`. Les clés et APK sont également
ignorés. `local.properties` contient les chemins SDK/CMake/NDK du modèle ;
aucune clé n'est copiée dans le dépôt.

## Configuration et compilation

Application **Ovirix**, ID provisoire `com.gaspardkirira.ovirix`, version
`0.1.0`, code `1`, ABI unique `arm64-v8a`, `minSdk=21`, `targetSdk=35`,
`compileSdk=36`, orientation `landscape`. Aucune permission déclarée.
Le target 35 suffit à cette qualification ; aucune API 36/37 n'est utilisée.

CMake exige Android ARM64, C++20 sans extensions et lie seulement les API
Android et Logcat. Gradle transmet `ANDROID_STL=c++_static` et
`ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON` à la toolchain officielle du NDK.
Les commandes effectives contiennent `--target=aarch64-none-linux-android21`
et `-std=c++20` ; elles sont copiées dans le journal d'inspection.

Depuis `/home/softadastra/gk/ovirix` :

```sh
cp local.properties.example local.properties  # à adapter sur un autre hôte
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
./gradlew --no-daemon --console=plain :app:assembleDebug

# Construction finale réellement effectuée, avec les caches disponibles :
./gradlew --offline --no-daemon --console=plain clean :app:assembleDebug
```

Résultat final : **BUILD SUCCESSFUL**, 39 tâches exécutées, 29 secondes :
[build.log](evidence/phase-01/build.log).

Le Wrapper officiel a été généré avec le Gradle 9.5.0 déjà disponible,
`wrapper --gradle-version 9.5.0 --distribution-type bin`, et l'option
`--gradle-distribution-sha256-sum` avec l'empreinte obtenue depuis le
[fichier officiel Gradle](https://services.gradle.org/distributions/gradle-9.5.0-bin.zip.sha256) :

```text
553c78f50dafcd54d65b9a444649057857469edf836431389695608536d6b746
```

Le Wrapper, son JAR, ses scripts et son checksum sont conservés dans le
projet. [wrapper.log](evidence/phase-01/wrapper.log).

Le même `CMakeLists.txt` a aussi été compilé avec succès par **Vix + CMake
externe**, en passant la toolchain, ABI, API 21 et runtime statique avec
`-m`. L'ELF Vix a été contrôlé AArch64 :
[vix-cmake.log](evidence/phase-01/vix-cmake.log).
La commande complète est dans le [README](../../README.md#cmake-autonome-et-vix-facultatif).
Vix ne produit ni ne signe l'APK ; son moteur natif n'est jamais utilisé.

## APK final et contrôles

Chemin :

```text
/home/softadastra/gk/ovirix/app/build/outputs/apk/debug/app-debug.apk
```

Taille : **51 239 octets**. SHA-256 de l'APK effectivement inspecté et installé :

```text
a1ef2fa484eb4fb5f956b477a35096c3a9d5aa4d302ca0a52485b81f4196bab5
```

Inspection rejouable :

```sh
python3 scripts/inspect_apk.py --sdk "$HOME/Android/Sdk" \
  --ndk "$HOME/gk/gkvix/experiments/android-ndk/android-ndk-r27c"
```

Résultats : seule entrée native `lib/arm64-v8a/libovirix.so`, ELF64
`DYN`, machine **AArch64**, symbole `ANativeActivity_onCreate` exporté.
Aucune bibliothèque native x86/x86-64, EGL, GLES ou Vix. Dépendances ELF :
`libandroid.so`, `liblog.so`, `libm.so`, `libdl.so`, `libc.so`.

`apksigner verify --verbose --print-certs` retourne 0 et confirme les schémas
v1 et v2 ; certificat `C=US, O=Android, CN=Android Debug`. La clé debug déjà
présente dans `~/.android/debug.keystore` est utilisée par Gradle.
Il s'agit d'une signature de développement, pas de publication.

`aapt dump badging` confirme nom, ID, version, activité de lancement, SDK
minimum 21, cible 35 et ABI ARM64. `aapt dump permissions` ne montre aucune
permission. `zipalign -c -P 16 -v 4` réussit et les segments ELF sont alignés
sur `0x4000`. Ces contrôles ne remplacent pas un essai sur appareil à pages
16 Kio. Preuves et commandes détaillées :
[apk-inspection.log](evidence/phase-01/apk-inspection.log).

## Installation et essais physiques

Commandes centrales réellement exécutées :

```sh
export ADB="$HOME/Android/Sdk/platform-tools/adb"
export OVIRIX_SERIAL=21251FDEE003KB
"$ADB" devices -l
"$ADB" -s "$OVIRIX_SERIAL" install -r app/build/outputs/apk/debug/app-debug.apk
"$ADB" -s "$OVIRIX_SERIAL" shell am start -W \
  -n com.gaspardkirira.ovirix/android.app.NativeActivity
"$ADB" -s "$OVIRIX_SERIAL" shell pidof com.gaspardkirira.ovirix

# Rejeu de tous les scénarios, installation comprise :
python3 scripts/verify_phase1.py --adb "$ADB" --serial "$OVIRIX_SERIAL"
```

| Scénario | Observation finale |
| --- | --- |
| Appareil | Pixel autorisé, API 37, ABI ARM64 |
| Installation | `Success` |
| Lanceur | résolution MAIN/LAUNCHER et nœud UI réel `Ovirix`, visible et cliquable dans le tiroir Pixel |
| Démarrage | `Status: ok`, chargement natif, preuve C++20 `PASS`, PID 10578 |
| Home puis reprise | `paused` puis `resumed`, même PID |
| Toucher puis Retour/reprise | commandes d'entrée exécutées, pause et nouvelle reprise sans blocage |
| Destruction/recréation | `am start -W -f 0x10008000 -n ...`, nouveaux messages `started` et `destroyed` après la commande |
| État final | Ovirix `topResumedActivity`, focus de fenêtre Ovirix, configuration `land`, processus toujours actif après 6 secondes d'observation supplémentaires |
| Crash / erreur fatale | aucun signal fatal ou exception fatale dans le buffer crash des PID testés ; aucun CRASH, CRASH_NATIVE ou ANR dans l'historique des sorties |

Le script prend les dimensions courantes de l'écran, fait défiler le tiroir
jusqu'à Ovirix et conserve seulement son nœud UI dans
[launcher-ovirix.txt](evidence/phase-01/launcher-ovirix.txt).
Les commandes, sorties et codes de retour sont dans
[device-tests.log](evidence/phase-01/device-tests.log).

Preuve native capturée à **14:40:11–14:40:19**, heure du téléphone :

```text
I Ovirix : Native application started
I Ovirix : C++20 proof: __cplusplus=202002; sdk=37; span_sum=43; expected=43; consteval_base=6; PASS
I Ovirix : Native application resumed
I Ovirix : Native application paused
I Ovirix : Native application resumed
...
I Ovirix : Native application destroyed
```

Le calcul reçoit `sdkVersion=37` depuis `ANativeActivity` à l'exécution,
parcourt un `std::span` de `{37, 1, 2, 3}` et compare **43** à `37 + 6`.
Le **6** est obtenu par une fonction `consteval` ; un `static_assert` exige
également C++20. La preuve n'est donc pas un simple message constant de
réussite. Journaux complets : [native-logcat.log](evidence/phase-01/native-logcat.log),
[crash-logcat.log](evidence/phase-01/crash-logcat.log).

## Ajustements et limites

Les premières tentatives du script ont nécessité un défilement du tiroir,
un échappement correct du format de date dans `adb shell`, le remplacement
de l'option non reconnue `--activity-new-task` par les flags Intent
`-f 0x10008000`, puis l'utilisation des dimensions logiques après rotation.
Ces échecs du dispositif de test sont archivés dans `attempts/`. Ils n'ont
pas nécessité de modifier les sources natives. Le rejeu final réussit.

Le premier APK incluait automatiquement Kotlin. Après désactivation du
support dans le module, une construction propre a réduit l'APK de
889 062 à 51 239 octets. Les deux DEX finaux contiennent du code généré par
AGP (classes de ressources et stubs système), sans source JVM applicative ;
`android:hasCode=false` reste déclaré. Ils ne constituent pas une entrée
Java/Kotlin pour Ovirix.

La qualification porte sur un seul Pixel 6 Pro API 37, pages 4 Kio, pendant
les scénarios consignés. La compatibilité physique API 21, les appareils
16 Kio, les autres lanceurs et la stabilité de longue durée ne sont pas
qualifiés. Le script UI suppose le lanceur Pixel et un écran déverrouillé.
L'application elle-même n'a pas besoin de connexion réseau ; préparer les
caches de construction peut en nécessiter une sur une nouvelle machine.

Android ne garantit pas `onDestroy` lors d'un arrêt forcé ou de la mort du
processus. Les callbacks observés proviennent de transitions d'activité
réelles ; `force-stop` sert seulement à préparer un démarrage à froid.
L'écran vide est volontaire. Aucune phase suivante n'a été implémentée.
