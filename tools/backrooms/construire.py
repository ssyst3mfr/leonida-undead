# Builds the backrooms map: blender -b --factory-startup -P construire.py  -> backrooms.blend, backrooms.glb, plan.json
import bpy, sys, os, math, random, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from mathutils import Vector, Matrix, geometry
from geo import Shape, T, SIZE, mat, EMIT
bpy.ops.wm.read_factory_settings(use_empty=True)
import meubles; from meubles import P, porte_, porte_metal_
rnd = random.Random(7); D = bpy.data; CO = {}
def coll(n):
    if n not in CO: CO[n] = D.collections.new(n); bpy.context.scene.collection.children.link(CO[n])
    return CO[n]
def obj(name, me, M=None, c='Structure'):
    o = D.objects.new(name, me); o.matrix_world = M or Matrix(); coll(c).objects.link(o); return o
# ---------------- zones ----------------
t = .15                                             # half thickness of the walls
Z = dict(
    LOB=dict(r=[(-11, 11, -25, -7)], h=3.0, wall='papier_chevron', floor='moquette', ceil='plafond', base='plinthe'),
    WES=dict(r=[(-30, -11, -25, -3)], h=2.8, wall='papier_jaune', floor='moquette', ceil='plafond', base='plinthe_brune'),
    EAS=dict(r=[(11, 30, -25, -3)], h=2.9, wall='papier_raye', floor='moquette_pale', ceil='plafond', base='plinthe_brune'),
    CHA=dict(r=[(-11, 11, -7, 5)], h=3.0, wall='papier_pale', floor='moquette_pale', ceil='plafond', base='plinthe'),
    SOF=dict(r=[(-30, -11, -3, 14)], h=2.9, wall='papier_jaune', floor='moquette', ceil='plafond', base='plinthe_brune'),
    FUN=dict(r=[(-30, -19, 14, 25)], h=2.8, wall='papier_raye', floor='moquette_pale', ceil='plafond', base='plinthe'),
    NOR=dict(r=[(-19, 11, 14, 25), (-11, 11, 5, 14), (11, 17, 14, 25)], h=2.8, wall='papier_jaune', floor='moquette', ceil='plafond', base='plinthe_brune'),
    POO=dict(r=[(11, 30, -3, 14)], h=4.6, wall='carrelage', floor='carrelage', ceil='carrelage', base=None),
    POR=dict(r=[(17, 30, 14, 25)], h=4.0, wall='beton', floor='beton', ceil='beton', base=None),
    V1=dict(r=[(-53, -30, -10, -7)], h=2.8, wall='papier_jaune', floor='moquette', ceil='plafond', base='plinthe_brune'),
    V2=dict(r=[(30, 53, -20.5, -17.5)], h=2.9, wall='papier_raye', floor='moquette_pale', ceil='plafond', base='plinthe_brune'),
    V3=dict(r=[(-2.5, .5, 25, 48)], h=2.8, wall='papier_jaune', floor='moquette', ceil='plafond', base='plinthe_brune'),
    V4=dict(r=[(30, 50, 4, 7)], h=3.0, wall='carrelage', floor=None, ceil='carrelage', base=None))
def zone(x, y):
    for n, z in Z.items():
        for a, b, c, d in z['r']:
            if a <= x <= b and c <= y <= d: return n
XS = sorted({v for z in Z.values() for r in z['r'] for v in r[:2]}); YS = sorted({v for z in Z.values() for r in z['r'] for v in r[2:]})
S = {}                                              # zone -> Shape of the structure
def sh(k): return S.setdefault(k, Shape())
FACE, PAN, POSE = [], [], []                        # wall faces, ceiling panels, furniture on the floor: used by lumiere.py
def quad(k, m, a, b, z0, z1, u0, n):                # vertical rectangle from a to b
    if z1 - z0 < .002: return
    FACE.append((k, tuple(a), tuple(b), z0, z1, tuple(n)))
    l = (Vector(b) - Vector(a)).length; s = SIZE[m]; f = -1 if m == 'papier_chevron' else 1
    sh(k).poly(m, [(*a, z0), (*b, z0), (*b, z1), (*a, z1)], [(u0 / s, f * z0 / s), ((u0 + l) / s, f * z0 / s), ((u0 + l) / s, f * z1 / s), (u0 / s, f * z1 / s)], n=(*n, 0))
