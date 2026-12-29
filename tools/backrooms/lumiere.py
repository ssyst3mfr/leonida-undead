# Lighting: which ceiling panels still work, how they misbehave, what glows in the dark. Read by construire.py after the furniture.
# Lamp names end with FLICKER / DYING / PULSE / SURGE: the mod makes them live (flicker.h).
lr = random.Random(13); LT = []
def lamp(x, y, z, col, level, dist, mode='', n='Lampe'): LT.append((x, y, z, col, level, dist, mode, n))
#        colour of the tubes          level  reach  spacing  what the spare panels do (mode, chance)
AMB = dict(LOB=((1, .80, .40), 130, 5.8, 7.2, (('', .35), ('FLICKER', .35), ('DYING', .30))),
    WES=((.92, .80, .30), 120, 5.2, 8.8, (('FLICKER', .40), ('DYING', .60))),
    EAS=((1, .84, .46), 125, 5.8, 7.0, (('SURGE', .80), ('DYING', .20))),
    CHA=((1, .86, .54), 85, 5.4, 9.0, (('FLICKER', .40), ('DYING', .60))),
    SOF=((1, .66, .28), 90, 5.2, 9.0, (('DYING', .70), ('FLICKER', .30))),
    FUN=((1, .22, .16), 130, 5.8, 6.0, (('PULSE', .70), ('DYING', .30))),
    NOR=((.86, .84, .36), 125, 5.4, 7.4, (('SURGE', .60), ('FLICKER', .20), ('DYING', .20))),
    POO=((.36, .90, .82), 34, 8.5, 9.0, (('', .6), ('FLICKER', .4))),
    POR=((.48, .68, 1), 45, 7.0, 6.0, (('', .5), ('DYING', .5))))
SEEN = [(-1, -22.6, 'LOB', '')]                                                                   # places that must stay readable
for n, x, y, f in MACH: a = math.radians(FR[f]); SEEN.append((x + math.sin(a) * 1.2, y - math.cos(a) * 1.2, None, ''))
for n, (x, y, f) in GUN.items(): a = math.radians(FR[f]); SEEN.append((x + math.sin(a) * 1.2, y - math.cos(a) * 1.2, None, ''))
for g in G:
    for s_ in (-1, 1): m_ = (g[4] + g[5]) / 2; p_ = (m_, g[3] + s_ * 1.3) if g[2] == 'x' else (g[3] + s_ * 1.3, m_); SEEN.append((*p_, None, 'FLICKER' if (g[0] + s_) % 3 == 0 else 'SURGE' if zone(*p_) in ('EAS', 'NOR') else ''))
lit = {}
def light_up(i, mode): lit[i] = mode
far = lambda x, y, k: min([math.hypot(PAN[i][0] - x, PAN[i][1] - y) for i in lit if PAN[i][2] == k] or [99])
for x, y, k, mode in SEEN:
    k = k or zone(x, y); c = sorted((math.hypot(p[0] - x, p[1] - y) + (4 if any(blocks(x, y, p, s_) for s_ in SEG) else 0), i) for i, p in enumerate(PAN) if p[2] == k)
    if c and far(x, y, k) > 3.4: light_up(c[0][1], mode)
    if (not c or c[0][0] > 4.4) and k in AMB: lamp(x, y, Z[k]['h'] - .6, AMB[k][0], 40, 4.5, mode)
order = list(range(len(PAN))); lr.shuffle(order)
for i in order:
    x, y, k = PAN[i][:3]
    if k in AMB and i not in lit and far(x, y, k) > AMB[k][3]:
        r0 = lr.random()
        for mode, p_ in AMB[k][4]:
            r0 -= p_
            if r0 <= 0: break
        light_up(i, mode)
END = {-32: '', -38: 'FLICKER', -44: 'DYING', -50: 'DYING', 32: 'SURGE', 38: 'SURGE', 44: 'SURGE', 50: 'DYING', 27: '', 33: 'FLICKER', 39: 'DYING', 45: 'DYING'}
for i, (x, y, k, w, d) in enumerate(PAN):
    if k in ('V1', 'V2', 'V3'):
        key = min(END, key=lambda q: abs(q - (y if k == 'V3' else x)))
        if abs(key - (y if k == 'V3' else x)) < 1.3: lit[i] = END[key]
    if k == 'V4': lit[i] = 'FLICKER' if x < 36 else '' if x < 42 else 'DYING'
