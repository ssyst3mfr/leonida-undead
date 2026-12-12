# Images de la page GitHub, faites a partir des vrais rendus de la boite (assets\boite, tools\box-render\render.js)
# et du meme deroule que l'animation du jeu (src\zombie.cpp : lidAngle, intensite, teintes de rarete).
# Usage : py tools\make_readme_images.py   ->  docs\images\*.png / *.gif
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BOX = os.path.join(ROOT, 'assets', 'boite')
OUT = os.path.join(ROOT, 'docs', 'images')
os.makedirs(OUT, exist_ok=True)
FONTS = 'C:/Windows/Fonts/'
_cache = {}


def img(name):
    if name not in _cache:
        if b'leonida-undead:user-model' in open(os.path.join(BOX, name), 'rb').read():
            raise SystemExit(name + ' : rendu avec un modele du jeu (render.js --models), interdit sur la page publique')
        _cache[name] =np.asarray(Image.open(os.path.join(BOX, name)).convert('RGBA'), dtype=np.float32) / 255.0
    return _cache[name]


def font(kind, size):
    if kind == 'impact':
        return ImageFont.truetype(FONTS + 'impact.ttf', size)
    if kind == 'georgia':
        return ImageFont.truetype(FONTS + 'georgia.ttf', size)
    f = ImageFont.truetype(FONTS + 'bahnschrift.ttf', size)
    f.set_variation_by_name(kind)  # 'Light', 'SemiBold SemiCondensed', 'Bold Condensed'...
    return f


COLD = (0.8, 0.9, 1.0)
TIER_LIGHT = [(0.86, 0.9, 0.95), (0.5, 0.86, 1.0), (0.74, 0.5, 1.0), (1.0, 0.26, 0.16)]
TIER_TEXT = ['#c9c4b8', '#7fc4dd', '#a98ad8', '#d2463a']
TIER_NAME = ['ORDINAIRE', 'RARE', 'MAUDITE', 'DÉMONIAQUE']
MODELS = ['pistolet', 'revolver', 'pm', 'pompe', 'assaut', 'precision', 'mitrailleuse', 'roquettes']


def scene(angle, tint, inten, weapon=None, walpha=1.0, wdy=0.0, loop=None):
    """Compose une image comme le jeu : base (lune) + lumiere de la boite ajoutee, teintee ; arme flottante."""
    k = (angle - 0.6) / 99.4 * 39
    a = int(min(38, max(0, math.floor(k))))
    f = min(1.0, max(0.0, k - a))
    base = img('base_%02d.png' % a)[..., :3] * (1 - f) + img('base_%02d.png' % (a + 1))[..., :3] * f
    if loop is not None:
        la = int(loop) % 12
        lf = loop - math.floor(loop)
        light = img('light_loop%02d.png' % la)[..., :3] * (1 - lf) + img('light_loop%02d.png' % ((la + 1) % 12))[..., :3] * lf
    else:
        light = img('light_%02d.png' % a)[..., :3] * (1 - f) + img('light_%02d.png' % (a + 1))[..., :3] * f
    out = base + light * np.array(tint, np.float32) * inten
    if weapon is not None and walpha > 0:
        w = img('arme_%s.png' % weapon)
        lum = img('arme_%s_lum.png' % weapon)[..., :3]
        if wdy:
            sh = int(round(wdy * w.shape[0]))
            w = np.roll(w, sh, axis=0)
            lum = np.roll(lum, sh, axis=0)
        al = w[..., 3:4] * walpha
        out = out * (1 - al) + w[..., :3] * al
        out = out + lum * np.array(tint, np.float32) * inten * walpha
    return Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8), 'RGB')


def grain(im, amount=10, seed=0):
    r = np.random.default_rng(seed)
    a = np.asarray(im).astype(np.int16) + r.integers(-amount, amount + 1, (im.height, im.width, 1))
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def letterbox(im, frac=0.09):
    d = ImageDraw.Draw(im)
    h = int(im.height * frac)
    d.rectangle([0, 0, im.width, h], fill='black')
    d.rectangle([0, im.height - h, im.width, im.height], fill='black')
    return im


