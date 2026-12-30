[← Back to the main page](../README.md) · [Français](install.fr.md)

# Installation

## Requirements

- GTA VI running on PC through **VODKA** (or another runtime that loads ViceHook,
  such as VIctory or LarpCity's larp), or [VISE](https://github.com/letilav0/VISE),
  with **your own copy** of the game.
- [**ViceHook**](https://github.com/0x000NULL/vicehook/releases/latest) 0.31.0 or newer, by 0x000NULL: it loads the mod. The official 0.31.0 is in the zip, for players who do not have it yet. Not needed with VISE, which has its own.
- Windows 10 / 11 x64.
- Story mode, offline. Never use mods online.

## The easy way: LeonidaUndead-Setup

Download **`LeonidaUndead-Setup.exe`** from the [latest release](https://github.com/ssyst3mfr/leonida-undead/releases/latest), close the game, open it and click **Install**.
It finds your launcher (VODKA, VIctory, larp, darner, VISE and others, or a folder you choose), installs and updates the mod without touching your
settings, adds custom maps (**Add a custom map**: `.zip`, `.rar` or `.7z`), makes the 3D weapons of the mystery box before you play, and changes the settings.
Close it when you are done: it is not needed while you play. Windows may warn about an unknown program, because the file is not signed.

## By hand

1. Download **`LeonidaUndead-v….zip`** from the [latest release](https://github.com/ssyst3mfr/leonida-undead/releases/latest).
2. Close the game.
3. Open the zip and copy **the contents of its `mods` folder** into the `mods` folder next to `vodka.exe`
   (create it if it does not exist).
   - VIctory: `%LOCALAPPDATA%\victory\mods`.
4. **Optional, only if you do not have ViceHook yet:** also copy `ViceHook.dll` from the zip's
   `ViceHook (optional - facultatif)` folder into `mods`. If you already have ViceHook 0.31.0 or newer, skip this step and keep yours
   (the first line of `mods\ViceHook.log` gives your version).
5. Start the game, load your save, press **F4**, type your nickname, pick a zone in **Map**, then **Start**.

```
vodka\
└─ mods\
   ├─ ViceHook.dll   (yours, or the one from the zip)
   ├─ ZombieMode.asi
   ├─ ZombieMode.ini
   ├─ CustomCharacters.dll, vicerpf_mods.dll   (put the zombies in the game)
   ├─ Custom Characters\   (the 8 zombies)
   └─ ZombieMode\
      ├─ anims\      (zombie walk, run and attack)
      ├─ boite\      (weapon images, used until the 3D weapons are ready)
      ├─ boite3d\    (3D models: mystery box, machines, test room)
      ├─ custom map\ (the maps you add)
      ├─ maps\       (the big map of the mod: Backrooms)
      ├─ sons\       (sounds)
      ├─ ui\         (menu and HUD images)
      └─ zones.txt
```

**Updating from v1.5.0 or older:** those versions came with their own `ViceHook.dll`. The mode still works with it, but
Blackout only cuts the distant lights. Replace `mods\ViceHook.dll` with the official one from the zip.

## With VISE

The same zip works with [VISE](https://github.com/letilav0/VISE), which runs ViceHook mods with its own `ViceHook.dll`:

1. Copy `ZombieMode.asi`, `ZombieMode.ini` and the `ZombieMode` folder from the zip's `mods` folder into VISE's
   `plugins` folder (next to the runner's `.exe`).
2. That is all: VISE already provides a `ViceHook.dll`, leave the `ViceHook (optional - facultatif)` folder alone.

The game itself (zombies, rounds, weapons, box, sounds) is the same under VISE. The look depends on VISE's version:

- **VISE with [pull request #281](https://github.com/letilav0/VISE/pull/281)** (once it is merged and released): VISE paints ViceHook mods the way
  ViceHook does, with the same fonts, box light and notifications. Compared pixel by pixel with ViceHook, the
  menu and the box are identical.
- **Older VISE versions**: the menu uses VISE's default font, the box light is a little softer and notifications
  use VISE's style, because their ViceHook has no font choice and no additive light.

Not tested in game under VISE yet: if something is off, open an issue.

## Install or update with one command

Close the game, open **PowerShell**, set the first line to the folder that contains `vodka.exe` (for VIctory:
`$env:LOCALAPPDATA\victory`), then paste the whole block and press Enter. It downloads the latest release and copies
it into `mods`. On an update, your `ZombieMode.ini` and `zones.txt` are kept. ViceHook is only added if it is missing or
older than 0.18.0 (the old file is then saved as `ViceHook.dll.bak`).

```powershell
& {
    $vodka = "C:\vodka"   # folder that contains vodka.exe
    $ErrorActionPreference = "Stop"
    $ProgressPreference = "SilentlyContinue"   # much faster download
    if (Get-Process vodka -ErrorAction SilentlyContinue) { Write-Warning "Close the game first."; return }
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
        if (Test-Path "$dst\$keep") { Remove-Item "$src\$keep" }   # keep your settings and zones
    }
    Copy-Item "$src\*" $dst -Recurse -Force
    $vh = Join-Path (Split-Path $src) "ViceHook (optional - facultatif)\ViceHook.dll"
    $mine = "$dst\ViceHook.dll"
    if (-not (Test-Path $mine)) { Copy-Item $vh $mine }   # no ViceHook yet
    elseif ((Test-Path $vh) -and [IO.File]::ReadAllText($mine) -notmatch "timecycleVarSet") {   # older than 0.18.0, such as the copy of Leonida Undead 1.5.0
        Copy-Item $mine "$mine.bak" -Force
        Copy-Item $vh $mine -Force
    }
    Remove-Item $tmp -Recurse -Force
    Write-Host "Leonida Undead $($rel.tag_name) installed in $dst" -ForegroundColor Green
}
```

**The game no longer starts, or you see the old zombies?** The mod's 8 zombies are added when the game starts by `CustomCharacters.dll` and `vicerpf_mods.dll`
(changed copies of the game's lists go in `mods\rpf`; your game's files are never touched). This was only tried with Tequila. If the game stops before its start screen, remove these two
files from `mods`: everything else works, with the old zombies. If you see the old zombies, look at `mods\Custom Characters\loader\log.txt`. With VISE, the mod uses the old zombies.

**Uninstall:** delete `ZombieMode.asi`, `ZombieMode.ini`, the `ZombieMode` folder and the `LU ….character` files of `Custom Characters`. Keep `ViceHook.dll`, `CustomCharacters.dll` and `vicerpf_mods.dll` if you use other mods.
