[← Retour à la page principale](../README.fr.md) · [English](install.md)

# Installation

## Prérequis

- GTA VI sur PC avec **VODKA** (ou un autre runtime qui charge ViceHook, comme
  VIctory ou le larp de LarpCity), ou [VISE](https://github.com/letilav0/VISE),
  avec **ta propre copie** du jeu.
- [**ViceHook**](https://github.com/0x000NULL/vicehook/releases/latest) 0.31.0 ou plus récent, de 0x000NULL : c'est lui qui charge le mod. La 0.31.0 officielle est dans le zip, pour ceux qui ne l'ont pas encore. Inutile avec VISE, qui a le sien.
- Windows 10 / 11 64 bits.
- Mode histoire, hors ligne. N'utilise jamais de mods en ligne.

## Le plus simple : LeonidaUndead-Setup

Télécharge **`LeonidaUndead-Setup.exe`** depuis la [dernière release](https://github.com/ssyst3mfr/leonida-undead/releases/latest), ferme le jeu, ouvre-le et clique sur **Installer**.
Il trouve ton launcher (VODKA, VIctory, larp, darner, VISE et d'autres, ou un dossier que tu choisis), installe le mod et le met à jour sans toucher à tes
réglages, ajoute les maps perso (**Ajouter une map custom** : `.zip`, `.rar` ou `.7z`), crée les armes 3D de la boîte mystère avant que tu joues, et change les réglages.
Ferme-le quand tu as fini : il ne sert pas pendant le jeu. Windows peut prévenir que le programme est inconnu, car le fichier n'est pas signé.

## À la main

1. Télécharge **`LeonidaUndead-v….zip`** depuis la [dernière release](https://github.com/ssyst3mfr/leonida-undead/releases/latest).
2. **Ferme le jeu.**
3. Ouvre le zip et copie **le contenu de son dossier `mods`** dans le dossier `mods` à côté de `vodka.exe`
   (crée-le s'il n'existe pas).
   - Avec VIctory, le dossier est `%LOCALAPPDATA%\victory\mods`.
4. **Facultatif, seulement si tu n'as pas encore ViceHook :** copie aussi dans `mods` le `ViceHook.dll` du dossier
   `ViceHook (optional - facultatif)` du zip. Si tu as déjà ViceHook 0.31.0 ou plus récent, saute cette étape et garde le tien
   (la première ligne de `mods\ViceHook.log` donne ta version).
5. Lance le jeu et charge ta partie.
6. Appuie sur **F4** et choisis ton pseudo. Le mode est en anglais par défaut : **Settings** → **Language** pour passer en **Français**.
7. **Carte** pour choisir la zone, puis **Lancer**. Bonne chance.

```
vodka\
└─ mods\
   ├─ ViceHook.dll   (le tien, ou celui du zip)
   ├─ ZombieMode.asi
   ├─ ZombieMode.ini
   ├─ CustomCharacters.dll, vicerpf_mods.dll   (mettent les zombies dans le jeu)
   ├─ Custom Characters\   (les 8 zombies)
   └─ ZombieMode\
      ├─ anims\      (marche, course et attaque des zombies)
      ├─ boite\      (images des armes, en attendant les armes 3D)
      ├─ boite3d\    (modèles 3D : boîte mystère, machines, salle de test)
      ├─ custom map\ (les maps que tu ajoutes)
      ├─ maps\       (la grande carte du mod : Backrooms)
      ├─ sons\       (sons)
      ├─ ui\         (images du menu et du HUD)
      └─ zones.txt
```

**Mise à jour depuis la v1.5.0 ou avant :** ces versions apportaient leur propre `ViceHook.dll`. Le mode marche encore
avec, mais le Blackout ne coupe alors que les lumières lointaines. Remplace `mods\ViceHook.dll` par l'officiel du zip.

## Avec VISE

Le même zip marche avec [VISE](https://github.com/letilav0/VISE), qui fait tourner les mods ViceHook avec son propre
`ViceHook.dll` :

1. Copie `ZombieMode.asi`, `ZombieMode.ini` et le dossier `ZombieMode` du dossier `mods` du zip dans le dossier
   `plugins` de VISE (à côté du `.exe` du runner).
2. C'est tout : VISE fournit déjà un `ViceHook.dll`, laisse le dossier `ViceHook (optional - facultatif)` de côté.

Le jeu lui-même (zombies, manches, armes, boîte, sons) est identique sous VISE. L'apparence dépend de la version de VISE :

- **VISE avec la [pull request #281](https://github.com/letilav0/VISE/pull/281)** (une fois acceptée et publiée) : VISE dessine les mods ViceHook comme
  ViceHook, avec les mêmes polices, la même lumière de boîte et les mêmes notifications. Comparés pixel par pixel
  avec ViceHook, le menu et la boîte sont identiques.
- **Versions plus anciennes de VISE** : le menu utilise la police par défaut de VISE, la lumière de la boîte est un
  peu plus douce et les notifications ont le style de VISE, car leur ViceHook n'a ni choix de police ni lumière additive.

Pas encore testé en jeu sous VISE : si quelque chose cloche, ouvre une issue.

## Installer ou mettre à jour en une commande

Ferme le jeu, ouvre **PowerShell**, mets sur la première ligne le dossier qui contient `vodka.exe` (avec VIctory :
`$env:LOCALAPPDATA\victory`), puis colle tout le bloc et appuie sur Entrée. Il télécharge la dernière release et la
copie dans `mods`. Lors d'une mise à jour, ton `ZombieMode.ini` et ton `zones.txt` sont gardés. ViceHook
n'est ajouté que s'il manque ou s'il est plus vieux que la 0.18.0 (l'ancien est alors gardé sous le nom
`ViceHook.dll.bak`).

```powershell
& {
    $vodka = "C:\vodka"   # dossier qui contient vodka.exe
    $ErrorActionPreference = "Stop"
    $ProgressPreference = "SilentlyContinue"   # téléchargement bien plus rapide
    if (Get-Process vodka -ErrorAction SilentlyContinue) { Write-Warning "Ferme le jeu d'abord."; return }
    [Net.ServicePointManager]::SecurityProtocol = "Tls12"
    $rel = Invoke-RestMethod "https://api.github.com/repos/ssyst3mfr/leonida-undead/releases/latest"
    $zip = $rel.assets | Where-Object { $_.name -like "*.zip" } | Select-Object -First 1
    $tmp = Join-Path $env:TEMP "LeonidaUndead-setup"
    if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
    New-Item -ItemType Directory $tmp | Out-Null
    Invoke-WebRequest $zip.browser_download_url -OutFile "$tmp\mod.zip" -UseBasicParsing
    Expand-Archive "$tmp\mod.zip" "$tmp\x"
    $src = (Get-ChildItem "$tmp\x" -Recurse -Directory -Filter mods | Select-Object -First 1).FullName
    $dst = Join-Path $vodka "mods"
    New-Item -ItemType Directory $dst -Force | Out-Null
    foreach ($keep in "ZombieMode.ini", "ZombieMode\zones.txt") {
        if (Test-Path "$dst\$keep") { Remove-Item "$src\$keep" }   # garde tes réglages et tes zones
    }
    Copy-Item "$src\*" $dst -Recurse -Force
    $vh = Join-Path (Split-Path $src) "ViceHook (optional - facultatif)\ViceHook.dll"
    $mine = "$dst\ViceHook.dll"
    if (-not (Test-Path $mine)) { Copy-Item $vh $mine }   # pas encore de ViceHook
    elseif ((Test-Path $vh) -and [IO.File]::ReadAllText($mine) -notmatch "timecycleVarSet") {   # plus vieux que la 0.18.0, comme la copie de Leonida Undead 1.5.0
        Copy-Item $mine "$mine.bak" -Force
        Copy-Item $vh $mine -Force
    }
    Remove-Item $tmp -Recurse -Force
    Write-Host "Leonida Undead $($rel.tag_name) installé dans $dst" -ForegroundColor Green
}
```

**Ça ne marche pas ?** Regarde `mods\ZombieMode.log` et `mods\ViceHook.log`. Vérifie que le jeu est bien fermé
pendant la copie (`ViceHook.dll` est verrouillé tant qu'il tourne).

**Le jeu ne démarre plus, ou tu vois les anciens zombies ?** Les 8 zombies du mod sont ajoutés au démarrage du jeu par `CustomCharacters.dll` et `vicerpf_mods.dll`
(des copies modifiées des listes du jeu vont dans `mods\rpf` ; les fichiers de ton jeu ne sont jamais touchés). Essayé seulement avec Tequila. Si le jeu s'arrête avant l'écran d'accueil, enlève ces deux
fichiers de `mods` : tout le reste marche, avec les anciens zombies. Si tu vois les anciens zombies, regarde `mods\Custom Characters\loader\log.txt`. Avec VISE, le mod utilise les anciens zombies.

**Désinstaller :** supprime `ZombieMode.asi`, `ZombieMode.ini`, le dossier `ZombieMode` et les fichiers `LU ….character` de `Custom Characters`. Garde `ViceHook.dll`, `CustomCharacters.dll` et `vicerpf_mods.dll` si tu as d'autres mods.
