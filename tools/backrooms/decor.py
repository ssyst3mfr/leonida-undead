DEC = Shape()
MARKS = []                                       # (axis key, height of the plane, box, layer): two pictures that overlap never share a plane
def mark(name, x, y, z, n, w, h, rot=0, force=None):   # picture on a wall (n = where it looks), the ceiling or the floor
    n = Vector(n); r = math.radians(rot); c = Vector((x, y, z))
    if abs(n.z) > .5: X, Y = Vector((math.cos(r), math.sin(r), 0)), Vector((-math.sin(r), math.cos(r), 0)); Y = Y * (1 if n.z > 0 else -1); first = .014 if n.z > 0 else .020
    else: X = Vector((-n.y, n.x, 0)); Y = Vector((0, 0, 1)); X, Y = X * math.cos(r) + Y * math.sin(r), Y * math.cos(r) - X * math.sin(r); c += n * t; first = .024
    P4 = [c - X * w / 2 - Y * h / 2, c + X * w / 2 - Y * h / 2, c + X * w / 2 + Y * h / 2, c - X * w / 2 + Y * h / 2]; k = tuple(round(v) for v in n); d = c.dot(n); lo, hi = [min(p[i] for p in P4) for i in range(3)], [max(p[i] for p in P4) for i in range(3)]
    used = {l for k2, d2, lo2, hi2, l in MARKS if k2 == k and abs(d2 - d) < .05 and all(n[i] or (lo[i] < hi2[i] and hi[i] > lo2[i]) for i in range(3))}; l = next(i for i in range(99) if i not in used); MARKS.append((k, d, lo, hi, l))
    DEC.poly('decal_' + name, [p + n * (first + .008 * l) for p in P4], [(0, 0), (1, 0), (1, 1), (0, 1)], n=n)
E, W, No, So, UP, DN = (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)
hz = lambda x, y: Z[zone(x, y)]['h']
def hole(x, y, w=.6, d=.6):                     # missing ceiling tile
    x, y = math.floor(x / .6) * .6 + w / 2, math.floor(y / .6) * .6 + d / 2; NEON.poly('vide', [(x - w / 2 + .02, y - d / 2 + .02, hz(x, y) - .013), (x + w / 2 - .02, y - d / 2 + .02, hz(x, y) - .013), (x + w / 2 - .02, y + d / 2 - .02, hz(x, y) - .013), (x - w / 2 + .02, y + d / 2 - .02, hz(x, y) - .013)], n=DN)
def fallen(x, y, rz, ry=0): obj('NOCOLL_dalle', Shape().box('plafond', (-.29, -.29, 0), (.29, .29, .015)).mesh('dalle'), T(x, y, .01, 0, ry, rz), 'Decor')
def smear(k, x, y, dx, dy, n, rz=0, dz=0, drz=0):   # the same object repeated: a glitch
    for i in range(n): put(k, x + dx * i, y + dy * i, dz * i, rz + drz * i, **soft)
