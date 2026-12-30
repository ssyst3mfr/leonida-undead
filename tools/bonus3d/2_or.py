# Bonus au sol : blender -b -P 2_or.py -- <dossier de 1_lire.py> : deplie, calcule creux et aretes, peint l'or use.
# Rend <nom>.mesh.json (sommets, normales, coordonnees, triangles) et <nom>_couleur.png, <nom>_surface.png (metal, rugosite, occlusion).
import bpy, json, math, os, sys
import numpy as np

root = sys.argv[sys.argv.index('--') + 1]
SIZE = {'crane': 1024, 'x2': 512, 'munitions': 1024, 'bombe': 512}
rng = np.random.default_rng(7)


def noise(n, cells):  # bruit doux qui se repete
    g = rng.random((cells, cells))
    t = np.arange(n) * cells / n
    i, f = t.astype(int), t % 1
    f = f * f * (3 - 2 * f)
    a, b = g[i % cells], g[(i + 1) % cells]
    r = a * (1 - f[:, None]) + b * f[:, None]
    return r[:, i % cells] * (1 - f) + r[:, (i + 1) % cells] * f


def save(path, a):
    h, w = a.shape[:2]
    im = bpy.data.images.new('x', w, h)
    im.colorspace_settings.name = 'Non-Color'
    q = np.ones((h, w, 4), np.float32)
    q[..., :3] = np.clip(a, 0, 1)
    im.pixels.foreach_set(q.ravel())
    im.filepath_raw, im.file_format = path, 'PNG'
    im.save()


sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.cycles.samples = 48
sc.render.bake.margin = 8
for n, size in SIZE.items():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    j = json.load(open(os.path.join(root, n + '.json')))
    me = bpy.data.meshes.new(n)
    me.from_pydata(j['pos'], [], j['tris'])
    part = me.attributes.new('part', 'FLOAT', 'POINT')  # munitions : les balles d'un cote, la caisse de l'autre
    part.data.foreach_set('value', [1.0 if n == 'munitions' and u[0] < 0.3 else 0.0 for u in j['uv']])
    o = bpy.data.objects.new(n, me)
    sc.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=1e-5)
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.004)
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))

    mat = bpy.data.materials.new(n)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    new = nt.nodes.new
    ao, bev, geo, dot, inv = new('ShaderNodeAmbientOcclusion'), new('ShaderNodeBevel'), new('ShaderNodeNewGeometry'), new('ShaderNodeVectorMath'), new('ShaderNodeMath')
    at, mix, em, out, img = new('ShaderNodeAttribute'), new('ShaderNodeCombineXYZ'), new('ShaderNodeEmission'), new('ShaderNodeOutputMaterial'), new('ShaderNodeTexImage')
    ao.inputs['Distance'].default_value, ao.samples = 0.12, 16
    bev.inputs['Radius'].default_value, bev.samples = 0.007, 8
    dot.operation, inv.operation, inv.inputs[0].default_value, at.attribute_name = 'DOT_PRODUCT', 'SUBTRACT', 1.0, 'part'
    link = nt.links.new
    link(bev.outputs[0], dot.inputs[0]), link(geo.outputs['Normal'], dot.inputs[1]), link(dot.outputs['Value'], inv.inputs[1])
    link(ao.outputs['AO'], mix.inputs[0]), link(inv.outputs[0], mix.inputs[1]), link(at.outputs['Fac'], mix.inputs[2])
    link(mix.outputs[0], em.inputs['Color']), link(em.outputs[0], out.inputs['Surface'])
    im = bpy.data.images.new(n, size, size, float_buffer=True)
    im.colorspace_settings.name = 'Non-Color'
    img.image = im
    nt.nodes.active = img
    me.materials.append(mat)
    bpy.ops.object.bake(type='EMIT')
    px = np.empty(size * size * 4, np.float32)
    im.pixels.foreach_get(px)
    px = px.reshape(size, size, 4)
    deep, edge, shell = np.clip(px[..., 0], 0, 1), np.clip(px[..., 1] * 9, 0, 1), px[..., 2] > 0.5

    grain = 0.5 * noise(size, 8) + 0.3 * noise(size, 32) + 0.2 * noise(size, 128)
    fine = rng.random((size, size))
    k = np.clip((deep - 0.25) / 0.65, 0, 1) ** 0.9
    k = np.clip(k * (0.82 + 0.36 * grain), 0, 1)[..., None]
    dark, gold, light = np.array([.34, .20, .05]), np.array([1., .745, .23]), np.array([1., .94, .64])
    shade = np.where(shell[..., None], np.array([1.0, .80, .62]), 1.0)  # les balles tirent vers le cuivre
    c = (dark * (1 - k) + gold * k) * shade
    w = (edge * (0.35 + 0.65 * grain))[..., None]
    c = c * (1 - w) + light * w
    c *= (0.96 + 0.08 * fine)[..., None]
    rough = np.clip(0.44 - 0.14 * edge + 0.22 * (1 - k[..., 0]) + 0.12 * (grain - 0.5), 0.2, 0.9)
    save(os.path.join(root, n + '_couleur.png'), c)
    save(os.path.join(root, n + '_surface.png'), np.dstack([np.full_like(rough, 0.35), rough, 0.35 + 0.65 * deep]))

    me = o.data
    me.calc_loop_triangles()
    uv, ids, V, I = me.uv_layers[0].data, {}, [], []
    # Les deux faces : le jeu cache l'envers, et l'aileron de la bombe comme la machoire du crane s'y voient.
    for t in me.loop_triangles:
        vs = [(*me.vertices[me.loops[l].vertex_index].co, *me.corner_normals[l].vector, uv[l].uv[0], 1 - uv[l].uv[1]) for l in t.loops]
        for tri, s in ((vs, 1), (vs[::-1], -1)):
            for v in tri:
                q = tuple(round(float(x) * (s if 3 <= a < 6 else 1), 5) + 0.0 for a, x in enumerate(v))
                if q not in ids:
                    ids[q] = len(V)
                    V.append(q)
                I.append(ids[q])
    json.dump({'V': V, 'I': I}, open(os.path.join(root, n + '.mesh.json'), 'w'))
    print('BONUS', n, len(V), 'sommets', len(I) // 3, 'triangles')
