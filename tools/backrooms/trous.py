# blender -b backrooms.blend -P trous.py : from every floor spot, does any sight line leave the map? (doors shut, then doors taken away)
import bpy, random, math
from mathutils import Vector
from mathutils.bvhtree import BVHTree
def tree(doors):
    V, F = [], []
    for o in bpy.data.objects:
        if o.type != 'MESH' or o.name.startswith('COLL') or (o.name.startswith('DOOR') and not doors): continue
        n = len(V); V += [o.matrix_world @ v.co for v in o.data.vertices]; F += [tuple(n + i for i in p.vertices) for p in o.data.polygons if not o.data.materials[p.material_index].name.startswith(('decal', 'verre', 'eau'))]
    return BVHTree.FromPolygons(V, F)
random.seed(1); R = [(-29, 29, -24, 24)]
for doors in (True, False):
    t = tree(doors); bad = {}; n = 0
    for i in range(9000):
        p = Vector((random.uniform(-29.6, 29.6), random.uniform(-24.6, 24.6), random.choice((.3, 1.6, 2.3))))
        h = t.ray_cast(p, Vector((0, 0, -1)))
        if h[0] is None or h[1].z < .5 or h[0].z < -.7: continue                 # inside a wall or a block
        for k in range(40):
            d = Vector((random.gauss(0, 1), random.gauss(0, 1), random.gauss(0, .5))).normalized(); q = p.copy(); n += 1
            for _ in range(30):
                h = t.ray_cast(q, d)
                if h[0] is None: bad.setdefault((round(q.x), round(q.y), round(q.z)), []).append((tuple(round(x, 1) for x in p), tuple(round(x, 2) for x in d))); break
                if h[1].dot(d) < 0: break
                q = h[0] + d * .002
    print('PORTES', 'fermees' if doors else 'ouvertes', n, 'regards', sum(map(len, bad.values())), 'sortent', sorted(((len(v), k, v[0]) for k, v in bad.items()), reverse=True)[:14])