# ---- lobby
put('chaise', 4.2, -10.0, rz=200); put('chaise', -8.8, -23.6, rz=150); put('fontaine_eau', -10.55, -9.0, rz=90); put('plante', 10.3, -24.3); put('telephone', -4.0, -20.6, rz=35, **soft); put('corbeille', -10.4, -17.0, **soft); put('panneau_sol', 3.6, -16.8, rz=30, **soft)
put('horloge', 0.2, -11.2 - t, 2.2, **soft); put('exit_', 5.0, -8.4, 2.4, 0, **soft); put('exit_', -9.4, -20, 2.4, 90, **soft)
put('chaise', 1.2 + .1, -15.4 + .55, .9, 160, 35, **soft)                                       # stuck in a pillar
put('chaise', -9.4, -14.0, 3.0, 40, 180, **soft); put('chaise', -8.6, -14.5, 3.05, 130, 168, **soft)   # sitting on the ceiling
put('fauteuil_vert', 9.3, -23.7, -.28, 215, 10, 6)                                               # sinking in the carpet
put('porte', 7.6 + .16, -13.6, .35, 90, 0, 4, **soft)                                            # door that leads nowhere
# ---- west
put('carton', -29.2, -24.2, rz=12); put('carton', -28.6, -24.4, rz=-20); put('carton_ouvert', -29.2, -23.5, rz=80); put('carton', -29.1, -24.2, .34, 40, **soft)
put('panneau_sol', -23.0, -18.6, rz=70, **soft); put('chaise', -12.2, -4.2, rz=-60); put('commode', -20.4, -24.55, rz=180); put('tele', -20.5, -24.55, .86, 180, **soft)
smear('chaise', -27.4, -16.9, -.0, .30, 7, 90, .02); put('lampadaire', -17.0, -8.0, 2.8, 0, 180, 6, **soft); put('table', -30.0, -13.0, .55, 20, 0, 24, coll_=True); put('chaise', -22.2 - .1, -22.4, 1.15, 30, 60, **soft)
put('matelas', -13.0, -24.0, 0, 84); hole(-13.0, -8.6); fallen(-12.8, -8.4, 25); hole(-24.6, -23.4, 1.2); fallen(-24.3, -22.9, 70, 0); fallen(-23.7, -23.5, 10)
put('echelle', -12.9, -18.9 + 1.4, 0, 90); hole(-13.2, -17.6)
# ---- east
put('bureau', 13.0, -24.2, 0, 180); put('ordinateur', 13.1, -24.2, .74, 180, **soft); put('chaise_bureau', 13.2, -23.2, 0, 20); put('chaise', 21.8, -20.9, rz=170); put('chaise', 23.4, -20.8, rz=195); put('chaise', 26.0, -22.4, rz=10); put('corbeille', 14.2, -24.4, **soft)
put('etagere', 29.65, -14.6, 0, -90); put('plante', 29.4, -24.4); put('table', 25.4, -10.0, 0, 8); put('chaise', 25.2, -9.2, rz=4); put('chaise', 26.3, -10.2, rz=-86); put('chaise', 24.2, -9.9, rz=100); put('telephone', 25.6, -10.0, .75, 60, **soft)
put('bureau', 22.0, -13.2, .5, 90, 14, 0); put('chaise_bureau', 23.0, -16.0, 2.9, 0, 180, **soft); smear('classeur', 12.1, -14.0, .12, -.16, 6, 180, .008, 3); solid('classeurs', (11.8, -15.3, 0), (13.0, -13.7, 1.35))
put('etagere', 15.6, -3.05, .3, 0, 0, -13); hole(27.6, -20.0); fallen(27.8, -19.6, 33)
# ---- chairs room
for x, y, a in ((-7.8, 1.6, 60), (-9.2, -4.6, 30), (-2.6, 2.4, 170), (-3.2, -4.8, -20), (0.2, -1.6, 250), (9.2, -1.0, 95), (1.6, -5.0, 200), (-6.0, .4, 120)): put('chaise', x, y, 0, a)
put('chaise', .2, -5.9, .24, 40, 86, **soft)
r_ = random.Random(5); 
for z_ in range(5):                                                                              # the big heap of the alcove
    for i in range([13, 10, 7, 5, 3][z_]):
        u = r_.uniform(-.92, .92) * (1 - z_ * .2); o = put(r_.choice(['chaise', 'chaise', 'chaise_rouge']), 1.0 + u * 1.9, 3.95 + r_.uniform(-.75, .55) * (1 - z_ * .1), 0, **soft); o.matrix_world = Matrix.Translation(o.location + Vector((0, 0, .44 + z_ * .40 + (i % 7) * .012 + (o.name[:12] == 'NOCOLL_chaise_r') * .006))) @ T(0, 0, 0, *(r_.choice([(0, 0), (180, 0), (90, 0), (-90, 15), (0, 90), (160, 20), (25, -20)]) if z_ else (0, 0)), r_.uniform(0, 360)) @ T(0, 0, -.44)
