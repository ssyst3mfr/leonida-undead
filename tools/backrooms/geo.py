# Drawing tools: polygons by material, then Blender meshes.
import bpy, bmesh, math, os
from mathutils import Matrix, Vector
HERE = os.path.dirname(os.path.abspath(__file__)); TEX = os.path.join(HERE, 'textures') + os.sep
# metres covered by one image ; roughness ; metal
SIZE = dict(papier_chevron=.8, papier_raye=1.6, papier_jaune=2.4, papier_pale=2.4, moquette=2.6, moquette_pale=2.6, plafond=1.2, carrelage=1.0, carrelage_bleu=1.0, bois=.9, bois_rouge=.9, bois_clair=.9, tissu_fleuri=.8, beton=2.4, danger=.5, eau=6)
ROUGH = dict(carrelage=.22, carrelage_bleu=.18, metal=.35, acier_sombre=.45, laiton=.3, bois=.5, bois_rouge=.45, bois_clair=.55, plastique=.5, plastique_noir=.4, blanc=.4, ballon=.25, ecran=.3)
METAL = dict(metal=.9, acier_sombre=.6, laiton=.9)
EMIT = dict(neon=6, ecran=2, neige=1.5, exit=1.2, portail=2.5)
NORM = {'papier_chevron', 'papier_raye', 'papier_jaune', 'papier_pale', 'moquette', 'moquette_pale', 'plafond', 'carrelage', 'carrelage_bleu', 'beton'}
_m = {}
def mat(name):
    if name in _m: return _m[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); m.use_backface_culling = True
    b.inputs['Roughness'].default_value = ROUGH.get(name, .9); b.inputs['Metallic'].default_value = METAL.get(name, 0)
    flat = dict(eau=(.045, .42, .40), verre=(.75, .85, .82))
    if name in flat: b.inputs['Base Color'].default_value = (*flat[name], 1)
    else:
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(TEX + name + '.png', check_existing=True); nt.links.new(t.outputs['Color'], b.inputs['Base Color'])
        if name.startswith('decal'): nt.links.new(t.outputs['Alpha'], b.inputs['Alpha']); m.surface_render_method = 'BLENDED'
        if name in EMIT: nt.links.new(t.outputs['Color'], b.inputs['Emission Color'])
        if name in NORM:
            q = nt.nodes.new('ShaderNodeTexImage'); q.image = bpy.data.images.load(TEX + name + '_n.png', check_existing=True); q.image.colorspace_settings.name = 'Non-Color'; k = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(q.outputs[0], k.inputs['Color']); nt.links.new(k.outputs[0], b.inputs['Normal'])
    if name in EMIT: b.inputs['Emission Strength'].default_value = EMIT[name]; pass
    if name == 'eau': b.inputs['Alpha'].default_value = .55; b.inputs['Roughness'].default_value = .05; m.surface_render_method = 'BLENDED'
    if name == 'verre': b.inputs['Alpha'].default_value = .16; b.inputs['Roughness'].default_value = .05; m.surface_render_method = 'BLENDED'
    _m[name] = m; return m

