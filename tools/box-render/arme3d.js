'use strict';
// Les armes de la boite mystere en vrais modeles 3D, fabriques chez le joueur a partir de SON jeu.
// Entree : <nom>.glb + <nom>.obj de SixNG (maillage, relief, usure). Sortie : undead_arme_v1_<nom>.zdr, charge par le mod
// comme la caisse (src\box3d_load.h). Rien du jeu n'est livre avec le mod.
//   node arme3d.js <dossier des modeles> <undead_lid.zdr> <dossier de sortie> [nom,nom... ou -] [punch]
// punch : undead_punch_v1_<nom>.zdr, la meme arme aux couleurs de la machine Pack a Punch (src\punch.h).
//
// Port en JavaScript de l'ecriture d'objets d'OpenSix (GPL-3.0, github.com/mybugga/OpenSix, eaaebd9) : Gta6ObjectModel,
// Gta6GeometryWriter, Gta6TextureWriter, Gta6SwizzleLayout. La fiche du shader, la disposition des sommets et la
// collision sont reprises de notre couvercle, deja vu en jeu.
const fs = require('fs'), path = require('path'), zlib = require('zlib');

const SYS = 0x50000000, GFX = 0x60000000, CHUNK = 0x10000;
const STANDARD = 0xBCF03FC1;                       // shader des objets opaques
const DIFFUSE = 0xC8E8C282, NORMAL = 0x1E77BF4C, SURFACE = 0xC6F46E79, SPEC2 = 0x739E3D0D;

// ---------------------------------------------------------------- empreintes
function joaat(s) {
  let h = 0;
  for (const b of Buffer.from(s.toLowerCase())) { h = (h + b) >>> 0; h = (h + (h << 10)) >>> 0; h = (h ^ (h >>> 6)) >>> 0; }
  h = (h + (h << 3)) >>> 0; h = (h ^ (h >>> 11)) >>> 0;
  return (h + (h << 15)) >>> 0;
}
function murmur64(s) {  // MurmurHash3 x64 128 bits, 64 premiers bits, graine 0
  const M = (1n << 64n) - 1n, c1 = 0x87c37b91114253d5n, c2 = 0x4cf5ad432745937fn, d = Buffer.from(s.toLowerCase());
  const rot = (x, r) => ((x << BigInt(r)) | (x >> BigInt(64 - r))) & M;
  const k1f = k => rot((k * c1) & M, 31) * c2 & M, k2f = k => rot((k * c2) & M, 33) * c1 & M;
  let h1 = 0n, h2 = 0n, i = 0;
  for (; i + 16 <= d.length; i += 16) {
    h1 ^= k1f(d.readBigUInt64LE(i)); h1 = (rot(h1, 27) + h2) & M; h1 = (h1 * 5n + 0x52dce729n) & M;
    h2 ^= k2f(d.readBigUInt64LE(i + 8)); h2 = (rot(h2, 31) + h1) & M; h2 = (h2 * 5n + 0x38495ab5n) & M;
  }
  const t = Buffer.alloc(16); d.copy(t, 0, i);
  if (d.length - i > 8) h2 ^= k2f(t.readBigUInt64LE(8));
  if (d.length - i > 0) h1 ^= k1f(t.readBigUInt64LE(0));
  const n = BigInt(d.length); h1 ^= n; h2 ^= n; h1 = (h1 + h2) & M; h2 = (h2 + h1) & M;
  const mix = k => { k ^= k >> 33n; k = k * 0xff51afd7ed558ccdn & M; k ^= k >> 33n; k = k * 0xc4ceb9fe1a85ec53n & M; return k ^ (k >> 33n); };
  return (mix(h1) + mix(h2)) & M;
}

// ---------------------------------------------------------------- PNG (8 bits, RGB ou RGBA, non entrelace)
function readPng(file) {
  const d = fs.readFileSync(file);
  let p = 8, w = 0, h = 0, ch = 0; const idat = [];
  while (p + 8 <= d.length) {
    const n = d.readUInt32BE(p), k = d.toString('latin1', p + 4, p + 8), a = p + 8;
    if (k === 'IHDR') {
      w = d.readUInt32BE(a); h = d.readUInt32BE(a + 4);
      ch = { 0: 1, 2: 3, 4: 2, 6: 4 }[d[a + 9]];
      if (d[a + 8] !== 8 || !ch || d[a + 12]) throw new Error('PNG non lu : ' + path.basename(file));
    } else if (k === 'IDAT') idat.push(d.subarray(a, a + n));
    p = a + n + 4;
  }
  const r = zlib.inflateSync(Buffer.concat(idat)), s = w * ch, px = Buffer.alloc(s * h);
  for (let y = 0; y < h; y++) {
    const f = r[y * (s + 1)], i = y * (s + 1) + 1, o = y * s;
    for (let x = 0; x < s; x++) {
      const a = x >= ch ? px[o + x - ch] : 0, b = y ? px[o + x - s] : 0, c = x >= ch && y ? px[o + x - s - ch] : 0;
      let q = 0;
      if (f === 1) q = a; else if (f === 2) q = b; else if (f === 3) q = (a + b) >> 1;
      else if (f === 4) { const e = a + b - c, pa = Math.abs(e - a), pb = Math.abs(e - b), pc = Math.abs(e - c); q = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      px[o + x] = r[i + x] + q;
    }
  }
  return { w, h, ch, px };
}
// Reduite a size x size (moyenne), en 3 canaux.
function shrink(im, size) {
  const out = new Uint8Array(size * size * 3), g = im.ch < 3;
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const x0 = Math.floor(x * im.w / size), x1 = Math.max(x0 + 1, Math.floor((x + 1) * im.w / size));
    const y0 = Math.floor(y * im.h / size), y1 = Math.max(y0 + 1, Math.floor((y + 1) * im.h / size));
    let r = 0, v = 0, b = 0;
    for (let j = y0; j < y1; j++) for (let i = x0; i < x1; i++) { const o = (j * im.w + i) * im.ch; r += im.px[o]; v += im.px[g ? o : o + 1]; b += im.px[g ? o : o + 2]; }
    const n = (x1 - x0) * (y1 - y0), o = (y * size + x) * 3;
    out[o] = r / n + 0.5; out[o + 1] = v / n + 0.5; out[o + 2] = b / n + 0.5;
  }
  return out;
}

