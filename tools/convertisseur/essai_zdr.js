// Refait des morceaux deja convertis par OpenSix et compare octet par octet.
// node essai_zdr.js <dossier out de tranches.py> <dossier des .zdr> [morceaux...]
const fs = require('fs'), path = require('path'), Z = require('./zdr.js'); Z.cards(JSON.parse(fs.readFileSync(path.join(__dirname, 'fiches.json'))));
const [, , src, ref, ...want] = process.argv, mats = fs.readFileSync(src + '/matieres.txt', 'utf8').trim().split(/\r?\n/).map(l => l.split(' ')), cache = {};
const f32 = p => { const b = fs.readFileSync(p); return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); };
function tex(f, kind, srgb, normal) {
  if (cache[f]) return cache[f]; const b = fs.readFileSync(`${src}/tex/${f}.bgra`), px = new Uint8Array(b.subarray(8)); if (normal) for (let i = 0; i < px.length; i += 4) px[i] = 255, px[i + 3] = 255;
  return cache[f] = Z.texture(b.readUInt32LE(0), b.readUInt32LE(4), px, kind, srgb);
}
let bad = 0;
for (const n of want.length ? want : fs.readdirSync(src).filter(n => fs.existsSync(`${src}/${n}/piece.bin`))) {
  const t0 = Date.now(), b = fs.readFileSync(`${src}/${n}/piece.bin`), g = [], M = {}; let o = 4;
  for (let k = b.readInt32LE(0); k > 0; k--) {
    const m = b.readInt32LE(o), nv = b.readInt32LE(o + 4), ni = b.readInt32LE(o + 8); o += 12; const cut = (a, l) => b.buffer.slice(b.byteOffset + a, b.byteOffset + a + l);
    g.push({ m, v: new Float32Array(cut(o, nv * 32)), idx: new Uint16Array(cut(o + nv * 32, ni * 2)) }); o += nv * 32 + ni * 2;
    const [s, r] = mats[m]; M[m] ??= { surface: s, cid: m, nid: r, color: tex('c' + m, s === 'S' ? 'dxt1' : 'dxt5', true), normal: r === '-1' ? null : tex('n' + r, 'dxt1', false, true) };
  }
  let coll = f32(`${src}/${n}/coll.bin`), box = null; const veil = f32(`${src}/${n}/murs.bin`);
  if (n.includes('porte')) { const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; coll.forEach((x, i) => { lo[i % 3] = Math.min(lo[i % 3], x); hi[i % 3] = Math.max(hi[i % 3], x); }); box = [lo, hi]; coll = new Float32Array(0); }
  const mine = Z.build('undead_map_' + n, g, M, coll, veil, box), real = fs.readFileSync(`${ref}/undead_map_${n}.zdr`), sys = 16 + (real.readUInt32LE(8) & ~15) >>> 0;
  if (process.env.SORTIE) fs.writeFileSync(`${process.env.SORTIE}/${n}.zdr`, mine);
  let ds = 0, dg = 0, first = []; for (let i = 0; i < Math.min(mine.length, real.length); i++) if (mine[i] !== real[i]) { if (i < sys) { ds++; if (first.length < 12) first.push((i - 16).toString(16)); } else dg++; }
  const ok = mine.length === real.length; bad += !ok; console.log(n, ok ? 'taille ok' : `TAILLE ${mine.length} / ${real.length}`, `structure ${ds}/${sys} differents, donnees ${dg}/${real.length - sys}`, `${Date.now() - t0} ms`, first.join(' '));
}
process.exit(bad ? 1 : 0);
