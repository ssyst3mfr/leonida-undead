# Paid ways through: stacks of furniture (two halves that swing aside) and real doors.
OUT = .31                             # the hinge sits in the wall: once open, the stack stands beside the opening and not in it
def squash(v, lo, hi, m, k=None):              # keeps v between lo and hi, but two different depths stay different (no faces pressed onto one plane)
    k = k or m; return hi - k * math.exp((hi - k - v) / k) if v > hi - k else lo + m * math.exp((v - lo - m) / m) if v < lo + m else v
def pile(kind, w, r, v):              # v: 0 or 1, the two halves differ
    s = Shape(); j_ = random.Random(len(kind) * 7 + v); e = lambda: j_.uniform(-.011, .011); a = lambda k, x, y, z, rx=0, ry=0, rz=0, q=1: s.add(P[k], T(x + e(), y + e(), z + e() + .011, rx + e() * 90, ry + e() * 90, rz + e() * 90, q)); ch = lambda: r.choice(['chaise', 'chaise', 'chaise', 'chaise_rouge'])
    def chairs(z0, z1, sx=.47, sz=.40):         # chairs thrown in every direction
        z = z0
        while z < z1:
            x = .24
            while x < w: a(ch(), x + r.uniform(-.05, .05), r.uniform(-.08, .08), z + .25 + r.uniform(-.04, .04), *r.choice([(0, 0, 0), (180, 0, 0), (90, 0, 0), (-90, 0, 20), (0, 90, 0), (0, -90, 90), (150, 20, 40), (30, 160, 0)][:]) , .97) if 0 else s.add(P[ch()], T(x + r.uniform(-.05, .05), r.uniform(-.10, .10), z + .25) @ T(0, 0, 0, *r.choice([(0, 0, 0), (180, 0, 90), (90, 0, 0), (-90, 0, 20), (0, 90, 0), (0, -90, 90), (150, 20, 40), (30, 160, 0), (15, 0, 200)])) @ T(0, 0, -.42, e() * 350, e() * 350, e() * 350)); x += sx
            z += sz
    if kind == 'chaises': chairs(.12, 2.2, .44, .36)
    if kind == 'mixte':
        if v: a('etagere', .46, .06, 0, rz=0); a('commode', 1.12, .04, 0, rz=180, q=.95); a('carton', 1.2, 0, .82, rz=80); a('table', 1.0, .30, 1.45, rx=90); a('carton_ouvert', 1.25, -.05, 1.16, rz=15); a(ch(), .5, 0, 2.38, rx=180, rz=30); chairs(1.75, 2.3, .5, .38); s.add(P['matelas'], T(1.5, .05, 1.0) @ T(rx=90, rz=90, s=.95))
        else: a('commode', .66, 0, 0); s.add(P['porte'], T(1.05, .30, .02) @ T(ry=5)); a('carton', .3, -.1, .86, rz=12); a('fauteuil_vert', .75, 0, .86, rz=8, q=.8); a(ch(), .75, 0, 2.38, rx=180, rz=20); a('table', .75, .33, 1.95, rx=90); chairs(1.55, 2.2, .5, .38); a('classeur', 1.38, 0, 0, rz=90)
    if kind == 'bureau':
        for i in range(3): a('classeur', .26 + i * .5, r.uniform(-.04, .04), 0, rz=r.choice([0, 180, 176]))
        if v: a('bureau', .78, 0, 1.33, q=.98); a('chaise_bureau', .5, 0, 2.36, rx=180); a('ordinateur', 1.1, 0, 2.02, rz=15); a('carton', .4, -.1, 1.33, rz=6)
        else: a('ordinateur', .35, .05, 1.32, rz=20); a('carton', .95, 0, 1.32, rz=80); a('chaise_bureau', 1.25, 0, 2.3, rx=175); a('carton', .5, 0, 1.84, rz=-8); a('ordinateur', 1.2, -.05, 1.66, rz=190); a(ch(), .4, 0, 2.38, rx=180, rz=15); a('carton_ouvert', .85, .1, 2.02, rz=30)
    if kind == 'canapes':
        if v: a('canape', .82, 0, 0, q=.78); a('canape_brun', .82, 0, .66, rz=180, q=.78); a('canape', .8, .0, 1.32, rz=0, ry=3, q=.78); a('fauteuil_vert', .45, 0, 1.92, rx=180, q=.7) if 0 else a('fauteuil_vert', .45, 0, 1.90, q=.7); a(ch(), 1.15, 0, 2.38, rx=180, rz=70)
        else: a('canape', .02, 0, 1.0, ry=90, q=.98); s.add(P[r.choice(['canape', 'canape_brun'])], T(w - .02, 0, 1.0) @ T(ry=-90, s=.98)); a('fauteuil', .5, 0, 1.75, rx=-8, q=.8); a('fauteuil_vert', 1.15, .02, 1.72, rx=6, rz=180, q=.8); a(ch(), .8, 0, 2.38, rx=180); a('lampadaire', .85, -.35, .1, ry=8)
    if kind == 'piscine':
        for i in range(3): s.add(P['transat'], T(.32 + i * .48, .22 - .22 * (i % 2), .95) @ T(rx=90 if i % 2 else -90, rz=0, ry=0)); 
        a('bouee', .45 + .5 * v, -.28, 1.35 - .3 * v, rx=80); a('bouee', 1.15, .30, .75, rx=95); a('table', w / 2, .33, .42, rx=90); a('bouee', 1.1 - .7 * v, -.25, 2.0, rx=60, ry=20); chairs(1.7, 2.2, .5, .38); (a('classeur', .3, 0, 0), a('fontaine_eau', .72, 0, 0), a('classeur', 1.2, 0, 0, rz=90)) if v else a('commode', .9, .02, 0)
    for i in range(4): s.add(Shape().box('bois_clair' if i % 2 else 'bois', (-.75, -.012, -.09), (.75, .012, .09)), T(w / 2, r.uniform(-.06, .12), .5 + i * .52, ry=r.uniform(-28, 28)))
    q = Shape(); q.p = [(m, [Vector((squash(p.x, 0, w, .20, .07) + OUT, squash(p.y, -.33, .33, .17), squash(p.z, .004, 2.40, .16))) for p in pts], uv, sm) for m, pts, uv, sm in s.p]; q.box('bois', (OUT, -.06, .004), (OUT + .035, .06, 2.38)); return q          # the post stays on the hinge