put('table', 1.0, 4.3, 1.1, 14, 12, 8, **soft); solid('tas', (-1.4, 3.05, 0), (3.4, 4.85, 2.4))
put('chaise', -10.9, -5.8, 1.1, 60, 0, 40, **soft); put('table', 6.4, 5.0, .9, 0, 0, 0); put('chaise', -1.0, -2.2, 3.02, 75, 180, **soft); put('chaise', .1, -2.6, 2.98, 190, 176, **soft)
# ---- sofa room : four sofas, one of them went wrong
put('table_basse', -25.3, 3.6); put('canape', -25.3, 1.5, 0, 180); put('canape', -25.3, 5.7, 0, 0); put('canape', -23.1, 3.6, 0, -90); put('canape', -29.95, 3.7, .22, 4, 0, 13); put('telephone', -25.1, 3.7, .42, 20, **soft)
put('lampadaire', -23.2, 6.0); put('lampadaire', -27.2, 1.0); put('commode', -20.45, -1.2, 0, -90); put('tele', -20.5, -1.2, .86, -90, **soft); put('plante', -29.3, -2.3); put('etagere', -29.6, 7.4, 0, 90); put('fauteuil', -28.4, 11.6, 0, 60); put('fauteuil_vert', -20.2, 8.2, .45, -70, 20, 12, coll_=True)
put('lit', -29.4, -.8 + .2, .35, 90, 0, 0) if 0 else put('lit', -17.4, 13.9, .3, 8, 14, 0); put('matelas', -13.6, 13.2, 0, 86); put('canape_brun', -13.0, -2.2, 0, 180); put('commode', -18.2, -2.55, 0, 180); put('horloge', -20 + t, 9.6, 1.9, 90, **soft)
put('frigo', -17.2, 1.0, -.7, 25, 8, 14); put('fauteuil', -18.4, 8.2, 2.88, 20, 180, **soft); put('table_basse', -13.6, 5.4, 0, 90); put('chaise', -13.4, 7.0, 0, -20); put('porte', -13.8, 10.4, 2.84, 0, 88, **soft); smear('fauteuil', -28.6, 13.0, .22, .10, 5, 200, .05, 6)
hole(-22.0, -1.2, 1.2); fallen(-22.2, -.8, 12); put('horloge', -30 + t, 1.4, 1.9, 90, **soft)
# ---- level fun
put('table_fete', -26.6, 19.6, 0, 90); put('table_fete', -22.4, 19.2, 0, 86)
for x, y, a in ((-27.6, 19.2, 90), (-25.6, 20.2, -90), (-26.6, 21.2, 0), (-23.4, 19.0, 95), (-21.4, 19.8, -80)): put('chaise_rouge', x, y, 0, a)
for i, (x, y, z_) in enumerate(((-28.8, 15.4, 0), (-28.5, 15.8, .2), (-28.9, 16.1, .1), (-20.2, 23.9, 0), (-20.5, 23.5, .25), (-19.9, 23.4, .1), (-27.3, 23.6, 1.1), (-22.3, 22.6, 1.15), (-25.0, 17.0, 1.18), (-20.6, 16.0, 1.12), (-29.3, 21.8, .9))): put(('ballon_rouge', 'ballon_bleu', 'ballon_jaune', 'ballon_rose')[i % 4], x, y, z_, i * 40, **soft)
for y in (15.2, 18.4, 21.6, 24.2):
    pts = [(-29.8 + i * .6, y, 2.72 - .35 * abs(math.sin(i * math.pi / 6))) for i in range(19)]; g = Shape().tube('cable', pts, .006, 4)
    for i, p in enumerate(pts[1:-1]): c = ('rouge', 'bleu', 'jaune_vif', 'vert', 'rose')[i % 5]; q = [(p[0] - .11, p[1], p[2]), (p[0] + .11, p[1], p[2]), (p[0], p[1], p[2] - .24)]; g.poly(c, q); g.poly(c, q[::-1])
    obj('NOCOLL_guirlande', g.mesh('guirlande'), c='Decor')
