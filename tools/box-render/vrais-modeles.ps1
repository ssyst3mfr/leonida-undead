# Vrais modeles des armes dans la boite mystere, rendus sur ta machine a partir de TON jeu installe.
# Livre dans mods\ZombieMode\outils\. Le mod le lance tout seul, en arriere-plan, au demarrage du jeu (-Auto) : rien a
# faire, les vraies armes apparaissent a la prochaine ouverture de la boite. A la main (double-clic sur vrais-modeles.bat) ou :
#   powershell -ExecutionPolicy Bypass -File vrais-modeles.ps1 [-Game "D:\dossier du jeu"]
# Telecharge SixNG (extracteur GPL-3.0) et, si node n'est pas installe, un Node portable, versions et SHA-256 figes,
# dans %LOCALAPPDATA%\LeonidaUndead\outils. Rien n'est installe dans Windows. Si quelque chose manque, les images en
# blocs restent.
# -Auto : sans fenetre ni question, 2 coeurs seulement (le jeu tourne), journal dans vrais-modeles.log, et le nombre
# d'echecs dans vrais-modeles-2.etat (le mod arrete de reessayer apres 3).
# -Setup : lance par LeonidaUndead-Setup, qui montre ces lignes et demande lui-meme le dossier du jeu (code 2).
param([string]$Game = "", [switch]$Auto, [switch]$Setup)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
[Net.ServicePointManager]::SecurityProtocol = "Tls12"
$tools = Join-Path $env:LOCALAPPDATA "LeonidaUndead\outils"
$log = Join-Path $PSScriptRoot "vrais-modeles.log"
$etat = Join-Path $PSScriptRoot "vrais-modeles-2.etat"

function Say($text) {
    if ($Auto) { Add-Content $log "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')  $text" } else { Write-Host $text }
}

function Get-Tool($name, $url, $sha, $exe) {
    $dir = Join-Path $tools $name
    $path = Join-Path $dir $exe
    if (Test-Path $path) { return $path }
    Remove-Item $dir, "$dir.tmp" -Recurse -Force -ErrorAction SilentlyContinue   # reste d'un essai rate
    Say "Telechargement de $name..."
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

# Lance node ; en -Auto, sans fenetre et avec la sortie dans le journal. Rend le code de sortie.
function Invoke-Node($node, [string[]]$a) {
    if (-not $Auto) { & $node @a; return $LASTEXITCODE }
    $quoted = ($a | ForEach-Object { '"' + ($_ -replace '"', '\"') + '"' }) -join ' '
    $p = Start-Process $node $quoted -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput "$log.out" -RedirectStandardError "$log.err"
    foreach ($f in "$log.out", "$log.err") {
        if (Test-Path $f) { Get-Content $f | Add-Content $log; Remove-Item $f -Force }
    }
    return $p.ExitCode
}

function Set-Etat($ok) {
    $n = 0
    if (-not $ok -and (Test-Path $etat)) { $m = [regex]::Match((Get-Content $etat -Raw), '\d+'); if ($m.Success) { $n = [int]$m.Value } }
    Set-Content $etat ("echecs=" + $(if ($ok) { 0 } else { $n + 1 })) -Encoding Ascii
}

$mutex = New-Object System.Threading.Mutex($false, "LeonidaUndeadVraisModeles")
try { $mine = $mutex.WaitOne(0) } catch [System.Threading.AbandonedMutexException] { $mine = $true }  # rendu precedent coupe
if (-not $mine) { exit 3 }   # deja en cours (jeu relance pendant le rendu) ; 3 : le mod ne recharge rien
try {
    New-Item -ItemType Directory $tools -Force | Out-Null
    if ($Auto) { [IO.File]::WriteAllText($log, ""); Say "Vrais modeles : rendu automatique lance par le mod" }
    elseif (-not $Setup -and (Get-Process vodka -ErrorAction SilentlyContinue)) { Write-Warning "Ferme le jeu d'abord."; exit 1 }
    $sixng = Get-Tool "sixng-0.49.0" "https://github.com/holdmysocks/SixNG/releases/download/v0.49.0/SixNG-v0.49.0-windows-x64.zip" `
        "36A96062DAB211BE48014C49B712222072D278D3FBECABAB1D8099E87AB1B74E" "sixng.exe"
    $node = (Get-Command node -ErrorAction SilentlyContinue).Source
    if (-not $node) {
        $node = Get-Tool "node-26.15.0" "https://nodejs.org/dist/v26.15.0/node-v26.15.0-win-x64.zip" `
            "879421A4C4FC4C77A55C8E12AC1E1DADB3C4D4A52292D89D86A853468BA97F53" "node.exe"
    }
    $base = @((Join-Path $PSScriptRoot "vrais-modeles.js"), "--sixng", $sixng, "--boite", (Join-Path $PSScriptRoot "..\boite"))
    if ($Auto) { $base += @("--workers", "2") }
    if ($Game) { $base += @("--game", $Game) }
    $code = Invoke-Node $node $base
    # 2 : jeu introuvable, on demande le dossier au joueur (retenu ensuite dans %LOCALAPPDATA%\LeonidaUndead\jeu.txt)
    while ($code -eq 2 -and -not $Auto -and -not $Setup) {
        Add-Type -AssemblyName System.Windows.Forms
        $pick = New-Object System.Windows.Forms.FolderBrowserDialog
        $pick.Description = "Choisis le dossier du jeu (celui qui contient data.rpf et game_scarlett_master.exe)"
        $pick.ShowNewFolderButton = $false
        if ($pick.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { Write-Host "Aucun dossier choisi : les images en blocs sont gardees."; exit 1 }
        $code = Invoke-Node $node ($base + @("--game", $pick.SelectedPath))
    }
    Set-Etat ($code -eq 0)
    if ($Auto) { Say $(if ($code -eq 0) { "Termine : les vraies armes seront dans la boite a la prochaine ouverture." } else { "Incomplet (code $code) : ce qui manque garde l'ancienne image." }) }
    exit $code
} catch {
    Set-Etat $false
    Say "Erreur : $_"
    Say "Les images en blocs sont gardees."
    exit 1
} finally {
    $mutex.ReleaseMutex()
}
