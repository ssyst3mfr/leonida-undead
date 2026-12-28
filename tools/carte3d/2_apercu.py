# Apercu de la carte : blender -b -P 2_apercu.py -- <morceaux de 1_pieces.py> <build/plan.txt> <dossier des images>
import bpy, math, os, struct, sys
import numpy as np
src, plan, out = sys.argv[sys.argv.index('--') + 1:]
KINDS = ['dalle', 'mur4', 'mur12', 'tuyaux', 'cadre', 'pilier', 'caisses', 'lampe', 'banc']
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
meshes = []
for name in KINDS:
    d = open(os.path.join(src, name, 'piece.mesh'), 'rb').read()
    nv, ni = struct.unpack_from('<II', d)
    v = np.frombuffer(d, '<f4', nv * 8, 8).reshape(-1, 8)
    idx = np.frombuffer(d, '<u4', ni, 8 + nv * 32).reshape(-1, 3)
    m = bpy.data.meshes.new(name)
    m.from_pydata(v[:, :3].tolist(), [], idx.tolist())
    uv = m.uv_layers.new()
    for i, k in enumerate(idx.ravel()):
        uv.data[i].uv = (float(v[k, 6]), 1 - float(v[k, 7]))
    b = open(os.path.join(src, name, 'couleur.bgra'), 'rb').read()
    w, h = struct.unpack_from('<II', b)
    px = np.frombuffer(b, np.uint8, offset=8).reshape(h, w, 4)[::-1][..., [2, 1, 0, 3]].astype(np.float32) / 255
    im = bpy.data.images.new(name, w, h)
    im.pixels.foreach_set(px.ravel())
    im.update()
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    t = mat.node_tree
    s = next(n for n in t.nodes if n.type == 'BSDF_PRINCIPLED')
    s.inputs['Roughness'].default_value = .75
    n = t.nodes.new('ShaderNodeTexImage')
    n.image = im
    t.links.new(n.outputs[0], s.inputs['Base Color'])
    m.materials.append(mat)
    meshes.append(m)
top = []
for l in open(plan):
    k, x, y, z, a = l.split()
    o = bpy.data.objects.new('o', meshes[int(k)])
    o.location = (float(x), float(y), float(z))
    o.rotation_euler[2] = math.radians(float(a))
    sc.collection.objects.link(o)
    if float(z) > 3:
        top.append(o)
    if int(k) == 7:
        li = bpy.data.lights.new('l', 'POINT')
        li.energy, li.shadow_soft_size = 90, .3
        lo = bpy.data.objects.new('l', li)
        lo.location = (float(x), float(y), 3.0)
        sc.collection.objects.link(lo)
for e in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT'):
    try:
        sc.render.engine = e
        break
    except TypeError:
        pass
sc.view_settings.view_transform = 'Standard'
sc.render.resolution_x, sc.render.resolution_y = 1280, 720
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c'))
sc.collection.objects.link(cam)
sc.camera = cam


def shot(name, at, look, lens):
    from mathutils import Vector
    cam.location = at
    cam.rotation_euler = (Vector(look) - Vector(at)).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = lens
    sc.render.filepath = os.path.join(out, name + '.png')
    bpy.ops.render.render(write_still=True)


shot('salle', (-12, -8.5, 1.7), (6, 5, 1.4), 20)
shot('reserve', (-19, -4.5, 1.7), (-28, 7, 1.2), 20)
shot('couloir', (-28, -20, 1.7), (28, -20, 1.5), 22)
for o in top:
    o.hide_render = True
shot('dessus', (0, -30, 52), (0, -1.5, 0), 30)