SEG = []; BASE = Shape()
def wall(p, q, op=(), h=None, base=True, e=(0, 0), cap=None, mat_=None, th=t):
    """Wall from p to q (middle line). op: openings (start, end, bottom, top). h: half wall. e: extra length at both ends."""
    p, q = Vector(p), Vector(q); d = (q - p).normalized(); p = p - d * e[0]; q = q + d * e[1]; L = (q - p).length; n = Vector((-d.y, d.x)); SEG.append((p, q, op, h))
    ax = 0 if abs(d.x) > .999 else 1 if abs(d.y) > .999 else None; cuts = {0, L}
    if ax is not None: cuts |= {(v - p[ax]) * d[ax] for v in (XS, YS)[ax] if 0 < (v - p[ax]) * d[ax] < L}
    for o in op: cuts |= {o[0] + e[0], o[1] + e[0]}
    cuts = sorted(cuts); at = lambda s, w=0: p + d * s + n * w; top = lambda s: max([Z[k]['h'] for k in (zone(*at(s, .3)), zone(*at(s, -.3))) if k] or [3])
    for a, b in zip(cuts, cuts[1:]):
        if b - a < 1e-4: continue
        m = (a + b) / 2; H = h or top(m) + .02; spans = [(0, H)]
        for o in op:
            if o[0] + e[0] - 1e-4 <= a and b <= o[1] + e[0] + 1e-4: spans = [(0, o[2])] * (o[2] > .01) + [(o[3], H)]
        for z0, z1 in spans:
            for w in (1, -1):
                k = zone(*at(m, w * (th + .1)))
                if not k: continue
                u = (p[ax] + d[ax] * a) * d[ax] if ax is not None else a; quad(k, mat_ or Z[k]['wall'], at(a, w * th), at(b, w * th), z0, min(z1, Z[k]['h'] + .02) if z0 < Z[k]['h'] else z0, u, n * w)
                if z0 == 0 and base and Z[k]['base']: B_(Z[k]['base'], at(a, w * th), at(b, w * th), n * w)
            k = zone(*at(m, th + .1)) or zone(*at(m, -th - .1)); c = [(*at(a, th),), (*at(b, th),), (*at(b, -th),), (*at(a, -th),)]
            if z0 > 0: sh(k).poly(Z[k]['wall'], [(x, y, z0) for x, y in c], n=(0, 0, -1))
            if z1 < top(m) and not cap: sh(k).poly(Z[k]['wall'], [(x, y, z1) for x, y in c], n=(0, 0, 1))
        if cap: A, Bb = at(a - .04 * (a == 0)), at(b + .04 * (b == L)); sh(zone(*at(m, th + .1))).bar('bois_rouge', (*A, H + .025), (*Bb, H + .025), .05, th * 2 + .07) if ax == 0 else sh(zone(*at(m, th + .1))).box('bois_rouge', *box2(A, Bb, th + .035, H, H + .05))
    ends = [(0, -1, 0, None), (L, 1, 0, None)]
    for o in op: ends += [(o[0] + e[0], 1, o[2], o[3]), (o[1] + e[0], -1, o[2], o[3])]
    for s, w, z0, z1 in ends:
        k = zone(*at(s + w * .1)) or zone(*at(s - w * .1)) 
        if k is None: continue
        if z1 is None: k = zone(*at(s + w * .12)) or k
        quad(k, mat_ or Z[k]['wall'], at(s, th), at(s, -th), z0, z1 or h or Z[k]['h'] + .02, 0, d * w)
        if z0 == 0 and base and Z[k]['base'] and not (z1 and mat_): B_(Z[k]['base'], at(s, th), at(s, -th), d * w, .015)
