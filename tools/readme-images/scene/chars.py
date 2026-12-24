# Personnages d'origine (zombies, survivants), palmiers, mobilier : tout est construit par du code, aucun modele importe.
import bpy, bmesh, math, random, sys
from mathutils import Vector, Matrix, noise
R = math.radians

def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def mat(name, base, rough=0.7, blood=0.0, spec=0.4, mottled=0.25, scale=9.0, emit=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes['Principled BSDF']
    b.inputs['Roughness'].default_value = rough
    if 'Specular IOR Level' in b.inputs: b.inputs['Specular IOR Level'].default_value = spec
    if emit:
        b.inputs['Emission Color'].default_value = (*emit[0], 1); b.inputs['Emission Strength'].default_value = emit[1]
    tc = nt.nodes.new('ShaderNodeTexCoord'); n1 = nt.nodes.new('ShaderNodeTexNoise'); n1.inputs['Scale'].default_value = scale
    n1.inputs['Detail'].default_value = 6; nt.links.new(tc.outputs['Object'], n1.inputs['Vector'])
    r1 = nt.nodes.new('ShaderNodeValToRGB'); nt.links.new(n1.outputs[0], r1.inputs[0])
    r1.color_ramp.elements[0].position = .32; r1.color_ramp.elements[1].position = .68
    r1.color_ramp.elements[0].color = (*[c * (1 - mottled * 2) for c in base], 1); r1.color_ramp.elements[1].color = (*[min(1, c * (1 + mottled)) for c in base], 1)
    out = r1.outputs[0]
    if blood > 0:
        n2 = nt.nodes.new('ShaderNodeTexNoise'); n2.inputs['Scale'].default_value = 4.2; n2.inputs['Detail'].default_value = 9
        n2.inputs['Roughness'].default_value = .68; nt.links.new(tc.outputs['Object'], n2.inputs['Vector'])
        r2 = nt.nodes.new('ShaderNodeValToRGB'); nt.links.new(n2.outputs[0], r2.inputs[0])
        r2.color_ramp.elements[0].position = .62 - .2 * blood; r2.color_ramp.elements[1].position = .66 - .2 * blood
        mx = nt.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'; nt.links.new(r2.outputs[0], mx.inputs[0])
        nt.links.new(out, mx.inputs[6]); mx.inputs[7].default_value = (.085, .004, .004, 1); out = mx.outputs[2]
    nt.links.new(out, b.inputs['Base Color'])
    bp = nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = .35; bp.inputs['Distance'].default_value = .01
    n3 = nt.nodes.new('ShaderNodeTexNoise'); n3.inputs['Scale'].default_value = 60; nt.links.new(tc.outputs['Object'], n3.inputs['Vector'])
    nt.links.new(n3.outputs[0], bp.inputs['Height']); nt.links.new(bp.outputs[0], b.inputs['Normal'])
    return m

# ------------------------------------------------------------ primitives fusionnees par remaillage en voxels
_sph = {}
def sph(seg):  # sphere unite (sommets, faces), gardee en memoire
    if seg not in _sph:
        n = seg // 2 + 2; vs = [Vector((0, 0, 1))]; fs = []
        for i in range(1, n):
            t = math.pi * i / n
            vs += [Vector((math.sin(t) * math.cos(2 * math.pi * k / seg), math.sin(t) * math.sin(2 * math.pi * k / seg), math.cos(t))) for k in range(seg)]
        vs.append(Vector((0, 0, -1))); last = len(vs) - 1
        for k in range(seg):
            k2 = (k + 1) % seg; fs.append((0, 1 + k, 1 + k2)); fs.append((last, 1 + (n - 2) * seg + k2, 1 + (n - 2) * seg + k))
            for i in range(n - 2): q = 1 + i * seg; fs.append((q + k, q + seg + k, q + seg + k2, q + k2))
        _sph[seg] = (vs, fs)
    return _sph[seg]
class Vol:
    def __init__(s): s.v = []; s.f = []
    def add(s, vs, fs, M):
        o = len(s.v); s.v += [(M @ v)[:] for v in vs]; s.f += [tuple(i + o for i in f) for f in fs]
    def ell(s, c, r, rot=None, seg=20):
        s.add(*sph(seg), Matrix.Translation(c) @ (rot.to_4x4() if rot else Matrix.Identity(4)) @ Matrix.Diagonal((*r, 1)))
    def cap(s, a, b, ra, rb, seg=16, ends=True):
        a, b = Vector(a), Vector(b); d = b - a; L = d.length
        if L < 1e-5: return
        q = d.to_track_quat('Z', 'Y').to_matrix().to_4x4()
        c = [(math.cos(2 * math.pi * k / seg), math.sin(2 * math.pi * k / seg)) for k in range(seg)]
        vs = [Vector((x * ra, y * ra, 0)) for x, y in c] + [Vector((x * rb, y * rb, L)) for x, y in c]
        fs = [(k, (k + 1) % seg, seg + (k + 1) % seg, seg + k) for k in range(seg)] + [tuple(range(seg - 1, -1, -1)), tuple(range(seg, 2 * seg))]
        s.add(vs, fs, Matrix.Translation(a) @ q)
        if ends: s.ell(a, (ra,) * 3, seg=seg); s.ell(b, (rb,) * 3, seg=seg)
    def box(s, c, h, rot=None):
        vs = [Vector((x, y, z)) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        s.add(vs, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], Matrix.Translation(c) @ (rot.to_4x4() if rot else Matrix.Identity(4)) @ Matrix.Diagonal((*h, 1)))
    def obj(s, name, material, voxel=None, smooth=3, wob=0.0, wobs=8.0, seed=0, cut=None):
        me = bpy.data.meshes.new(name); me.from_pydata(s.v, [], s.f); me.update()
        ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
        if voxel:
            md = ob.modifiers.new('r', 'REMESH'); md.mode = 'VOXEL'; md.voxel_size = voxel; md.use_smooth_shade = True
            if smooth: ms = ob.modifiers.new('s', 'SMOOTH'); ms.factor = .5; ms.iterations = smooth
            dg = bpy.context.evaluated_depsgraph_get(); me2 = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
            ob.modifiers.clear(); ob.data = me2; me2.name = name
        me = ob.data; off = Vector((seed * 7.31, seed * 3.17, seed * 1.93))
        if wob:
            nrm = [v.normal.copy() for v in me.vertices]
            for v, n in zip(me.vertices, nrm):
                p = v.co * wobs + off
                v.co += n * wob * (noise.noise(p) + .6 * noise.noise(p * 2.3) + .35 * noise.noise(Vector((p.x * 1.5, p.y * 1.5, p.z * 6))))
        if cut:
            bm = bmesh.new(); bm.from_mesh(me)
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if cut(f.calc_center_median(), off)], context='FACES'); bm.to_mesh(me); bm.free()
        for p in me.polygons: p.use_smooth = True
        me.materials.clear(); me.materials.append(material)
        return ob

