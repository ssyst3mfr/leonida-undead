# Morceaux des cartes construites par le mod (src/skymap.h) : py 1_pieces.py <sortie>
# Un dossier par morceau, au format de l'adaptateur (mode « carte ») : piece.mesh, bloc.txt (collision, une boite par ligne),
# couleur / surface / relief en BGRA. Origine au sol, sauf la dalle (dessus a z = 0) et la lampe (contre le plafond, z = 0).
import math, os, struct, sys
import numpy as np

H = 3.6
T = 0.1            # demi-epaisseur des murs
E = 0.098          # depassement a chaque bout : ferme les angles


def add(m, quad, n):
    V, I = m
    e1, e2 = np.subtract(quad[1][:3], quad[0][:3]), np.subtract(quad[2][:3], quad[0][:3])
    if np.dot(np.cross(e1, e2), n) < 0:
        quad.reverse()
    k = len(V)
    V += [(*q[:3], *n, *q[3:]) for q in quad]
    I += [k, k + 1, k + 2, k, k + 2, k + 3]


# tile : texture repetee tous les `tile` metres (murs, sol) ; rect : chaque face recoit cette partie de la texture.
def box(m, lo, hi, tile=None, rect=(0, 0, 1, 1)):
    for ax in range(3):
        u, v = [(1, 2), (0, 2), (0, 1)][ax]
        for s in (-1, 1):
            n = [0, 0, 0]
            n[ax] = s
            quad = []
            for a, b in ((0, 0), (1, 0), (1, 1), (0, 1)):
                p = [0, 0, 0]
                p[ax] = hi[ax] if s > 0 else lo[ax]
                p[u], p[v] = (lo, hi)[a][u], (lo, hi)[b][v]
                uv = (p[u] / tile, 1 - p[v] / (tile if ax == 2 else H)) if tile else \
                     (rect[0] + (rect[2] - rect[0]) * a, rect[3] - (rect[3] - rect[1]) * b)
                quad.append((*p, *uv))
            add(m, quad, n)


def tube(m, x0, x1, y, z, r, rect):  # cylindre le long de X, bouts fermes
    V, I = m
    k = 12
    c = [(math.cos(i * 2 * math.pi / k), math.sin(i * 2 * math.pi / k)) for i in range(k + 1)]
    at = lambda a: rect[0] + (rect[2] - rect[0]) * a
    for i in range(k):
        b = len(V)
        for x, w in ((x0, 0), (x1, 1)):
            for j in (i, i + 1):
                V.append((x, y + r * c[j][0], z + r * c[j][1], 0, *c[j], at(j / k), rect[1] + (rect[3] - rect[1]) * w))
        I += [b, b + 1, b + 3, b, b + 3, b + 2]
        for x, s in ((x0, -1), (x1, 1)):
            b = len(V)
            V += [(x, y, z, s, 0, 0, at(.5), rect[1])] + [(x, y + r * c[j][0], z + r * c[j][1], s, 0, 0, at(j / k), rect[1]) for j in (i, i + 1)]
            I += [b, b + 1, b + 2] if s > 0 else [b, b + 2, b + 1]


def noise(shape, amount, seed=3):
    return np.random.default_rng(seed).normal(0, amount, (*shape, 1)).astype(np.float32)


def flat(rgb, n=512):
    return np.ones((n, n, 3), np.float32) * np.float32(rgb) + noise((n, n), 0.006)


def rows(a, lo, hi, rgb, high=H):  # bande horizontale entre deux hauteurs en metres
    n = len(a)
    a[int(n * (1 - hi / high)):int(n * (1 - lo / high))] = rgb


