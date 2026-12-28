# Machine Pack a Punch, a lancer dans Blender : blender -b --factory-startup -P 1_export.py -- <punch.glb> <sortie>
# Rend machine.mesh (repere du jeu : centre au sol, avant vers -Y) et les images brutes BGRA lues par l'adaptateur C#.
import bpy, os, struct, sys
import numpy as np

src, out = sys.argv[sys.argv.index('--') + 1:]
os.makedirs(out, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
obs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
pts = np.array([o.matrix_world @ v.co for o in obs for v in o.data.vertices])
lo, hi = pts.min(0), pts.max(0)
off = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]])
print('MACHINE taille', (hi - lo).round(3), 'demi', ((hi - lo) / 2).round(3))

# matiere du .glb -> groupe ; 5 = enseigne allumee (face avant du panneau)
GROUP = {'*7': 0, '_7#4': 1, 'Material': 2, '_1': 3, '*2': 4}
IMAGE = {0: 'new packa punch machine photo', 1: '_7', 3: '_1', 4: 'quickrevive texture'}
groups = {}
for o in obs:
    me, M = o.data, o.matrix_world
    N = M.to_3x3().inverted().transposed()
    me.calc_loop_triangles()
    uv = me.uv_layers[0].data
    for t in me.loop_triangles:
        g = GROUP[me.materials[t.material_index].name]
        n = (N @ t.normal).normalized()
        # inclinaison faible et grande surface : la vitre de l'enseigne, pas son cadre
        if g == 0 and o.name == 'Sign' and n.y < -0.95 and t.area > 0.05:
            g = 5
        vs = []
        for li in t.loops:
            p = np.array(M @ me.vertices[me.loops[li].vertex_index].co) - off
            q = (N @ me.corner_normals[li].vector).normalized()
            u = uv[li].uv
            vs.append((*p, *q, u[0], 1 - u[1]))
        # les tole fines n'ont qu'un cote dans le modele (« doubleSided ») : le jeu, lui, cache l'envers
        for tri, s in ((vs, 1), (vs[::-1], -1)):
            if s < 0 and g == 5:
                continue
            ids, V, I = groups.setdefault(g, ({}, [], []))
            for v in tri:
                k = (*[round(x, 5) for x in v[:3]], *[round(s * x, 3) for x in v[3:6]], round(v[6], 5), round(v[7], 5))
                if k not in ids:
                    ids[k] = len(V)
                    V.append(k)
                I.append(ids[k])

with open(os.path.join(out, 'machine.mesh'), 'wb') as f:
    f.write(struct.pack('<I', len(groups)))
    for g, (_, V, I) in sorted(groups.items()):
        f.write(struct.pack('<III', g, len(V), len(I)))
        f.write(np.array(V, '<f4').tobytes() + np.array(I, '<u4').tobytes())
        print('MACHINE groupe', g, len(V), 'sommets', len(I) // 3, 'triangles')


def save(name, a):  # a : h x w x 3, 0..1, premiere ligne en haut
    h, w = a.shape[:2]
    b = np.full((h, w, 4), 255, np.uint8)
    b[..., :3] = (np.clip(a[..., ::-1], 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(os.path.join(out, name + '.bgra'), 'wb') as f:
        f.write(struct.pack('<II', w, h) + b.tobytes())


def picture(g, w, h):
    im = bpy.data.images[IMAGE[g]].copy()
    im.scale(w, h)
    return np.array(im.pixels[:], np.float32).reshape(h, w, 4)[::-1, :, :3]


flat = np.ones((16, 16, 3), np.float32)
save('plat', flat * (0.5, 0.5, 1))
body = picture(0, 1024, 1024)
grey = body.mean(2)
save('g0', np.clip(body * 1.45, 0, 1))  # la photo d'origine est prise dans le noir
# metal, rugosite, occlusion : l'email clair est mat, les bords sombres de metal brillent
save('g0_s', np.stack([np.full_like(grey, 0.35), np.clip(0.62 - grey * 0.4, 0.3, 0.62), np.ones_like(grey)], 2))
save('g5', np.clip(body * 1.25, 0, 1))
save('g1', np.clip(picture(1, 64, 32) * 1.45, 0, 1))
save('g1_s', flat * (0.3, 0.5, 1))
rng = np.random.default_rng(7)  # rouleaux : acier brosse
brush = np.repeat(rng.normal(0, 1, (256, 1)), 256, 1) + rng.normal(0, 0.35, (256, 256))
save('g2', np.stack([0.62 + 0.035 * brush] * 3, 2))
save('g2_s', np.stack([np.full((256, 256), 0.95), np.clip(0.3 + 0.05 * brush, 0.15, 0.5), np.ones((256, 256))], 2))
save('g3', picture(3, 256, 256))
save('g3_s', flat * (0.0, 0.7, 1))
save('g4', picture(4, 1024, 512))
save('g4_s', flat * (0.2, 0.55, 1))