for i, (x, y, k, w, d) in enumerate(PAN):
    h = Z[k]['h']; m = 'neon' if i in lit and lit[i] != 'DYING' else 'neon_mort'; NEON.box('plinthe', (x - w / 2 + .01, y - d / 2 + .01, h - .042), (x + w / 2 - .01, y + d / 2 - .01, h), skip='t'); a, b, c, e = x - w / 2 + .045, x + w / 2 - .045, y - d / 2 + .045, y + d / 2 - .045
    NEON.poly(m, [(a, c, h - .049), (b, c, h - .049), (b, e, h - .049), (a, e, h - .049)], [(0, 0), (w, 0), (w, d), (0, d)], n=(0, 0, -1))
    if i in lit:
        col, lv, di = AMB[k][:3] if k in AMB else ((.5, .95, .85), 50, 6) if k == 'V4' else ((1, .82, .42), 110, 5.0); j = lr.uniform(-.06, .06)
        lamp(x, y, h - .5, tuple(min(1, max(.03, c_ * (1 + (j if q else 0)))) for q, c_ in enumerate(col)), lv * lr.uniform(.85, 1.1) * (1.35 if lit[i] == 'DYING' else 1), di, lit[i])
# just enough green murk to guess the walls between two lamps
for k, a in AMB.items():
    for x0, x1, y0, y1 in Z[k]['r']:
        nx, ny = max(1, round((x1 - x0) / 8.5)), max(1, round((y1 - y0) / 8.5))
        for i in range(nx):
            for j in range(ny):
                cx, cy = x0 + (x1 - x0) * (i + .5) / nx, y0 + (y1 - y0) * (j + .5) / ny; q = min(((dx * .5, dy * .5) for dx in range(-6, 7) for dy in range(-6, 7) if not near(cx + dx * .5, cy + dy * .5, 1.1)), key=lambda d: d[0] ** 2 + d[1] ** 2, default=(0, 0))
                lamp(cx + q[0], cy + q[1], 1.7, dict(POO=(.10, .50, .48), POR=(.16, .28, .60), FUN=(.60, .12, .16)).get(k, (.42, .46, .16)), 5, 10, '', 'Penombre')
# things that glow by themselves
W_ = (1, .60, .24); EX_ = (.10, 1, .35)
for x, y, m in ((-23.2, 6.0, ''), (-27.2, 1.0, 'FLICKER'), (-17.4, 15.2, 'FLICKER')): lamp(x, y, 1.45, W_, 100, 5.0, m, 'Lampadaire')
for x, y in ((5.0, -8.6), (-9.2, -20), (-1.0, 23.2), (12.2, 21.2)): lamp(x, y, 2.05, EX_, 22, 3.6, '', 'Sortie')
for x, y, dx, dy in ((-20.5, -24.55, 0, .55), (-20.5, -1.2, -.6, 0)): lamp(x + dx, y + dy, 1.1, (.45, .62, 1), 30, 4.2, 'FLICKER', 'Tele')
for x, y, dx, dy in ((13.1, -24.2, 0, .6), (9.7, 5.75, 0, .6), (21.7, 24.45, 0, -.6), (24.0, 24.45, 0, -.6)): lamp(x + dx, y + dy, 1.0, (.15, 1, .35), 14, 3, '', 'Ecran')
for x, y in ((16.6, 5.0), (17.2, 9.4), (21.4, 3.4), (25.2, 5.4), (24.4, 9.2)): lamp(x, y, -.32, (.10, .95, .85), 60, 6.0, 'PULSE', 'Bassin')
lamp(28.2, 19.6, 1.7, (1, .58, .18), 95, 9.5, 'PULSE', 'Seuil')
for y in (16.0, 22.9): lamp(24.9, y, 1.9, (1, .86, .62), 70, 6, '', 'Projecteur')
lamp(17.7, 24.3, 3.3, (1, .04, .02), 190, 8.5, 'PULSE', 'Alarme'); lamp(14.0, 15.0, 2.3, (1, .04, .02), 110, 6, 'PULSE', 'Alarme')
lamp(1.0, 3.3, 2.75, (1, .70, .34), 140, 5.0, 'FLICKER', 'Tas')                                     # the heap of chairs, alone in its light
for x, y in ((-24.9, 19.4),): lamp(x, y, 1.35, (1, .55, .20), 45, 4, 'FLICKER', 'Bougies')
for n, (x, y, f) in GUN.items(): a = math.radians(FR[f]); lamp(x + math.sin(a) * 1.15, y - math.cos(a) * 1.15, 1.95, (1, .90, .70), 38, 2.8, '', 'Craie')   # steady: the chalk drawings must be found
# someone is standing at the end
for x, y, z, n, w in ((-.4, 48, 1.10, (0, -1, 0), 1.0), (53, -18.6, 1.12, (-1, 0, 0), 1.0), (-53, -8.0, 1.07, (1, 0, 0), .96)): mark('silhouette', x, y, z, n, w, w * 2.2)
# ---- contact shadows: the dark that gathers in corners, computed once here so that it costs nothing in game.
# Walls: one strip at the bottom, one at the top. Floors and ceilings: one picture for the whole map, so that shadows never lie on top of each other.
import numpy as np, zlib, struct
OMB = Shape()
def strip(a, b, z0, z1, n):                             # wall strip, darkest at z0
    a, b = [Vector((*p[:2], 0)) + n * .006 for p in (a, b)]; OMB.poly('decal_ombre', [(*a[:2], z0), (*b[:2], z0), (*b[:2], z1), (*a[:2], z1)], [(0, 0), (1, 0), (1, 1), (0, 1)], n=n)
