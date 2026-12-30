# Point de reprise Ovirix — 30 décembre 2026, 05:10

## Mission et limites

Travailler exclusivement dans ce dépôt. Qualifier6, commit/push puis7,8,9,10,
chacun avec tests CPU/Android, rapport, checklist et jalon indépendant.
Arrêt après10, jamais11. Pas d'autorisation intermédiaire à demander.
Vix autre session prioritaire ; aucun processus externe à contrôler.

Branchemain, HEAD/origin/main `25b9ea9` phase5. Remote attendu
`https://github.com/GaspardKirira/ovirix.git`. Aucun commit6/push6 encore.
Titres autorisés :

- 6 : `feat(world): implement and qualify terrain system`
- 7 : `feat(water): implement and qualify hydrographic system`
- 8 : `feat(vegetation): implement and qualify forest system`
- 9 : `feat(geology): implement and qualify material system`
- 10 : `feat(construction): implement and qualify world editing system`

Revoir status/diff/ajouts/suppressions/tests/docs/checklist/ignorés/secrets avant
commit ; remote/branche/destination avant push puis référence distante. Ni
force-push ni reset hard ni branche inutile. Les quatre maquettes7–10 ont été
lues intégralement, leurs87pages rendues examinées ; manifest dans reports/.
Références6/blocs et7images également examinées. Originaux Downloads préservés.
Aucun code7–10 encore intégré : attendre publication6, puis commencer7 sans pause.

## Candidat de publication courant — ne plus reconstruire pendant les essais

APK **320744octets**, SHA256
`6dac2226bc7f73c38a2b32c054b8c0b425dc4b55ad254af440971fcdfe10d9d7`.
`app/build/outputs/apk/debug/app-debug.apk`, archive locale
`build/artifacts/ovirix-phase06-logfix-candidate.apk`.
`candidate.json`, `logfix-candidate.json`, `logfix-source-manifest.json` dans
`docs/reports/evidence/phase-06/`.

Le paquet32Hz mesuré précédemment,320734octets/SHA b3de614a…,
a terminé toute sa campagne : six parcours +offline,1967,911s actives,
6445,491m échantillonnés,1932fenêtres, moyenne31,99955/min31,04FPS ;
20images/9scènes toutes ouvertes et techniquement examinées ; trois reprises
descente et trois caverne, avion/restauration, destruction normale et session
sans test PASS. `pacing32-qualification-summary.json` conserve son SHA exact.
PSS actif281,89..511,70Mio, étatthermique1/2 ; SF32,004presentations/s/min31,
P50/P95/P99=33,258/41,582/41,653ms sur246s, snapshots recouvrants.
Ne pas répéter les parcours ou galeries déjà acquis.

La revue a corrigé une seule chaîne dans voxel_renderer.cpp :
`presentation target=40Hz`→`presentation target=32Hz`. Timer déjà32Hz,
physique120Hz, géographie/shaders/résolution1920×886 inchangés.
`logfix-code-equivalence.json` PASS : mêmes instructions/données/relocations
compilées AVANT liaison, sauf deux octets de texte ; 38autres sources et
ressourcesAPK vérifiées. La liaison réordonne les chaînes et leurs références :
NE PAS prétendre bibliothèques finales identiques octet par octet. Tentative
stricte rejetée conservée `logfix-linked-layout-differences.json`.
Script reproductible `scripts/verify_diagnostic_successor.py` ; commandes de
compilation comparées dans `logfix-object-commands.json`.
Ancien texte source conservé seulement dans build/ et reconstructible depuis
la source courante par le remplacement inverse exact. APK de mesure archivé,
non committé. Les mesures longues gardent leur SHA d'origine ; ne pas les
attribuer comme une nouvelle campagne trente minutes au successeur corrigé.

Builds Gradle/Vix1job et inspection ARM64/signature/alignement/label/permissions
PASS sur le successeur : `logfix-{gradle,repackage,vix,inspection}.log`,
`apk-inspection.log`, `logfix-vix-artifact.json`. Packaging incrémental avait
conservé de l'espace libre ; seules sorties de packaging archivées et recréées,
paquet final320744octets. Aucun changement fonctionnel supplémentaire.
CœurCPU Debug/Release/sanitizers/TSan et ARM64 inchangé déjàPASS :
`volume-final-*`, `android-final-*`, `cross-platform-final.json`.