def box2(a, b, w, z0, z1): return (min(a[0], b[0]) - (w if abs(a[0] - b[0]) < 1e-6 else 0), min(a[1], b[1]) - (w if abs(a[1] - b[1]) < 1e-6 else 0), z0), (max(a[0], b[0]) + (w if abs(a[0] - b[0]) < 1e-6 else 0), max(a[1], b[1]) + (w if abs(a[1] - b[1]) < 1e-6 else 0), z1)
def B_(m, a, b, n, ext=0):                          # skirting board
    a, b = Vector(a), Vector(b); d = (b - a).normalized() * ext; a, b = a - d, b + d; o = Vector(n) * .015; h = .11 if m == 'plinthe' else .08
    BASE.poly(m, [(*(a + o), 0), (*(b + o), 0), (*(b + o), h), (*(a + o), h)], n=(*n, 0)); BASE.poly(m, [(*a, h), (*b, h), (*(b + o), h), (*(a + o), h)], n=(0, 0, 1))
def line(pts, **k):                                 # broken line at right angles, corners closed
    for i, (a, b) in enumerate(zip(pts, pts[1:])): wall(a, b, e=(-t if i else 0, t if i < len(pts) - 2 else 0), **k)
def block(x0, x1, y0, y1): line([(x0 + t, y0 + t), (x1 - t, y0 + t), (x1 - t, y1 - t), (x0 + t, y1 - t), (x0 + t, y0 + t + t)])
def pillar(x, y, w=.9, k=None):
    k = k or zone(x, y); z = Z[k]; h = w / 2; SEG.append((Vector((x - h, y)), Vector((x + h, y)), (), None))
    for a, b, n in (((x - h, y - h), (x + h, y - h), (0, -1)), ((x + h, y - h), (x + h, y + h), (1, 0)), ((x + h, y + h), (x - h, y + h), (0, 1)), ((x - h, y + h), (x - h, y - h), (-1, 0))):
        quad(k, z['wall'], a, b, 0, z['h'], 0, n)
        if z['base']: B_(z['base'], a, b, n, .015)
    if z['base'] == 'plinthe': BASE.box('plinthe', (x - h - .02, y - h - .02, z['h'] - .12), (x + h + .02, y + h + .02, z['h'] - .001), skip='t')
# ---------------- gates : number, price, axis, position, start, end, kind, top ----------------
G = [(1, 750, 'y', -11, -21.6, -18.4, 'chaises', 2.45), (2, 750, 'y', 11, -22.0, -20.0, 'porte', 2.25), (3, 1000, 'x', -7, 3.4, 6.6, 'mixte', 2.45), (4, 1000, 'x', -3, -26.0, -24.0, 'porte', 2.25),
     (5, 1250, 'x', -3, 23.4, 26.6, 'piscine', 2.45), (6, 1250, 'x', 5, -6.6, -3.4, 'bureau', 2.45), (7, 1250, 'y', -11, 8.0, 11.2, 'canapes', 2.45), (8, 1500, 'x', 14, 13.0, 15.0, 'metal', 2.25),
     (9, 2500, 'y', 17, 18.4, 20.8, 'metal', 2.45), (10, 1000, 'x', 14, -25.4, -23.8, 'porte', 2.25), (11, 1000, 'y', -11, -.4, 2.8, 'chaises', 2.45), (12, 750, 'y', 11, -6.2, -4.6, 'porte', 2.25)]
gate = lambda *ids: {g[0]: g for g in G if g[0] in ids}
def op(n, start, sgn=1):                            # opening of gate n on a wall that starts at `start`
    g = next(g for g in G if g[0] == n); a, b = sorted(((g[4] - start) * sgn, (g[5] - start) * sgn)); return (a, b, 0, g[7])