for k, a, b, z0, z1, n in FACE:
    h = Z[k]['h']; N3 = Vector((n[0], n[1], 0)).normalized()
    if k == 'V4' or z0 < 0 or (Vector(b) - Vector(a)).length < .05: continue
    if z0 == 0: strip(a, b, 0, min(.5, z1), N3)
    if z1 >= h: strip(a, b, h, h - min(.7, h - z0), N3)
def png(name, al):                                      # black picture, only the opacity changes
    H_, W_2 = al.shape; q = np.zeros((H_, W_2, 4), 'u1'); q[..., 3] = np.clip(al * 255, 0, 255); q = q[::-1]; raw = b''.join(b'\0' + r.tobytes() for r in q); c = lambda t_, d: struct.pack('>I', len(d)) + t_ + d + struct.pack('>I', zlib.crc32(t_ + d))
    open(os.path.join(HERE, 'textures', name + '.png'), 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W_2, H_, 8, 6, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw, 6)) + c(b'IEND', b''))
NP = 1024; ZONES_IN = [k for k in Z if k[0] != 'V']; MAP = dict(a=(-30.5, 30.5, -25.5, 25.5), b=(-54, 54, -26, 49))
EDGE = lambda d: (1 - d) ** 2.3 * .80; ROUND = lambda u, v: np.clip(1 - np.hypot(np.maximum(np.abs(u) * .5 - .30, 0), np.maximum(np.abs(v) * .5 - .30, 0)) / .20, 0, 1) ** 1.4 * .78
def shade(r, up):
    x0, x1, y0, y1 = r; xs = x0 + (np.arange(NP) + .5) * (x1 - x0) / NP; ys = y0 + (np.arange(NP) + .5) * (y1 - y0) / NP; X, Y = np.meshgrid(xs, ys); reach = .55 if up else .8; dm = np.full((NP, NP), 9.0); out = np.zeros((NP, NP))
    def win(lo, hi, v0, v1): return slice(max(0, int((lo - v0) / (v1 - v0) * NP) - 1), max(0, min(NP, int((hi - v0) / (v1 - v0) * NP) + 2)))
    for k, a, b, z0, z1, n in FACE:
        if k == 'V4' or z0 < 0 or (z0 > 0 if up else z1 < Z[k]['h']): continue
        i, j = win(min(a[1], b[1]) - 1, max(a[1], b[1]) + 1, y0, y1), win(min(a[0], b[0]) - 1, max(a[0], b[0]) + 1, x0, x1); d = (b[0] - a[0], b[1] - a[1]); l2 = d[0] ** 2 + d[1] ** 2
        if l2 < 1e-8 or i.stop <= i.start or j.stop <= j.start: continue
        u = np.clip(((X[i, j] - a[0]) * d[0] + (Y[i, j] - a[1]) * d[1]) / l2, 0, 1); dm[i, j] = np.minimum(dm[i, j], np.hypot(X[i, j] - a[0] - d[0] * u, Y[i, j] - a[1] - d[1] * u))
    out = EDGE(np.clip(dm / reach, 0, 1))
    if up:
        for k, x, y, rz in POSE:
            lo, hi = P[k].bounds(); c = [(lo[i] + hi[i]) / 2 for i in (0, 1)]; w, d = (hi[0] - lo[0]) / 2 + .16, (hi[1] - lo[1]) / 2 + .16; R_ = math.hypot(w, d) + max(map(abs, c)); i, j = win(y - R_, y + R_, y0, y1), win(x - R_, x + R_, x0, x1)
            if i.stop <= i.start or j.stop <= j.start: continue
            ca, sa = math.cos(math.radians(rz)), math.sin(math.radians(rz)); u, v = X[i, j] - x, Y[i, j] - y; u, v = (u * ca + v * sa - c[0]) / w, (v * ca - u * sa - c[1]) / d; out[i, j] = 1 - (1 - out[i, j]) * (1 - ROUND(u, v))
    return out