def hazard(h, w, step=64):  # bandes jaunes et noires
    y, x = np.mgrid[0:h, 0:w]
    return np.where((((x + y) // (step // 2)) % 2 == 0)[..., None], np.float32((.78, .58, .08)), np.float32((.07, .07, .075)))


def floor():
    a = flat((.62,) * 3)
    a[:4] = a[-4:] = a[:, :4] = a[:, -4:] = .42
    return a


def wall():
    a = flat((.80,) * 3)
    a[:, :2] = a[:, -2:] = .60                    # joints
    rows(a, 1.02, 1.05, .45)
    rows(a, 1.05, 1.22, (.20, .42, .47))          # bande bleu-vert a hauteur de main
    rows(a, 1.22, 1.25, .45)
    rows(a, 0, .15, .35)                          # plinthe : on voit ou le mur touche le sol
    return a


def pillar():
    a = flat((.70, .70, .69))
    rows(a, 0, .15, .30)
    a[int(512 * (1 - 1.25 / H)):int(512 * (1 - .95 / H))] = hazard(int(512 * (1 - .95 / H)) - int(512 * (1 - 1.25 / H)), 512, 128)
    rows(a, 3.35, H, .35)
    return a


def frame():  # moitie gauche : montant peint, moitie droite : linteau raye
    a = flat((.17, .25, .30))
    a[:, 256:] = hazard(512, 256, 64)
    return a


def crate():
    n = 512
    a = np.ones((n, n, 3), np.float32) * np.float32((.42, .29, .17))
    grain = np.cumsum(np.random.default_rng(5).normal(0, 1, (n, n)), axis=1)
    grain = (grain - grain.mean(1, keepdims=True)) / (grain.std() + 1e-6)
    a *= 1 + .06 * grain[..., None].astype(np.float32)
    for k in range(6):                            # planches
        a[k * n // 6:k * n // 6 + 5] = (.12, .08, .05)
        a[k * n // 6 + 5:(k + 1) * n // 6] *= .88 + .24 * ((k * 7) % 5) / 4
    e = 52
    for s in (np.s_[:e], np.s_[-e:], np.s_[:, :e], np.s_[:, -e:]):
        a[s] = np.float32((.33, .22, .13)) * (1 + .05 * grain[s][..., None].astype(np.float32))
    for i in (e, n - e - 4):
        a[i:i + 4, e:n - e] = a[e:n - e, i:i + 4] = (.10, .07, .04)
    for y in (26, n - 26):                        # clous
        for x in (26, n // 2, n - 26):
            a[y - 5:y + 5, x - 5:x + 5] = .55
    return a


def lamp():
    a = flat((.93, .93, .92), 128)
    a[:8] = a[-8:] = a[:, :8] = a[:, -8:] = .45
    return a


def bench():  # gauche : assise, droite : pieds
    a = flat((.20, .42, .47))
    a[::64] = a[1::64] = a[2::64] = (.10, .20, .23)
    a[:, 256:] = .30
    return a


def pipe():  # gauche : tuyau clair, milieu : tuyau rouge, droite : colliers
    a = flat((.66, .67, .68))
    a[:, 170:340] = (.50, .10, .08)
    a[:, 340:] = .26
    return a


L, R = (.02, .02, .48, .98), (.52, .02, .98, .98)
P = {}  # nom -> (maillage, collisions, texture, (metal, rugosite))


def piece(name, tex, parts, solid=None, look=(0, .75), tubes=()):
    m = ([], [])
    for lo, hi, kw in parts:
        box(m, lo, hi, **kw)
    for t in tubes:
        tube(m, *t)
    P[name] = (m, solid or [(lo, hi) for lo, hi, _ in parts], tex, look)


piece('dalle', floor(), [((-11, -9, -.3), (11, 9, 0), dict(tile=2.))])
piece('mur4', wall(), [((-2 - E, -T, -.02), (2 + E, T, H + .02), dict(tile=4.))])
piece('mur12', wall(), [((-6 - E, -T, -.02), (6 + E, T, H + .02), dict(tile=4.))])
piece('pilier', pillar(), [((-.3, -.3, 0), (.3, .3, H), {})])
piece('cadre', frame(), [((-2, -.19, 0), (-1.7, .19, 2.8), dict(rect=L)), ((1.7, -.19, 0), (2, .19, 2.8), dict(rect=L)),
                         ((-2, -.19, 2.8), (2, .19, 3.05), dict(rect=R)), ((-2, -.17, 3.05), (2, .17, H), dict(rect=L))])
piece('caisses', crate(), [((-1., -.5, 0), (-.02, .5, .95), {}), ((.04, -.48, 0), (1., .46, .9), {}), ((-.62, -.4, .95), (.2, .4, 1.72), {})])
piece('lampe', lamp(), [((-.7, -.16, -.09), (.7, .16, 0), {})])
piece('banc', bench(), [((-.9, -.22, .40), (.9, .22, .47), dict(rect=L)), ((-.75, -.18, 0), (-.67, .18, .40), dict(rect=R)), ((.67, -.18, 0), (.75, .18, .40), dict(rect=R))],
      [((-.9, -.22, 0), (.9, .22, .47))])
piece('tuyaux', pipe(), [((x - .03, -.02, 2.98), (x + .03, .2, 3.32), dict(rect=(.72, .1, .95, .9))) for x in (-5.4, -1.8, 1.8, 5.4)],
      [((-6, -.02, 2.98), (6, .2, 3.32))], (0, .45), [(-6, 6, .1, 3.22, .07, (.02, .1, .30, .9)), (-6, 6, .1, 3.06, .045, (.36, .1, .63, .9))])


def save(path, a):
    h, w = a.shape[:2]
    b = np.full((h, w, 4), 255, np.uint8)
    b[..., :3] = (np.clip(a[..., ::-1], 0, 1) * 255 + .5).astype(np.uint8)
    with open(path, 'wb') as f:
        f.write(struct.pack('<II', w, h) + b.tobytes())


for name, ((V, I), solid, tex, look) in P.items():
    d = os.path.join(sys.argv[1], name)
    os.makedirs(d, exist_ok=True)
    v = np.array(V, '<f4')
    t = v[np.array(I)].reshape(-1, 3, 8)
    turn = np.einsum('ij,ij->i', np.cross(t[:, 1, :3] - t[:, 0, :3], t[:, 2, :3] - t[:, 0, :3]), t[:, 0, 3:6])
    assert (turn > 0).all(), name + ' : face a l\'envers'
    with open(os.path.join(d, 'piece.mesh'), 'wb') as f:
        f.write(struct.pack('<II', len(V), len(I)) + v.tobytes() + np.array(I, '<u4').tobytes())
    with open(os.path.join(d, 'bloc.txt'), 'w') as f:
        f.write('\n'.join(' '.join('%.3f' % x for x in (*lo, *hi)) for lo, hi in solid))
    one = np.ones((16, 16, 3), np.float32)
    save(os.path.join(d, 'couleur.bgra'), tex)
    save(os.path.join(d, 'surface.bgra'), one * (*look, 1))    # metal, rugosite, occlusion
    save(os.path.join(d, 'relief.bgra'), one * (.5, .5, 1))
    print(name, len(V), 'sommets', len(solid), 'collisions', v[:, :3].min(0).round(2), v[:, :3].max(0).round(2))
