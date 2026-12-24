# blender -b -t 8 -P scene.py -- <vue> <dossier> <largeur> <hauteur> <echantillons>
# Vues : hero, squad, street_on, street_off. Sort <vue>.npz : couleur, alpha, brume (profondeur), projection de la lune.
import sys, os, glob, random, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chars import *
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
view, outd, W, H, SPP = sys.argv[sys.argv.index('--') + 1:][:5]; W, H, SPP = int(W), int(H), int(SPP); outd = os.path.abspath(outd)
here = os.path.dirname(os.path.abspath(__file__)); rnd = random.Random(11)
clear(); sc = bpy.context.scene; col = sc.collection
P = {}
for f in sorted(glob.glob(here + '/chars_*.blend')):
    with bpy.data.libraries.load(f) as (src, dst): dst.objects = list(src.objects)
    for o in dst.objects: P[o.name] = o
def put(name, x, y, rz=0, s=1.0, z=0, mirror=False):
    o = bpy.data.objects.new(name + '_i', P[name].data); o.location = (x, y, z); o.rotation_euler = (0, 0, R(rz)); o.scale = (-s if mirror else s, s, s); col.objects.link(o); return o
def simple(name, base, rough=.8, metal=0, emit=None):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*base, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if emit: b.inputs['Emission Color'].default_value = (*emit[0], 1); b.inputs['Emission Strength'].default_value = emit[1]
    return m
def raw(V, name, m, smooth=False):
    ob = V.obj(name, m)
    if not smooth:
        for p in ob.data.polygons: p.use_smooth = False
    return ob
LIT = view != 'street_off'
hero = view in ('hero', 'squad')