def direc(side, f, o=0, y=0):
    v = Vector((0, -math.sin(R(f)), -math.cos(R(f))))
    v = Matrix.Rotation(-side * R(o), 3, 'Y') @ v
    return Matrix.Rotation(side * R(y), 3, 'Z') @ v

def hand(V, wrist, d, up, curl=.5, spread=.12, side=1, s=1.0, fist=False):
    d = d.normalized(); sd = d.cross(up).normalized(); up = sd.cross(d).normalized()
    palm = wrist + d * .05 * s
    V.ell(palm, (.036 * s, .048 * s, .017 * s), Matrix((sd, d, up)).transposed())
    if fist: V.ell(palm + d * .03 * s, (.042 * s, .04 * s, .036 * s), Matrix((sd, d, up)).transposed()); return
    for i in range(4):
        a = (i - 1.5) / 1.5; k = curl * (1 + .35 * math.sin(i * 2.1 + side))
        b0 = palm + d * .04 * s + sd * a * .028 * s
        d1 = (d + sd * a * spread * 2 - up * k * .5).normalized(); d2 = (d + sd * a * spread * 2 - up * k * 1.7).normalized()
        L = (.045, .05, .047, .037)[i] * s
        b1 = b0 + d1 * L; b2 = b1 + d2 * L * .85
        V.cap(b0, b1, .0105 * s, .009 * s, seg=8); V.cap(b1, b2, .009 * s, .0065 * s, seg=8)
    t0 = palm - sd * .03 * s * side; t1 = t0 + (d * .6 - sd * side * .8 - up * .3).normalized() * .05 * s
    V.cap(t0, t1, .012 * s, .009 * s, seg=8); V.cap(t1, t1 + (d - up * .5).normalized() * .035 * s, .009 * s, .007 * s, seg=8)

