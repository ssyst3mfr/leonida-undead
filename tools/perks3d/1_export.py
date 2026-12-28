# Machines a atouts : blender -b perk_machines.blend -P 1_export.py -- <textures> <retouches> <sortie>
# <retouches> : dossier d'images qui passent avant celles de <textures>.
# Rend, par machine, <nom>/machine.mesh (centre au sol, avant vers -Y), matieres.txt et les images brutes BGRA de l'adaptateur C#.
import bpy, os, struct, sys
import numpy as np

tex, over, out = sys.argv[sys.argv.index('--') + 1:]
NAMES = {'Jugger-Nog': 'juggernog', 'Speed Cola': 'speedcola', 'Double Tap': 'doubletap', 'Quick Revive': 'quickrevive'}


def save(path, a):  # h x w x 3, 0..1, premiere ligne en haut
    h, w = a.shape[:2]
    b = np.full((h, w, 4), 255, np.uint8)
    b[..., :3] = (np.clip(a[..., ::-1], 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(path, 'wb') as f:
        f.write(struct.pack('<II', w, h) + b.tobytes())


def picture(name, kind, most):
    p = next(q for q in (os.path.join(d, f'{name}_{kind}.png') for d in (over, tex)) if os.path.exists(q))
    im = bpy.data.images.load(p)
    im.colorspace_settings.name = 'Non-Color'  # valeurs du fichier, telles quelles
    w, h = (min(most, 2 ** max(4, round(float(np.log2(n))))) for n in im.size)
    im.scale(w, h)
    a = np.array(im.pixels[:], np.float32).reshape(h, w, 4)[::-1, :, :3]
    bpy.data.images.remove(im)
    return a


for o in [bpy.data.objects[n] for n in NAMES]:
    d = os.path.join(out, NAMES[o.name])
    os.makedirs(d, exist_ok=True)
    me = o.data
    pts = np.array([v.co for v in me.vertices])
    lo, hi = pts.min(0), pts.max(0)
    off = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]])
    half = (hi - lo) / 2
    me.calc_loop_triangles()
    uv = me.uv_layers[0].data
    groups = {}
    for t in me.loop_triangles:
        ids, V, I = groups.setdefault(t.material_index, ({}, [], []))
        vs = [(*(np.array(me.vertices[me.loops[li].vertex_index].co) - off), *me.corner_normals[li].vector, uv[li].uv[0], 1 - uv[li].uv[1]) for li in t.loops]
        for tri, s in ((vs, 1), (vs[::-1], -1)):  # les deux faces : le jeu cache l'envers des toles fines
            for v in tri:
                k = (*[round(float(x), 5) for x in v[:3]], *[round(s * float(x), 3) for x in v[3:6]], round(float(v[6]), 5), round(float(v[7]), 5))
                if k not in ids:
                    ids[k] = len(V)
                    V.append(k)
                I.append(ids[k])
    with open(os.path.join(d, 'machine.mesh'), 'wb') as f:
        f.write(struct.pack('<I', len(groups)))
        for g, (_, V, I) in sorted(groups.items()):
            f.write(struct.pack('<III', g, len(V), len(I)) + np.array(V, '<f4').tobytes() + np.array(I, '<u4').tobytes())
    with open(os.path.join(d, 'matieres.txt'), 'w') as f:  # demi-largeur, demi-profondeur, hauteur ; puis une matiere par ligne
        f.write('%.3f %.3f %.3f\n' % (half[0], half[1], hi[2] - lo[2]))
        for i, m in enumerate(me.materials):
            f.write(m.name + '\n')
    for m in me.materials:
        big = m.name.endswith('_corps')
        if any(n.type == 'TEX_IMAGE' for n in m.node_tree.nodes):
            c, s, n = picture(m.name, 'couleur', 2048 if big else 1024), picture(m.name, 'surface', 512), picture(m.name, 'relief', 1024 if big else 512)
            s = s[..., [2, 1, 0]]  # occlusion, rugosite, metal -> metal, rugosite, occlusion (format du jeu)
        else:
            b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
            q = np.array(b.inputs['Base Color'].default_value[:3])
            one = np.ones((16, 16, 3), np.float32)
            c = one * np.where(q < .0031308, q * 12.92, 1.055 * np.maximum(q, 1e-6) ** (1 / 2.4) - .055)
            s, n = one * (0, b.inputs['Roughness'].default_value, 1), one * (.5, .5, 1)
        # vert du relief garde tel quel : le jeu prend le signe de tangente oppose a celui d'OpenSix
        save(os.path.join(d, m.name + '.bgra'), c), save(os.path.join(d, m.name + '_s.bgra'), s), save(os.path.join(d, m.name + '_n.bgra'), n)
    print('MACHINE', NAMES[o.name], (half * 2).round(3), len(groups), 'matieres', sum(len(g[2]) for g in groups.values()) // 3, 'triangles')
