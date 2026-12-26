'use strict';
// node tools/box-render/test/arme3d-test.js : l'ecriture des modeles 3D, comparee au couvercle deja vu en jeu.
const assert = require('assert'), fs = require('fs'), path = require('path');
const A = require('../arme3d.js'), dir = path.join(__dirname, '..', '..', '..', 'assets', 'boite3d'), lid = path.join(dir, 'undead_lid.zdr');

// 1. empreintes de noms : celles des textures du couvercle, ecrites par OpenSix
const f = fs.readFileSync(lid), V = f.readUInt32LE(8) & 0x7FFFFFF0, s = f.subarray(16, 16 + V), g = f.subarray(16 + V);
const at = a => Number(s.readBigUInt64LE(a)) - 0x50000000, gat = a => Number(s.readBigUInt64LE(a)) - 0x60000000;
const names = ['undead_lid_couleur', 'undead_lid_normale_n', 'undead_lid_surface_brut_s', 'undead_lid_plain_s2'];
for (const n of names) {
  const b = Buffer.alloc(8); b.writeBigUInt64LE(A.murmur64(n));
  assert(s.includes(b), 'empreinte 64 bits de ' + n);
  const c = Buffer.alloc(4); c.writeUInt32LE(A.joaat(n)); assert(s.includes(c), 'empreinte 32 bits de ' + n);
}
// 2. sommets et triangles du couvercle, refaits depuis notre maillage : les memes octets
const m = fs.readFileSync(path.join(dir, 'couvercle.mesh')), tp = A.readTemplate(lid);
let p = 4; const shift = [0, Math.fround(0.418), Math.fround(0.07)], pieces = [];
for (let k = 0; k < m.readInt32LE(0); k++) {
  const glow = m.readInt32LE(p), nv = m.readInt32LE(p + 4), ni = m.readInt32LE(p + 8); p += 12;
  const F = i => m.readFloatLE(p + i * 4), raw = []; const vp = p; p += nv * 32;
  for (let i = 0; i < ni; i += 3) { const t = [0, 4, 8].map(o => m.readUInt32LE(p + i * 4 + o)); if (t[0] !== t[1] && t[1] !== t[2] && t[2] !== t[0]) raw.push(...t); }
  p += ni * 4;
  const used = [...new Set(raw)].sort((a, b) => a - b), id = new Map(used.map((v, i) => [v, i])), n = used.length;
  const P = new Float32Array(n * 3), N = new Float32Array(n * 3), U = new Float32Array(n * 2);
  used.forEach((v, i) => { const q = vp + v * 32, r = o => m.readFloatLE(q + o * 4); for (let c = 0; c < 3; c++) { P[i * 3 + c] = r(c) + shift[c]; N[i * 3 + c] = r(3 + c); } U[i * 2] = r(6); U[i * 2 + 1] = r(7); });
  pieces.push({ glow, n, P, N, U, I: raw.map(v => id.get(v)) });
}
const low = [0, 1, 2].map(k => s.readFloatLE(0x30 + k * 4)), high = [0, 1, 2].map(k => s.readFloatLE(0x40 + k * 4));
const model = at(at(at(0x50))), geos = at(model + 8);
pieces.forEach((g0, k) => {
  if (g0.glow) return;
  const e = A.encode(tp, g0, low, high), geo = at(geos + k * 8), vb = at(geo + 8), q = at(geo + 0x40), ib = at(q);
  const v = g.subarray(gat(vb + 0x18), gat(vb + 0x18) + s.readUInt32LE(vb + 8) * 4), x = g.subarray(gat(ib + 0x18), gat(ib + 0x18) + s.readUInt32LE(ib + 8) * 4);
  assert.strictEqual(e.d.length, v.length); assert.strictEqual(e.idx.length, x.length);
  let dx = 0, far = 0;
  for (let o = 0; o < v.length; o += 4) {  // par mot de 32 bits, selon le flux
    const a = v.readUInt32LE(o), b = e.d.readUInt32LE(o), nor = e.decl.readUInt32LE(4 * 4), pos = e.decl.readUInt32LE(0);
    if (o >= nor && o < nor + g0.n * 4) {
      const c = (b ^ (1 << 30)) >>> 0;  // sens du relief : inverse d'OpenSix, voulu
      far += [[0, 255], [8, 255], [16, 127], [23, 127], [30, 1]].some(([k, m]) => Math.abs((a >>> k & m) - (c >>> k & m)) > 1);
    } else if (o >= pos && o < pos + g0.n * 8) {
      if ((o - pos) % 8) continue;
      const w = (h, l) => [l >>> 8, (l & 255) | (h & 0xFFFF) << 8, h >>> 16], q = w(v.readUInt32LE(o + 4), a), r = w(e.d.readUInt32LE(o + 4), b);
      far += q.some((x, k) => Math.abs(x - r[k]) > 2);
    } else far += a !== b;
  }
  for (let i = 0; i < x.length; i++) dx += x[i] !== e.idx[i];
  console.log(`couvercle, piece ${k} : ${g0.n} sommets, ${far} ecarts au-dela de l'arrondi ; triangles ${dx}/${x.length}`);
  assert(far <= 3 && dx / x.length < 0.001, 'memes donnees a l\'arrondi pres');
  assert.strictEqual(e.meshlets, s.readUInt16LE(q + 8)); assert.strictEqual(e.tris, s.readUInt16LE(q + 0xA));
});
console.log('arme3d : ok');
