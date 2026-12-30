"""blender -b zombie-anims.blend --python bake.py -- <body.glb from SixNG> <out.json>
Poses of the four actions as the game stores them: each bone's rotation relative to its parent, the root in model space.
Checked on one of the game's own walks taken through the same path: 0.04 degrees at most."""
import bpy, json, struct, sys
from mathutils import Matrix, Quaternion, Vector
BODY, OUT = sys.argv[sys.argv.index('--') + 1:]
b = open(BODY, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; N = json.loads(b[20:20 + n])['nodes']
par = {c: i for i, x in enumerate(N) for c in x.get('children', [])}; idx = {x['name']: i for i, x in enumerate(N)}; root = idx['SKEL_ROOT']
C = Matrix.Rotation(1.5707963267948966, 4, 'X')  # glTF (Y up) to Blender and the game (Z up)


def loc(x):
    r = x.get('rotation', [0, 0, 0, 1])
    return Matrix.LocRotScale(Vector(x.get('translation', [0, 0, 0])), Quaternion((r[3], r[0], r[1], r[2])), Vector(x.get('scale', [1, 1, 1])))


def native(i):
    m = loc(N[i])
    while i != root: i = par[i]; m = loc(N[i]) @ m
    return m


rig = bpy.data.objects['Zombie_Rig']; res = {}
bones = [x.name for x in rig.data.bones if x.name.startswith('SKEL_') and x.name in idx]; rest = {x: C @ native(idx[x]) for x in bones}
for name in ('Zombie_Walk', 'Zombie_Run', 'Zombie_Attack', 'Zombie_Rise'):
    a = bpy.data.actions[name]; rig.animation_data.action = a
    if a.slots: rig.animation_data.action_slot = a.slots[0]
    rot = {x: [] for x in bones}; pos = []
    for f in range(int(a.frame_end) + 1):
        bpy.context.scene.frame_set(f); bpy.context.view_layer.update()
        W = {x: rig.pose.bones[x].matrix @ rig.data.bones[x].matrix_local.inverted() @ rest[x] for x in bones}
        for x in bones:
            i = idx[x]
            if i == root: m = C.inverted() @ W[x]; pos.append(list(W[x].to_translation()))
            else:
                p = par[i]; chain = Matrix()
                while N[p]['name'] not in W: chain = loc(N[p]) @ chain; p = par[p]
                m = (W[N[p]['name']] @ chain).inverted() @ W[x]
            q = m.to_quaternion(); rot[x].append([q.x, -q.z, q.y, q.w])
    res[name] = {'rot': rot, 'root': pos}
json.dump(res, open(OUT, 'w'))