IMG = {(q, up): shade(r, up) for q, r in MAP.items() for up in (True, False)}
for (q, up), im in IMG.items(): png(f'decal_ombre_{"sol" if up else "plafond"}_{q}', im)
def dark(m, pts, k, up, z):                             # piece of floor or ceiling, kept only where there is some shadow
    q = 'b' if k[0] == 'V' else 'a'; r = MAP[q]; U = lambda p: ((p[0] - r[0]) / (r[1] - r[0]), (p[1] - r[2]) / (r[3] - r[2])); g = [U(p) for p in pts]; i0, i1 = int(min(v for _, v in g) * NP), int(max(v for _, v in g) * NP) + 1; j0, j1 = int(min(u for u, _ in g) * NP), int(max(u for u, _ in g) * NP) + 1
    if IMG[q, up][max(0, i0):i1, max(0, j0):j1].max(initial=0) > .012: OMB.poly(m + '_' + q, [(p[0], p[1], z) for p in pts], g, n=(0, 0, 1 if up else -1))
for k, z in Z.items():
    if k == 'V4': continue
    for x0, x1, y0, y1 in z['r']:
        nx, ny = math.ceil(x1 - x0), math.ceil(y1 - y0)
        for i in range(nx):
            for j in range(ny):
                a, b, c, d = x0 + (x1 - x0) * i / nx, x0 + (x1 - x0) * (i + 1) / nx, y0 + (y1 - y0) * j / ny, y0 + (y1 - y0) * (j + 1) / ny; q = [(a, c), (b, c), (b, d), (a, d)]; dark('decal_ombre_plafond', q, k, False, z['h'] - .006)
                if k != 'POO': dark('decal_ombre_sol', q, k, True, .006)
for m, pts, uv, sm in S['POO'].p:
    if m == 'carrelage' and all(abs(p.z) < 1e-6 for p in pts): dark('decal_ombre_sol', pts, 'POO', True, .006)
obj('NOCOLL_ombres', OMB.mesh('ombres'), c='Structure')
for i, (x, y, z, col, level, dist, mode, n) in enumerate(LT):
    l = D.lights.new(f'{n}_{i:03d}' + ('_' + mode if mode else ''), 'POINT'); l.energy = level; l.color = col; l.use_custom_distance = True; l.cutoff_distance = dist; l.shadow_soft_size = .12; o = D.objects.new(l.name, l); o.location = (x, y, z); coll('Lampes').objects.link(o)
from collections import Counter
print('LAMPES', len(LT), dict(Counter(l[6] or 'fixe' for l in LT)), 'NEONS', len(PAN), 'allumes', len(lit), 'OMBRES', len(OMB.p))
