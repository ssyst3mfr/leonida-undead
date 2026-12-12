'use strict';
// Rendu hors ligne de la boite mystere (raymarching de champs de distance, Node + worker_threads).
// Pour chaque image : deux calques PNG.
//   base_XX.png  : la scene eclairee par la lune et l'ambiance (opaque)
//   light_XX.png : la seule lumiere qui sort de la boite (surfaces + brume volumetrique), en blanc, a ajouter
//                  par-dessus en mode additif avec la teinte et l'intensite voulues (scintillement, couleur de rarete).
// Usage :
//   node render.js <dossier> [--w 1280] [--h 720] [--test angle,temps]
//   node render.js <dossier> --weapons [--only pistolet,pm] [--models <dossier des <nom>.obj>]
const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');
const fs = require('fs'), path = require('path'), zlib = require('zlib'), os = require('os');

// ---------------------------------------------------------------- scene
const BX = 0.6, BY = 0.25, BZ = 0.275, WALL = 0.035;        // caisse : demi-dimensions, epaisseur des parois
const LO = 0.012, LT = 0.065, LX = BX + LO, LZ = BZ + LO, LLEN = 2 * LZ;  // couvercle
const HY = 2 * BY, HZ = -LZ;                                  // charniere (bord arriere du dessus)
const LPX = 0, LPY = 0.1, LPZ = 0;                            // lumiere interieure
const CAM = [1.25, 1.12, 2.75], TGT = [0, 0.74, 0], FOV = 37;
const GR = { x0: -1.35, x1: 1.35, y0: 0.05, y1: 2.95, z0: -1.05, z1: 1.45, n: 112 };
const MOON = norm3(-0.6, 0.72, 0.42), MOONC = [0.2, 0.225, 0.27];
const RIM = norm3(0.55, 0.5, -0.67), RIMC = [0.12, 0.15, 0.21];
const AMB = [0.005, 0.006, 0.0085];

let lc = 1, ls = 0, TT = 0, LOOP = -1, OPEN = 0;  // couvercle (cos, sin), temps de la brume, phase de boucle, ouverture 0..1

function norm3(x, y, z) { const l = Math.hypot(x, y, z); return [x / l, y / l, z / l]; }
const sq = x => x * x;
const smooth = (a, b, x) => { let t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); };

function hash(i, j, k) {
  let h = Math.imul(i, 374761393) ^ Math.imul(j, 668265263) ^ Math.imul(k, 1440662683);
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  h ^= h >>> 16;
  return (h >>> 0) / 4294967296;
}
function noise(x, y, z) {
  const xi = Math.floor(x), yi = Math.floor(y), zi = Math.floor(z);
  const xf = x - xi, yf = y - yi, zf = z - zi;
  const u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf), w = zf * zf * (3 - 2 * zf);
  const a = hash(xi, yi, zi), b = hash(xi + 1, yi, zi), c = hash(xi, yi + 1, zi), d = hash(xi + 1, yi + 1, zi);
  const e = hash(xi, yi, zi + 1), f = hash(xi + 1, yi, zi + 1), g = hash(xi, yi + 1, zi + 1), h = hash(xi + 1, yi + 1, zi + 1);
  const x1 = a + (b - a) * u, x2 = c + (d - c) * u, x3 = e + (f - e) * u, x4 = g + (h - g) * u;
  const y1 = x1 + (x2 - x1) * v, y2 = x3 + (x4 - x3) * v;
  return y1 + (y2 - y1) * w;
}
function fbm(x, y, z, oct) {
  let s = 0, a = 0.5, n = 0;
  for (let i = 0; i < oct; i++) { s += a * noise(x, y, z); n += a; x = x * 2.03 + 17.1; y = y * 2.03 + 5.3; z = z * 2.03 + 11.7; a *= 0.5; }
  return s / n;
}
function box(x, y, z, bx, by, bz) {
  const qx = Math.abs(x) - bx, qy = Math.abs(y) - by, qz = Math.abs(z) - bz;
  const ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, oz = qz > 0 ? qz : 0;
  const m = qx > qy ? (qx > qz ? qx : qz) : (qy > qz ? qy : qz);
  return Math.sqrt(ox * ox + oy * oy + oz * oz) + (m < 0 ? m : 0);
}
function seg(px, py, ax, ay, bx, by) {
  const dx = bx - ax, dy = by - ay;
  let h = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
  h = h < 0 ? 0 : h > 1 ? 1 : h;
  return Math.hypot(px - ax - dx * h, py - ay - dy * h);
}


// ---------------------------------------------------------------- armes (silhouettes, flottent au-dessus de la boite)
let WEAPON = -1, WD = 0, WM = 0;
const WC = [0, 1.0, 0.02], WPSI = 0.09, WR = 0.66, wcos = Math.cos(WPSI), wsin = Math.sin(WPSI);
const MET = 6, POLY = 7, WOOD = 8, OLIVE = 9;
function U(d, m) { if (d < WD) { WD = d; WM = m; } }
function cylX(x, y, z, x0, x1, cy, r) {
  const dx = Math.abs(x - (x0 + x1) / 2) - (x1 - x0) / 2, dr = Math.hypot(y - cy, z) - r;
  return Math.min(Math.max(dx, dr), 0) + Math.hypot(Math.max(dx, 0), Math.max(dr, 0));
}
function rbox(x, y, z, cx, cy, a, bx, by, bz) {
  const dx = x - cx, dy = y - cy, c = Math.cos(a), s = Math.sin(a);
  return box(c * dx + s * dy, -s * dx + c * dy, z, bx, by, bz);
}
function ell(x, y, z, rx, ry, rz) {
  const k0 = Math.hypot(x / rx, y / ry, z / rz), k1 = Math.hypot(x / (rx * rx), y / (ry * ry), z / (rz * rz));
  return k0 * (k0 - 1) / k1;
}
function guard(x, y, z, cx, cy, r) { return Math.max(Math.abs(Math.hypot(x - cx, y - cy) - r) - 0.0028, Math.abs(z) - 0.0045, y - cy + 0.004); }
const WLIST = [
  { name: 'pistolet', s: 2.2, f(x, y, z) {
    U(box(x - 0.01, y - 0.03, z, 0.096, 0.015, 0.011) - 0.002, MET);
    U(box(x - 0.09, y - 0.047, z, 0.004, 0.004, 0.003), MET);
    U(box(x, y - 0.006, z, 0.083, 0.01, 0.0105), POLY);
    U(rbox(x, y, z, -0.062, -0.045, -0.25, 0.017, 0.05, 0.0115) - 0.002, POLY);
    U(guard(x, y, z, -0.02, -0.012, 0.019), POLY);
    U(box(x + 0.018, y + 0.017, z, 0.003, 0.01, 0.003), MET);
  } },
  { name: 'revolver', s: 1.8, f(x, y, z) {
    U(cylX(x, y, z, 0.03, 0.17, 0.028, 0.011), MET);
    U(box(x - 0.1, y - 0.042, z, 0.07, 0.005, 0.005), MET);
    U(box(x, y - 0.02, z, 0.045, 0.03, 0.012) - 0.003, MET);
    U(cylX(x, y, z, -0.025, 0.028, 0.022, 0.024) - 0.001, MET);
    U(rbox(x, y, z, -0.048, 0.05, -0.6, 0.006, 0.012, 0.005), MET);
    U(rbox(x, y, z, -0.07, -0.045, -0.45, 0.017, 0.05, 0.014) - 0.004, WOOD);
    U(guard(x, y, z, -0.012, -0.012, 0.018), MET);
  } },
  { name: 'pm', s: 1.05, f(x, y, z) {
    U(box(x, y, z, 0.15, 0.03, 0.019) - 0.003, MET);
    U(cylX(x, y, z, 0.15, 0.27, 0.008, 0.009), MET);
    U(cylX(x, y, z, 0.15, 0.21, 0.008, 0.016), POLY);
    U(rbox(x, y, z, 0.05, -0.1, 0.12, 0.017, 0.075, 0.011), POLY);
    U(rbox(x, y, z, -0.06, -0.07, -0.25, 0.016, 0.045, 0.013) - 0.002, POLY);
    U(box(x + 0.24, y + 0.004, z, 0.1, 0.006, 0.007), MET);
    U(box(x + 0.24, y + 0.034, z, 0.1, 0.006, 0.007), MET);
    U(box(x + 0.335, y + 0.012, z, 0.008, 0.045, 0.014) - 0.002, POLY);
    U(box(x - 0.08, y - 0.042, z, 0.012, 0.012, 0.004), MET);
    U(box(x + 0.12, y - 0.04, z, 0.008, 0.01, 0.004), MET);
    U(guard(x, y, z, -0.025, -0.03, 0.018), MET);
  } },
  { name: 'pompe', s: 0.95, f(x, y, z) {
    U(box(x, y, z, 0.13, 0.034, 0.019) - 0.003, MET);
    U(cylX(x, y, z, 0.13, 0.6, 0.018, 0.0115), MET);
    U(cylX(x, y, z, 0.13, 0.52, -0.012, 0.0105), MET);
    U(box(x - 0.3, y + 0.012, z, 0.09, 0.021, 0.021) - 0.006, WOOD);
    U(rbox(x, y, z, -0.33, -0.035, -0.12, 0.21, 0.03, 0.018) - 0.006, WOOD);
    U(rbox(x, y, z, -0.43, -0.045, -0.05, 0.11, 0.05, 0.02) - 0.006, WOOD);
    U(rbox(x, y, z, -0.15, -0.04, -0.4, 0.02, 0.035, 0.016) - 0.004, WOOD);
    U(guard(x, y, z, -0.06, -0.034, 0.02), MET);
    U(Math.hypot(x - 0.59, y - 0.033, z) - 0.003, MET);
  } },
  { name: 'assaut', s: 1.0, f(x, y, z) {
    U(box(x, y, z, 0.17, 0.035, 0.018) - 0.003, MET);
    U(box(x - 0.05, y - 0.042, z, 0.2, 0.006, 0.011), MET);
    U(box(x - 0.29, y + 0.003, z, 0.12, 0.028, 0.022) - 0.005, POLY);
    U(cylX(x, y, z, 0.41, 0.58, 0.004, 0.0085), MET);
    U(cylX(x, y, z, 0.56, 0.6, 0.004, 0.012), MET);
    U(box(x - 0.4, y - 0.045, z, 0.008, 0.03, 0.004), MET);
    U(rbox(x, y, z, 0.07, -0.09, 0.28, 0.024, 0.06, 0.012), MET);
    U(rbox(x, y, z, 0.105, -0.17, 0.5, 0.022, 0.035, 0.012), MET);
    U(rbox(x, y, z, -0.1, -0.075, -0.3, 0.016, 0.045, 0.014) - 0.002, POLY);
    U(rbox(x, y, z, -0.32, -0.01, -0.05, 0.15, 0.03, 0.016) - 0.004, POLY);
    U(box(x + 0.46, y + 0.02, z, 0.012, 0.055, 0.018) - 0.003, POLY);
    U(guard(x, y, z, -0.04, -0.035, 0.019), MET);
  } },
  { name: 'precision', s: 0.95, f(x, y, z) {
    U(rbox(x, y, z, -0.18, -0.02, 0, 0.42, 0.028, 0.02) - 0.008, WOOD);
    U(rbox(x, y, z, -0.5, -0.045, -0.05, 0.1, 0.055, 0.021) - 0.008, WOOD);
    U(rbox(x, y, z, -0.2, -0.075, -0.35, 0.02, 0.04, 0.017) - 0.005, WOOD);
    U(cylX(x, y, z, -0.12, 0.1, 0.02, 0.017), MET);
    U(cylX(x, y, z, 0.1, 0.72, 0.022, 0.0105), MET);
    U(cylX(x, y, z, -0.1, 0.15, 0.075, 0.017), MET);
    U(cylX(x, y, z, 0.12, 0.19, 0.075, 0.024) - 0.002, MET);
    U(cylX(x, y, z, -0.15, -0.09, 0.075, 0.021) - 0.002, MET);
    U(box(x, y - 0.05, z, 0.008, 0.015, 0.008), MET);
    U(box(x - 0.08, y - 0.05, z, 0.008, 0.015, 0.008), MET);
    U(Math.hypot(x + 0.06, y - 0.03, z - 0.042) - 0.009, MET);
    U(box(x + 0.06, y - 0.03, z - 0.02, 0.004, 0.004, 0.02), MET);
    U(guard(x, y, z, -0.14, -0.035, 0.019), MET);
  } },
  { name: 'mitrailleuse', s: 0.95, f(x, y, z) {
    U(box(x, y, z, 0.2, 0.045, 0.025) - 0.004, MET);
    U(cylX(x, y, z, 0.2, 0.42, 0.01, 0.022), MET);
    U(cylX(x, y, z, 0.42, 0.63, 0.01, 0.012), MET);
    U(box(x - 0.02, y + 0.11, z, 0.065, 0.06, 0.035) - 0.004, OLIVE);
    U(Math.max(Math.abs(Math.hypot(x - 0.05, y - 0.07) - 0.035) - 0.006, Math.abs(z) - 0.006, 0.06 - y), MET);
    U(rbox(x, y, z, -0.33, -0.005, -0.05, 0.14, 0.035, 0.018) - 0.005, POLY);
    U(rbox(x, y, z, -0.12, -0.085, -0.3, 0.017, 0.045, 0.014) - 0.002, POLY);
    U(rbox(x, y, z - 0.025, 0.45, -0.09, 0.35, 0.005, 0.09, 0.005), MET);
    U(rbox(x, y, z + 0.025, 0.45, -0.09, 0.35, 0.005, 0.09, 0.005), MET);
    U(guard(x, y, z, -0.06, -0.045, 0.02), MET);
  } },
  { name: 'roquettes', s: 0.95, f(x, y, z) {
    U(cylX(x, y, z, -0.48, 0.35, 0, 0.042), OLIVE);
    U(cylX(x, y, z, -0.53, -0.46, 0, 0.05) - 0.002, OLIVE);
    U(ell(x - 0.45, y, z, 0.12, 0.056, 0.056), OLIVE);
    U(ell(x - 0.58, y, z, 0.07, 0.022, 0.022), MET);
    U(rbox(x, y, z, -0.05, -0.08, -0.25, 0.017, 0.045, 0.014) - 0.002, POLY);
    U(rbox(x, y, z, 0.12, -0.075, -0.1, 0.015, 0.04, 0.013) - 0.002, POLY);
    U(box(x + 0.05, y - 0.055, z - 0.03, 0.03, 0.02, 0.008) - 0.002, MET);
  } },
];
// Une image par arme de la boite, dans l'ordre de kBoxModel (src\zombie.cpp) : les 4 dernieres reprennent la
// silhouette SDF de leur famille. sixng : le modele du jeu attendu dans <nom>.obj (verifie sur l'en-tete de l'OBJ).
const like = n => WLIST.find(w => w.name === n);
WLIST.push({ ...like('pistolet'), name: 'pistolet_es9' }, { ...like('pm'), name: 'akulus' },
  { ...like('assaut'), name: 'assaut_kz59' }, { ...like('precision'), name: 'precision_m306' });