// ---------------------------------------------------------------- BC7 mode 6 (opaque)
const W4 = [0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64];
function bc7Block(b, out, at) {  // b : 48 octets RVB
  let m0 = 0, m1 = 0, m2 = 0;
  for (let i = 0; i < 48; i += 3) { m0 += b[i]; m1 += b[i + 1]; m2 += b[i + 2]; }
  m0 /= 16; m1 /= 16; m2 /= 16;
  let xx = 0, xy = 0, xz = 0, yy = 0, yz = 0, zz = 0;
  for (let i = 0; i < 48; i += 3) { const x = b[i] - m0, y = b[i + 1] - m1, z = b[i + 2] - m2; xx += x * x; xy += x * y; xz += x * z; yy += y * y; yz += y * z; zz += z * z; }
  let ax = xx + 1e-3, ay = xy + (yy >= xx ? 1 : 0), az = xz;
  if (yy > xx && yy > zz) { ax = xy; ay = yy; az = yz; } else if (zz > xx) { ax = xz; ay = yz; az = zz; }
  for (let k = 0; k < 4; k++) {
    const x = xx * ax + xy * ay + xz * az, y = xy * ax + yy * ay + yz * az, z = xz * ax + yz * ay + zz * az, l = Math.hypot(x, y, z);
    if (l < 1e-9) break;
    ax = x / l; ay = y / l; az = z / l;
  }
  const l = Math.hypot(ax, ay, az) || 1; ax /= l; ay /= l; az /= l;
  let lo = 0, hi = 0;
  for (let i = 0; i < 48; i += 3) { const t = (b[i] - m0) * ax + (b[i + 1] - m1) * ay + (b[i + 2] - m2) * az; if (t < lo) lo = t; if (t > hi) hi = t; }
  const q = v => { const n = Math.round((v - 1) / 2); return n < 0 ? 0 : n > 127 ? 127 : n; };  // bit de poids faible a 1
  let e = [q(m0 + ax * lo), q(m0 + ax * hi), q(m1 + ay * lo), q(m1 + ay * hi), q(m2 + az * lo), q(m2 + az * hi)];
  const idx = new Uint8Array(16);
  const pick = () => {
    const r0 = e[0] * 2 + 1, v0 = e[2] * 2 + 1, b0 = e[4] * 2 + 1, dr = e[1] * 2 + 1 - r0, dv = e[3] * 2 + 1 - v0, db = e[5] * 2 + 1 - b0;
    const n = dr * dr + dv * dv + db * db;
    for (let i = 0; i < 16; i++) {
      const t = n ? ((b[i * 3] - r0) * dr + (b[i * 3 + 1] - v0) * dv + (b[i * 3 + 2] - b0) * db) / n * 64 : 0;
      let k = Math.round(t / 64 * 15); k = k < 0 ? 0 : k > 15 ? 15 : k;
      if (k < 15 && Math.abs(W4[k + 1] - t) < Math.abs(W4[k] - t)) k++; else if (k && Math.abs(W4[k - 1] - t) < Math.abs(W4[k] - t)) k--;
      idx[i] = k;
    }
  };
  pick();
  if (idx[0] > 7) { e = [e[1], e[0], e[3], e[2], e[5], e[4]]; for (let i = 0; i < 16; i++) idx[i] = 15 - idx[i]; }
  let pos = at * 8;
  const put = (v, n) => { for (let i = 0; i < n; i++, pos++) if ((v >> i) & 1) out[pos >> 3] |= 1 << (pos & 7); };
  put(64, 7); for (const v of e) put(v, 7); put(127, 7); put(127, 7); put(3, 2); put(idx[0], 3);
  for (let i = 1; i < 16; i++) put(idx[i], 4);
}
function bc7(rgb, size) {
  const n = Math.max(1, size >> 2), out = new Uint8Array(n * n * 16), b = new Uint8Array(48);
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    for (let j = 0; j < 4; j++) for (let i = 0; i < 4; i++) {
      const o = (Math.min(size - 1, y * 4 + j) * size + Math.min(size - 1, x * 4 + i)) * 3, k = (j * 4 + i) * 3;
      b[k] = rgb[o]; b[k + 1] = rgb[o + 1]; b[k + 2] = rgb[o + 2];
    }
    bc7Block(b, out, (y * n + x) * 16);
  }
  return out;
}
const half = (a, s) => {
  const n = s >> 1, o = new Uint8Array(n * n * 3);
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) for (let c = 0; c < 3; c++) {
    const p = (y * 2 * s + x * 2) * 3 + c; o[(y * n + x) * 3 + c] = (a[p] + a[p + 3] + a[p + s * 3] + a[p + s * 3 + 3] + 2) >> 2;
  }
  return o;
};

// ---------------------------------------------------------------- tuiles 4 Ko du GPU, elements de 16 octets
const BITS = 'y0 y1 x0 x1 y2 x2 y3 x3'.split(' ');
const tileTable = ax => Array.from({ length: 16 }, (_, v) => BITS.reduce((s, b, p) => b[0] === ax && (v >> +b[1]) & 1 ? s | 1 << p : s, 0));
const TX = tileTable('x'), TY = tileTable('y');
function tile(levels) {  // levels : [{ n (elements par cote), data }]
  const L = levels.length, al = v => (v + 15) & ~15;
  let tail = L;
  if (L > 1) for (let i = 0; i < L; i++) if (levels[i].n <= 8 && L - i <= 8) { tail = i; break; }
  let total = tail < L ? 0x1000 : 0; const off = [];
  for (let i = tail - 1; i >= 0; i--) { off[i] = total; total += al(levels[i].n) ** 2 * 16; }
  const out = Buffer.alloc(total);
  levels.forEach(({ n, data }, i) => {
    const src = Buffer.from(data.buffer, data.byteOffset, data.length);
    let tx = 0, ty = 0;
    if (i >= tail) {
      const k = 7 - (i - tail), pl = (k > 6 ? 16 << k : k << 8) / 16;
      BITS.forEach((b, p) => { if ((pl >> p) & 1) { if (b[0] === 'x') tx |= 1 << +b[1]; else ty |= 1 << +b[1]; } });
    }
    for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
      const a = i >= tail ? (TX[x + tx] + TY[y + ty]) * 16
        : off[i] + ((y >> 4) * (al(n) >> 4) + (x >> 4)) * 0x1000 + (TX[x & 15] + TY[y & 15]) * 16;
      src.copy(out, a, (y * n + x) * 16, (y * n + x) * 16 + 16);
    }
  });
  return out;
}
function makeTexture(rgb, size, srgb) {
  const levels = [];
  for (let s = size, a = rgb; ; a = half(a, s), s >>= 1) { levels.push({ n: Math.max(1, s >> 2), data: bc7(a, s) }); if (s === 1) break; }
  const pixels = tile(levels), b = Buffer.alloc(0x70);
  b.writeUInt32LE(pixels.length / 16, 8); b.writeUInt16LE(16, 0xC); b.writeUInt16LE(8, 0xE); b.writeUInt32LE(0x980, 0x10);
  b.writeUInt16LE(size, 0x38); b.writeUInt16LE(size, 0x3A); b.writeUInt16LE(1, 0x3C); b[0x3E] = 1; b[0x3F] = srgb ? 99 : 98;
  b[0x40] = 5; b[0x42] = levels.length; b.writeUInt32LE(0x10000, 0x44); b.writeUInt32LE(2, 0x4C); b.writeBigUInt64LE(0xFFFFFFFFFFFF0241n, 0x60);
  return { block: b, pixels };
}

