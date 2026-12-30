# Bonus au sol : relit la forme des modeles recus (nc_bonus_*.zdr) -> <sortie>/<nom>.json. Leurs matieres pointent sur la texture d'une
# camera du jeu, absente quand le modele prend la place d'un autre objet : 2_or.py et 3_zdr.js leur donnent la leur.
#   py -I 1_lire.py <dossier des nc_bonus_*.zdr> <sortie>
import json, os, struct, sys

SYS, GFX = 0x50000000, 0x60000000
AXES = {0: (2, 1, 0), 1: (2, 0, 1), 2: (0, 1, 2)}


def read(path):
    b = open(path, 'rb').read()
    assert b[:8] == b'RSC8\xb1\x1f\x00\x00', path
    v = struct.unpack_from('<I', b, 8)[0] & 0x7FFFFFF0
    s, g = b[16:16 + v], b[16 + v:]
    u32, u16 = (lambda a: struct.unpack_from('<I', s, a)[0]), (lambda a: struct.unpack_from('<H', s, a)[0])
    raw = lambda a: struct.unpack_from('<Q', s, a)[0] & 0xFFFFFFFFFFF
    ptr = lambda a: raw(a) - SYS
    model = ptr(ptr(ptr(0x50)))  # le niveau le plus fin
    geos, out = ptr(model + 8), []
    for k in range(u16(model + 0x10)):
        geo = ptr(geos + k * 8)
        vb, ib = ptr(geo + 8), ptr(ptr(geo + 0x40))
        data, decl, n = raw(vb + 0x18) - GFX, ptr(vb + 0x40), u32(ptr(vb + 0x40) + 0x138) >> 10
        lo, order, sc = struct.unpack_from('<3f', g, data + 0x60), struct.unpack_from('<I', g, data + 0x6C)[0], struct.unpack_from('<3f', g, data + 0x70)
        pos, uv, size, form = [], [], s[decl + 0xD0 + 28], s[decl + 0x104 + 28]
        for i in range(n):
            a, c = struct.unpack_from('<II', g, data + u32(decl) + i * 8)
            p = [0, 0, 0]
            for ax, q, m, t in zip(AXES[order], (a >> 8, (a & 255) | (c & 0xFFFF) << 8, c >> 16), lo, sc):
                p[ax] = m + q * t
            pos.append(p)
            at = data + u32(decl + 28 * 4) + i * size
            uv.append(struct.unpack_from('<ff', g, at) if form == 16 else [x / 8192 for x in struct.unpack_from('<hh', g, at)])
        io = raw(ib + 0x18) - GFX
        nm, nt = struct.unpack_from('<I', g, io)[0] & 0xFFFF, struct.unpack_from('<I', g, io + 4)[0]
        ml, tt, tris = io + 12, io + 12 + 16 * nm, []
        rr = tt + 4 * nt
        for j in range(nm):
            w0, w1 = struct.unpack_from('<II', g, ml + j * 16)
            first = (w1 & 0xFFFF) | (w0 >> 14 & 1) << 16
            for t in range((w0 >> 7 & 127) + 1):
                p = struct.unpack_from('<I', g, tt + 4 * ((w1 >> 16) + t))[0]
                tris.append([struct.unpack_from('<H', g, rr + 2 * (first + (p >> d & 127)))[0] for d in (0, 7, 14)])
        if len(tris) > 1:  # les autres sont des triangles vides, restes du modele de depart
            out.append({'pos': pos, 'uv': uv, 'tris': tris})
    assert len(out) == 1, path
    return out[0]


src, dst = sys.argv[1:]
os.makedirs(dst, exist_ok=True)
for n in ('crane', 'x2', 'munitions', 'bombe'):
    m = read(os.path.join(src, 'nc_bonus_%s.zdr' % n))
    json.dump(m, open(os.path.join(dst, n + '.json'), 'w'))
    print(n, len(m['pos']), 'sommets', len(m['tris']), 'triangles')
