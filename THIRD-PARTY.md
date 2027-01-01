# Third-party material / Code et données de tiers

Leonida Undead, Copyright (c) 2026 ssyst3mfr and contributors, is distributed under GPL-3.0-only (see `LICENSE`).
Versions up to v1.6.0 were released under MIT; that text and notice stay in `third_party/LICENSE-LeonidaUndead-MIT`.
Source code: https://github.com/ssyst3mfr/leonida-undead

Sound files that are not made by the `tools/make_*sounds*.py` scripts (zombie voices, power-up voices, first-round music) are not ours and
are not covered by the GPL licence of the mod. They are in the release zip and in `assets/sons` of this repository.

The names, logos and look of the perk and Pack a Punch machines belong to their owner (Activision), who has no link with this fan-made mod and did
not approve it. Their models and sounds are only in the release zip, are not covered by its GPL licence, and the mode runs without them.

These files were renamed on 2027-01-01. The new names are only file names: the content and its origin are the same.

| File now | File before | What it is | Origin |
|---|---|---|---|
| `sons/start_music.wav` | `premiere_manche.wav` | Music of the first round | Third party, author and licence not known |
| `sons/zombies/zombie_voice_01.wav` to `zombie_voice_29.wav` | `1_oUmmQWd.wav`, `2_sCepn0G.wav`... | Zombie voices | Third party, authors and licences not known |
| `sons/zombies/cri/zombie_scream_01.wav` | `zombies-yell.wav` | Scream of a close zombie | Third party, author and licence not known |
| `boite3d/undead_machine_ironheart.zdr`, `ui/perk_ironheart.png` | `undead_perk_juggernog.zdr`, `perk_juggernog.png` | Juggernog machine and icon | Name, logo and look: Call of Duty (Activision) |
| `boite3d/undead_machine_swiftload.zdr`, `ui/perk_swiftload.png` | `undead_perk_speedcola.zdr`, `perk_speedcola.png` | Speed Cola machine and icon | Name, logo and look: Call of Duty (Activision) |
| `boite3d/undead_machine_hardhitter.zdr`, `ui/perk_hardhitter.png` | `undead_perk_doubletap.zdr`, `perk_doubletap.png` | Double Tap machine and icon | Name, logo and look: Call of Duty (Activision) |
| `boite3d/undead_machine_lifeline.zdr`, `ui/perk_lifeline.png` | `undead_perk_quickrevive.zdr`, `perk_quickrevive.png` | Quick Revive machine and icon | Name, logo and look: Call of Duty (Activision) |
| `boite3d/undead_machine_gunforge.zdr` | `undead_punch.zdr` | Pack a Punch machine | Name, logo and look: Call of Duty (Activision) |
| `Custom Characters/LU Hound.character` | `LU Chien.character` | Dog of the special rounds, **in the release zip** (not in this repository) | Reworked from "Call of Duty Zombies: Zombie Dog" by TheShibeLord (Sketchfab, listed as CC BY 4.0). According to the author of this mod, that model is a fan-made original creation, only inspired by Call of Duty and not taken from the game |

It ships or uses the following, each under its own licence.