// ---------------------------------------------------------------- ressource : le systeme du couvercle, puis nos blocs
class Section {
  constructor(base, first) { this.base = base; this.parts = first ? [first] : []; this.size = first ? first.length : 0; }
  add(data, align = 16) {
    if (typeof data === 'number') data = Buffer.alloc(data);
    const pad = -this.size & (align - 1);
    if (pad) { this.parts.push(Buffer.alloc(pad)); this.size += pad; }
    const at = this.base + this.size;
    this.parts.push(data); this.size += data.length;
    return { d: data, at };
  }
  end() {  // plus de 64 Ko : multiple entier de 64 Ko, un seul morceau en memoire
    const n = this.size > CHUNK ? CHUNK : 16, pad = (n - this.size % n) % n;
    return Buffer.concat([...this.parts, Buffer.alloc(pad)]);
  }
}
const link = (b, at, to, tag = 0) => b.d.writeBigUInt64LE(BigInt(to.at === undefined ? to : to.at) | BigInt(tag), at);
const list = (b, at, items, n) => { link(b, at, items); b.d.writeUInt16LE(n, at + 8); b.d.writeUInt16LE(n, at + 10); };

function readTemplate(file) {
  const f = fs.readFileSync(file);
  if (f.toString('latin1', 0, 4) !== 'RSC8' || f.readUInt32LE(4) !== 0x1FB1) throw new Error('modele de depart illisible');
  const V = f.readUInt32LE(8) & 0x7FFFFFF0, s = Buffer.from(f.subarray(16, 16 + V)), g = f.subarray(16 + V);
  const u = a => s.readUInt32LE(a), ptr = a => { const p = Number(s.readBigUInt64LE(a) & 0xFFFFFFFFFFFn); return p ? p - SYS : -1; };
  const group = ptr(0x10), shaders = ptr(group + 0x10);
  for (let i = 0; i < s.readUInt16LE(group + 0x18); i++) {
    const sh = ptr(shaders + i * 8);
    if (u(sh) !== STANDARD) continue;
    const values = ptr(sh + 8), ptrs = ptr(sh + 0x10), table = ptr(sh + 0x20), slots = [];
    for (let k = 0; k < s[table + 1]; k++) {
      const r = ptr(ptrs + k * 8);
      slots.push({ param: u(table + 8 + k * 8), ref: r < 0 ? null : Buffer.from(s.subarray(r, r + 0x50)) });
    }
    const model = ptr(ptr(ptr(0x50))), geos = ptr(model + 8), index = ptr(model + 0x20);
    for (let k = 0; k < s.readUInt16LE(model + 0x10); k++) {
      if (s.readUInt16LE(index + k * 2) !== i) continue;
      const geo = ptr(geos + k * 8), vb = ptr(geo + 8), data = Number(s.readBigUInt64LE(vb + 0x18)) - GFX;
      const ib = Number(s.readBigUInt64LE(ptr(ptr(geo + 0x40)) + 0x18)) - GFX, dec = ptr(vb + 0x40);
      return { sys: s, shader: Buffer.from(s.subarray(sh, sh + 0x40)), values: Buffer.from(s.subarray(values, ptrs)), valuesAt: values + SYS,
        table: Buffer.from(s.subarray(table, table + 8 + s[table + 4] * 8)), slots, decl: Buffer.from(s.subarray(dec, dec + 0x13C)),
        head: Buffer.from(g.subarray(data, data + 0x80)), flags: (g.readUInt32LE(ib) & 0xFFFF0000) >>> 0 };
    }
  }
  throw new Error('modele de depart sans shader opaque');
}