# outer walls
wall((-30, -25), (30, -25), e=(t, t)); wall((-30, -25), (-30, 25), op=[(15, 18, 1.05, 2.45)])                       # west: endless corridor behind a half wall
wall((-30, 25), (30, 25), op=[(27.5, 30.5, 1.05, 2.45)], e=(t, t)); wall((30, -25), (30, 25), op=[(4.5, 7.5, 1.05, 2.5), (29, 32, .75, 2.6)])
for a, b in (((-53, -10), (-30, -10)), ((-53, -7), (-30, -7)), ((30, -20.5), (53, -20.5)), ((30, -17.5), (53, -17.5)), ((-2.5, 25), (-2.5, 48)), ((.5, 25), (.5, 48)), ((30, 4), (50, 4)), ((30, 7), (50, 7))): wall(a, b, e=(-t, 0) if a[0] in (30,) or a[1] == 25 else (0, -t))
for a, b in (((-53, -10), (-53, -7)), ((53, -20.5), (53, -17.5)), ((-2.5, 48), (.5, 48)), ((50, 4), (50, 7))): wall(a, b, e=(t, t))
# walls between zones
wall((-11, -25), (-11, -7), op=[op(1, -25)]); wall((11, -25), (11, -7), op=[op(2, -25)]); wall((-11, -7), (11, -7), op=[op(3, -11)], e=(-t, -t))
wall((-30, -3), (-11, -3), op=[op(4, -30)]); wall((-11, -7), (-11, 14), op=[op(11, -7), op(7, -7)]); wall((11, -7), (11, 14), op=[op(12, -7), (5.4, 10.4, 1.0, 2.3)])
wall((11, -3), (30, -3), op=[op(5, 11)]); wall((-11, 5), (11, 5), op=[op(6, -11)], e=(-t, -t)); wall((-30, 14), (-11, 14), op=[op(10, -30)]); wall((11, 14), (30, 14), op=[op(8, 11)]); wall((-19, 14), (-19, 25)); wall((17, 14), (17, 25), op=[op(9, 14)])
sh('CHA').box('verre', (10.985, -1.6, 1.0), (11.015, 3.4, 2.3))                                                      # window on the pool
for z in (1.0, 2.26): sh('CHA').box('metal', (10.96, -1.6, z), (11.04, 3.4, z + .04))
for y in (-1.592, .04, 1.70, 3.352): sh('CHA').box('metal', (10.967, y, 1.01), (11.033, y + .04, 2.29))
# ---- lobby
for x, y in ((-5.6, -19.2), (5.4, -18.6), (-6.2, -13.4), (1.2, -15.4)): pillar(x, y, 1.0)
line([(-11, -16.2), (-8.0, -16.2)]); line([(-2.6, -7), (-2.6, -11.2), (1.8, -11.2)]); line([(11, -15.6), (7.6, -15.6), (7.6, -12.2)]); wall((2.6, -25), (2.6, -21.8)); wall((-7.6, -25), (-7.6, -22.8)); wall((-7.6, -10.4), (-7.6, -7))
# ---- west corridors, every direction
block(-19, -15, -17.6, -12.4); wall((-27, -11), (-22.5, -6.5)); wall((-24, -13), (-19.4, -8.4)); line([(-30, -18.6), (-25.4, -18.6), (-25.4, -21.6)]); wall((-22.2, -25), (-22.2, -20.6)); wall((-15, -9.4), (-15, -5.8)); line([(-15, -25), (-15, -22.2), (-18.6, -22.2)])
wall((-26.8, -15), (-21.6, -15)); pillar(-18.6, -5.4, .8); pillar(-28.0, -4.9, .8); pillar(-13.0, -11.0, .6)
# ---- east : wide openings, half walls with a wood cap
block(18.4, 22.0, -14.2, -10.6); wall((11, -13.6), (18.4, -13.6), op=[(1.4, 6.2, 0, 2.4)]); wall((22, -12.4), (30, -12.4), op=[(1.6, 6.4, 0, 2.4)])
H = 1.05; wall((14.2, -17.4), (18.6, -17.4), h=H, cap=1); wall((21.4, -21.6), (26.6, -21.6), h=H, cap=1); wall((24.6, -18.6), (24.6, -15.4), h=H, cap=1); wall((13.6, -9.0), (17.2, -9.0), h=H, cap=1); wall((20.4, -8.0), (20.4, -3)); pillar(16.4, -21.4, .8); pillar(26.6, -7.0, .8); wall((18.6, -25), (18.6, -23.2))
# ---- chairs room : alcove
line([(-1.6, 5), (-1.6, 2.0)]); wall((3.6, 5), (3.6, 2.0)); pillar(-7.4, -1.2, .7); pillar(7.6, 2.2, .7)
# ---- sofa room
wall((-20, -3), (-20, 1.6)); line([(-20, 14), (-20, 6.2), (-16.6, 6.2)]); wall((-15.4, -3), (-15.4, -.6)); pillar(-15.2, 2.6, .8); pillar(-24.4, 9.4, .8); wall((-30, 9.0), (-27.6, 9.0))
# ---- north corridors
block(-7, -2.8, 9.6, 15.4); block(1.4, 5.2, 8.8, 14.2); wall((-14.4, 20.4), (-4.4, 20.4)); wall((1.8, 20.4), (12.6, 20.4)); wall((7.9, 5), (7.9, 10.6)); wall((7.4, 14.6), (10.4, 17.6)); wall((-15.4, 14), (-15.4, 16.8)); pillar(-10.6, 17.4, .8); pillar(-1.0, 18.2, .8); pillar(4.6, 17.4, .8); wall((14.2, 25), (14.2, 22.6)); pillar(-17.0, 21.6, .8)
# ---------------- floors and ceilings ----------------
def flat(k, m, x0, x1, y0, y1, z, up):
    n = math.ceil((x1 - x0) / 8), math.ceil((y1 - y0) / 8)
    for i in range(n[0]):
        for j in range(n[1]): a, b, c, d = x0 + (x1 - x0) * i / n[0], x0 + (x1 - x0) * (i + 1) / n[0], y0 + (y1 - y0) * j / n[1], y0 + (y1 - y0) * (j + 1) / n[1]; sh(k).poly(m, [(a, c, z), (b, c, z), (b, d, z), (a, d, z)], n=(0, 0, up))
