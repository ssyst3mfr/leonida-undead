# Boîte mystère 3D

Fabrique `assets/boite3d/undead_box.zdr` et `undead_lid.zdr`, les deux modèles livrés dans `ZombieMode/boite3d`.
Maillages, matières et textures sont faits par ces scripts : aucune forme et aucune image ne viennent du jeu.

1. Dans Blender, dans l'ordre : `1_geo.py`, `2_mats.py`, `3_fix.py`, puis `4_bake.py` une fois par image
   (`X=caisse,couleur,2048` ; `metal`, `rugosite` et `normale` en 1024 ; pareil pour `couvercle`), puis `5_export.py`.
   `UNDEAD_ROOT` = dossier de ce dépôt s'il n'est pas dans `C:/jeu/mods-src/zombie-mode-vh`.
   `marque.png` (le « ? ») est déjà dans `assets/boite3d`.
2. `py tools\boite3d\6_images.py <source>\brut`, puis copier `caisse.mesh` et `couvercle.mesh` dans `<source>`.
3. Prendre les sources d'[OpenSix](https://github.com/mybugga/OpenSix), version `eaaebd9` (GPL-3.0), et y appliquer
   `opensix.patch` (`git apply --ignore-whitespace`).
4. Copier `adaptateur` hors du dépôt, puis dans cette copie :
   `dotnet run -c Release -p:OpenSix=<OpenSix> -- boite <dossier du jeu> <source> <sortie>`

Les étapes 2 à 4, refaites avec des sources neuves, redonnent les deux fichiers livrés à l'octet près.

## Nos changements dans OpenSix (`opensix.patch`, GPL-3.0, 26 décembre 2026)

- `Gta6ObjectModel.cs` : une texture dont le nom finit par `_brut` est déjà au format des cartes de surface du jeu et n'est
  plus convertie ; `SpecularTex2` reçoit une petite texture unie, pour ne demander aucune texture au jeu.
- `CollisionBound.cs` : `Block` et `Group`, pour donner une collision en boîte sans fichier de GTA V.
- `OpenSix.Core.csproj` : ouvre les classes internes à l'adaptateur.

## Ce qui vient du jeu dans les deux fichiers

OpenSix prend à quatre objets du jeu (`mint_chalkboard_bar_03a`, `prop_am_bench_int_08a`, `mint_underbar_sink_01a`,
`prefab_am_generator_03a`) la fiche de leurs shaders : numéros, valeurs de réglage, liste des textures, disposition des
sommets. C'est une partie des 6 464 octets de structure de la caisse et des 3 776 octets de celle du couvercle. Ni maillage,
ni image, ni code de shader. L'adaptateur lit ces fiches et les clés dans le jeu installé ; il n'écrit jamais les clés.
