"""Writes GTA VI clip dictionaries (.zcd) of peds.

Python port of OpenSix's Gta6ClipDictionaryWriter / Gta6AnimationEncoder / Gta6PedClip (https://github.com/mybugga/OpenSix, GPL-3.0),
itself based on the GTA-6-Webshooters converter (GPL-3.0). Tracks and layout are those of the game's own clips, mover included.
"""
import math, struct

ROT, POS, MPOS, MROT = 0x98E1750C, 0xF791A95F, 0x7E58C0A0, 0x103CA38A
QUAT, VEC3, FLOAT = 0, 2, 4
BASE = 0x50000000


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF; h = (h + (h << 10)) & 0xFFFFFFFF; h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF; h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def smooth(q):  # same side as the frame before, so that they blend the short way
    out = []
    for v in q:
        n = math.sqrt(sum(x * x for x in v)); v = [x / n for x in v]
        if out and sum(a * b for a, b in zip(v, out[-1])) < 0: v = [-x for x in v]
        out.append(v)
    return out


def ped_tracks(rot, root):
    """rot: {bone name: [xyzw per frame]} relative to the parent; root: [xyz per frame]. The root faces +Y."""
    n = len(root)
    t = [(joaat('SKEL_ROOT'), POS, VEC3, [list(p) for p in root])]
    t += [(joaat(b), ROT, QUAT, smooth(q)) for b, q in rot.items()]
    t += [(0, MPOS, VEC3, [[0, 0, 0]] * n), (0, MROT, QUAT, [[0, 0, 0, 1]] * n), (0, 0xBD8D191D, QUAT, [[0, 0, 0, 1]] * n), (0, 0x60D0644C, FLOAT, [[0]] * n)]
    return sorted(t, key=lambda x: (x[1], x[0]))


