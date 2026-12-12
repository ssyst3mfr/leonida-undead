'use strict';
// Test du chargeur de maillages : ecrit un petit OBJ (canon + poignee, cree ici, aucun fichier du jeu), rend
// l'arme "pistolet" avec --models en petite taille, et verifie la sortie.
// Usage : node tools\box-render\test\mesh-test.js [dossier de sortie]
const { execFileSync, spawnSync } = require('child_process');
const fs = require('fs'), os = require('os'), path = require('path'), zlib = require('zlib'), assert = require('assert');

const out = process.argv[2] || fs.mkdtempSync(path.join(os.tmpdir(), 'mesh-test-'));
const models = path.join(out, 'models');
fs.mkdirSync(models, { recursive: true });

// deux pavés en unites quelconques (cm), Z vers le haut, faces en quads et en index negatifs : le cadrage doit
// tout remettre droit (axe long -> X) et a l'echelle
let obj = 'o gun\n';
const box = (x0, y0, z0, x1, y1, z1, mtl) => {
  obj += `usemtl ${mtl}\n`;
  for (const x of [x0, x1]) for (const y of [y0, y1]) for (const z of [z0, z1]) obj += `v ${x} ${y} ${z}\n`;
  const q = [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]];
  for (const f of q) obj += 'f ' + f.map(i => i - 8).join(' ') + '\n';  // index relatifs
};
box(0, -1.5, 8, 22, 1.5, 12, 'slide');
box(1, -1.4, -2, 5, 1.4, 8, 'grip');
fs.writeFileSync(path.join(models, 'pistolet.obj'), obj);
fs.writeFileSync(path.join(models, 'revolver.obj'), 'v 0 0 0\nf 1 2 3\n');  // illisible -> repli SDF

const log = execFileSync(process.execPath, [path.join(__dirname, '..', 'render.js'), out, '--w', '320', '--h', '180',
  '--weapons', '--only', 'pistolet,revolver', '--models', models], { encoding: 'utf8', timeout: 600000 });
process.stdout.write(log);
assert.match(log, /arme pistolet \(maillage\)/);
assert.match(log, /revolver : .*illisible \(bad vertex index/);

function png(file) {  // RGBA 8 bits, filtres PNG, et texte tEXt
  const b = fs.readFileSync(file), idat = [], text = [];
  let w, h, ch, p = 8;
  while (p < b.length) {
    const len = b.readUInt32BE(p), type = b.toString('latin1', p + 4, p + 8), d = b.subarray(p + 8, p + 8 + len);
    if (type === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); ch = d[9] === 6 ? 4 : 3; }
    if (type === 'IDAT') idat.push(d);
    if (type === 'tEXt') text.push(d.toString('latin1'));
    p += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idat)), px = Buffer.alloc(w * h * ch), st = w * ch;
  for (let y = 0; y < h; y++) {
    const f = raw[y * (st + 1)];
    for (let x = 0; x < st; x++) {
      const r = raw[y * (st + 1) + 1 + x], a = x >= ch ? px[y * st + x - ch] : 0, u = y ? px[(y - 1) * st + x] : 0, c = x >= ch && y ? px[(y - 1) * st + x - ch] : 0;
      const pa = Math.abs(u - c), pb = Math.abs(a - c), pc = Math.abs(a + u - 2 * c);
      px[y * st + x] = (r + [0, a, u, (a + u) >> 1, pa <= pb && pa <= pc ? a : pb <= pc ? u : c][f]) & 255;
    }
  }
  return { w, h, ch, px, text };
}
const tagged = f => png(path.join(out, f)).text.some(t => t.includes('leonida-undead:user-model'));
const a = png(path.join(out, 'arme_pistolet.png'));
let n = 0, x0 = 1e9, x1 = -1, y0 = 1e9, y1 = -1;
for (let y = 0; y < a.h; y++) for (let x = 0; x < a.w; x++) if (a.px[(y * a.w + x) * 4 + 3] > 128) {
  n++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
}
console.log(`pistolet : ${n} px opaques, boite ${x0}..${x1} x ${y0}..${y1}`);
assert.ok(n > 300, 'le maillage doit etre visible');
assert.ok(x1 - x0 > 1.5 * (y1 - y0), 'axe long horizontal (cadrage auto)');
assert.ok(x0 > 0 && x1 < a.w - 1 && y0 > 0 && y1 < a.h - 1, 'arme entiere dans l\'image');
assert.ok(tagged('arme_pistolet.png') && tagged('arme_pistolet_lum.png'), 'rendu du maillage marque');
assert.ok(!tagged('arme_revolver.png') && !tagged('arme_revolver_lum.png'), 'repli SDF non marque');

// un worker qui plante (ici : l'OBJ illisible dans les workers seulement, via -r herite par les workers) doit
// arreter le rendu avec le code 1, sans image a moitie SDF, au lieu de bloquer runAll
const crash = path.join(out, 'crash-worker.js');
fs.writeFileSync(crash, `if (!require('worker_threads').isMainThread) {
  const fs = require('fs'), read = fs.readFileSync;
  fs.readFileSync = (f, ...a) => { if (String(f).endsWith('.obj')) throw new Error('plantage de test'); return read(f, ...a); };
}\n`);
const crashOut = path.join(out, 'crash');
const r = spawnSync(process.execPath, ['-r', crash, path.join(__dirname, '..', 'render.js'), crashOut, '--w', '320', '--h', '180',
  '--weapons', '--only', 'pistolet', '--models', models], { encoding: 'utf8', timeout: 300000 });
assert.ok(!r.error, 'le rendu ne doit pas bloquer : ' + (r.error && r.error.message));
assert.strictEqual(r.status, 1, 'code de sortie apres un plantage de worker\n' + r.stdout + r.stderr);
assert.match(r.stderr, /rendu interrompu : plantage de test/);
assert.ok(!fs.existsSync(path.join(crashOut, 'arme_pistolet.png')), 'aucune image apres un plantage');
console.log('plantage de worker : code 1, ' + r.stderr.trim());
console.log('OK', out);
