# Textures naturelles originales — Ovirix

54 images RGBA32×32 :18 bases et3 variantes. Douze matériaux naturels distincts,
avec dessus/flanc/dessous de l'herbe et de la neige, plus les ressources minimales
de bois/feuilles conservées. Aucun pixel ou motif n'est extrait des références.
Le code original `app/src/main/cpp/terrain_textures.cpp` est la source canonique ;
le moteur transfère ces mêmes pixels dans un tableau de textures avec mipmaps.
Les PNG sont des références consultables, sans ajouter de décodeur PNG au jeu.

Depuis la racine : `python3 scripts/export_terrain_textures.py`.
Les noms `*_v1.png` à `*_v3.png` identifient les variantes. Une image couvre
la face d'un voxel d'environ1m. La licence du dépôt s'applique aux ressources
originales produites par ce code.

L'export C++ parcourt les lignes de texels de31 à0 : la première ligne du PNG
correspond au haut de la face OpenGL. Un visualiseur PNG présente ainsi les
bandes d'herbe ou de neige en haut, comme les UV du mesh dans le jeu. Cette
conversion d'orientation conserve les valeurs des pixels canoniques.

Pour le paysage lointain, le moteur moyenne ces mêmes pixels et leurs variantes,
inclut les flancs selon la pente, puis filtre les couleurs sur le relief.
Les détails 32² restent échantillonnés avec mipmaps dans la zone voxel proche.
