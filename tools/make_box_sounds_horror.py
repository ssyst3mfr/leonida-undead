# Sons de la boite mystere, version horreur (synthese pure, composes pour le mod : rien de repris d'un jeu).
# Cales sur l'animation (ms) : secousses 350/700/1050, a-coups du couvercle 1300/1700/2150,
# battements de coeur des 4600, revelation a 6200.
# Usage : py -I tools\make_box_sounds_horror.py <dossier de sortie>
#   boite_ouverture.wav (6,25 s) : piece sombre, secousses de bois, grincements, boite a musique desaccordee,
#                                   chuchotements, coeur, montee de tension coupee net a 6,2 s
#   boite_tick.wav               : souffle bref + petit choc, a chaque arme qui defile
#   boite_arme.wav  (3,4 s)      : impact grave, grappe d'accords dissonants, crissement
#   boite_fermeture.wav (2 s)    : le couvercle claque, la ferrure tinte, la piece resonne
import math, os, random, struct, sys, wave

RATE = 44100
TAU = 2 * math.pi
random.seed(666)


def write(path, samples, gain=0.9):
    peak = max(1e-9, max(abs(s) for s in samples))
    k = gain / peak
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, s * k)) * 32767)) for s in samples))


def note(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def saw(ph):
    return 2 * (ph % 1.0) - 1


class LP:
    def __init__(self, fc):
        self.y = 0.0
        self.set(fc)

    def set(self, fc):
        self.a = 1 - math.exp(-TAU * fc / RATE)

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


class BP:  # passe-bande RBJ
    def __init__(self, fc, q):
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0
        self.set(fc, q)

    def set(self, fc, q):
        w = TAU * fc / RATE
        al = math.sin(w) / (2 * q)
        a0 = 1 + al
        self.b0, self.b2 = al / a0, -al / a0
        self.a1, self.a2 = -2 * math.cos(w) / a0, (1 - al) / a0

    def __call__(self, x):
        y = self.b0 * x + self.b2 * self.x2 - self.a1 * self.y1 - self.a2 * self.y2
        self.x2, self.x1, self.y2, self.y1 = self.x1, x, self.y1, y
        return y


def room(xs, mix=0.35, size=1.0, damp=2600, tail=0.0):
    """Reverbe de Schroeder (4 peignes filtres + 2 passe-tout) : une piece en beton."""
    n = len(xs) + int(tail * RATE)
    src = list(xs) + [0.0] * (n - len(xs))
    wet = [0.0] * n
    for d, g in ((1557, .80), (1617, .79), (1491, .78), (1422, .77)):
        d = int(d * size)
        buf = [0.0] * d
        lp = LP(damp)
        for i in range(n):
            j = i % d
            y = buf[j]
            buf[j] = src[i] + lp(y) * g
            wet[i] += y * 0.25
    for d, g in ((225, .5), (556, .5)):
        buf = [0.0] * d
        for i in range(n):
            j = i % d
            b = buf[j]
            y = -wet[i] + b
            buf[j] = wet[i] + b * g
            wet[i] = y
    return [src[i] * (1 - mix * 0.5) + wet[i] * mix for i in range(n)]


def add(out, start, sig, gain=1.0):
    s = int(start * RATE)
    for j, v in enumerate(sig):
        if 0 <= s + j < len(out):
            out[s + j] += v * gain


def wood_knock(strength=1.0, pitch=1.0):
    """Choc de bois : excitation breve dans quelques modes de la caisse."""
    modes = [(118, .16, 1.0), (196, .09, .7), (342, .06, .5), (611, .035, .35), (1047, .02, .2), (1730, .012, .12)]
    n = int(0.35 * RATE)
    out = [0.0] * n
    exc = [(random.random() * 2 - 1) * math.exp(-i / (RATE * 0.0015)) for i in range(int(0.01 * RATE))]
    for f, dec, a in modes:
        f *= pitch * random.uniform(0.97, 1.03)
        bp = BP(f, 18)
        for i in range(n):
            x = exc[i] if i < len(exc) else 0.0
            out[i] += a * bp(x) * 9 * math.exp(-i / RATE / dec * 0.25)
    lp = LP(900)
    for i in range(int(0.04 * RATE)):  # bruit de contact sourd
        out[i] += 0.25 * lp(random.random() * 2 - 1) * math.exp(-i / (RATE * 0.008))
    return [v * strength for v in out]


def creak(dur, f0, f1, bright=1.0):
    """Grincement de charniere / bois : frottement par a-coups (stick-slip) dans des resonances de bois."""
    n = int(dur * RATE)
    out = [0.0] * n
    ph = 0.0
    res = [BP(f, q) for f, q in ((420 * bright, 9), (980 * bright, 12), (1850 * bright, 14), (2900 * bright, 16))]
    gains = (1.0, .8, .45, .25)
    jit = 0.0
    for i in range(n):
        t = i / RATE
        k = t / dur
        if i % 300 == 0:
            jit = random.uniform(-0.18, 0.18)
        f = (f0 + (f1 - f0) * k) * (1 + jit) * (1 + 0.25 * math.sin(TAU * 7 * t))
        ph += f / RATE
        pulse = 1.0 if (ph % 1.0) < 0.07 else 0.0
        x = pulse + 0.08 * (random.random() - 0.5)
        env = math.sin(math.pi * min(1, k)) ** 0.5 * (0.7 + 0.3 * math.sin(TAU * 3.3 * t))
        out[i] = env * sum(g * r(x) for g, r in zip(gains, res)) * 3
    return out


def box_open():
    T = 6.25
    n = int(RATE * T)
    dry = [0.0] * n
    # bourdon de la piece : vent sourd + deux notes graves desaccordees, filtre qui s'ouvre
    lp, lpw = LP(110), LP(300)
    p1 = p2 = 0.0
    for i in range(n):
        t = i / RATE
        p1 += 41.2 / RATE
        p2 += 43.7 / RATE
        lp.set(80 + 280 * (t / T) ** 2)
        wind = lpw(random.random() * 2 - 1) * (0.5 + 0.5 * math.sin(TAU * 0.23 * t))
        dry[i] += 0.32 * min(1, t / 1.0) * lp(saw(p1) + saw(p2)) + 0.18 * wind
    # secousses : le couvercle sautille sur la caisse (2-3 chocs a chaque fois)
    for t0 in (0.35, 0.70, 1.05):
        for j, dt in enumerate((0.0, 0.055, 0.1)[:random.choice((2, 3))]):
            add(dry, t0 + dt, wood_knock(1.0 - 0.35 * j, random.uniform(0.9, 1.1)), 0.9)
    # a-coups du couvercle : grincement + petit choc
    for t0, d, fa, fb in ((1.30, .2, 30, 55), (1.70, .24, 40, 70), (2.15, .42, 28, 60)):
        add(dry, t0, creak(d, fa, fb), 0.55)
        add(dry, t0 + d * 0.9, wood_knock(0.45, 1.3), 0.5)
    add(dry, 2.53, wood_knock(0.6, 0.85), 0.6)  # le couvercle retombe contre l'arriere
    # boite a musique desaccordee, qui ralentit
    mel = [69, 72, 75, 74, 69, 68, 72, 63, 69, 72, 75, 78, 77, 72, 68, 67]
    t0, step = 1.9, 0.27
    for m in mel:
        f = note(m + 12) * 2 ** (random.uniform(-30, 30) / 1200)
        s = int(t0 * RATE)
        ph = 0.0
        for j in range(int(1.3 * RATE)):
            i = s + j
            if i >= n:
                break
            tt = j / RATE
            wow = 1 + 0.014 * math.sin(TAU * 0.8 * (i / RATE)) + 0.004 * math.sin(TAU * 5.5 * (i / RATE))
            ph += f * wow / RATE
            dry[i] += 0.11 * min(1, tt / 0.003) * (math.sin(TAU * ph) * math.exp(-tt / 0.6) + 0.3 * math.sin(TAU * ph * 4.07) * math.exp(-tt / 0.12))
        t0 += step
        step *= 1.045
        if t0 > 5.7:
            break
    # chuchotements
    f1, f2, lpw2 = BP(700, 8), BP(1900, 10), LP(3200)
    for i in range(int(2.3 * RATE), int(6.0 * RATE)):
        t = i / RATE
        if i % 2205 == 0:
            f1.set(random.uniform(450, 900), 7)
            f2.set(random.uniform(1500, 2600), 9)
        syl = max(0.0, math.sin(TAU * (4.1 + 2 * math.sin(t)) * t)) ** 2
        grow = min(1.0, (t - 2.3) / 2.5)
        x = random.random() * 2 - 1
        dry[i] += 0.2 * grow * syl * lpw2(f1(x) + 0.7 * f2(x)) * 4
    # coeur
    t, gap = 4.6, 0.62
    while t < 6.15:
        for b, a in ((t, 1.0), (t + 0.16, 0.7)):
            s = int(b * RATE)
            for j in range(int(0.22 * RATE)):
                if s + j < n:
                    tt = j / RATE
                    dry[s + j] += 0.75 * a * math.sin(TAU * (60 - 22 * tt) * tt) * math.exp(-tt / 0.07)
        t += gap
        gap *= 0.86
    # montee de tension (souffle + note qui monte), coupee net a 6,2 s
    bp = BP(400, 3)
    ph = 0.0
    for i in range(int(4.4 * RATE), int(6.2 * RATE)):
        t = i / RATE
        k = (t - 4.4) / 1.8
        bp.set(300 + 2600 * k * k, 2.5)
        ph += (110 + 330 * k * k) / RATE
        dry[i] += (0.28 * bp(random.random() * 2 - 1) * 3 + 0.07 * saw(ph)) * k ** 2.2
    out = room(dry, 0.32, 1.0, 2600)[:n]
    for i in range(int(6.2 * RATE), n):
        out[i] *= max(0.0, 1 - (i - 6.2 * RATE) / (0.03 * RATE))
    return out


def tick():
    n = int(RATE * 0.22)
    bp = BP(900, 1.2)
    out = []
    for i in range(n):
        t = i / RATE
        k = t / 0.22
        bp.set(500 + 2200 * k, 1.4)
        out.append(0.6 * math.sin(math.pi * k) ** 2 * bp(random.random() * 2 - 1) * 2)
    add(out, 0.09, wood_knock(0.35, 1.6), 0.5)
    return room(out, 0.4, 0.7, 3000, 0.25)


def reveal():
    T = 3.4
    n = int(RATE * T)
    dry = [0.0] * n
    lpn = LP(380)
    for i in range(n):
        t = i / RATE
        dry[i] += 1.1 * math.sin(TAU * (70 * math.exp(-t * 2.5) + 30) * t) * math.exp(-t / 0.55)
        dry[i] += 0.7 * lpn(random.random() * 2 - 1) * math.exp(-t / 0.16)
    ph = [0.0] * 4
    fs = [note(45), note(46), note(52), note(53)]
    lp = LP(1300)
    for i in range(n):
        t = i / RATE
        v = 0.0
        for k in range(4):
            ph[k] += fs[k] * (1 + 0.003 * math.sin(TAU * (5 + k) * t)) / RATE
            v += saw(ph[k])
        dry[i] += 0.26 * min(1, t / 0.06) * math.exp(-t / 1.3) * (0.75 + 0.25 * math.sin(TAU * 7 * t)) * lp(v)
    ph = 0.0
    for i in range(int(0.12 * RATE), n):
        t = i / RATE
        ph += (2300 + 180 * math.sin(TAU * 9 * t) - 400 * t) / RATE
        dry[i] += 0.05 * math.sin(TAU * ph) * math.exp(-(t - 0.12) / 0.9)
    out = room(dry, 0.45, 1.1, 2400)[:n]
    for i in range(n):
        out[i] *= min(1.0, (T - i / RATE) / 0.35)
    return out


def close_slam():
    T = 2.0
    n = int(RATE * T)
    dry = [0.0] * n
    add(dry, 0.0, creak(0.2, 60, 25, 0.8), 0.25)
    add(dry, 0.24, wood_knock(1.0, 0.7), 1.2)
    add(dry, 0.24, wood_knock(0.8, 0.5), 1.0)
    for i in range(int(0.24 * RATE), n):  # coup sourd tres grave
        t = i / RATE - 0.24
        dry[i] += 0.9 * math.sin(TAU * (48 - 14 * t) * t) * math.exp(-t / 0.25)
    for f, d in ((1830, .35), (2470, .25), (3390, .18)):  # la ferrure tinte
        s = int(0.255 * RATE)
        for i in range(int(0.6 * RATE)):
            if s + i < n:
                t = i / RATE
                dry[s + i] += 0.05 * math.sin(TAU * f * t) * math.exp(-t / d)
    add(dry, 0.36, wood_knock(0.3, 0.9), 0.4)
    out = room(dry, 0.5, 1.2, 2200)[:n]
    for i in range(n):
        out[i] *= min(1.0, (T - i / RATE) / 0.4)
    return out


if __name__ == '__main__':
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    write(os.path.join(d, 'boite_ouverture.wav'), box_open(), 0.85)
    write(os.path.join(d, 'boite_tick.wav'), tick(), 0.6)
    write(os.path.join(d, 'boite_arme.wav'), reveal(), 0.92)
    write(os.path.join(d, 'boite_fermeture.wav'), close_slam(), 0.9)
    print('ok')