// ---------------------------------------------------------------- geometrie
const f16 = new Float32Array(1), u16 = new Uint32Array(f16.buffer);
function halfUp(v) {  // demi-flottant arrondi vers le haut, v > 0
  f16[0] = v; const e = (u16[0] >>> 23) - 112, m = u16[0] & 0x7FFFFF;
  if (e <= 0) return Math.ceil(v * 16777216);
  return (e << 10 | m >> 13) + (m & 0x1FFF ? 1 : 0);
}
const unorm = (v, m) => Math.min(m, Math.max(0, Math.round((v + 1) / 2 * m)));
function octa(x, y, z) {
  const s = Math.abs(x) + Math.abs(y) + Math.abs(z) || 1; x /= s; y /= s; z /= s;
  return z >= 0 ? [x, y] : [(1 - Math.abs(y)) * (x >= 0 ? 1 : -1), (1 - Math.abs(x)) * (y >= 0 ? 1 : -1)];
}
function tangents(g) {
  const n = g.n, T = new Float64Array(n * 3), B = new Float64Array(n * 3), out = new Float32Array(n * 4), { P, N, U, I } = g;
  for (let t = 0; t < I.length; t += 3) {
    const a = I[t], b = I[t + 1], c = I[t + 2];
    const ux = U[b * 2] - U[a * 2], uy = U[b * 2 + 1] - U[a * 2 + 1], vx = U[c * 2] - U[a * 2], vy = U[c * 2 + 1] - U[a * 2 + 1], det = ux * vy - vx * uy;
    if (Math.abs(det) < 1e-12) continue;
    for (let k = 0; k < 3; k++) {
      const e1 = P[b * 3 + k] - P[a * 3 + k], e2 = P[c * 3 + k] - P[a * 3 + k], s = (e1 * vy - e2 * uy) / det, r = (e2 * ux - e1 * vx) / det;
      for (const v of [a, b, c]) { T[v * 3 + k] += s; B[v * 3 + k] += r; }
    }
  }
  for (let v = 0; v < n; v++) {
    const x = N[v * 3], y = N[v * 3 + 1], z = N[v * 3 + 2], d = x * T[v * 3] + y * T[v * 3 + 1] + z * T[v * 3 + 2];
    let a = T[v * 3] - x * d, b = T[v * 3 + 1] - y * d, c = T[v * 3 + 2] - z * d;
    if (a * a + b * b + c * c < 1e-12) { if (Math.abs(z) < 0.9) { a = y; b = -x; c = 0; } else { a = 0; b = z; c = -y; } }
    const l = Math.hypot(a, b, c) || 1; a /= l; b /= l; c /= l;
    out.set([a, b, c, (y * c - z * b) * B[v * 3] + (z * a - x * c) * B[v * 3 + 1] + (x * b - y * a) * B[v * 3 + 2] < 0 ? -1 : 1], v * 4);
  }
  return out;
}
function encode(tp, g, low, high) {
  const n = g.n, decl = Buffer.from(tp.decl), els = [], off = {};
  let at = 0x80;
  for (let s = 0; s < 52; s++) if (tp.decl[0xD0 + s]) els.push({ s, stride: tp.decl[0xD0 + s], f: tp.decl[0x104 + s] });
  for (let s = 0; s < 52; s++) decl.writeUInt32LE(0x80, s * 4);
  for (const e of els) { at = (at + 3) & ~3; off[e.s] = at; decl.writeUInt32LE(at, e.s * 4); at += e.stride * n; }
  decl.writeUInt32LE((n << 10 | (tp.decl.readUInt32LE(0x138) & 0x3FF)) >>> 0, 0x138);
  const d = Buffer.alloc((at + 3) & ~3), old = new Map(els.map(e => [tp.decl.readUInt32LE(e.s * 4), e.s]));
  tp.head.copy(d);
  for (let i = 0; i < 0x5C; i += 4) {
    const v = d.readUInt32LE(i);
    if (v) d.writeUInt32LE(((off[old.get((v >>> 8) * 2)] / 2) << 8 | (v & 0xFF)) >>> 0, i);
  }
  const { P, N, U } = g, T = tangents(g), ext = [0, 1, 2].map(k => Math.max(1e-6, high[k] - low[k]));
  for (const e of els) {
    const o = off[e.s];
    if (e.s === 0 && e.f === 16) {
      const [ord, a, b, c] = ext[0] <= ext[1] && ext[0] <= ext[2] ? [0, 2, 1, 0] : ext[1] <= ext[2] ? [1, 2, 0, 1] : [2, 0, 1, 2];
      const sc = [Math.fround(ext[a] / 0xFFFFFF), Math.fround(ext[b] / 0xFFFFFF), Math.fround(ext[c] / 0xFFFF)], mi = [low[a], low[b], low[c]].map(Math.fround);
      for (let k = 0; k < 3; k++) { d.writeFloatLE(mi[k], 0x60 + k * 4); d.writeFloatLE(sc[k], 0x70 + k * 4); }
      d.writeUInt32LE(ord, 0x6C);
      const q = (v, k, m) => Math.min(m, Math.max(0, Math.round((v - mi[k]) / sc[k])));
      for (let i = 0; i < n; i++) {
        const x = q(P[i * 3 + a], 0, 0xFFFFFF), y = q(P[i * 3 + b], 1, 0xFFFFFF), z = q(P[i * 3 + c], 2, 0xFFFF);
        d.writeUInt32LE((x << 8 | (y & 0xFF)) >>> 0, o + i * 8); d.writeUInt32LE((y >>> 8 | z << 16) >>> 0, o + i * 8 + 4);
      }
    } else if (e.s === 24 || e.s === 25) d.fill(0xFF, o, o + e.stride * n);
    else if (e.s === 4 && e.f === 41) for (let i = 0; i < n; i++) {
      const [a, b] = octa(N[i * 3], N[i * 3 + 1], N[i * 3 + 2]), [x, y] = octa(T[i * 4], T[i * 4 + 1], T[i * 4 + 2]);
      // bit 30 a l'inverse d'OpenSix : releve sur 295 maillages du jeu, sinon le relief est eclaire du mauvais cote
      d.writeUInt32LE((unorm(a, 255) | unorm(b, 255) << 8 | unorm(x, 127) << 16 | unorm(y, 127) << 23 | (T[i * 4 + 3] < 0 ? 0 : 1 << 30)) >>> 0, o + i * 4);
    } else if ((e.s === 9 || e.s === 11) && e.f === 24) for (let i = 0; i < n; i++)
      d.writeUInt32LE((unorm(T[i * 4], 1023) | unorm(T[i * 4 + 1], 1023) << 10 | unorm(T[i * 4 + 2], 1023) << 20 | (T[i * 4 + 3] < 0 ? 0 : 3 << 30)) >>> 0, o + i * e.stride);
    else if (e.s === 28 || e.s === 29) for (let i = 0; i < n; i++) {
      if (e.f === 16) { d.writeFloatLE(U[i * 2], o + i * e.stride); d.writeFloatLE(U[i * 2 + 1], o + i * e.stride + 4); }
      else if (e.f === 38) for (let k = 0; k < 2; k++) d.writeInt16LE(Math.min(32767, Math.max(-32768, Math.round(U[i * 2 + k] * 8192))), o + i * e.stride + k * 2);
      else throw new Error('format de coordonnees inconnu ' + e.f);
    } else throw new Error(`sommets : element ${e.s} format ${e.f} inconnu`);
  }
  return { d, decl, ...meshlets(P, g.I, tp.flags) };
}
function meshlets(P, I, flags) {
  const M = [], T = [], R = []; let loc = new Map(), rs = 0, ts = 0;
  const flush = () => {
    if (!loc.size) return;
    const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9];
    for (let i = rs; i < R.length; i++) for (let k = 0; k < 3; k++) { const v = P[R[i] * 3 + k]; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; }
    const c = lo.map((v, k) => Math.min(0x7FF, Math.max(-0x800, Math.round((v + hi[k]) / 2 * 16 - 0.5))));
    let r = 0.001;
    for (let i = rs; i < R.length; i++) r = Math.max(r, Math.hypot(...c.map((v, k) => (v + 0.5) / 16 - P[R[i] * 3 + k])));
    M.push([loc.size, T.length - ts, rs, ts, c, halfUp(r * 1.0001)]);
    rs = R.length; ts = T.length; loc = new Map();
  };
  for (let t = 0; t < I.length; t += 3) {
    let add = 0;
    for (let k = 0; k < 3; k++) if (!loc.has(I[t + k])) add++;
    if (loc.size + add > 128 || T.length - ts >= 128) flush();
    let p = 0;
    for (let k = 0; k < 3; k++) { let v = loc.get(I[t + k]); if (v === undefined) { v = loc.size; loc.set(I[t + k], v); R.push(I[t + k]); } p |= v << k * 7; }
    T.push(p);
  }
  flush();
  const b = Buffer.alloc((12 + 16 * M.length + 4 * T.length + 2 * R.length + 15) & ~15);
  b.writeUInt32LE((flags | M.length) >>> 0, 0); b.writeUInt32LE(T.length, 4); b.writeUInt32LE(R.length, 8);
  let at = 12;
  for (const [nv, nt, r, t, c, rad] of M) {
    b.writeUInt32LE((nv - 1 | nt - 1 << 7 | (r >> 16 & 1) << 14 | rad << 16) >>> 0, at); b.writeUInt32LE(((t & 0xFFFF) << 16 | (r & 0xFFFF)) >>> 0, at + 4);
    b.writeUInt32LE((0x800 + c[0] | 0x800 + c[1] << 12) >>> 0, at + 8); b.writeUInt32LE(0x800 + c[2], at + 12); at += 16;
  }
  for (const t of T) { b.writeUInt32LE(t, at); at += 4; }
  for (const r of R) { b.writeUInt16LE(r, at); at += 2; }
  return { idx: b, meshlets: M.length, tris: T.length, refs: R.length };
}
function density(g) {
  const v = [], { P, U, I } = g;
  for (let t = 0; t < I.length; t += 3) {
    const [a, b, c] = [I[t], I[t + 1], I[t + 2]], e = [0, 1, 2].map(k => P[b * 3 + k] - P[a * 3 + k]), f = [0, 1, 2].map(k => P[c * 3 + k] - P[a * 3 + k]);
    const s = Math.hypot(e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]);
    if (s > 1e-10) v.push(Math.sqrt(Math.abs((U[b * 2] - U[a * 2]) * (U[c * 2 + 1] - U[a * 2 + 1]) - (U[b * 2 + 1] - U[a * 2 + 1]) * (U[c * 2] - U[a * 2])) / s));
  }
  v.sort((a, b) => a - b);
  return v.length ? v[v.length >> 1] : 1;
}

