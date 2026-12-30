[← Back to the main page](../README.md) · [Français](settings.fr.md)

# Controls and settings

## Controls

| Key | Action |
|---|---|
| **F4** | Open / close the menu (change it in `ZombieMode.ini`) |
| **↑ / ↓** | Move in the menu |
| **Enter** / **→** | Confirm |
| **Backspace** / **←** / **Esc** | Back |
| **Insert** | Reload the mod (ViceHook) |
| Gamepad | D-pad, **A** to confirm, **B** to go back |

## Configuration

`mods\ZombieMode.ini` (restart the game after a change):

| Key | Default | Meaning |
|---|---|---|
| `[keys] menu` | `115` | Menu key, Windows virtual-key code (115 = F4) |
| `[game] language` | `en` | `en` English, `fr` French, `pt-BR` Brazilian Portuguese, or the name of any file in `ZombieMode\lang` — also switchable live from the F4 menu (**Settings** → **Language**) |
| `[world] clear_radius` | `300` | Radius (m) cleared of NPCs |
| `[world] vehicle_radius` | `1500` | Radius (m) cleared of vehicles |
| `[game] start_money` | `500` | Starting money |
| `[game] hour` | `0` | Hour forced during the mode, `-1` keeps the game's |
| `[game] bonus_chance` | `4` | % chance that a kill drops a power-up |
| `[sound] volume` / `zombie_volume` | `80` / `100` | Volumes |
| `[coop] port` | `27420` | UDP port used when you host a co-op game |
| `[player] name` / `character` | | Your nickname and `lucia` or `jason` (also in **Settings**) |

**Zones** — `mods\ZombieMode\zones.txt`, one per line: `Name | x, y, z, heading | radius | difficulty`. A name written
`English / Français` follows the menu's language. Difficulty is `easy` (zombies
spawn 20–30 m from you) or `medium` (14–22 m); `easy` if missing. When you update from an older version, the two maps added
in v1.5.0 are written at the end of your file once; your own zones stay. **Copy my position** in the
menu copies your current `x, y, z, heading` to the clipboard.

## Translate the mod

The texts are in `mods\ZombieMode\lang\`, one text file per language, open to everyone:

1. Copy `_english.txt` and name the copy after your language, for example `es.txt`.
2. Write your text after each `=` sign. Keep `%s`, `%d` and `%.0f` in the same order. An empty line stays in English.
3. In the game: **F4** → **Settings** → **Language**. The file is read again each time you open the menu.

An update replaces the files that come with the mod: save your changes under another name. To share your translation, send
the file in an [issue](https://github.com/ssyst3mfr/leonida-undead/issues).

## Sounds

All sounds are in `mods\ZombieMode\sons\`. To replace one, put a WAV file (PCM 16-bit) with the same name there:

| File | Plays when |
|---|---|
| `zombies\*.wav` | zombie voices, positioned in 3D around you |
| `zombies\cri\*.wav` | screams when a zombie is close |
| `bonus_mort_instantanee.wav`, `bonus_points_doubles.wav`, `bonus_munitions_max.wav`, `bonus_nuke.wav` | a power-up is used |
| `premiere_manche.wav` | first round starts (optional) |
| `boite_musique.wav` | you pay the mystery box (optional; replaces `boite_ouverture.wav`, about 6 s) |
| `punch_musique.wav` / `punch_tir.wav` | a gun goes into the Pack a Punch / an upgraded gun fires (optional) |