def human(name, P, mats, seed=0, clean=False):
    """Pose P : angles en degres. Retourne la liste des objets (peau, haut, bas, chaussures, cheveux)."""
    rnd = random.Random(seed); g = lambda k, d: P.get(k, d)
    w = g('wide', 1.0); fat = g('fat', 0.0)
    T = Matrix.Rotation(R(g('twist', 0)), 3, 'Z') @ Matrix.Rotation(R(g('roll', 0)), 3, 'Y') @ Matrix.Rotation(R(g('lean', 8)), 3, 'X')
    T2 = T @ Matrix.Rotation(R(g('hunch', 14)), 3, 'X')
    hip = Vector((0, 0, .93)); waist = hip + T @ Vector((0, 0, .17)); chest = waist + T2 @ Vector((0, 0, .2)); neck = chest + T2 @ Vector((0, .01, .185))
    H = T2 @ Matrix.Rotation(R(g('hyaw', 0)), 3, 'Z') @ Matrix.Rotation(R(g('hroll', 0)), 3, 'Y') @ Matrix.Rotation(R(g('hpitch', -10)), 3, 'X')
    head = neck + (T2 @ Vector((0, -.035, .06))) + H @ Vector((0, -.012, .115))
    J = {}
    for s, k in ((1, 'r'), (-1, 'l')):
        sh = chest + T2 @ Vector((s * .172 * w, .0, .118 + g('shrug_' + k, 0)))
        ua, fa, ha = g('ua_' + k, (10, 12, 0)), g('fa_' + k, (25, 5, 0)), g('ha_' + k, None)
        el = sh + T2 @ direc(s, *ua) * .29; df = T2 @ direc(s, *fa); wr = el + df * .255
        dh = T2 @ direc(s, *(ha or fa))
        th, sn = g('th_' + k, (8, 4)), g('sn_' + k, (-8, 2)); hp = hip + Matrix.Rotation(R(g('twist', 0) * .3), 3, 'Z') @ Vector((s * .095 * w, 0, -.02))
        kn = hp + direc(s, *th) * .43; an = kn + direc(s, *sn) * .42
        J[k] = dict(s=s, sh=sh, el=el, wr=wr, dh=dh, hp=hp, kn=kn, an=an, foot=direc(s, 90 + g('ft_' + k, 0), 0, g('fy_' + k, 12)))
    low = min(J['r']['an'].z, J['l']['an'].z, hip.z - .1, J['r']['wr'].z + .06, J['l']['wr'].z + .06) - .085
    off = Vector((0, 0, -low))
    for k in J:
        for q in ('sh', 'el', 'wr', 'hp', 'kn', 'an'): J[k][q] = J[k][q] + off
    hip, waist, chest, neck, head = [p + off for p in (hip, waist, chest, neck, head)]
    # ---- peau
    V = Vol()
    V.ell(chest + T2 @ Vector((0, 0, .02)), (.155 * w, .105 + fat * .3, .19), T2); V.ell(waist, (.13 * w + fat * .5, .095 + fat, .15 + fat * .3), T); V.ell(hip, (.15 * w, .105 + fat * .4, .12), T)
    V.cap(neck - T2 @ Vector((0, 0, .05)), head - H @ Vector((0, -.0, .06)), .056 * w, .05, seg=14)
    V.ell(head + H @ Vector((0, .012, .02)), (.074, .094, .1), H); V.ell(head + H @ Vector((0, -.035, -.045)), (.056, .06, .065), H)
    jaw = g('jaw', .03); V.ell(head + H @ Vector((0, -.05, -.085 - jaw * .7)), (.043, .045, .024), H)
    V.ell(head + H @ Vector((0, -.095, -.012)), (.012, .02, .024), H); V.ell(head + H @ Vector((0, -.078, .028)), (.052, .018, .013), H)
    for s in (1, -1): V.ell(head + H @ Vector((s * .076, .01, -.005)), (.009, .02, .03), H); V.ell(head + H @ Vector((s * .045, -.07, -.03)), (.02, .02, .02), H)
    for k, j in J.items():
        s = j['s']; V.cap(neck - T2 @ Vector((0, 0, .03)), j['sh'], .056, .05 * w, seg=12); V.ell(j['sh'], (.052 * w,) * 3)
        V.cap(j['sh'], j['el'], .052 * w, .038, seg=12)
        if g('stump', '') == k: V.cap(j['el'], j['el'].lerp(j['wr'], .35), .038, .03, seg=12)
        else:
            m = j['el'].lerp(j['wr'], .3); V.cap(j['el'], m, .038, .042, seg=12); V.cap(m, j['wr'], .042, .025, seg=12)
            upv = T2 @ Vector((0, 0, 1)); upv = upv if abs(upv.dot(j['dh'])) < .85 else T2 @ Vector((0, -1, 0))
            hand(V, j['wr'], j['dh'], upv, g('curl', .5), g('spread', .16), s, 1.08, g('fist', False))
        V.cap(j['hp'], j['kn'], .078 * w, .052, seg=14); m = j['kn'].lerp(j['an'], .3); V.cap(j['kn'], m, .052, .055, seg=12); V.cap(m, j['an'], .055, .036, seg=12)
        V.cap(j['an'], j['an'] + j['foot'] * .12 - Vector((0, 0, .03)), .04, .03, seg=10)
    objs = [V.obj(name + '_skin', mats['skin'], .0076, 2, .0 if clean else .004, 14, seed)]
    # ---- haut
    top = g('top', 'tee')
    if top:
        V = Vol(); e = .016 + (.006 if clean else .012)
        V.ell(chest + T2 @ Vector((0, 0, .02)), (.155 * w + e, .105 + fat * .3 + e, .2), T2); V.ell(waist, (.138 * w + fat * .5 + e, .1 + fat + e, .17), T)
        V.cap(waist, hip - T @ Vector((0, 0, .1)), .135 * w + fat * .4 + e, .15 * w + fat * .3 + e * 1.7, seg=22, ends=False)
        V.cap(chest + T2 @ Vector((0, 0, .1)), neck, .1 * w, .066, seg=16)
        for k, j in J.items():
            V.cap(neck - T2 @ Vector((0, 0, .04)), j['sh'], .07, .06 * w, seg=12); V.ell(j['sh'], (.062 * w,) * 3)
            if top != 'tank': V.cap(j['sh'], j['el'], .061 * w, .055, seg=14)
            if top in ('shirt', 'jacket'): V.cap(j['el'], j['wr'], .06, .05, seg=14)
        hemz = Vector(T.col[2])
        sleeve = g('sleeve', .5)
        def cut(p, o, J=J, hip=hip, hemz=hemz):
            n = noise.noise(p * 11 + o) + .5 * noise.noise(p * 27 + o)
            h = (p - hip).dot(hemz)
            for k, j in J.items():
                d = (j['el'] - j['sh']); t = (p - j['sh']).dot(d) / d.length_squared
                r = (p - j['sh'] - d * t).length
                if t > 0 and r < .1 and top == 'tee' and t > sleeve + (0 if clean else .28 * n): return True
                d2 = (j['wr'] - j['el']); t2 = (p - j['el']).dot(d2) / d2.length_squared
                if top in ('shirt', 'jacket') and t2 > 0 and (p - j['el'] - d2 * t2).length < .085: return t2 > .9 + (0 if clean else .3 * n - .15)
            if h < -.1 + (0 if clean else .09 * n): return True
            return (not clean) and noise.noise(p * 5.5 + o * 1.7) + .35 * noise.noise(p * 21 + o) > g('holes', .52)
        objs.append(V.obj(name + '_top', mats['top'], .0105, 3, .011 if not clean else .007, 7.5, seed + 1, cut))
    # ---- bas
    V = Vol(); e = .02; bot = g('bottom', 'pants')
    V.ell(hip, (.15 * w + e, .105 + fat * .35 + e, .135), T)
    if bot == 'dress':
        m = (J['r']['kn'] + J['l']['kn']) / 2; V.cap(hip + Vector((0, 0, .02)), m - Vector((0, 0, .02)), .155, .25, seg=30, ends=False)
    for k, j in J.items():
        if bot == 'dress': continue
        V.cap(j['hp'], j['kn'], .092 * w + e * .4, .073 + e * .3, seg=16)
        if bot == 'pants': V.cap(j['kn'], j['an'], .072 + e * .3, .068 + e * .4, seg=16)
    def cutb(p, o, J=J):
        n = noise.noise(p * 10 + o) + .5 * noise.noise(p * 26 + o)
        for k, j in J.items():
            if bot == 'pants':
                d = j['an'] - j['kn']; t = (p - j['kn']).dot(d) / d.length_squared
                if t > (.97 if clean else g('cuff_' + k, .88) + .22 * n) and (p - j['kn'] - d * t).length < .13: return True
            if bot == 'shorts':
                d = j['kn'] - j['hp']; t = (p - j['hp']).dot(d) / d.length_squared
                if t > .84 + (0 if clean else .13 * n) and (p - j['hp'] - d * t).length < .13: return True
        if bot == 'dress':
            zc = min(J['r']['kn'].z, J['l']['kn'].z) + .02
            if p.z < zc + .16 * n: return True
        return (not clean) and noise.noise(p * 5 + o * 2.1) + .35 * noise.noise(p * 19 + o) > .6
    objs.append(V.obj(name + '_bot', mats['bot'], .0115, 3, .012 if not clean else .008, 6.5, seed + 2, cutb))
    # ---- chaussures
    V = Vol()
    for k, j in J.items():
        if g('bare', '') == k: continue
        a = j['an']; f = j['foot']; V.cap(a + Vector((0, 0, .03)), a - Vector((0, 0, .03)), .05, .05, seg=12)
        V.cap(a - Vector((0, 0, .038)) - f * .03, a + f * .165 - Vector((0, 0, .05)), .045, .038, seg=12)
    if V.v: objs.append(V.obj(name + '_shoes', mats['shoes'], .009, 2))
    # ---- cheveux : meches effilees
    hair = g('hair', 'short')
    if hair:
        V = Vol(); n = {'short': 60, 'long': 150, 'bun': 40, 'thin': 34}[hair]
        if hair != 'thin': V.ell(head + H @ Vector((0, .024, .026)), (.08, .092, .09), H)
        for i in range(n):
            u = rnd.uniform(0, 2 * math.pi); v = rnd.uniform(.02, 1.3)
            d = Vector((math.sin(v) * math.cos(u), math.sin(v) * math.sin(u), math.cos(v)))
            if d.y < -.45 and d.z < .7: continue
            p = head + H @ Vector((d.x * .076, .016 + d.y * .094, .024 + d.z * .098)); out = H @ d
            L = {'short': .045, 'long': rnd.uniform(.26, .42), 'bun': .035, 'thin': .1}[hair] * rnd.uniform(.6, 1.15); k = 6 if hair == 'long' else 3
            r = {'short': .017, 'long': .013, 'bun': .017, 'thin': .008}[hair]; side = Vector((out.x, out.y, 0)); side = side.normalized() if side.length > .1 else Vector((0, 1, 0))
            for q in range(k):
                if hair == 'long': dn = side * max(0, .75 - .35 * q) + Vector((rnd.uniform(-.13, .13), rnd.uniform(-.08, .13), -.25 - .4 * q))
                else: dn = out * (.7 - .45 * q) + Vector((rnd.uniform(-.25, .25), rnd.uniform(-.1, .25), -(.35 + .75 * q) if hair == 'thin' else -.15))
                p2 = p + dn.normalized() * L / k; V.cap(p, p2, r * (1 - q / k * .7), r * (1 - (q + 1) / k * .7), seg=6); p = p2
        if hair == 'bun': V.ell(head + H @ Vector((0, .125, -.005)), (.042, .036, .042), H)
        objs.append(V.obj(name + '_hair', mats['hair'], .0085, 1, .003, 30, seed))
    if g('cap', False):
        V = Vol(); V.ell(head + H @ Vector((0, .012, .045)), (.084, .102, .08), H); V.ell(head + H @ Vector((0, -.105, .045)), (.062, .07, .008), H @ Matrix.Rotation(R(8), 3, 'X'))
        objs.append(V.obj(name + '_cap', mats['cap'], .008, 2))
    return objs, dict(J=J, head=head, chest=chest, T2=T2)