// pieces : [{ n, P, N, U, I, mat }] ; mats : [{ color, normal, surface }] noms ; textures : Map nom -> { block, pixels }
function build(name, tp, pieces, mats, textures) {
  const sys = new Section(SYS, Buffer.from(tp.sys)), gfx = new Section(GFX), root = { d: sys.parts[0], at: SYS };
  const low = [1e9, 1e9, 1e9], high = [-1e9, -1e9, -1e9];
  for (const g of pieces) {
    g.lo = [1e9, 1e9, 1e9]; g.hi = [-1e9, -1e9, -1e9];
    for (let i = 0; i < g.P.length; i++) { const k = i % 3, v = g.P[i]; if (v < g.lo[k]) g.lo[k] = v; if (v > g.hi[k]) g.hi[k] = v; }
    for (let k = 0; k < 3; k++) { low[k] = Math.min(low[k], g.lo[k]); high[k] = Math.max(high[k], g.hi[k]); }
  }
  const vec = (b, at, v, w = 0) => { [...v, w].forEach((x, i) => b.d.writeFloatLE(x, at + i * 4)); };
  vec(root, 0x20, low.map((v, k) => (v + high[k]) / 2), Math.hypot(...low.map((v, k) => high[k] - v)) / 2);
  vec(root, 0x30, low); vec(root, 0x40, high);
  root.d.fill(0, 0x50, 0x90);
  link(root, 0xA8, sys.add(Buffer.from(name + '.#dr\0', 'latin1')));
  const nameRecord = n => {
    const r = sys.add(0x20);
    r.d.writeUInt32LE(6, 0); r.d.writeUInt32LE(joaat(n), 8); r.d.writeBigUInt64LE(murmur64(n), 0x18); link(r, 0x10, r, 5);
    return r;
  };
  const pointers = items => { const a = sys.add(items.length * 8); items.forEach((x, i) => x && link(a, i * 8, x)); return a; };

  // matieres
  const shaders = mats.map(m => {
    const sh = sys.add(Buffer.from(tp.shader)), val = sys.add(Buffer.from(tp.values));
    for (let at = 0; at + 8 <= tp.values.length; at += 8) {
      const p = tp.values.readBigUInt64LE(at), o = Number((p & ~7n) - BigInt(tp.valuesAt));
      if (p >= BigInt(SYS) && o >= 0 && o < tp.values.length) link(val, at, val.at + o, Number(p & 7n));
    }
    link(sh, 0x08, val); link(sh, 0x20, sys.add(Buffer.from(tp.table)));
    link(sh, 0x10, pointers(tp.slots.map(s => {
      if (!s.ref) return null;
      const n = { [DIFFUSE]: m.color, [NORMAL]: m.normal, [SURFACE]: m.surface, [SPEC2]: 'undead_uni' }[s.param];
      if (!n) throw new Error('case de texture inconnue ' + s.param.toString(16));
      const r = sys.add(Buffer.from(s.ref)); link(r, 0x30, nameRecord(n).at + 0x10);
      return r;
    })));
    return sh;
  });
  const sorted = [...textures].sort((a, b) => joaat(a[0]) - joaat(b[0])), keys = sys.add(sorted.length * 4);
  const blocks = sorted.map(([n, t], i) => {
    keys.d.writeUInt32LE(joaat(n), i * 4);
    const b = sys.add(Buffer.from(t.block));
    link(b, 0x18, gfx.add(t.pixels, 0x1000)); link(b, 0x28, b.at + 0x50); link(b, 0x30, nameRecord(n).at + 0x10);
    return b;
  });
  const dict = sys.add(0x40), group = sys.add(0x40);
  dict.d.writeUInt32LE(1, 0x18); list(dict, 0x20, keys, sorted.length); list(dict, 0x30, pointers(blocks), sorted.length);
  link(group, 0x08, dict); list(group, 0x10, pointers(shaders), shaders.length); link(root, 0x10, group);

  // geometries, un seul niveau de detail
  const buffer = (size, data, format, usage) => {
    const view = sys.add(0x20), b = sys.add(size);
    view.d.writeUInt32LE(0xFFFF0214, 0x10); view.d.writeUInt32LE(0xFFFFFFFF, 0x14);
    b.d.writeUInt32LE(data.length >> 2, 8); b.d.writeUInt32LE(format, 0xC); b.d.writeUInt32LE(usage, 0x10);
    link(b, 0x18, gfx.add(data)); link(b, 0x28, view);
    return b;
  };
  let tris = 0;
  const geos = pieces.map(g => {
    const e = encode(tp, g, low, high), v = buffer(0x50, e.d, 0x00090004, 0x1601), q = sys.add(0x20), o = sys.add(0x50);
    link(v, 0x40, sys.add(e.decl)); link(q, 0, buffer(0x40, e.idx, 0x00080004, 0x1380));
    q.d.writeUInt16LE(e.meshlets, 8); q.d.writeUInt16LE(e.tris, 0xA); q.d.writeUInt32LE((e.refs << 8) >>> 0, 0xC);
    link(o, 8, v); link(o, 0x40, q); tris += e.tris;
    o.d.writeBigUInt64LE(require('crypto').createHash('sha256').update(e.d).update(e.idx).digest().readBigUInt64LE(0) >> 1n & ~0x1FFn, 0x30);
    return o;
  });
  const N = pieces.length, model = sys.add(0x40), order = sys.add(N * 2), all = N > 1 ? [{ lo: low, hi: high }, ...pieces] : pieces, box = sys.add(all.length * 0x20);
  pieces.forEach((g, i) => order.d.writeUInt16LE(g.mat, i * 2));
  all.forEach((g, i) => { vec(box, i * 0x20, g.lo, g.lo[0]); vec(box, i * 0x20 + 0x10, g.hi, g.hi[0]); });
  list(model, 8, pointers(geos), N); model.d.writeUInt16LE(N, 0x16); link(model, 0x18, box); link(model, 0x20, order);
  model.d.writeUInt32LE(0x2400, 0x30); model.d.writeUInt32LE((N << 16 | N * 2 << 8 | 0xFF) >>> 0, 0x34);
  const lod = sys.add(0x10); list(lod, 0, pointers([model]), 1); link(root, 0x50, lod);
  for (let i = 0; i < 4; i++) root.d.writeFloatLE(9998, 0x70 + i * 4);
  root.d.writeUInt32LE(0xFF00 | 1 << tp.shader[0x39], 0x80);

  const reg = sys.add(0x70), den = sys.add(N * 16), tab = sys.add(N * 0x50);
  const ranges = r => { const b = sys.add(r.length * 4); r.forEach(([x, y], i) => { b.d.writeUInt16LE(x, i * 4); b.d.writeUInt16LE(y, i * 4 + 2); }); return b; };
  pieces.forEach((g, i) => {
    den.d.writeFloatLE(density(g), i * 16);
    [g.lo, g.hi, [1, 0, 0], [0, 1, 0], [0, 0, 1]].forEach((v, k) => vec(tab, i * 0x50 + k * 16, v));
  });
  list(reg, 0, den, N * 4); list(reg, 0x10, ranges([[0, 1]]), 1); list(reg, 0x20, ranges([[0, N]]), 1);
  list(reg, 0x30, ranges(pieces.map((_, i) => [i, i + 1])), N); list(reg, 0x40, tab, N); link(root, 0xB0, reg);

  const map = Number(root.d.readBigUInt64LE(8)) - SYS;
  root.d[map + 8] = 1; root.d[map + 9] = 1;
  const s = sys.end(), g = gfx.end(), h = Buffer.alloc(16);
  if (s.length > 0x7FFFFFF0 || g.length % CHUNK) throw new Error('taille impossible');
  h.write('RSC8', 'latin1'); h.writeUInt32LE(0x1FB1, 4); h.writeUInt32LE((s.length | 0xB) >>> 0, 8); h.writeUInt32LE((g.length | 1) >>> 0, 12);
  return { file: Buffer.concat([h, s, g]), tris, low, high };
}

