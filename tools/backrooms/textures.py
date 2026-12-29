# Images of the backrooms map, all computed here (no third-party picture). py -X utf8 textures.py
import numpy as np, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from concurrent.futures import ThreadPoolExecutor
OUT = 'textures/'
def noise(n, cells, seed, oct=4, ax=(1, 1)):   # tileable value noise 0..1
    r = np.random.default_rng(seed); a = np.zeros((n, n)); w = 1; s = 0
    for o in range(oct):
        cx, cy = max(1, int(cells * ax[0]) << o), max(1, int(cells * ax[1]) << o)
        if cx > n // 2 or cy > n // 2: break
        g = r.random((cy, cx)); y = np.arange(n) * cy / n; x = np.arange(n) * cx / n
        yi, xi = y.astype(int), x.astype(int); fy, fx = y - yi, x - xi; fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
        A = g[yi % cy][:, xi % cx]; B = g[yi % cy][:, (xi + 1) % cx]; C = g[(yi + 1) % cy][:, xi % cx]; D = g[(yi + 1) % cy][:, (xi + 1) % cx]
        fy = fy[:, None]; a += w * ((A * (1 - fx) + B * fx) * (1 - fy) + (C * (1 - fx) + D * fx) * fy); s += w; w *= .55
    a /= s; return (a - a.min()) / (a.max() - a.min())
def grain(n, seed, blur=0):
    g = np.random.default_rng(seed).normal(0, 1, (n, n))
    if blur: 
        f = np.fft.fft2(g); k = np.fft.fftfreq(n); g = np.fft.ifft2(f * np.exp(-(k[:, None] ** 2 + k[None] ** 2) * (blur * n / 60) ** 2 * 20 / (n / 1024) ** 2)).real; g /= g.std()
    return g
