# Sons des bonus (synthese pure, composes pour le mod : rien de repris d'un jeu).
# Usage : py -I tools\make_bonus_sounds.py <dossier de sortie>
#   bonus_obtenu.wav            : un zombie laisse un bonus (scintillement spectral qui monte)
#   bonus_mort_instantanee.wav  : choc grave, grondement distordu, tintement d'os
#   bonus_points_doubles.wav    : deux cloches inharmoniques, une quinte plus haut
#   bonus_munitions_max.wav     : trois claquements metalliques puis un accord qui enfle
#   bonus_nuke.wav              : explosion lointaine, grondement qui roule longtemps
# Les fichiers peuvent etre remplaces par les tiens (WAV PCM 16 bits, meme nom) dans ZombieMode\sons.
import math, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_box_sounds_horror import RATE, TAU, write, LP, BP, room, add, note  # noqa: E402

random.seed(1313)


def env(t, a, d):
    return min(1.0, t / a) * math.exp(-t / d) if t >= 0 else 0.0


def bell(f0, dur, gain=1.0, decay=1.4):
    """Cloche : partiels inharmoniques qui s'eteignent chacun a son rythme."""
    parts = [(1.0, 1.0), (2.76, .55), (5.40, .32), (8.93, .18), (0.5, .4), (13.3, .08)]
    n = int(dur * RATE)
    out = [0.0] * n
    for r, g in parts:
        f, w = f0 * r, TAU * f0 * r / RATE
        d = decay / (0.6 + r * 0.35)
        for i in range(n):
            t = i / RATE
            out[i] += math.sin(w * i + 0.3 * math.sin(TAU * 4.1 * t)) * g * env(t, 0.002, d)
    return [v * gain for v in out]


def noise_burst(dur, fc0, fc1, q=0.8, a=0.005, d=0.3):
    n = int(dur * RATE)
    bp = BP(fc0, q)
    out = []
    for i in range(n):
        t = i / RATE
        if i % 64 == 0:
            bp.set(max(40.0, fc0 + (fc1 - fc0) * min(1.0, t / dur)), q)
        out.append(bp(random.uniform(-1, 1)) * env(t, a, d))
    return out


def obtenu():
    dur = 1.6
    n = int(dur * RATE)
    out = [0.0] * n
    # grappe de sinus desaccordes qui glisse vers le haut, comme un souffle qui s'eleve
    for k, base in enumerate((note(72), note(75), note(79), note(84))):
        ph = random.random()
        for i in range(n):
            t = i / RATE
            f = base * (1 + 0.12 * min(1.0, t / 0.9)) * (1 + 0.004 * math.sin(TAU * (5 + k) * t))
            ph += f / RATE
            out[i] += math.sin(TAU * ph) * 0.22 * env(t - k * 0.06, 0.08, 0.45)
    add(out, 0.0, noise_burst(1.0, 900, 5200, 1.2, 0.25, 0.3), 0.35)
    add(out, 0.02, bell(note(88), 1.4, 0.18, 0.9))
    return room(out, 0.45, 1.1, 5200, 1.0)


def mort_instantanee():
    dur = 2.2
    n = int(dur * RATE)
    out = [0.0] * n
    lp = LP(420)
    ph = 0.0
    for i in range(n):
        t = i / RATE
        f = 46 + 60 * math.exp(-t / 0.08)  # le choc tombe dans le grave
        ph += f / RATE
        s = math.sin(TAU * ph) + 0.5 * math.sin(TAU * ph * 2.01)
        growl = math.tanh(3.5 * (math.sin(TAU * ph * 0.5) + 0.6 * random.uniform(-1, 1)))
        out[i] = s * env(t, 0.003, 0.5) * 0.8 + lp(growl) * env(t - 0.05, 0.12, 0.55) * 0.55
    add(out, 0.0, noise_burst(0.4, 3000, 400, 0.7, 0.001, 0.07), 0.6)
    add(out, 0.04, bell(note(57), 2.0, 0.22, 1.1))  # tintement d'os, grave et faux
    add(out, 0.05, bell(note(58) * 1.013, 2.0, 0.16, 1.0))
    return room(out, 0.4, 1.0, 2200, 1.0)


def points_doubles():
    out = [0.0] * int(2.4 * RATE)
    add(out, 0.0, bell(note(69), 2.2, 0.6, 1.2))
    add(out, 0.16, bell(note(76), 2.2, 0.7, 1.3))
    add(out, 0.16, noise_burst(0.8, 2500, 7000, 2.0, 0.01, 0.25), 0.12)
    return room(out, 0.4, 1.0, 4200, 0.9)


def munitions_max():
    out = [0.0] * int(2.2 * RATE)
    for k, t0 in enumerate((0.0, 0.11, 0.3)):  # claquements de culasse et de chargeur
        add(out, t0, noise_burst(0.12, 2400 + 500 * k, 1600, 2.5, 0.0005, 0.018), 0.9)
        add(out, t0, bell(note(84 + 2 * k), 0.25, 0.25, 0.06))
    swell = [0.0] * int(1.8 * RATE)
    for f in (note(55), note(62), note(67), note(70)):
        ph = random.random()
        for i in range(len(swell)):
            t = i / RATE
            ph += f * (1 + 0.002 * math.sin(TAU * 0.7 * t)) / RATE
            swell[i] += math.sin(TAU * ph) * 0.2 * min(1.0, t / 0.35) * math.exp(-max(0.0, t - 0.4) / 0.45)
    add(out, 0.36, swell)
    return room(out, 0.4, 1.05, 3400, 1.0)


def nuke():
    dur = 4.5
    n = int(dur * RATE)
    out = [0.0] * n
    lp1, lp2 = LP(180), LP(900)
    ph = 0.0
    for i in range(n):
        t = i / RATE
        f = 32 + 45 * math.exp(-t / 0.25)
        ph += f / RATE
        boom = math.sin(TAU * ph) * env(t, 0.004, 0.9)
        r = random.uniform(-1, 1)
        rumble = lp1(r) * 6.0 * env(t, 0.02, 1.6) * (1 + 0.35 * math.sin(TAU * 1.7 * t) * math.sin(TAU * 0.6 * t))
        crack = lp2(r) * env(t, 0.001, 0.12)
        out[i] = math.tanh(1.6 * (boom * 0.9 + rumble * 0.8 + crack * 0.9))
    add(out, 0.25, bell(note(45), 3.5, 0.1, 2.2))  # resonance sourde du ciel
    return room(out, 0.5, 1.3, 1500, 1.2)


if __name__ == '__main__':
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    write(os.path.join(d, 'bonus_obtenu.wav'), obtenu(), 0.7)
    write(os.path.join(d, 'bonus_mort_instantanee.wav'), mort_instantanee(), 0.9)
    write(os.path.join(d, 'bonus_points_doubles.wav'), points_doubles(), 0.85)
    write(os.path.join(d, 'bonus_munitions_max.wav'), munitions_max(), 0.85)
    write(os.path.join(d, 'bonus_nuke.wav'), nuke(), 0.92)
    print('ok')
