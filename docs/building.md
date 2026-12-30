[← Back to the main page](../README.md) · [Français](building.fr.md)

# Building from source

**Check a release.** Since v2.4.2, GitHub builds `ZombieMode.asi` from this source ([build.yml](../.github/workflows/build.yml))
and signs a proof of where it comes from. With the [GitHub CLI](https://cli.github.com):

```powershell
gh attestation verify ZombieMode.asi -R ssyst3mfr/leonida-undead
```

The proof covers `ZombieMode.asi` only, not the other files of the zip nor `LeonidaUndead-Setup.exe`.

Requires Visual Studio 2022 Build Tools (C++ workload). Run `build.bat`: it builds `build\ZombieMode.asi`
(linked against the functions listed in `third_party/vicehook/ViceHook.def`), plus the test tools:

- `build\uibake.exe assets\ui` redraws every interface image (backdrop, logo, numbers, icons…); add a name
  (`bg`, `logo`, `digits`, `brush`, `icons`…) to redraw only that one.
- `build\menutest.exe <folder>` draws the menu and the HUD into PNG files without the game, with the mod's own drawing
  code (copy `assets\ui` to `build\stage\ZombieMode\ui` first). `set MT_W=2560` draws at 2560×1440 and prints the paint time. `set MT_PAGE=1` adds the screens used by the images of this page.
- `build\introtest.exe` checks the path of the intro camera (no jumps, above the roofs, exact return to the game camera).
- `build\synctest.exe` compares the old and new co-op sync on simulated connections.
- `build\nettest.exe` checks the co-op network code on your PC (several players on 127.0.0.1, LAN and VPN addresses).

The two 3D models of the mystery box come from [`tools/boite3d`](../tools/boite3d/README.md). The spare weapon images are rendered
offline by a small signed-distance-field ray marcher (Node.js, multithreaded):

```powershell
node tools\box-render\render.js assets\boite --w 960 --h 540 --weapons
```

On the player's PC, [`arme3d.js`](../tools/box-render/arme3d.js) turns the weapons of their own game into the 3D models above the box.

**Real weapon models (local only).** By default the weapons in the box are built from a few primitives. You can
render them from real meshes exported from your own copy of the game instead. These meshes, and every image rendered
from them, stay on your machine: never commit, share or ship them. `assets/game-models/` and `assets/boite-models/`
are git-ignored, the renderer tags such images, and `tools\make_release.py` / `tools\make_readme_images.py` refuse
them.

1. Export one Wavefront OBJ per weapon (Y-up, any unit, `.mtl` optional) into `assets\game-models\`, named after
   the box weapons (one per weapon the box can give): `pistolet`, `revolver`, `pm`, `pompe`, `assaut`, `precision`,
   `mitrailleuse`, `roquettes`, `pistolet_es9`, `akulus`, `assaut_kz59`, `precision_m306` (`pistolet.obj`…). The game
   model each file must hold is in `SIXNG` in `render.js`; `node tools\box-render\test\weapons-test.js assets\game-models`
   checks the box table, the image names and the exported models agree. The SixNG extractor (GPL-3.0, reads your own install) can do it,
   for example
   `sixng weapon w_pi_klose_01 --game <game folder> -o assets\game-models\pistolet.obj`; `sixng weapon --list`
   lists the weapon names. No other tool was tested.
2. Render: `node tools\box-render\render.js assets\boite-models --w 960 --h 540 --weapons --models assets\game-models`.
   Each model is centred, scaled and turned from its bounding box (longest axis = barrel). A missing or unreadable
   file falls back to the primitive weapon. Optional `<name>.json` beside the OBJ:
   `{ "rot": [rx, ry, rz], "len": 0.45, "auto": false, "mat": { "<usemtl regex>": "metal|poly|wood|olive" } }`.
3. Copy `assets\boite-models\arme_*.png` into your game's `mods\ZombieMode\boite\` (keep a copy of the originals).

Loader test: `node tools\box-render\test\mesh-test.js` (makes its own small OBJ, no game file). The player script
(`tools\box-render\vrais-modeles.ps1` / `.js` / `.bat`, shipped in `mods\ZombieMode\outils\` by `make_release.py`):
`node tools\box-render\test\vrais-modeles-test.js` (fake SixNG and fake game, no game file).
`make_release.py` also refuses a `boite\` folder that holds a model (`.obj`, `.mtl`, `.gltf`, `.glb`, `<name>.json`)
or lacks any `arme_<name>.png` / `arme_<name>_lum.png`.

Sounds: `py tools\make_sounds.py <folder>` (and the two other `make_*_sounds.py`). Release zip: `py tools\make_release.py <installed mods folder> <version>`.

**Main page images.** The four pictures of the main page (`hero.jpg`, `horde.jpg`, `box.jpg`, `blackout-road.jpg`) are Blender renders, not screenshots, with nothing from the game.
The older panels, still used by release notes and mod sites, are made by `tools\make_readme_images.py`:

`py tools\make_readme_images.py` (Python with NumPy and Pillow, Node.js, Chrome or Edge, and `build\menutest.exe`).
The layout is [`tools/readme-images/index.html`](../tools/readme-images/index.html); the 3D scenes are built entirely by code in
[`tools/readme-images/scene`](../tools/readme-images/scene), with no imported model and nothing from the game. Add view names to redo only some of
them, for example `py tools\make_readme_images.py banner hud`.