const SIXNG = {
  pistolet: 'w_pi_klose_01', revolver: 'w_rv_wortham_01', pm: 'w_smg_vomfeuer_01', pompe: 'w_sg_girardi_01',
  assaut: 'w_ar_duke_01', precision: 'w_sr_fairview_01', mitrailleuse: 'w_mg_adb_01', roquettes: 'w_lr_hauners_01',
  pistolet_es9: 'w_pi_girardi_01', akulus: 'w_pi_scorpio_01', assaut_kz59: 'w_ar_kozlov_01', precision_m306: 'w_tr_hillinger_01',
};

// ---------------------------------------------------------------- maillages (--models <dossier> : <nom>.obj par arme)
// Les modeles viennent de la copie du jeu de l'utilisateur et restent chez lui : rien n'est livre avec le depot.
// <nom>.json facultatif a cote : { "rot": [rx, ry, rz] (degres, apres l'alignement auto), "auto": false (pas
// d'alignement), "len": 1.0 (longueur en m), "mat": { "<usemtl>": "metal"|"poly"|"wood"|"olive", "default": ... } }.
const WLEN = { pistolet: 0.45, revolver: 0.5, pm: 0.7, pompe: 1.05, assaut: 1.1, precision: 1.2, mitrailleuse: 1.15, roquettes: 1.1,
  pistolet_es9: 0.45, akulus: 0.45, assaut_kz59: 1.1, precision_m306: 1.2 };
