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
for (const [name, sixng] of wlist) assert.match(sixng || '', /^w_[a-z]+_[a-z]+_\d\d$/, `modele SixNG de ${name}`);

const dir = process.argv[2];
if (dir) for (const [name, sixng] of wlist) {  // les OBJ exportes sont bien ceux des armes attendues
  const f = path.join(dir, name + '.obj');
  assert.ok(fs.existsSync(f), 'manque ' + f);
  const head = fs.readFileSync(f, 'utf8').slice(0, 200);
  assert.ok(head.includes('OBJ for ' + sixng + '\n') || head.includes('OBJ for ' + sixng + '\r'), `${f} n'est pas ${sixng}`);
}
for (const [w, k] of box) console.log(`${w.padEnd(16)} -> arme_${models[k]}.png -> ${wlist[k][1]}`);
console.log('OK');