// ---------------------------------------------------------------- lecture de SixNG
function readGlb(file) {
  const d = fs.readFileSync(file);
  if (d.toString('latin1', 0, 4) !== 'glTF') throw new Error('GLB illisible');
  return JSON.parse(d.toString('utf8', 20, 20 + d.readUInt32LE(12)));
}
function readObj(text) {  // une piece par matiere, repere du jeu (Z en haut, canon sur X)
  const P = [], N = [], U = [], by = new Map(); let cur = null;
  for (const line of text.split('\n')) {
    const s = line.trim().split(/\s+/);
    if (s[0] === 'v') P.push(+s[1], -s[3], +s[2]);
    else if (s[0] === 'vn') N.push(+s[1], -s[3], +s[2]);
    else if (s[0] === 'vt') U.push(+s[1], 1 - s[2]);
    else if (s[0] === 'usemtl') { const k = s.slice(1).join(' '); cur = by.get(k) || by.set(k, { mtl: k, v: [], id: new Map(), I: [] }).get(k); }
    else if (s[0] === 'f' && cur) {
      const f = s.slice(1).map(c => { let i = cur.id.get(c); if (i === undefined) { i = cur.v.length; cur.id.set(c, i); cur.v.push(c.split('/').map(x => parseInt(x, 10) - 1)); } return i; });
      for (let i = 1; i + 1 < f.length; i++) if (f[0] !== f[i] && f[i] !== f[i + 1] && f[i + 1] !== f[0]) cur.I.push(f[0], f[i], f[i + 1]);
    }
  }
  const out = [];
  for (const g of by.values()) {
    const n = g.v.length;
    if (!g.I.length) continue;
    if (n > 65536 || g.I.length / 3 > 65535) throw new Error('piece trop lourde');
    const p = new Float32Array(n * 3), m = new Float32Array(n * 3), u = new Float32Array(n * 2);
    g.v.forEach(([a, b, c], i) => {
      for (let k = 0; k < 3; k++) { p[i * 3 + k] = P[a * 3 + k]; m[i * 3 + k] = N[c * 3 + k]; }
      const l = Math.hypot(m[i * 3], m[i * 3 + 1], m[i * 3 + 2]) || 1;
      for (let k = 0; k < 3; k++) m[i * 3 + k] /= l;
      u[i * 2] = U[b * 2]; u[i * 2 + 1] = U[b * 2 + 1];
    });
    if ([p, m, u].some(a => a.some(v => !Number.isFinite(v)))) throw new Error('sommet illisible');
    out.push({ mtl: g.mtl, n, P: p, N: m, U: u, I: g.I });
  }
  if (!out.length) throw new Error('maillage vide');
  return out;
}