const MATNAME = { metal: MET, poly: POLY, wood: WOOD, olive: OLIVE };
function parseObj(text) {
  const P = [], N = [], tri = [], tn = [], tm = [], mats = [''], mid = new Map([['', 0]]);
  let cur = 0;
  const idx = (s, n) => { const i = parseInt(s, 10); return i < 0 ? n + i : i - 1; };
  for (const line of text.split('\n')) {
    const s = line.trim().split(/\s+/);
    if (s[0] === 'v') P.push(+s[1], +s[2], +s[3]);
    else if (s[0] === 'vn') N.push(+s[1], +s[2], +s[3]);
    else if (s[0] === 'usemtl') { const k = s.slice(1).join(' '); if (!mid.has(k)) { mid.set(k, mats.length); mats.push(k); } cur = mid.get(k); }
    else if (s[0] === 'f') {
      const vs = [], ns = [];
      for (let i = 1; i < s.length; i++) {
        const p = s[i].split('/');
        vs.push(idx(p[0], P.length / 3)); ns.push(p[2] ? idx(p[2], N.length / 3) : -1);
      }
      for (let i = 1; i + 1 < vs.length; i++) { tri.push(vs[0], vs[i], vs[i + 1]); tn.push(ns[0], ns[i], ns[i + 1]); tm.push(cur); }
    }
  }
  const nv = P.length / 3, nn = N.length / 3;
  if (!tri.length) throw new Error('no faces');
  for (let i = 0; i < tri.length; i++) {
    if (!(tri[i] >= 0 && tri[i] < nv)) throw new Error('bad vertex index in face ' + ((i / 3) | 0));
    if (tn[i] >= nn) throw new Error('bad normal index in face ' + ((i / 3) | 0));
  }
  if (P.some(v => !Number.isFinite(v))) throw new Error('bad vertex coordinate');
  return { P, N, tri, tn, tm, mats };
}
function rotXYZ(deg) {  // matrice 3x3 (lignes), Rz * Ry * Rx
  const [a, b, c] = deg.map(d => d * Math.PI / 180), ca = Math.cos(a), sa = Math.sin(a), cb = Math.cos(b), sb = Math.sin(b), cc = Math.cos(c), sc = Math.sin(c);
  return [cc * cb, cc * sb * sa - sc * ca, cc * sb * ca + sc * sa, sc * cb, sc * sb * sa + cc * ca, sc * sb * ca - cc * sa, -sb, cb * sa, cb * ca];
}
const mul3 = (A, B) => { const C = []; for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) C.push(A[i * 3] * B[j] + A[i * 3 + 1] * B[3 + j] + A[i * 3 + 2] * B[6 + j]); return C; };
// Pose le maillage dans la scene : axe le plus long -> X (canon), le plus court -> Z (epaisseur), centre et
// mis a l'echelle d'apres la boite englobante, puis place comme l'arme SDF (WC, WPSI).
function frameMesh(o, cfg, len) {
  const { P, tri } = o;
  const bb = (M) => {
    const lo = [1e30, 1e30, 1e30], hi = [-1e30, -1e30, -1e30];
    for (const v of tri) for (let k = 0; k < 3; k++) {
      const x = M[k * 3] * P[v * 3] + M[k * 3 + 1] * P[v * 3 + 1] + M[k * 3 + 2] * P[v * 3 + 2];
      if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x;
    }
    return [lo, hi];
  };
  let M = [1, 0, 0, 0, 1, 0, 0, 0, 1];
  if (cfg.auto !== false) {
    const [lo, hi] = bb(M), ext = [0, 1, 2].map(k => hi[k] - lo[k]);
    const ord = [0, 1, 2].sort((a, b) => ext[b] - ext[a]);  // [plus long, moyen, plus court]
    M = [0, 0, 0, 0, 0, 0, 0, 0, 0];
    M[0 * 3 + ord[0]] = 1; M[1 * 3 + ord[1]] = 1; M[2 * 3 + ord[2]] = 1;
    const det = M[0] * (M[4] * M[8] - M[5] * M[7]) - M[1] * (M[3] * M[8] - M[5] * M[6]) + M[2] * (M[3] * M[7] - M[4] * M[6]);
    if (det < 0) for (let j = 0; j < 3; j++) M[6 + j] = -M[6 + j];  // pas de miroir
  }
  if (cfg.rot) M = mul3(rotXYZ(cfg.rot), M);
  const [lo, hi] = bb(M), c = [0, 1, 2].map(k => (lo[k] + hi[k]) / 2);
  let s = (cfg.len || len) / ((hi[0] - lo[0]) || 1);
  const half = Math.hypot(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]) / 2;
  s = Math.min(s, (WR - 0.03) / (half || 1));  // reste dans la sphere de l'arme (test rapide des rayons)
  // local -> monde : inverse de la rotation de map() (autour de Y, WPSI)
  const toW = (x, y, z, out, o0) => { out[o0] = x * wcos + z * wsin; out[o0 + 1] = y; out[o0 + 2] = -x * wsin + z * wcos; };
  const nt = tri.length / 3, V = new Float64Array(nt * 9), NV = o.N.length ? new Float64Array(nt * 9) : null, tmp = [0, 0, 0];
  for (let i = 0; i < tri.length; i++) {
    const v = tri[i], px = P[v * 3], py = P[v * 3 + 1], pz = P[v * 3 + 2];
    toW((M[0] * px + M[1] * py + M[2] * pz - c[0]) * s, (M[3] * px + M[4] * py + M[5] * pz - c[1]) * s, (M[6] * px + M[7] * py + M[8] * pz - c[2]) * s, V, i * 3);
    V[i * 3] += WC[0]; V[i * 3 + 1] += WC[1]; V[i * 3 + 2] += WC[2];
    if (NV) {
      const n = o.tn[i];
      if (n < 0) { NV[i * 3] = NaN; continue; }
      const nx = o.N[n * 3], ny = o.N[n * 3 + 1], nz = o.N[n * 3 + 2];
      toW(M[0] * nx + M[1] * ny + M[2] * nz, M[3] * nx + M[4] * ny + M[5] * nz, M[6] * nx + M[7] * ny + M[8] * nz, tmp, 0);
      const l = Math.hypot(tmp[0], tmp[1], tmp[2]) || 1;
      NV[i * 3] = tmp[0] / l; NV[i * 3 + 1] = tmp[1] / l; NV[i * 3 + 2] = tmp[2] / l;
    }
  }
  // matiere par piece : nom exact ou expression reguliere de "mat", sinon polymere pour carcasse / poignees /
  // crosse / garde-main / chargeur, metal pour le reste
  const mm = cfg.mat || {}, def = MATNAME[mm.default], rx = Object.keys(mm).filter(k => k !== 'default').map(k => [new RegExp(k, 'i'), MATNAME[mm[k]]]);
  const pick = n => { for (const [r, m] of rx) if (m && r.test(n)) return m; return def || (/(frame|grip|stock|handguard|cheekriser|_mag_)/i.test(n) ? POLY : MET); };
  const TM = Int8Array.from(o.tm, k => pick(o.mats[k]));
  return buildBvh(V, NV, TM);
}
function buildBvh(V, NV, TM) {
  const nt = TM.length, order = new Int32Array(nt), cen = new Float64Array(nt * 3);
  for (let i = 0; i < nt; i++) { order[i] = i; for (let k = 0; k < 3; k++) cen[i * 3 + k] = (V[i * 9 + k] + V[i * 9 + 3 + k] + V[i * 9 + 6 + k]) / 3; }
  const B = [], L = [], C = [];  // boites (6 par noeud), enfant gauche ou 1er triangle, nombre de triangles (0 = interne)
  const node = (a, b) => {
    const id = L.length; L.push(0); C.push(0);
    const lo = [1e30, 1e30, 1e30], hi = [-1e30, -1e30, -1e30];
    for (let i = a; i < b; i++) for (let j = 0; j < 9; j++) { const x = V[order[i] * 9 + j], k = j % 3; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; }
    B.push(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
    if (b - a <= 4) { L[id] = a; C[id] = b - a; return id; }
    let ax = 0; for (let k = 1; k < 3; k++) if (hi[k] - lo[k] > hi[ax] - lo[ax]) ax = k;
    const sub = Array.from(order.subarray(a, b)).sort((p, q) => cen[p * 3 + ax] - cen[q * 3 + ax]);
    order.set(sub, a);
    const m = (a + b) >> 1;
    node(a, m); L[id] = node(m, b);  // l'enfant gauche suit toujours son parent
    return id;
  };
  node(0, nt);
  return { V, NV, TM, order, B: Float64Array.from(B), L: Int32Array.from(L), C: Int32Array.from(C) };
}
let MESH = null, HT = -1, HU = 0, HV = 0;
const STK = new Int32Array(128);
function meshHit(m, ox, oy, oz, dx, dy, dz, tmax, any) {  // BVH + Moller-Trumbore ; any : premiere intersection suffit
  const ix = 1 / dx, iy = 1 / dy, iz = 1 / dz, { V, B, L, C, order } = m;
  let best = tmax, sp = 0; HT = -1; STK[sp++] = 0;
  while (sp) {
    const n = STK[--sp], b = n * 6;
    let t0 = (B[b] - ox) * ix, t1 = (B[b + 3] - ox) * ix; if (t0 > t1) { const q = t0; t0 = t1; t1 = q; }
    let u0 = (B[b + 1] - oy) * iy, u1 = (B[b + 4] - oy) * iy; if (u0 > u1) { const q = u0; u0 = u1; u1 = q; }
    if (u0 > t0) t0 = u0; if (u1 < t1) t1 = u1;
    u0 = (B[b + 2] - oz) * iz; u1 = (B[b + 5] - oz) * iz; if (u0 > u1) { const q = u0; u0 = u1; u1 = q; }
    if (u0 > t0) t0 = u0; if (u1 < t1) t1 = u1;
    if (t0 > t1 || t1 < 0 || t0 > best) continue;
    if (C[n]) {
      for (let j = L[n], e = L[n] + C[n]; j < e; j++) {
        const t = order[j], o = t * 9;
        const e1x = V[o + 3] - V[o], e1y = V[o + 4] - V[o + 1], e1z = V[o + 5] - V[o + 2];
        const e2x = V[o + 6] - V[o], e2y = V[o + 7] - V[o + 1], e2z = V[o + 8] - V[o + 2];
        const px = dy * e2z - dz * e2y, py = dz * e2x - dx * e2z, pz = dx * e2y - dy * e2x;
        const det = e1x * px + e1y * py + e1z * pz;
        if (det > -1e-12 && det < 1e-12) continue;
        const id = 1 / det, sx = ox - V[o], sy = oy - V[o + 1], sz = oz - V[o + 2];
        const u = (sx * px + sy * py + sz * pz) * id; if (u < 0 || u > 1) continue;
        const qx = sy * e1z - sz * e1y, qy = sz * e1x - sx * e1z, qz = sx * e1y - sy * e1x;
        const v = (dx * qx + dy * qy + dz * qz) * id; if (v < 0 || u + v > 1) continue;
        const tt = (e2x * qx + e2y * qy + e2z * qz) * id;
        if (tt > 1e-6 && tt < best) { best = tt; HT = t; HU = u; HV = v; if (any) return tt; }
      }
    } else { STK[sp++] = L[n]; STK[sp++] = n + 1; }
  }
  return HT >= 0 ? best : -1;
}
function meshNormal(m, dx, dy, dz) {  // normale au dernier point touche, tournee vers le rayon
  const o = HT * 9, V = m.V;
  let nx, ny, nz;
  if (m.NV && !Number.isNaN(m.NV[o]) && !Number.isNaN(m.NV[o + 3]) && !Number.isNaN(m.NV[o + 6])) {
    const w = 1 - HU - HV, N = m.NV;
    nx = N[o] * w + N[o + 3] * HU + N[o + 6] * HV; ny = N[o + 1] * w + N[o + 4] * HU + N[o + 7] * HV; nz = N[o + 2] * w + N[o + 5] * HU + N[o + 8] * HV;
  } else {
    const ax = V[o + 3] - V[o], ay = V[o + 4] - V[o + 1], az = V[o + 5] - V[o + 2], bx = V[o + 6] - V[o], by = V[o + 7] - V[o + 1], bz = V[o + 8] - V[o + 2];
    nx = ay * bz - az * by; ny = az * bx - ax * bz; nz = ax * by - ay * bx;
  }
  const l = Math.hypot(nx, ny, nz) || 1, f = nx * dx + ny * dy + nz * dz > 0 ? -1 : 1;
  NRM[0] = nx / l * f; NRM[1] = ny / l * f; NRM[2] = nz / l * f;
}
function meshAO(px, py, pz, nx, ny, nz) {  // occlusion du maillage sur lui-meme : 6 rayons courts dans l'hemisphere
  let o = 0;
  const tx = Math.abs(nx) < 0.9 ? 1 : 0, ty = tx ? 0 : 1;
  let ux = ny * 0 - nz * ty, uy = nz * tx - nx * 0, uz = nx * ty - ny * tx; const ul = Math.hypot(ux, uy, uz); ux /= ul; uy /= ul; uz /= ul;
  const vx = ny * uz - nz * uy, vy = nz * ux - nx * uz, vz = nx * uy - ny * ux;
  for (let i = 0; i < 6; i++) {
    const a = i * 1.0472, c = Math.cos(a) * 0.75, s = Math.sin(a) * 0.75, k = 0.66;
    const dx = ux * c + vx * s + nx * k, dy = uy * c + vy * s + ny * k, dz = uz * c + vz * s + nz * k, l = Math.hypot(dx, dy, dz);
    if (meshHit(MESH, px + nx * 0.001, py + ny * 0.001, pz + nz * 0.001, dx / l, dy / l, dz / l, 0.06, true) > 0) o++;
  }
  return 1 - 0.6 * o / 6;
}
const MESHES = new Map();
function loadMesh(file, name) {
  if (!MESHES.has(file)) {
    const cf = file.replace(/\.obj$/i, '.json');
    const cfg = fs.existsSync(cf) ? JSON.parse(fs.readFileSync(cf, 'utf8')) : {};
    MESHES.set(file, frameMesh(parseObj(fs.readFileSync(file, 'utf8')), cfg, WLEN[name] || 1));
  }
  return MESHES.get(file);
}

let MAT = 0, BBHIT = false;
function map(x, y, z, wantMat) {
  BBHIT = false;
  let d = y, m = 4;                        // sol
  const dw = z + 2.4; if (dw < d) { d = dw; m = 5; }   // mur du fond
  let approx = false;
  if (WEAPON >= 0) {
    const qx = x - WC[0], qy = y - WC[1], qz = z - WC[2], bs = Math.hypot(qx, qy, qz) - WR;
    if (bs > 0.05) { if (bs < d) { d = bs; approx = true; } }
    else {
      const wl = WLIST[WEAPON], sc = wl.s;
      WD = 1e9; WM = MET;
      wl.f((qx * wcos - qz * wsin) / sc, qy / sc, (qx * wsin + qz * wcos) / sc);
      if (WD * sc < d) { d = WD * sc; m = WM; approx = false; }
    }
  }
  const bb = box(x, y - 0.56, z, 0.72, 0.62, 0.48);
  if (bb > 0.04) { if (bb < d) { d = bb; approx = true; } BBHIT = approx; if (wantMat) MAT = m; return d; }
  // corps : parois creuses, rainures entre les planches
  const outer = box(x, y - BY, z, BX - 0.004, BY - 0.004, BZ - 0.004) - 0.004;
  let body = Math.max(outer, -box(x, y - BY - WALL, z, BX - WALL, BY, BZ - WALL));
  if (outer > -0.012 && outer < 0.02) {
    const k = Math.round(y / 0.125);
    if (k >= 1 && k <= 3) { const e = Math.abs(y - k * 0.125); if (e < 0.0055) body += 0.0042 * (1 - e / 0.0055); }
  }
  if (body < d) { d = body; m = 1; }
  // ferrures : sangles, coins, rivets, poignees
  const ax = Math.abs(x), az = Math.abs(z);
  let met = Math.max(box(ax - 0.42, y - BY, z, 0.028, BY + 0.007, BZ + 0.007), -box(x, y - 0.4, z, 0.7, 0.4, BZ)) - 0.001;
  met = Math.min(met, Math.max(box(ax - (BX - 0.024), y - BY, az - (BZ - 0.024), 0.03, BY + 0.003, 0.03),
                               -box(x, y - BY, z, BX, BY + 0.1, BZ)) - 0.001);
  {
    const ry = y < 0.15 ? y - 0.05 : y < 0.35 ? y - 0.25 : y - 0.45, r2 = ry * ry;
    met = Math.min(met,
      Math.sqrt(sq(ax - 0.42) + r2 + sq(az - (BZ + 0.007))) - 0.0085,
      Math.sqrt(sq(ax - (BX - 0.018)) + r2 + sq(az - (BZ + 0.006))) - 0.007,
      Math.sqrt(sq(ax - (BX + 0.006)) + r2 + sq(az - (BZ - 0.018))) - 0.007);
    const hx = ax - (BX + 0.024), hy = y - 0.29;
    met = Math.min(met, Math.sqrt(sq(Math.sqrt(hy * hy + z * z) - 0.052) + hx * hx) - 0.0075,
                   box(ax - (BX + 0.012), y - 0.345, z, 0.012, 0.014, 0.022) - 0.002);
  }
  // couvercle (repere local de la charniere)
  const ry = y - HY, rz = z - HZ;
  const yl = lc * ry - ls * rz, zl = ls * ry + lc * rz;
  const lidRaw = box(x, yl - LT / 2, zl - LZ, LX, LT / 2, LZ);
  let lid = box(x, yl - LT / 2, zl - LZ, LX - 0.004, LT / 2 - 0.004, LZ - 0.004) - 0.004;
  if (yl > LT - 0.015 && lid < 0.02) {
    const k = Math.round(zl / (LLEN / 4));
    if (k >= 1 && k <= 3) { const e = Math.abs(zl - k * LLEN / 4); if (e < 0.0055) lid += 0.0042 * (1 - e / 0.0055); }
  }
  if (lid < d) { d = lid; m = 2; }
  let lm = Math.max(box(ax - 0.42, yl - LT / 2, zl - LZ, 0.028, LT / 2 + 0.007, LZ + 0.007), -lidRaw, -yl) - 0.001;
  {
    const kz = zl < LLEN * 0.33 ? zl - LLEN * 0.12 : zl < LLEN * 0.66 ? zl - LLEN * 0.5 : zl - LLEN * 0.88;
    lm = Math.min(lm, Math.sqrt(sq(ax - 0.42) + sq(yl - (LT + 0.007)) + kz * kz) - 0.0085);
  }
  lm = Math.min(lm, box(x, yl - (LT - 0.07) / 2, zl - (LLEN + 0.004), 0.028, (LT + 0.07) / 2, 0.0035) - 0.0015);
  if (lm < met) met = lm;
  if (met < d) { d = met; m = 3; approx = false; }
  if (body < d + 1e-9 && m === 1) approx = false;
  if (lid < d + 1e-9 && m === 2) approx = false;
  BBHIT = approx;
  if (wantMat) MAT = m;
  return d;
}

function march(ox, oy, oz, dx, dy, dz) {
  let t = 0.05;
  for (let i = 0; i < 260; i++) {
    const h = map(ox + dx * t, oy + dy * t, oz + dz * t, false);
    if (h < 0.00025 * t + 0.00015) return t;
    t += h * 0.92;
    if (t > 16) break;
  }
  return -1;
}
const NRM = [0, 0, 0];
function normal(x, y, z) {
  const e = 0.0006;
  const a = map(x + e, y - e, z - e), b = map(x - e, y - e, z + e), c = map(x - e, y + e, z - e), d = map(x + e, y + e, z + e);
  const nx = a - b - c + d, ny = -a - b + c + d, nz = -a + b - c + d, l = Math.hypot(nx, ny, nz) || 1;
  NRM[0] = nx / l; NRM[1] = ny / l; NRM[2] = nz / l;
}
function shadow(px, py, pz, dx, dy, dz, tmax, k) {
  if (MESH && meshHit(MESH, px, py, pz, dx, dy, dz, tmax, true) > 0) return 0;
  let res = 1, t = 0.01;
  for (let i = 0; i < 80 && t < tmax; i++) {
    const h = map(px + dx * t, py + dy * t, pz + dz * t, false);
    if (h < 0.0003) return 0;
    if (!BBHIT) { const r = k * h / t; if (r < res) res = r; }
    t += h < 0.003 ? 0.003 : h > 0.2 ? 0.2 : h;
  }
  return res;
}
function occl(px, py, pz, nx, ny, nz) {
  let o = 0, s = 1;
  for (let i = 0; i < 5; i++) {
    const h = 0.008 + 0.028 * i;
    o += (h - map(px + nx * h, py + ny * h, pz + nz * h, false)) * s; s *= 0.72;
  }
  o = 1 - 2.6 * o; o = o < 0 ? 0 : o > 1 ? 1 : o;
  return MESH ? o * meshAO(px, py, pz, nx, ny, nz) : o;
}

// ---------------------------------------------------------------- materiaux
const ALB = [0, 0, 0];
let SPK = 0, SPE = 10;
function wood(along, across, plank, inner) {
  const h = hash(plank, 17, 3), h2 = hash(plank, 5, 91);
  const n1 = fbm(along * 1.3 + h * 31, across * 9 + h * 7, 0.5, 3);
  const streak = fbm(along * 0.7 + h * 11, across * 150 + h * 5, 1.5, 3);
  const ring = 0.5 + 0.5 * Math.sin((across * 34 + n1 * 5.5 + h * 9) * Math.PI);
  let v = 0.5 * streak + 0.28 * ring * ring + 0.22 * n1;
  // noeud
  const kx = along - (h2 - 0.5) * 1.0, ky = (across - Math.round(across / 0.125) * 0.125) * 3;
  const kd = Math.hypot(kx * 2.2, ky * 6);
  if (kd < 0.35) v = v * (0.4 + 0.6 * smooth(0.04, 0.35, kd)) - 0.12 * (1 - smooth(0.02, 0.1, kd));
  const k = 0.62 + 0.55 * h;
  let r = (0.045 + 0.125 * v) * k, g = (0.029 + 0.083 * v) * k, b = (0.018 + 0.048 * v) * k;
  // bois vieilli, grisatre par endroits
  const wx = smooth(0.35, 0.75, fbm(along * 0.9 + 4, across * 3, h * 9, 3)) * 0.55;
  r += (0.075 - r) * wx; g += (0.07 - g) * wx; b += (0.064 - b) * wx;
  if (inner) { r *= 0.55; g *= 0.5; b *= 0.48; }
  ALB[0] = r; ALB[1] = g; ALB[2] = b;
}
function qmark(u, v) {  // distance a un « ? » peint a la main, ~25 cm de haut
  u += (noise(v * 9 + 3.1, 0.5, 1.7) - 0.5) * 0.012;
  v += (noise(u * 9, 2.5, 4.1) - 0.5) * 0.007;
  const cy = 0.045, R = 0.058, hw = 0.0125, qy = v - cy, a = Math.atan2(qy, u);
  let d;
  if (a > -1.05 && a < 2.95) d = Math.abs(Math.hypot(u, qy) - R) - hw;
  else d = Math.min(Math.hypot(u - R * Math.cos(2.95), qy - R * Math.sin(2.95)), Math.hypot(u - R * Math.cos(-1.05), qy - R * Math.sin(-1.05))) - hw;
  d = Math.min(d, seg(u, v, 0.0289, cy - 0.0503, 0.0, -0.026) - hw * 0.95, seg(u, v, 0, -0.026, 0, -0.058) - hw * 0.9);
  d = Math.min(d, Math.hypot(u, v + 0.097) - 0.0165);
  return d;
}
const DRIPS = [[-0.057, 0.05, 0.055, 0.0042], [0.0, -0.062, 0.04, 0.0045], [0.031, -0.004, 0.085, 0.0038], [0.004, -0.112, 0.03, 0.0035], [-0.03, 0.095, 0.02, 0.003]];
function paint(u, v, seed) {
  let m = smooth(0.0022, -0.0022, qmark(u, v) + (fbm(u * 45 + seed, v * 45, 7, 3) - 0.5) * 0.013);
  for (const [du, dv, len, w] of DRIPS) {
    const l = len * (0.6 + 0.8 * hash(seed * 7 | 0, du * 1000 | 0, 3));
    const y = dv - v;
    if (y > 0 && y < l) {
      const ww = w * (1 - 0.7 * y / l) + (y > l - 0.006 ? 0.0025 * (1 - (l - y) / 0.006) : 0);
      const x = Math.abs(u - du - (noise(v * 30, seed, 1) - 0.5) * 0.004);
      m = Math.max(m, smooth(ww, ww - 0.0015, x));
    }
  }
  return m * smooth(0.27, 0.4, fbm(u * 75 + 3 + seed, v * 75, 9, 3));
}
function scratches(x, z) {  // griffures sous le couvercle
  const G = [[-0.27, 0.27, 1.15, 0.17], [0.04, 0.16, 1.42, 0.22], [0.31, 0.37, 0.98, 0.14], [-0.06, 0.43, 1.66, 0.12], [0.45, 0.2, 1.28, 0.1], [-0.45, 0.4, 1.9, 0.09]];
  let s = 0;
  for (let gi = 0; gi < G.length; gi++) {
    const [cx, cz, a, L] = G[gi], ca = Math.cos(a), sa = Math.sin(a);
    const lx = (x - cx) * ca + (z - cz) * sa, lz = -(x - cx) * sa + (z - cz) * ca;
    if (Math.abs(lx) > L * 0.6 || Math.abs(lz) > 0.06) continue;
    for (let i = 0; i < 4; i++) {
      const off = (i - 1.5) * 0.012 + Math.sin(lx * 9 + i) * 0.003 - lx * lx * 0.25;
      const half = L * (0.5 - 0.08 * Math.abs(i - 1.5)) * (0.85 + 0.3 * hash(gi, i, 1));
      if (Math.abs(lx) > half) continue;
      const taper = 1 - sq(lx / half);
      const w = 0.0014 * taper + 0.0002;
      const dd = Math.abs(lz - off);
      if (dd < w) s = Math.max(s, (1 - dd / w) * (0.6 + 0.4 * taper));
    }
  }
  return s;
}
function material(m, px, py, pz, nx, ny, nz) {
  SPK = 0.03; SPE = 10;
  if (m === 1) {
    const inner = Math.abs(px) < BX - WALL + 0.003 && Math.abs(pz) < BZ - WALL + 0.003;
    if (ny > 0.6 && py < 0.1) wood(px, pz, Math.floor(pz / 0.11) + 50, true);
    else if (ny > 0.6) { if (Math.abs(px) > BX - WALL - 0.002) wood(pz, px, 41, false); else wood(px, pz, 40, false); }
    else if (Math.abs(nz) > 0.6) wood(px, py, Math.floor(py / 0.125) + (nz > 0 ? 0 : 10) + (inner ? 100 : 0), inner);
    else wood(pz, py, Math.floor(py / 0.125) + 20 + (nx > 0 ? 0 : 10) + (inner ? 100 : 0), inner);
    if (!inner) {
      const gr = 0.5 + 0.5 * smooth(0.0, 0.2, py);
      ALB[0] *= gr; ALB[1] *= gr; ALB[2] *= gr;
      let pm = 0;
      if (nz > 0.6 && pz > BZ - 0.02) pm = Math.max(paint(px + 0.2, py - 0.255, 1), paint(px - 0.205, py - 0.245, 2));
      else if (nx > 0.6 && px > BX - 0.02) pm = paint(-pz + 0.01, py - 0.25, 3);
      if (pm > 0) {
        const pv = 0.72 + 0.35 * fbm(px * 22, py * 22, pz * 22, 2), dirt = 0.75 + 0.25 * noise(px * 40, py * 4, pz * 40);
        const k = pm * 0.92;
        ALB[0] += (0.31 * pv * dirt - ALB[0]) * k; ALB[1] += (0.285 * pv * dirt - ALB[1]) * k; ALB[2] += (0.24 * pv * dirt - ALB[2]) * k;
        SPK = 0.03 + 0.05 * k; SPE = 18;
      }
    }
  } else if (m === 2) {
    const ry = py - HY, rz = pz - HZ, zl = ls * ry + lc * rz, yl = lc * ry - ls * rz;
    const nyl = lc * ny - ls * nz, nzl = ls * ny + lc * nz;
    if (nyl > 0.6) wood(px, zl, Math.floor(zl / (LLEN / 4)) + 60, false);
    else if (nyl < -0.6) {
      wood(px, zl, Math.floor(zl / (LLEN / 4)) + 90, true);
      const s = scratches(px, zl);
      if (s > 0) { ALB[0] += (0.26 - ALB[0]) * s; ALB[1] += (0.17 - ALB[1]) * s; ALB[2] += (0.1 - ALB[2]) * s; }
      const st = smooth(0.62, 0.78, fbm(px * 6 + 2, zl * 6, 3, 3)) * smooth(0.05, 0.2, zl);  // taches sombres
      ALB[0] *= 1 - 0.35 * st; ALB[1] *= 1 - 0.65 * st; ALB[2] *= 1 - 0.65 * st;
    } else if (Math.abs(nzl) > 0.6) wood(px, yl, 70 + (nzl > 0 ? 0 : 1), false);
    else wood(zl, yl, 80 + (nx > 0 ? 0 : 1), false);
  } else if (m === 3) {
    const r = fbm(px * 24, py * 24, pz * 24, 3), rust = smooth(0.46, 0.66, r), v = 0.8 + 0.4 * noise(px * 70, py * 70, pz * 70);
    ALB[0] = (0.05 + (0.12 - 0.05) * rust) * v; ALB[1] = (0.048 + (0.06 - 0.048) * rust) * v; ALB[2] = (0.045 + (0.035 - 0.045) * rust) * v;
    SPK = 0.4 * (1 - rust); SPE = 38;
  } else if (m >= 6) {
    const wv = 0.85 + 0.3 * noise(px * 120, py * 120, pz * 120);
    if (m === MET) { ALB[0] = 0.042 * wv; ALB[1] = 0.042 * wv; ALB[2] = 0.045 * wv; SPK = 0.55; SPE = 45; }
    else if (m === POLY) { ALB[0] = 0.026 * wv; ALB[1] = 0.026 * wv; ALB[2] = 0.028 * wv; SPK = 0.12; SPE = 14; }
    else if (m === WOOD) { const g = 0.7 + 0.5 * fbm(px * 6, py * 90, pz * 6, 2); ALB[0] = 0.11 * g; ALB[1] = 0.052 * g; ALB[2] = 0.024 * g; SPK = 0.12; SPE = 22; }
    else { ALB[0] = 0.05 * wv; ALB[1] = 0.056 * wv; ALB[2] = 0.036 * wv; SPK = 0.08; SPE = 12; }
  } else if (m === 4) {
    let c = 0.045 + 0.035 * fbm(px * 1.6, 0.3, pz * 1.6, 4);
    c *= 1 - 0.5 * smooth(0.55, 0.75, fbm(px * 0.5 + 9, 1, pz * 0.5, 3));
        c *= 0.85 + 0.3 * noise(px * 90, 0, pz * 90);
    ALB[0] = c; ALB[1] = c * 0.97; ALB[2] = c * 0.93;
    const wet = smooth(0.6, 0.75, fbm(px * 0.8 + 3, 2, pz * 0.8, 3));
    SPK = 0.03 + 0.12 * wet; SPE = 12 + 20 * wet;
  } else {
    const row = Math.floor(py / 0.077), off = (row & 1) * 0.115, bxv = (px + off) / 0.23, col = Math.floor(bxv);
    const fx = bxv - col, fy = py / 0.077 - row;
    const mortar = fx < 0.05 || fy < 0.12;
    const hv = hash(col, row, 7);
    let c = mortar ? 0.03 : 0.04 + 0.03 * hv;
    c *= 0.6 + 0.6 * fbm(px * 3, py * 0.6, 2, 3);
    ALB[0] = c * 0.6; ALB[1] = c * 0.45; ALB[2] = c * 0.4;
  }
}

// ---------------------------------------------------------------- volume (brume)
function density(x, y, z) {
  let d = (0.01 + 0.03 * Math.exp(-y / 0.18)) * (0.45 + 1.1 * fbm(x * 0.8, y * 0.8 + TT * 0.03, z * 0.8, 2));
  const rr = sq(x / 0.7) + sq((z - 0.02) / 0.42);
  if (rr < 5 && y > 0.42) {
    const col = Math.exp(-rr * 1.3) * smooth(0.44, 0.62, y) * Math.exp(-(y - 0.5) / 2.3);
    if (col > 0.003) {
      let n;
      if (LOOP < 0) n = fbm(x * 3.2, y * 0.9 - TT * 0.45, z * 3.2, 4);
      else {
        const P = 1.8, t1 = TT + LOOP * P, t2 = t1 - P;
        n = (1 - LOOP) * fbm(x * 3.2, y * 0.9 - t1 * 0.45, z * 3.2, 4) + LOOP * fbm(x * 3.2, y * 0.9 - t2 * 0.45, z * 3.2, 4);
      }
      d += 1.4 * col * (0.02 + 4.5 * Math.pow(n, 4.5));
    }
  }
  return d;
}
let GRID = null;
function gridSample(x, y, z) {
  const n = GR.n;
  const fx = (x - GR.x0) / (GR.x1 - GR.x0) * (n - 1), fy = (y - GR.y0) / (GR.y1 - GR.y0) * (n - 1), fz = (z - GR.z0) / (GR.z1 - GR.z0) * (n - 1);
  if (fx < 0 || fy < 0 || fz < 0 || fx >= n - 1 || fy >= n - 1 || fz >= n - 1) return 0;
  const ix = fx | 0, iy = fy | 0, iz = fz | 0, ux = fx - ix, uy = fy - iy, uz = fz - iz;
  const i = (iz * n + iy) * n + ix, nn = n * n;
  const a = GRID[i] + (GRID[i + 1] - GRID[i]) * ux, b = GRID[i + n] + (GRID[i + n + 1] - GRID[i + n]) * ux;
  const c = GRID[i + nn] + (GRID[i + nn + 1] - GRID[i + nn]) * ux, d = GRID[i + nn + n] + (GRID[i + nn + n + 1] - GRID[i + nn + n]) * ux;
  const e = a + (b - a) * uy, f = c + (d - c) * uy;
  return e + (f - e) * uz;
}
function gridSlice(iz) {
  const n = GR.n;
  const z = GR.z0 + (GR.z1 - GR.z0) * iz / (n - 1);
  for (let iy = 0; iy < n; iy++) {
    const y = GR.y0 + (GR.y1 - GR.y0) * iy / (n - 1);
    for (let ix = 0; ix < n; ix++) {
      const x = GR.x0 + (GR.x1 - GR.x0) * ix / (n - 1);
      let v;
      if (Math.abs(x) < BX - WALL && Math.abs(z) < BZ - WALL && y > WALL && y < 2 * BY) v = map(x, y, z, false) > 0 ? 1 : 0;
      else if (map(x, y, z, false) < 0) v = 0;
      else {
        const dx = LPX - x, dy = LPY - y, dz = LPZ - z, l = Math.hypot(dx, dy, dz);
        v = shadow(x, y, z, dx / l, dy / l, dz / l, l - 0.03, 22);
      }
      GRID[(iz * n + iy) * n + ix] = v;
    }
  }
}
const HG_G = 0.3;
function spot(dy) { return dy <= 0 ? 0.1 : 0.1 + Math.pow(dy, 1.7); }  // lampe tournee vers le haut (brume)
function spotS(dy) { return dy <= 0 ? 0.35 : 0.35 + 0.65 * Math.pow(dy, 1.2); }  // (surfaces)
function hg(c) { const g2 = HG_G * HG_G; return (1 - g2) / (4 * Math.PI * Math.pow(1 + g2 - 2 * HG_G * c, 1.5)); }

// ---------------------------------------------------------------- rendu d'un pixel
const SUB = [[0.375, 0.125], [0.875, 0.375], [0.125, 0.625], [0.625, 0.875]];
let W = 0, H = 0, CB = null;
function camBasis() {
  const f = norm3(TGT[0] - CAM[0], TGT[1] - CAM[1], TGT[2] - CAM[2]);
  const r = norm3(f[2] * 0 - f[1] * 0 + -f[2], 0, f[0]);  // f x up
  const rx = -f[2], rz = f[0], rl = Math.hypot(rx, rz);
  const R = [rx / rl, 0, rz / rl];
  const U = [R[1] * f[2] - R[2] * f[1], R[2] * f[0] - R[0] * f[2], R[0] * f[1] - R[1] * f[0]];
  return { f, R, U, th: Math.tan(FOV * Math.PI / 360) };
}
function rayDir(sx, sy, out) {
  const x = (2 * sx / W - 1) * CB.th * (W / H), y = (1 - 2 * sy / H) * CB.th;
  const dx = CB.f[0] + CB.R[0] * x + CB.U[0] * y, dy = CB.f[1] + CB.R[1] * x + CB.U[1] * y, dz = CB.f[2] + CB.R[2] * x + CB.U[2] * y;
  const l = Math.hypot(dx, dy, dz); out[0] = dx / l; out[1] = dy / l; out[2] = dz / l;
}
const SH = new Float64Array(6);
function shade(m, px, py, pz, nx, ny, nz, dx, dy, dz, wantBase) {
  material(m, px, py, pz, nx, ny, nz);
  const ar = ALB[0], ag = ALB[1], ab = ALB[2];
  const ox = px + nx * 0.0015, oy = py + ny * 0.0015, oz = pz + nz * 0.0015;
  const ao = occl(px, py, pz, nx, ny, nz);
  const vx = -dx, vy = -dy, vz = -dz;
  if (wantBase) {
    let r = 0, g = 0, b = 0;
    const pool = 0.08 + 0.92 * Math.exp(-(sq(px - 0.15) + sq((pz - 0.2) * 1.3) + sq(Math.max(0, py - 1.2))) / 3.2);
    const ndl = (nx * MOON[0] + ny * MOON[1] + nz * MOON[2]) * pool;
    if (ndl > 0) {
      const s = shadow(ox, oy, oz, MOON[0], MOON[1], MOON[2], 5, 9);
      if (s > 0) {
        const hx = MOON[0] + vx, hy = MOON[1] + vy, hz = MOON[2] + vz, hl = Math.hypot(hx, hy, hz);
        const sp = SPK * Math.pow(Math.max(0, (nx * hx + ny * hy + nz * hz) / hl), SPE) * (SPE + 8) / 25;
        const k = ndl * s;
        r += (ar * k + sp * s) * MOONC[0]; g += (ag * k + sp * s) * MOONC[1]; b += (ab * k + sp * s) * MOONC[2];
      }
    }
    const ndr = nx * RIM[0] + ny * RIM[1] + nz * RIM[2];
    if (ndr > 0) { const k = ndr * ao * pool; r += ar * k * RIMC[0]; g += ag * k * RIMC[1]; b += ab * k * RIMC[2]; }
    const am = (0.55 + 0.45 * ny) * ao * (0.3 + 0.7 * pool);
    r += ar * AMB[0] * am; g += ag * AMB[1] * am; b += ab * AMB[2] * am;
    SH[0] = r; SH[1] = g; SH[2] = b;
  }
  // lumiere interieure (blanche)
  let L = 0, S = 0;
  {
    const lx = LPX - px, ly = LPY - py, lz = LPZ - pz, d2 = lx * lx + ly * ly + lz * lz, dl = Math.sqrt(d2);
    const ndl = (nx * lx + ny * ly + nz * lz) / dl;
    if (ndl > 0) {
      const s = shadow(ox, oy, oz, lx / dl, ly / dl, lz / dl, dl - 0.03, 26);
      if (s > 0) {
        const e = s * spotS(-ly / dl) / (d2 + 0.09);
        L += ndl * e;
        const hx = lx / dl + vx, hy = ly / dl + vy, hz = lz / dl + vz, hl = Math.hypot(hx, hy, hz);
        S += SPK * Math.pow(Math.max(0, (nx * hx + ny * hy + nz * hz) / hl), SPE) * (SPE + 8) / 25 * e;
      }
    }
    // lumiere renvoyee par la brume et le couvercle : douce, sans ombre
    const fx = 0 - px, fy = 1.0 - py, fz = 0.15 - pz, f2 = fx * fx + fy * fy + fz * fz, fl = Math.sqrt(f2);
    const fd = (nx * fx + ny * fy + nz * fz) / fl;
    if (fd > 0) L += OPEN * 0.1 * fd / (f2 + 0.15) * ao;
    if (m >= 6) {  // armes : contre-jour du faisceau (au-dessus et derriere), donne le relief
      const gx = 0 - px, gy = 1.75 - py, gz = -0.3 - pz, g2 = gx * gx + gy * gy + gz * gz, gl = Math.sqrt(g2);
      const gd = (nx * gx + ny * gy + nz * gz) / gl;
      if (gd > 0) {
        const e = 0.55 * gd / (g2 + 0.2) * ao;
        L += e;
        const hx = gx / gl + vx, hy = gy / gl + vy, hz = gz / gl + vz, hl = Math.hypot(hx, hy, hz);
        S += SPK * 1.6 * Math.pow(Math.max(0, (nx * hx + ny * hy + nz * hz) / hl), SPE * 0.6) * 0.55 / (g2 + 0.2);
      }
    }
  }
  SH[3] = ar * L + S; SH[4] = ag * L + S; SH[5] = ab * L + S;
}
function volume(ox, oy, oz, dx, dy, dz, tEnd, jit, out) {
  const N = 60, t0 = 0.3, t1 = Math.min(tEnd < 0 ? 9 : tEnd, 9);
  let T = 1, a0 = 0, a1 = 0;
  if (t1 > t0) {
    const ds = (t1 - t0) / N;
    for (let i = 0; i < N; i++) {
      const t = t0 + (i + jit) * ds, x = ox + dx * t, y = oy + dy * t, z = oz + dz * t;
      const dens = density(x, y, z);
      const v = gridSample(x, y, z);
      let s1 = 0;
      if (v > 0.001) {
        const lx = LPX - x, ly = LPY - y, lz = LPZ - z, d2 = lx * lx + ly * ly + lz * lz, dl = Math.sqrt(d2);
        s1 = v * spot(-ly / dl) * hg((lx * dx + ly * dy + lz * dz) / dl) / (d2 + 0.25);
      }
      a1 += T * dens * s1 * ds;
      a0 += T * dens * ds;
      T *= Math.exp(-dens * ds * 0.8);
    }
  }
  out[0] = a0; out[1] = a1; out[2] = T;
}

// ---------------------------------------------------------------- travailleurs
if (!isMainThread) {
  W = workerData.W; H = workerData.H;
  CB = camBasis();
  const B = workerData.buf;
  const S0 = new Float32Array(B.s0), S1 = new Float32Array(B.s1), V = new Float32Array(B.v), DEP = new Float32Array(B.d);
  GRID = new Float32Array(B.grid);
  const CNT = new Int32Array(B.cnt);
  const dir = [0, 0, 0], vo = [0, 0, 0];
  const ts = [0, 0, 0, 0], ms = [0, 0, 0, 0], ps = new Float64Array(12), ns = new Float64Array(12), ds = new Float64Array(12);
  parentPort.on('message', job => {
    lc = Math.cos(job.angle * Math.PI / 180); ls = Math.sin(job.angle * Math.PI / 180);
    TT = job.T; LOOP = job.loop; OPEN = job.open;
    if (job.cmd === 'grid') {
      for (;;) { const iz = Atomics.add(CNT, 0, 1); if (iz >= GR.n) break; gridSlice(iz); }
    } else if (job.cmd === 'weapon') {
      // pas de repli SDF ici : une image melangeant maillage et SDF serait publiee marquee ; l'erreur arrete runAll
      MESH = job.model ? loadMesh(job.model, WLIST[job.weapon].name) : null;
      WEAPON = MESH ? -1 : job.weapon;  // maillage : la scene seule pour map(), l'arme par le BVH
      for (;;) {
        const row = Atomics.add(CNT, 1, 1); if (row >= H) break;
        for (let col = 0; col < W; col++) {
          const i = row * W + col;
          S0[i * 3] = S0[i * 3 + 1] = S0[i * 3 + 2] = S1[i * 3] = S1[i * 3 + 1] = S1[i * 3 + 2] = 0; DEP[i] = 0;
          rayDir(col + 0.5, row + 0.5, dir);
          const ox = CAM[0] - WC[0], oy = CAM[1] - WC[1], oz = CAM[2] - WC[2];
          const bq = ox * dir[0] + oy * dir[1] + oz * dir[2], cq = ox * ox + oy * oy + oz * oz - sq(WR + 0.03);
          if (bq * bq - cq < 0) continue;
          let cov = 0, r0 = 0, g0 = 0, b0 = 0, r1 = 0, g1 = 0, b1 = 0, th = -1, sh = 0;
          for (let s = 0; s < 4; s++) {
            rayDir(col + SUB[s][0], row + SUB[s][1], dir);
            let t = march(CAM[0], CAM[1], CAM[2], dir[0], dir[1], dir[2]), mm;
            if (MESH) {  // le maillage, s'il est devant la scene (la caisse peut le cacher)
              t = meshHit(MESH, CAM[0], CAM[1], CAM[2], dir[0], dir[1], dir[2], t > 0 ? t : 1e9, false);
              if (t <= 0) continue;
              mm = MESH.TM[HT];
              meshNormal(MESH, dir[0], dir[1], dir[2]);
            }
            if (t <= 0) continue;
            const x = CAM[0] + dir[0] * t, y = CAM[1] + dir[1] * t, z = CAM[2] + dir[2] * t;
            if (!MESH) {
              map(x, y, z, true);
              if (MAT < 6) continue;
              mm = MAT;
              normal(x, y, z);
            }
            shade(mm, x, y, z, NRM[0], NRM[1], NRM[2], dir[0], dir[1], dir[2], true);
            r0 += SH[0]; g0 += SH[1]; b0 += SH[2]; r1 += SH[3]; g1 += SH[4]; b1 += SH[5];
            cov++; th = t; sh = s;
          }
          if (!cov) continue;
          S0[i * 3] = r0 / cov; S0[i * 3 + 1] = g0 / cov; S0[i * 3 + 2] = b0 / cov;
          S1[i * 3] = r1 / cov; S1[i * 3 + 1] = g1 / cov; S1[i * 3 + 2] = b1 / cov;
          rayDir(col + SUB[sh][0], row + SUB[sh][1], dir);
          volume(CAM[0], CAM[1], CAM[2], dir[0], dir[1], dir[2], th, 0.5, vo);
          V[i * 3] = vo[0]; V[i * 3 + 1] = vo[1]; V[i * 3 + 2] = vo[2];
          DEP[i] = cov / 4;
        }
      }
      WEAPON = -1; MESH = null;
    } else {
      for (;;) {
        const row = Atomics.add(CNT, 1, 1); if (row >= H) break;
        for (let col = 0; col < W; col++) {
          for (let s = 0; s < 4; s++) {
            rayDir(col + SUB[s][0], row + SUB[s][1], dir);
            ds[s * 3] = dir[0]; ds[s * 3 + 1] = dir[1]; ds[s * 3 + 2] = dir[2];
            const t = march(CAM[0], CAM[1], CAM[2], dir[0], dir[1], dir[2]);
            ts[s] = t;
            if (t > 0) {
              const x = CAM[0] + dir[0] * t, y = CAM[1] + dir[1] * t, z = CAM[2] + dir[2] * t;
              map(x, y, z, true); ms[s] = MAT; normal(x, y, z);
              ps[s * 3] = x; ps[s * 3 + 1] = y; ps[s * 3 + 2] = z; ns[s * 3] = NRM[0]; ns[s * 3 + 1] = NRM[1]; ns[s * 3 + 2] = NRM[2];
            } else ms[s] = -1;
          }
          let same = true;
          for (let s = 1; s < 4 && same; s++) {
            if (ms[s] !== ms[0]) same = false;
            else if (ms[0] >= 0) {
              if (Math.abs(ts[s] - ts[0]) > 0.015 * ts[0]) same = false;
              else if (ns[s * 3] * ns[0] + ns[s * 3 + 1] * ns[1] + ns[s * 3 + 2] * ns[2] < 0.97) same = false;
            }
          }
          let r0 = 0, g0 = 0, b0 = 0, r1 = 0, g1 = 0, b1 = 0;
          const cnt = same ? 1 : 4;
          for (let s = 0; s < cnt; s++) {
            if (ms[s] < 0) continue;
            shade(ms[s], ps[s * 3], ps[s * 3 + 1], ps[s * 3 + 2], ns[s * 3], ns[s * 3 + 1], ns[s * 3 + 2], ds[s * 3], ds[s * 3 + 1], ds[s * 3 + 2], job.base);
            if (job.base) { r0 += SH[0]; g0 += SH[1]; b0 += SH[2]; }
            r1 += SH[3]; g1 += SH[4]; b1 += SH[5];
          }
          const i = row * W + col;
          S0[i * 3] = r0 / cnt; S0[i * 3 + 1] = g0 / cnt; S0[i * 3 + 2] = b0 / cnt;
          S1[i * 3] = r1 / cnt; S1[i * 3 + 1] = g1 / cnt; S1[i * 3 + 2] = b1 / cnt;
          // brume : un seul sous-echantillon par pixel, change d'un pixel a l'autre (le flou de profondeur lisse ensuite)
          const s = (col + row * 2) & 3;
          const jit = ((52.9829189 * ((0.06711056 * col + 0.00583715 * row) % 1)) % 1);
          volume(CAM[0], CAM[1], CAM[2], ds[s * 3], ds[s * 3 + 1], ds[s * 3 + 2], ts[s], jit, vo);
          V[i * 3] = vo[0]; V[i * 3 + 1] = vo[1]; V[i * 3 + 2] = vo[2];
          DEP[i] = ts[s] > 0 ? ts[s] : 30;
        }
      }
    }
    if (job.cmd === 'weapon') { MESHES.clear(); MESH = null; }  // chaque worker a son propre cache
    parentPort.postMessage('ok');
  });
  return;
}

// ---------------------------------------------------------------- programme principal
const args = process.argv.slice(2);
if (args[0] === '--list-weapons') { console.log(JSON.stringify(WLIST.map(w => [w.name, SIXNG[w.name]]))); process.exit(0); }  // tools\box-render\test\weapons-test.js
const OUT = args[0];
const opt = k => { const i = args.indexOf(k); return i >= 0 ? args[i + 1] : null; };
W = +(opt('--w') || 1280); H = +(opt('--h') || 720);
fs.mkdirSync(OUT, { recursive: true });
const N = W * H, G3 = GR.n ** 3;
const buf = {
  s0: new SharedArrayBuffer(N * 12), s1: new SharedArrayBuffer(N * 12), v: new SharedArrayBuffer(N * 12), d: new SharedArrayBuffer(N * 4),
  grid: new SharedArrayBuffer(G3 * 4), cnt: new SharedArrayBuffer(16),
};
const S0 = new Float32Array(buf.s0), S1 = new Float32Array(buf.s1), V = new Float32Array(buf.v), DEP = new Float32Array(buf.d);
const CNT = new Int32Array(buf.cnt);
const NW = Math.max(1, +opt('--workers') || os.cpus().length - 1);  // --workers 2 : rendu discret, jeu lance
const workers = Array.from({ length: NW }, () => new Worker(__filename, { workerData: { W, H, buf } }));
// un worker qui plante ou sort rejette la promesse (sinon on l'attendrait sans fin)
const runAll = job => Promise.all(workers.map(w => new Promise((res, rej) => {
  const done = () => { w.off('message', ok); w.off('error', fail); w.off('exit', fail); };
  const ok = m => { done(); res(m); };
  const fail = e => { done(); rej(e instanceof Error ? e : new Error(`worker sorti (code ${e})`)); };
  w.on('message', ok); w.on('error', fail); w.on('exit', fail); w.postMessage(job);
})));

// --- composition
const E0 = 1.7, E1 = 0.3, VOL1 = 42, HAZE0 = 0.12;
const aces = x => { const v = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14); return v < 0 ? 0 : v > 1 ? 1 : v; };
const srgb = x => x <= 0.0031308 ? 12.92 * x : 1.055 * Math.pow(x, 1 / 2.4) - 0.055;
function blurVolume() {  // flou 7x7 qui respecte la profondeur (lisse le bruit de la brume sans baver sur la caisse)
  const out = new Float32Array(N * 3), R = 3;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, dc = DEP[i];
    let w = 0, a = 0, b = 0, c = 0;
    for (let j = -R; j <= R; j++) {
      const yy = y + j; if (yy < 0 || yy >= H) continue;
      for (let k = -R; k <= R; k++) {
        const xx = x + k; if (xx < 0 || xx >= W) continue;
        const ii = yy * W + xx, dd = Math.abs(DEP[ii] - dc) / (0.02 * dc + 0.01);
        const ww = Math.exp(-(j * j + k * k) / 8 - dd * dd);
        w += ww; a += V[ii * 3] * ww; b += V[ii * 3 + 1] * ww; c += V[ii * 3 + 2] * ww;
      }
    }
    out[i * 3] = a / w; out[i * 3 + 1] = b / w; out[i * 3 + 2] = c / w;
  }
  return out;
}
function blur1(src, w, h, sigma) {  // flou gaussien separable d'une image RGB
  const R = Math.ceil(sigma * 2.5), k = [];
  let sum = 0; for (let i = -R; i <= R; i++) { const v = Math.exp(-i * i / (2 * sigma * sigma)); k.push(v); sum += v; }
  for (let i = 0; i < k.length; i++) k[i] /= sum;
  const tmp = new Float32Array(src.length), out = new Float32Array(src.length);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) {
    let a = 0; for (let i = -R; i <= R; i++) { const xx = Math.min(w - 1, Math.max(0, x + i)); a += src[(y * w + xx) * 3 + c] * k[i + R]; }
    tmp[(y * w + x) * 3 + c] = a;
  }
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) {
    let a = 0; for (let i = -R; i <= R; i++) { const yy = Math.min(h - 1, Math.max(0, y + i)); a += tmp[(yy * w + x) * 3 + c] * k[i + R]; }
    out[(y * w + x) * 3 + c] = a;
  }
  return out;
}
function bloom(img) {  // halo optique autour des zones tres lumineuses (quart de resolution)
  const w = W >> 2, h = H >> 2, small = new Float32Array(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) {
    let a = 0;
    for (let j = 0; j < 4; j++) for (let k = 0; k < 4; k++) a += Math.max(0, img[((y * 4 + j) * W + x * 4 + k) * 3 + c] - 0.55);
    small[(y * w + x) * 3 + c] = a / 16;
  }
  const b1 = blur1(small, w, h, 2.5), b2 = blur1(small, w, h, 9);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const fx = Math.min(w - 1.001, Math.max(0, x / 4 - 0.5)), fy = Math.min(h - 1.001, Math.max(0, y / 4 - 0.5));
    const ix = fx | 0, iy = fy | 0, ux = fx - ix, uy = fy - iy;
    for (let c = 0; c < 3; c++) {
      const s = (bb, xx, yy) => bb[(yy * w + xx) * 3 + c];
      const at = bb => (s(bb, ix, iy) * (1 - ux) + s(bb, ix + 1, iy) * ux) * (1 - uy) + (s(bb, ix, iy + 1) * (1 - ux) + s(bb, ix + 1, iy + 1) * ux) * uy;
      img[(y * W + x) * 3 + c] += 0.35 * at(b1) + 0.3 * at(b2);
    }
  }
}
function vignette(x, y) { const dx = (x / W - 0.5) * 1.6, dy = (y / H - 0.55) * 1.9; return 1 - 0.42 * Math.min(1, Math.pow(dx * dx + dy * dy, 1.1)); }
function encode(img, file, tag) {  // ACES + sRGB + tramage, puis PNG
  const px = Buffer.alloc(N * 3);
  let seed = 12345;
  const rnd = () => { seed = (Math.imul(seed, 1664525) + 1013904223) | 0; return (seed >>> 0) / 4294967296; };
  for (let i = 0; i < N; i++) for (let c = 0; c < 3; c++) {
    const v = srgb(aces(img[i * 3 + c])) * 255 + (rnd() + rnd() - 1);
    px[i * 3 + c] = v < 0 ? 0 : v > 255 ? 255 : Math.round(v);
  }
  writePng(file, W, H, px, 3, tag);
}
// Marqueur des images faites avec un modele de l'utilisateur (--models) : tools/make_release.py et
// make_readme_images.py refusent les PNG qui le portent, pour qu'aucun rendu d'un modele du jeu ne soit publie.
const USER_MODEL_TAG = 'leonida-undead:user-model';
function writePng(file, w, h, rgb, ch = 3, tag = null) {
  const raw = Buffer.alloc((w * ch + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w * ch + 1)] = 0; rgb.copy(raw, y * (w * ch + 1) + 1, y * w * ch, (y + 1) * w * ch); }
  const chunk = (type, data) => {
    const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
    const td = Buffer.concat([Buffer.from(type), data]);
    const crc = Buffer.alloc(4); crc.writeUInt32BE(zlib.crc32(td) >>> 0);
    return Buffer.concat([len, td, crc]);
  };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = ch === 4 ? 6 : 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr),
    ...(tag ? [chunk('tEXt', Buffer.from('Comment\0' + tag, 'latin1'))] : []), chunk('IDAT', zlib.deflateSync(raw, { level: 7 })), chunk('IEND', Buffer.alloc(0))]));
}
function compose(name, wantBase, testTint) {
  const Vb = blurVolume();
  const base = new Float32Array(N * 3), light = new Float32Array(N * 3);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, vg = vignette(x, y), tr = Vb[i * 3 + 2];
    for (let c = 0; c < 3; c++) {
      base[i * 3 + c] = (S0[i * 3 + c] * tr + Vb[i * 3] * HAZE0 * MOONC[c]) * E0 * vg;
      light[i * 3 + c] = (S1[i * 3 + c] * tr + Vb[i * 3 + 1] * VOL1) * E1 * vg;
    }
  }
  bloom(light);
  if (testTint && process.argv.includes('--layers')) { encode(base, path.join(OUT, name + '_base.png')); encode(light, path.join(OUT, name + '_light.png')); }
  if (testTint) {  // apercu direct : base + lumiere teintee
    const t = testTint, img = new Float32Array(N * 3);
    for (let i = 0; i < N * 3; i++) img[i] = base[i] + light[i] * t[i % 3];
    encode(img, path.join(OUT, name + '.png'));
    return;
  }
  if (wantBase) encode(base, path.join(OUT, 'base_' + name + '.png'));
  encode(light, path.join(OUT, 'light_' + name + '.png'));
}

