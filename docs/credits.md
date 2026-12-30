[← Back to the main page](../README.md) · [Retour à la page principale](../README.fr.md)

# Credits / Crédits

Leonida Undead stands on the work of these projects — thank you. / Leonida Undead repose sur ces projets — merci.

| Project / Projet | By / Par | Licence | Role / Rôle |
|---|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) | Ethan Aldrich (0x000NULL) · [`larp-support` branch](https://github.com/ACDevkit/vicehook) by ACDevkit | MIT | Script hook, `.asi` loader, overlay, input. The official 0.31.0 is in the zip, unchanged; versions up to 1.5.0 shipped a modified copy |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | ACDevkit & contributors | MIT | Ped creation, weapon give / removal, weapon table |
| [Menyoo DX12](https://github.com/joeplenty/menyoo-dx12) | joeplenty | MIT | Co-op synchronisation (Menyoo Online); the mod menu that inspired the F4 menu; zombie model names; criminal profile lock technique |
| [VicePeds](https://github.com/FrosttysBots/VicePeds) | FrosttysBots | MIT | Adds the mod's 8 zombies to the game when it starts (in the release zip) |
| [vicerpf mod loader](https://github.com/0x000NULL/vicerpf-modloader) | Ethan Aldrich | MIT | Makes the game open the files VicePeds prepares; changed to work with Tequila (in the release zip) |
| [LuzLink](https://github.com/acuteflower/luzlink) | acuteflower | MIT | Co-op synchronisation: how remote players and zombies walk |
| [MinHook](https://github.com/TsudaKageyu/minhook) | Tsuda Kageyu | BSD 2-Clause | Function hooking (inside ViceHook) |
| ScriptHook VI NativeDB | modpapi & contributors | CC BY 4.0 | GTA VI native names and ids |
| [SixNG](https://github.com/holdmysocks/SixNG) | holdmysocks | GPL-3.0 | Extracts the weapon models from your own game for `outils\vrais-modeles.bat` (downloaded on your PC, not shipped) |
| [OpenSix](https://github.com/mybugga/OpenSix) | mybugga | GPL-3.0 | Built the 3D mystery box; its model writer is ported in `arme3d.js` for the 3D weapons |
| VODKA | skuza | — | The runtime this mod is made and tested on |
| VIctory · larp (LarpCity) | their authors | — | Runtimes ViceHook targets |

**Contributors / Contributeurs**

- [Cosatal](https://github.com/Cosatal) — mystery box weapons: one image per box weapon, 12 instead of 8, so the shown weapon matches the weapon you get ([#1](https://github.com/ssyst3mfr/leonida-undead/pull/1)); the images of the 4 new weapons and the release checks ([#2](https://github.com/ssyst3mfr/leonida-undead/pull/2)); the real weapon models rendered on your PC from your own game, `outils\vrais-modeles.bat` ([#3](https://github.com/ssyst3mfr/leonida-undead/pull/3)); the new images in the box during the same game, safe file replacement and the release copy check ([#4](https://github.com/ssyst3mfr/leonida-undead/pull/4)). / armes de la boîte mystère : une image par arme, 12 au lieu de 8, l'arme affichée correspond à l'arme reçue (#1) ; les images des 4 nouvelles armes et les contrôles de release (#2) ; les vrais modèles des armes rendus sur ton PC depuis ton propre jeu (#3) ; les nouvelles images dans la boîte pendant la même partie, le remplacement sûr des fichiers et la vérification de la copie de release (#4).

**Techniques and references / Techniques et références**

- Pictures of the main page: Blender, with models and textures from [Poly Haven](https://polyhaven.com) (CC0), characters from MPFB / MakeHuman and its community
  asset packs, and motions from *The 100STYLE Dataset - Ian Mason* (CC BY 4.0).
- 3D mystery box: signed distance functions, smooth unions and fractal noise from [Inigo Quilez's articles](https://iquilezles.org/articles/);
  Henyey–Greenstein phase function for the light in the fog; Möller–Trumbore ray–triangle test with a BVH for local weapon models; [ACES filmic curve fit](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/) by Krzysztof Narkowicz.
- Interface images (`tools/uibake.cpp`): Perlin noise, fractal Brownian motion and domain warping, also after
  [Inigo Quilez's articles](https://iquilezles.org/articles/); text drawn with DirectWrite glyph outlines. The look is inspired
  by classic zombie-survival lobbies; no image, font file or code was taken from any game.
- Co-op: UDP, UPnP Internet Gateway Device (SSDP discovery, `AddPortMapping`), Crockford Base32 for the invite codes.
  No server, no third-party service.
- Synthesised sounds: Schroeder reverberator (M. R. Schroeder, 1962), band-pass filter from Robert Bristow-Johnson's *Audio EQ Cookbook*.
- Microsoft Direct2D, DirectWrite, WIC, XAudio2, X3DAudio, Media Foundation · Node.js · Python, NumPy, Pillow.
- Fonts: Bahnschrift, Georgia, Impact, Segoe UI, Ink Free (Windows system fonts, not redistributed).

Licence: [GPL-3.0](../LICENSE). You can share and modify the mod, but a published modified version must stay under GPL-3.0, give
its full source code, keep the copyright notices and say that it was changed. Versions up to v1.6.0 were released under MIT. /
Licence : [GPL-3.0](../LICENSE). Tu peux partager et modifier le mod, mais une version modifiée publiée doit rester en GPL-3.0,
donner tout son code source, garder les mentions de copyright et dire qu'elle a été modifiée. Jusqu'à la v1.6.0, le mod était sous MIT.
