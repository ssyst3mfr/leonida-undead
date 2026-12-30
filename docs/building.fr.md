[← Retour à la page principale](../README.fr.md) · [English](building.md)

# Compiler soi-même

**Vérifier une version.** Depuis la v2.4.2, GitHub compile `ZombieMode.asi` à partir de ce code ([build.yml](../.github/workflows/build.yml))
et signe une preuve de son origine. Avec le [GitHub CLI](https://cli.github.com) :

```powershell
gh attestation verify ZombieMode.asi -R ssyst3mfr/leonida-undead
```

La preuve couvre seulement `ZombieMode.asi`, pas les autres fichiers du zip ni `LeonidaUndead-Setup.exe`.

Il faut Visual Studio 2022 Build Tools (C++). Lance `build.bat` : il produit `build\ZombieMode.asi`
et les outils : `build\uibake.exe assets\ui` refait toutes les images de l'interface,
`build\menutest.exe <dossier>` dessine le menu et le HUD dans des PNG sans le jeu, `build\introtest.exe` vérifie la trajectoire de la caméra d'introduction, `build\nettest.exe` teste le réseau
de la coop sur ton PC. Les images des armes se refont avec `tools\box-render\render.js`, les anciens panneaux de la page
avec `py tools\make_readme_images.py` (voir la [page anglaise](building.md)).

**Vrais modèles d'armes (en local seulement).** Les armes de la boîte peuvent être rendues à partir des maillages
de ta propre copie du jeu. Ces maillages et les images faites avec restent sur ta machine : ne les commite pas, ne
les partage pas, ne les mets pas dans une release (`assets/game-models/` et `assets/boite-models/` sont ignorés par
git, et `make_release.py` / `make_readme_images.py` refusent ces images).

1. Exporte un OBJ par arme (Y vers le haut) dans `assets\game-models\` : `pistolet.obj`, `revolver.obj`, `pm.obj`,
   `pompe.obj`, `assaut.obj`, `precision.obj`, `mitrailleuse.obj`, `roquettes.obj`, `pistolet_es9.obj`, `akulus.obj`,
   `assaut_kz59.obj`, `precision_m306.obj` (modèle attendu : `SIXNG` dans `render.js`, contrôle :
   `node tools\box-render\test\weapons-test.js assets\game-models`). L'extracteur SixNG (GPL-3.0)
   le fait, par exemple `sixng weapon w_pi_klose_01 --game <dossier du jeu> -o assets\game-models\pistolet.obj`
   (`sixng weapon --list` donne les noms). Aucun autre outil n'a été testé.
2. Rendu : `node tools\box-render\render.js assets\boite-models --w 960 --h 540 --weapons --models assets\game-models`.
   Le modèle est cadré automatiquement ; un fichier absent ou illisible redonne l'arme en primitives. Un fichier
   `<nom>.json` facultatif, posé à côté de l'OBJ, règle le cadrage et les matériaux :
   `{ "rot": [rx, ry, rz], "len": 0.45, "auto": false, "mat": { "<regex usemtl>": "metal|poly|wood|olive" } }`.
3. Copie `assets\boite-models\arme_*.png` dans `mods\ZombieMode\boite\` de ton jeu (garde les originaux).

Test du chargeur : `node tools\box-render\test\mesh-test.js` (il crée son propre petit OBJ, aucun fichier du jeu).
Script du joueur (`tools\box-render\vrais-modeles.ps1` / `.js` / `.bat`, livré dans `mods\ZombieMode\outils\` par
`make_release.py`) : `node tools\box-render\test\vrais-modeles-test.js` (faux SixNG et faux jeu, aucun fichier du jeu).
`make_release.py` refuse aussi un dossier `boite\` qui contient un modèle (`.obj`, `.mtl`, `.gltf`, `.glb`,
`<nom>.json`) ou auquel il manque une image `arme_<nom>.png` / `arme_<nom>_lum.png`.