function composeWeapon(name, tag) {
  const rgba = Buffer.alloc(N * 4), light = new Float32Array(N * 3);
  let seed = 777;
  const rnd = () => { seed = (Math.imul(seed, 1664525) + 1013904223) | 0; return (seed >>> 0) / 4294967296; };
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, a = DEP[i];
    if (!a) continue;
    const vg = vignette(x, y), tr = V[i * 3 + 2];
    for (let c = 0; c < 3; c++) {
      const b = (S0[i * 3 + c] * tr + V[i * 3] * HAZE0 * MOONC[c]) * E0 * vg;
      const v = srgb(aces(b)) * 255 + (rnd() + rnd() - 1);
      rgba[i * 4 + c] = v < 0 ? 0 : v > 255 ? 255 : Math.round(v);
      light[i * 3 + c] = (S1[i * 3 + c] * tr + V[i * 3 + 1] * VOL1) * E1 * vg * a;
    }
    rgba[i * 4 + 3] = Math.round(a * 255);
  }
  writePng(path.join(OUT, 'arme_' + name + '.png'), W, H, rgba, 4, tag);
  encode(light, path.join(OUT, 'arme_' + name + '_lum.png'), tag);
}
function project(x, y, z) {
  const cb = camBasis(), vx = x - CAM[0], vy = y - CAM[1], vz = z - CAM[2];
  const d = vx * cb.f[0] + vy * cb.f[1] + vz * cb.f[2];
  const px = (vx * cb.R[0] + vy * cb.R[1] + vz * cb.R[2]) / (d * cb.th * (W / H)), py = (vx * cb.U[0] + vy * cb.U[1] + vz * cb.U[2]) / (d * cb.th);
  return [+((px + 1) / 2).toFixed(4), +((1 - py) / 2).toFixed(4)];
}
function writeScene() {
  const sc = {
    rimFL: project(-BX, 2 * BY, BZ), rimFR: project(BX, 2 * BY, BZ), rimBL: project(-BX, 2 * BY, -BZ), rimBR: project(BX, 2 * BY, -BZ),
    weapon: project(WC[0], WC[1], WC[2]), beamTop: project(0, 2.4, 0), boxBottom: project(0, 0, BZ),
    weapons: WLIST.map(w => w.name),
  };
  fs.writeFileSync(path.join(OUT, 'scene.json'), JSON.stringify(sc, null, 1));
  fs.writeFileSync(path.join(OUT, 'scene.js'), 'window.SCENE = ' + JSON.stringify(sc) + ';\n');
}
function modelFor(name) {  // <dossier --models>/<nom>.obj s'il existe et se lit, sinon null (arme SDF)
  const dir = opt('--models');
  if (!dir) return null;
  const f = path.resolve(dir, name + '.obj');
  if (!fs.existsSync(f)) { console.log(`arme ${name} : pas de ${f}, arme SDF`); return null; }
  // un OBJ exporte par SixNG nomme son modele : refuse celui d'une autre arme (image != arme recue)
  const from = /^# SixNG Wavefront OBJ for (\S+)/.exec(fs.readFileSync(f, 'utf8').slice(0, 200));
  if (from && from[1] !== SIXNG[name]) { console.log(`arme ${name} : ${f} est ${from[1]}, attendu ${SIXNG[name]}, arme SDF`); return null; }
  try { loadMesh(f, name); return f; } catch (e) { console.log(`arme ${name} : ${f} illisible (${e.message}), arme SDF`); return null; }
}
async function weapon(k, angle) {
  const t0 = Date.now(), model = modelFor(WLIST[k].name);
  CNT[1] = 0; await runAll({ cmd: 'weapon', weapon: k, model, angle, T: 2.4, loop: -1, open: 1 });
  composeWeapon(WLIST[k].name, model ? USER_MODEL_TAG : null);
  MESHES.clear();
  console.log(`arme ${WLIST[k].name}${model ? ' (maillage)' : ''}  ${((Date.now() - t0) / 1000).toFixed(1)} s`);
}
async function frame(job, name, test) {
  const t0 = Date.now();
  if (job.newGrid) { CNT[0] = 0; await runAll({ ...job, cmd: 'grid' }); }
  CNT[1] = 0; await runAll({ ...job, cmd: 'render' });
  const t1 = Date.now();
  compose(name, job.base, test);
  console.log(`${name}  angle ${job.angle.toFixed(1)}  rendu ${((t1 - t0) / 1000).toFixed(1)} s  compo ${((Date.now() - t1) / 1000).toFixed(1)} s`);
}

