'use strict';
// Test de vrais-modeles.js (rendu des vrais modeles chez le joueur) avec un faux SixNG et un faux jeu : aucun
// fichier du jeu. Verifie la recherche du jeu, le remplacement des seules armes rendues avec un modele, la copie des
// images en blocs, le repli quand le jeu ou SixNG echoue, et qu'aucun modele ne reste.
// Usage : node tools\box-render\test\vrais-modeles-test.js
const fs = require('fs'), os = require('os'), path = require('path'), assert = require('assert');
const { findGame, registryGames, scanDrives, main } = require('../vrais-modeles');

const T = fs.mkdtempSync(path.join(os.tmpdir(), 'vrais-modeles-test-'));
const game = path.join(T, 'jeu'), appdata = path.join(T, 'appdata'), local = path.join(T, 'local');
const makeGame = d => { fs.mkdirSync(d, { recursive: true }); fs.writeFileSync(path.join(d, 'data.rpf'), ''); fs.writeFileSync(path.join(d, 'game_scarlett_master.exe'), ''); };
makeGame(game);
// sans fouiller cette machine (registre, disques) ni lire son jeu.txt
const fg = (arg, env = {}, boite = null) => findGame(arg, { LOCALAPPDATA: local, ...env }, boite, { search: false });

// --- recherche du jeu : --game, SIXNG_GAME, jeu.txt, lanceur VODKA (fichier avec BOM), sinon null
const cfg = path.join(appdata, 'app.skuza.vodka');
fs.mkdirSync(cfg, { recursive: true });
fs.writeFileSync(path.join(cfg, 'launcher-config.json'), '\uFEFF' + JSON.stringify({ paths: { gameDir: game } }));
assert.strictEqual(fg(null, { APPDATA: appdata }), game, 'dossier du lanceur VODKA');
assert.strictEqual(fg(path.join(T, 'rien'), { APPDATA: appdata }), game, 'mauvais --game : on passe au suivant');
assert.strictEqual(fg(game), game, '--game');
assert.strictEqual(fg(null, { SIXNG_GAME: game }), game, 'SIXNG_GAME');
assert.strictEqual(fg(null, { APPDATA: path.join(T, 'vide') }), null, 'jeu introuvable');
assert.strictEqual(fg(null, { APPDATA: path.join(T, 'vide') }, path.join(game, 'plugins', 'ZombieMode', 'boite')), game,
  'VISE : le mod est dans le dossier du jeu');
// un dossier avec data.rpf mais sans l'executable de la console n'est pas le jeu
const fauxJeu = path.join(T, 'autre-jeu');
fs.mkdirSync(fauxJeu); fs.writeFileSync(path.join(fauxJeu, 'data.rpf'), '');
assert.strictEqual(fg(fauxJeu), null, 'data.rpf seul ne suffit pas');
// installation portable : launcher-config.json dans un dossier parent du mod (<dossier VODKA>\mods\ZombieMode\boite)
const portable = path.join(T, 'vodka');
fs.mkdirSync(path.join(portable, 'mods', 'ZombieMode', 'boite'), { recursive: true });
fs.writeFileSync(path.join(portable, 'launcher-config.json'), JSON.stringify({ paths: { gameDir: game } }));
assert.strictEqual(fg(null, {}, path.join(portable, 'mods', 'ZombieMode', 'boite')), game, 'lanceur VODKA portable');
assert.strictEqual(fg(null, {}, path.join(T, 'boite-ailleurs')), null, 'pas de lanceur a cote');
// dossier retenu la derniere fois
fs.mkdirSync(path.join(local, 'LeonidaUndead'), { recursive: true });
fs.writeFileSync(path.join(local, 'LeonidaUndead', 'jeu.txt'), game);
assert.strictEqual(fg(null), game, 'jeu.txt');
fs.rmSync(path.join(local, 'LeonidaUndead'), { recursive: true });
// liste des jeux de Windows : vodka.exe garde le chemin dans ses arguments, victory.exe est dans le dossier du jeu
const reg = '    Arguments    REG_SZ    run ' + game + '\\game_scarlett_master.exe --execute --console series-s\r\n' +
  '    MatchedExeFullPath    REG_SZ    D:\\Jeux\\GTA VI\\victory.exe\r\n    MatchedExeFullPath    REG_SZ    C:\\Steam\\autre.exe\r\n';
assert.deepStrictEqual(registryGames(reg), [game, 'D:\\Jeux\\GTA VI'], 'chemins de la liste des jeux');
assert.strictEqual(findGame(null, { LOCALAPPDATA: local }, null, { registry: reg, roots: [] }), game, 'jeu trouve par la liste des jeux');
// recherche sur les disques : 4 niveaux au plus
const disque = path.join(T, 'disque');
makeGame(path.join(disque, 'Jeux', 'Rockstar', 'GTA VI'));
assert.strictEqual(scanDrives([disque]), path.join(disque, 'Jeux', 'Rockstar', 'GTA VI'), 'jeu trouve sur le disque');
makeGame(path.join(T, 'profond', 'a', 'b', 'c', 'd', 'jeu'));
assert.strictEqual(scanDrives([path.join(T, 'profond')]), null, 'trop profond : pas cherche');
assert.strictEqual(findGame(null, { LOCALAPPDATA: local }, null, { registry: '', roots: [disque] }), path.join(disque, 'Jeux', 'Rockstar', 'GTA VI'), 'repli sur les disques');