The release zip also has the official, unchanged `ViceHook.dll` 0.31.0 in `ViceHook (optional - facultatif)`, with its own
`LICENSE` and `NOTICE.md` next to it (MIT; `NOTICE.md` has MinHook's BSD licence in full).

In the release zip, the licence texts of everything compiled into the mod are in the `licenses/` folder: ViceHook's SDK
(`ViceHook-LICENSE.txt`, `ViceHook-NOTICE.md`), Kerosene (`Kerosene-LICENSE.txt`), Menyoo DX12 (`MenyooDX12-LICENSE.txt`),
LuzLink (`LuzLink-LICENSE.txt`), VISE (`VISE-LICENSE.txt`) and the GTA VI NativeDB
(`NativeDB-LICENSE.txt`).

| What | Author / source | Licence | Used for |
|---|---|---|---|
| **ViceHook** | Ethan Aldrich ([0x000NULL/vicehook](https://github.com/0x000NULL/vicehook)), `larp-support` branch by [ACDevkit/vicehook](https://github.com/ACDevkit/vicehook) | MIT — `third_party/vicehook/LICENSE`, notices in `third_party/vicehook/NOTICE.md` | Script hook and `.asi` loader, native calls, overlay, input. Since the version after 1.5.0 the zip has the official 0.31.0, unchanged and optional. Its SDK headers are compiled into the mod. |
| **Kerosene** | [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT — `third_party/LICENSE-Kerosene` | Ped creation sequence, weapon give / removal method, weapon table (`src/weapons_table.inc`). |
| **MinHook** | Tsuda Kageyu, [TsudaKageyu/minhook](https://github.com/TsudaKageyu/minhook) | BSD 2-Clause — `third_party/minhook/LICENSE.txt` | Function hooks inside ViceHook. |
| **GTA VI NativeDB** | [ScriptHook VI](https://github.com/modpapi/scripthook-vi) | CC BY 4.0 | Native names and ids (through ViceHook's `natives.h`). |
| **Menyoo DX12** | [joeplenty/menyoo-dx12](https://github.com/joeplenty/menyoo-dx12) | MIT — `third_party/LICENSE-MenyooDX12` | Co-op synchronisation since 1.7.0 (`src/sync.h`): sender clock, adaptive playout delay, snapshot buffer and curve, ported to C++ from Menyoo Online's `sync_math.rs`. Also: mod menu that inspired the F4 menu; zombie model names list; where the game keeps the criminal profile (temperament) lock. |
| **LuzLink** | acuteflower ([acuteflower/luzlink](https://github.com/acuteflower/luzlink)) | MIT — `third_party/LICENSE-LuzLink` | Co-op synchronisation since 1.7.0 (`src/sync.h`, `src/zombie.cpp`): distance correction and walking a remote body with the game's own movement task. Ideas for the invite code, UPnP and the two kinds of messages (`src/net.h`). |
| **OpenSix** | [mybugga/OpenSix](https://github.com/mybugga/OpenSix), version `eaaebd9` | GPL-3.0 (same text as `LICENSE`) | Built the two models of the 3D mystery box (`ZombieMode/boite3d/*.zdr`) from our own meshes and textures. Not included; our changes to it are in `tools/boite3d/opensix.patch`. Its writing of model files is ported to JavaScript in `tools/box-render/arme3d.js`, which makes the 3D weapons on the player's PC from their own game. |
| **OpenSix**, map maker | same as above | GPL-3.0 | `tools/convertisseur` (`Map maker/map-maker.html` in the zip): its writing of model files, ported to JavaScript, turns a Blender export into a custom map. |
| **OpenSix**, zombie animations | same as above | GPL-3.0 | `tools/anims3d/zcd.py`: its writing of animation files (after the GTA-6-Webshooters converter, GPL-3.0), ported to Python, makes `ZombieMode/anims/undead_anims.zcd` from our own walk, run and attack. The parameters of the native that plays them (`src/zanims.h`) come from OpenSix and VISE. |
| **VISE** | letilav0 ([letilav0/VISE](https://github.com/letilav0/VISE)) | MIT — `third_party/LICENSE-VISE` | 3D mystery box: how to make the game load a model file from the mod's folder (after `plugins/vise-vfs/src/stream_hook.cpp`). |
| **VicePeds** 1.0.6 | FrosttysBots ([FrosttysBots/VicePeds](https://github.com/FrosttysBots/VicePeds)) | MIT — `third_party/custom-characters` | In the release zip: `CustomCharacters.dll`, unchanged, and `Custom Characters/loader/CustomCharacters.exe`, **changed** since v2.6.0 (it also accepts dog models). They add the mod's 8 zombies and its dog to the game when it starts. Its tools also wrote the `.character` files, from our own Blender models. |
| **vicerpf mod loader** | Ethan Aldrich ([0x000NULL/vicerpf-modloader](https://github.com/0x000NULL/vicerpf-modloader)) | MIT — `third_party/custom-characters` | In the release zip as `vicerpf_mods.dll`, **changed**: it also finds the game under Tequila (`vicerpf_mods.patch`). |
| **LarpFPV** | [Printathan/LarpFPV](https://github.com/Printathan/LarpFPV) | GPL-3.0 (same text as `LICENSE`) | 3D mystery box: notes on the header of a loose model file (`tools/zdr/loose-rsc8.md`). No code or file copied. |

## The ViceHook copy shipped up to v1.5.0

Up to v1.5.0 the zip had its own `ViceHook.dll`, built from `third_party/vicehook`. The mod now runs on the official
ViceHook and draws its letter-spaced text itself; it still works if that old copy is in the `mods` folder. The sources
stay here because `tools/menutest.cpp` draws with them. What they changed:

`third_party/vicehook/src/core.cpp` calls the optional `ViceHookOnLoad` export after loading a plugin, outside the Windows loader lock.

`third_party/vicehook/src/overlay.cpp` and `sdk/inc/main.h` add:

- `drawImageAdd(texture, x, y, w, h, tint)`: additive, tinted image drawing (light layers of the mystery box), blended on the CPU into the overlay picture;
- `preloadTextures(ids, n)` / `releaseTexture(id)`: decode textures ahead of time on a worker thread, free them after a game;
- font 5 (Georgia) for `drawTextFont`;
- fonts 6 to 10 (Bahnschrift condensed light / semi-bold / regular, Segoe UI Black, Ink Free);
- `drawTextEx(text, x, y, size, rgba, align, font, tracking)`: text with letter spacing (DirectWrite text layout);
- `measureText(text, size, font, tracking)`: width of a text, to place the interface.

## Runtime (not included, except ViceHook)

- [VODKA](https://github.com/skuza-oss/vodka) by skuza (fork of larp), or another runtime that loads ViceHook ([VIctory](https://github.com/trustno1-coder/VIctory-NVIDIA), LarpCity's larp).
- Microsoft Windows APIs: Direct2D, DirectWrite, Windows Imaging Component, XAudio2, X3DAudio, Media Foundation.
- Fonts Bahnschrift, Georgia, Impact, Segoe UI and Ink Free come with Windows and are not redistributed.
- Co-op: no server and no third-party service. Players connect straight to the host over UDP (port 27420 by default);
  the mod asks the host's own router to open the port with UPnP. Players whose router has no UPnP can use any VPN
  that puts their PCs on one network (for example Radmin VPN, installed by the players themselves): the mod only reads
  the PC's address on it.
- Downloaded on the player's PC by `ZombieMode\outils\vrais-modeles.ps1` (optional, not redistributed):
  [SixNG](https://github.com/holdmysocks/SixNG) v0.49.0 (GPL-3.0) and, if missing, [Node.js](https://nodejs.org) v26.15.0 (MIT).

## References used to make the assets

- Signed distance functions, smooth operations and fractal noise: articles by [Inigo Quilez](https://iquilezles.org/articles/).
- Henyey–Greenstein phase function for the light in the fog (L. G. Henyey, J. L. Greenstein, 1941).
- ACES filmic tone-mapping curve fit by [Krzysztof Narkowicz](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/).
- Schroeder reverberator (M. R. Schroeder, *Natural sounding artificial reverberation*, 1962) and Robert Bristow-Johnson's *Audio EQ Cookbook* band-pass filter, for the synthesised sounds.
- Interface images in `ZombieMode/ui` (backdrop, logo, numbers, icons, brushes, blood edge): drawn by `tools/uibake.cpp`
  with Perlin noise, fractal Brownian motion and domain warping (after Inigo Quilez's articles), Direct2D shapes and
  DirectWrite glyph outlines of the Bahnschrift font. No image or font file is copied; the look is inspired by classic
  zombie-survival game lobbies.
- Tools: [Node.js](https://nodejs.org/) (3D renderer), [Python](https://www.python.org/), [NumPy](https://numpy.org/) and [Pillow](https://python-pillow.org/) (sounds and page images).

## Game

No game code, meshes, textures or sounds are included. The two model files of the 3D mystery box hold a few kilobytes of
shader settings (ids, parameter values, vertex layout) that OpenSix copies from props of the game, because the game needs
them to draw a model; see `tools/boite3d/README.md`. GTA VI, its weapon and brand names are trademarks of Rockstar Games /
Take-Two Interactive. This project is not affiliated with or endorsed by them, nor by the authors of the tools above.