def mirror(s): q = Shape(); q.p = [(m, [Matrix.Diagonal((-1, 1, 1)) @ p for p in pts][::-1], uv[::-1], sm) for m, pts, uv, sm in s.p]; return q
r = random.Random(21)
for n, price, ax, pos, a, b, kind, top_ in G:
    at = (lambda u: (u, pos, 0)) if ax == 'x' else (lambda u: (pos, u, 0)); R = 0 if ax == 'x' else 90; w = (b - a) / 2; name = f'DOOR_{n:02d}_{price}'
    if kind in ('porte', 'metal'):
        for side, u, tag in ((1, a, 'A'), (-1, b, 'B')):
            one = b - a < 1.7
            if one and side < 0: continue
            W = b - a if one else w; s = Shape(); (porte_ if kind == 'porte' else porte_metal_)(s, W - .031 - (.026 if one else 0), top_ - .022, x0=.026 if side > 0 else -W + .005, side=side) if kind == 'metal' else porte_(s, W - .031 - (.026 if one else 0), top_ - .022, x0=.026 if side > 0 else -W + .005, side=side)
            obj(name + ('' if one else '_' + tag), s.mesh(f'porte_{n}{tag}'), T(*at(u), rz=R), 'Portes')
        m = 'bois_rouge' if kind == 'porte' else 'acier_sombre'; f = Shape(); f.box(m, (a - .09, -.19, 0), (a + .022, .19, top_ + .09)); f.box(m, (b - .022, -.19, 0), (b + .09, .19, top_ + .09)); f.box(m, (a + .022, -.185, top_ - .012), (b - .022, .185, top_ + .085)); obj(f'NOCOLL_cadre_{n}', f.mesh('cadre'), T(*((0, pos, 0) if ax == 'x' else (pos, 0, 0)), rz=R), 'Portes')
    else:
        for side, u, tag in ((1, a, 'A'), (-1, b, 'B')):
            s = pile(kind, w, r, side < 0); u -= OUT * side; obj(f'{name}_{tag}', (s if side > 0 else mirror(s)).mesh(f'tas_{n}{tag}'), T(*at(u), rz=R), 'Portes')
