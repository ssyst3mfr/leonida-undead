'use strict';
// Vrais modeles des armes dans la boite mystere, rendus chez le joueur a partir de SON jeu (lance par vrais-modeles.ps1).
//   node vrais-modeles.js --sixng <sixng.exe> --boite <mods\ZombieMode\boite> [--boite3d <mods\ZombieMode\boite3d>]
//     [--game <dossier du jeu>] [--w 960 --h 540]
// Avec boite3d\undead_lid.zdr a cote, arme3d.js en fait aussi les modeles 3D qui sortent de la boite posee dans la zone
// (boite3d\undead_arme_v1_<nom>.zdr) et ceux de la machine Pack a Punch (undead_punch_v1_<nom>.zdr). Seul ce qui manque est refait.
// SixNG extrait les 16 modeles (les 4 derniers, PUNCH_ONLY, seulement pour la machine) dans un dossier temporaire (efface a la fin), render.js --models fait les images, et seules
// les paires arme_<nom>.png / arme_<nom>_lum.png rendues avec un modele remplacent les images en blocs (copie dans
// boite\blocs). Jeu introuvable, modele introuvable ou rendu rate : l'arme garde son image en blocs.
const { execFileSync, spawnSync } = require('child_process');
const fs = require('fs'), os = require('os'), path = require('path');
const RENDER = path.join(__dirname, 'render.js');
const arme3d = require('./arme3d.js');
const TAG = 'leonida-undead:user-model';  // marqueur des PNG faits avec un modele (render.js)

// Dossier du jeu : celui qui contient data.rpf et l'executable de la console (game_scarlett_master.exe) ou
// MicrosoftGame.Config. Chaque joueur l'a ailleurs, donc on essaie, dans l'ordre :
//   1. -Game / --game, puis la variable SIXNG_GAME ;
//   2. le dossier retenu la derniere fois (%LOCALAPPDATA%\LeonidaUndead\jeu.txt) ;
//   3. les reglages du lanceur VODKA : %APPDATA%\app.skuza.vodka, ou launcher-config.json dans un dossier parent du mod
//      (installation portable : <dossier VODKA>\mods\ZombieMode\...) ;
//   4. un dossier parent du mod : avec VISE, le mod est dans <dossier du jeu>\plugins\ZombieMode\... ;
//   5. la liste des jeux de Windows (Game Bar) : vodka.exe y garde le chemin du jeu, VIctory y est dans le dossier du jeu ;
//   6. une recherche sur les disques (4 niveaux de dossiers au plus).
// Rien trouve : null, et vrais-modeles.ps1 ouvre une fenetre pour choisir le dossier.
const isGame = d => !!d && fs.existsSync(path.join(d, 'data.rpf')) &&
  (fs.existsSync(path.join(d, 'game_scarlett_master.exe')) || fs.existsSync(path.join(d, 'MicrosoftGame.Config')));

const rememberFile = env => path.join(env.LOCALAPPDATA || os.tmpdir(), 'LeonidaUndead', 'jeu.txt');
const readText = f => { try { return fs.readFileSync(f, 'utf8').replace(/^﻿/, '').trim(); } catch { return null; } };

function launcherGames(env, boite) {
  const cfgs = [path.join(env.APPDATA || '', 'app.skuza.vodka', 'launcher-config.json')];
  for (let d = boite && path.resolve(boite); d && path.dirname(d) !== d; d = path.dirname(d)) cfgs.push(path.join(d, 'launcher-config.json'));
  const out = [];
  for (const f of cfgs) {
    try { out.push(JSON.parse(readText(f)).paths.gameDir); } catch { /* pas de reglages du lanceur ici */ }
  }
  return out;
}

