# Images de la page GitHub (docs/images). Mise en page HTML (tools/readme-images/index.html) capturee par Chrome sans fenetre.
#   art/      nos decors 3D, rendus avec Blender (tools/readme-images/scene/LISEZMOI.txt), deja fournis en JPG
#   ecrans    les vrais ecrans du mod : build\menutest.exe avec MT_PAGE=1 (build.bat d'abord)
#   boite     tools/box-render/render.js en haute definition, plus les images d'animation de assets/boite
# Aucune image ne contient quoi que ce soit du jeu : un rendu fait avec un modele du jeu est refuse.
# Usage : py tools\make_readme_images.py [vue ...]          (rien = tout ; --fresh refait aussi les ecrans et la boite)
import math, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BOX = os.path.join(ROOT, 'assets', 'boite')
GEN = os.path.join(ROOT, 'build', 'readme')
HD = os.path.join(GEN, 'hd')
OUT = os.path.join(ROOT, 'docs', 'images')
HTML = os.path.join(ROOT, 'tools', 'readme-images', 'index.html')
BROWSERS = [r'C:\Program Files\Google\Chrome\Application\chrome.exe', r'C:\Program Files (x86)\Google\Chrome\Application\chrome.exe',
            r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Microsoft\Edge\Application\msedge.exe']
LOW = 0x4000 if os.name == 'nt' else 0  # priorite basse : le jeu peut tourner a cote

# vue, fichier (sans extension), largeur, hauteur, format, langues, copie 1280x720 pour les sites de mods
JOBS = [
    ('banner', 'banner', 1600, 680, 'jpg', 'en fr', None),
    ('features', 'features', 1600, 900, 'jpg', 'en fr', 'gallery-features'),
    ('hud', 'hud', 1600, 900, 'jpg', 'en fr', 'gallery-hud'),
    ('rounds', 'rounds', 1600, 770, 'jpg', 'en fr', None),
    ('box', 'mystery-box', 1600, 900, 'jpg', 'en fr', 'gallery-mystery-box'),
    ('rarities', 'rarities', 1600, 620, 'png', 'en fr', None),
    ('powerups', 'power-ups', 1600, 560, 'jpg', 'en fr', None),
    ('maps', 'maps', 1600, 730, 'jpg', 'en fr', None),
    ('blackout', 'blackout', 1600, 760, 'jpg', 'en fr', None),
    ('blackout', None, 1600, 900, 'jpg', 'en', 'gallery-blackout'),
    ('coop', 'coop', 1600, 900, 'jpg', 'en fr', 'gallery-coop'),
    ('menu', 'menu', 1600, 900, 'png', 'en fr', 'gallery-menu'),
    ('screens', 'menu-screens', 1600, 520, 'jpg', 'en fr', None),
    ('over', 'game-over', 1600, 900, 'png', 'en fr', None),
    ('cover', 'cover', 1280, 640, 'png', 'en', None),       # apercu des liens (reglages du depot, Social preview)
    ('site', 'banner-site', 1280, 720, 'png', 'en', None),  # vignette des sites de mods, coins et bords libres
    ('icon', 'icon', 256, 256, 'png', 'en', None),
    ('logo', 'logo', 256, 256, 'png', 'en', None),
    ('download', 'button-download', 1000, 250, 'button', 'en fr', None),
    ('star', 'button-star', 1000, 250, 'button', 'en fr', None),
    ('support', 'button-support', 1000, 250, 'button', 'en fr', None),
    ('discord', 'button-discord', 1000, 250, 'button', 'en fr', None),
]

# ---------------------------------------------------------------------------------------------- boite mystere
COLD = (0.8, 0.9, 1.0)
TIER_LIGHT = [(0.86, 0.9, 0.95), (0.5, 0.86, 1.0), (0.74, 0.5, 1.0), (1.0, 0.26, 0.16)]  # kTierLight, src/zombie.cpp
TIER_TEXT = ['#c9c4b8', '#7fc4dd', '#a98ad8', '#d2463a']
MODELS = ['pistolet', 'revolver', 'pm', 'pompe', 'assaut', 'precision', 'mitrailleuse', 'roquettes']
RATTLES, JERKS, SPIN = [350, 700, 1050], [(1300, 170, 22), (1700, 210, 48), (2150, 380, 100)], 6200
_cache = {}


def load(path):
    if path not in _cache:
        with open(path, 'rb') as f:
            if b'leonida-undead:user-model' in f.read():
                raise SystemExit(path + ' : rendu avec un modele du jeu (render.js --models), interdit sur la page publique')
        _cache[path] = np.asarray(Image.open(path).convert('RGBA'), dtype=np.float32) / 255
    return _cache[path]


def boite(name):
    return load(os.path.join(BOX, name))


def to_img(a):
    return Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8))


def ease_out(x):
    return 1 - (1 - x) ** 3