def tracked(d, xy, text, f, fill, track=0.12, anchor_center=False):
    """Texte lettre par lettre avec un espacement (les polices n'ont pas d'espace fine)."""
    size = f.size
    w = sum(d.textlength(c, font=f) for c in text) + track * size * (len(text) - 1)
    x, y = xy
    if anchor_center:
        x -= w / 2
    for c in text:
        d.text((x, y), c, font=f, fill=fill)
        x += d.textlength(c, font=f) + track * size
    return w


def title(im, tier, name, kind, hint=True):
    """Le nom de l'arme, a gauche, comme dans le jeu (drawBoxTitle)."""
    W, H = im.size
    s = H / 720
    d = ImageDraw.Draw(im)
    x = int(0.075 * W)
    tracked(d, (x, int(0.364 * H)), TIER_NAME[tier], font('SemiBold SemiCondensed', int(13 * s)), TIER_TEXT[tier], 0.25)
    d.rectangle([x, int(0.392 * H), x + int(46 * s), int(0.392 * H) + max(1, int(s))], fill=(201, 196, 184, 90))
    d.text((x - int(2 * s), int(0.407 * H)), name, font=font('georgia', int(46 * s)), fill='#e4ddcc')
    tracked(d, (x, int(0.484 * H)), kind.upper(), font('Light', int(14 * s)), '#8a8478', 0.3)
    if hint:
        f = font('SemiBold SemiCondensed', int(13 * s))
        yy = H - int(0.045 * H) - int(9 * s)
        w1 = tracked(ImageDraw.Draw(Image.new('L', (1, 1))), (0, 0), 'ENTRÉE', f, 0, 0.3)
        w2 = d.textlength('prendre l’arme', font=f)
        x0 = (W - (w1 + 40 * s + w2)) / 2
        tracked(d, (x0, yy), 'ENTRÉE', f, '#77716a', 0.3)
        d.text((x0 + w1 + 40 * s, yy), 'prendre l’arme', font=f, fill='#77716a')
    return im


# ---------------------------------------------------------------------------------------------------------------
# Deroule de l'animation (memes valeurs que le jeu)
RATTLES = [350, 700, 1050]
JERKS = [(1300, 170, 22), (1700, 210, 48), (2150, 380, 100)]
SPIN = 6200


def ease_out(x):
    return 1 - (1 - x) ** 3


def lid(e):
    a = 0.6
    for r in RATTLES:
        if r <= e < r + 170:
            a = max(a, 0.6 + 2.8 * math.sin(math.pi * (e - r) / 170))
    frm = cur = 0.6
    for t0, d, to in JERKS:
        if e < t0:
            break
        cur = frm + (to - frm) * ease_out(min(1, max(0, (e - t0) / d)))
        frm = to
    if 1300 < e < 2150:
        cur += 0.7 * math.sin(e * 0.09)
    b = e - 2530
    if 0 < b < 340:
        cur -= 7 * math.sin(math.pi * b / 340) * (1 - b / 340)
    return min(100, max(0.6, max(a, cur)))


def flick(e, rare):
    q = math.floor(e / 70)
    r = (math.sin(q * 12.9898 + 78.233) * 43758.5453) % 1
    return 0.3 if r < rare * 0.4 else 0.65 if r < rare else 0.92


def intensity(e, tier):
    ang = lid(e)
    if e < 1300:
        i = (0.32 + 0.1 * math.sin(e * 0.013)) * flick(e, 0.25)
        for r in RATTLES:
            if e >= r:
                i += 0.55 * math.exp(-(e - r) / 160)
        return i, COLD
    if e < SPIN:
        return (0.5 + 0.45 * (ang - 0.6) / 99.4) * flick(e, 0.05), COLD
    r = e - SPIN
    k = min(1, r / 800)
    k = 4 * k ** 3 if k < 0.5 else 1 - (-2 * k + 2) ** 3 / 2
    tint = tuple(c + (t - c) * k for c, t in zip(COLD, TIER_LIGHT[tier]))
    return (1 + 0.55 * math.exp(-r / 450)) * flick(e, 0.015), tint


