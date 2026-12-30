[← Retour à la page principale](../README.fr.md) · [English](settings.md)

# Touches et réglages

## Touches

| Touche | Action |
|---|---|
| **F4** | Ouvrir / fermer le menu (modifiable dans `ZombieMode.ini`) |
| **↑ / ↓** | Se déplacer dans le menu |
| **Entrée** / **→** | Valider |
| **Retour arrière** / **←** / **Échap** | Revenir |
| **Inser** | Recharger le mod (ViceHook) |
| Manette | Croix directionnelle, **A** pour valider, **B** pour revenir |

## Réglages

`mods\ZombieMode.ini` (relance le jeu après un changement) :

| Clé | Défaut | Rôle |
|---|---|---|
| `[keys] menu` | `115` | Touche du menu, code de touche Windows (115 = F4) |
| `[game] language` | `en` | `en` anglais, `fr` français, `pt-BR` portugais du Brésil, ou le nom d'un fichier de `ZombieMode\lang` — aussi depuis le menu F4 (**Paramètres** → **Langue**), sans relancer |
| `[world] clear_radius` | `300` | Rayon (m) vidé des PNJ |
| `[world] vehicle_radius` | `1500` | Rayon (m) vidé des véhicules |
| `[game] start_money` | `500` | Argent de départ |
| `[game] hour` | `0` | Heure imposée pendant le mode, `-1` garde celle du jeu |
| `[game] bonus_chance` | `4` | % de chances qu'un zombie tué laisse un bonus |
| `[sound] volume` / `zombie_volume` | `80` / `100` | Volumes |
| `[coop] port` | `27420` | Port UDP utilisé quand tu héberges une partie coop |
| `[player] name` / `character` | | Ton pseudo, et `lucia` ou `jason` (aussi dans **Paramètres**) |

**Zones** — `mods\ZombieMode\zones.txt`, une par ligne : `Nom | x, y, z, cap | rayon | difficulté`. Un nom écrit
`English / Français` suit la langue du menu. La difficulté est `easy` (les zombies
apparaissent à 20–30 m de toi) ou `medium` (14–22 m) ; `easy` si elle manque. Quand tu viens d'une version plus ancienne,
les deux cartes de la v1.5.0 sont ajoutées une fois à la fin de ton fichier ; tes zones restent. Le bouton
**Copier ma position** du menu copie ta position actuelle (`x, y, z, cap`) dans le presse-papiers.

## Traduire le mod

Les textes sont dans `mods\ZombieMode\lang\`, un fichier texte par langue, modifiable par tout le monde :

1. Copie `_english.txt` et donne à la copie le nom de ta langue, par exemple `es.txt`.
2. Écris ton texte après chaque signe `=`. Garde `%s`, `%d` et `%.0f`, dans le même ordre. Une ligne vide reste en anglais.
3. En jeu : **F4** → **Paramètres** → **Langue**. Le fichier est relu à chaque ouverture du menu.

Une mise à jour remplace les fichiers livrés avec le mod : garde tes changements sous un autre nom. Pour partager ta
traduction, envoie le fichier dans une [issue](https://github.com/ssyst3mfr/leonida-undead/issues).

## Sons

Tous les sons sont dans `mods\ZombieMode\sons\`. Pour en remplacer un, mets-y un fichier WAV (PCM 16 bits) du même nom :

| Fichier | Joué quand |
|---|---|
| `zombies\*.wav` | voix des zombies, placées en 3D autour de toi |
| `zombies\cri\*.wav` | cris quand un zombie est tout près |
| `bonus_mort_instantanee.wav`, `bonus_points_doubles.wav`, `bonus_munitions_max.wav`, `bonus_nuke.wav` | un bonus est utilisé |
| `premiere_manche.wav` | début de la première manche (facultatif) |
| `boite_musique.wav` | tu payes la boîte mystère (facultatif ; remplace `boite_ouverture.wav`, environ 6 s) |
| `punch_musique.wav` / `punch_tir.wav` | une arme entre dans le Pack a Punch / une arme améliorée tire (facultatif) |