def encode(tracks, frames, key, ptol, rtol):
    ch = [[] for _ in range(11)]  # by kind: (slot, constants, bits, step, low, codes)

    def comp(slot, v, tol):
        lo, hi = min(v), max(v)
        if hi - lo <= 2 * tol: ch[2].append((slot, [(lo + hi) / 2], 0, 0, 0, None)); return
        bits = min(32, max(1, math.ceil(math.log2((hi - lo) / (2 * tol) + 1)))); top = 2 ** bits - 1; step = (hi - lo) / top
        ch[4].append((slot, [], bits, step, lo, [min(top, max(0, round((x - lo) / step))) for x in v]))

    for i, (_, _, fmt, v) in enumerate(tracks):
        slot = 4 * i; w = len(v[0]); still = max(abs(x[c] - v[0][c]) for x in v for c in range(w))
        if fmt == QUAT:
            if still <= rtol: ch[0].append((slot, [x if v[0][3] >= 0 else -x for x in v[0][:3]], 0, 0, 0, None)); continue
            best = max((min(abs(x[c]) for x in v), c) if all(x[c] > 0 for x in v) or all(x[c] < 0 for x in v) else (0, -1) for c in range(4))
            if best[0] > .15:  # one component derived from the three others
                d = best[1]
                if v[0][d] < 0: v = [[-x for x in q] for q in v]
                for k, c in enumerate(c for c in range(4) if c != d): comp(slot + k, [q[c] for q in v], rtol)
                ch[7].append((slot + d, [], 0, 0, 0, None)); continue
            for c in range(4): comp(slot + c, [q[c] for q in v], rtol)
            ch[8].append((slot, [], 0, 0, 0, None))
        elif fmt == VEC3:
            if still <= ptol: ch[1].append((slot, v[0][:3], 0, 0, 0, None))
            else:
                for c in range(3): comp(slot + c, [q[c] for q in v], ptol)
        else: comp(slot, [q[0] for q in v], ptol)
    par = b''.join(struct.pack('<%df' % len(c[1]), *c[1]) for k in (0, 1, 2) for c in ch[k]) + b''.join(struct.pack('<Iff', c[2], c[3], c[4]) for c in ch[4])
    bits = sum(c[2] for c in ch[4]); stride = (bits + 31) // 32 * 4; data = b''
    for f in range(frames):
        x = at = 0
        for c in ch[4]: x |= c[5][f] << at; at += c[2]
        data += x.to_bytes(stride, 'little')
    tab = struct.pack('<11H', *map(len, ch))
    for k in ch:
        s = [c[0] for c in k]; s += [4 * len(tracks)] * (-len(s) % 4); tab += struct.pack('<%dH' % len(s), *s)
    ent = []; word = bit = 0  # where the game reads the mover
    for k in (0, 1, 2):
        for c in ch[k]: ent.append((k, c[0], word, 0)); word += 1 if k == 2 else 3
    for c in ch[4]: ent.append((4, c[0], word, bit)); bit += c[2]; word += 3
    for k in (7, 8): ent += [(k, c[0], word, bit) for c in ch[k]]
    tail = b''; count = []
    for kind in (MPOS, MROT):
        t = next(i for i, x in enumerate(tracks) if x[0] == 0 and x[1] == kind); e = [x for x in ent if x[1] // 4 == t]; count.append(len(e))
        tail += b''.join(struct.pack('<BBHH', k, s & 3, w, b) for k, s, w, b in e)
    end = 32 + len(par) + len(data) + len(tab)
    return struct.pack('<5I5H2B', key, end - 32 + len(tail), 0, len(par), end, 2, frames, stride, 0, bits, 11, count[0] << 4 | count[1]) + par + data + tab + tail


class Page:
    def __init__(self): self.b = bytearray()
    def alloc(self, n):
        self.b += bytes(-len(self.b) % 16); at = len(self.b); self.b += bytes(n); return at
    def add(self, d): at = self.alloc(len(d)); self.b[at:at + len(d)] = d; return at
    def text(self, s): return self.add(s.encode() + b'\0')
    def put(self, at, fmt, *v): struct.pack_into('<' + fmt, self.b, at, *v)
    def ptr(self, at, to): self.put(at, 'Q', BASE + to)
    def string(self, at, s): self.ptr(at, self.text(s)); self.put(at + 8, 'HHI', len(s), len(s) + 1, 1)
    def map(self, at, table, buckets, n): self.ptr(at, table); self.put(at + 8, 'H', buckets); self.put(at + 16, 'H', n); self.b[at + 23] = 1
    def insert(self, table, buckets, key, value):
        e = self.alloc(32 if value is not None else 16); slot = table + 8 * (key % buckets); head = struct.unpack_from('<Q', self.b, slot)[0]
        self.put(e, 'Q', key)
        if value is not None: self.ptr(e + 8, value); self.put(e + 16, 'Q', head)
        else: self.put(e + 8, 'Q', head)
        self.ptr(slot, e)


def write(name, clips, ptol=5e-4, rtol=1e-3):
    """clips: [(clip name, frames per second, tracks)] -> the .zcd file."""
    p = Page(); dh = joaat(name); buckets = next(x for x in (11, 31, 67, 131) if x >= 2 * len(clips)); sub = name + '-0'
    root, ad, pages, dicts = p.alloc(0xB0), p.alloc(0x70), p.alloc(0x40), p.alloc(16)
    cb, ab, kb = (p.alloc(8 * buckets) for _ in range(3)); pool = p.alloc(0x60 * len(clips))
    p.ptr(root + 8, pages); p.string(root + 0x38, name); p.map(root + 0x48, cb, buckets, len(clips)); p.put(root + 0x68, 'II', dh, 2)
    p.ptr(root + 0x70, dicts); p.put(root + 0x78, 'HH', 1, 1); p.map(root + 0x80, kb, buckets, len(clips)); p.ptr(root + 0xA0, pool); p.put(root + 0xA8, 'I', 0x60 * len(clips))
    p.b[pages + 8] = 1
    p.ptr(dicts, ad); p.put(dicts + 8, 'II', joaat(sub), 1); p.put(ad + 16, 'I', 16); p.string(ad + 0x38, sub); p.map(ad + 0x48, ab, buckets, len(clips)); p.put(ad + 0x68, 'I', joaat(sub))
    for i, (cn, fps, tracks) in enumerate(clips):
        n = len(tracks[0][3]); dur = (n - 1) / fps; an = f'{name}/{cn}_0'; key = joaat(an)
        clip, layer, ref, anim = p.alloc(0x90), p.alloc(0x18), p.alloc(0x38), p.alloc(0x70); tags = pool + 0x60 * i
        p.put(clip + 16, 'I', 1); p.ptr(clip + 24, root); p.put(clip + 32, 'I', 2); p.string(clip + 40, f'pack:/{cn}.clip'); p.put(clip + 56, 'I', joaat(cn))
        p.ptr(clip + 64, tags); p.ptr(clip + 72, tags + 0x30); p.put(clip + 88, 'Q', dh << 32 | joaat(cn)); p.ptr(clip + 104, layer); p.put(clip + 112, 'HH', 1, 1); p.put(clip + 120, 'f', dur)
        for c in (tags, tags + 0x30): p.ptr(c + 16, clip); p.put(c + 32, 'I', 0x30)
        p.ptr(layer, ref); p.put(layer + 8, 'HH', 1, 1); p.put(layer + 16, 'f', dur)
        p.ptr(ref, anim); p.put(ref + 8, 'I', key); p.put(ref + 0x2C, 'ff', dur, 1)
        p.insert(cb, buckets, dh << 32 | joaat(cn), clip); p.insert(ab, buckets, key, anim); p.insert(kb, buckets, key, None)
        seq = encode(tracks, n, joaat(an + '#0'), ptol, rtol)
        tr = p.add(b''.join(struct.pack('<III', b, k, f) for b, k, f, _ in tracks)); seqs = p.alloc(8); txt = p.text(f'pack:/{an}.anim'); block = p.add(seq); p.ptr(seqs, block)
        p.put(anim + 16, 'I', 2); p.ptr(anim + 24, ad); p.put(anim + 32, 'IHHfI', 0x150, n, (n + 15) // 16 * 16 - 1, dur, key); p.ptr(anim + 0x30, txt); p.put(anim + 0x48, 'I', len(seq))
        p.ptr(anim + 0x50, seqs); p.put(anim + 0x58, 'HH', 1, 1); p.ptr(anim + 0x60, tr); p.put(anim + 0x68, 'HH', len(tracks), len(tracks))
    p.alloc(0); d = bytes(p.b)
    if len(d) > 0xFFF0: raise SystemExit(f'{len(d)} bytes: over the 64 KB of one page')
    return struct.pack('<4I', 0x38435352, 0x1F41, len(d) | 4, 1) + d