def frame_at(e, tier, pick, seed, noise=True):
    ang = lid(e)
    I, tint = intensity(e, tier)
    weapon, wa, wy = None, 0.0, 0.0
    if e > 2300:
        rise = ease_out(min(1, (e - 2300) / 1100))
        wa = min(1, (e - 2300) / 500)
        wy = -(1 - rise) * -0.09 + math.sin(e * 0.0017) * 0.004
        if e < SPIN:
            wa *= 0.82 + 0.18 * flick(e + 999, 0.2)
            weapon = MODELS[int(e / (70 + 470 * (e / SPIN) ** 2.4)) % 8]
        else:
            weapon = pick
    loop = (e - 2900) / 3600 * 12 if e > 2900 else None
    im = scene(ang, tint, I, weapon, wa, wy, loop)
    return grain(im, 7, seed) if noise else im


def save(im, name, **kw):
    p = os.path.join(OUT, name)
    im.save(p, **kw)
    print(name, im.size, os.path.getsize(p) // 1024, 'Ko')


# ---------------------------------------------------------------------------------------------------------------
def banner():
    W, H = 1280, 640
    sc = scene(100, TIER_LIGHT[3], 1.35, 'roquettes', 1.0, 0.0, loop=3.0).resize((1280, 720), Image.LANCZOS)
    im = sc.crop((0, 50, 1280, 690))
    # fondu sombre a gauche pour le titre
    g = np.linspace(0.92, 0.0, 700) ** 1.3
    ov = np.zeros((H, W, 4), np.uint8)
    ov[:, :700, 3] = (g * 255).astype(np.uint8)
    im = Image.alpha_composite(im.convert('RGBA'), Image.fromarray(ov, 'RGBA')).convert('RGB')
    im = grain(im, 6, 3)
    d = ImageDraw.Draw(im)
    x = 70
    tracked(d, (x + 4, 168), 'MODE ZOMBIE  ·  GTA VI', font('SemiBold SemiCondensed', 22), '#9a968c', 0.22)
    d.text((x, 200), 'LEONIDA', font=font('Light', 92), fill='#e9e2d0')
    d.text((x - 2, 290), 'UNDEAD', font=font('impact', 150), fill='#b0141c')
    d.rectangle([x + 4, 470, x + 64, 472], fill='#d9222a')
    d.text((x + 4, 490), 'Manches, boutique, boîte mystère, bonus', font=font('Light', 26), fill='#c9c4b8')
    d.text((x + 4, 524), 'Rounds, shop, mystery box, power-ups', font=font('Light', 26), fill='#8a8478')
    save(im, 'banner.png', optimize=True)


def sequence():
    shots = [(600, 'secousses'), (2000, 'ouverture'), (4400, 'tirage'), (SPIN + 1400, 'révélation')]
    tiles = []
    for i, (e, _) in enumerate(shots):
        t = frame_at(e, 3, 'roquettes', i).resize((640, 360), Image.LANCZOS)
        t = letterbox(t, 0.09 * min(1, e / 700))
        if e >= SPIN:
            title(t, 3, 'Hauners H-AT', 'Lance-roquettes', hint=False)
        tiles.append(t)
    im = Image.new('RGB', (1280 + 8, 720 + 8), (11, 11, 12))
    for i, t in enumerate(tiles):
        im.paste(t, ((i % 2) * 648, (i // 2) * 368))
    save(im, 'box-sequence.png', optimize=True)


def reveal_full():
    e = SPIN + 2000
    I, tint = intensity(e, 2)
    im = scene(100, TIER_LIGHT[2], 1.05, 'precision', 1.0, math.sin(e * 0.0017) * 0.004, loop=6.4)
    im = grain(im.resize((1280, 720), Image.LANCZOS), 7, 9)
    im = letterbox(im)
    title(im, 2, 'Hillinger M306', 'Fusil de précision')
    save(im, 'box-reveal.png', optimize=True)


def rarities():
    picks = [(0, 'pistolet', 'Klose K17', 'Pistolet'), (1, 'assaut', 'Duke 556', "Fusil d'assaut"),
             (2, 'mitrailleuse', 'AdB M350', 'Mitrailleuse'), (3, 'roquettes', 'Hauners H-AT', 'Lance-roquettes')]
    tiles = []
    for tier, model, name, kind in picks:
        t = scene(100, TIER_LIGHT[tier], 1.15, model, 1.0, 0.0, loop=2.0 + tier).resize((640, 360), Image.LANCZOS)
        t = t.crop((170, 20, 470, 340))  # 300 x 320, centre sur la boite
        t = grain(t, 6, tier)
        d = ImageDraw.Draw(t)
        d.rectangle([0, 262, 300, 320], fill=(0, 0, 0))
        tracked(d, (14, 268), TIER_NAME[tier], font('SemiBold SemiCondensed', 13), TIER_TEXT[tier], 0.25)
        d.text((14, 285), name, font=font('georgia', 22), fill='#e4ddcc')
        tiles.append(t)
    im = Image.new('RGB', (4 * 300 + 3 * 8, 320), (11, 11, 12))
    for i, t in enumerate(tiles):
        im.paste(t, (i * 308, 0))
    save(im, 'rarities.png', optimize=True)


def gif():
    frames = []
    e = 0.0
    while e < SPIN + 2600:
        f = frame_at(e, 3, 'roquettes', int(e), noise=False).resize((560, 315), Image.LANCZOS)
        f = letterbox(f, 0.09 * min(1, e / 700))
        if e >= SPIN:
            title(f, 3, 'Hauners H-AT', 'Lance-roquettes', hint=e > SPIN + 1500)
        if e < 450:  # fondu d'entree
            f = Image.blend(Image.new('RGB', f.size), f, e / 450)
        frames.append(f)
        e += 1000 / 12
    p = os.path.join(OUT, 'box-opening.gif')
    # une seule palette pour toute l'animation : moins de scintillement, fichier plus leger
    strip = Image.new('RGB', (frames[0].width, frames[0].height * 6))
    for i, k in enumerate(range(0, len(frames), max(1, len(frames) // 6))):
        if i < 6:
            strip.paste(frames[k], (0, i * frames[0].height))
    pal = strip.quantize(colors=96, method=Image.Quantize.MEDIANCUT)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    q[0].save(p, save_all=True, append_images=q[1:], duration=83, loop=0, optimize=True)
    print('box-opening.gif', len(frames), 'images', os.path.getsize(p) // 1024, 'Ko')


def menu():
    """Le menu F4 (memes couleurs, polices et proportions que drawMenu), sur une scene de la boite assombrie."""
    W, H = 1280, 720
    bg = scene(30, COLD, 0.35).resize((W, H), Image.LANCZOS).filter(ImageFilter.GaussianBlur(6))
    bg = Image.blend(Image.new('RGB', (W, H)), bg, 0.55)
    im = bg.convert('RGBA')
    ov = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    x, w, rowH = int(0.035 * W), int(0.27 * W), int(0.034 * H)
    y = int(0.22 * H)
    for i in range(14):  # degrade noir de l'en-tete
        a = int(255 * (0.95 + (0.82 - 0.95) * (i + 0.5) / 14))
        d.rectangle([x + w * i // 14, y, x + w * (i + 1) // 14, y + int(0.07 * H)], fill=(0, 0, 0, a))
    d.rectangle([x, y, x + 5, y + int(0.07 * H)], fill='#d9222a')
    d.text((x + int(0.016 * W), y + int(0.006 * H)), 'MODE ZOMBIE', font=font('impact', int(0.046 * H)), fill='#d9222a')
    d.text((x + w - 12, y + int(0.02 * H)), '2 350 $', font=font('Bold Condensed', int(0.026 * H)), fill='#f2c230', anchor='ra')
    y += int(0.07 * H)
    d.rectangle([x, y, x + w, y + 2], fill='#b0141c')
    y += 2
    d.rectangle([x, y, x + w, y + int(0.03 * H)], fill=(5, 5, 5, 232))
    d.text((x + int(0.016 * W), y + 4), 'MENU', font=font('Bold Condensed', int(0.019 * H)), fill='#9a968c')
    y += int(0.03 * H)
    rows = [('Boîte mystère', '1 500 $', True), ('Boutique', '>', True), ('Mes bonus', '2  >', True),
            ('Arrêter le mode zombie', '', True), ('Copier ma position', '', True), ('Fermer', '', True)]
    for i, (lab, right, en) in enumerate(rows):
        sel = i == 2
        d.rectangle([x, y, x + w, y + rowH], fill=(0x4A, 0x08, 0x0C, 0xEE) if sel else ((11, 11, 11, 222) if i % 2 else (16, 16, 16, 222)))
        if sel:
            d.rectangle([x, y, x + 5, y + rowH], fill='#d9222a')
            for k in range(14):
                a = 0.32 * (1 - (k + 0.5) / 14)  # degrade rouge pose sur la ligne (couleurs melangees a la main)
                c = tuple(int(b + (r - b) * a) for b, r in zip((0x4A, 0x08, 0x0C), (0xC8, 0x1E, 0x26)))
                d.rectangle([x + 5 + int(w * 0.6) * k // 14, y, x + 5 + int(w * 0.6) * (k + 1) // 14, y + rowH], fill=c + (0xEE,))
        col = '#ffffff' if sel else '#e9e2d0'
        d.text((x + int(0.016 * W), y + int(0.0065 * H)), lab, font=font('SemiBold SemiCondensed', int(0.021 * H)), fill=col)
        if right:
            d.text((x + w - 12, y + int(0.0065 * H)), right, font=font('SemiBold SemiCondensed', int(0.021 * H)), fill='#9a968c', anchor='ra')
        y += rowH
    # numero de manche, en haut a gauche (drawHud)
    hx, hy = int(0.028 * W), int(0.03 * H)
    d.text((hx + 4, hy), 'MANCHE', font=font('Bold Condensed', int(0.02 * H)), fill='#9a968c')
    d.text((hx, hy + int(0.012 * H)), '7', font=font('impact', int(0.105 * H)), fill='#b0141c')
    im = Image.alpha_composite(im, ov)
    d = ImageDraw.Draw(im)
    save(grain(im.convert('RGB'), 4, 11), 'menu.png', optimize=True)



def cover():
    """Couverture 16:9 (1280x720) pour les sites de mods, textes en anglais."""
    W, H = 1280, 720
    im = scene(100, TIER_LIGHT[3], 1.35, 'roquettes', 1.0, 0.0, loop=3.0).resize((W, H), Image.LANCZOS)
    g = np.linspace(0.92, 0.0, 720) ** 1.3
    ov = np.zeros((H, W, 4), np.uint8)
    ov[:, :720, 3] = (g * 255).astype(np.uint8)
    im = Image.alpha_composite(im.convert('RGBA'), Image.fromarray(ov, 'RGBA')).convert('RGB')
    im = grain(im, 6, 3)
    d = ImageDraw.Draw(im)
    x, y0 = 70, 40
    tracked(d, (x + 4, y0 + 168), 'ZOMBIE MODE  ·  GTA VI', font('SemiBold SemiCondensed', 22), '#9a968c', 0.22)
    d.text((x, y0 + 200), 'LEONIDA', font=font('Light', 92), fill='#e9e2d0')
    d.text((x - 2, y0 + 290), 'UNDEAD', font=font('impact', 150), fill='#b0141c')
    d.rectangle([x + 4, y0 + 470, x + 64, y0 + 472], fill='#d9222a')
    d.text((x + 4, y0 + 490), 'Rounds, shop, mystery box, power-ups', font=font('Light', 28), fill='#c9c4b8')
    save(im, 'cover.png', optimize=True)


def icon():
    """Icone carree 256x256 : le coffre eclaire en rouge, avec un « U » sang."""
    im = scene(100, TIER_LIGHT[3], 1.35, 'roquettes', 1.0, 0.0, loop=3.0).resize((1280, 720), Image.LANCZOS)
    im = im.crop((340, 80, 980, 720))
    im = grain(im.resize((256, 256), Image.LANCZOS), 4, 5)
    ov = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    od.rectangle([0, 176, 256, 256], fill=(0, 0, 0, 150))
    im = Image.alpha_composite(im.convert('RGBA'), ov)
    d = ImageDraw.Draw(im)
    f = font('impact', 60)
    t = 'UNDEAD'
    w = d.textlength(t, font=f)
    d.text(((256 - w) / 2, 180), t, font=f, fill='#d9222a')
    save(im.convert('RGB'), 'icon.png', optimize=True)


if __name__ == '__main__':
    banner()
    sequence()
    reveal_full()
    rarities()
    menu()
    gif()
