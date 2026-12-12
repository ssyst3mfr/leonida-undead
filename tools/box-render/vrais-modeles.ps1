# Vrais modeles des armes dans la boite mystere, rendus sur ta machine a partir de TON jeu installe.
# Livre dans mods\ZombieMode\outils\ ; lance vrais-modeles.bat (double-clic) ou :
#   powershell -ExecutionPolicy Bypass -File vrais-modeles.ps1 [-Game "D:\dossier du jeu"]
# Telecharge SixNG (extracteur GPL-3.0) et, si node n'est pas installe, un Node portable, versions et SHA-256 figes,
# dans %LOCALAPPDATA%\LeonidaUndead\outils. Rien n'est installe dans Windows. Si quelque chose manque, les images en
# blocs restent.
param([string]$Game = "")
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
[Net.ServicePointManager]::SecurityProtocol = "Tls12"
$tools = Join-Path $env:LOCALAPPDATA "LeonidaUndead\outils"
New-Item -ItemType Directory $tools -Force | Out-Null

function Get-Tool($name, $url, $sha, $exe) {
    $dir = Join-Path $tools $name
    $path = Join-Path $dir $exe
    if (Test-Path $path) { return $path }
    Remove-Item $dir, "$dir.tmp" -Recurse -Force -ErrorAction SilentlyContinue   # reste d'un essai rate
    Write-Host "Telechargement de $name..."
    $zip = "$dir.zip"
    Invoke-WebRequest $url -OutFile $zip -UseBasicParsing
    if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha) { Remove-Item $zip; throw "$name : empreinte SHA-256 inattendue" }
    Expand-Archive $zip "$dir.tmp" -Force
    Remove-Item $zip
    $found = Get-ChildItem "$dir.tmp" -Recurse -Filter $exe | Select-Object -First 1
    Move-Item $found.Directory.FullName $dir
    Remove-Item "$dir.tmp" -Recurse -Force -ErrorAction SilentlyContinue
    return $path
}

try {
    if (Get-Process vodka -ErrorAction SilentlyContinue) { Write-Warning "Ferme le jeu d'abord."; exit 1 }
    $sixng = Get-Tool "sixng-0.49.0" "https://github.com/holdmysocks/SixNG/releases/download/v0.49.0/SixNG-v0.49.0-windows-x64.zip" `
        "36A96062DAB211BE48014C49B712222072D278D3FBECABAB1D8099E87AB1B74E" "sixng.exe"
    $node = (Get-Command node -ErrorAction SilentlyContinue).Source
    if (-not $node) {
        $node = Get-Tool "node-26.15.0" "https://nodejs.org/dist/v26.15.0/node-v26.15.0-win-x64.zip" `
            "879421A4C4FC4C77A55C8E12AC1E1DADB3C4D4A52292D89D86A853468BA97F53" "node.exe"
    }
    $args2 = @((Join-Path $PSScriptRoot "vrais-modeles.js"), "--sixng", $sixng, "--boite", (Join-Path $PSScriptRoot "..\boite"))
    if ($Game) { $args2 += @("--game", $Game) }
    & $node @args2
    exit $LASTEXITCODE
} catch {
    Write-Warning "$_"
    Write-Host "Les images en blocs sont gardees."
    exit 1
}