for k, z in Z.items():
    for x0, x1, y0, y1 in z['r']:
        flat(k, z['ceil'], x0, x1, y0, y1, z['h'], -1)
        if z['floor'] and k != 'POO': flat(k, z['floor'], x0, x1, y0, y1, 0, 1)
# ---------------- pool ----------------
CP = [(16.0, 2.6), (19.0, .9), (22.6, .7), (26.2, 1.8), (27.4, 5.2), (26.9, 8.8), (24.6, 11.2), (22.2, 10.4), (21.6, 7.9), (20.2, 6.5), (18.8, 7.9), (18.4, 10.5), (16.2, 11.2), (14.7, 8.8), (14.6, 5.4)]
def spline(c, n=6):
    r = []
    for i in range(len(c)):
        a, b, d, e = (Vector(c[(i + k) % len(c)]) for k in (-1, 0, 1, 2))
        for j in range(n): u = j / n; r.append(.5 * (2 * b + (d - a) * u + (2 * a - 5 * b + 4 * d - e) * u * u + (3 * b - a - 3 * d + e) * u ** 3))
    return r
PO = spline(CP); N = len(PO); nor = [(lambda d: Vector((d.y, -d.x)))((PO[(i + 1) % N] - PO[i - 1]).normalized()) for i in range(N)]          # outside
inside = lambda x, y, P_=PO: sum((a.y > y) != (b.y > y) and x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x for a, b in zip(P_, P_[1:] + P_[:1])) % 2 == 1
def dist(x, y): p = Vector((x, y)); return min((p - (a + (b - a) * max(0, min(1, (p - a).dot(b - a) / (b - a).length_squared)))).length for a, b in zip(PO, PO[1:] + PO[:1]))
def tri(pts, edges, faces=()): v, e, f, *_ = geometry.delaunay_2d_cdt([Vector(p) for p in pts], edges, list(faces), 0, 1e-5); return v, f
rect = [(11, -3), (30, -3), (30, 14), (11, 14)]; grid = [(x, y) for x in range(12, 30, 3) for y in range(-1, 14, 3) if not inside(x, y) and dist(x, y) > .4]
v, f = tri(PO + rect + grid, [(i, (i + 1) % N) for i in range(N)] + [(N + i, N + (i + 1) % 4) for i in range(4)])
for q in f:
    c = sum((v[i] for i in q), Vector((0, 0))) / 3
    if not inside(*c): sh('POO').poly('carrelage', [(*v[i], 0) for i in q], n=(0, 0, 1))
