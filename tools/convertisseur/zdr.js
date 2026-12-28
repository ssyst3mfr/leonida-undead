// Ecrit un modele du jeu (.zdr) dans le navigateur. GPL-3.0.
// D'apres OpenSix (https://github.com/mybugga/OpenSix, GPL-3.0) : Gta6ObjectModel, Gta6GeometryWriter, Gta6ObjectCollision,
// Gta6TextureWriter, Gta6SwizzleLayout, TextureEncoder, Gta6ResourceBuilder. Compare octet par octet avec lui dans essai.js.
// FICHES : fiches de shaders lues dans quatre objets du jeu (numeros, reglages, disposition des sommets) ; ni image, ni maillage.
const ZDR = (() => {
  const UNITS = 32767, LAST = 9998, fr = Math.fround;
  const b64 = s => { const t = atob(s), b = new Uint8Array(t.length); for (let i = 0; i < b.length; i++) b[i] = t.charCodeAt(i); return b; };
  const ascii = s => { const b = new Uint8Array(s.length); for (let i = 0; i < b.length; i++) b[i] = s.charCodeAt(i); return b; };
  // MathF.Round : a egalite, vers le nombre pair
  const even = v => { const r = Math.round(v); return Math.abs(v % 1) === 0.5 && r % 2 ? r - 1 : r; };
  const clamp = (v, a, b) => v < a ? a : v > b ? b : v;

  function joaat(s) {
    let h = 0;
    for (const c of ascii(s.toLowerCase())) { h = h + c | 0; h = h + (h << 10) | 0; h ^= h >>> 6; }
    h = h + (h << 3) | 0; h ^= h >>> 11; h = h + (h << 15) | 0;
    return h >>> 0;
  }
  function murmur(s) {  // MurmurHash3 x64 128 bits, les 64 premiers
    const b = ascii(s.toLowerCase()), M = 0xFFFFFFFFFFFFFFFFn, c1 = 0x87c37b91114253d5n, c2 = 0x4cf5ad432745937fn;
    const rot = (x, r) => (x << r | x >> 64n - r) & M, mix = k => { k ^= k >> 33n; k = k * 0xff51afd7ed558ccdn & M; k ^= k >> 33n; k = k * 0xc4ceb9fe1a85ec53n & M; return k ^ k >> 33n; };
    let h1 = 0n, h2 = 0n; const n = b.length >> 4, v = new DataView(b.buffer);
    for (let i = 0; i < n; i++) {
      let k1 = v.getBigUint64(i * 16, true), k2 = v.getBigUint64(i * 16 + 8, true);
      k1 = k1 * c1 & M; k1 = rot(k1, 31n); k1 = k1 * c2 & M; h1 ^= k1; h1 = rot(h1, 27n); h1 = h1 + h2 & M; h1 = h1 * 5n + 0x52dce729n & M;
      k2 = k2 * c2 & M; k2 = rot(k2, 33n); k2 = k2 * c1 & M; h2 ^= k2; h2 = rot(h2, 31n); h2 = h2 + h1 & M; h2 = h2 * 5n + 0x38495ab5n & M;
    }
    let k1 = 0n, k2 = 0n;
    for (let i = b.length - 1; i >= n * 16; i--) { const q = i - n * 16; if (q >= 8) k2 |= BigInt(b[i]) << BigInt((q - 8) * 8); else k1 |= BigInt(b[i]) << BigInt(q * 8); }
    k2 = k2 * c2 & M; k2 = rot(k2, 33n); k2 = k2 * c1 & M; h2 ^= k2;
    k1 = k1 * c1 & M; k1 = rot(k1, 31n); k1 = k1 * c2 & M; h1 ^= k1;
    const L = BigInt(b.length); h1 ^= L; h2 ^= L; h1 = h1 + h2 & M; h2 = h2 + h1 & M; h1 = mix(h1); h2 = mix(h2);
    return h1 + h2 & M;
  }

  // ---- blocs, pointeurs, pages ----
  class Block {
    constructor(data, align) { this.d = data; this.v = new DataView(data.buffer, data.byteOffset, data.length); this.align = align; this.links = []; this.at = 0; }
    u8(o, x) { this.d[o] = x; } u16(o, x) { this.v.setUint16(o, x, true); } u32(o, x) { this.v.setUint32(o, x, true); } f32(o, x) { this.v.setFloat32(o, x, true); }
    vec(o, p, w = 0) { this.f32(o, p[0]); this.f32(o + 4, p[1]); this.f32(o + 8, p[2]); this.f32(o + 12, w); }
    link(o, target, off = 0, tag = 0) { const k = this.links.find(l => l[0] === o); if (k) { k[1] = target; k[2] = off; k[3] = tag; } else this.links.push([o, target, off, tag]); }
  }
  const alignTo = (v, a) => Math.ceil(v / a) * a;
  class Builder {
    constructor() { this.sys = []; this.gfx = []; }
    system(x) { const b = new Block(typeof x === 'number' ? new Uint8Array(x) : x, 16); this.sys.push(b); return b; }
    graphics(d, align = 16) { const b = new Block(d, align); this.gfx.push(b); return b; }
    pointers(list) { const a = this.system(list.length * 8); list.forEach((t, i) => a.link(i * 8, t)); return a; }
    static array(o, at, items, n) { o.link(at, items); o.u16(at + 8, n); o.u16(at + 10, n); }
    static place(list, start) { let at = 0; for (const b of list) { at = alignTo(at, b.align); b.at = start + at; at += b.d.length; } return alignTo(at, at > 0x10000 ? 0x10000 : 16); }
    build(pageMap) {
      const chunks = n => n === 0 ? 0 : n <= 0x10000 || n % 0x10000 === 0 ? 1 : 2;
      const s = Builder.place(this.sys, 0x50000000), big = [...this.gfx].sort((a, b) => b.align - a.align), g = Builder.place(big, 0x60000000);
      pageMap.u8(8, chunks(s)); pageMap.u8(9, chunks(g));
      const out = new Uint8Array(16 + s + g), h = new DataView(out.buffer);
      out.set(ascii('RSC8')); h.setUint32(4, 0x1FB1, true); h.setUint32(8, (s | 0xB) >>> 0, true); h.setUint32(12, (g | 1) >>> 0, true);
      for (const b of this.sys) { for (const [o, t, off, tag] of b.links) { b.u32(o, (t.at + off | tag) >>> 0); b.u32(o + 4, 0); } out.set(b.d, 16 + b.at - 0x50000000); }
      for (const b of this.gfx) out.set(b.d, 16 + s + b.at - 0x60000000);
      return out;
    }
  }

  // ---- images : BC1 / BC3, niveaux, rangement en tuiles ----
  const scale = (v, m) => Math.trunc((v * m + 127) / 255);
  function shrink(px, w, h, nw, nh) {
    const r = new Uint8Array(nw * nh * 4), avg = (s, k) => Math.floor((s + Math.floor(k / 2)) / k);
    for (let y = 0; y < nh; y++) for (let x = 0; x < nw; x++) {
      const l = x * w, R = l + w, t = y * h, B = t + h; let ws = 0, al = 0, c0 = 0, c1 = 0, c2 = 0, p0 = 0, p1 = 0, p2 = 0;
      for (let sy = Math.floor(t / nh); sy <= Math.floor((B - 1) / nh); sy++) {
        const wy = Math.min(B, (sy + 1) * nh) - Math.max(t, sy * nh);
        for (let sx = Math.floor(l / nw); sx <= Math.floor((R - 1) / nw); sx++) {
          const k = (Math.min(R, (sx + 1) * nw) - Math.max(l, sx * nw)) * wy, p = (sy * w + sx) * 4, a = px[p + 3] * k;
          ws += k; al += a; c0 += px[p] * k; c1 += px[p + 1] * k; c2 += px[p + 2] * k; p0 += px[p] * a; p1 += px[p + 1] * a; p2 += px[p + 2] * a;
        }
      }
      const o = (y * nw + x) * 4;
      if (al) { r[o] = avg(p0, al); r[o + 1] = avg(p1, al); r[o + 2] = avg(p2, al); } else { r[o] = avg(c0, ws); r[o + 1] = avg(c1, ws); r[o + 2] = avg(c2, ws); }
      r[o + 3] = avg(al, ws);
    }
    return r;
  }
  const pal = new Float64Array(12);
  function colourBlock(b, out, v, o, clear) {  // b : 16 points BGRA
    let see = false; if (clear) for (let i = 3; i < 64; i += 4) see = see || b[i] < 128;
    let mn0 = 255, mn1 = 255, mn2 = 255, mx0 = 0, mx1 = 0, mx2 = 0, m0 = 0, m1 = 0, m2 = 0, n = 0;
    for (let i = 0; i < 64; i += 4) {
      if (see && b[i + 3] < 128) continue;
      const x = b[i], y = b[i + 1], z = b[i + 2]; n++; m0 += x; m1 += y; m2 += z;
      if (x < mn0) mn0 = x; if (x > mx0) mx0 = x; if (y < mn1) mn1 = y; if (y > mx1) mx1 = y; if (z < mn2) mn2 = z; if (z > mx2) mx2 = z;
    }
    let lo = [0, 0, 0], hi = [0, 0, 0];
    if (n) {
      m0 /= n; m1 /= n; m2 /= n;
      const s0 = mx0 - mn0, s1 = mx1 - mn1, s2 = mx2 - mn2; let c = s0 >= s1 ? 0 : 1; if (s2 > (c ? s1 : s0)) c = 2;
      if (!(s0 | s1 | s2)) lo = hi = [mn0, mn1, mn2];
      else {
        let d0 = +(c === 0), d1 = +(c === 1), d2 = +(c === 2);
        for (let pass = 0; pass < 3; pass++) {
          let a0 = 0, a1 = 0, a2 = 0;
          for (let i = 0; i < 64; i += 4) { if (see && b[i + 3] < 128) continue; const x = b[i] - m0, y = b[i + 1] - m1, z = b[i + 2] - m2, k = x * d0 + y * d1 + z * d2; a0 += x * k; a1 += y * k; a2 += z * k; }
          const l = Math.hypot(a0, a1, a2) || 1; d0 = a0 / l; d1 = a1 / l; d2 = a2 / l;
        }
        let ls = Infinity, hs = -Infinity;
        for (let i = 0; i < 64; i += 4) { if (see && b[i + 3] < 128) continue; const k = b[i] * d0 + b[i + 1] * d1 + b[i + 2] * d2; if (k < ls) ls = k, lo = [b[i], b[i + 1], b[i + 2]]; if (k > hs) hs = k, hi = [b[i], b[i + 1], b[i + 2]]; }
      }
    }
    const pack = p => scale(p[2], 31) << 11 | scale(p[1], 63) << 5 | scale(p[0], 31);
    let A = pack(lo), B = pack(hi); if (A > B === see) [A, B] = [B, A];
    const ex = (k, at) => { const x = k & 31, y = k >> 5 & 63, z = k >> 11; pal[at] = x << 3 | x >> 2; pal[at + 1] = y << 2 | y >> 4; pal[at + 2] = z << 3 | z >> 2; };
    ex(A, 0); ex(B, 3);
    for (let k = 0; k < 3; k++) { pal[6 + k] = see ? (pal[k] + pal[3 + k]) / 2 : (2 * pal[k] + pal[3 + k]) / 3; pal[9 + k] = (pal[k] + 2 * pal[3 + k]) / 3; }
    let bits = 0; const most = see ? 9 : 12;
    for (let i = 0; i < 16; i++) {
      const q = i * 4; let best = 0, e = Infinity;
      if (see && b[q + 3] < 128) best = 3;
      else for (let j = 0; j < most; j += 3) { const x = pal[j] - b[q], y = pal[j + 1] - b[q + 1], z = pal[j + 2] - b[q + 2], k = x * x + y * y + z * z; if (k < e) e = k, best = j / 3; }
      bits |= best << i * 2;
    }
    v.setUint16(o, A, true); v.setUint16(o + 2, B, true); v.setUint32(o + 4, bits >>> 0, true);
  }
  function alphaTry(b, first, second) {
    const p = [first, second], div = first > second ? 7 : 5; for (let s = 1; s < div; s++) p.push(Math.trunc(((div - s) * first + s * second) / div));
    if (div === 5) p[6] = 0, p[7] = 255;
    const idx = []; let err = 0;
    for (let i = 3; i < 64; i += 4) { let c = 0, d = 256; for (let j = 0; j < 8; j++) { const k = Math.abs(p[j] - b[i]); if (k < d) d = k, c = j; } err += d * d; idx.push(c); }
    return { err, first, second, idx };
  }
  function alphaBlock(b, out, o) {
    let mn = 255, mx = 0, im = 255, iM = 0;
    for (let i = 3; i < 64; i += 4) { const a = b[i]; if (a < mn) mn = a; if (a > mx) mx = a; if (a > 0 && a < 255) { if (a < im) im = a; if (a > iM) iM = a; } }
    let best = alphaTry(b, mx, mn); if ((mn === 0 || mx === 255) && im <= iM) { const t = alphaTry(b, im, iM); if (t.err < best.err) best = t; }
    out[o] = best.first; out[o + 1] = best.second;
    for (let h = 0; h < 2; h++) { let k = 0; for (let i = 0; i < 8; i++) k |= best.idx[h * 8 + i] << i * 3; out[o + 2 + h * 3] = k; out[o + 3 + h * 3] = k >> 8; out[o + 4 + h * 3] = k >> 16; }
  }
  function blocks(px, w, h, dxt5) {
    const bw = w + 3 >> 2, bh = h + 3 >> 2, size = dxt5 ? 16 : 8, out = new Uint8Array(bw * bh * size), v = new DataView(out.buffer), b = new Uint8Array(64);
    for (let by = 0, o = 0; by < bh; by++) for (let bx = 0; bx < bw; bx++, o += size) {
      for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) { const p = (Math.min(by * 4 + y, h - 1) * w + Math.min(bx * 4 + x, w - 1)) * 4, q = (y * 4 + x) * 4; b[q] = px[p]; b[q + 1] = px[p + 1]; b[q + 2] = px[p + 2]; b[q + 3] = px[p + 3]; }
      if (dxt5) alphaBlock(b, out, o); colourBlock(b, out, v, o + (dxt5 ? 8 : 0), !dxt5);
    }
    return out;
  }
  const PATTERN = { 4: 'x0 x1 y0 y1 y2 x2 y3 x3 y4 x4', 8: 'x0 y0 y1 x1 x2 y2 x3 y3 x4', 16: 'y0 y1 x0 x1 y2 x2 y3 x3' };
  function tile(w, h, mips, unit, packed) {
    const bits = PATTERN[unit].split(' ').map(s => [s[0], +s.slice(1)]);
    const table = a => { const n = bits.filter(b => b[0] === a).length, t = []; for (let v = 0; v < 1 << n; v++) { let r = 0; bits.forEach(([q, k], p) => { if (q === a && v >> k & 1) r |= 1 << p; }); t.push(r); } return t; };
    const X = table('x'), Y = table('y'), bw = X.length, bh = Y.length, L = mips.length, most = 8;
    const size = mips.map((_, i) => { const a = Math.max(1, w >> i), b = Math.max(1, h >> i); return packed ? [a + 3 >> 2, b + 3 >> 2] : [a, b]; });
    let tail = L; if (L > 1) for (let i = 0; i < L; i++) if (size[i][0] <= bw >> 1 && size[i][1] <= bh && L - i <= most) { tail = i; break; }
    const at = []; let off = tail < L ? 0x1000 : 0;
    for (let i = tail - 1; i >= 0; i--) { at[i] = off; off += alignTo(size[i][0], bw) * alignTo(size[i][1], bh) * unit; }
    const out = new Uint8Array(off);
    for (let i = 0; i < L; i++) {
      const [mw, mh] = size[i], src = mips[i]; let tx = 0, ty = 0;
      if (i >= tail) { const k = most - 1 - (i - tail), place = (k > 6 ? 16 << k : k << 8) / unit; bits.forEach(([q, b], p) => { if (place >> p & 1) q === 'x' ? tx |= 1 << b : ty |= 1 << b; }); }
      const row = Math.ceil(mw / bw), bytes = bw * bh * unit;
      for (let y = 0; y < mh; y++) for (let x = 0; x < mw; x++) {
        const o = i >= tail ? (X[x + tx] + Y[y + ty]) * unit : at[i] + (Math.floor(y / bh) * row + Math.floor(x / bw)) * bytes + (X[x % bw] + Y[y % bh]) * unit, s = (y * mw + x) * unit;
        for (let k = 0; k < unit; k++) out[o + k] = src[s + k];
      }
    }
    return out;
  }
  // bgra : points BGRA. kind : 'dxt1', 'dxt5' ou 'raw'. Rend de quoi ecrire la texture autant de fois qu'il faut.
  function texture(w, h, bgra, kind, srgb, all = true) {
    const levels = all ? 32 - Math.clz32(Math.max(w, h)) : 1, mips = [], unit = { dxt1: 8, dxt5: 16, raw: 4 }[kind];
    let px = bgra, a = w, b = h;
    for (let i = 0; i < levels; i++) {
      mips.push(kind === 'raw' ? px : blocks(px, a, b, kind === 'dxt5'));
      if (i + 1 < levels) { const na = Math.max(1, a >> 1), nb = Math.max(1, b >> 1); px = shrink(px, a, b, na, nb); a = na; b = nb; }
    }
    const pixels = tile(w, h, mips, unit, kind !== 'raw'), t = new Block(new Uint8Array(0x70), 16);
    t.u32(8, pixels.length / unit); t.u16(0xC, unit); t.u16(0xE, 8); t.u32(0x10, 0x980); t.u16(0x38, w); t.u16(0x3A, h); t.u16(0x3C, 1);
    t.u8(0x3E, 1); t.u8(0x3F, { dxt1: srgb ? 72 : 71, dxt5: srgb ? 78 : 77, raw: srgb ? 91 : 87 }[kind]); t.u8(0x40, 5); t.u8(0x42, levels);
    t.u32(0x44, 0x10000); t.u32(0x4C, 2); t.u32(0x60, 0xFFFF0241); t.u32(0x64, 0xFFFFFFFF);
    return { block: t.d, pixels };
  }
  const plain = (b, g, r, srgb) => { const p = new Uint8Array(1024); for (let i = 0; i < 1024; i += 4) p[i] = b, p[i + 1] = g, p[i + 2] = r, p[i + 3] = 255; return texture(16, 16, p, 'raw', srgb, false); };

  // ---- shaders ----
  let CARDS = null;
  function cards(json) {
    CARDS = {};
    for (const k in json) { const c = json[k]; CARDS[k] = { ...c, shader: b64(c.shader), values: b64(c.values), table: b64(c.table), decl: b64(c.decl), head: b64(c.head), slots: c.slots.map(s => [s[0], s[1] && b64(s[1]), s[2] && b64(s[2])]) }; }
  }
  const DIFFUSE = 0xC8E8C282, NORMAL = 0x1E77BF4C, SURFACE = 0xC6F46E79, GLOW = 0x8E0D63EE, SPEC2 = 0x739E3D0D;
  function nameRecord(B, x) {
    let r; if (typeof x === 'string') { r = new Uint8Array(0x20); const v = new DataView(r.buffer); v.setUint32(0, 6, true); v.setUint32(8, joaat(x), true); v.setBigUint64(0x18, murmur(x), true); } else r = x.slice();
    const b = B.system(r); b.link(0x10, b, 0, 5); return b;
  }
  function addShader(B, c, names) {
    const s = B.system(c.shader.slice()); s.u8(0x39, c.bucket); s.u32(0x3C, 0xFF00 | 1 << c.bucket);
    const val = B.system(c.values.slice()), v = new DataView(c.values.buffer);
    for (let at = 0; at + 8 <= c.values.length; at += 8) { const p = v.getUint32(at, true); if (v.getUint32(at + 4, true)) continue; const off = (p & ~7) - 0x50000000 - c.valuesAt; if (p >= 0x50000000 && off >= 0 && off < c.values.length) val.link(at, val, off, p & 7); }
    s.link(8, val); s.link(0x20, B.system(c.table.slice())); const ptr = B.system(c.slots.length * 8); s.link(0x10, ptr);
    c.slots.forEach(([param, ref, rec], i) => { if (!ref) return; const n = nameRecord(B, names[param] || rec), r = B.system(ref.slice()); r.link(0x30, n, 0x10); ptr.link(i * 8, r); });
    return s;
  }

  // ---- maillage ----
  const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const unit3 = a => { const l = Math.hypot(...a); return l > 1e-6 ? [a[0] / l, a[1] / l, a[2] / l] : [0, 0, 1]; };
  function tangents(v, idx) {
    const n = v.length / 8, T = new Float64Array(n * 3), S = new Float64Array(n * 3), out = new Float32Array(n * 4);
    for (let t = 0; t + 2 < idx.length; t += 3) {
      const a = idx[t] * 8, b = idx[t + 1] * 8, c = idx[t + 2] * 8, x1 = v[b + 6] - v[a + 6], y1 = v[b + 7] - v[a + 7], x2 = v[c + 6] - v[a + 6], y2 = v[c + 7] - v[a + 7], det = x1 * y2 - x2 * y1;
      if (Math.abs(det) < 1e-12) continue;
      for (let k = 0; k < 3; k++) { const e1 = v[b + k] - v[a + k], e2 = v[c + k] - v[a + k], s = (e1 * y2 - e2 * y1) / det, d = (e2 * x1 - e1 * x2) / det; for (const q of [a, b, c]) T[q / 8 * 3 + k] += s, S[q / 8 * 3 + k] += d; }
    }
    for (let i = 0; i < n; i++) {
      const N = unit3([v[i * 8 + 3], v[i * 8 + 4], v[i * 8 + 5]]), t0 = [T[i * 3], T[i * 3 + 1], T[i * 3 + 2]], d = dot(N, t0); let t = [t0[0] - N[0] * d, t0[1] - N[1] * d, t0[2] - N[2] * d];
      if (dot(t, t) < 1e-12) t = cross(N, Math.abs(N[2]) < 0.9 ? [0, 0, 1] : [1, 0, 0]);
      t = unit3(t); out.set(t, i * 4); out[i * 4 + 3] = dot(cross(N, t), [S[i * 3], S[i * 3 + 1], S[i * 3 + 2]]) < 0 ? -1 : 1;
    }
    return out;
  }
  const oct = (x, y, z) => { const s = Math.abs(x) + Math.abs(y) + Math.abs(z) || 1; x /= s; y /= s; z /= s; return z >= 0 ? [x, y] : [(1 - Math.abs(y)) * (x >= 0 ? 1 : -1), (1 - Math.abs(x)) * (y >= 0 ? 1 : -1)]; };
  const unorm = (v, m) => clamp(even((v + 1) / 2 * m), 0, m);
  const half = (() => { const f = new Float32Array(1), u = new Uint32Array(f.buffer); return x => { f[0] = x; const b = u[0], e = (b >>> 23 & 255) - 112, m = b & 0x7FFFFF; if (e <= 0) { const s = 14 - e, k = m | 0x800000; return s > 24 ? 0 : (k >>> s) + +((k & (1 << s) - 1) > 0); } return (e << 10 | m >>> 13) + +((m & 0x1FFF) > 0); }; })();  // arrondi vers le haut : une sphere trop petite cacherait des triangles
  function meshlets(v, idx, flags) {
    const M = [], T = new Uint32Array(idx.length / 3), R = []; let local = new Map(), rs = 0, ts = 0, tn = 0;
    const flush = () => {
      if (!local.size) return; const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9];
      for (let i = rs; i < R.length; i++) for (let k = 0; k < 3; k++) { const x = v[R[i] * 8 + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; }
      const c = lo.map((l, k) => clamp(even(fr(fr(fr(l + hi[k]) / 2) * 16) - 0.5), -0x800, 0x7FF)), at = c.map(x => (x + 0.5) / 16); let far = 0.001;
      for (let i = rs; i < R.length; i++) far = Math.max(far, fr(Math.hypot(at[0] - v[R[i] * 8], at[1] - v[R[i] * 8 + 1], at[2] - v[R[i] * 8 + 2])));
      M.push([local.size, tn - ts, rs, ts, c, half(far)]); rs = R.length; ts = tn; local = new Map();
    };
    for (let t = 0; t < idx.length; t += 3) {
      const a = idx[t], b = idx[t + 1], c = idx[t + 2], add = +!local.has(a) + +(!local.has(b) && b !== a) + +(!local.has(c) && c !== a && c !== b);
      if (local.size + add > 128 || tn - ts >= 128) flush();
      let p = 0; for (let k = 0; k < 3; k++) { const q = idx[t + k]; let n = local.get(q); if (n === undefined) { n = local.size; local.set(q, n); R.push(q); } p |= n << k * 7; }
      T[tn++] = p;
    }
    flush(); if (M.length > 0xFFFF) throw new Error('meshlets');
    const d = new Uint8Array(12 + 16 * M.length + 4 * tn + 2 * R.length + 15 & ~15), w = new DataView(d.buffer);
    w.setUint32(0, (flags | M.length) >>> 0, true); w.setUint32(4, tn, true); w.setUint32(8, R.length, true);
    M.forEach(([n, t, r, f, c, rad], i) => { const o = 12 + i * 16; w.setUint32(o, (n - 1 | t - 1 << 7 | (r >>> 16 & 1) << 14 | rad << 16) >>> 0, true); w.setUint32(o + 4, ((f & 0xFFFF) << 16 | r & 0xFFFF) >>> 0, true); w.setUint32(o + 8, 0x800 + c[0] | 0x800 + c[1] << 12, true); w.setUint32(o + 12, 0x800 + c[2], true); });
    let o = 12 + 16 * M.length; for (let i = 0; i < tn; i++, o += 4) w.setUint32(o, T[i], true); for (const r of R) { w.setUint16(o, r, true); o += 2; }
    return { data: d, meshlets: M.length, triangles: tn, refs: R.length };
  }
  function encode(card, v, idx, low, high) {
    const n = v.length / 8, decl = card.decl.slice(), D = new DataView(decl.buffer), old = new DataView(card.decl.buffer), off = {}; let at = 0x80;
    for (let s = 0; s < 52; s++) D.setUint32(s * 4, 0x80, true);
    for (const [slot, , stride] of card.el) { at = at + 3 & ~3; off[slot] = at; D.setUint32(slot * 4, at, true); at += stride * n; }
    at = at + 3 & ~3; D.setUint32(0x138, (n << 10 | D.getUint32(0x138, true) & 0x3FF) >>> 0, true);
    const d = new Uint8Array(at), w = new DataView(d.buffer), head = card.head.slice(), H = new DataView(head.buffer), was = {};
    for (let s = 0; s < 52; s++) if (card.decl[0xD0 + s] > 0) was[old.getUint32(s * 4, true)] = s;
    for (let e = 0; e < 23; e++) { const x = H.getUint32(e * 4, true); if (x) H.setUint32(e * 4, (off[was[(x >>> 8) * 2]] / 2 << 8 | x & 255) >>> 0, true); }
    d.set(head); const T = tangents(v, idx);
    for (const [slot, fmt, stride] of card.el) {
      const o = off[slot];
      if (slot === 0) {
        const e = low.map((l, k) => Math.max(fr(high[k] - l), 1e-6)), [ord, a, b, c] = e[0] <= e[1] && e[0] <= e[2] ? [0, 2, 1, 0] : e[1] <= e[2] ? [1, 2, 0, 1] : [2, 0, 1, 2], sc = [fr(e[a] / 0xFFFFFF), fr(e[b] / 0xFFFFFF), fr(e[c] / 0xFFFF)];
        [a, b, c].forEach((q, k) => { w.setFloat32(0x60 + k * 4, low[q], true); w.setFloat32(0x70 + k * 4, sc[k], true); }); w.setUint32(0x6C, ord, true);
        const q = (i, k, s, m) => clamp(even(fr(fr(v[i * 8 + k] - low[k]) / s)), 0, m);
        for (let i = 0; i < n; i++) { const x = q(i, a, sc[0], 0xFFFFFF), y = q(i, b, sc[1], 0xFFFFFF), z = q(i, c, sc[2], 0xFFFF); w.setUint32(o + i * 8, (x << 8 | y & 255) >>> 0, true); w.setUint32(o + i * 8 + 4, (y >>> 8 | z << 16) >>> 0, true); }
      } else if (slot === 4) for (let i = 0; i < n; i++) {
        const [nx, ny] = oct(v[i * 8 + 3], v[i * 8 + 4], v[i * 8 + 5]), [tx, ty] = oct(T[i * 4], T[i * 4 + 1], T[i * 4 + 2]);
        w.setUint32(o + i * stride, (unorm(nx, 255) | unorm(ny, 255) << 8 | unorm(tx, 127) << 16 | unorm(ty, 127) << 23 | (T[i * 4 + 3] < 0 ? 1 << 30 : 0)) >>> 0, true);
      } else if (slot === 24 || slot === 25) d.fill(255, o, o + n * stride);
      else for (let i = 0; i < n; i++) for (let k = 0; k < 2; k++) {
        const u = v[i * 8 + 6 + k]; if (fmt === 16) w.setFloat32(o + i * stride + k * 4, u, true); else if (fmt === 38) w.setInt16(o + i * stride + k * 2, clamp(even(u * 8192), -32768, 32767), true); else throw new Error('format ' + fmt);
      }
    }
    return { data: d, decl, index: meshlets(v, idx, card.flags) };
  }
  function boundsOf(list, step = 8) { const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity]; for (const v of list) for (let i = 0; i < v.length; i += step) for (let k = 0; k < 3; k++) { const x = v[i + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; } return [lo, hi]; }
  function buffer(B, size, data, format, usage) { const view = B.system(0x20); view.u32(0x10, 0xFFFF0214); view.u32(0x14, 0xFFFFFFFF); const b = B.system(size); b.u32(8, data.length / 4); b.u32(0xC, format); b.u32(0x10, usage); b.link(0x18, B.graphics(data)); b.link(0x28, view); return b; }
  function density(v, idx) {
    const d = []; for (let t = 0; t < idx.length; t += 3) { const a = idx[t] * 8, b = idx[t + 1] * 8, c = idx[t + 2] * 8, p = q => [v[q], v[q + 1], v[q + 2]], ar = Math.hypot(...cross(sub(p(b), p(a)), sub(p(c), p(a)))); if (ar > 1e-10) d.push(Math.sqrt(Math.abs((v[b + 6] - v[a + 6]) * (v[c + 7] - v[a + 7]) - (v[b + 7] - v[a + 7]) * (v[c + 6] - v[a + 6])) / ar)); }
    d.sort((x, y) => x - y); return d.length ? d[d.length >> 1] : 1;
  }
  const digest = (...parts) => { let a = 0x811C9DC5, b = 0x9E3779B9; for (const p of parts) for (let i = 0; i < p.length; i++) { a = Math.imul(a ^ p[i], 0x01000193); b = Math.imul(b + p[i] | 0, 0x85EBCA6B); b ^= b >>> 13; } return [a & ~0x1FF, b & 0x7FFFFFFF]; };

  // ---- collision ----
  const EPS = 1e-3, MARGIN = 0.005, VMARGIN = 0.0025, STONE = 0x1F8D;
  function header(b, type, lo, hi, m) {
    const c = [0, 1, 2].map(k => fr(fr(lo[k] + hi[k]) / 2)); b.u8(0x10, type); b.u8(0x11, type === 5 ? 0x41 : 1); b.f32(0x14, Math.hypot(...sub(hi, c)));
    b.vec(0x20, hi, m); b.vec(0x30, lo); b.u32(0x3C, 1); b.vec(0x40, c); b.vec(0x50, c); b.vec(0x60, [1, 1, 1], 1);
  }
  // Boites englobantes : L (bas) et H (haut), 3 nombres par element ; `order` est mis dans l'ordre de l'arbre.
  function sortBy(L, H, order, first, count) {
    const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity], mid = (q, k) => fr(L[q * 3 + k] + H[q * 3 + k]);
    for (let i = first; i < first + count; i++) for (let k = 0; k < 3; k++) { const m = mid(order[i], k); if (m < lo[k]) lo[k] = m; if (m > hi[k]) hi[k] = m; }
    const s = sub(hi, lo), ax = s[0] >= s[1] && s[0] >= s[2] ? 0 : s[1] >= s[2] ? 1 : 2;
    order.set(Array.from(order.subarray(first, first + count)).sort((a, b) => mid(a, ax) - mid(b, ax)), first);
  }
  function grow(L, H, order, first, count, nodes, most) {
    const at = nodes.length; nodes.push(null); let node;
    if (count <= most) { const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity]; for (let i = first; i < first + count; i++) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], L[order[i] * 3 + k]); hi[k] = Math.max(hi[k], H[order[i] * 3 + k]); } node = { lo, hi, first, count, sub: 1 }; }
    else { sortBy(L, H, order, first, count); const h = count >> 1, a = grow(L, H, order, first, h, nodes, most), b = grow(L, H, order, first + h, count - h, nodes, most); node = { lo: a.lo.map((x, k) => Math.min(x, b.lo[k])), hi: a.hi.map((x, k) => Math.max(x, b.hi[k])), first: 0, count: 0, sub: nodes.length - at }; }
    return nodes[at] = node;
  }
  const quant = (x, r) => clamp(r(fr(x)), -UNITS, UNITS);
  function tree(B, root, nodes) {
    const t = B.system(0x70), c = [0, 1, 2].map(k => fr(fr(root.lo[k] + root.hi[k]) / 2)), s = [0, 1, 2].map(k => fr(Math.max(fr(fr(root.hi[k] - root.lo[k]) / 2), fr(EPS)) / UNITS));
    t.vec(0, root.lo); t.u32(0xC, 1); t.vec(0x10, root.hi, MARGIN); t.vec(0x20, c, VMARGIN); t.vec(0x30, s.map(x => 1 / x), UNITS / fr(VMARGIN)); t.vec(0x40, s, fr(VMARGIN) / UNITS);
    const b = B.system(nodes.length * 16);
    nodes.forEach((n, i) => { for (let k = 0; k < 3; k++) { b.v.setInt16(i * 16 + k * 2, quant(fr(n.lo[k] - c[k]) / s[k], Math.floor), true); b.v.setInt16(i * 16 + 6 + k * 2, quant(fr(n.hi[k] - c[k]) / s[k], Math.ceil), true); } b.u16(i * 16 + 12, n.count ? n.first : n.sub); b.u16(i * 16 + 14, n.count); });
    t.link(0x50, b); t.u32(0x58, nodes.length); t.u32(0x5C, nodes.length); return t;
  }
  function bvh(B, T, L, H, list) {
    const nodes = [], root = grow(L, H, list, 0, list.length, nodes, 4), b = B.system(0x150); header(b, 5, root.lo, root.hi, MARGIN);
    const seen = new Map(), P = [], tri = new Uint16Array(list.length * 3);
    list.forEach((q, i) => { for (let c = 0; c < 3; c++) { const o = q * 9 + c * 3, key = T[o] + ',' + T[o + 1] + ',' + T[o + 2]; let n = seen.get(key); if (n === undefined) { n = P.length / 3; seen.set(key, n); P.push(T[o], T[o + 1], T[o + 2]); } tri[i * 3 + c] = n; } });
    const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity]; for (let i = 0; i < P.length; i++) { lo[i % 3] = Math.min(lo[i % 3], P[i]); hi[i % 3] = Math.max(hi[i % 3], P[i]); }
    const org = [0, 1, 2].map(k => fr(fr(lo[k] + hi[k]) / 2)), qu = [0, 1, 2].map(k => fr(Math.max(fr(fr(hi[k] - lo[k]) / 2), fr(EPS)) / UNITS)), n = list.length;
    const rows = new Uint8Array(n * 16), rv = new DataView(rows.buffer), edges = new Map(), key = (a, c) => a < c ? a * 65536 + c : c * 65536 + a;
    for (let t = 0; t < n; t++) for (let e = 0; e < 3; e++) { const k = key(tri[t * 3 + e], tri[t * 3 + (e + 1) % 3]), l = edges.get(k); if (l) l.push(t); else edges.set(k, [t]); }
    const pt = i => [P[i * 3], P[i * 3 + 1], P[i * 3 + 2]], N = []; for (let t = 0; t < n; t++) { const a = pt(tri[t * 3]), c = cross(sub(pt(tri[t * 3 + 1]), a), sub(pt(tri[t * 3 + 2]), a)), l = Math.hypot(...c); N.push(l > 1e-10 ? c.map(x => x / l) : [0, 0, 0]); }
    for (let t = 0; t < n; t++) for (let e = 0; e < 3; e++) {
      const a = tri[t * 3 + e], z = tri[t * 3 + (e + 1) % 3], l = edges.get(key(a, z)), o = l.length === 2 ? l[0] === t ? l[1] : l[0] : -1; rv.setUint16(t * 16 + 4 + e * 2, a, true); rv.setUint16(t * 16 + 10 + e * 2, o < 0 ? 0xFFFF : o, true);
      if (o < 0) { rows[t * 16 + e] = 255; continue; }
      const far = [tri[o * 3], tri[o * 3 + 1], tri[o * 3 + 2]].find(q => q !== a && q !== z); if (far === undefined) continue;
      rows[t * 16 + e] = dot(N[t], sub(pt(far), pt(a))) >= 0 ? 0 : Math.min(255, Math.trunc(Math.acos(clamp(dot(N[t], N[o]), -1, 1)) * 180 / Math.PI * 255 / 180));
    }
    const mat = B.system(8); mat.u32(0, STONE); b.u32(0x84, P.length / 3); b.link(0x88, B.system(rows)); b.vec(0x90, qu, fr(VMARGIN) / UNITS); b.vec(0xA0, org, VMARGIN);
    const pts = new Uint8Array(P.length * 2), pv = new DataView(pts.buffer); for (let i = 0; i < P.length; i++) pv.setInt16(i * 2, quant(fr(P[i] - org[i % 3]) / qu[i % 3], even), true);
    b.link(0xB0, B.system(pts)); b.u32(0xD0, P.length / 3); b.u32(0xD4, n); b.u32(0xD8, 0x10000); b.link(0xF0, mat); b.link(0x118, B.system(new Uint8Array(n))); b.u32(0x120, 1);
    b.link(0x130, tree(B, root, nodes)); return b;
  }
  const count = (T, list) => { const s = new Set(); for (const q of list) for (let c = 0; c < 3; c++) s.add(T[q * 9 + c * 3] + ',' + T[q * 9 + c * 3 + 1] + ',' + T[q * 9 + c * 3 + 2]); return s.size; };
  function split(T, L, H, list, veil, out) {
    if (!list.length) return; if (list.length <= 32000 && count(T, list) <= 32000) { out.push({ list, veil }); return; }
    sortBy(L, H, list, 0, list.length); const h = list.length >> 1; split(T, L, H, list.slice(0, h), veil, out); split(T, L, H, list.slice(h), veil, out);
  }
  // coll, veil : triangles (9 nombres chacun) ; veil arrete les corps, pas les balles. box : [bas, haut], un battant.
  function collision(B, coll, veil, box) {
    const T = new Float32Array(coll.length + veil.length); T.set(coll); T.set(veil, coll.length); const n = T.length / 9, L = new Float32Array(n * 3), H = new Float32Array(n * 3), sets = [[], []];
    for (let t = 0; t < n; t++) {
      const p = c => [T[t * 9 + c * 3], T[t * 9 + c * 3 + 1], T[t * 9 + c * 3 + 2]], a = p(0), b = p(1), c = p(2), x = cross(sub(b, a), sub(c, a));
      for (let k = 0; k < 3; k++) { L[t * 3 + k] = Math.min(a[k], b[k], c[k]); H[t * 3 + k] = Math.max(a[k], b[k], c[k]); }
      if (dot(x, x) >= 1e-14) sets[+(t >= coll.length / 9)].push(t);
    }
    const parts = []; sets.forEach((s, i) => split(T, L, H, Uint32Array.from(s), !!i, parts));
    for (const p of parts) { p.lo = [Infinity, Infinity, Infinity]; p.hi = [-Infinity, -Infinity, -Infinity]; for (const q of p.list) for (let k = 0; k < 3; k++) { p.lo[k] = Math.min(p.lo[k], L[q * 3 + k]); p.hi[k] = Math.max(p.hi[k], H[q * 3 + k]); } }
    let all = parts; if (box) all = [{ box, lo: box[0].map(fr), hi: box[1].map(fr) }, ...parts]; if (!all.length) return null;
    const bl = new Float32Array(all.length * 3), bh = new Float32Array(all.length * 3), ord = Uint32Array.from(all.keys()), nodes = []; all.forEach((p, i) => { bl.set(p.lo, i * 3); bh.set(p.hi, i * 3); });
    const root = grow(bl, bh, ord, 0, all.length, nodes, 1), C = B.system(0xB0); let margin = Infinity, mass = null;
    const kids = Array.from(ord, i => {
      const p = all[i]; if (!p.box) { margin = Math.min(margin, MARGIN); return { b: bvh(B, T, L, H, p.list), at: [0, 0, 0], p }; }
      const at = [0, 1, 2].map(k => fr((p.lo[k] + p.hi[k]) / 2)), h = [0, 1, 2].map(k => fr((p.hi[k] - p.lo[k]) / 2)), b = B.system(0x80), m = Math.min(0.04, Math.min(...h) / 4), s = h.map(x => x * x);
      const I = [(s[1] + s[2]) / 3, (s[0] + s[2]) / 3, (s[0] + s[1]) / 3], vol = 8 * h[0] * h[1] * h[2]; header(b, 3, h.map(x => -x), h, m); b.f32(0x14, Math.hypot(...h)); b.u32(0x4C, STONE); b.vec(0x60, I, vol); margin = Math.min(margin, m); mass = { at, I, vol }; return { b, at, p };
    });
    header(C, 6, root.lo, root.hi, margin); if (mass) C.vec(0x50, mass.at), C.vec(0x60, mass.I, mass.vol);
    if (kids.length > 5) C.link(0xA0, tree(B, root, nodes)); C.link(0x70, B.pointers(kids.map(k => k.b)));
    const M = B.system(kids.length * 64), F = B.system(kids.length * 16);
    kids.forEach((k, i) => { M.vec(i * 64, [1, 0, 0]); M.vec(i * 64 + 16, [0, 1, 0]); M.vec(i * 64 + 32, [0, 0, 1]); M.vec(i * 64 + 48, k.at); F.u32(i * 16, k.p.veil ? 0x0C : 0x3E); F.u32(i * 16 + 8, 0x07F33E40); F.u32(i * 16 + 12, 0x20); });
    C.link(0x78, M); C.link(0x80, M); C.link(0x88, F); C.u16(0x98, kids.length); C.u16(0x9A, kids.length); C.u32(0x9C, box ? 7 : 5); return C;
  }

  // ---- le tout ----
  // geoms : { m, v, idx } (v : place, normale, uv ; 8 nombres par sommet). mats : { surface, color, normal, spec, id... } (textures de texture()).
  function build(name, geoms, mats, coll, veil, box) {
    const B = new Builder(), root = B.system(0xE0), page = B.system(0x20); let use = [];
    for (const g of geoms) {  // triangles ecrases, sommets inutiles, faces des deux cotes pour les decoupes
      const idx = []; for (let t = 0; t < g.idx.length; t += 3) if (g.idx[t] !== g.idx[t + 1] && g.idx[t + 1] !== g.idx[t + 2] && g.idx[t + 2] !== g.idx[t]) idx.push(g.idx[t], g.idx[t + 1], g.idx[t + 2]);
      if (!idx.length) continue; const n = g.v.length / 8, on = new Int32Array(n).fill(-1); for (const i of idx) on[i] = 0; let k = 0; for (let i = 0; i < n; i++) if (!on[i]) on[i] = k++;
      let v = g.v; if (k < n) { v = new Float32Array(k * 8); for (let i = 0; i < n; i++) if (on[i] >= 0) v.set(g.v.subarray(i * 8, i * 8 + 8), on[i] * 8); }
      use.push({ m: g.m, v, idx: Uint16Array.from(idx, i => on[i]) });
    }
    if (!use.length) throw new Error(name + ' : vide');
    const [low, high] = boundsOf(use.map(g => g.v)); const mid = [0, 1, 2].map(k => (low[k] + high[k]) / 2);
    root.link(8, page); root.vec(0x20, mid, Math.hypot(...sub(high, low)) / 2); root.vec(0x30, low); root.vec(0x40, high); root.link(0xA8, B.system(ascii(name + '.#dr\0')));
    const list = [...new Set(use.map(g => g.m))].sort((a, b) => a - b), own = name.toLowerCase(), tex = new Map(), put = (n, t) => { if (!tex.has(n)) tex.set(n, t); return n; };
    const shaders = list.map(q => {
      const m = mats[q], c = put(own + '_c' + m.cid, m.color), n = m.normal ? put(own + '_n' + m.nid + '_n', m.normal) : put(own + '_flat_n', plain(255, 128, 128, false)), s = m.spec ? put(own + '_' + m.sid + '_s', m.spec) : put(own + '_plain_s', plain(255, 181, 0, false));
      return addShader(B, CARDS[m.surface], { [DIFFUSE]: c, [NORMAL]: n, [SURFACE]: s, [GLOW]: c, [SPEC2]: put(own + '_plain_s2', plain(128, 0, 0, false)) });
    });
    const group = B.system(0x40), names = [...tex.keys()].sort((a, b) => joaat(a) - joaat(b)), keys = B.system(names.length * 4);
    const pics = names.map((n, i) => { keys.u32(i * 4, joaat(n)); const t = tex.get(n), b = B.system(t.block.slice()); b.link(0x18, B.graphics(t.pixels, 0x1000)); b.link(0x28, b, 0x50); b.link(0x30, nameRecord(B, n), 0x10); return b; });
    const dict = B.system(0x40); dict.u32(0x18, 1); Builder.array(dict, 0x20, keys, names.length); Builder.array(dict, 0x30, B.pointers(pics), names.length);
    group.link(8, dict); Builder.array(group, 0x10, B.pointers(shaders), shaders.length); root.link(0x10, group);

    const regions = [], models = []; for (let k = 0; k < 4; k++) root.f32(0x70 + k * 4, LAST);
    for (let at = 0; at < use.length; at += 100) {
      const part = use.slice(at, at + 100), model = B.system(0x40), index = B.system(part.length * 2), geo = [], boxes = [], from = regions.length;
      part.forEach((g, i) => {
        const m = mats[g.m], card = CARDS[m.surface]; let { v, idx } = g;
        if (m.surface === 'C' && v.length / 8 <= 32767) { const n = v.length / 8, w = new Float32Array(v.length * 2), x = new Uint16Array(idx.length * 2); w.set(v); w.set(v, v.length); for (let q = n; q < 2 * n; q++) for (let k = 3; k < 6; k++) w[q * 8 + k] = -w[q * 8 + k]; x.set(idx); for (let t = 0; t < idx.length; t += 3) x[idx.length + t] = idx[t] + n, x[idx.length + t + 1] = idx[t + 2] + n, x[idx.length + t + 2] = idx[t + 1] + n; v = w; idx = x; }
        const e = encode(card, v, idx, low, high), vb = buffer(B, 0x50, e.data, 0x00090004, 0x1601); vb.link(0x40, B.system(e.decl)); const d = B.system(0x20); d.link(0, buffer(B, 0x40, e.index.data, 0x00080004, 0x1380));
        d.u16(8, e.index.meshlets); d.u16(0xA, e.index.triangles); d.u32(0xC, e.index.refs << 8 >>> 0); const b = B.system(0x50), h = digest(e.data, e.index.data); b.link(8, vb); b.u32(0x30, h[0]); b.u32(0x34, h[1]); b.link(0x40, d); geo.push(b);
        index.u16(i * 2, list.indexOf(g.m)); const [lo, hi] = boundsOf([v]); boxes.push([lo, hi]); regions.push([lo, hi, density(g.v, g.idx)]);
      });
      if (boxes.length > 1) boxes.unshift([[0, 1, 2].map(k => Math.min(...boxes.map(b => b[0][k]))), [0, 1, 2].map(k => Math.max(...boxes.map(b => b[1][k])))]);
      const bt = B.system(boxes.length * 32); boxes.forEach(([l, h], i) => { bt.vec(i * 32, l, l[0]); bt.vec(i * 32 + 16, h, h[0]); });
      Builder.array(model, 8, B.pointers(geo), geo.length); model.u16(0x16, geo.length); model.link(0x18, bt); model.link(0x20, index); model.u32(0x30, 0x2400); model.u32(0x34, (geo.length << 16 | geo.length * 2 << 8 | 0xFF) >>> 0); models.push([model, from, regions.length]);
    }
    const lod = B.system(0x10); Builder.array(lod, 0, B.pointers(models.map(m => m[0])), models.length); root.link(0x50, lod); root.u32(0x80, 0xFF00 | use.reduce((a, g) => a | 1 << CARDS[mats[g.m].surface].bucket, 0));
    const rb = B.system(0x70), dn = B.system(regions.length * 16), rt = B.system(regions.length * 0x50), range = l => { const t = B.system(l.length * 4); l.forEach(([a, b], i) => { t.u16(i * 4, a); t.u16(i * 4 + 2, b); }); return t; };
    regions.forEach(([l, h, d], i) => { dn.f32(i * 16, d); rt.vec(i * 80, l); rt.vec(i * 80 + 16, h); rt.vec(i * 80 + 32, [1, 0, 0]); rt.vec(i * 80 + 48, [0, 1, 0]); rt.vec(i * 80 + 64, [0, 0, 1]); });
    Builder.array(rb, 0, dn, regions.length * 4); Builder.array(rb, 0x10, range([[0, models.length]]), 1); Builder.array(rb, 0x20, range(models.map(m => [m[1], m[2]])), models.length); Builder.array(rb, 0x30, range(regions.map((_, i) => [i, i + 1])), regions.length); Builder.array(rb, 0x40, rt, regions.length);
    root.link(0xB0, rb); root.u32(0xB8, 0x103); const c = collision(B, coll, veil, box); if (c) root.link(0xC8, c);
    return B.build(page);
  }
  return { cards, texture, plain, build, joaat, murmur };
})();
if (typeof module !== 'undefined') module.exports = ZDR;