## Phase6 qualifiée — prochaine action Git puis phase7

Aucun superviseur de tests actif. `logfix-finish-state.json` completed.
`logfix-regression-01` PASS :90,046s/246,656m/412corps,32,00FPS moyens,
minimum31,76,3reprises ; offline45s, destructionnormale, retrait du seul APKtest
et lancementnormal PASS. Identité installée6dac… confirmée, préférences15/0/20
et avion initial0 préservés. `publication-manifest.json` relie explicitement
ces contrôles à la baseline longue sur B3 et à la comparaison du texte corrigé.
Les vingt vues finales, huit images de parcours, deux images de régression et
remises sont réellement examinées ; les128anciennes images ont une revue de
contenu de publication. Une capture recouverte d'une notification personnelle
est EXCLUE, conservée uniquement dans build/private-qualification/ ignoréGit ;
capture propre sans retouche reprise après disparition naturelle.

Checklist95/271 (35,1%), phase6 13/13 PASS technique,7/19phases.
Rapport6 et README finalisés, commandes et comparaison aux maquettes incluses.
Avis artistique/tactile du propriétaire NOT TESTED ; perteGPU involontaire
NON REPRODUITE ; API21/pages16K physiques NON TESTÉS. Aucun100% de la0.1.0.

Avant commit6 : dernière revue status/diff/ajouts/suppressions/tests/docs/
checklist/ignorés/secrets, précontrôle ressources. Script local de revue
`build/review_phase06_publication.py`, manifest source finallogfix.
Ne pas publier APK/build/cache/configlocales/credentials ou la capture privée.
Les preuves brutes, y compris échecs historiques explicitement identifiés,
sont conservées ; environ456MB, aucun fichier>50MiB lors du dernier inventaire.
Commit6 avec le titre exact autorisé, puis pushmain→origin/main,1thread et
pack mémoirebornée, vérifier référence distante et enregistrer le hash/résultat.
Aucun jalon6 committé à05:10. Après succès, commencer7 immédiatement sans
nouvelle autorisation. Ne pas refaire les fondations ou la campagne6.

Phase7 : le PDF exige de qualifier d'abord les domaines et exutoires dérivés
H0, sans sorties artificielles aux bords de tuiles (p14). Développer/tester les
modèles mathématiques sur fixturesCPU avant intégration : PriorityFlood/D8,
plats sans cycles, bassins imbriqués, bilanQ, contrats partagés, budgets et
coordonnées négatives. Aucune solution régionale n'est encore implémentée
ou déclarée validée. Puis eau/rendu/nage/audiooriginal et qualification complète,
commit7/push vérifié, suite8–10. Jamais11.

## Ressources et appareil

Avant CHAQUE charge : scripts/check_resources.py, mémoire/swap/PSI/charge/I/O/
disque/compilateurs ; max2jobs,1encharge, tâches lourdes séquentielles,
nice10/ionice2:7. Reporter sous4Gio ou pagination/pression soutenue. Dernier hôte
12,5Gio disponibles,swap0,PSImémoire0 ; espace de noms limite la visibilitéps.
Ne jamais arrêter/suspendre/tuer les processusVix/autreCodex.

ADB `/home/softadastra/Android/Sdk/platform-tools/adb`, série21251FDEE003KB,
Pixel6Pro/API37, EGL1.5/MaliG78/ES3.2 réels. Gestes InputQueue privée avecACK,
aucun fallbackglobal ; avantlancement Ovirix ou lanceur au repos seulement.
StayAwake15, luminositémode0/20 à préserver. Avion restauréenfinally.
Garde thermique : deux mesures60s d'intervalle, état<=2 ET peauHAL<=43°C ;
arrêt immédiat des chargesOvirix dès3. Ne pas relever ces seuils silencieusement.
Les échecsB6/40Hz au niveau3 restent FAIL, pas transférés au candidat32Hz.
NDKr27c existant réutilisé enlecture ; aucun fichierVix/GKVix modifié.