def lid(e):  # memes valeurs que lidAngle, src/zombie.cpp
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
    r = (math.sin(math.floor(e / 70) * 12.9898 + 78.233) * 43758.5453) % 1
    return 0.3 if r < rare * 0.4 else 0.65 if r < rare else 0.92


def frame_at(e, tier=3, pick='roquettes'):
    """L'animation du jeu a l'instant e (ms) : boite, lumiere teintee, arme."""
    k = (lid(e) - 0.6) / 99.4
    if e < 1300:
        inten, tint = (0.32 + 0.1 * math.sin(e * 0.013)) * flick(e, 0.25) + sum(0.55 * math.exp(-(e - r) / 160) for r in RATTLES if e >= r), COLD
    elif e < SPIN:
        inten, tint = (0.5 + 0.45 * k) * flick(e, 0.05), COLD
    else:
        r = e - SPIN
        q = min(1, r / 800)
        q = 4 * q ** 3 if q < 0.5 else 1 - (-2 * q + 2) ** 3 / 2
        inten, tint = (1 + 0.55 * math.exp(-r / 450)) * flick(e, 0.015), tuple(c + (t - c) * q for c, t in zip(COLD, TIER_LIGHT[tier]))
    tint = np.array(tint, np.float32) * inten
    a, f = divmod(k * 39, 1)
    a = min(38, int(a))
    base = boite('base_%02d.png' % a)[..., :3] * (1 - f) + boite('base_%02d.png' % (a + 1))[..., :3] * f
    if e > 2900:
        u, v = divmod((e - 2900) / 3600 * 12, 1)
        light = boite('light_loop%02d.png' % (int(u) % 12))[..., :3] * (1 - v) + boite('light_loop%02d.png' % ((int(u) + 1) % 12))[..., :3] * v
    else:
        light = boite('light_%02d.png' % a)[..., :3] * (1 - f) + boite('light_%02d.png' % (a + 1))[..., :3] * f
    out = base + light * tint
    if e > 2300:
        wa, name = min(1, (e - 2300) / 500), pick
        if e < SPIN:
            wa, name = wa * (0.82 + 0.18 * flick(e + 999, 0.2)), MODELS[int(e / (70 + 470 * (e / SPIN) ** 2.4)) % 8]
        w, lum = boite(f'arme_{name}.png'), boite(f'arme_{name}_lum.png')[..., :3]
        sh = int(round((0.09 * (1 - ease_out(min(1, (e - 2300) / 1100))) + math.sin(e * 0.0017) * 0.004) * w.shape[0]))
        w, lum = np.roll(w, sh, 0), np.roll(lum, sh, 0)
        al = w[..., 3:4] * wa
        out = out * (1 - al) + w[..., :3] * al + lum * tint * wa
    return to_img(out)


def box_images():
    """box0..3 (une par rarete), w_*.png (arme detouree et eclairee), seq0..3 (etapes)."""
    hd = lambda n: load(os.path.join(HD, n))
    base, light = hd('base_39.png')[..., :3], hd('light_39.png')[..., :3]
    for i, n in enumerate(['pistolet', 'assaut', 'precision_m306', 'roquettes']):
        w, lum, tint = hd(f'arme_{n}.png'), hd(f'arme_{n}_lum.png')[..., :3], np.array(TIER_LIGHT[i], np.float32) * 1.25
        out = base * 1.5 + light * tint
        al = w[..., 3:4]
        # liseré clair sur l'arme : elle se detache de la lumiere
        edge = np.clip(al - np.roll(al, 3, 0), 0, 1)
        out = out * (1 - al) + (w[..., :3] * 1.9 + lum * tint * 1.5 + edge * tint * .5) * al
        to_img(out).save(os.path.join(GEN, f'box{i}.jpg'), quality=95, subsampling=0)
    w, lum = hd('arme_assaut.png'), hd('arme_assaut_lum.png')[..., :3]
    al = w[..., 3:4]
    edge = np.clip(al - np.roll(al, 2, 0), 0, 1)
    im = to_img(np.concatenate([w[..., :3] * 3.4 + lum * np.array([1.5, .75, .6]) + edge * .55, al], -1))
    im.crop(im.getchannel('A').getbbox()).save(os.path.join(GEN, 'w_assaut.png'))
    for i, e in enumerate([1080, 2000, 4400, SPIN + 1400]):
        frame_at(e).save(os.path.join(GEN, f'seq{i}.jpg'), quality=95, subsampling=0)


