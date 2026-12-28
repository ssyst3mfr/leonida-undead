# Carte construite par le mod (« Test Room »)

Neuf morceaux : dalle 22 x 18 m, murs de 4 m et 12 m, tuyaux, encadrement de passage, pilier, caisses, néon, banc. Maillages et
textures faits par nous.

1. `py tools\carte3d\1_pieces.py <source>`
2. adaptateur de `tools/boite3d` : `carte <jeu> <source> <sortie>`
3. aperçu : `box3dgametest.exe` écrit `build\plan.txt`, puis `blender -b -P tools\carte3d\2_apercu.py -- <source> build\plan.txt <images>`

Installation : `undead_map_*.zdr` dans `ZombieMode\boite3d`. Le plan est un dessin en texte dans `src/skyplan.h` : murs, sol,
lampes, apparitions et chemins des zombies en sont tirés ; le décor est la liste `kDecor`, et ce qui barre le passage entre
aussi dans les chemins. `make_release.py` livre ces fichiers.