gr = [(x / 2, y / 2) for x in range(28, 57) for y in range(0, 24) if inside(x / 2, y / 2) and dist(x / 2, y / 2) > .25]; v, f = tri(PO + gr, [(i, (i + 1) % N) for i in range(N)]); BA, CB, EAU = Shape(), Shape(), Shape()
for q in f:
    c = sum((v[i] for i in q), Vector((0, 0))) / 3
    if not inside(*c): continue
    deep = lambda i: 0 if i < N and (v[i] - PO[i]).length < 1e-4 else -.5 * min(1, dist(*v[i]) / 1.5)
    BA.poly('carrelage_bleu', [(*v[i], -.62) for i in q], n=(0, 0, 1)); CB.poly('blanc', [(*v[i], deep(i)) for i in q], n=(0, 0, 1)); EAU.poly('eau', [(*v[i], -.10) for i in q], n=(0, 0, 1))
u = 0
for i in range(N):
    j = (i + 1) % N; a, b, l = PO[i], PO[j], (PO[j] - PO[i]).length; m = -(nor[i] + nor[j]) / 2
    BA.poly('carrelage_bleu', [(*a, -.62), (*b, -.62), (*b, 0), (*a, 0)], [(u, 0), (u + l, 0), (u + l, .62), (u, .62)], n=(*m, 0))
    pr = [(-.03, -.02), (-.03, .03), (0, .055), (.27, .055), (.30, 0)]                                              # raised white rim
    for (r0, z0), (r1, z1) in zip(pr, pr[1:]): BA.poly('carrelage', [(*(a + nor[i] * r0), z0), (*(b + nor[j] * r0), z0), (*(b + nor[j] * r1), z1), (*(a + nor[i] * r1), z1)], [(u, r0 + z0), (u + l, r0 + z0), (u + l, r1 + z1), (u, r1 + z1)], n=(*(m * (z1 - z0 + .001)), .05), smooth=True)
    u += l