// ---------------------------------------------------------------- matieres : SixNG ne connait pas les couleurs des armes
// (finitions calculees par le shader du jeu). Couleur unie selon la piece ; usure et brillance : les cartes de l'arme.
const STEEL = { c: [70, 72, 77], bare: [168, 166, 160], metal: 0.9, r0: 0.58, r1: 0.3, wear: 0.75 };
const INOX = { c: [140, 142, 146], bare: [205, 204, 200], metal: 0.95, r0: 0.48, r1: 0.22, wear: 0.6 };
const POLYM = { c: [44, 45, 47], bare: [92, 92, 90], metal: 0, r0: 0.75, r1: 0.45, wear: 0.4 };
const OLIVE = { c: [74, 78, 55], bare: [128, 126, 104], metal: 0, r0: 0.75, r1: 0.45, wear: 0.5 };
const SAND = { c: [108, 92, 68], bare: [150, 136, 110], metal: 0, r0: 0.75, r1: 0.45, wear: 0.4 };
const WOOD = { c: [78, 45, 27], bare: [132, 90, 58], metal: 0, r0: 0.6, r1: 0.35, wear: 0.5 };
const FINISH = {
  revolver: [[/grip/, WOOD], [/./, INOX]], assaut_kz59: [[/handguard|stock|pgrip/, WOOD]], roquettes: [[/./, OLIVE]],
  precision: [[/stock|handguard|pgrip/, SAND]], precision_m306: [[/stock|handguard/, WOOD]],
};
const finish = (weapon, mtl) => ((FINISH[weapon] || []).find(([r]) => r.test(mtl)) || [0, /(frame|grip|stock|handguard|cheekriser|_mag_)/i.test(mtl) ? POLYM : STEEL])[1];

function surfaces(f, spec, wear, size) {
  const color = new Uint8Array(size * size * 3), surface = new Uint8Array(size * size * 3);
  for (let i = 0; i < size * size; i++) {
    const o = i * 3, w = Math.min(1, (wear ? wear[o] : 30) / 200) * f.wear, gl = (spec ? spec[o + 1] : 140) / 255;
    for (let k = 0; k < 3; k++) color[o + k] = f.c[k] + (f.bare[k] - f.c[k]) * w + 0.5;
    surface[o] = 255 * (f.metal + (f.metal ? 0.05 * w : 0)); surface[o + 1] = 255 * (f.r0 + (f.r1 - f.r0) * Math.min(1, gl + 0.3 * w)); surface[o + 2] = 255;
  }
  return { color, surface };
}

// ---------------------------------------------------------------- habillage de la machine Pack a Punch
// Couleur en un point de l'arme (metres, repere du jeu) : des bandes de toutes les couleurs qui ondulent, separees par
// des filets clairs sur fond sombre. Calculee sur la position, pas sur la texture : le motif continue d'une piece a l'autre.
function punchColor(x, y, z) {
  y = Math.abs(y);
  const a = x * 21 + 1.7 * Math.sin(z * 34 + 0.6) + 1.1 * Math.sin(x * 47 - z * 29) + y * 40;
  const b = z * 38 - x * 9 + 1.5 * Math.sin(x * 26 + 1.9) + y * 40;
  const hue = (((a * 0.11 + 0.16 * Math.sin(b * 0.8)) % 1) + 1) % 1, w = Math.abs(Math.sin(a * 0.9 + 1.3 * Math.sin(b * 0.7)));
  const line = w < 0.12 ? 1 - w / 0.12 : 0, val = 0.35 + 0.65 * Math.min(1, w * 1.5);
  const ch = n => { const k = (n + hue * 6) % 6; return val * (1 - 0.92 * Math.max(0, Math.min(k, 4 - k, 1))); };
  return [ch(5), ch(3), ch(1)].map(c => 255 * (c + (0.96 - c) * line));
}
// Peint les triangles d'une piece dans la texture commune a sa matiere. done : pixels deja peints.
function paint(g, color, done, size) {
  const { P, U, I } = g, mod = v => ((v % size) + size) % size;
  for (let t = 0; t < I.length; t += 3) {
    const v = [I[t], I[t + 1], I[t + 2]], ux = v.map(i => U[i * 2] * size - 0.5), uy = v.map(i => U[i * 2 + 1] * size - 0.5);
    const det = (ux[1] - ux[0]) * (uy[2] - uy[0]) - (ux[2] - ux[0]) * (uy[1] - uy[0]);
    if (Math.abs(det) < 1e-9) continue;
    const x0 = Math.floor(Math.min(...ux)), x1 = Math.ceil(Math.max(...ux)), y0 = Math.floor(Math.min(...uy)), y1 = Math.ceil(Math.max(...uy));
    if (x1 - x0 > 4 * size || y1 - y0 > 4 * size) continue;
    for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
      let b = ((x - ux[0]) * (uy[2] - uy[0]) - (ux[2] - ux[0]) * (y - uy[0])) / det, c = ((ux[1] - ux[0]) * (y - uy[0]) - (x - ux[0]) * (uy[1] - uy[0])) / det;
      const out = Math.max(-b, -c, b + c - 1), k = mod(y) * size + mod(x);
      // un pixel de marge autour du triangle, sans jamais couvrir l'interieur d'un autre
      if (out > 0 && (done[k] || out * Math.abs(det) > 1.5 * Math.max(Math.hypot(ux[1] - ux[0], uy[1] - uy[0]), Math.hypot(ux[2] - ux[0], uy[2] - uy[0]), Math.hypot(ux[2] - ux[1], uy[2] - uy[1])))) continue;
      const a = 1 - b - c, p = [0, 1, 2].map(q => a * P[v[0] * 3 + q] + b * P[v[1] * 3 + q] + c * P[v[2] * 3 + q]);
      color.set(punchColor(...p).map(q => q + 0.5), k * 3);
      done[k] = out > 0 ? 1 : 2;
    }
  }
}
// L'arme amelioree est posee par-dessus la vraie, dans la main : meme origine, meme taille, a peine plus epaisse.
const PUFF = 0.0012;
function inflate(g) {
  const sum = new Map(), key = i => `${Math.round(g.P[i * 3] * 1e5)},${Math.round(g.P[i * 3 + 1] * 1e5)},${Math.round(g.P[i * 3 + 2] * 1e5)}`;
  for (let i = 0; i < g.n; i++) {  // normale moyenne au meme point : les aretes ne s'ouvrent pas
    const k = key(i), s = sum.get(k) || sum.set(k, [0, 0, 0]).get(k);
    for (let q = 0; q < 3; q++) s[q] += g.N[i * 3 + q];
  }
  const move = [];
  for (let i = 0; i < g.n; i++) { const s = sum.get(key(i)), l = Math.hypot(...s); move.push(l > 1e-3 ? s.map(v => v / l * PUFF) : [0, 0, 0]); }
  move.forEach((m, i) => { for (let q = 0; q < 3; q++) g.P[i * 3 + q] += m[q]; });
}