(async () => {
  writeScene();
  if (args.includes('--grain')) {  // plaques de grain de pellicule (grains noirs et blancs, transparentes)
    let seed = 99;
    const rnd = () => { seed = (Math.imul(seed, 1664525) + 1013904223) | 0; return (seed >>> 0) / 4294967296; };
    for (let n = 0; n < 4; n++) {
      const w = 480, h = 270, px = Buffer.alloc(w * h * 4);
      for (let i = 0; i < w * h; i++) {
        const v = rnd(), white = v > 0.5, c = white ? 255 : 0;
        px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = c;
        px[i * 4 + 3] = Math.round(white ? (v - 0.5) * 2 * 12 : (0.5 - v) * 2 * 19);
      }
      writePng(path.join(OUT, 'grain_' + n + '.png'), w, h, px, 4);
    }
    for (const w of workers) w.terminate();
    return;
  }
  if (args.includes('--weapons')) {
    CNT[0] = 0; await runAll({ cmd: 'grid', angle: 100, T: 2.4, loop: -1, open: 1 });
    const only = opt('--only');
    for (let k = 0; k < WLIST.length; k++) if (!only || only.split(',').includes(WLIST[k].name)) await weapon(k, 100);
    for (const w of workers) w.terminate();
    return;
  }
  const test = opt('--test');
  if (test) {
    const [a, t] = test.split(',').map(Number);
    await frame({ angle: a, T: t, loop: -1, open: Math.min(1, a / 100), base: true, newGrid: true }, `test_${a}`, [0.78, 0.9, 1.0]);
  } else {
    const NO = 40, NL = 12, MAXA = 100;
    const only = opt('--only');  // ex. --only 39 : ne refait que ces images
    const pick = only ? new Set(only.split(',').map(Number)) : null;
    for (let k = 0; k < NO; k++) {
      if (pick && !pick.has(k)) continue;
      const angle = 0.6 + (MAXA - 0.6) * k / (NO - 1);
      await frame({ angle, T: k * 0.06, loop: -1, open: angle / MAXA, base: true, newGrid: true }, String(k).padStart(2, '0'));
    }
    if (!pick) for (let j = 0; j < NL; j++)
      await frame({ angle: MAXA, T: 2.4, loop: j / NL, open: 1, base: false, newGrid: j === 0 }, 'loop' + String(j).padStart(2, '0'));
  }
  for (const w of workers) w.terminate();
})().catch(e => { console.error('rendu interrompu :', e.message); for (const w of workers) w.terminate(); process.exitCode = 1; });