class Shape:                                   # list of (material, points, uvs, smooth)
    def __init__(s): s.p = []
    def poly(s, m, pts, uv=None, n=None, smooth=False):
        pts = [Vector(p) for p in pts]
        if n is not None:
            a = sum((pts[i].cross(pts[(i + 1) % len(pts)]) for i in range(len(pts))), Vector()) if len(pts) > 2 else Vector((0, 0, 1))
            c = (pts[1] - pts[0]).cross(pts[2] - pts[0]); a = c if c.length > 1e-9 else a
            if a.dot(Vector(n)) < 0: pts.reverse(); uv = uv and uv[::-1]
        if uv is None:
            q = (pts[1] - pts[0]).cross(pts[2] - pts[0]); k = max(range(3), key=lambda i: abs(q[i])); z = SIZE.get(m, .6); uv = [((p.y if k == 0 else p.x) / z, (p.y if k == 2 else p.z) / z) for p in pts]
        s.p.append((m, pts, uv, smooth)); return s
    def box(s, m, lo, hi, taper=1, skip=''):   # taper: size of the bottom compared to the top
        c = [(lo[i] + hi[i]) / 2 for i in range(3)]; P = []
        for i in range(8): z = hi[2] if i & 4 else lo[2]; k = 1 if i & 4 else taper; P.append(((hi[0] if i & 1 else lo[0]) * k + c[0] * (1 - k), (hi[1] if i & 2 else lo[1]) * k + c[1] * (1 - k), z))
        for tag, f, n in (('b', (0, 1, 3, 2), (0, 0, -1)), ('t', (4, 5, 7, 6), (0, 0, 1)), ('s', (0, 1, 5, 4), (0, -1, 0)), ('n', (2, 3, 7, 6), (0, 1, 0)), ('w', (0, 2, 6, 4), (-1, 0, 0)), ('e', (1, 3, 7, 5), (1, 0, 0))):
            if tag not in skip: s.poly(m, [P[i] for i in f], n=n)
        return s
    def bar(s, m, a, b, w, d=None):            # square bar between two points
        a, b = Vector(a), Vector(b); z = (b - a).normalized(); x = z.cross(Vector((0, 1, 0)) if abs(z.y) < .9 else Vector((1, 0, 0))).normalized(); y = z.cross(x); d = d or w; x *= w / 2; y *= d / 2
        A, B = [a - x - y, a + x - y, a + x + y, a - x + y], [b - x - y, b + x - y, b + x + y, b - x + y]
        for i in range(4): j = (i + 1) % 4; s.poly(m, [A[i], A[j], B[j], B[i]], n=(A[i] + A[j]) / 2 - a)
        s.poly(m, A, n=-z); s.poly(m, B, n=z); return s
    def lathe(s, m, prof, seg=12, c=(0, 0), cap=True, tile=None):   # prof: (radius, z) from bottom to top
        for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
            for i in range(seg):
                a, b = i * 2 * math.pi / seg, (i + 1) * 2 * math.pi / seg; f = lambda r, t, z: (c[0] + r * math.cos(t), c[1] + r * math.sin(t), z); pts = [f(r0, a, z0), f(r0, b, z0), f(r1, b, z1), f(r1, a, z1)]
                T = tile or SIZE.get(m, .6); R = max(r0, r1); k = round(2 * math.pi * R / T * 16) / 16 / seg if m.startswith('carrel') else R * 2 * math.pi / seg / T; uv = [(i * k, z0 / T), ((i + 1) * k, z0 / T), ((i + 1) * k, z1 / T), (i * k, z1 / T)]
                if r0 < 1e-5: pts, uv = pts[1:], uv[1:]
                elif r1 < 1e-5: pts, uv = pts[:3], uv[:3]
                h = Vector((math.cos((a + b) / 2) * (z1 - z0), math.sin((a + b) / 2) * (z1 - z0), r0 - r1)); s.poly(m, pts, uv, n=h if h.length > 1e-9 else (0, 0, 1), smooth=True)
        if cap:
            for (r, z), n in ((prof[0], -1), (prof[-1], 1)):
                if r > 1e-5: s.poly(m, [(c[0] + r * math.cos(i * 2 * math.pi / seg), c[1] + r * math.sin(i * 2 * math.pi / seg), z) for i in range(seg)], n=(0, 0, n))
        return s
    def tube(s, m, path, r, seg=8):
        path = [Vector(p) for p in path]; rings = []; prev = None
        for i, p in enumerate(path):
            t = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized(); x = prev - t * prev.dot(t) if prev else t.cross(Vector((0, 0, 1)) if abs(t.z) < .9 else Vector((1, 0, 0))); x.normalize(); prev = x; y = t.cross(x); rings.append([p + (x * math.cos(k * 2 * math.pi / seg) + y * math.sin(k * 2 * math.pi / seg)) * r for k in range(seg)])
        for i in range(len(rings) - 1):
            for k in range(seg): j = (k + 1) % seg; s.poly(m, [rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]], n=rings[i][k] + rings[i][j] - path[i] * 2, smooth=True)
        s.poly(m, rings[0], n=path[0] - path[1]); s.poly(m, rings[-1], n=path[-1] - path[-2]); return s
    def soft(s, m, lo, hi, r=.06, puff=0):     # cushion: box with round edges
        b = bmesh.new(); bmesh.ops.create_cube(b, size=1)
        for v in b.verts: v.co = Vector([(lo[i] + hi[i]) / 2 + v.co[i] * (hi[i] - lo[i]) for i in range(3)])
        bmesh.ops.bevel(b, geom=b.edges[:], offset=min(r, .49 * min(hi[i] - lo[i] for i in range(3))), segments=2, profile=.6, affect='EDGES'); 
        if puff:
            top = [f for f in b.faces if f.normal.z > .95]; q = bmesh.ops.inset_region(b, faces=top, thickness=.12 * min(hi[0] - lo[0], hi[1] - lo[1])); [v.co.__setattr__('z', v.co.z + puff) for f in top for v in f.verts]
        for f in b.faces: s.poly(m, [v.co.copy() for v in f.verts], smooth=True)
        b.free(); return s
    def add(s, o, M=None):
        M = M or Matrix(); s.p += [(m, [M @ p for p in pts], uv, sm) for m, pts, uv, sm in o.p]; return s
    def bounds(s): P = [p for q in s.p for p in q[1]]; return [min(p[i] for p in P) for i in range(3)], [max(p[i] for p in P) for i in range(3)]
    def mesh(s, name):
        V, F, U, S, I, mats, idx, seen, faces = [], [], [], [], [], [], {}, {}, set()
        for m, pts, uv, sm in s.p:
            if m not in idx: idx[m] = len(mats); mats.append(m)
            f = []
            for p in pts:
                k = (round(p.x, 4), round(p.y, 4), round(p.z, 4), sm)
                if k not in seen: seen[k] = len(V); V.append(tuple(p))
                f.append(seen[k])
            g = [i for i in range(len(f)) if f[i] != f[i - 1]]
            if len(set(f)) < 3: continue
            f = [f[i] for i in g]; uv = [uv[i] for i in g]; key = tuple(sorted(f))
            if key in faces: n0 = len(V); V += [V[i] for i in f]; f = list(range(n0, n0 + len(f)))
            faces.add(key); g = range(len(f)); F.append(f); U += [uv[i] for i in g]; S.append(sm); I.append(idx[m])
        me = bpy.data.meshes.new(name); me.from_pydata(V, [], F); l = me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv', [c for u in U for c in u]); [me.polygons[i].__setattr__('use_smooth', v) for i, v in enumerate(S)]; me.polygons.foreach_set('material_index', I)
        for m in mats: me.materials.append(mat(m))
        me.validate(); return me
def T(x=0, y=0, z=0, rx=0, ry=0, rz=0, s=1):
    r = math.radians; return Matrix.Translation((x, y, z)) @ Matrix.Rotation(r(rz), 4, 'Z') @ Matrix.Rotation(r(ry), 4, 'Y') @ Matrix.Rotation(r(rx), 4, 'X') @ Matrix.Scale(s, 4)