# ---- sol mouille
def ground():
    me = bpy.data.meshes.new('sol'); me.from_pydata([(-400, -20, 0), (400, -20, 0), (400, 900, 0), (-400, 900, 0)], [], [(0, 1, 2, 3)])
    o = bpy.data.objects.new('sol', me); col.objects.link(o); m = bpy.data.materials.new('sol'); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']; L = nt.links.new; N = nt.nodes.new
    tc = N('ShaderNodeTexCoord'); n = N('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = .32; n.inputs['Detail'].default_value = 7; n.inputs['Roughness'].default_value = .62; L(tc.outputs['Object'], n.inputs['Vector'])
    r = N('ShaderNodeValToRGB'); L(n.outputs[0], r.inputs[0]); e = r.color_ramp.elements; e[0].position = .43; e[0].color = (.045,) * 3 + (1,); e[1].position = .6; e[1].color = (.5,) * 3 + (1,); L(r.outputs[0], b.inputs['Roughness'])
    g = N('ShaderNodeTexNoise'); g.inputs['Scale'].default_value = 38; g.inputs['Detail'].default_value = 5; L(tc.outputs['Object'], g.inputs['Vector'])
    bp = N('ShaderNodeBump'); bp.inputs['Distance'].default_value = .012; mu = N('ShaderNodeMath'); mu.operation = 'MULTIPLY'; L(r.outputs[0], mu.inputs[0]); mu.inputs[1].default_value = 1.1; L(mu.outputs[0], bp.inputs['Strength']); L(g.outputs[0], bp.inputs['Height']); L(bp.outputs[0], b.inputs['Normal'])
    c = N('ShaderNodeValToRGB'); L(g.outputs[0], c.inputs[0]); c.color_ramp.elements[0].color = (.012, .012, .013, 1); c.color_ramp.elements[1].color = (.05, .047, .045, 1); L(c.outputs[0], b.inputs['Base Color']); me.materials.append(m)
    y = simple('jaune', (.32, .2, .03), .6); V = Vol()
    for s in (-.13, .13): V.box(Vector((s, 200, .003)), (.05, 200, .002))
    raw(V, 'lignes', y)
    k = simple('trottoir', (.06, .057, .055), .85); V = Vol()
    for s in (-1, 1): V.box(Vector((s * 12.2, 200, .07)), (4.6, 220, .07))
    raw(V, 'trottoirs', k)
ground()

# ---- palmiers
def palm(name, seed, h):
    r = random.Random(seed); V = Vol(); pts = []; bx, by = r.uniform(-.9, .9), r.uniform(-.5, .5)
    for i in range(22):
        t = i / 21; pts.append(Vector((bx * t * t * 1.4, by * t * t, h * t)))
    for i in range(21): V.cap(pts[i], pts[i + 1], .2 - .075 * (i / 21) + (.016 if i % 2 else 0) + (.1 if i == 0 else 0), .2 - .075 * ((i + 1) / 21), seg=12, ends=False)
    trunk = raw(V, name + '_t', simple(name + 'T', (.07, .055, .04), .9), True); vs, fs = [], []; top = pts[-1]
    n = 30
    for i in range(n):
        az = 2 * math.pi * (i * .381966) + r.uniform(-.15, .15); k = i / n; el = R(72 - 118 * k + r.uniform(-7, 7)); L = r.uniform(2.3, 3.0) * (1 if k < .75 else .8); droop = r.uniform(1.0, 1.5)
        d = Vector((math.cos(az), math.sin(az), 0)); p = top.copy(); a = el; seg = 26
        for q in range(seg):
            t = q / seg; dirv = d * math.cos(a) + Vector((0, 0, math.sin(a))); p2 = p + dirv * L / seg; sd = dirv.cross(Vector((0, 0, 1))); sd = sd.normalized() if sd.length > .01 else Vector((1, 0, 0)); a -= droop * (1.5 * t + .25) / seg * 1.6
            w = .013 * (1 - t * .7); b = len(vs); vs += [p - sd * w, p + sd * w, p2 + sd * w, p2 - sd * w]; fs.append((b, b + 1, b + 2, b + 3))
            if t > .1:
                ll = .72 * math.sin(math.pi * min(1, .16 + .86 * t)) ** .7 + .05
                for s in (-1, 1):
                    if r.random() < .06: continue
                    e = (sd * s * .8 + dirv * .62 + Vector((0, 0, -.32 - .5 * r.random()))).normalized(); m = p + e * ll * .55; tip = p + e * ll + Vector((0, 0, -.16 * ll)); wv = dirv * .026
                    b = len(vs); vs += [p - wv, p + wv, m + wv * .8, m - wv * .8, tip]; fs += [(b, b + 1, b + 2, b + 3), (b + 3, b + 2, b + 4)]
            p = p2
    me = bpy.data.meshes.new(name); me.from_pydata([v[:] for v in vs], [], fs); me.materials.append(simple(name + 'F', (.035, .06, .025), .55)); o = bpy.data.objects.new(name, me); col.objects.link(o); trunk.parent = o; return o, trunk
PALMS = [palm('palm%d' % i, 40 + i, h) for i, h in enumerate((8.4, 9.8, 7.2))]
def putpalm(i, x, y, rz, s=1):
    for o in PALMS[i]:
        c = bpy.data.objects.new(o.name + '_i', o.data); c.location = (x, y, 0); c.rotation_euler = (0, 0, R(rz)); c.scale = (s,) * 3; col.objects.link(c)
for o in sum([list(p) for p in PALMS], []): o.location = (0, -300, 0); o.hide_render = True
ys = [19, 31, 45, 60, 78, 98, 122, 150] if hero else [15, 27, 40, 54, 70, 90, 115, 145]
for k, y in enumerate(ys):
    for s in (-1, 1): putpalm((k + (s > 0)) % 3, s * (8.7 + rnd.uniform(-.3, .5)), y + rnd.uniform(-1.5, 1.5) + (4 if s > 0 else 0), rnd.uniform(0, 360), rnd.uniform(.85, 1.1))

# ---- immeubles art deco le long de la rue + tours au loin
glass = simple('vitre', (.01, .012, .016), .12); lit = simple('fen', (.1, .06, .03), .5, emit=((1, .5, .19), 2.3)); teal = simple('neonT', (0, 0, 0), .5, emit=((.05, .85, .8), 16)); pink = simple('neonP', (0, 0, 0), .5, emit=((1, .08, .4), 16))
walls = [simple('mur%d' % i, c, .9) for i, c in enumerate([(.16, .13, .11), (.1, .13, .13), (.17, .11, .11), (.13, .13, .11)])]
VG, VL, VT, VP = Vol(), Vol(), Vol(), Vol()
def building(x, y, w, d, fl, side, k):
    V = Vol(); h = 3.4 * fl + 1; V.box(Vector((x, y, h / 2)), (w / 2, d / 2, h / 2)); V.box(Vector((x, y, h + .25)), (w / 2 + .18, d / 2 + .18, .25)); fx = x - side * w / 2
    V.box(Vector((fx - side * .35, y, h / 2 + 1.4)), (.38, .5, h / 2 + 1.4)); V.box(Vector((fx - side * .2, y, h + 1.2)), (.2, 1.9, .9))
    for f in range(fl):
        z = 3.4 * f + 2.1; V.box(Vector((fx - side * .35, y, z + 1.25)), (.38, d / 2 - .2, .07))
        n = max(2, int(d / 2.7))
        for i in range(n):
            yy = y - d / 2 + (i + .5) * d / n
            if abs(yy - y) < .7: continue
            on = LIT and not hero and rnd.random() < .34
            (VL if on else VG).box(Vector((fx - side * .03, yy, z)), (.05, d / n * .33, .78))
            fy = y - d / 2 - .02; xx = x - w / 2 + (i + .5) * w / n; (VL if LIT and not hero and rnd.random() < .3 else VG).box(Vector((xx, fy, z)), (w / n * .3, .05, .78))
    if LIT and not hero: (VT if (k // 2 + (side > 0)) % 2 else VP).box(Vector((fx - side * .8, y, h / 2 + 2.4)), (.05, .09, h / 2 - .6)); (VP if (k // 2 + (side > 0)) % 2 else VT).box(Vector((fx - side * .75, y, 3.75)), (.05, d / 2 - .3, .05))
    raw(V, 'imm', walls[k % 4])
y = 26 if hero else 21; k = 0
while y < 190:
    for s in (-1, 1): d = rnd.uniform(10, 15); building(s * (16.8 + 4.5), y + d / 2 + rnd.uniform(0, 2), 9, d, rnd.choice((2, 3, 3, 4)), s, k); k += 1
    y += 17
V = Vol()
for i in range(46):
    x = rnd.uniform(-190, 190); yy = rnd.uniform(330, 460); hh = rnd.uniform(14, 52) * (1.25 if abs(x) > 50 else .62); ww = rnd.uniform(7, 14); V.box(Vector((x, yy, hh / 2)), (ww / 2, 6, hh / 2))
    if rnd.random() < .5: V.box(Vector((x, yy, hh + 2)), (ww / 3.4, 4, 2.4))
    if rnd.random() < .35: V.box(Vector((x, yy, hh + 6)), (.25, .25, 6))
raw(V, 'tours', walls[1])

# ---- mobilier : lampadaires, cables, feux suspendus
metal = simple('metal', (.05, .05, .055), .45, .6); bulb = simple('ampoule', (1, .7, .4), .5, emit=((1, .5, .18), 60 if LIT and not hero else 0)); V, VB = Vol(), Vol()
lamps = [(s, y) for y in ((24, 52, 84, 120) if hero else (12.5, 33, 58, 88, 122)) for s in (-1, 1)]
for s, y in lamps:
    x = s * 7.7; V.cap((x, y, 0), (x, y, 7.2), .1, .06, seg=10); prev = Vector((x, y, 7.2))
    for i in range(1, 7): t = i / 6; q = Vector((x - s * 2.3 * t, y, 7.2 + .75 * math.sin(t * 1.9))); V.cap(prev, q, .05, .045, seg=8); prev = q
    V.box(prev + Vector((-s * .3, 0, -.02)), (.42, .14, .07)); VB.box(prev + Vector((-s * .3, 0, -.1)), (.3, .1, .015))
    if LIT and not hero:
        l = bpy.data.objects.new('l', bpy.data.lights.new('l', 'SPOT')); l.data.energy = 2600; l.data.color = (1, .53, .22); l.data.spot_size = R(125); l.data.spot_blend = .8; l.data.shadow_soft_size = .25; l.location = prev + Vector((-s * .3, 0, -.2)); col.objects.link(l)
ty = 38 if hero else 29
for s in (() if hero else (-1, 1)): V.cap((s * 9.4, ty, 0), (s * 9.4, ty, 8.6), .13, .09, seg=10)
def sag(a, b, d, r=.018, n=16):
    p = None
    for i in range(n + 1): t = i / n; q = Vector(a).lerp(Vector(b), t) - Vector((0, 0, d * 4 * t * (1 - t))); (V.cap(p, q, r, r, seg=6, ends=False) if p else None); p = q
if not hero: sag((-9.4, ty, 8.4), (9.4, ty, 8.4), .7)
for x in (() if hero else (-3.1, .9, 4.6)): V.cap((x, ty, 7.75), (x, ty, 7.35), .02, .02, seg=6); V.box(Vector((x, ty, 6.85)), (.17, .15, .5)); [V.cap((x, ty - .15, z), (x, ty - .33, z - .02), .13, .13, seg=10, ends=False) for z in (7.15, 6.85, 6.55)]
for h, dx in ((8.1, -10.6), (7.7, -10.2)):
    for i in range(6): sag((dx, 14 + i * 24, h), (dx, 38 + i * 24, h), .7, .014)
raw(V, 'mobilier', metal, True); raw(VB, 'ampoules', bulb)
for V_, n, m in ((VG, 'vitres', glass), (VL, 'fenetres', lit), (VT, 'neonsT', teal), (VP, 'neonsP', pink)):
    if V_.v: raw(V_, n, m)

# ---- voitures abandonnees
def car(name, color, seed, open_=False):
    V = Vol(); prof = [(-2.3, .42), (-2.32, .78), (-2.05, .95), (-1.25, 1.02), (-.75, 1.42), (.55, 1.45), (1.25, 1.03), (2.15, .93), (2.34, .74), (2.3, .4)]; n = len(prof)
    for hw, inset in ((.92, 0),):
        vs = []; 
        for s in (-1, 1): vs += [Vector((s * (hw - (.2 if z > 1.1 else .05 if z > .9 else 0)), x, z)) for x, z in prof]
        V.add(vs, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, n + i, n + (i + 1) % n, (i + 1) % n) for i in range(n)], Matrix.Identity(4))
    body = V.obj(name, simple(name + 'P', color, .28, .3), .035, 4); parts = [body]
    V = Vol()
    for x in (-1.42, 1.42):
        for s in (-1, 1): V.cap((s * .72, x, .33), (s * .95, x, .33), .335, .335, seg=22, ends=False)
    parts.append(raw(V, name + 'W', simple('pneu', (.012,) * 3, .9), True)); V = Vol()
    V.box(Vector((0, -1.02, 1.21)), (.66, .03, .2), Matrix.Rotation(R(-51), 3, 'X')); V.box(Vector((0, .92, 1.23)), (.66, .03, .2), Matrix.Rotation(R(58), 3, 'X'))
    for s in (-1, 1): V.box(Vector((s * .76, -.1, 1.2)), (.012, .72, .15), Matrix.Rotation(R(-s * 14), 3, 'Y'))
    parts.append(raw(V, name + 'G', glass)); V = Vol()
    for s in (-1, 1): V.box(Vector((s * .66, -2.3, .7)), (.17, .04, .07)); V.box(Vector((s * .7, 2.3, .74)), (.15, .04, .06))
    parts.append(raw(V, name + 'F', simple(name + 'F', (.06, .06, .06) if hero else (.5, .5, .48), .15, emit=((1, .8, .55), 5 if seed == 1 and LIT and not hero else .02)))); return parts
def putcar(parts, x, y, rz, roll=0, z=0):
    e = bpy.data.objects.new('e', None); col.objects.link(e); e.location = (x, y, z); e.rotation_euler = (0, R(roll), R(rz))
    for o in parts: o.parent = e
if hero: putcar(car('c1', (.05, .055, .06), 1), -6.1, 13.4, 28); putcar(car('c2', (.09, .02, .02), 2), 6.6, 17.5, -148); putcar(car('c3', (.05, .06, .06), 3), 3.9, 34, 80)
else: putcar(car('c1', (.05, .055, .06), 1), -5.4, 13.8, 24); putcar(car('c2', (.12, .025, .02), 2), 5.9, 18.5, -152); putcar(car('c3', (.05, .06, .06), 3), -2.9, 36, 76)
V = Vol()
for i in range(260):
    x = rnd.uniform(-8, 8); y = 4 + 46 * rnd.random() ** 1.6; s = rnd.uniform(.02, .11)
    if abs(x) < 1.6 and y < 12: continue
    V.box(Vector((x, y, s * .25)), (s, s * rnd.uniform(.4, 1.3), s * rnd.uniform(.08, .4)), Matrix.Rotation(rnd.uniform(0, 3), 3, 'Z') @ Matrix.Rotation(rnd.uniform(-.4, .4), 3, 'X'))
raw(V, 'debris', simple('debris', (.06, .055, .05), .9))

# ---- la horde
zs = ['reach', 'shamble', 'grasp', 'runner', 'dress', 'big', 'stump', 'cap']; spots = []
def free(x, y, d): return all((x - a) ** 2 + (y - b) ** 2 > d * d for a, b in spots)
def z(n, x, y, rz=0, s=1.0, m=False): spots.append((x, y)); put(n, x, y, rz, s, 0, m)
if hero:
    for a in [('reach', -2.5, 15.2, 14), ('dress', 2.35, 15.8, -16), ('grasp', -4.4, 17.2, 20), ('big', 4.55, 16.4, -20), ('shamble', -1.15, 19.5, 6), ('cap', 1.05, 20.2, -8), ('runner', 3.1, 20.4, -12), ('stump', -3.2, 21.2, 8), ('crawl', -3.7, 12.6, 24), ('shamble', -7.4, 16.8, 26, 1.02, True), ('reach', 7.6, 14.9, -26, 1.0, True), ('grasp', 6.1, 21.5, -14, 1, True)]: z(*a)
    N, y0, y1, dmin = 120, 22, 92, 1.0
else:
    for a in [('reach', .15, 9.3, 4), ('dress', 2.3, 10.4, -12), ('grasp', -3.0, 11.0, 18), ('shamble', -1.35, 13.2, 6), ('big', 3.5, 12.2, -18), ('runner', -1.2, 14.6, 4), ('cap', 2.0, 15.6, -10), ('stump', -4.3, 17.4, 14), ]: z(*a)
    N, y0, y1, dmin = 46, 17, 62, 1.25
t = 0
while N and t < 20000:
    t += 1; y = y0 + (y1 - y0) * rnd.random() ** 1.25; x = rnd.uniform(-1, 1) * min(8.2, 5.2 + y * .06)
    if not free(x, y, dmin): continue
    z(rnd.choice(zs), x, y, rnd.gauss(0, 13) - x * 1.4, rnd.uniform(.92, 1.08), rnd.random() < .5); N -= 1
if view == 'hero': put('surv1', 0, 10.4, 186, 1.0)
if not hero: put('surv2', -.92, 4.7, 176, 1.0)
if view == 'squad':
    for n, x, y, rz in (('surv3', -2.5, 10.6, 172), ('surv1', -.82, 9.9, 184), ('surv4', .92, 10.1, 176), ('surv2', 2.6, 10.4, 200)): put(n, x, y, rz)

# ---- lumieres
def sun(e, c, az, el, ang):  # direction d'ou vient la lumiere
    l = bpy.data.objects.new('s', bpy.data.lights.new('s', 'SUN')); l.data.energy = e; l.data.color = c; l.data.angle = R(ang); d = Vector((math.sin(R(az)) * math.cos(R(el)), math.cos(R(az)) * math.cos(R(el)), math.sin(R(el)))); l.rotation_euler = d.to_track_quat('Z', 'Y').to_euler(); col.objects.link(l); return d
sc.world = bpy.data.worlds.new('w'); sc.world.use_nodes = True; bg = sc.world.node_tree.nodes['Background']
if hero:
    moon = sun(7.5, (1, .2, .075), 0, 9.4, 2.2); sun(.22, (.45, .6, 1), 200, 40, 20); bg.inputs[0].default_value = (.03, .012, .012, 1); bg.inputs[1].default_value = .55
else:
    moon = sun(1.5 if LIT else 2.3, (.42, .58, 1), -14, 27, 1.2); bpy.data.objects['s'].visible_glossy = False; bg.inputs[0].default_value = (.012, .018, .034, 1); bg.inputs[1].default_value = .9 if LIT else .55
    l = bpy.data.objects.new('torche', bpy.data.lights.new('torche', 'SPOT')); l.data.energy = 260 if LIT else 900; l.data.color = (1, .95, .86); l.data.spot_size = R(34); l.data.spot_blend = .55; l.data.shadow_soft_size = .03; l.location = (-.82, 5.75, 1.42); l.rotation_euler = (Vector((.35, 12, 1.1)) - l.location).to_track_quat('-Z', 'Y').to_euler(); col.objects.link(l)
# reflet de la lune dans la route : disque et halo vus seulement par les reflets
for rad, e in (((60, 1.5), (190, .16)) if hero else ((13, 4.0),)):
    me = bpy.data.meshes.new('lune'); bm = bmesh.new(); bmesh.ops.create_circle(bm, cap_ends=True, segments=64, radius=rad); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new('lune', me); o.location = moon * 800; o.rotation_euler = (-moon).to_track_quat('Z', 'Y').to_euler(); col.objects.link(o)
    me.materials.append(simple('lune%d' % rad, (0, 0, 0), 1, emit=((1, .22, .08) if hero else (.6, .75, 1), e))); o.visible_camera = False; o.visible_diffuse = False; o.visible_shadow = False

# ---- camera et rendu
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); col.objects.link(cam); sc.camera = cam; cam.data.clip_end = 2000
if hero: cam.location = (0, 0, 1.12); cam.data.lens = 40; cam.rotation_euler = (R(90 + 6.4), 0, 0); 
else: cam.location = (.15, 0, 1.62); cam.data.lens = 30; cam.rotation_euler = (R(90 + 3.2), 0, R(1))
sc.render.resolution_x, sc.render.resolution_y = W, H; bpy.context.view_layer.update(); pm = world_to_camera_view(sc, cam, moon * 800)
sc.render.engine = 'CYCLES'; cy = sc.cycles; cy.device = 'CPU'; cy.samples = SPP; cy.use_adaptive_sampling = True; cy.adaptive_threshold = .03; cy.use_denoising = True; cy.max_bounces = 4; cy.diffuse_bounces = 2; cy.glossy_bounces = 3; cy.sample_clamp_indirect = 3; cy.caustics_reflective = cy.caustics_refractive = False
sc.render.film_transparent = True; vl = bpy.context.view_layer; vl.use_pass_mist = True; sc.world.mist_settings.start = 0; sc.world.mist_settings.depth = 200; sc.world.mist_settings.falloff = 'LINEAR'
sc.view_settings.view_transform = 'Raw' if 'Raw' in [v.name for v in type(sc.view_settings).bl_rna.properties['view_transform'].enum_items] else 'Standard'
im = sc.render.image_settings
try: im.media_type = 'MULTI_LAYER_IMAGE'
except Exception: pass
im.file_format = 'OPEN_EXR_MULTILAYER'; im.color_depth = '16'; p = os.path.join(outd, view); sc.render.filepath = p + '.exr'; bpy.ops.render.render(write_still=True)
import OpenImageIO as oiio
i = oiio.ImageInput.open(p + '.exr'); D = {}; k = 0
while i.seek_subimage(k, 0):
    sp = i.spec(); px = i.read_image(k, 0, 0, sp.nchannels, 'float'); part = sp.getattribute('name') or ''
    for c, n in enumerate(sp.channelnames): D[part + '|' + n] = px[..., c]
    k += 1
i.close(); print('CANAUX', list(D))
def ch(layer, c): return [v for n, v in D.items() if layer in n and n.split('|')[1].split('.')[-1] == c][0]
mk = [v for n, v in D.items() if 'Mist' in n][0]
np.savez_compressed(p + '.npz', rgb=np.stack([ch('Combined', c) for c in 'RGB'], -1).astype(np.float16), a=ch('Combined', 'A').astype(np.float16), mist=mk.astype(np.float32), moon=np.array([pm.x, 1 - pm.y]))
print('RENDU', view, mk.shape, tuple(pm))