# ------------------------------------------------------------ arme du survivant (forme generique)
def rifle(name, a, d, up, material):
    d = d.normalized(); sd = d.cross(up).normalized(); up = sd.cross(d); M = Matrix((d, sd, up)).transposed(); V = Vol()
    P = lambda x, y, z: a + M @ Vector((x, y, z))
    V.box(P(.02, 0, 0), (.17, .02, .035), M); V.box(P(.3, 0, .004), (.13, .018, .022), M); V.cap(P(.42, 0, .008), P(.62, 0, .008), .01, .01, seg=8, ends=False)
    V.box(P(.6, 0, .008), (.025, .015, .015), M); V.box(P(-.26, 0, -.02), (.12, .017, .032), M); V.box(P(.06, 0, -.11), (.024, .013, .08), M @ Matrix.Rotation(R(-14), 3, 'Y'))
    V.box(P(-.08, 0, -.08), (.017, .014, .05), M @ Matrix.Rotation(R(18), 3, 'Y')); V.cap(P(-.08, 0, .06), P(.08, 0, .06), .018, .018, seg=10); V.box(P(.3, .03, 0), (.05, .014, .014), M)
    return V.obj(name, material, .006, 1)

def machete(name, a, d, up, material):
    d = d.normalized(); sd = d.cross(up).normalized(); up = sd.cross(d); M = Matrix((d, sd, up)).transposed(); V = Vol()
    V.box(a + M @ Vector((-.02, 0, 0)), (.07, .014, .018), M); V.box(a + M @ Vector((.27, 0, .006)), (.22, .005, .03), M); V.box(a + M @ Vector((.47, 0, .016)), (.05, .005, .02), M @ Matrix.Rotation(R(-22), 3, 'Y'))
    return V.obj(name, material, .0045, 1)