def animation(lang):
    """box-opening.webp : l'ouverture complete, avec le texte du jeu."""
    fps, w, h = 16, 800, 450
    big, small = ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf', 40), ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf', 17)
    big.set_variation_by_name('Bold Condensed')
    small.set_variation_by_name('SemiBold SemiCondensed')
    frames = []
    for i in range(int((SPIN + 3200) / 1000 * fps)):
        e = i * 1000 / fps
        im = frame_at(e).resize((w, h), Image.LANCZOS).point(lambda v: min(255, round(v * 1.3)))  # un peu plus clair que dans le jeu
        a = min(1, max(0, (e - SPIN - 250) / 500))
        if a:
            ov = im.copy()
            d = ImageDraw.Draw(ov)
            d.text((52, 160), ' '.join('DEMONIC' if lang == 'en' else 'DÉMONIAQUE'), font=small, fill=TIER_TEXT[3])
            d.text((50, 182), 'HAUNERS H-AT', font=big, fill='#f1ebdf')
            d.text((52, 230), 'Rocket launcher' if lang == 'en' else 'Lance-roquettes', font=small, fill='#a89e90')
            im = Image.blend(im, ov, a)
        fade = min(1, e / 400, (SPIN + 3200 - e) / 400)
        frames.append(Image.blend(Image.new('RGB', (w, h)), im, max(0, fade)))
    p = os.path.join(OUT, 'box-opening.webp' if lang == 'en' else 'box-opening-fr.webp')
    frames[0].save(p, save_all=True, append_images=frames[1:], duration=round(1000 / fps), loop=0, quality=88, method=4)
    return f'{os.path.basename(p):28} {w}x{h}  {len(frames)} images  {os.path.getsize(p) // 1024} Ko'


# ---------------------------------------------------------------------------------------------- preparation et capture
def prepare(fresh):
    os.makedirs(HD, exist_ok=True)
    need = ['base_39', 'light_39'] + [f'arme_{n}{s}' for n in ('pistolet', 'assaut', 'precision_m306', 'roquettes') for s in ('', '_lum')]
    if fresh or not all(os.path.exists(os.path.join(HD, n + '.png')) for n in need):
        cmd = ['node', os.path.join(ROOT, 'tools', 'box-render', 'render.js'), HD, '--w', '1920', '--h', '1080', '--workers', '6']
        subprocess.run(cmd + ['--only', '39'], check=True, creationflags=LOW)
        subprocess.run(cmd + ['--weapons', '--only', 'pistolet,assaut,precision_m306,roquettes'], check=True, creationflags=LOW)
    if fresh or not os.path.exists(os.path.join(GEN, 'page-lobby.png')):
        exe = os.path.join(ROOT, 'build', 'menutest.exe')
        if not os.path.exists(exe):
            sys.exit('build\\menutest.exe absent : lance build.bat')
        subprocess.run([exe, GEN], check=True, cwd=ROOT, env={**os.environ, 'MT_PAGE': '1', 'MT_W': '3200'}, stdout=subprocess.DEVNULL)
    if fresh or not os.path.exists(os.path.join(GEN, 'seq3.jpg')):
        box_images()


def capture(job):
    view, name, w, h, fmt, lang, gallery = job
    exe = next((b for b in BROWSERS if os.path.exists(b)), None) or sys.exit('Chrome ou Edge introuvable')
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        shot = os.path.join(tmp, 's.png')
        subprocess.run([exe, '--headless=new', '--disable-gpu', '--hide-scrollbars', '--no-first-run', '--no-default-browser-check', '--allow-file-access-from-files',
                        f'--user-data-dir={os.path.join(tmp, "p")}', '--force-device-scale-factor=2', f'--window-size={w},{h}', '--virtual-time-budget=6000',
                        '--default-background-color=00000000', f'--screenshot={shot}', f'file:///{HTML.replace(os.sep, "/")}?view={view}&w={w}&h={h}&lang={lang}'],
                       check=True, capture_output=True, timeout=150, creationflags=LOW)
        im = Image.open(shot).convert('RGBA')
    if im.size != (2 * w, 2 * h):
        im = im.crop((0, 0, 2 * w, 2 * h))
    done = []

    def save(img, file):
        p = os.path.join(OUT, file)
        img.save(p, quality=90, subsampling=0, optimize=True, progressive=True) if file.endswith('.jpg') else img.save(p, optimize=True)
        done.append(f'{file:28} {img.width}x{img.height}  {os.path.getsize(p) // 1024} Ko')

    if name:
        small = im.resize((w, h), Image.LANCZOS)
        if fmt == 'button':
            save(small, f'{name}-{lang}.png')
        else:
            save(small.convert('RGB'), name + ('-fr' if lang == 'fr' else '') + '.' + fmt)
    if gallery and lang == 'en':
        save(im.convert('RGB').resize((1280, 720), Image.LANCZOS), gallery + '.jpg')
    return '\n'.join(done)


def main():
    args = [a for a in sys.argv[1:] if a != '--fresh']
    os.makedirs(OUT, exist_ok=True)
    prepare('--fresh' in sys.argv)
    jobs = [(v, n, w, h, f, la, g) for v, n, w, h, f, langs, g in JOBS for la in langs.split() if not args or v in args]
    with ThreadPoolExecutor(4) as ex:
        tasks = [ex.submit(capture, j) for j in jobs] + [ex.submit(animation, la) for la in ('en', 'fr') if not args or 'animation' in args]
        for f in tasks:
            print(f.result(), flush=True)


if __name__ == '__main__':
    main()