def rgb(c, f): return np.array(c, float)[None, None] * f[..., None]
def save(name, a): Image.fromarray(np.clip(a, 0, 255).astype('uint8')).save(OUT + name + '.png')
def normal(name, h, k):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k
    n = np.dstack([-dx, dy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True); save(name + '_n', n * 127.5 + 127.5)
N = 1024
def aged(seed, amp=.10): return 1 - amp * noise(N, 3, seed, 5) - .03 * noise(N, 40, seed + 1, 3)

def chevron():        # arrow wallpaper of the lobby: 0.60 m wide, 4 columns
    n = N; y, x = np.mgrid[0:n, 0:n]; cw = n // 4; col = x // cw; u = (x % cw) / cw - .5; ph = n // 4
    v = ((y + (col % 2) * ph // 2 + np.abs(u) * ph * .95) % ph) / ph
    line = lambda c, w: np.clip(1 - np.abs(v - c) / w, 0, 1) ** .6
    m = np.maximum.reduce([line(.10, .055), line(.26, .045) * .8, line(.40, .035) * .6]) * (np.abs(u) < .43)
    stem = np.clip(1 - np.abs(u) / .035, 0, 1) * .75 * (v > .45); edge = np.clip(1 - (0.5 - np.abs(u)) / .03, 0, 1) * .55
    m = np.maximum.reduce([m, stem, edge]); f = aged(3) + .012 * grain(n, 5)
    a = rgb((170, 158, 70), f) * (1 - m[..., None] * .8) + rgb((222, 210, 136), f) * m[..., None] * .8; save('papier_chevron', a); normal('papier_chevron', m * .5 + grain(n, 6) * .05, 1.2)
def stripes():        # fine stripes of the half-wall area
    n = N; x = np.arange(n); s = (.5 + .5 * np.sin(x / n * 2 * np.pi * 24)) ** 3; s = np.tile(s, (n, 1)); d = ((x // (n // 8)) % 2)[None].repeat(n, 0)
    f = aged(11) * (1 - .055 * s - .03 * d) + .01 * grain(n, 12); save('papier_raye', rgb((204, 180, 96), f)); normal('papier_raye', s * .3 + grain(n, 13) * .05, 1)
def plain():          # old mono-yellow paper of the corridors
    n = N; fib = noise(n, 6, 21, 5, (8, 1)); f = aged(22, .16) - .05 * fib + .014 * grain(n, 23); save('papier_jaune', rgb((200, 170, 68), f)); normal('papier_jaune', fib * .5 + grain(n, 24) * .06, 1)
def pale():
    n = N; f = aged(31, .07) + .008 * grain(n, 32); save('papier_pale', rgb((222, 203, 126), f)); normal('papier_pale', grain(n, 33) * .06, 1)
def carpet(name, c, seed):
    n = N; g = grain(n, seed); g2 = grain(n, seed + 1); loop = noise(n, 128, seed + 2, 2); f = .93 - .17 * noise(n, 4, seed + 3, 5) + .10 * (loop - .5) + .035 * g + .02 * g2
    a = rgb(c, f); a[..., 0] += 5 * (noise(n, 90, seed + 4, 2) - .5); save(name, a); normal(name, loop + g * .12, 1.6)
def ceiling():        # 2 x 2 panels of 0.60 m
    n = N; p = n // 2; y, x = np.mgrid[0:n, 0:n]; e = np.minimum.reduce([x % p, p - 1 - x % p, y % p, p - 1 - y % p]); r = np.random.default_rng(41)
    f = .97 - .07 * noise(n, 4, 42, 4) + .02 * grain(n, 43); 
    for i in range(2):
        for j in range(2): f[i * p:(i + 1) * p, j * p:(j + 1) * p] *= r.uniform(.95, 1.02)
    pores = noise(n, 200, 44, 1) > .86; f = f * (1 - .16 * pores); a = rgb((224, 208, 160), f); bar = e < 9; a[bar] = np.array((168, 140, 88)) * (1 - .15 * (e[bar] < 2))[:, None]
    lip = (e >= 9) & (e < 13); a[lip] *= .72; save('plafond', a); normal('plafond', np.where(bar, 1.0, np.where(lip, 0, .6)) - pores * .12, 1.4)
def tiles(name, c, joint, seed, k=16):
    n = N; p = n // k; y, x = np.mgrid[0:n, 0:n]; e = np.minimum.reduce([x % p, p - 1 - x % p, y % p, p - 1 - y % p]); r = np.random.default_rng(seed)
    t = np.kron(r.uniform(.95, 1.03, (k, k)), np.ones((p, p))); f = t * (1 - .05 * noise(n, 3, seed + 1, 4)); a = rgb(c, f); j = e < 2; a[j] = np.array(joint) * (.9 + .1 * noise(n, 8, seed + 2)[j])[:, None]
    save(name, a); normal(name, np.clip(e, 0, 5) / 5., 1.6)
def wood(name, c, seed, dark=.35):
    n = 512; y, x = np.mgrid[0:n, 0:n] / n; w = noise(n, 2, seed, 4, (3, 1)); g = .5 + .5 * np.sin((x * 14 + w * 5) * 2 * np.pi); fi = noise(n, 24, seed + 1, 3, (4, .25))
    f = 1 - dark * .45 * g - dark * .6 * fi; save(name, rgb(c, f))
def cloth(name, c, seed, floral=False):
    n = 512; y, x = np.mgrid[0:n, 0:n]; f = .95 + .05 * ((x // 4 + y // 4) % 2) - .10 * noise(n, 5, seed, 4) + .03 * grain(n, seed + 1); a = rgb(c, f)
    if floral:
        im = Image.new('L', (n, n), 0); d = ImageDraw.Draw(im); r = np.random.default_rng(seed)
        for i in range(26):
            cx, cy, s = r.integers(0, n), r.integers(0, n), r.integers(14, 30)
            for ox in (-n, 0, n):
                for oy in (-n, 0, n):
                    for q in range(6): t = q * 1.047 + i; X, Y = cx + ox + s * np.cos(t), cy + oy + s * np.sin(t); d.ellipse([X - s * .5, Y - s * .5, X + s * .5, Y + s * .5], fill=150)
                    d.ellipse([cx + ox - s * .3, cy + oy - s * .3, cx + ox + s * .3, cy + oy + s * .3], fill=255)
        m = np.asarray(im)[..., None] / 255.; a = a * (1 - m * .6) + np.array((196, 140, 92)) * m * .6
    save(name, a)
def concrete():
    n = N; f = 1 - .25 * noise(n, 3, 71, 6) - .10 * (noise(n, 60, 72, 2) > .8) + .02 * grain(n, 73); y, x = np.mgrid[0:n, 0:n]; j = (x % 512 < 3) | (y % 512 < 3); f[j] *= .6; a = rgb((128, 126, 120), f); save('beton', a); normal('beton', noise(n, 60, 72, 2) * .4 - j * .6, 1.2)
def portal():   # what is seen through the threshold: our own render of the long corridor
    im = Image.open('nord_source.jpg').convert('RGB').crop((190, 0, 730, 540)).resize((512, 512)).filter(ImageFilter.GaussianBlur(2)); a = np.asarray(im).astype(float); y, x = np.mgrid[0:512, 0:512] / 512 - .5; g = np.clip(1 - np.hypot(x, y) * 1.5, 0, 1)[..., None]; save('portail', a * 1.7 + g * np.array((120, 110, 70)))
def small():
    n = 256; f = 1 - .10 * noise(n, 4, 81, 4); g = grain(n, 82) * .015
    for name, c in dict(plinthe=(232, 224, 200), plinthe_brune=(120, 86, 38), metal=(150, 152, 156), acier_sombre=(62, 64, 68), plastique=(196, 186, 158), plastique_noir=(34, 34, 36), cable=(20, 20, 22), carton=(158, 118, 72), papier=(226, 222, 208), blanc=(236, 234, 228), rouge=(176, 34, 30), vert=(52, 118, 66), rose=(214, 116, 150), bleu=(58, 98, 170), jaune_vif=(230, 186, 40), vide=(6, 6, 7), laiton=(168, 132, 62), plante=(54, 88, 40), matelas=(200, 190, 168)).items(): save(name, rgb(c, f + g))
    y, x = np.mgrid[0:n, 0:n]; s = ((x + y) // 32) % 2; a = np.where(s[..., None], np.array((214, 168, 30)), np.array((26, 26, 26))) * f[..., None]; save('danger', a)
    a = np.full((n, n, 3), 250.); a *= (1 - .04 * ((x % 16 < 2) | (y % 16 < 2)))[..., None]; a[..., 2] *= .96; save('neon', a); save('neon_mort', a * .42)
    a = np.zeros((n, n, 3)); a[..., 1] = 60 + 40 * (y % 4 < 2); r = np.random.default_rng(5); im = Image.fromarray(a.astype('uint8')); d = ImageDraw.Draw(im)
    for q in range(14): d.text((14, 12 + q * 16), ''.join(r.choice(list('0123456789ABCDEF  ')) for _ in range(32)), fill=(120, 255, 150))
    im.save(OUT + 'ecran.png'); a = np.random.default_rng(6).integers(20, 200, (n // 2, n // 2)); save('neige', np.dstack([np.kron(a, np.ones((2, 2)))] * 3))
    im = Image.new('RGB', (n, n), (228, 220, 196)); d = ImageDraw.Draw(im); d.ellipse([10, 10, 246, 246], outline=(60, 40, 20), width=8)
    for h in range(12): t = h * np.pi / 6; d.line([128 + 95 * np.sin(t), 128 - 95 * np.cos(t), 128 + 110 * np.sin(t), 128 - 110 * np.cos(t)], fill=(30, 20, 10), width=6)
    d.line([128, 128, 128 + 60 * np.sin(2.2), 128 - 60 * np.cos(2.2)], fill=(20, 15, 10), width=8); d.line([128, 128, 128 + 88 * np.sin(5.3), 128 - 88 * np.cos(5.3)], fill=(20, 15, 10), width=5); im.save(OUT + 'horloge.png')
    im = Image.new('RGB', (512, 256), (20, 110, 58)); d = ImageDraw.Draw(im); d.text((256, 128), 'EXIT', fill=(240, 250, 240), font=ImageFont.truetype('arialbd.ttf', 170), anchor='mm'); im.save(OUT + 'exit.png')
# ---- decals (alpha) ----
def decal(name, c, a): h, w = a.shape; Image.fromarray(np.dstack([np.broadcast_to(np.array(c, float), (h, w, 3)) if np.ndim(c) == 1 else c, np.clip(a, 0, 1) * 255]).astype('uint8'), 'RGBA').save(OUT + 'decal_' + name + '.png')
def decals():
    n = 512; y, x = np.mgrid[0:n, 0:n] / n - .5; r = np.hypot(x, y)
    for i in range(3):
        k = noise(n, 5, 90 + i, 5); rr = r + (k - .5) * .28; body = np.clip((.36 - rr) * 9, 0, 1); ring = np.clip(1 - np.abs(rr - .33) / .03, 0, 1); decal('tache%d' % i, (74, 50, 18), (body * (.22 + .25 * k) + ring * .45) * (r < .49))
    k = noise(n, 4, 95, 5); run = noise(n, 14, 96, 4, (3, .15)); a = np.clip(1.1 - (y + .5) * (1.0 + 1.6 * run), 0, 1) * np.clip((.5 - np.abs(x)) * 6, 0, 1); decal('coulure', (70, 46, 14), a * (.25 + .5 * run) * .8)
    k = noise(n, 9, 97, 5); a = np.clip((k - .52) * 5, 0, 1) * np.clip((.48 - r) * 5, 0, 1); decal('moisi', (28, 32, 18), a * .75)
    g = np.linspace(0, 1, 128)[:, None].repeat(32, 1) ** 2.3; decal('ombre', (10, 8, 2), g * .80)
    q = np.clip(1 - np.maximum(0, np.hypot(np.maximum(np.abs(x) - .30, 0), np.maximum(np.abs(y) - .30, 0)) / .20), 0, 1) ** 1.4; decal('ombre_ronde', (10, 8, 2), q * .78)
    im = Image.new('L', (512, 1126), 0); dr = ImageDraw.Draw(im); P_ = lambda *p, w=30: (dr.line(p, fill=255, width=w, joint='curve'), [dr.ellipse((a - w / 2, b - w / 2, a + w / 2, b + w / 2), fill=255) for a, b in p])   # too tall, too thin
    dr.ellipse((222, 40, 292, 150), fill=255); P_((257, 140), (258, 200), w=26); dr.polygon([(196, 206), (322, 200), (300, 420), (290, 600), (226, 600), (214, 420)], fill=255); P_((200, 214), (168, 440), (176, 700), w=24); P_((316, 210), (352, 430), (338, 716), w=24); P_((240, 590), (232, 840), (226, 1112), w=36); P_((276, 590), (288, 840), (290, 1112), w=36)
    for a, b, c_ in ((176, 700, -1), (338, 716, 1)): [P_((a, b), (a + c_ * (i_ * 9 - 6), b + 74 - abs(i_ - 1) * 10), w=8) for i_ in range(4)]
    decal('silhouette', (6, 5, 3), np.asarray(im.filter(ImageFilter.GaussianBlur(5))) / 255. * .97)
    # light caustics of the pool
    a = 1 - np.abs(noise(n, 5, 101, 3) - .5) * 2; b = 1 - np.abs(noise(n, 7, 102, 3) - .5) * 2; c = np.clip((np.maximum(a, b) - .90) * 10, 0, 1); decal('caustique', (255, 252, 226), c * np.clip((.5 - np.abs(y)) * 5, 0, 1) * np.clip((.5 - np.abs(x)) * 5, 0, 1) * .75)
    k = noise(n, 3, 105, 5, (1, 2)); a = np.clip((k - .45) * 4, 0, 1) * np.clip((.5 - np.abs(y)) * 4, 0, 1) * np.clip((.5 - np.abs(x)) * 4, 0, 1); decal('soleil', (255, 246, 214), np.clip(a * 1.2, 0, .95))
    def text(name, t, size, w=1024, h=512, col=(36, 26, 14), font='segoepr.ttf', rough=.8):
        im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im); d.multiline_text((w / 2, h / 2), t, fill=255, font=ImageFont.truetype(font, size), anchor='mm', align='center', spacing=6); m = np.asarray(im.filter(ImageFilter.GaussianBlur(1.2))) / 255.
        nn = noise(1024, 60, hash(t) % 999 if False else len(t), 3)[:h, :w]; decal(name, col, m * np.clip(1.5 - rough * nn, 0, 1))
    text('ecrit1', "IT'S NOT\nAN EXIT", 170); text('ecrit2', "THE LIGHTS\nARE LISTENING", 120); text('ecrit3', 'NO CLIP', 210, h=256); text('ecrit4', 'I WALKED FOR 6 DAYS', 70, h=256)
    text('fleche', '\u2192', 420, 512, 512, font='seguisym.ttf'); text('zone', 'THRESHOLD\nLEVEL 0', 150, col=(232, 226, 206), font='arialbd.ttf'); text('fun', 'LEVEL  FUN  =)', 130, h=256, col=(190, 40, 60), font='comicbd.ttf', rough=.3); text('sourire', '=)', 380, 512, 512, col=(170, 30, 40), font='segoepr.ttf')
    im = Image.new('L', (256, 256), 0); d = ImageDraw.Draw(im); r_ = np.random.default_rng(3)
    for q in range(48): t = q * .41; d.line([10 + q * 5, 60 + (q // 5 % 3) * 60, 13 + q * 5, 100 + (q // 5 % 3) * 60], fill=255, width=2)
    decal('batons', (40, 30, 20), np.asarray(im) / 255. * .85)
    im = Image.new('RGBA', (512, 512), (0, 0, 0, 0)); d = ImageDraw.Draw(im); cs = [(220, 50, 60), (60, 120, 220), (250, 200, 40), (70, 180, 90), (230, 120, 180)]
    for q in range(260): X, Y = np.clip(r_.normal(256, 105, 2), 8, 500); d.regular_polygon((X, Y, 5), 4, int(r_.integers(0, 90)), fill=cs[q % 5] + (255,))
    im.save(OUT + 'decal_confettis.png')
jobs = [chevron, stripes, plain, pale, lambda: carpet('moquette', (182, 150, 88), 51), lambda: carpet('moquette_pale', (198, 178, 118), 61), ceiling, lambda: tiles('carrelage', (232, 230, 218), (166, 164, 152), 65), lambda: tiles('carrelage_bleu', (62, 158, 150), (120, 176, 168), 66), lambda: wood('bois', (128, 72, 34), 75), lambda: wood('bois_rouge', (142, 66, 36), 76, .25), lambda: wood('bois_clair', (178, 132, 80), 77), lambda: cloth('tissu_bleu', (88, 104, 112), 83), lambda: cloth('tissu_brun', (122, 88, 56), 84), lambda: cloth('tissu_fleuri', (150, 128, 84), 85, True), lambda: cloth('tissu_vert', (92, 98, 58), 86), concrete, small, portal, decals]
if __name__ == '__main__':
    with ThreadPoolExecutor(8) as ex: [f.result() for f in [ex.submit(j) for j in jobs]]
    import glob; F = sorted(glob.glob(OUT + '*.png')); s = Image.new('RGB', (10 * 180, (len(F) + 9) // 10 * 180), (90, 110, 130))
    for i, f in enumerate(F): im = Image.open(f).convert('RGBA'); im.thumbnail((176, 176)); s.paste(im, (i % 10 * 180, i // 10 * 180), im)
    s.save('planche.jpg', quality=88); print(len(F), 'images')
