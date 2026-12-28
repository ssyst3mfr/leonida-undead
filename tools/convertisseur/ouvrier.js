// Dans un Worker : la page reste fluide pendant le calcul. Rien ne sort de l'ordinateur.
const say = (t, ...a) => postMessage([t, ...a]);
class Zip {  // archive .zip ecrite au fur et a mesure
  constructor() { this.parts = []; this.dir = []; this.at = 0; }
  async add(name, data) {
    const n = new TextEncoder().encode(name), crc = EXEMPLE.crc(data); let body = data, how = 0; if (typeof CompressionStream !== 'undefined') try { const z = await EXEMPLE.squeeze(data, 'deflate-raw'); if (z.length < data.length) body = z, how = 8; } catch { /* vieux navigateur : sans compression */ }
    const h = new Uint8Array(30 + n.length), c = new Uint8Array(46 + n.length), a = new DataView(h.buffer), b = new DataView(c.buffer), both = (v, o) => { v.setUint16(o, 20, true); v.setUint16(o + 2, 0x800, true); v.setUint16(o + 4, how, true); v.setUint16(o + 6, 0, true); v.setUint16(o + 8, 0x21, true); v.setUint32(o + 10, crc, true); v.setUint32(o + 14, body.length, true); v.setUint32(o + 18, data.length, true); v.setUint16(o + 22, n.length, true); };
    a.setUint32(0, 0x04034B50, true); both(a, 4); h.set(n, 30); b.setUint32(0, 0x02014B50, true); b.setUint16(4, 20, true); both(b, 6); b.setUint32(42, this.at, true); c.set(n, 46);
    this.dir.push(c); this.parts.push(h, new Blob([body])); this.at += h.length + body.length; if (this.at > 0xF0000000) throw new CARTE.Fault('huge');
  }
  end() { const e = new Uint8Array(22), v = new DataView(e.buffer), s = this.dir.reduce((a, b) => a + b.length, 0); v.setUint32(0, 0x06054B50, true); v.setUint16(8, this.dir.length, true); v.setUint16(10, this.dir.length, true); v.setUint32(12, s, true); v.setUint32(16, this.at, true); return new Blob([...this.parts, ...this.dir, e], { type: 'application/zip' }); }
}
onmessage = async ({ data: [what, ...arg] }) => {
  try {
    if (what === 'sample') { const g = await EXEMPLE.make(); say('sample', g.buffer); return; }
    const [buf, opt] = arg, g = CARTE.parse(buf), zip = new Zip(), pics = new Map(), J = g.json;
    const image = async (i, most) => {
      const key = i + ' ' + most; if (pics.has(key)) return pics.get(key); let r = null;
      try {
        const im = J.images[i], v = J.bufferViews[im.bufferView], bmp = await createImageBitmap(new Blob([g.bin.slice(v.byteOffset || 0, (v.byteOffset || 0) + v.byteLength)], { type: im.mimeType }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' });
        let w = 1 << Math.round(Math.log2(bmp.width)), h = 1 << Math.round(Math.log2(bmp.height)); const f = Math.max(w, h) / most; if (f > 1) w /= f, h /= f; w = Math.max(4, w); h = Math.max(4, h);
        const c = new OffscreenCanvas(w, h).getContext('2d', { willReadFrequently: true }); c.imageSmoothingQuality = 'high'; c.drawImage(bmp, 0, 0, w, h); bmp.close(); r = { w, h, px: new Uint8Array(c.getImageData(0, 0, w, h).data.buffer) };
      } catch { say('log', 'image', (J.images[i] || {}).name || i); }
      pics.set(key, r); return r;
    };
    const r = await CARTE.convert(buf, opt, image, (...a) => say('log', ...a), (s, x) => say('step', s, x), (n, d) => zip.add(opt.folder + '/' + n, d));
    say('done', zip.end(), r);
  } catch (e) { say('fault', e instanceof CARTE.Fault ? e.code : 'crash', ...(e instanceof CARTE.Fault ? e.args : [e && e.message || String(e)])); }
};
