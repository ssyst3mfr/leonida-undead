# Machines à atouts

Modèles 3D de `src/perks.h` (Juggernog, Speedcola, Double Tap, Quick Revive) et leurs icônes, données par Théo.

1. `blender -b perk_machines.blend -P tools/perks3d/1_export.py -- <textures> <retouches> <dossier>`
   (`<retouches>` : le caisson rouge redessiné avec « Juggernog » en deux lignes)
2. adaptateur de `tools/boite3d` : `atouts <jeu> <dossier> <sortie>`

Installation : `undead_perk_*.zdr` dans `ZombieMode\boite3d`, `perk_*.png` dans `ZombieMode\ui`.

Noms, logos et icônes viennent d'une autre licence : ils sont dans le zip, jamais dans le dépôt. Sans ces fichiers, le mode
tourne normalement, sans machine à atout.