obj('NOCOLL_bassin', BA.mesh('bassin'), c='Piscine'); obj('COLL_bassin', CB.mesh('fond'), c='Collisions').hide_render = True; obj('NOCOLL_eau', EAU.mesh('eau'), c='Piscine')
for x, y, r in ((20.2, 9.6, .55), (13.2, 3.0, .5), (13.0, 11.8, .5), (28.4, 11.8, .5), (22.0, -1.2, .5), (28.6, 1.2, .5)): sh('POO').lathe('carrelage', [(r, 0), (r, 4.6)], 24, (x, y), cap=False); SEG.append((Vector((x - r, y)), Vector((x + r, y)), (), None))
sh('V4').poly('carrelage_bleu', [(30.1, 4.1, -.5), (50, 4.1, -.5), (50, 6.9, -.5), (30.1, 6.9, -.5)], n=(0, 0, 1)); E4 = Shape(); [E4.poly('eau', [(30.1 + i * 4, 4.1, .35), (34.1 + i * 4, 4.1, .35), (34.1 + i * 4, 6.9, .35), (30.1 + i * 4, 6.9, .35)], n=(0, 0, 1)) for i in range(5)]; obj('NOCOLL_eau_couloir', E4.mesh('eau4'), c='Piscine')
# curved wall in the north-east corner of the pool, like the picture
arc = [(30 - 4 + 4 * math.cos(a), 14 - 4 + 4 * math.sin(a)) for a in [i * math.pi / 16 for i in range(9)]]; u = 0
arc = [(29.92 - 2.6 + 2.6 * math.cos(i * math.pi / 16), 13.92 - 2.6 + 2.6 * math.sin(i * math.pi / 16)) for i in range(9)]
for a, b in zip(arc, arc[1:]): m = Vector((27.32, 11.32)) - (Vector(a) + Vector(b)) / 2; quad('POO', 'carrelage', a, b, 0, 4.6, u, m); u += (Vector(a) - Vector(b)).length
# ---------------- ceiling lights ----------------
def near(x, y, r):
    p = Vector((x, y))
    for a, b, o, h in SEG:
        if h: continue
        d = b - a; s = max(0, min(1, (p - a).dot(d) / d.length_squared)) * d.length
        if (p - a - d.normalized() * s).length < r and not any(q[0] < s < q[1] and q[2] == 0 and q[3] is None for q in o): return True
    return False
def blocks(x, y, l, s_):                             # a full wall stands between a place and a lamp
    a, b, o, h = s_
    if h: return False
    r = geometry.intersect_line_line_2d((x, y), l[:2], a, b); return r is not None and not any(q[2] == 0 and q[0] < (r - a).length < q[1] for q in o)
NEON = Shape()
def panel(x, y, alongx=True, dead=False, lamp=None, w=1.2, d=.6):
    k = zone(x, y); w, d = (w, d) if alongx else (d, w); x = round((x - w / 2) / .6) * .6 + w / 2; y = round((y - d / 2) / .6) * .6 + d / 2
    if k != 'POO' and near(x, y, .75) or any(abs(p[0] - x) < .9 and abs(p[1] - y) < .9 for p in PAN): return
    PAN.append((x, y, k, w, d))
def rows(x0, x1, dx, y0, y1, dy, ax=True, dead=.10):
    y = y0
    while y <= y1 + .01:
        x = x0
        while x <= x1 + .01: panel(x, y, ax, rnd.random() < dead); x += dx
        y += dy
