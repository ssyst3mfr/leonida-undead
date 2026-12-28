# undead_punch.zdr

Modèle 3D de la machine Pack a Punch (`src/punch.h`), fait à partir du `punch.glb` fourni par Théo :

1. `blender -b --factory-startup -P tools/punch3d/1_export.py -- <punch.glb> <dossier>`
2. adaptateur de `tools/boite3d` : `machine <jeu> <dossier> <sortie>`

Sa texture reprend une photo de la machine d'une autre licence. Ce fichier est donc dans le zip, jamais dans le dépôt : sans lui,
le mode tourne normalement, sans machine.
