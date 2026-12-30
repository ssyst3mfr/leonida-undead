// Bonus au sol : node 3_zdr.js <dossier de 2_or.py> <sortie> -> undead_bonus_<nom>.zdr, textures comprises.
'use strict';
const fs = require('fs'), path = require('path'), arme = require('../box-render/arme3d.js');
const NAMES = { crane: 'mort', x2: 'double', munitions: 'munitions', bombe: 'nuke' };  // memes noms que kDrop dans src\drops.h
const [src, out] = process.argv.slice(2), tp = arme.readTemplate(path.join(__dirname, '../../assets/boite3d/undead_lid.zdr'));
const flat = (r, v, b) => { const a = new Uint8Array(16 * 16 * 3); for (let i = 0; i < a.length; i += 3) { a[i] = r; a[i + 1] = v; a[i + 2] = b; } return a; };
for (const [from, to] of Object.entries(NAMES)) {
  const m = JSON.parse(fs.readFileSync(path.join(src, from + '.mesh.json'))), n = m.V.length, id = 'undead_bonus_' + to;
  const g = { n, P: new Float64Array(n * 3), N: new Float64Array(n * 3), U: new Float64Array(n * 2), I: m.I, mat: 0 };
  m.V.forEach((v, i) => { g.P.set(v.slice(0, 3), i * 3); g.N.set(v.slice(3, 6), i * 3); g.U.set(v.slice(6), i * 2); });
  const picture = k => { const im = arme.readPng(path.join(src, `${from}_${k}.png`)), s = im.w || im.width; return [arme.shrink(im, s), s]; };
  const [color, cs] = picture('couleur'), [surface, ss] = picture('surface');
  const tex = new Map([['undead_uni', arme.makeTexture(flat(0, 0, 128), 16, false)], ['undead_plat', arme.makeTexture(flat(128, 128, 255), 16, false)],
    [id, arme.makeTexture(color, cs, true)], [id + '_s', arme.makeTexture(surface, ss, false)]]);
  const r = arme.build(id, tp, [g], [{ color: id, normal: 'undead_plat', surface: id + '_s' }], tex);
  fs.mkdirSync(out, { recursive: true });
  fs.writeFileSync(path.join(out, id + '.zdr'), r.file);
  console.log(id, r.tris, 'triangles', (r.file.length / 1048576).toFixed(1), 'Mo', r.low.map(x => x.toFixed(2)).join(' '), '->', r.high.map(x => x.toFixed(2)).join(' '));
}