// --- faux SixNG : index ok (sauf FAKE_SIXNG_FAIL), seul le pistolet existe dans le "jeu"
const fake = path.join(T, 'sixng.js');
fs.writeFileSync(fake, `
const a = process.argv.slice(2), fs = require('fs');
if (process.env.FAKE_SIXNG_FAIL) { console.error('data.rpf illisible'); process.exit(1); }
if (a[0] === 'index') process.exit(0);
if (a[0] === 'weapon' && a[1] === 'w_pi_klose_01') {
  let obj = '# SixNG Wavefront OBJ for w_pi_klose_01\\n';
  const box = (x0, y0, z0, x1, y1, z1) => {
    for (const x of [x0, x1]) for (const y of [y0, y1]) for (const z of [z0, z1]) obj += 'v ' + x + ' ' + y + ' ' + z + '\\n';
    for (const f of [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]) obj += 'f ' + f.map(i => i - 8).join(' ') + '\\n';
  };
  box(0, -1.5, 8, 22, 1.5, 12); box(1, -1.4, -2, 5, 1.4, 8);
  fs.writeFileSync(a[a.indexOf('-o') + 1], obj); process.exit(0);
}
console.error('weapon not found'); process.exit(1);
`);

const boite = path.join(T, 'boite');
fs.mkdirSync(boite);
const names = JSON.parse(require('child_process').execFileSync(process.execPath, [path.join(__dirname, '..', 'render.js'), '--list-weapons'], { encoding: 'utf8' })).map(w => w[0]);
fs.writeFileSync(path.join(boite, 'base_00.png'), 'base');
for (const n of names) for (const f of [`arme_${n}.png`, `arme_${n}_lum.png`]) fs.writeFileSync(path.join(boite, f), 'blocs ' + f);
const snapshot = () => Object.fromEntries(fs.readdirSync(boite, { recursive: true }).map(f => [f, fs.statSync(path.join(boite, f)).isFile() ? fs.readFileSync(path.join(boite, f), 'latin1') : 'dir']));
const before = snapshot();
const temps = () => fs.readdirSync(os.tmpdir()).filter(f => f.startsWith('leonida-modeles-')).sort();
const tmp0 = temps();
const args = ['--sixng', fake, '--boite', boite, '--game', game, '--w', '320', '--h', '180'];

// jeu introuvable ou illisible : rien ne change (sans le lanceur VODKA ni le jeu de cette machine)
process.env.APPDATA = path.join(T, 'vide'); process.env.LOCALAPPDATA = local; process.env.LEONIDA_NO_SEARCH = '1'; delete process.env.SIXNG_GAME;
assert.strictEqual(main(['--sixng', fake, '--boite', boite, '--game', path.join(T, 'rien')]), 2, 'jeu introuvable : code 2, le script demande le dossier');
process.env.FAKE_SIXNG_FAIL = '1';
assert.strictEqual(main(args), 1, 'SixNG en echec');
delete process.env.FAKE_SIXNG_FAIL;
assert.deepStrictEqual(snapshot(), before, 'boite intacte apres un echec');

// rendu : seul le pistolet passe au vrai modele, les autres armes gardent leurs blocs
assert.strictEqual(main(args), 0);
const tag = f => fs.readFileSync(path.join(boite, f)).includes('leonida-undead:user-model');
assert.ok(tag('arme_pistolet.png') && tag('arme_pistolet_lum.png'), 'pistolet rendu avec le modele');
assert.strictEqual(fs.readFileSync(path.join(boite, 'blocs', 'arme_pistolet.png'), 'latin1'), 'blocs arme_pistolet.png', 'blocs d\'origine copies');
for (const n of names.filter(n => n !== 'pistolet'))
  assert.strictEqual(fs.readFileSync(path.join(boite, `arme_${n}.png`), 'latin1'), `blocs arme_${n}.png`, n + ' garde ses blocs');

assert.strictEqual(fs.readFileSync(path.join(local, 'LeonidaUndead', 'jeu.txt'), 'utf8'), game, 'dossier du jeu retenu');

// relance : la copie des blocs n'est pas ecrasee par le rendu du modele
assert.strictEqual(main(args), 0);
assert.strictEqual(fs.readFileSync(path.join(boite, 'blocs', 'arme_pistolet_lum.png'), 'latin1'), 'blocs arme_pistolet_lum.png');

// aucun modele dans le mod, dossier de travail efface
assert.deepStrictEqual(Object.keys(snapshot()).filter(f => /\.(obj|mtl|gltf|glb)$/i.test(f)), []);
assert.deepStrictEqual(temps(), tmp0, 'dossier temporaire efface');
fs.rmSync(T, { recursive: true, force: true });
console.log('OK');