// Chemins de jeu dans le texte de `reg query` de la liste des jeux de Windows (HKCU\System\GameConfigStore\Children).
function registryGames(text) {
  const out = [];
  for (const m of String(text).matchAll(/([A-Za-z]:\\[^\r\n"|]*?)\\(?:game_scarlett_master|victory)\.exe/gi)) out.push(m[1]);
  return out;
}

function readRegistry() {
  const q = what => {
    try {
      return execFileSync('reg', ['query', 'HKCU\\System\\GameConfigStore\\Children', '/s', '/d', '/f', what],
        { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'], timeout: 20000 });
    } catch { return ''; }  // rien trouve : reg sort avec le code 1
  };
  return q('game_scarlett_master') + q('victory.exe');
}

// Recherche en largeur sur chaque disque, sans descendre dans Windows, les dossiers caches ou plus de 4 niveaux.
function scanDrives(roots, maxDepth = 4, maxDirs = 40000) {
  const skip = /^(windows|\$recycle\.bin|system volume information|programdata|recovery|msocache|node_modules|\..*)$/i;
  let seen = 0;
  for (const root of roots) {
    let level = [root];
    for (let depth = 0; depth <= maxDepth && level.length; depth++) {
      const next = [];
      for (const d of level) {
        if (++seen > maxDirs) return null;
        if (isGame(d)) return d;
        if (depth === maxDepth) continue;
        let ents = [];
        try { ents = fs.readdirSync(d, { withFileTypes: true }); } catch { continue; }
        for (const e of ents) if (e.isDirectory() && !skip.test(e.name)) next.push(path.join(d, e.name));
      }
      level = next;
    }
  }
  return null;
}

const drives = () => 'CDEFGHIJKLMNOPQRSTUVWXYZ'.split('').map(l => l + ':\\').filter(r => fs.existsSync(r));

// opts.search = false : seulement 1 a 3 (les tests ne fouillent pas la machine).
function findGame(arg, env = process.env, boite = null, opts = {}) {
  const search = opts.search !== undefined ? opts.search : !env.LEONIDA_NO_SEARCH;
  const parents = [];
  for (let d = boite && path.dirname(path.resolve(boite)); d && path.dirname(d) !== d; d = path.dirname(d)) parents.push(d);
  const quick = [arg, env.SIXNG_GAME, readText(rememberFile(env)), ...launcherGames(env, boite), ...parents];
  const hit = quick.find(isGame);
  if (hit || !search) return hit || null;
  const reg = registryGames(opts.registry !== undefined ? opts.registry : readRegistry()).find(isGame);
  if (reg) return reg;
  console.log('Recherche du jeu sur les disques...');
  return scanDrives(opts.roots || drives());
}

function remember(game, env = process.env) {
  try {
    fs.mkdirSync(path.dirname(rememberFile(env)), { recursive: true });
    fs.writeFileSync(rememberFile(env), game);
  } catch { /* pas grave : on cherchera de nouveau */ }
}

const tagged = f => { try { return fs.readFileSync(f).includes(TAG); } catch { return false; } };

// Copie dans boite les paires rendues avec un modele ; l'image en blocs d'origine part une fois dans boite\blocs.
function install(out, boite, names) {
  const done = [];
  for (const n of names) {
    const files = [`arme_${n}.png`, `arme_${n}_lum.png`];
    if (!files.every(f => tagged(path.join(out, f)))) continue;
    fs.mkdirSync(path.join(boite, 'blocs'), { recursive: true });
    try {
      for (const f of files) {
        const dst = path.join(boite, f), bak = path.join(boite, 'blocs', f);
        if (fs.existsSync(dst) && !tagged(dst) && !fs.existsSync(bak)) fs.copyFileSync(dst, bak);
        fs.copyFileSync(path.join(out, f), dst + '.tmp');
        fs.renameSync(dst + '.tmp', dst);  // le jeu tourne : il ne lit jamais une image a moitie ecrite
      }
      done.push(n);
    } catch (e) { console.log(`${n} : copie impossible (${e.message})`); }
  }
  return done;
}

function main(argv) {
  const opt = k => { const i = argv.indexOf(k); return i >= 0 ? argv[i + 1] : null; };
  const boite = path.resolve(opt('--boite') || path.join(__dirname, '..', 'boite')), sixng = opt('--sixng');
  const b3d = path.resolve(opt('--boite3d') || path.join(boite, '..', 'boite3d')), lid = path.join(b3d, 'undead_lid.zdr');
  if (!fs.existsSync(path.join(boite, 'arme_pistolet.png'))) { console.log(`${boite} n'est pas le dossier boite du mod`); return 1; }
  const game = findGame(opt('--game'), process.env, boite);
  if (!game) { console.log('Jeu introuvable : les images en blocs sont gardees.'); return 2; }  // 2 : vrais-modeles.ps1 demande le dossier
  console.log('Jeu : ' + game);
  const work = fs.mkdtempSync(path.join(os.tmpdir(), 'leonida-modeles-'));
  try {
    // shortcut: un .js passe pour --sixng tourne sous node (faux SixNG du test)
    const [cmd, pre] = sixng.endsWith('.js') ? [process.execPath, [sixng]] : [sixng, []];
    const run = (...a) => execFileSync(cmd, [...pre, ...a, '--game', game, '--work', path.join(work, 'sixng'), '--quiet'],
      { stdio: ['ignore', 'ignore', 'pipe'], timeout: 1800000 });
    const err = e => String(e.stderr || e.message).trim().split('\n').pop();
    try { run('index', 'data.rpf'); } catch (e) { console.log('SixNG ne lit pas le jeu (' + err(e) + ') : les images en blocs sont gardees.'); return 1; }
    remember(game);
    const list = JSON.parse(execFileSync(process.execPath, [RENDER, '--list-weapons'], { encoding: 'utf8' }));
    const all = list.map(w => w[0]), models = path.join(work, 'models');
    const need2d = all.filter(n => ![`arme_${n}.png`, `arme_${n}_lum.png`].every(f => tagged(path.join(boite, f))));
    const need3d = fs.existsSync(lid) ? all.filter(n => !arme3d.current(path.join(b3d, arme3d.fileName(n)))) : [];
    const colours = [...all, ...arme3d.PUNCH_ONLY.map(w => w[0])];
    const needPunch = fs.existsSync(lid) ? colours.filter(n => !arme3d.current(path.join(b3d, arme3d.fileName(n, true)))) : [];
    fs.mkdirSync(models);
    const found = [];
    for (const [n, s] of [...list, ...arme3d.PUNCH_ONLY]) {
      if (!need2d.includes(n) && !need3d.includes(n) && !needPunch.includes(n)) continue;
      try { run('weapon', s, '-o', path.join(models, n + '.glb'), '--obj'); found.push(n); } catch (e) { console.log(`${n} : modele ${s} introuvable (${err(e)})`); }
    }
    const ok3d = need3d.length ? arme3d.make(need3d.filter(n => found.includes(n)), models, lid, b3d) : [];
    const okPunch = needPunch.length ? arme3d.make(needPunch.filter(n => found.includes(n)), models, lid, b3d, true) : [];
    const flat = need2d.filter(n => found.includes(n));
    const r = flat.length && spawnSync(process.execPath, [RENDER, path.join(work, 'out'), '--w', opt('--w') || '960', '--h', opt('--h') || '540',
      '--weapons', '--only', flat.join(','), '--models', models, ...(opt('--workers') ? ['--workers', opt('--workers')] : [])], { stdio: 'inherit' });
    if (r && r.status !== 0) console.log('Rendu interrompu : seules les armes deja rendues sont remplacees.');
    const done = install(path.join(work, 'out'), boite, flat), kept = need2d.filter(n => !done.includes(n));
    console.log(`Vrais modeles : ${all.length - kept.length}/${all.length}` + (kept.length ? ` ; images en blocs gardees : ${kept.join(', ')}` : ''));
    if (fs.existsSync(lid)) console.log(`Armes 3D : ${all.length - need3d.length + ok3d.length}/${all.length}, ameliorees : ${colours.length - needPunch.length + okPunch.length}/${colours.length}`);
    return kept.length || ok3d.length < need3d.length || okPunch.length < needPunch.length ? 1 : 0;  // 1 : le mod reessaie (3 fois au plus), sans refaire ce qui est pret
  } finally {
    fs.rmSync(work, { recursive: true, force: true });  // modeles extraits : jamais laisses dans le mod
  }
}

if (require.main === module) process.exitCode = main(process.argv.slice(2));
module.exports = { findGame, isGame, registryGames, scanDrives, install, main };