rows(-9.0, 9.4, 3.6, -23.4, -8.4, 3.0); rows(-28.5, -12.5, 3.0, -23.4, -4.4, 3.0, False, .16); rows(12.6, 28.8, 3.0, -23.4, -4.4, 3.0, True, .08); rows(-9.6, 9.6, 2.4, -3.6, -3.6, 1, True, .06); rows(-9.6, 9.6, 2.4, .6, .6, 1, True, .06); rows(-8.6, 1.0, 9.6, 3.4, 3.4, 1); panel(1.0, 3.4)
rows(-28.2, -12.4, 3.6, -1.2, 12.6, 3.0, True, .14); rows(-27.6, -21.0, 3.0, 15.6, 23.6, 3.6, True, 0); rows(-17.4, 15.6, 2.4, 22.8, 22.8, 1, False, .10); rows(-17.4, 15.6, 3.0, 15.6, 19.0, 3.4, False, .12); rows(-9.6, 9.8, 3.0, 6.9, 12.9, 3.0, True, .12)
for x in range(-32, -53, -3): panel(x, -8.5, False, x < -47, lamp=x in (-32, -38, -44))
for x in range(32, 53, 3): panel(x, -19, False, x > 47, lamp=x in (32, 38, 44))
for y in range(27, 48, 3): panel(-1, y, True, y > 42, lamp=y in (27, 33, 39))
for x in (32.5, 38.5, 44.5): panel(x, 5.5, False)
for a, b, n in (((30.1, 4.15), (50, 4.15), (0, 1)), ((30.1, 6.85), (50, 6.85), (0, -1)), ((30.15, 4), (30.15, 7), (1, 0)), ((49.85, 4), (49.85, 7), (-1, 0))): quad('V4', 'carrelage_bleu', a, b, -.5, .01, 0, n)
for x, y in ((13.8, .2), (17.4, 4.6), (24.4, 4.6), (24.6, 9.2), (16.6, 9.0), (20.4, 12.6), (28.6, -1.0), (19.2, -1.6)): panel(x, y, True, w=2.4, d=1.2, lamp=True)
for x, y in ((19.2, 16.4), (19.2, 22.6), (24.0, 16.4), (24.0, 22.6), (22.0, 19.6)): panel(x, y, lamp=True)
# ---------------- furniture ----------------
ME = {k: s.mesh(k) for k, s in P.items()}; NB = {}
def put(k, x, y, z=0, rz=0, rx=0, ry=0, s=1, coll_=True, c='Decor'):
    NB[k] = NB.get(k, 0) + 1; (z == 0 and not rx and not ry and k not in ('grille', 'exit_', 'horloge', 'prise') and POSE.append((k, x, y, rz))); return obj(('' if coll_ else 'NOCOLL_') + f'{k}_{NB[k]:03d}', ME[k], T(x, y, z, rx, ry, rz, s), c)
def solid(n, lo, hi): o = obj('COLL_' + n, Shape().box('blanc', lo, hi).mesh('c_' + n), c='Collisions'); o.hide_render = True; return o
soft = dict(coll_=False)
# half walls in front of the endless corridors : nobody climbs over
for n, a, b in (('v1', (-30.1, -10, 0), (-29.9, -7, 2.8)), ('v2', (29.9, -20.5, 0), (30.1, -17.5, 2.9)), ('v3', (-2.5, 24.9, 0), (.5, 25.1, 2.8)), ('v4', (29.9, 4, 0), (30.1, 7, 3))): solid(n, a, b)
for a, b in (((-30, -10.15), (-30, -6.85)), ((30, -20.65), (30, -17.35)), ((-2.65, 25), (.65, 25))): sh('WES').box('bois_rouge', *box2(a, b, t + .035, 1.05, 1.10))
for y in (4.15, 6.85): sh('POO').box('carrelage', (29.8, y - .001, .75), (30.2, y + .001, .752))
exec(open(os.path.join(HERE, 'decor.py'), encoding='utf-8').read())
exec(open(os.path.join(HERE, 'portes.py'), encoding='utf-8').read())
exec(open(os.path.join(HERE, 'reperes.py'), encoding='utf-8').read())
# ---------------- objects, lamps, export ----------------
for k, s in S.items(): obj('MURS_' + k, s.mesh('murs_' + k))
obj('NOCOLL_plinthes', BASE.mesh('plinthes'))
exec(open(os.path.join(HERE, 'lumiere.py'), encoding='utf-8').read())
obj('NOCOLL_decals', DEC.mesh('decals'), c='Decor'); obj('NOCOLL_neons', NEON.mesh('neons'), c='Structure')
w = D.worlds.new('noir'); bpy.context.scene.world = w; w.use_nodes = True; next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND').inputs[0].default_value = (0, 0, 0, 1)
tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in D.objects if o.type == 'MESH'); print('OBJETS', len(D.objects), 'TRIANGLES', tris, 'FINI')
bpy.ops.file.pack_all(); bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'backrooms.blend'))
bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, 'backrooms.glb'), export_format='GLB', export_lights=True, export_apply=True, export_yup=True, export_animations=False, export_skins=False, export_morph=False, export_draco_mesh_compression_enable=False)
print('FINI')