const MINLEN = 0.36, MAXUP = 1.7;  // les petites armes sont un peu grossies : on les voit au-dessus de la caisse
function convert(weapon, dir, tp, punch = false) {
  const glb = readGlb(path.join(dir, weapon + '.glb')), pieces = readObj(fs.readFileSync(path.join(dir, weapon + '.obj'), 'utf8'));
  const byName = new Map((glb.materials || []).map(m => [m.name.replace('/', '_'), ((m.extras || {}).textures || [])]));
  const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9];
  for (const g of pieces) for (let i = 0; i < g.P.length; i++) { const k = i % 3; lo[k] = Math.min(lo[k], g.P[i]); hi[k] = Math.max(hi[k], g.P[i]); }
  const len = hi[0] - lo[0], up = Math.min(MAXUP, Math.max(1, MINLEN / len));
  if (!(len > 0.05 && len < 3)) throw new Error('taille inattendue ' + len);
  if (punch) pieces.forEach(inflate);
  else for (const g of pieces) for (let i = 0; i < g.P.length; i++) { const k = i % 3; g.P[i] = (g.P[i] - (lo[k] + hi[k]) / 2) * up; }
  const uni = (r, v, b) => { const a = new Uint8Array(16 * 16 * 3); for (let i = 0; i < a.length; i += 3) { a[i] = r; a[i + 1] = v; a[i + 2] = b; } return a; };
  const textures = new Map([['undead_uni', makeTexture(uni(0, 0, 128), 16, false)], ['undead_plat', makeTexture(uni(128, 128, 255), 16, false)]]);
  const mats = [], known = new Map();
  const mapsOf = g => {
    const maps = byName.get(g.mtl) || [], get = h => { const t = maps.find(x => x.param_hash === h && x.png); return t ? path.join(dir, t.png) : null; };
    return [get('1e77bf4c'), get('c6f46e79'), get('739e3d0d')];
  };
  const keyOf = g => [...mapsOf(g), JSON.stringify(finish(weapon, g.mtl))].join('|');
  for (const g of pieces) {
    const f = finish(weapon, g.mtl), [nor, spec, wear] = mapsOf(g), key = keyOf(g);
    if (!known.has(key)) {
      const ext = Math.max(...[0, 1, 2].map(k => { let a = 1e9, b = -1e9; for (let i = k; i < g.P.length; i += 3) { a = Math.min(a, g.P[i]); b = Math.max(b, g.P[i]); } return b - a; }));
      const size = ext > 0.09 ? 512 : 256, id = `undead_${punch ? 'punch_' : ''}${weapon}_${mats.length}`, m = { color: id, surface: id + '_s', normal: nor ? id + '_n' : 'undead_plat' };
      const load = p => p && shrink(readPng(p), size), s = surfaces(f, load(spec), load(wear), size);
      if (punch) {
        const done = new Uint8Array(size * size), same = pieces.filter(q => keyOf(q) === key);
        for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) s.color.set(punchColor(x / size * 0.3, 0, y / size * 0.3), (y * size + x) * 3);
        for (const q of same) paint(q, s.color, done, size);
        // vernis : peu de metal, sinon les couleurs s'eteignent la nuit
        for (let i = 0; i < s.surface.length; i += 3) { s.surface[i] = 64; s.surface[i + 1] = 70 + s.surface[i + 1] * 0.25; }
      }
      textures.set(m.color, makeTexture(s.color, size, true)); textures.set(m.surface, makeTexture(s.surface, size, false));
      if (nor) textures.set(m.normal, makeTexture(load(nor), size, false));
      known.set(key, mats.length); mats.push(m);
    }
    g.mat = known.get(key);
  }
  return build((punch ? 'undead_punch_' : 'undead_arme_') + weapon, tp, pieces, mats, textures);
}

// Armes qu'on n'achete que sur les murs : seulement les couleurs de la machine, pas de place dans la boite mystere.
// Memes noms que kWallSkin dans src\punch.h (verifie par test\weapons-test.js).
const PUNCH_ONLY = [['mur_moreland', 'w_sg_fortune_01'], ['mur_dw9', 'w_smg_schlamm_01'], ['mur_w10', 'w_smg_wortham_01'], ['mur_type9', 'w_smg_zhangwu_01']];

// v1 : version du format. La changer ici ET dans src\box3d_arms.h fait refaire les fichiers.
const fileName = (w, punch = false) => `undead_${punch ? 'punch' : 'arme'}_v1_${w}.zdr`;
// Vrai si le fichier est entier.
function current(file) {
  try {
    const h = Buffer.alloc(16), fd = fs.openSync(file, 'r');
    try { fs.readSync(fd, h, 0, 16, 0); } finally { fs.closeSync(fd); }
    return h.toString('latin1', 0, 4) === 'RSC8' && fs.statSync(file).size === 16 + (h.readUInt32LE(8) & 0x7FFFFFF0) + ((h.readUInt32LE(12) & 0xFFFFFFF0) >>> 0);
  } catch { return false; }
}
function make(weapons, dir, template, out, punch = false) {  // punch : avec l'habillage de la machine ; rend les armes faites ; une arme ratee garde son image
  const tp = readTemplate(template), done = [];
  for (const w of weapons) {
    try {
      const t = Date.now(), r = convert(w, dir, tp, punch), dst = path.join(out, fileName(w, punch));
      fs.writeFileSync(dst + '.tmp', r.file); fs.renameSync(dst + '.tmp', dst);
      console.log(`arme 3D ${w}${punch ? ' amelioree' : ''} : ${r.tris} triangles, ${(r.file.length / 1048576).toFixed(1)} Mo, ${((Date.now() - t) / 1000).toFixed(1)} s`);
      done.push(w);
    } catch (e) { console.log(`arme 3D ${w}${punch ? ' amelioree' : ''} : ${e.message}`); }
  }
  return done;
}

if (require.main === module) {
  const [dir, template, out, only, punch] = process.argv.slice(2);
  const ws = only && only !== '-' ? only.split(',') : fs.readdirSync(dir).filter(f => f.endsWith('.glb')).map(f => f.slice(0, -4));
  fs.mkdirSync(out, { recursive: true });
  process.exitCode = make(ws, dir, template, out, punch === 'punch').length === ws.length ? 0 : 1;
}
module.exports = { PUNCH_ONLY, punchColor, paint, inflate, make, current, fileName, joaat, murmur64, bc7, tile, makeTexture, readTemplate, build, encode, shrink, readPng };
