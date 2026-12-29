[← Back to the main page](../README.md) · [Français](weapons-3d.fr.md)

# 3D weapons of the mystery box

## Real weapon models in the mystery box (automatic)

The release ships weapons built from simple blocks: it cannot contain anything from the game. **You have nothing to
do**: the first time you start the game with the mod, it renders the real weapon models in the background from your
own game (no window, low priority, 2 CPU cores, a few minutes) and builds the 3D weapons that float above the box. When it is
done, a notification tells you; the 3D weapons are there from the next game you start.
The progress is in `mods\ZombieMode\outils\vrais-modeles.log`. After 3 failures it stops trying (delete
`vrais-modeles-2.etat` next to it to try again); `real_models=0` in `ZombieMode.ini` turns it off.

To run it by hand instead, close the game and double-click `mods\ZombieMode\outils\vrais-modeles.bat`.

The script finds your game folder wherever it is: the folder it used last time, the VODKA launcher settings
(in `%APPDATA%\app.skuza.vodka` or next to `vodka-launcher.exe`), the Windows game list, then a search of your drives.
If it still cannot find it, a window asks you to pick the folder, and it is remembered for next time. You can also give it yourself:
`powershell -ExecutionPolicy Bypass -File mods\ZombieMode\outils\vrais-modeles.ps1 -Game "D:\your game folder"`
(the folder that contains `data.rpf`). It downloads, once, into `%LOCALAPPDATA%\LeonidaUndead\outils` (nothing is
installed in Windows, and the SHA-256 of each download is checked):
- the [SixNG](https://github.com/holdmysocks/SixNG) extractor v0.49.0 (GPL-3.0, 28 MB), which reads the 16 weapon
  models from your game into a temporary folder that is deleted at the end;
- a portable [Node.js](https://nodejs.org) v26.15.0 (41 MB), only if `node` is not installed already.

The new images replace `arme_<name>.png` / `arme_<name>_lum.png` in `mods\ZombieMode\boite\`, and the original block
images are copied into `boite\blocs\`. If the game, a model or the render fails, the weapon keeps its block image.
After a mod update (which brings the block images back), the mod renders them again by itself. To undo, copy `boite\blocs\*` back into
`boite\`. The 3D weapons are the 12 `undead_arme_*.zdr` files in `boite3d\` (about 110 MB), and their upgraded colours the 16 `undead_punch_v1_*.zdr` (about 140 MB, wall weapons included); a weapon that has none keeps its image.
These images and models come from the game: keep them for yourself, do not share them.

## What the mod runs on your PC (transparency)

Some antivirus tools and AI assistants flag this feature, and they are right to look closely: a hidden PowerShell
that downloads programs is also what malware does. Here is exactly what happens, so you can check it yourself.

- **What starts:** when the game loads, if the box still has block images or lacks a 3D weapon, `ZombieMode.asi` starts
  `powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File vrais-modeles.ps1 -Auto`
  ([`src/zombie.cpp`](../src/zombie.cpp), `realmodels::start`). It runs with no window, at idle priority, and outside the
  game's process group so it can finish if you quit. `-ExecutionPolicy Bypass` only lets this one unsigned script run;
  it does not change any Windows setting.
- **What it downloads:** only SixNG v0.49.0 from its GitHub release and, if `node` is missing, Node.js v26.15.0 from
  nodejs.org. Both URLs and SHA-256 hashes are fixed in [`vrais-modeles.ps1`](../tools/box-render/vrais-modeles.ps1);
  a file with a different hash is deleted and nothing runs. They go to `%LOCALAPPDATA%\LeonidaUndead\outils`.
- **What it reads:** to find the game, it tries the last folder used, the VODKA launcher settings and the Windows
  game list. Only if all of these fail, it lists **folder names** on your drives (C: to Z:, limited depth and number
  of folders) looking for `data.rpf` ([`vrais-modeles.js`](../tools/box-render/vrais-modeles.js), `findGame`). It does
  not open your files.
- **What it writes:** the 12 weapon images in `ZombieMode\boite\` (originals kept in `boite\blocs\`), the 12 3D weapons in
  `ZombieMode\boite3d\`, a log and a
  failure counter in `ZombieMode\outils\`, and the game path in `%LOCALAPPDATA%\LeonidaUndead\jeu.txt`.
- **What it sends:** nothing. There is no upload, no telemetry, no account. The only network traffic is the two
  downloads above.
- **How to stop it:** set `real_models=0` in `ZombieMode.ini` before the first launch. The mod then never starts
  PowerShell, and the box keeps its block weapons. You can still run `vrais-modeles.bat` yourself later, with a window.
  To remove what it downloaded, delete `%LOCALAPPDATA%\LeonidaUndead`.
