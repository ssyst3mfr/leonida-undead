# py -X utf8 craie.py : turns the side views of craie/ into white chalk drawings, textures/decal_craie_01..11.png, and craie/planche.jpg
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from textures import noise, grain
#          model              width on the wall (m)
GUNS = {1: ('w_sg_girardi_01', 1.45), 2: ('w_sg_fortune_01', 1.30), 3: ('w_tr_wortham_02', 1.35), 4: ('duke_d', 1.35), 5: ('schl_a', 1.10), 6: ('wort_a', .80), 7: ('w_rv_scorpio_01', .80), 8: ('w_ar_kozlov_01', 1.30), 9: ('w_smg_zhangwu_01', .90), 10: ('w_me_knife_02', .85), 11: (None, .60)}
S = 2; PAD = 46                                      # drawn twice as large, then reduced
def blur(a, r): return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1')).filter(ImageFilter.GaussianBlur(r)), float) / 255
def grow(a, r): return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1')).filter(ImageFilter.MaxFilter(2 * r + 1)), float) / 255
def shrink(a, r): return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1')).filter(ImageFilter.MinFilter(2 * r + 1)), float) / 255
def tile(n, h, w): return np.tile(n, (h // n.shape[0] + 1, w // n.shape[1] + 1))[:h, :w]
def views(name):                                     # outline and inner lines, one pixel wide
    q = np.load(f'craie/{name}.npz'); z, n, i = q['z'], q['n'], q['id']; m = i > 0; H, W = m.shape
    if name.startswith('duke'):                      # the game keeps the magazine apart: a curved 30-round one is added under the well
        y, x = np.where(i > 0); k = W / 1400; im = Image.new('L', (W, H + 190)); D_ = MAG; d = ImageDraw.Draw(im); d.polygon(D_, fill=255); g = np.asarray(im) > 0
        m, z, n, i = [np.concatenate([a, np.zeros((190,) + a.shape[1:], a.dtype)]) for a in (m, z, n, i)]; g &= ~m; m = m | g; i = np.where(g, 9999, i); z = np.where(g, 0, z); n[g] = (0, 0, 1); H += 190
        ex = Image.new('L', (W, H)); d = ImageDraw.Draw(ex); (a, b, c, d4) = MAG[0], MAG[1], MAG[2], MAG[3]
        for t in (.33, .66): d.line([(p[0] * (1 - t) + r[0] * t, p[1] * (1 - t) + r[1] * t) for p, r in zip(MAG[:4], MAG[4:][::-1])], fill=255, width=2)
        extra = np.asarray(ex) > 0
    else: extra = np.zeros_like(m)
    z = np.where(m, z, z[m].min()); solid = shrink(grow(m.astype(float), 5), 5) > .5             # small teeth of the rails are closed: a hand would not draw them
    out = grow(solid, 1) - solid > .5; di = np.zeros_like(m); st = 2
    for ax in (0, 1):
        for s in (st,):
            r = lambda a: np.roll(a, s, ax); jump = np.abs(z - r(z)) > 5; crease = (n * r(n)).sum(-1) < .80; part = i != r(i); di |= (jump | crease | (part & (np.abs(z - r(z)) > 1.2))) & m & r(m)
    inn = di & (shrink(solid, 5) > .5); 
    # keep only lines that go somewhere: specks are dropped
    a = blur(inn, 5); inn = inn & (a > .16); return solid, out, inn | (extra & solid)
def grenade():
    W, H = 1000, 1240; o, l, f = [Image.new('L', (W, H)) for _ in range(3)]; O, L, F = map(ImageDraw.Draw, (o, l, f)); body = [(500 + 330 * np.sin(t) * (1 - .06 * np.cos(t)), 790 - 385 * np.cos(t)) for t in np.linspace(0, 2 * np.pi, 140)]
    neck = [(405, 440), (405, 330), (595, 330), (595, 440)]; cap = [(375, 330), (375, 215), (420, 180), (600, 180), (625, 215), (625, 330)]; spoon = [(560, 180), (720, 165), (800, 235), (905, 560), (925, 850), (890, 860), (862, 570), (765, 285), (700, 232), (625, 236)]
    for p in (body, neck, cap, spoon): F.polygon(p, fill=255)
    f = np.asarray(f) / 255.; out = (grow(f, 1) - f) > .5; line = lambda p, w=3: L.line(p, fill=255, width=w, joint='curve')
    line(neck[:1] + neck[1:2]); line(neck[2:]); line(cap + cap[:1]); line([(700, 232), (625, 236)]); line([(405, 380), (595, 380)]); line([(405, 420), (595, 420)])
    for y in (590, 720, 850, 980): h = 330 * np.sqrt(max(0, 1 - ((y - 790) / 385) ** 2)); line([(500 + h * np.cos(t), y + 34 * np.sin(t)) for t in np.linspace(.04, np.pi - .04, 40)])
    for k in (-.72, -.27, .27, .72): line([(500 + 330 * k * np.sin(t), 790 - 385 * np.cos(t)) for t in np.linspace(.38, np.pi - .30, 50)])
    ring = Image.new('L', (W, H)); R = ImageDraw.Draw(ring); R.ellipse([170, 170, 340, 340], outline=255, width=3); R.ellipse([192, 192, 318, 318], outline=255, width=3); R.line([(338, 262), (376, 262)], fill=255, width=5)
    out |= np.asarray(ring) > 0; return f > .5, out, (np.asarray(l) > 0) & (shrink(f, 4) > .5)
def chalk(k, name, wide):
    solid, out, inn = views(name) if name else grenade(); y, x = np.where(solid | out); box = (x.min(), y.min(), x.max() + 1, y.max() + 1); asp = (box[2] - box[0]) / (box[3] - box[1]); TW = 1024; w = TW * S - 2 * PAD * S; TH = int(np.ceil(((w / asp) + 2 * PAD * S) / S / 4) * 4)
    if TH > 1024: TH = 1024; w = int((TH * S - 2 * PAD * S) * asp); TW = int(np.ceil((w / S + 2 * PAD) / 4) * 4)
    H, W = TH * S, TW * S; h = int(w / asp); r = np.random.default_rng(100 + k)
    def fit(a, soft=1.0): c = Image.new('L', (W, H)); c.paste(Image.fromarray((a[box[1]:box[3], box[0]:box[2]] * 255).astype('u1')).resize((w, h), Image.LANCZOS), ((W - w) // 2, (H - h) // 2)); return np.asarray(c, float) / 255
    so, ou, il = fit(solid), fit(grow(out, 1)), fit(grow(inn, 1)); Y, X = np.mgrid[0:H, 0:W]; g = tile(grain(1024, 40 + k), H, W); g2 = tile(noise(1024, 90, 60 + k, 3), H, W)
    def stroke(a, width, wob, seed, press):          # the same line drawn by hand: wobble, pressure, grain of the wall
        dx, dy = [(tile(noise(1024, 5, seed + q, 2), H, W) - .5) * 2 * wob * S for q in (0, 1)]; a = a[np.clip(Y + dy, 0, H - 1).astype(int), np.clip(X + dx, 0, W - 1).astype(int)]
        a = blur(grow(a > .30, int(width)), 1.6); p = press * (.72 + .5 * tile(noise(1024, 9, seed + 7, 2), H, W)); tooth = np.clip(1.25 - 1.15 * g2 + .16 * g, 0, 1); return np.clip(a * p * tooth, 0, 1)
    A = np.maximum.reduce([stroke(ou, 7, 1.2, 200 + k, 1.9), stroke(ou, 3, 4.0, 300 + k, 1.0), stroke(il, 2, 1.4, 400 + k, 1.15)])
    u = (X * .62 + Y) / S; hatch = np.clip(1 - np.abs((u + 5 * noise(1024, 3, 500 + k, 2)[Y % 1024, X % 1024]) % 13 - 6.5) / 2.4, 0, 1) * (g2 < .62); inner = shrink(so, 7); A = np.maximum(A, inner * hatch * .30 * (.5 + tile(noise(1024, 3, 520 + k, 2), H, W)))
    dust = blur(np.maximum(ou, il * .5), 16 * S) * .30; A = 1 - (1 - A) * (1 - dust * (.6 + .5 * g2))
    rub = np.maximum(blur(grow(so, 12), 14 * S), inner) * (.42 + .22 * tile(noise(1024, 4, 540 + k, 3), H, W)); T_ = A + rub * (1 - A); C = A / np.maximum(T_, 1e-4)      # the wall around is dirty: white stands out even on pale paper
    C = np.asarray(Image.fromarray((np.clip(C, 0, 1) * 255).astype('u1')).resize((TW, TH), Image.LANCZOS), float)[..., None] / 255; a = np.asarray(Image.fromarray((np.clip(T_, 0, 1) * 255).astype('u1')).resize((TW, TH), Image.LANCZOS)); e = np.minimum.reduce([X[:TH, :TW], TW - 1 - X[:TH, :TW], Y[:TH, :TW], TH - 1 - Y[:TH, :TW]]); a = (a * np.clip(e / 14, 0, 1)).astype('u1')
    q = np.zeros((TH, TW, 4), 'u1'); q[..., :3] = np.array((250, 249, 244)) * C + np.array((38, 31, 14)) * (1 - C); q[..., 3] = a; Image.fromarray(q).save(f'textures/decal_craie_{k:02d}.png'); return round(wide * 1.2, 2), round(wide * 1.2 * TH / TW, 3)
MAG = [(632, 255), (638, 340), (658, 425), (694, 505), (786, 476), (754, 405), (734, 330), (722, 238)]
if __name__ == '__main__':
    import json, sys
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(6) as ex: f = {k: ex.submit(chalk, k, *v) for k, v in GUNS.items()}; SZ = {k: v.result() for k, v in f.items()}
    json.dump(SZ, open('craie/tailles.json', 'w')); print(SZ); wall = Image.open('textures/papier_jaune.png').convert('RGB').resize((640, 640)); s = Image.new('RGB', (4 * 640, 3 * 420)); [s.paste(wall, (i, j)) for i in range(0, 2560, 640) for j in range(0, 1260, 640)]; s = s.point(lambda v: int(v * .62))
    for i, k in enumerate(GUNS): im = Image.open(f'textures/decal_craie_{k:02d}.png'); im.thumbnail((620, 400), Image.LANCZOS); s.paste(im, (i % 4 * 640 + (640 - im.width) // 2, i // 4 * 420 + (420 - im.height) // 2), im)
    s.save('craie/planche.jpg', quality=92)
