// Petite map d'exemple, faite ici de A a Z : un .glb a ouvrir dans Blender (File > Import > glTF) ou a convertir tel quel. GPL-3.0.
const EXEMPLE = (() => {
  const crcT = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ n >>> 1 : n >>> 1; return n >>> 0; });
  const crc = b => { let c = ~0; for (let i = 0; i < b.length; i++) c = crcT[(c ^ b[i]) & 255] ^ c >>> 8; return ~c >>> 0; };
  const squeeze = async (b, f) => new Uint8Array(await new Response(new Blob([b]).stream().pipeThrough(new CompressionStream(f))).arrayBuffer());
  async function png(s, px) {  // px : RGB
    const raw = new Uint8Array(s * (s * 3 + 1)); for (let y = 0; y < s; y++) raw.set(px.subarray(y * s * 3, (y + 1) * s * 3), y * (s * 3 + 1) + 1);
    const ch = (t, d) => { const b = new Uint8Array(12 + d.length), v = new DataView(b.buffer); v.setUint32(0, d.length); for (let i = 0; i < 4; i++) b[4 + i] = t.charCodeAt(i); b.set(d, 8); v.setUint32(8 + d.length, crc(b.subarray(4, 8 + d.length))); return b; };
    const h = new Uint8Array(13), v = new DataView(h.buffer); v.setUint32(0, s); v.setUint32(4, s); h[8] = 8; h[9] = 2;
    const all = [new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]), ch('IHDR', h), ch('IDAT', await squeeze(raw, 'deflate')), ch('IEND', new Uint8Array(0))], out = new Uint8Array(all.reduce((a, b) => a + b.length, 0)); let o = 0; for (const b of all) out.set(b, o), o += b.length; return out;
  }
  function paint(kind) {
    const s = 256, p = new Uint8Array(s * s * 3); let seed = 7; const r = () => (seed = Math.imul(seed, 1103515245) + 12345 & 0x7FFFFFFF) / 0x7FFFFFFF, soft = Array.from({ length: 256 }, r), n = (x, y) => { const g = 16, a = Math.floor(x / g), b = Math.floor(y / g), u = x / g - a, v = y / g - b, q = (i, j) => soft[(i & 15) * 16 + (j & 15)]; return (q(a, b) * (1 - u) + q(a + 1, b) * u) * (1 - v) + (q(a, b + 1) * (1 - u) + q(a + 1, b + 1) * u) * v; };
    for (let y = 0; y < s; y++) for (let x = 0; x < s; x++) {
      let c, k = .75 + .35 * n(x, y) + .12 * (r() - .5);
      if (kind === 'brick') { const row = y >> 5, bx = x + (row & 1) * 32 & 63, m = (y & 31) < 3 || bx < 3; c = m ? [120, 114, 106] : [138, 62 + (row * 7 + (x + (row & 1) * 32 >> 6) * 13) % 18, 46]; }
      else if (kind === 'floor') { c = (x & 127) < 2 || (y & 127) < 2 ? [58, 58, 60] : [112, 112, 114]; }
      else if (kind === 'wood') { const w = x & 63; c = w < 2 ? [46, 30, 18] : [126, 84, 48]; k *= .9 + .12 * Math.sin((x + 6 * n(y, x)) * .9); }
      else if (kind === 'metal') { c = (x & 63) < 3 || (y & 63) < 3 ? [66, 72, 78] : [116, 126, 134]; }
      else c = [176, 170, 158];
      for (let i = 0; i < 3; i++) p[(y * s + x) * 3 + i] = Math.max(0, Math.min(255, c[i] * k));
    }
    return png(s, p);
  }
  async function make() {
    const mats = ['brick', 'floor', 'wood', 'metal', 'plaster'], meshes = [], nodes = [], bufs = [], views = [], acc = []; let size = 0;
    const view = b => { const pad = (4 - b.byteLength % 4) % 4; views.push({ buffer: 0, byteOffset: size, byteLength: b.byteLength }); bufs.push(new Uint8Array(b.buffer || b, b.byteOffset || 0, b.byteLength), new Uint8Array(pad)); size += b.byteLength + pad; return views.length - 1; };
    const gl = ([x, y, z]) => [x, z, -y];
    function boxes(name, list, mat, at = [0, 0, 0], tile = 2) {  // list : [bas, haut] dans le repere de l'objet
      const P = [], N = [], U = [], I = [];
      for (const [a, b] of list) for (let ax = 0; ax < 3; ax++) for (const s of [0, 1]) { const u = (ax + 1) % 3, v = (ax + 2) % 3, n = [0, 0, 0], q = P.length / 3; n[ax] = s ? 1 : -1; for (const [i, j] of [[0, 0], [1, 0], [1, 1], [0, 1]]) { const p = [0, 0, 0]; p[ax] = s ? b[ax] : a[ax]; p[u] = i ? b[u] : a[u]; p[v] = j ? b[v] : a[v]; P.push(...gl(p)); N.push(...gl(n)); const w = [p[0] + at[0], p[1] + at[1], p[2] + at[2]]; U.push(...(ax === 2 ? [w[0], -w[1]] : [ax ? w[0] : w[1], -w[2]]).map(k => k / tile)); } I.push(...(s ? [0, 1, 2, 0, 2, 3] : [0, 2, 1, 0, 3, 2]).map(k => q + k)); }
      const p = new Float32Array(P), lo = [0, 1, 2].map(k => Math.min(...P.filter((_, i) => i % 3 === k))), hi = [0, 1, 2].map(k => Math.max(...P.filter((_, i) => i % 3 === k))), A = (d, t, c, n, x) => { acc.push({ bufferView: view(d), componentType: c, count: n, type: t, ...x }); return acc.length - 1; };
      meshes.push({ name, primitives: [{ material: mats.indexOf(mat), attributes: { POSITION: A(p, 'VEC3', 5126, P.length / 3, { min: lo, max: hi }), NORMAL: A(new Float32Array(N), 'VEC3', 5126, N.length / 3), TEXCOORD_0: A(new Float32Array(U), 'VEC2', 5126, U.length / 2) }, indices: A(new Uint16Array(I), 'SCALAR', 5123, I.length) }] });
      nodes.push({ name, mesh: meshes.length - 1, translation: gl(at) });
    }
    const T = .2, holes = (lo, hi, z0, z1, open) => { const r = []; let at = lo; for (const [c, w, h] of [...open].sort((a, b) => a[0] - b[0])) { if (c - w / 2 > at) r.push([at, c - w / 2, z0, z1]); r.push([c - w / 2, c + w / 2, z0 + h, z1]); at = c + w / 2; } if (at < hi) r.push([at, hi, z0, z1]); return r; };
    const wx = (y, x0, x1, z1, open = []) => holes(x0, x1, 0, z1, open).map(([a, b, c, d]) => [[a, y - T / 2, c], [b, y + T / 2, d]]), wy = (x, y0, y1, z1, open = []) => holes(y0, y1, 0, z1, open).map(([a, b, c, d]) => [[x - T / 2, a, c], [x + T / 2, b, d]]);
    // salle A (depart) x 0..12 y 0..10 ; B x 12..28 y 0..24, haute, avec un etage ; C x 0..12 y 10..24
    boxes('Floor', [[[0, 0, -.2], [28, 24, 0]]], 'floor'); boxes('Ceiling_low', [[[0, 0, 3.6], [12, 24, 3.8]]], 'plaster'); boxes('Ceiling_high', [[[12, 0, 7], [28, 24, 7.2]]], 'plaster');
    boxes('Walls', [...wx(0, 0, 28, 7), ...wx(24, 0, 28, 7), ...wy(0, 0, 24, 7), ...wy(28, 0, 24, 7), ...wx(10, 0, 12, 3.6, [[6, 1.6, 2.3]]), ...wy(12, 0, 24, 7, [[5, 1.6, 2.3], [17, 2.4, 2.3]])], 'brick');
    boxes('Upper_floor', [[[20, 14, 3], [28, 24, 3.2]]], 'wood'); boxes('Stairs', Array.from({ length: 16 }, (_, i) => [[24.6, 8 + i * .375, 0], [26.6, 8.375 + i * .375, (i + 1) * .2]]), 'metal'); boxes('Railing', [[[20, 14, 3.2], [24.5, 14.1, 4.3]], [[26.7, 14, 3.2], [28, 14.1, 4.3]], [[20, 14, 3.2], [20.1, 24, 4.3]]], 'metal');
    boxes('Crates', [[[-.6, -.6, 0], [.6, .6, 1.2]], [[.7, -.5, 0], [1.7, .5, 1]], [[-.4, -.4, 1.2], [.5, .5, 2]]], 'wood', [17, 9, 0], 1); boxes('Workbench', [[[0, 0, .8], [2.4, .8, .9]], [[.1, .1, 0], [.2, .7, .8]], [[2.2, .1, 0], [2.3, .7, .8]]], 'wood', [.3, 21, 0], 1); boxes('Pillar', [[[-.3, -.3, 0], [.3, .3, 3.6]]], 'plaster', [6, 17, 0]);
    boxes('DOOR_01_750', [[[0, -.05, 0], [1.6, .05, 2.3]]], 'wood', [5.2, 10, 0], 1); boxes('DOOR_02_1000', [[[-.05, 0, 0], [.05, 1.6, 2.3]]], 'metal', [12, 4.2, 0], 1); boxes('DOOR_03_1250_A', [[[-.05, 0, 0], [.05, 1.2, 2.3]]], 'metal', [12, 15.8, 0], 1); boxes('DOOR_03_1250_B', [[[-.05, -1.2, 0], [.05, 0, 2.3]]], 'metal', [12, 18.2, 0], 1);
    const empty = (name, at, deg = 0) => { const a = deg * Math.PI / 360; nodes.push({ name, translation: gl(at), rotation: [0, Math.sin(a), 0, Math.cos(a)] }); };
    empty('START', [3, 3, 0]); empty('BOX', [24, 23.3, 3.2]); empty('UPGRADE', [20, .8, 0], 180); empty('PERK_1', [.6, 7, 0], 90); empty('PERK_2', [6, 23.3, 0]); empty('PERK_3', [27.4, 4, 0], 270); empty('PERK_4', [9, .6, 0], 180);
    empty('GUN_02', [6, .15, 1.4], 180); empty('GUN_04', [27.8, 11, 1.4], 270); empty('GUN_10', [.15, 14, 1.4], 90);
    [[11, 9, 0], [10, 1.2, 0], [1.2, 9, 0], [2, 12, 0], [10.5, 22.5, 0], [2, 19, 0], [14, 2, 0], [26, 2, 0], [14, 22, 0], [26.5, 22, 3.2], [21.5, 15.5, 3.2]].forEach((p, i) => empty('SPAWN_' + String(i + 1).padStart(2, '0'), p));
    const lights = [[6, 5, 3.2, 1, .82, .6], [6, 14, 3.2, 1, .82, .6], [6, 21, 3.2, .7, .85, 1], [20, 5, 5.5, 1, .78, .55], [17, 15, 5.5, .7, .85, 1], [24, 19, 5.8, 1, .78, .55]].map(([x, y, z, r, g, b], i) => { nodes.push({ name: 'Light_' + (i + 1), translation: gl([x, y, z]), extensions: { KHR_lights_punctual: { light: i } } }); return { type: 'point', color: [r, g, b], intensity: 5435, name: 'Light_' + (i + 1) }; });
    const images = []; for (const m of mats) images.push({ name: m, mimeType: 'image/png', bufferView: view(await paint(m)) });
    const json = { asset: { version: '2.0', generator: 'Leonida Undead map maker' }, extensionsUsed: ['KHR_lights_punctual'], extensions: { KHR_lights_punctual: { lights } }, scene: 0, scenes: [{ nodes: nodes.map((_, i) => i) }], nodes, meshes, accessors: acc, bufferViews: views, buffers: [{ byteLength: size }], images, samplers: [{}], textures: images.map((_, i) => ({ source: i, sampler: 0 })), materials: mats.map((name, i) => ({ name, pbrMetallicRoughness: { baseColorTexture: { index: i }, metallicFactor: name === 'metal' ? .6 : 0, roughnessFactor: name === 'metal' ? .45 : .8 } })) };
    let j = new TextEncoder().encode(JSON.stringify(json)); { const p = new Uint8Array(Math.ceil(j.length / 4) * 4).fill(32); p.set(j); j = p; }
    const out = new Uint8Array(28 + j.length + size), v = new DataView(out.buffer); v.setUint32(0, 0x46546C67, true); v.setUint32(4, 2, true); v.setUint32(8, out.length, true); v.setUint32(12, j.length, true); v.setUint32(16, 0x4E4F534A, true); out.set(j, 20); v.setUint32(20 + j.length, size, true); v.setUint32(24 + j.length, 0x004E4942, true); let o = 28 + j.length; for (const b of bufs) out.set(b, o), o += b.length; return out;
  }
  return { make, crc, squeeze };
})();
if (typeof module !== 'undefined') module.exports = EXEMPLE;