mark('fun', -24.6, 25, 2.25, So, 3.2, .8); mark('sourire', -30, 19.6, 1.6, E, 1.3, 1.3, 8); mark('sourire', -19, 16.4, 1.7, W, .9, .9, -12); mark('confettis', -24.6, 19.4, 0, UP, 5, 5); mark('confettis', -22, 22.4, 0, UP, 3.4, 3.4, 60); put('chaise_rouge', -29.95, 23.2, .7, 90, 0, 30, **soft)
# ---- north corridors
put('classeur', -18.55, 24.2, 0, 90); put('classeur', -18.5, 23.7, 0, 86); put('chaise', -8.4, 24.2, 0, 160); put('carton', 13.6, 24.4, 0, 8); put('carton', 13.5, 24.3, .34, 50, **soft); put('carton_ouvert', 12.8, 24.5, 0, -12); put('echelle', 3.0, 23.6, 0, 180); hole(3.0, 23.4)
put('bureau', 9.7, 5.75, 0, 180); put('ordinateur', 9.7, 5.75, .74, 200, **soft); put('chaise_bureau', 9.6, 6.9, 0, -30); put('etagere', 10.65, 8.4, 0, -90); put('panneau_sol', -1.6, 7.6, 0, 40, **soft); put('chaise', -9.8, 12.8, 0, 120); put('matelas', -9.4, 5.75, 0, 90); put('corbeille', 7.4, 5.6, **soft)
smear('porte', -11.6, 20.42, .16, .0, 9, 80, 0, 0) if 0 else smear('chaise', 8.6, 20.6, .0, .0, 1, 0); put('porte', -9.4, 20.4 + .16, 0, 0, 0, 0, **soft); put('porte', 6.0, 20.4 - .16, .5, 0, 0, 9, **soft); put('canape_brun', 11.6, 20.45, .25, 90, 10, 0); put('table', 5.2, 11.4, .7, 90, 0, 16); put('chaise', -16.6, 25.0, .5, 0, 30, **soft); put('lampadaire', -17.4, 15.2)
put('chaise', -13.0, 18.6, 2.82, 20, 180, **soft); put('commode', -12.4, 14.4, .0, 180); put('exit_', -1.0, 23.4, 2.3, 0, **soft); put('exit_', 12.0, 21.2, 2.3, 90, **soft); hole(9.0, 22.2, 1.2); fallen(9.2, 22.6, 44); fallen(8.6, 21.9, 5)
for x, y, a in ((-50.6, -8.5, 90), (50.6, -19, -90), (-1, 45.6, 0)): put('chaise', x, y, 0, a, **soft)         # alone at the end of the endless corridors
# ---- pool
put('rampe_inox', 16.6, 2.0, .0, 28, **soft); put('rampe_inox', 26.9, 7.2, .0, -78, **soft); put('transat', 12.4, -1.3, 0, 180); put('transat', 13.6, -1.4, 0, 172); put('transat', 28.9, 3.0, 0, -80) if 0 else None; put('bouee', 22.6, 4.2, -.18, 0, 6, **soft); put('bouee', 12.0, 6.2, 0, 0, **soft); put('panneau_sol', 21.8, -.0 + .1, 0, 15, **soft); put('plante', 12.0, 13.2); put('chaise', 18.8, 14.0, .8, 0, 40, **soft); put('chaise', 24.2, 6.4, -.52, 40, 12, 10, **soft); put('canape', 30.0, -1.6, .3, 90, 0, 0)
mark('soleil', 11, 11.6, 2.2, E, 3.4, 1.6); mark('soleil', 22.2, 14, 2.4, So, 5.6, 1.8); mark('soleil', 15.0, -3, 2.3, No, 4.4, 1.5); mark('caustique', 24.8, 14, 3.4, So, 3.4, 2.2); mark('caustique', 30, 1.6, 2.6, W, 3.6, 2.6); mark('caustique', 21, 5, 4.6, DN, 8, 8); mark('caustique', 17, 8, 4.6, DN, 5, 5, 70); mark('caustique', 11, -1.0 + 6.8, 3.3, E, 3.6, 1.6)
# ---- threshold
F = Shape(); yc = 19.6
for s_ in (-1, 1): F.box('acier_sombre', (28.9, yc + s_ * 1.75 - .28, 0), (29.85, yc + s_ * 1.75 + .28, 2.999)); F.box('danger', (28.86, yc + s_ * 1.75 - .28, .3), (28.9, yc + s_ * 1.75 + .28, .8)); F.box('neon', (28.87, yc + s_ * 1.52 - .02, .9), (28.9, yc + s_ * 1.52 + .02, 3.0)); F.tube('cable', [(29.2, yc + s_ * 2.0, 2.9), (29.0, yc + s_ * 2.5, 2.2), (29.2, yc + s_ * 2.9, .6), (28.6, yc + s_ * 3.4, .05), (27.6, yc + s_ * 3.8, .04)], .05, 8); F.tube('cable', [(29.5, yc + s_ * 2.0, 2.5), (29.4, yc + s_ * 2.7, 1.2), (29.5, yc + s_ * 3.6, .05), (27.0, yc + s_ * 4.6, .04)], .035, 8)
F.box('acier_sombre', (28.9, yc - 2.03, 3.0), (29.85, yc + 2.03, 3.6)); F.box('danger', (28.86, yc - 1.4, 3.15), (28.9, yc + 1.4, 3.45)); F.poly('portail', [(29.83, yc - 1.47, 0), (29.83, yc + 1.47, 0), (29.83, yc + 1.47, 3.0), (29.83, yc - 1.47, 3.0)], [(1, 0), (0, 0), (0, 1), (1, 1)], n=W)
for i in range(3): F.box('metal', (28.95 + i * .3, yc - 1.47, 2.9), (29.05 + i * .3, yc + 1.47, 3.0))
obj('portail', F.mesh('portail'), c='Decor'); mark('zone', 17, 22.9, 2.5, E, 2.6, 1.3)
put('armoire', 28.6, 24.4, 0, 0); put('armoire', 27.9, 24.4, 0, 0); put('armoire', 27.2, 24.4, 0, 0); put('bureau', 22.0, 24.4, 0, 0); put('ordinateur', 21.7, 24.45, .74, 0, **soft); put('ordinateur', 22.3, 24.45, .74, -12, **soft); put('chaise_bureau', 22.0, 23.4, 0, 190); put('bureau', 24.0, 24.4); put('ordinateur', 24.0, 24.45, .74, 8, **soft)
put('projecteur', 25.4, 16.6, 0, 125 - 180 + 180 - 0) if 0 else put('projecteur', 24.8, 16.0, 0, 128); put('projecteur', 24.8, 22.9, 0, 52); put('caisse', 18.0, 15.0, 0, 5); put('caisse', 18.9, 14.8, 0, -4); put('caisse', 18.3, 14.9, .6, 12); put('ventilateur', 28.0, 14.8, 0, 200); put('barriere', 26.6, 17.0, 0, 60); put('barriere', 26.6, 22.2, 0, -60); put('caisse', 29.2, 15.2, 0, 90)
C_ = Shape(); [C_.tube('cable', [(27.4, yc + a, .03), (25.6, yc + a * 1.1 + .3, .03 + a * .002), (23.6, yc + a * .9, .035 + a * .003), (22.4, 23.0 + a * .1, .05 + a * .006), (22.2, 24.1 + a * .02, .05 + a * .006)], .025, 6) for a in (-3.6, -3.4, 3.2, 3.5)]; obj('NOCOLL_cables', C_.mesh('cables'), c='Decor')
# ---- stains, writing, sockets, vents
for i, (x, y, w) in enumerate(((-3.0, -18.0, 2.2), (6.2, -21.0, 1.6), (-28.0, -16.6, 2.6), (-17.0, -20.4, 2.2), (-24.6, -10.0, 2.4), (-12.8, -14.0, 1.8), (15.4, -19.6, 2.0), (27.6, -17.0, 2.6), (13.4, -7.0, 1.8), (-6.4, -4.4, 1.8), (5.4, -.8, 2.2), (-21.8, 11.0, 2.4), (-13.0, 1.2, 2.2), (-9.4, 9.4, 2.6), (-.4, 13.6, 2.0), (-12.0, 22.6, 2.4), (7.0, 22.6, 2.2), (15.0, 17.2, 2.0), (3.4, 6.8, 1.8), (20.6, 18.4, 2.6))): mark('tache%d' % (i % 3), x, y, 0, UP, w, w * .9, i * 67)
for i, (x, y, w) in enumerate(((-1.4, -13.6, 1.8), (8.6, -20.2, 1.5), (-20.2, -19.0, 2.0), (-13.4, -7.6, 1.8), (-28.6, -13.4, 1.7), (20.2, -16.2, 1.8), (14.2, -11.2, 1.4), (-9.6, -2.0, 1.3), (-27.6, 5.6, 2.0), (-17.6, 11.0, 1.8), (-5.0, 7.4, 1.8), (-7.6, 22.0, 2.2), (9.8, 18.8, 1.8))): mark('tache%d' % ((i + 1) % 3), x, y, hz(x, y), DN, w, w * .85, i * 41)
for x, y, n in ((-11, -23.4, E), (-3.0, -25, No), (9.4, -7, So), (-30, -5.6, E), (-17, -17.6, So), (-18, -25, No), (-26.4, -3, So), (30, -10.6, W), (20.2, -14.2, So), (27.2, -3, So), (-11, -4.4, E), (-30, 11.6, E), (-17.4, -3, No), (-11, 12.4, E), (-7, 12.4, W), (3.2, 14.2, No), (-12.6, 25, So), (10.6, 25, So), (-8.6, 20.4, So)): mark('coulure', x, y, hz(x + n[0] * .5, y + n[1] * .5) - .7, n, 1.7, 1.4)
for x, y, n, w in ((-15, -13.2, E, 1.6), (-30, -20.6, E, 1.8), (-22.2, -23.8, E, 1.4), (-4.9, 9.6, So, 1.6), (-19, 19.4, E, 1.8), (-20, 12.4, W, 1.6), (15.0, -25, No, 1.6)): mark('moisi', x, y, .7, n, w, 1.3)
mark('ecrit1', 7.0, -7, 1.75, So, 0, 0) if 0 else mark('ecrit1', -7.6, -8.8, 1.7, W, 1.8, .9); mark('ecrit2', -24.4, -15, 1.7, No, 2.4, 1.2); mark('ecrit3', -30, 5.6, 1.9, E, 2.2, .55); mark('ecrit4', 1.4 + 1.9, 8.8, 1.6, So, 2.6, .65); mark('batons', -9.4, 20.4, 1.4, So, 1.2, 1.2); mark('batons', 20.2, -10.6, 1.5, No, 1.2, 1.2); mark('fleche', -15, -7.4, 1.5, E, 1, 1); mark('fleche', 17.4 - 8.6, 20.4, 1.5, So, 1.1, 1.1); mark('sourire', -53, -8.5, 1.5, E, 1.2, 1.2); mark('sourire', 50, 5.5, 1.7, W, 1.2, 1.2); mark('ecrit1', -1, 48, 1.5, So, 2.0, 1.0)
for x, y, a in ((-11 + t, -13.6, 90), (4.4, -25 + t, 180), (-1.2, -11.2 - t, 0), (-30 + t, -21, 90), (-16.6, -12.4 + t, 180), (30 - t, -5.0, -90), (20.8, -14.2 - t, 0), (-9.4, 5 - t, 0), (11 - t, 4.2, -90), (-30 + t, 6.2, 90), (-20 - t, 12.4, -90), (-4.0, 15.4 + t, 180), (-6, 25 - t, 0), (9.0, 20.4 - t, 0)): put('prise', x, y, .28, a, **soft)
for x, y in ((-3.6, -21.6), (6.6, -13.6 - 1), (-27.0, -9.2), (-17.4, -20.6), (26.4, -20.4), (16.2, -11.6), (3.0, -1.5), (-26.7, 3.3), (-13.2, 9.0), (-12.6, 18.6), (.3, 7.8), (11.4, 18.6)): put('grille', x, y, hz(x, y), **soft)

