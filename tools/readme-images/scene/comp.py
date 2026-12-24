# Compose les rendus de scene.py : ciel, lune de sang, brume par profondeur, braises, halo, etalonnage.  py comp.py <vue> <entree.npz> <sortie.png>
import sys, numpy as np
from PIL import Image, ImageFilter
view, src, dst = sys.argv[1:4]
d = np.load(src); rgb = d['rgb'].astype(np.float32); al = np.clip(d['a'].astype(np.float32), 0, 1); mist = d['mist'].astype(np.float32); mx, my = d['moon']; H, W = al.shape
hero = view in ('hero', 'squad'); rng = np.random.default_rng(5); yy, xx = np.mgrid[0:H, 0:W].astype(np.float32); u = xx / H; v = yy / H; mu, mv = mx * W / H, my
def blur(a, s):
    if s < .4: return a
    k = max(1, int(s / 4)); h, w = a.shape[:2]; b = a
    if k > 1: b = np.asarray(Image.fromarray(a.astype(np.float32)).resize((w // k, h // k), Image.BOX))
    r = int(3 * s / k) + 1; g = np.exp(-np.arange(-r, r + 1) ** 2 / (2 * (s / k) ** 2)); g = (g / g.sum()).astype(np.float32)
    for ax in (0, 1):
        p = np.pad(b, [(r, r) if i == ax else (0, 0) for i in (0, 1)], mode='edge'); b = sum(g[i] * np.take(p, range(i, i + b.shape[ax]), axis=ax) for i in range(2 * r + 1))
    return np.asarray(Image.fromarray(b.astype(np.float32)).resize((w, h), Image.BICUBIC)) if k > 1 else b
def fbm(sx, sy, oct=6, seed=0, rough=.55):
    r = np.random.default_rng(seed); out = np.zeros((H, W), np.float32); amp = tot = 1.0; tot = 0
    for o in range(oct):
        nx, ny = max(2, int(sx * 2 ** o)) + 3, max(2, int(sy * 2 ** o)) + 3
        if nx > W: break
        out += amp * np.asarray(Image.fromarray(r.random((ny, nx), np.float32)).resize((W, H), Image.BICUBIC)); tot += amp; amp *= rough
    return out / tot
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
C = lambda *c: np.array(c, np.float32)
r = np.hypot(u - mu, v - mv)
if hero:
    R0 = .33 if view == 'hero' else .3
    sky = C(.012, .003, .004) + np.exp(-r / .16)[..., None] * C(1.0, .1, .03) * .34 + np.exp(-r / .5)[..., None] * C(.55, .04, .02) * .36 + np.exp(-((v - .78) / .16) ** 2)[..., None] * C(.2, .02, .01) * .5
    cl = fbm(5, 7, 7, 3); cl2 = fbm(9, 16, 6, 8); band = ss(.47, .7, cl * .65 + cl2 * .35)
    sky = sky * (1 - .62 * band[..., None]) + band[..., None] * np.exp(-r / .33)[..., None] * C(.75, .085, .03) * .34
    # lune : mers sombres, crateres, bord assombri
    lx, ly = (u - mu) / R0, (v - mv) / R0; rr = np.hypot(lx, ly); disc = ss(1.004, .992, rr); z = np.sqrt(np.clip(1 - rr ** 2, 0, 1))
    n1 = fbm(W / H * 5, 5, 7, 21, .6); n2 = fbm(W / H * 16, 16, 6, 22, .62); maria = ss(.44, .6, n1); tex = 1 - .6 * maria - .8 * (n2 - .5)
    cr = np.zeros((H, W), np.float32); q = np.random.default_rng(9)
    for i in range(210):
        a, rad = q.uniform(0, 2 * np.pi), np.sqrt(q.random()) * .97; cx, cy = rad * np.cos(a), rad * np.sin(a); s = .006 + .05 * q.random() ** 5; sq = np.sqrt(max(.08, 1 - rad ** 2))
        x0, x1 = int(((cx - s * 2) * R0 + mu) * H), int(((cx + s * 2) * R0 + mu) * H) + 1; y0, y1 = int(((cy - s * 2) * R0 + mv) * H), int(((cy + s * 2) * R0 + mv) * H) + 1
        if x0 < 0 or y0 < 0 or x1 >= W or y1 >= H: continue
        dx, dy = lx[y0:y1, x0:x1] - cx, ly[y0:y1, x0:x1] - cy; ra = (dx * np.cos(a) + dy * np.sin(a)) / sq; tb = -dx * np.sin(a) + dy * np.cos(a); k = np.hypot(ra, tb) / s
        cr[y0:y1, x0:x1] += np.exp(-((k - 1) / .2) ** 2) * .1 - ss(1, .5, k) * .1 + (ra / s) * ss(1.05, .7, k) * .08
    lum = np.clip(tex + cr, .05, 1.6) * (.38 + .62 * z ** .55); moon = lum[..., None] ** 1.7 * (C(.86, .115, .04) + C(.2, .13, .07) * np.clip(lum[..., None] - .62, 0, 1))
    veil = np.clip(ss(.46, .72, fbm(4, 13, 6, 31)) * .5 + ss(.1, .24, v - mv) * .55, 0, .85); sky = sky * (1 - disc[..., None]) + disc[..., None] * (moon * (1 - veil[..., None]) + sky * veil[..., None] * 1.3)
    fogc = C(.02, .004, .004) + np.exp(-r / .34)[..., None] * C(.85, .09, .03) * .5 + np.exp(-r / .75)[..., None] * C(.36, .03, .016) * .3; dens, lo = .0165, 13
else:
    lit = view == 'street_on'; hz = .6
    sky = C(.008, .011, .02) + np.exp(-r / .22)[..., None] * C(.35, .5, .85) * .2 + np.exp(-((v - hz) / .2) ** 2)[..., None] * (C(.42, .17, .1) * .32 if lit else C(.04, .06, .1) * .3)
    cl = ss(.48, .72, fbm(6, 9, 7, 3)); sky = sky * (1 - .4 * cl[..., None]) + cl[..., None] * (C(.05, .035, .04) if lit else C(.02, .026, .04)) * .8
    R0 = .04; lx, ly = (u - mu) / R0, (v - mv) / R0; rr = np.hypot(lx, ly); disc = ss(1.03, .96, rr); t = 1 - .5 * ss(.42, .62, fbm(W / H * 22, 22, 5, 5)); sky = sky * (1 - disc[..., None]) + disc[..., None] * t[..., None] * C(.95, 1.0, 1.1) * 1.3
    st = (rng.random((H, W)) > .99985).astype(np.float32) * (v < .5) * rng.random((H, W)); sky += blur(st, .7)[..., None] * 1.6 * (1 - cl[..., None])
    fogc = (C(.2, .085, .055) if lit else C(.017, .024, .038)) * .55 + np.exp(-((v - hz) / .16) ** 2)[..., None] * (C(.4, .16, .09) * .42 if lit else C(.03, .042, .065) * .5) + np.exp(-r / .4)[..., None] * C(.05, .08, .14) * .4; dens, lo = (.0125 if lit else .017), 8
# brume : profondeur lissee sur les bords (passe Mist), plus des nappes au sol a plusieurs distances
m = np.clip((mist - (1 - al)) / np.maximum(al, 1e-3), 0, 1) * 200; f = 1 - np.exp(-dens * np.maximum(m - lo, 0))
geo = rgb / np.maximum(al, 1e-3)[..., None]; pk = geo.max(-1, keepdims=True); geo = geo / (1 + np.maximum(0, pk - .5) * (1.15 if hero else .5)); geo = geo * (np.array([1, .72, .6], np.float32) if hero else 1); out = geo * (1 - f[..., None]) + fogc * f[..., None]; out = out * al[..., None] + sky * (1 - al[..., None])
hz = .79 if hero else .6
for i, dd in enumerate((70, 46, 30, 20, 13)):
    n = ss(.4, .78, fbm(3 + i * 1.4, 9 + i * 3, 6, 50 + i)); prof = np.exp(-((v - (hz + .012 + .11 / (dd / 13))) / (.05 + .75 / dd)) ** 2); far = al * ss(dd * .92, dd * 1.12, m) + (1 - al)
    w = np.clip(n * prof * far * (.5 if hero else .2), 0, 1)[..., None]; out = out * (1 - w) + fogc * (1.35 if hero else 1.25) * w
# rayons de la lune a travers les silhouettes
if hero:
    src_ = np.where(al[..., None] > .5, 0, np.clip(sky - .12, 0, 1.4)); k = 4; sm = np.asarray(Image.fromarray((np.clip(src_[..., 0], 0, 1.4) / 1.4 * 255).astype(np.uint8)).resize((W // k, H // k), Image.BILINEAR), np.float32) / 255
    Y, X = np.mgrid[0:sm.shape[0], 0:sm.shape[1]].astype(np.float32); acc = np.zeros_like(sm); cx, cy = mu * H / k, mv * H / k
    for i in range(48):
        t = 1 - i / 48 * .72; a = np.clip(cx + (X - cx) * t, 0, sm.shape[1] - 1).astype(int); b = np.clip(cy + (Y - cy) * t, 0, sm.shape[0] - 1).astype(int); acc += sm[b, a] * .965 ** i
    ray = np.asarray(Image.fromarray(acc / 24).resize((W, H), Image.BICUBIC)); out += np.clip(ray, 0, 2)[..., None] * C(.55, .075, .025) * .34
# braises / poussiere
def sparks(n, smin, smax, col, power, ymin=0, ymax=1):
    global out
    for lay, (s, share) in enumerate(((smin, .7), ((smin + smax) / 2, .22), (smax, .08))):
        im = np.zeros((H, W), np.float32)
        for _ in range(int(n * share)):
            x, y = rng.integers(2, W - 3), rng.integers(int(ymin * H), int(ymax * H) - 3); im[y:y + 2, x:x + 2] += rng.random() ** 2 * 1.4 + .15
        e = blur(im, s * H / 1000); out += (e / max(e.max(), 1e-6))[..., None] * C(*col) * power
if hero: sparks(150, .8, 2.6, (1.5, .34, .07), .85, .3, 1); sparks(60, .8, 2.0, (1.5, .34, .07), .6, 0, .4)
else: sparks(60, .7, 1.8, (.7, .6, .5), .12)
# halo optique
hi = np.clip(out - (.55 if hero else .6), 0, 6); gl = sum(np.stack([blur(hi[..., c], s * H / 1000) for c in range(3)], -1) * w for s, w in ((7, .32), (26, .22), (80, .16))); out = out + gl
# etalonnage
out = np.clip(out, 0, None) * (1.32 if hero else 1.55 if view == 'street_on' else 1.75); out = (out * (2.51 * out + .03)) / (out * (2.43 * out + .59) + .14); out = np.clip(out, 0, 1) ** (1 / 2.2)
vg = 1 - (.5 if hero else .42) * np.clip(((xx / W - .5) * 1.75) ** 2 + ((yy / H - .52) * 1.45) ** 2, 0, 1.3) ** 1.25; out *= vg[..., None]
out += (blur(rng.normal(0, 1, (H, W)).astype(np.float32), .6) * .016)[..., None] * (1 - out * .6)
Image.fromarray((np.clip(out, 0, 1) * 255 + .5).astype(np.uint8)).save(dst, quality=95, subsampling=0); print(dst, W, H, 'lune', mx, my)
