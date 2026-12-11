# Genere les sons originaux du mode zombie (synthese pure, aucun echantillon repris d'un jeu).
# Usage : py tools\make_sounds.py <dossier de sortie>
import math, os, random, struct, sys, wave

RATE = 44100
random.seed(7)


def env(t, a, d):  # attaque lineaire, decroissance exponentielle
    return (t / a if t < a else 1.0) * math.exp(-max(0.0, t - a) / d)


def write(path, samples, gain=0.9):
    peak = max(1e-9, max(abs(s) for s in samples))
    k = gain / peak
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, s * k)) * 32767)) for s in samples))


def lowpass(xs, a):
    y, out = 0.0, []
    for x in xs:
        y += a * (x - y)
        out.append(y)
    return out


def bell(f, t, d):  # cloche metallique : partiels inharmoniques
    return sum(amp * math.sin(2 * math.pi * f * r * t) * math.exp(-t / (d * dec))
               for r, amp, dec in ((1, 1, 1), (2.76, .5, .6), (5.4, .25, .35), (8.93, .12, .2)))


def round_start():
    n = int(RATE * 3.6)
    out = []
    for i in range(n):
        t = i / RATE
        drone = (math.sin(2 * math.pi * 55 * t) + .5 * math.sin(2 * math.pi * 82.4 * t + math.sin(t * 3))) \
            * min(1, t / 1.2) * math.exp(-max(0, t - 2.2) / .6)
        hits = sum(bell(f, t - t0, 1.1) for t0, f in ((0.0, 196), (0.9, 185), (1.8, 147)) if t >= t0)
        out.append(.55 * drone + .35 * hits)
    return out


def round_end():
    n = int(RATE * 2.4)
    noise = lowpass([random.uniform(-1, 1) for _ in range(n)], .05)
    out = []
    for i in range(n):
        t = i / RATE
        swell = noise[i] * (t / 1.2 if t < 1.2 else math.exp(-(t - 1.2) / .15))
        tone = math.sin(2 * math.pi * (220 - 60 * t) * t) * env(t, 1.1, .5) * .6
        boom = math.sin(2 * math.pi * 48 * (t - 1.2)) * env(t - 1.2, .005, .45) if t >= 1.2 else 0
        out.append(.5 * swell + .4 * tone + .8 * boom)
    return out


def special_start():
    n = int(RATE * 2.8)
    noise = [random.uniform(-1, 1) for _ in range(n)]
    out, y = [], 0.0
    for i in range(n):
        t = i / RATE
        cut = .02 + .03 * (1 + math.sin(2 * math.pi * 7 * t))  # grognement : bruit filtre module
        y += cut * (noise[i] - y)
        saw = ((60 * t) % 1.0) * 2 - 1
        e = min(1, t / .3) * math.exp(-max(0, t - 1.8) / .4)
        out.append((3.5 * y + .35 * saw * (1 + .5 * math.sin(2 * math.pi * 6 * t))) * e)
    return out


def buy():
    n = int(RATE * .45)
    return [sum(math.sin(2 * math.pi * f * (t - t0)) * env(t - t0, .003, .08) for t0, f in ((0, 1318), (.08, 1760)) if t >= t0)
            for t in (i / RATE for i in range(n))]


def deny():
    n = int(RATE * .3)
    return [(1 if math.sin(2 * math.pi * 110 * t) > 0 else -1) * env(t, .005, .12) * .5 for t in (i / RATE for i in range(n))]


def hit():
    n = int(RATE * .05)
    noise = lowpass([random.uniform(-1, 1) for _ in range(n)], .5)
    return [(noise[i] * .5 + math.sin(2 * math.pi * 2400 * i / RATE)) * env(i / RATE, .001, .012) for i in range(n)]


def kill():
    n = int(RATE * .18)
    return [(math.sin(2 * math.pi * 1600 * t) * env(t, .001, .02) + math.sin(2 * math.pi * 90 * t) * env(t, .002, .06))
            for t in (i / RATE for i in range(n))]


def headshot():
    n = int(RATE * .5)
    return [bell(1567, t, .18) * .7 + math.sin(2 * math.pi * 3135 * t) * env(t, .001, .03) * .4 for t in (i / RATE for i in range(n))]


def game_over():
    n = int(RATE * 4.5)
    out = []
    for i in range(n):
        t = i / RATE
        f = 110 * math.exp(-t / 3.5)
        tone = sum(math.sin(2 * math.pi * f * h * t + h) / h for h in (1, 2, 3, 5))
        out.append(tone * min(1, t / .2) * math.exp(-max(0, t - 2.5) / 1.0) + .4 * bell(98, t, 2.0))
    return out


def click():
    n = int(RATE * .03)
    return [math.sin(2 * math.pi * 900 * t) * env(t, .001, .006) for t in (i / RATE for i in range(n))]


def select():
    n = int(RATE * .09)
    return [math.sin(2 * math.pi * (700 + 900 * t / .09) * t) * env(t, .002, .03) for t in (i / RATE for i in range(n))]


SOUNDS = {
    'manche_debut': (round_start, .9), 'manche_fin': (round_end, .85), 'manche_speciale': (special_start, .9),
    'achat': (buy, .6), 'refus': (deny, .5), 'touche': (hit, .45), 'tue': (kill, .6), 'tete': (headshot, .6),
    'fin_partie': (game_over, .9), 'menu_deplace': (click, .35), 'menu_valide': (select, .45),
}

if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, (fn, gain) in SOUNDS.items():
        write(os.path.join(out, name + '.wav'), fn(), gain)
        print(name)
