'use strict';
// Une seule correspondance arme tiree -> image -> modele : kBox / kBoxModel (src\zombie.cpp) et WLIST (render.js).
// Echoue si les listes divergent, si deux armes partagent une image ou si une image n'a pas son modele SixNG.
// Usage : node tools\box-render\test\weapons-test.js [dossier des modeles, ex. assets\game-models]
const { execFileSync } = require('child_process');
const fs = require('fs'), path = require('path'), assert = require('assert');

const root = path.join(__dirname, '..', '..', '..');
const cpp = fs.readFileSync(path.join(root, 'src', 'zombie.cpp'), 'utf8');
const models = [.../kBoxModel\[\] = \{([^}]*)\}/.exec(cpp)[1].matchAll(/"([^"]+)"/g)].map(m => m[1]);
const box = [.../kBox\[\] = \{([\s\S]*?)\n\};/.exec(cpp)[1].matchAll(/\{"([^"]+)".*, (\d+)\},/g)].map(m => [m[1], +m[2]]);
const wlist = JSON.parse(execFileSync(process.execPath, [path.join(__dirname, '..', 'render.js'), '--list-weapons'], { encoding: 'utf8' }));

assert.deepStrictEqual(wlist.map(w => w[0]), models, 'WLIST (render.js) et kBoxModel (zombie.cpp) doivent avoir les memes noms, dans le meme ordre');
assert.strictEqual(box.length, 12, 'kBox lu en entier');
assert.deepStrictEqual(box.map(b => b[1]).sort((a, b) => a - b), models.map((_, i) => i), 'une image par arme de la boite, chacune utilisee une fois');
// table de la PR n 1 ecrite en dur : un echange de deux index dans kBox ou kBoxModel doit faire echouer le test
const EXPECTED = [
  ['Klose K17', 'pistolet', 'w_pi_klose_01'], ['Girardi ES9', 'pistolet_es9', 'w_pi_girardi_01'],
  ['Wortham WCR1', 'revolver', 'w_rv_wortham_01'], ['Scorpio Akulus', 'akulus', 'w_pi_scorpio_01'],
  ['Vom Feuer VF5', 'pm', 'w_smg_vomfeuer_01'], ['Girardi AZ1200', 'pompe', 'w_sg_girardi_01'],
  ['Duke 556', 'assaut', 'w_ar_duke_01'], ['Kozlov KZ-59', 'assaut_kz59', 'w_ar_kozlov_01'],
  ['Hillinger M306', 'precision_m306', 'w_tr_hillinger_01'], ['Fairview FF-50', 'precision', 'w_sr_fairview_01'],
  ['AdB M350', 'mitrailleuse', 'w_mg_adb_01'], ['Hauners H-AT', 'roquettes', 'w_lr_hauners_01'],
];
assert.deepStrictEqual(box.map(([w, k]) => [w, models[k], wlist[k][1]]), EXPECTED, 'arme tiree -> image -> modele SixNG');
for (const [name, sixng] of wlist) assert.match(sixng || '', /^w_[a-z]+_[a-z]+_\d\d$/, `modele SixNG de ${name}`);

// couleurs des armes murales : memes noms dans punch.h et arme3d.js
const punch = fs.readFileSync(path.join(root, 'src', 'punch.h'), 'utf8');
const wall = [.../kWallSkin\[\] = \{([^}]*)\}/.exec(punch)[1].matchAll(/"([^"]+)"/g)].map(m => m[1]);
assert.deepStrictEqual(require('../arme3d.js').PUNCH_ONLY.map(w => w[0]), wall, 'PUNCH_ONLY (arme3d.js) et kWallSkin (punch.h)');

const dir = process.argv[2];
if (dir) for (const [name, sixng] of wlist) {  // les OBJ exportes sont bien ceux des armes attendues
  const f = path.join(dir, name + '.obj');
  assert.ok(fs.existsSync(f), 'manque ' + f);
  const head = fs.readFileSync(f, 'utf8').slice(0, 200);
  assert.ok(head.includes('OBJ for ' + sixng + '\n') || head.includes('OBJ for ' + sixng + '\r'), `${f} n'est pas ${sixng}`);
}
for (const [w, k] of box) console.log(`${w.padEnd(16)} -> arme_${models[k]}.png -> ${wlist[k][1]}`);
console.log('OK');
