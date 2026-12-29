// D'un .glb exporte de Blender aux fichiers d'une carte perso (.dat + .zdr). GPL-3.0. Lu par le mod dans src/theatreplan.h.
const CARTE = (() => {
  const X0 = -60, Y0 = -60, C = 0.25, W = 480, H = 500, TALL = 1.75, STEP = 0.5, NEAR = 1;  // comme src/theatreplan.h et nav.cpp
  const MOST_PIECES = 42, MOST_LEAVES = 44, MOST_GATES = 16, MOST_LAMPS = 384;
  // demi-largeur, demi-profondeur, hauteur des machines
  const MACHINES = [['BOX', .90, .45], ['UPGRADE', .90, .65], ['PERK_1', .40, .40], ['PERK_2', .60, .52], ['PERK_3', .60, .38], ['PERK_4', .57, .47]];
  const GUNS = 11, DX = [1, 0, -1, 0, 1, -1, -1, 1], DY = [0, 1, 0, -1, 1, 1, -1, -1];
  class Fault extends Error { constructor(code, ...a) { super(code); this.code = code; this.args = a; } }

  // ---- lecture du .glb ----
  function parse(buf) {
    const v = new DataView(buf); if (buf.byteLength < 20 || v.getUint32(0, true) !== 0x46546C67) throw new Fault('notGlb');
    let at = 12, json = null, bin = null; while (at + 8 <= buf.byteLength) { const n = v.getUint32(at, true), t = v.getUint32(at + 4, true); if (at + 8 + n > buf.byteLength) throw new Fault('cut'); if (t === 0x4E4F534A) json = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, at + 8, n))); else if (t === 0x004E4942 && !bin) bin = new Uint8Array(buf, at + 8, n); at += 8 + n; }
    if (!json) throw new Fault('notGlb');
    for (const e of json.extensionsRequired || []) if (/draco|meshopt|quantization/i.test(e)) throw new Fault('draco');
    return { json, bin };
  }
  const TYPES = { 5120: [Int8Array, 127], 5121: [Uint8Array, 255], 5122: [Int16Array, 32767], 5123: [Uint16Array, 65535], 5125: [Uint32Array, 1], 5126: [Float32Array, 1] }, SIZE = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
  function accessor({ json, bin }, i) {
    const a = json.accessors[i], [T, max] = TYPES[a.componentType], n = SIZE[a.type], out = new (a.componentType === 5126 || a.normalized ? Float32Array : T)(a.count * n);
    if (a.sparse) throw new Fault('sparse'); if (a.bufferView === undefined) return out;
    const b = json.bufferViews[a.bufferView], off = bin.byteOffset + (b.byteOffset || 0) + (a.byteOffset || 0), size = T.BYTES_PER_ELEMENT * n, stride = b.byteStride || size, src = new Uint8Array(bin.buffer), row = new Uint8Array(size), el = new T(row.buffer), k = a.normalized ? 1 / max : 1;
    if (off + (a.count - 1) * stride + size > bin.byteOffset + bin.length) throw new Fault('cut');
    if (stride === size && k === 1) { new Uint8Array(out.buffer).set(src.subarray(off, off + a.count * size)); return out; }
    for (let q = 0; q < a.count; q++) { row.set(src.subarray(off + q * stride, off + q * stride + size)); for (let c = 0; c < n; c++) out[q * n + c] = el[c] * k; }
    return out;
  }
  const mul = (a, b) => { const r = new Float64Array(16); for (let c = 0; c < 4; c++) for (let l = 0; l < 4; l++) { let s = 0; for (let k = 0; k < 4; k++) s += a[k * 4 + l] * b[c * 4 + k]; r[c * 4 + l] = s; } return r; };
  function local(n) {
    if (n.matrix) return Float64Array.from(n.matrix);
    const [x, y, z, w] = n.rotation || [0, 0, 0, 1], s = n.scale || [1, 1, 1], t = n.translation || [0, 0, 0];
    return Float64Array.from([(1 - 2 * (y * y + z * z)) * s[0], 2 * (x * y + z * w) * s[0], 2 * (x * z - y * w) * s[0], 0, 2 * (x * y - z * w) * s[1], (1 - 2 * (x * x + z * z)) * s[1], 2 * (y * z + x * w) * s[1], 0, 2 * (x * z + y * w) * s[2], 2 * (y * z - x * w) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0, ...t, 1]);
  }
  // Repere de Blender : x, y au sol, z en haut. Le glTF a y en haut : (x, y, z) -> (x, -z, y).
  const place = m => [m[12], -m[14], m[13]], front = m => [m[8], -m[10]];  // face avant d'un Empty : son -Y dans Blender, +Z dans le glTF

  class Tris {  // triangles : 3 sommets de 8 nombres (place, normale, uv), et une matiere
    constructor() { this.v = new Float32Array(24 * 1024); this.m = new Int32Array(1024); this.n = 0; }
    room(k) { while ((this.n + k) * 24 > this.v.length) { const v = new Float32Array(this.v.length * 2), m = new Int32Array(this.m.length * 2); v.set(this.v); m.set(this.m); this.v = v; this.m = m; } }
    add(p, m) { this.room(1); this.v.set(p, this.n * 24); this.m[this.n++] = m; }
  }
  class Floats { constructor() { this.v = new Float32Array(9 * 1024); this.n = 0; } push(...p) { if (this.n + p.length > this.v.length) { const v = new Float32Array(this.v.length * 2); v.set(this.v); this.v = v; } this.v.set(p, this.n); this.n += p.length; } get() { return this.v.slice(0, this.n); } }

  function scene(g) {
    const { json } = g, out = { marks: [], meshes: [], lights: [] }, seen = new Set(), all = json.nodes || [], defs = (json.extensions && json.extensions.KHR_lights_punctual || {}).lights || [];
    const kids = new Set(); all.forEach(n => (n.children || []).forEach(c => kids.add(c)));
    const roots = json.scenes && json.scenes.length ? json.scenes[json.scene || 0].nodes || [] : all.map((_, i) => i).filter(i => !kids.has(i));
    const stack = roots.map(i => [i, null, null]).reverse();
    while (stack.length) {
      const [i, up, door] = stack.pop(), n = all[i]; if (!n || seen.has(i)) continue; seen.add(i);
      const m = up ? mul(up, local(n)) : local(n), name = n.name || '', d = door || (/^DOOR[ _-]*\d+/i.test(name) ? { name, m } : null);
      if (n.mesh !== undefined) out.meshes.push({ name, mesh: n.mesh, m, door: d });
      else if (n.extensions && n.extensions.KHR_lights_punctual) out.lights.push({ ...defs[n.extensions.KHR_lights_punctual.light], name, m });
      else out.marks.push({ name, at: place(m), front: front(m) });
      for (const c of n.children || []) stack.push([c, m, d]);
    }
    return out;
  }

  // ---- matieres ----
  const luminous = c => Math.max(...c) > 0;
  function materials(g) {
    const list = (g.json.materials || []).map(m => {
      const p = m.pbrMetallicRoughness || {}, img = t => { if (!t) return null; const x = g.json.textures[t.index]; const s = x.extensions && x.extensions.EXT_texture_webp ? x.extensions.EXT_texture_webp.source : x.source; return s === undefined ? null : s; };
      const mode = m.alphaMode || 'OPAQUE', name = m.name || '', base = p.baseColorTexture, tr = base && base.extensions && base.extensions.KHR_texture_transform || null; let factor = p.baseColorFactor || [1, 1, 1, 1];
      if (!base && m.emissiveFactor && luminous(m.emissiveFactor) && !luminous(factor.slice(0, 3))) factor = [...m.emissiveFactor, factor[3]];
      return { name, surface: mode === 'MASK' ? 'C' : mode === 'BLEND' ? /decal|autocollant|sticker/i.test(name) ? 'D' : 'G' : 'S', cut: m.alphaCutoff ?? .5, factor, color: img(base), uv: tr && tr.texCoord !== undefined ? tr.texCoord : base ? base.texCoord || 0 : 0, tr,
        normal: img(m.normalTexture), mr: img(p.metallicRoughnessTexture), metal: p.metallicFactor ?? 1, rough: p.roughnessFactor ?? 1, two: !!m.doubleSided };
    });
    list.push({ name: '(none)', surface: 'S', cut: .5, factor: [.6, .6, .6, 1], color: null, uv: 0, tr: null, normal: null, mr: null, metal: 0, rough: .7, two: true });
    return list;
  }

  // ---- maillages : triangles affiches, triangles solides ----
  const BOXF = [[0, 2, 1], [1, 2, 3], [4, 5, 6], [5, 7, 6], [0, 1, 4], [1, 5, 4], [2, 6, 3], [3, 6, 7], [0, 4, 2], [2, 4, 6], [1, 3, 5], [3, 7, 5]];
  const boxTris = c => BOXF.flatMap(f => f.flatMap(i => c[i]));  // c : 8 coins, bits x y z
  const corners = (lo, hi) => Array.from({ length: 8 }, (_, i) => [i & 1 ? hi[0] : lo[0], i & 2 ? hi[1] : lo[1], i & 4 ? hi[2] : lo[2]]);
  const LONG = 12;  // un grand sol d'une piece est recoupe : le jeu cache et eclaire par petits groupes
  function cutLong(T, p, m, depth = 0) {
    let best = LONG * LONG, e = -1; for (let k = 0; k < 3; k++) { const a = k * 8, b = (k + 1) % 3 * 8, d = (p[a] - p[b]) ** 2 + (p[a + 1] - p[b + 1]) ** 2 + (p[a + 2] - p[b + 2]) ** 2; if (d > best) best = d, e = k; }
    if (e < 0 || depth > 16) { T.add(p, m); return; }
    const a = e * 8, b = (e + 1) % 3 * 8, c = (e + 2) % 3 * 8, A = p.slice(a, a + 8), B = p.slice(b, b + 8), D = p.slice(c, c + 8), M = A.map((x, i) => (x + B[i]) / 2);
    cutLong(T, [...A, ...M, ...D], m, depth + 1); cutLong(T, [...M, ...B, ...D], m, depth + 1);
  }
  function meshes(g, sc, mats, shift, log) {
    const T = new Tris(), S = new Floats(), doors = new Map(), cache = new Map(), two = []; let skipped = 0, noUv = new Set();
    const read = i => { if (!cache.has(i)) cache.set(i, accessor(g, i)); return cache.get(i); };
    for (const o of sc.meshes) {
      const m = o.m, n3 = [m[5] * m[10] - m[6] * m[9], m[6] * m[8] - m[4] * m[10], m[4] * m[9] - m[5] * m[8], m[2] * m[9] - m[1] * m[10], m[0] * m[10] - m[2] * m[8], m[1] * m[8] - m[0] * m[9], m[1] * m[6] - m[2] * m[5], m[2] * m[4] - m[0] * m[6], m[0] * m[5] - m[1] * m[4]];
      const det = m[0] * n3[0] + m[1] * n3[1] + m[2] * n3[2], flip = det < 0, sg = flip ? -1 : 1, hidden = /^COLL([ _.-]|\d|$)/i.test(o.name), ghost = /^NOCOLL/i.test(o.name);
      let into = T, off = shift; if (o.door) { if (!doors.has(o.door)) doors.set(o.door, new Tris()); into = doors.get(o.door); }
      const solid = []; let shape = null;
      for (const p of g.json.meshes[o.mesh].primitives) {
        if ((p.mode ?? 4) !== 4 || p.attributes.POSITION === undefined) { skipped++; continue; }
        const P = read(p.attributes.POSITION), N = p.attributes.NORMAL !== undefined ? read(p.attributes.NORMAL) : null, q = p.material === undefined ? mats.length - 1 : p.material, M = mats[q], U = p.attributes['TEXCOORD_' + M.uv] !== undefined ? read(p.attributes['TEXCOORD_' + M.uv]) : null, n = P.length / 3, I = p.indices !== undefined ? read(p.indices) : Uint32Array.from({ length: n }, (_, i) => i);
        if (!U && M.color !== null && !hidden) noUv.add(o.name);
        const V = new Float64Array(n * 8), tr = M.tr, [ox, oy] = tr && tr.offset || [0, 0], [sx, sy] = tr && tr.scale || [1, 1], rt = tr && tr.rotation || 0, cs = Math.cos(rt), sn = Math.sin(rt);
        for (let i = 0; i < n; i++) {
          const x = P[i * 3], y = P[i * 3 + 1], z = P[i * 3 + 2], k = i * 8; V[k] = m[0] * x + m[4] * y + m[8] * z + m[12] + off[0]; V[k + 1] = -(m[2] * x + m[6] * y + m[10] * z + m[14]) + off[1]; V[k + 2] = m[1] * x + m[5] * y + m[9] * z + m[13] + off[2];
          if (N) { const a = N[i * 3] * sg, b = N[i * 3 + 1] * sg, c = N[i * 3 + 2] * sg, nx = n3[0] * a + n3[3] * b + n3[6] * c, ny = n3[1] * a + n3[4] * b + n3[7] * c, nz = n3[2] * a + n3[5] * b + n3[8] * c, l = Math.hypot(nx, ny, nz) || 1; V[k + 3] = nx / l; V[k + 4] = -nz / l; V[k + 5] = ny / l; }
          if (U) { const u = U[i * 2] * sx, w = U[i * 2 + 1] * sy; V[k + 6] = cs * u + sn * w + ox; V[k + 7] = -sn * u + cs * w + oy; }
        }
        let du = 0, dv = 0; if (U) { const a = [], b = []; for (let i = 0; i < n; i += Math.max(1, n >> 8)) a.push(V[i * 8 + 6]), b.push(V[i * 8 + 7]); a.sort((x, y) => x - y); b.sort((x, y) => x - y); du = Math.floor(a[a.length >> 1]); dv = Math.floor(b[b.length >> 1]); for (let i = 0; i < n; i++) V[i * 8 + 6] -= du, V[i * 8 + 7] -= dv; }
        for (let t = 0; t + 2 < I.length; t += 3) {
          const a = I[t] * 8, b = I[t + (flip ? 2 : 1)] * 8, c = I[t + (flip ? 1 : 2)] * 8; if (!isFinite(V[a] + V[a + 1] + V[a + 2] + V[b] + V[b + 1] + V[b + 2] + V[c] + V[c + 1] + V[c + 2])) continue;
          const tri = [...V.subarray(a, a + 8), ...V.subarray(b, b + 8), ...V.subarray(c, c + 8)], e = [tri[8] - tri[0], tri[9] - tri[1], tri[10] - tri[2]], f = [tri[16] - tri[0], tri[17] - tri[1], tri[18] - tri[2]], w = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]], l = Math.hypot(...w); if (l < 1e-9) continue;
          if (!N) for (let k = 0; k < 24; k += 8) tri[k + 3] = w[0] / l, tri[k + 4] = w[1] / l, tri[k + 5] = w[2] / l;
          if (M.surface === 'G') for (const k of [6, 7]) { const s = Math.floor(Math.min(tri[k], tri[k + 8], tri[k + 16])); tri[k] -= s; tri[k + 8] -= s; tri[k + 16] -= s; }
          if (M.surface === 'D') for (let k = 0; k < 24; k += 8) for (let j = 0; j < 3; j++) tri[k + j] += tri[k + 3 + j] * .004;
          if (!hidden) o.door ? into.add(tri, q) : cutLong(into, tri, q);
          if (!o.door && !ghost && M.surface !== 'D') solid.push(tri[0], tri[1], tri[2], tri[8], tri[9], tri[10], tri[16], tri[17], tri[18]);
        }
      }
      if (solid.length) {  // un petit meuble tres detaille devient un bloc : plus leger, et personne ne s'y coince
        const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; for (let i = 0; i < solid.length; i++) { const k = i % 3; if (solid[i] < lo[k]) lo[k] = solid[i]; if (solid[i] > hi[k]) hi[k] = solid[i]; }
        if (!hidden && solid.length > 60 * 9 && Math.max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]) < 1.5) S.push(...boxTris(corners(lo, hi)));
        else for (let i = 0; i < solid.length; i += 9) S.push(...solid.slice(i, i + 9));
      }
    }
    if (skipped) log('skipped', skipped); if (noUv.size) log('noUv', [...noUv].slice(0, 6).join(', '), noUv.size);
    return { T, S: S.get(), doors };
  }

  // ---- ou un corps tient debout (nav.cpp) ----
  function walkable(tris) {
    let cap = 1 << 20, n = 0, cell = new Int32Array(cap), lo = new Float32Array(cap), hi = new Float32Array(cap), wk = new Uint8Array(cap);
    const more = () => { cap *= 2; const g = (A, a) => { const b = new A(cap); b.set(a); return b; }; cell = g(Int32Array, cell); lo = g(Float32Array, lo); hi = g(Float32Array, hi); wk = g(Uint8Array, wk); };
    const A = new Float64Array(48), B = new Float64Array(48), D = new Float64Array(48);
    const clip = (src, n, dst, ax, v, keep) => { let m = 0; for (let k = 0; k < n; k++) { const a = k * 3, b = (k + 1) % n * 3; let da = src[a + ax] - v, db = src[b + ax] - v; if (!keep) da = -da, db = -db; if (da >= 0) { dst[m] = src[a]; dst[m + 1] = src[a + 1]; dst[m + 2] = src[a + 2]; m += 3; } if (da > 0 && db < 0 || da < 0 && db > 0) { const t = da / (da - db); dst[m] = src[a] + (src[b] - src[a]) * t; dst[m + 1] = src[a + 1] + (src[b + 1] - src[a + 1]) * t; dst[m + 2] = src[a + 2] + (src[b + 2] - src[a + 2]) * t; m += 3; } } return m / 3; };
    const S = new Float64Array(9);
    for (let t = 0; t < tris.length; t += 9) {
      for (let k = 0; k < 9; k++) S[k] = tris[t + k];
      const e = [S[3] - S[0], S[4] - S[1], S[5] - S[2]], f = [S[6] - S[0], S[7] - S[1], S[8] - S[2]], nz = e[0] * f[1] - e[1] * f[0], l = Math.hypot(e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], nz); if (l < 1e-9) continue; const walk = Math.abs(nz) / l > .64;
      const i0 = Math.max(0, Math.floor((Math.min(S[0], S[3], S[6]) - X0) / C)), i1 = Math.min(W - 1, Math.floor((Math.max(S[0], S[3], S[6]) - X0) / C));
      for (let i = i0; i <= i1; i++) {
        let q = clip(S, 3, A, 0, X0 + i * C, true); q = clip(A, q, B, 0, X0 + (i + 1) * C, false); if (q < 2) continue; let ly = 1e9, hy = -1e9; for (let k = 0; k < q; k++) { ly = Math.min(ly, B[k * 3 + 1]); hy = Math.max(hy, B[k * 3 + 1]); }
        for (let j = Math.max(0, Math.floor((ly - Y0) / C)); j <= Math.min(H - 1, Math.floor((hy - Y0) / C)); j++) {
          let m = clip(B, q, D, 1, Y0 + j * C, true); m = clip(D, m, A, 1, Y0 + (j + 1) * C, false); if (m < 2) continue; let a = 1e9, b = -1e9; for (let k = 0; k < m; k++) { a = Math.min(a, A[k * 3 + 2]); b = Math.max(b, A[k * 3 + 2]); }
          if (n === cap) more(); cell[n] = j * W + i; lo[n] = a; hi[n] = b; wk[n++] = +walk;
        }
      }
    }
    const first = new Int32Array(W * H + 1); for (let k = 0; k < n; k++) first[cell[k] + 1]++; for (let k = 0; k < W * H; k++) first[k + 1] += first[k];
    const at = first.slice(), order = new Int32Array(n); for (let k = 0; k < n; k++) order[at[cell[k]]++] = k;
    const ni = [], nj = [], nz = [], top = [], start = new Int32Array(W * H + 1);
    for (let c = 0; c < W * H; c++) {
      start[c] = ni.length; if (first[c] === first[c + 1]) continue; const s = Array.from(order.subarray(first[c], first[c + 1])).sort((a, b) => lo[a] - lo[b]), o = [];
      for (const k of s) { const x = { lo: lo[k], hi: hi[k], walk: !!wk[k], w: wk[k] ? hi[k] : -1e9 }, b = o[o.length - 1]; if (b && x.lo <= b.hi + .02) { if (x.hi > b.hi + .04) b.walk = x.walk; else if (Math.abs(x.hi - b.hi) <= .04) b.walk = b.walk || x.walk; b.hi = Math.max(b.hi, x.hi); b.w = Math.max(b.w, x.w); } else o.push(x); }
      for (let q = 0; q < o.length; q++) { const t = q + 1 < o.length ? o[q + 1].lo : 99; if ((o[q].walk || o[q].hi - o[q].w <= .22) && t - o[q].hi >= TALL) { ni.push(c % W); nj.push(c / W | 0); nz.push(o[q].hi); top.push(t); } }
    }
    start[W * H] = ni.length; const N = ni.length, z = Float32Array.from(nz), L = new Int32Array(N * 8).fill(-1);
    const link = (k, d) => { const i = ni[k] + DX[d], j = nj[k] + DY[d]; if (i < 0 || j < 0 || i >= W || j >= H) return -1; let b = -1, bd = STEP; for (let m = start[j * W + i]; m < start[j * W + i + 1]; m++) { const e = Math.abs(z[m] - z[k]); if (e <= bd && Math.min(top[k], top[m]) - Math.max(z[k], z[m]) >= TALL) bd = e, b = m; } return b; };
    for (let k = 0; k < N; k++) for (let d = 0; d < 4; d++) L[k * 8 + d] = link(k, d);
    for (let k = 0; k < N; k++) for (let d = 4; d < 8; d++) { const a = L[k * 8 + d - 4], b = L[k * 8 + (d - 3) % 4], p = a >= 0 ? L[a * 8 + (d - 3) % 4] : -1, q = b >= 0 ? L[b * 8 + d - 4] : -1; L[k * 8 + d] = p >= 0 && p === q ? p : -1; }
    // distance au bord, en cases (deux passes suffisent rarement : file par paliers)
    const d = new Float32Array(N).fill(1e9), ring = []; const put = (k, v) => { d[k] = v; const b = Math.floor(v * 4); (ring[b] ||= []).push(k); };
    for (let k = 0; k < N; k++) for (let e = 0; e < 8; e++) if (L[k * 8 + e] < 0) { put(k, 0); break; }
    for (let b = 0; b < ring.length; b++) for (let x = 0; ring[b] && x < ring[b].length; x++) { const k = ring[b][x]; if (Math.floor(d[k] * 4) < b) continue; for (let e = 0; e < 8; e++) { const m = L[k * 8 + e], w = d[k] + (e < 4 ? 1 : 1.414); if (m >= 0 && w < d[m] - 1e-6) put(m, w); } }
    return { N, i: Int16Array.from(ni), j: Int16Array.from(nj), z, d, L };
  }
  const posOf = (n, k) => [X0 + (n.i[k] + .5) * C, Y0 + (n.j[k] + .5) * C, n.z[k]];
  function flood(n, allow) {
    const r = new Int32Array(n.N).fill(-1), size = [], st = []; for (let s = 0; s < n.N; s++) { if (!allow[s] || r[s] >= 0) continue; const id = size.length; let c = 0; st.push(s); r[s] = id; while (st.length) { const k = st.pop(); c++; for (let e = 0; e < 8; e++) { const m = n.L[k * 8 + e]; if (m >= 0 && allow[m] && r[m] < 0) r[m] = id, st.push(m); } } size.push(c); }
    return { r, size };
  }

  // ---- murs invisibles : tout le tour de la zone de jeu, sauf la ou un vrai mur monte deja assez haut (murs.py) ----
  function veils(n, P, tris) {
    const HZ = 275, occ = new Uint8Array(Math.ceil(W * H * HZ / 8)), mark = (x, y, z) => { const i = Math.floor((x - X0) / C), j = Math.floor((y - Y0) / C), h = Math.floor((z + 15) / .2); if (i < 0 || j < 0 || h < 0 || i >= W || j >= H || h >= HZ) return; const b = (j * W + i) * HZ + h; occ[b >> 3] |= 1 << (b & 7); };
    for (let t = 0; t < tris.length; t += 9) { const v = k => tris[t + k], a = [v(3) - v(0), v(4) - v(1), v(5) - v(2)], b = [v(6) - v(0), v(7) - v(1), v(8) - v(2)], q = Math.max(1, Math.ceil(Math.max(Math.hypot(...a), Math.hypot(...b), Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2])) / .11)); for (let i = 0; i <= q; i++) for (let j = 0; j <= q - i; j++) mark(v(0) + a[0] * i / q + b[0] * j / q, v(1) + a[1] * i / q + b[1] * j / q, v(2) + a[2] * i / q + b[2] * j / q); }
    const n4 = (k, e) => { const m = n.L[k * 8 + e]; return m >= 0 && P[m] ? m : -1; }, edge = new Map(), id = (k, e) => k * 4 + e;
    for (let k = 0; k < n.N; k++) if (P[k]) for (let e = 0; e < 4; e++) {
      if (n4(k, e) >= 0) continue; const z = n.z[k], h0 = Math.max(0, Math.floor((z + 15.6) / .2)), h1 = Math.min(HZ, Math.floor((z + 17.7) / .2)); let need = true;
      for (let s = 0; s < 3 && need; s++) { const a = n.i[k] + DX[e] * s, b = n.j[k] + DY[e] * s; if (a < 0 || b < 0 || a >= W || b >= H) continue; let c = 0; for (let h = h0; h < h1; h++) { let on = false; for (let w = -1; w < 2 && !on; w++) { const x = a + DY[e] * w, y = b + DX[e] * w; if (x < 0 || y < 0 || x >= W || y >= H) continue; const q = (y * W + x) * HZ + h; on = !!(occ[q >> 3] >> (q & 7) & 1); } c += on; } if (c > .93 * (h1 - h0)) need = false; }
      edge.set(id(k, e), need);
    }
    const after = q => { const k = q >> 2, e = q & 3, f = (e + 1) % 4, m = n4(k, f); if (m < 0) return id(k, f); const p = n4(m, e); if (p < 0) return id(m, e); const g = (e + 3) % 4; return n4(p, g) < 0 ? id(p, g) : -1; };
    const mid = q => { const k = q >> 2, e = q & 3; return [X0 + (n.i[k] + .5 + .5 * DX[e]) * C, Y0 + (n.j[k] + .5 + .5 * DY[e]) * C, n.z[k]]; };
    const left = new Set(edge.keys()), seg = [];
    for (const s of edge.keys()) {
      if (!left.has(s)) continue; left.delete(s); const c = [s]; let q = s, closed = false; for (;;) { q = after(q); if (q === s) { closed = true; break; } if (q < 0 || !left.has(q)) break; left.delete(q); c.push(q); }
      const p = c.map(mid), f = c.map(x => edge.get(x)); if (closed && c.length > 1) p.push(p[0]), f.push(f[0]);
      if (p.length < 2) { if (f[0]) { const e = s & 3, a = [Math.abs(DY[e]) * .125, Math.abs(DX[e]) * .125]; seg.push([[p[0][0] - a[0], p[0][1] - a[1], p[0][2]], [p[0][0] + a[0], p[0][1] + a[1], p[0][2]]]); } continue; }
      let len = 0; for (let i = 1; i < p.length; i++) len += Math.hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]); if (closed && len < 1.8) continue;  // petit objet : rien a fermer
      for (let i = 0; i < p.length - 1;) {
        if (!f[i] && !f[i + 1]) { i++; continue; } let j = i + 1;
        for (; j < p.length - 1 && (f[j] || f[j + 1]); j++) { const a = p[i], b = p[j + 1], lx = b[0] - a[0], ly = b[1] - a[1], l = Math.hypot(lx, ly); if (l < 1e-6) break; let ok = true; for (let k = i; k <= j + 1 && ok; k++) { const x = p[k][0] - a[0], y = p[k][1] - a[1], u = (x * lx + y * ly) / l / l; ok = Math.abs(x * ly - y * lx) / l <= .07 && Math.abs(p[k][2] - a[2] - u * (b[2] - a[2])) <= .25; } if (!ok) break; }
        seg.push([p[i], p[j]]); i = j;
      }
    }
    const t = []; let m = 0; for (const [a, b] of seg) { m += Math.hypot(b[0] - a[0], b[1] - a[1]); const A = [a[0], a[1], a[2] - .45], B = [b[0], b[1], b[2] - .45], D = [b[0], b[1], b[2] + 4], E = [a[0], a[1], a[2] + 4]; t.push(...A, ...B, ...D, ...A, ...D, ...E, ...A, ...D, ...B, ...A, ...E, ...D); }
    return { tris: Float32Array.from(t), length: m };
  }

  // ---- rayons courts contre les triangles solides (murs, plafonds) ----
  function rays(tris) {
    const G = 2, cells = new Map(); for (let t = 0; t < tris.length; t += 9) { const r = k => [Math.floor(Math.min(tris[t + k], tris[t + k + 3], tris[t + k + 6]) / G), Math.floor(Math.max(tris[t + k], tris[t + k + 3], tris[t + k + 6]) / G)], [a, b] = r(0), [c, d] = r(1); if ((b - a) * (d - c) > 10000) continue; for (let x = a; x <= b; x++) for (let y = c; y <= d; y++) { const k = x * 4096 + y; (cells.get(k) || cells.set(k, []).get(k)).push(t); } }
    return (o, d, max) => {  // premiere surface : [distance, normale], ou null
      let best = max, hit = -1; const done = new Set(); for (let s = 0; s <= max + G; s += G / 2) { const u = Math.min(s, max), k = Math.floor((o[0] + d[0] * u) / G) * 4096 + Math.floor((o[1] + d[1] * u) / G); if (done.has(k)) continue; done.add(k);
        for (const t of cells.get(k) || []) { const e = [tris[t + 3] - tris[t], tris[t + 4] - tris[t + 1], tris[t + 5] - tris[t + 2]], f = [tris[t + 6] - tris[t], tris[t + 7] - tris[t + 1], tris[t + 8] - tris[t + 2]], h = [d[1] * f[2] - d[2] * f[1], d[2] * f[0] - d[0] * f[2], d[0] * f[1] - d[1] * f[0]], a = e[0] * h[0] + e[1] * h[1] + e[2] * h[2]; if (Math.abs(a) < 1e-9) continue; const q = [o[0] - tris[t], o[1] - tris[t + 1], o[2] - tris[t + 2]], x = (q[0] * h[0] + q[1] * h[1] + q[2] * h[2]) / a; if (x < 0 || x > 1) continue; const g = [q[1] * e[2] - q[2] * e[1], q[2] * e[0] - q[0] * e[2], q[0] * e[1] - q[1] * e[0]], y = (d[0] * g[0] + d[1] * g[1] + d[2] * g[2]) / a; if (y < 0 || x + y > 1) continue; const l = (f[0] * g[0] + f[1] * g[1] + f[2] * g[2]) / a; if (l > 1e-4 && l < best) best = l, hit = t; } }
      if (hit < 0) return null; const t = hit, e = [tris[t + 3] - tris[t], tris[t + 4] - tris[t + 1], tris[t + 5] - tris[t + 2]], f = [tris[t + 6] - tris[t], tris[t + 7] - tris[t + 1], tris[t + 8] - tris[t + 2]]; let n = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]]; const l = Math.hypot(...n) || 1, s = n[0] * d[0] + n[1] * d[1] + n[2] * d[2] > 0 ? -1 : 1; return [best, n.map(v => v / l * s)];
    };
  }

  // ---- lampes ----
  function lamps(sc, shift, n, on, ray, fill, log) {
    const L = []; for (const l of sc.lights) {
      if (l.type === 'directional') { log('sun', l.name); continue; }
      const p = place(l.m), c = l.color || [1, 1, 1], m = Math.max(...c) || 1, watts = (l.intensity ?? 5000) / 54.35;  // Blender ecrit des candelas
      const own = l.range > 0 && l.range < 60, at = [p[0] + shift[0], p[1] + shift[1], p[2] + shift[2]], mode = 1 + ['FLICKER', 'DYING', 'PULSE', 'SURGE'].findIndex(x => l.name.toUpperCase().includes(x));
      // « Custom Distance » coche dans Blender : portee, force (100 W = normale) et couleur suivies exactement
      const row = own ? [...at, ...c.map(x => 255 * (x / m <= .0031308 ? 12.92 * x / m : 1.055 * (x / m) ** (1 / 2.4) - .055)), Math.min(22, Math.max(1.5, l.range))] : [...at, ...c.map(x => 255 * (.35 + .65 * x / m)), Math.min(22, Math.max(6, 5 + .4 * Math.sqrt(watts)))];
      row.glow = [mode, own ? Math.min(250, Math.max(1, Math.round(watts))) : 100]; L.push(row);
    }
    if (L.length > MOST_LAMPS) { log('lampsMany', L.length); L.length = MOST_LAMPS; }
    const own = L.length, K = []; for (let k = 0; k < n.N; k++) if (on[k]) K.push(k); const lit = new Uint8Array(n.N);
    const reach = l => { const r = l[6] * .62, hz = l[6] < 12 ? 4.5 : 14; let g = 0; const set = []; for (const k of K) { if (lit[k]) continue; const [x, y, z] = posOf(n, k); if ((x - l[0]) ** 2 + (y - l[1]) ** 2 < r * r && Math.abs(z + 1.2 - l[2]) < hz) { g++; set.push(k); } } return [g, set]; };
    for (const l of L) for (const k of reach(l)[1]) lit[k] = 1; const dark0 = K.filter(k => !lit[k]).length;
    if (fill) { let seed = 1; const rnd = m => { seed = Math.imul(seed ^ seed >>> 15, 0x2C1B3C6D) + 0x9E3779B9 | 0; return (seed >>> 0) % m; };
      for (let guard = 0; L.length < Math.min(MOST_LAMPS, own + 200) && guard < 200; guard++) { const dark = K.filter(k => !lit[k] && n.d[k] >= 3); if (dark.length < 40) break; let best = null; for (let q = 0; q < 24; q++) { const k = dark[rnd(dark.length)], p = posOf(n, k), l = [p[0], p[1], p[2] + 2.3, 255, 214, 160, 9], r = reach(l); if (!best || r[0] > best[0]) best = [r[0], l, r[1], p]; } const up = ray([best[3][0], best[3][1], best[3][2] + 1], [0, 0, 1], 8); best[1][2] = best[3][2] + Math.min(2.6, Math.max(1.6, (up ? up[0] + 1 : 9) - .1)); L.push(best[1]); for (const k of best[2]) lit[k] = 1; } }
    return { list: L, own, dark: K.length ? dark0 / K.length : 0 };
  }

  // ---- decoupe ----
  function pieces(T, mats, weight) {
    const G = new Float32Array(T.n * 3); for (let t = 0; t < T.n; t++) for (let k = 0; k < 3; k++) G[t * 3 + k] = (T.v[t * 24 + k] + T.v[t * 24 + 8 + k] + T.v[t * 24 + 16 + k]) / 3;
    const run = r => { const out = [], cut = (a, deep) => { const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9], use = new Set(); for (const t of a) { use.add(T.m[t]); for (let k = 0; k < 3; k++) { const x = G[t * 3 + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; } } const d = hi.map((x, k) => x - lo[k]); let mb = 0; for (const m of use) mb += weight(m);
        if (deep > 24 || Math.max(...d) < 1 || use.size <= 230 && a.length <= 130000 * r && Math.max(d[0], d[1]) <= 34 * r && mb <= 30 * r || a.length < 3000 && Math.max(...d) < 40 * r && mb <= 30 * r) { out.push(a); return; }
        const ax = Math.max(d[0], d[1]) > 14 ? d[0] >= d[1] ? 0 : 1 : d.indexOf(Math.max(...d)), s = Float32Array.from(a, t => G[t * 3 + ax]).sort(), x = Math.min(Math.max(s[s.length >> 1], lo[ax] + .3 * d[ax]), hi[ax] - .3 * d[ax]), l = a.filter(t => G[t * 3 + ax] < x), h = a.filter(t => G[t * 3 + ax] >= x); if (!l.length || !h.length) { out.push(a); return; } cut(l, deep + 1); cut(h, deep + 1); }; cut(Int32Array.from({ length: T.n }, (_, i) => i), 0); return out; };
    for (let r = 1; ; r *= 1.25) { const p = run(r); if (p.length <= MOST_PIECES || r > 12) return p; }
  }
  const Q = [2000, 2000, 2000, 100, 100, 100, 4000, 4000];
  function groups(T, list, org) {  // triangles -> sommets partages, par matiere
    const by = new Map(); for (const t of list) (by.get(T.m[t]) || by.set(T.m[t], []).get(T.m[t])).push(t); const out = [];
    for (const [m, all] of [...by].sort((a, b) => a[0] - b[0])) for (let at = 0; at < all.length; at += 20000) {
      const l = all.slice(at, at + 20000), cap = 1 << 32 - Math.clz32(l.length * 6), slot = new Int32Array(cap).fill(-1), key = new Int32Array(l.length * 24), v = new Float32Array(l.length * 24), idx = new Uint16Array(l.length * 3), q = new Int32Array(8); let n = 0;
      l.forEach((t, i) => { for (let c = 0; c < 3; c++) { const o = t * 24 + c * 8; let h = 7; for (let k = 0; k < 8; k++) { q[k] = Math.round(T.v[o + k] * Q[k]); h = Math.imul(h ^ q[k], 0x5BD1E995); h ^= h >>> 15; } h &= cap - 1; for (;; h = h + 1 & cap - 1) { const s = slot[h]; if (s < 0) { slot[h] = n; key.set(q, n * 8); for (let k = 0; k < 8; k++) v[n * 8 + k] = T.v[o + k] - (k < 3 ? org[k] : 0); idx[i * 3 + c] = n++; break; } let same = true; for (let k = 0; k < 8 && same; k++) same = key[s * 8 + k] === q[k]; if (same) { idx[i * 3 + c] = s; break; } } } });
      out.push({ m, v: v.slice(0, n * 8), idx });
    }
    return out;
  }

  // ---- images des matieres ----
  const toLin = c => c <= .04045 ? c / 12.92 : ((c + .055) / 1.055) ** 2.4, toSrgb = c => 255 * (c <= .0031308 ? c * 12.92 : 1.055 * c ** (1 / 2.4) - .055);
  async function paint(mats, use, image, size, tick) {
    const colors = new Map(), others = new Map(), norm = Math.min(size, 512) >> (size > 256 ? 1 : 0); let done = 0, id = 0;
    for (const q of use) {
      const m = mats[q]; tick(done++ / use.length); const kind = m.surface === 'S' ? 'dxt1' : 'dxt5', ck = [m.color, m.factor, m.surface, m.surface === 'C' ? m.cut : 0].join('|');
      if (!colors.has(ck)) {
        let w = 16, h = 16, px; const src = m.color !== null ? await image(m.color, size) : null; if (src) ({ w, h } = src), px = new Uint8Array(w * h * 4); else px = new Uint8Array(1024);
        const lut = [0, 1, 2].map(k => Uint8Array.from({ length: 256 }, (_, i) => Math.min(255, Math.round(m.factor[k] >= .999 ? i : toSrgb(toLin(i / 255) * m.factor[k]))))), add = m.surface === 'C' ? (.5 - m.cut) * 255 : 0;
        for (let i = 0; i < px.length; i += 4) { const s = src ? src.px : null, a = s ? s[i + 3] : 255; px[i] = lut[2][s ? s[i + 2] : 255]; px[i + 1] = lut[1][s ? s[i + 1] : 255]; px[i + 2] = lut[0][s ? s[i] : 255]; px[i + 3] = m.surface === 'S' ? 255 : Math.max(0, Math.min(255, a * m.factor[3] + add)); }
        colors.set(ck, [id++, ZDR.texture(w, h, px, kind, true)]);
      }
      [m.cid, m.tex] = colors.get(ck); m.out = { surface: m.surface, cid: m.cid, color: m.tex, normal: null, spec: null };
      if (m.normal !== null) { const k = 'n' + m.normal; if (!others.has(k)) { const s = await image(m.normal, norm); if (s) { const px = new Uint8Array(s.px.length); for (let i = 0; i < px.length; i += 4) px[i] = 255, px[i + 1] = 255 - s.px[i + 1], px[i + 2] = s.px[i], px[i + 3] = 255; others.set(k, [id++, ZDR.texture(s.w, s.h, px, 'dxt1', false)]); } else others.set(k, [0, null]); } [m.out.nid, m.out.normal] = others.get(k); }  // Blender : vert vers le haut, le jeu : vers le bas
      const metal = Math.round(m.metal * 255), rough = Math.round(m.rough * 255), k = 's' + [m.mr, metal, rough]; if (!others.has(k)) { const s = m.mr !== null ? await image(m.mr, norm) : null; if (s) { const px = new Uint8Array(s.px.length); for (let i = 0; i < px.length; i += 4) px[i] = 255, px[i + 1] = Math.max(40, s.px[i + 1] * m.rough), px[i + 2] = s.px[i + 2] * m.metal, px[i + 3] = 255; others.set(k, [id++, ZDR.texture(s.w, s.h, px, 'dxt1', false)]); } else others.set(k, [id++, ZDR.plain(255, Math.max(40, rough), metal, false)]); } [m.out.sid, m.out.spec] = others.get(k); m.out.sid = 'x' + m.out.sid;
    }
    return mats.map(m => m.out);
  }

  // ---- toute la carte ----
  // image(numero, cote max) -> { w, h, px } en RGBA, cotes en puissances de deux ; log(code, ...) ; step(numero, 0..1)
  async function convert(buf, opt, image, log, step, emit) {
    step('read', 0); const g = parse(buf), sc = scene(g), mats = materials(g); if (!sc.meshes.length) throw new Fault('empty');
    const mark = re => sc.marks.filter(m => re.test(m.name)), dup = '([ ._-]?\\d{3})?$', meshNamed = re => sc.meshes.some(m => re.test(m.name));
    const one = (re, code) => { const l = mark(re); if (l.length > 1) log('twice', code, l.length); return l[0] || null; };
    const START = one(new RegExp('^START' + dup, 'i'), 'START'); if (!START) throw new Fault(meshNamed(/^START/i) ? 'markMesh' : 'noStart', 'START');
    const wanted = MACHINES.map(([name]) => { const re = name === 'BOX' ? new RegExp('^BOX' + dup, 'i') : name === 'UPGRADE' ? new RegExp('^UPGRADE' + dup, 'i') : new RegExp('^PERK[ _-]?0?' + name.slice(-1) + dup.replace('?\\d', '\\d'), 'i'), m = one(re, name); return { name, m, mesh: !m && meshNamed(re) }; });
    const lost = wanted.filter(w => !w.m); if (lost.length) throw new Fault(lost.some(w => w.mesh) ? 'markMesh' : 'noMachine', lost.map(w => w.name).join(', '));

    // placer : centree si elle sort du terrain
    const box = (() => { const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; for (const o of sc.meshes) for (const p of g.json.meshes[o.mesh].primitives) { const a = g.json.accessors[p.attributes.POSITION]; if (!a || !a.min) continue; for (let c = 0; c < 8; c++) { const x = c & 1 ? a.max[0] : a.min[0], y = c & 2 ? a.max[1] : a.min[1], z = c & 4 ? a.max[2] : a.min[2], m = o.m, w = [m[0] * x + m[4] * y + m[8] * z + m[12], -(m[2] * x + m[6] * y + m[10] * z + m[14]), m[1] * x + m[5] * y + m[9] * z + m[13]]; for (let k = 0; k < 3; k++) lo[k] = Math.min(lo[k], w[k]), hi[k] = Math.max(hi[k], w[k]); } } return [lo, hi]; })();
    const [lo, hi] = box, size = hi.map((x, k) => x - lo[k]), shift = [0, 0, 0]; if (Math.max(size[0], size[1]) < 6) throw new Fault('tiny', size[0].toFixed(1), size[1].toFixed(1));
    if (lo[0] < -55 || hi[0] > 59 || lo[1] < -59 || hi[1] > 59) { const big = size[0] > 114 || size[1] > 118, c = big ? START.at : [(lo[0] + hi[0]) / 2 - 2, (lo[1] + hi[1]) / 2]; shift[0] = -c[0]; shift[1] = -c[1]; if (big) log('large', size[0].toFixed(0), size[1].toFixed(0)); }
    if (lo[2] < -8.5 || hi[2] > 45 || START.at[2] < -8 || START.at[2] > 36) shift[2] = -START.at[2]; const move = p => p.map((x, k) => x + shift[k]); if (shift.some(x => x)) log('moved', ...shift.map(x => x.toFixed(1)));

    step('mesh', 0); let { T, S, doors } = meshes(g, sc, mats, shift, log); if (!T.n) throw new Fault('empty'); if (T.n > 3e6) log('heavy', T.n);
    const far = t => { const x = (S[t] + S[t + 3] + S[t + 6]) / 3, y = (S[t + 1] + S[t + 4] + S[t + 7]) / 3, z = (S[t + 2] + S[t + 5] + S[t + 8]) / 3; return x < -62 || x > 62 || y < -62 || y > 67 || z < -14.9 || z > 45; };
    // un triangle immense est garde des qu'il touche le terrain
    const touch = t => { for (const [k, a, b] of [[0, -62, 62], [1, -62, 67], [2, -14.9, 45]]) if (Math.max(S[t + k], S[t + k + 3], S[t + k + 6]) < a || Math.min(S[t + k], S[t + k + 3], S[t + k + 6]) > b) return false; return true; };
    { const k = []; for (let t = 0; t < S.length; t += 9) if (!far(t) || touch(t)) k.push(t); if (k.length * 9 < S.length) { const s = new Float32Array(k.length * 9); k.forEach((t, i) => s.set(S.subarray(t, t + 9), i * 9)); S = s; } } if (!S.length) throw new Fault('noFloor');
    const wantTwo = []; for (let t = 0; t < T.n; t++) if (mats[T.m[t]].two && mats[T.m[t]].surface !== 'C') wantTwo.push(t);
    const back = tris => { const n = tris.n; for (let t = 0; t < n; t++) { const m = mats[tris.m[t]]; if (!m.two || m.surface === 'C') continue; const o = t * 24, p = [...tris.v.subarray(o, o + 8), ...tris.v.subarray(o + 16, o + 24), ...tris.v.subarray(o + 8, o + 16)]; for (let k = 0; k < 24; k += 8) p[k + 3] *= -1, p[k + 4] *= -1, p[k + 5] *= -1; tris.add(p, tris.m[t]); } };
    if (T.n + wantTwo.length <= 700000) back(T); else log('oneSided'); for (const d of doors.values()) back(d);

    // machines : tournees vers l'espace libre si besoin
    step('walk', 0); const ground = walkable(S), nearest = (n, p, test, reach, high) => { let b = -1, bd = reach; for (let k = 0; k < n.N; k++) { if (!test(k)) continue; const dz = Math.abs(n.z[k] - p[2]); if (dz > high) continue; const [x, y] = posOf(n, k), d = Math.hypot(x - p[0], y - p[1]) + dz * .6; if (d < bd) bd = d, b = k; } return b; };
    const free = k => ground.d[k] >= NEAR, plan = wanted.map(({ name, m }, i) => {
      const p = move(m.at), hy = MACHINES[i][2], base = Math.atan2(m.front[0], -m.front[1]); let best = null;
      for (let q = 0; q < 4; q++) { const a = base + q * Math.PI / 2, f = [p[0] + Math.sin(a) * (hy + .7), p[1] - Math.cos(a) * (hy + .7), p[2]], k = nearest(ground, f, free, 1.2, 1.5); if (k < 0) continue; const room = Math.min(ground.d[k], 6) - Math.hypot(posOf(ground, k)[0] - f[0], posOf(ground, k)[1] - f[1]) * 4; if (!q && room > 1) { best = [room, a, k, 0]; break; } if (!best || room > best[0] + .5) best = [room, a, k, q]; }
      if (!best) throw new Fault('blocked', name, ...m.at.map(x => x.toFixed(1))); if (best[3]) log('turned', name);
      return { name, at: [p[0], p[1], ground.z[best[2]]], a: best[1], hx: MACHINES[i][1], hy };
    });
    const extra = []; for (const m of plan) { const c = Math.cos(m.a), s = Math.sin(m.a); extra.push(...boxTris(corners([-m.hx, -m.hy, -.6], [m.hx, m.hy, 2.2]).map(([x, y, z]) => [m.at[0] + c * x - s * y, m.at[1] + s * x + c * y, m.at[2] + z]))); }
    const solid = new Float32Array(S.length + extra.length); solid.set(S); solid.set(extra, S.length); const n = walkable(solid), ok = new Uint8Array(n.N); for (let k = 0; k < n.N; k++) ok[k] = +(n.d[k] >= NEAR);
    const isle = flood(n, ok), sp = move(START.at), s0 = nearest(n, sp, k => ok[k], 2.5, 1.9); if (s0 < 0) throw new Fault('startFloor', ...START.at.map(x => x.toFixed(1))); const I = isle.r[s0]; if (isle.size[I] < 150) throw new Fault('startSmall', (isle.size[I] / 16).toFixed(0));
    const on = new Uint8Array(n.N); for (let k = 0; k < n.N; k++) on[k] = +(isle.r[k] === I); const P = on.slice(); for (let r = 0; r < 3; r++) { const add = []; for (let k = 0; k < n.N; k++) if (P[k]) for (let e = 0; e < 8; e++) { const m = n.L[k * 8 + e]; if (m >= 0 && !P[m] && isle.r[m] < 0) add.push(m); } for (const m of add) P[m] = 1; }
    for (const m of plan) { const f = [m.at[0] + Math.sin(m.a) * (m.hy + .7), m.at[1] - Math.cos(m.a) * (m.hy + .7), m.at[2]]; if (nearest(n, f, k => on[k], 1.2, 1) < 0) throw new Fault('unreachable', m.name); }

    // portes
    step('rooms', 0); const leaves = [], gates = new Map();
    for (const [d, tris] of doors) { if (!tris.n) continue; const x = /^DOOR[ _-]*(\d+)(?:[ _-]+(\d+))?/i.exec(d.name), num = +x[1]; const price = x[2] === undefined ? null : +x[2]; if (!gates.has(num)) gates.set(num, { num, price: null, leaves: [] }); const G = gates.get(num); if (price !== null && G.price === null) G.price = price; const l = { name: d.name, h: move(place(d.m)), tris, gate: G }; G.leaves.push(l); leaves.push(l); }
    if (gates.size > MOST_GATES) throw new Fault('gates', gates.size); if (leaves.length > MOST_LEAVES) throw new Fault('leaves', leaves.length);
    const G = [...gates.values()].sort((a, b) => a.num - b.num); G.forEach((x, i) => { x.id = i; if (x.price === null) { x.price = 750; log('price', x.num); } x.price = Math.min(x.price, 9999999); });
    const door = new Int32Array(n.N).fill(-1);
    for (const x of G) { const mids = []; for (const l of x.leaves) { l.lo = [1e9, 1e9, 1e9]; l.hi = [-1e9, -1e9, -1e9]; for (let i = 0; i < l.tris.n * 24; i += 8) for (let k = 0; k < 3; k++) l.lo[k] = Math.min(l.lo[k], l.tris.v[i + k]), l.hi[k] = Math.max(l.hi[k], l.tris.v[i + k]); mids.push([(l.lo[0] + l.hi[0]) / 2, (l.lo[1] + l.hi[1]) / 2]); }
      const cx = mids.reduce((a, m) => a + m[0], 0) / mids.length, cy = mids.reduce((a, m) => a + m[1], 0) / mids.length;
      for (const l of x.leaves) {
        const ax = l.hi[0] - l.lo[0] > l.hi[1] - l.lo[1] ? 0 : 1, w = l.hi[ax] - l.lo[ax], thick = l.hi[1 - ax] - l.lo[1 - ax]; if (thick > .7 && thick > w * .4) log('diagonal', l.name);
        const c = ax ? cy : cx, m = (l.lo[ax] + l.hi[ax]) / 2; if (Math.min(Math.abs(l.h[ax] - l.lo[ax]), Math.abs(l.h[ax] - l.hi[ax])) > w * .2) { l.h[ax] = x.leaves.length > 1 && Math.abs(m - c) > .05 ? m < c ? l.lo[ax] : l.hi[ax] : l.lo[ax]; log('hinge', l.name); } l.h[1 - ax] = Math.min(Math.max(l.h[1 - ax], l.lo[1 - ax]), l.hi[1 - ax]); if (l.h[2] < l.lo[2] - 1 || l.h[2] > l.hi[2]) l.h[2] = l.lo[2];
        const g2 = [.35, .35]; g2[1 - ax] = .2; for (let k = 0; k < n.N; k++) { const [a, b, z] = posOf(n, k); if (a > l.lo[0] - g2[0] && a < l.hi[0] + g2[0] && b > l.lo[1] - g2[1] && b < l.hi[1] + g2[1] && z > l.lo[2] - .8 && z < l.hi[2] - .8) door[k] = x.id; }
      } }
    const inRoom = new Uint8Array(n.N); for (let k = 0; k < n.N; k++) inRoom[k] = +(on[k] && door[k] < 0); const rooms = flood(n, inRoom), home = rooms.r[s0]; if (home < 0) throw new Fault('startDoor');
    for (const x of G) { const near = new Set(); for (let k = 0; k < n.N; k++) if (door[k] === x.id && on[k]) for (let e = 0; e < 8; e++) { const m = n.L[k * 8 + e]; if (m >= 0 && rooms.r[m] >= 0 && rooms.size[rooms.r[m]] > 20) near.add(rooms.r[m]); } x.rooms = [...near]; if (near.size < 2) log(near.size ? 'doorOpen' : 'doorShut', x.num); }

    // apparitions
    const exits = [], room = k => rooms.r[k], gap = k => { const [x, y, z] = posOf(n, k); let d = 1e9; for (const l of leaves) if (z > l.lo[2] - 1 && z < l.hi[2]) d = Math.min(d, Math.hypot(Math.max(l.lo[0] - x, 0, x - l.hi[0]), Math.max(l.lo[1] - y, 0, y - l.hi[1]))); return d; }, S0 = posOf(n, s0), away = k => { const p = posOf(n, k); return Math.hypot(p[0] - S0[0], p[1] - S0[1], (p[2] - S0[2]) * 2); };
    for (const m of mark(/^SPAWN/i)) { const k = nearest(n, move(m.at), k => on[k] && door[k] < 0 && n.d[k] >= 1.4, 1.6, 1.6); if (k < 0) log('spawnLost', m.name); else if (!exits.includes(k)) exits.push(k); } const own = exits.length;
    const cand = []; for (let k = 0; k < n.N; k++) if (on[k] && door[k] < 0 && n.d[k] >= 2 && gap(k) > 1.5 && (room(k) !== home || away(k) > 7)) cand.push(k); const byRoom = new Map(); for (const k of cand) (byRoom.get(room(k)) || byRoom.set(room(k), []).get(room(k))).push(k);
    for (const [r, c] of byRoom) { if (c.length < 60) continue; const L = exits.filter(k => room(k) === r); if (L.length >= 3) continue; const want = Math.max(3, Math.min(20, Math.floor(c.length / 450))), e = c.map(k => { const p = posOf(n, k); return Math.min(...(L.length ? L : [s0]).map(q => { const o = posOf(n, q); return Math.hypot(p[0] - o[0], p[1] - o[1], p[2] - o[2]); })); }); while (L.length < want) { let b = 0; for (let i = 1; i < c.length; i++) if (e[i] > e[b]) b = i; if (e[b] < 1) break; const p = posOf(n, c[b]); L.push(c[b]); exits.push(c[b]); for (let i = 0; i < c.length; i++) { const o = posOf(n, c[i]); e[i] = Math.min(e[i], Math.hypot(p[0] - o[0], p[1] - o[1], p[2] - o[2])); } } }
    if (exits.length > own) log('spawnAuto', exits.length - own, own); if (!exits.some(k => room(k) === home && away(k) > 6)) throw new Fault('homeSpawn'); if (!exits.length) throw new Fault('noSpawn');

    // armes murales
    const ray = rays(S), guns = []; for (const m of mark(/^GUN[ _-]*\d+/i)) {
      const kind = +/\d+/.exec(m.name)[0] - 1; if (kind < 0 || kind >= GUNS) { log('gunKind', m.name); continue; } const p = move(m.at); let f = nearest(n, [p[0], p[1], p[2] - 1.2], k => on[k], 1.6, 1.1); if (f < 0) f = nearest(n, p, k => on[k], 1.3, 1); if (f < 0) { log('gunLost', m.name); continue; } const z = n.z[f]; if (p[2] - z < .6) p[2] = z + 1.35; let best = null;
      for (let q = 0; q < 16; q++) { const a = q * Math.PI / 8, h = ray(p, [Math.cos(a), Math.sin(a), 0], 1.2); if (h && Math.abs(h[1][2]) < .5 && (!best || h[0] < best[0])) best = [h[0], h[1], a]; }
      let nx, ny; if (best) { const l = Math.hypot(best[1][0], best[1][1]); nx = best[1][0] / l; ny = best[1][1] / l; p[0] += Math.cos(best[2]) * best[0] + nx * .05; p[1] += Math.sin(best[2]) * best[0] + ny * .05; } else { const l = Math.hypot(...m.front) || 1; nx = m.front[0] / l; ny = m.front[1] / l; log('gunWall', m.name); }
      guns.push({ kind, p, z, nx, ny });
    }

    step('light', 0); const lights = lamps(sc, shift, n, on, ray, opt.light !== false, log); if (lights.list.length > lights.own) log('lampAuto', lights.list.length - lights.own, Math.round(lights.dark * 100));
    step('walls', 0); const veil = veils(n, P, solid); if (veil.length > 1) log('veil', Math.round(veil.length));

    // images, puis morceaux
    const used = new Set(); for (let t = 0; t < T.n; t++) used.add(T.m[t]); for (const d of doors.values()) for (let t = 0; t < d.n; t++) used.add(d.m[t]); const plainMats = [...used].filter(q => q < mats.length - 1 && mats[q].color === null && mats[q].factor.slice(0, 3).every(x => Math.abs(x - .8) < .01)); if (plainMats.length) log('grey', plainMats.slice(0, 6).map(q => mats[q].name).join(', '), plainMats.length);
    const out = await paint(mats, [...used].sort((a, b) => a - b), image, opt.size || 512, x => step('image', x)), mb = m => { const o = out[m]; return (o.color.pixels.length + (o.normal ? o.normal.pixels.length : 0) + o.spec.pixels.length) / 1048576; };
    const parts = pieces(T, mats, mb); if (parts.length > MOST_PIECES) throw new Fault('pieces', parts.length);
    const info = parts.map(list => { const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; for (const t of list) for (let c = 0; c < 24; c += 8) for (let k = 0; k < 3; k++) { const x = T.v[t * 24 + c + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; } return { list, lo, hi, coll: [], veil: [], org: lo.map((x, k) => Math.round((x + hi[k]) * 50) / 100) }; });
    const share = (tris, key) => { for (let t = 0; t < tris.length; t += 9) { const c = [0, 1, 2].map(k => (tris[t + k] + tris[t + k + 3] + tris[t + k + 6]) / 3); let b = null, bd = 1e18; for (const p of info) { let d = 0, e = 0; for (let k = 0; k < 3; k++) { const x = Math.max(p.lo[k] - c[k], 0, c[k] - p.hi[k]); d += x * x; e += (c[k] - p.org[k]) ** 2; } const s = Math.sqrt(d) + Math.sqrt(e) * .01; if (s < bd) bd = s, b = p; } b[key].push(t); } }; share(S, 'coll'); share(veil.tris, 'veil');
    const pick = (tris, list, o) => { const r = new Float32Array(list.length * 9); list.forEach((t, i) => { for (let k = 0; k < 9; k++) r[i * 9 + k] = tris[t + k] - o[k % 3]; }); return r; }, stem = opt.stem, dat = [], total = info.length + leaves.length; let made = 0, bytes = 0;
    for (const p of info) {
      const geo = groups(T, p.list, p.org); let coll = pick(S, p.coll, p.org); const ve = pick(veil.tris, p.veil, p.org); if (!coll.length) coll = Float32Array.from(boxTris(corners([0, 0, p.lo[2] - p.org[2] - 1.2], [.2, .2, p.lo[2] - p.org[2] - 1])));  // le jeu veut toujours une collision
      const l = [...p.lo], h = [...p.hi].map((x, k) => x - p.org[k]); for (let k = 0; k < 3; k++) l[k] -= p.org[k]; for (const a of [coll, ve]) for (let i = 0; i < a.length; i++) { const k = i % 3; if (a[i] < l[k]) l[k] = a[i]; if (a[i] > h[k]) h[k] = a[i]; } dat.push([...p.org, ...l, ...h]);
      const f = ZDR.build(`${stem}_${String(made).padStart(2, '0')}`, geo, out, coll, ve, null); bytes += f.length; await emit(`${stem}_${String(made).padStart(2, '0')}.zdr`, f); step('build', ++made / total);
    }
    let id = 0; for (const l of leaves) { l.id = id++; const lo = l.lo.map((x, k) => x - l.h[k]), hi = l.hi.map((x, k) => x - l.h[k]); for (let k = 0; k < 2; k++) if (hi[k] - lo[k] < .06) { const m = (lo[k] + hi[k]) / 2; lo[k] = m - .03; hi[k] = m + .03; } l.b = [lo, hi]; const nm = `${stem}_porte${String(l.id).padStart(2, '0')}`, f = ZDR.build(nm, groups(l.tris, Int32Array.from({ length: l.tris.n }, (_, i) => i), l.h), out, new Float32Array(0), new Float32Array(0), [lo, hi]); bytes += f.length; await emit(nm + '.zdr', f); step('build', ++made / total); }

    // le .dat : ce que lit Plan::load
    const keep = new Int32Array(n.N).fill(-1); let nn = 0; for (let k = 0; k < n.N; k++) if (P[k]) keep[k] = nn++;
    const glow = lights.list.some(l => l.glow && (l.glow[0] || l.glow[1] !== 100)), len = 4 + 32 + 16 + info.length * 36 + leaves.length * 44 + lights.list.length * 28 + exits.length * 4 + 6 * 24 + nn * 52 + G.length * 4 + guns.length * 28 + (glow ? 4 + 2 * lights.list.length : 0), d = new DataView(new ArrayBuffer(len)); let o = 4; const i32 = x => { d.setInt32(o, x, true); o += 4; }, f32 = x => { d.setFloat32(o, x, true); o += 4; }, i16 = x => { d.setInt16(o, x, true); o += 2; };
    [85, 75, 78, 50].forEach((x, i) => d.setUint8(i, x)); [info.length, leaves.length, lights.list.length, exits.length, 6, nn, G.length, guns.length].forEach(i32); [...S0, 0].forEach(f32); dat.forEach(r => r.forEach(f32));
    for (const l of leaves) { i32(l.id); i32(l.gate.id); [...l.h, ...l.b[0], ...l.b[1]].forEach(f32); } lights.list.forEach(l => l.forEach(f32)); exits.forEach(k => i32(keep[k])); for (const m of plan) { let a = m.a * 180 / Math.PI % 360; if (a < 0) a += 360; [...m.at, a, m.hx, m.hy].forEach(f32); }
    for (let k = 0; k < n.N; k++) if (P[k]) { i16(n.i[k]); i16(n.j[k]); f32(n.z[k]); i32(on[k]); f32(n.d[k]); for (let e = 0; e < 8; e++) { const m = n.L[k * 8 + e]; i32(m >= 0 ? keep[m] : -1); } i16(rooms.r[k]); i16(door[k]); }
    G.forEach(x => i32(x.price)); for (const x of guns) { i32(x.kind); [...x.p, x.z, x.nx, x.ny].forEach(f32); } if (glow) { [71, 76, 79, 87].forEach(x => d.setUint8(o++, x)); for (const l of lights.list) for (const x of l.glow || [0, 100]) d.setUint8(o++, x); } if (o !== len) throw new Error('dat ' + o + ' ' + len); await emit(stem + '.dat', new Uint8Array(d.buffer)); bytes += len;
    const small = rooms.size.map((s, i) => [s, i]).filter(x => x[0] > 60);
    return { bytes, triangles: T.n, pieces: info.length, leaves: leaves.length, gates: G.length, rooms: small.length, exits: exits.length, lamps: lights.list.length, guns: guns.length, area: Math.round(isle.size[I] / 16), nodes: nn,
      view: { i: n.i, j: n.j, z: n.z, room: rooms.r, door, on, start: S0, exits: exits.map(k => posOf(n, k)), machines: plan.map(m => ({ name: m.name, at: m.at, a: m.a, hx: m.hx, hy: m.hy })), guns, doors: G.map(x => ({ num: x.num, price: x.price, at: x.leaves.map(l => [l.lo, l.hi]) })) } };
  }
  return { convert, parse, walkable, Fault, GUNS };
})();
if (typeof module !== 'undefined') { global.ZDR = require('./zdr.js'); module.exports = CARTE; }
