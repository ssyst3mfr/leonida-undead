# blender -b backrooms.blend -P zfight.py : area where two faces looking the same way are less than GAP apart (they flicker in game), by pair of materials
import bpy, sys, math
import numpy as np
from collections import defaultdict
GAP, C = .0045, .05; cells = defaultdict(list); where = {}
for o in bpy.data.objects:
    if o.type != 'MESH' or o.name.startswith('COLL'): continue
    me = o.data; M = np.array(o.matrix_world); co = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]
    me.calc_loop_triangles(); mats = [m.name.split('.')[0] for m in me.materials]; fine = len(me.polygons)
    for t in me.loop_triangles:
        a, b, c = co[list(t.vertices)].astype('f8'); n = np.cross(b - a, c - a); l = np.linalg.norm(n)
        if l < 2 * .0004: continue
        n /= l
        if n[2] < -.99 and max(a[2], b[2], c[2]) < .06: continue                  # underside of things standing on the floor: never seen
        k = int(np.argmax(np.abs(n))); u, v = [(1, 2), (0, 2), (0, 1)][k]; P = np.array([a, b, c]); lo, hi = np.ceil(P.min(0) / C - .5), np.floor(P.max(0) / C - .5)
        if hi[u] < lo[u] or hi[v] < lo[v]: continue
        U, V = np.meshgrid((np.arange(lo[u], hi[u] + 1) + .5) * C + .00137, (np.arange(lo[v], hi[v] + 1) + .5) * C + .00173); U, V = U.ravel(), V.ravel()
        s = [(P[j][u] - P[i][u]) * (V - P[i][v]) - (P[j][v] - P[i][v]) * (U - P[i][u]) for i, j in ((0, 1), (1, 2), (2, 0))]; s = np.array(s); ok = (s > 0).all(0) | (s < 0).all(0)
        if not ok.any(): continue
        U, V = U[ok], V[ok]; D = (n @ a - n[u] * U - n[v] * V) / n[k]; key = (k, n[k] > 0); name = mats[t.material_index] if mats else '-'
        for x, y, d in zip(U, V, D): cells[(key, int(x / C + 1e4), int(y / C + 1e4), int(d * 4))].append((d, name, o.name, t.polygon_index, abs(n[k])))
tot = defaultdict(int); ex = {}
for (key, x, y, _), L in cells.items():
    if len(L) < 2: continue
    L.sort()
    for p, q in zip(L, L[1:]):
        if (q[0] - p[0]) * p[4] < GAP and (p[2], p[3]) != (q[2], q[3]) and abs(p[4] - q[4]) < .02: r = tuple(sorted((p[1], q[1]))); tot[r] += 1; ex.setdefault(r, []).append((p[2], q[2], key, round((x - 1e4) * C, 2), round((y - 1e4) * C, 2), round(p[0], 3), round((q[0] - p[0]) * 1000, 1)))
print('ZFIGHT total %.2f m2' % (sum(tot.values()) * C * C))
for r, n in sorted(tot.items(), key=lambda q: -q[1])[:int(sys.argv[-1]) if sys.argv[-1].isdigit() else 45]: e = ex[r]; print('ZFIGHT %7.2f m2 %-34s %s' % (n * C * C, ' + '.join(r), e[len(e) // 2]))
