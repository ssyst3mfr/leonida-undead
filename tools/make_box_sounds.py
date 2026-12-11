# Sons originaux de la boite mystere (synthese pure, melodie composee pour le mod, rien de repris d'un jeu).
# Usage : py -I tools\make_box_sounds.py <dossier de sortie>
import math, os, random, struct, sys, wave

RATE = 44100
random.seed(11)


def write(path, samples, gain=0.9):
    peak = max(1e-9, max(abs(s) for s in samples))
    k = gain / peak
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, s * k)) * 32767)) for s in samples))


def note(n):  # numero MIDI -> Hz
    return 440.0 * 2 ** ((n - 69) / 12)


def celesta(f, t):  # petite cloche douce de boite a musique
    if t < 0:
        return 0.0
    a = min(1.0, t / 0.004)
    return a * (math.sin(2 * math.pi * f * t) * math.exp(-t / 0.55)
                + 0.35 * math.sin(2 * math.pi * f * 4.0 * t) * math.exp(-t / 0.12)
                + 0.12 * math.sin(2 * math.pi * f * 6.9 * t) * math.exp(-t / 0.05))


def box_open():
    # 5,2 s : melodie de boite a musique en mineur, qui accelere un peu, avec une nappe grave et un souffle qui monte
    mel = [57, 64, 69, 72, 71, 67, 64, 67, 65, 69, 74, 77, 76, 72, 69, 72,
           62, 69, 74, 77, 76, 74, 71, 68, 69, 72, 76, 81, 80, 76, 72, 69]
    n = int(RATE * 5.2)
    out = [0.0] * n
    t0 = 0.0
    step = 0.17
    for i, m in enumerate(mel):
        start = int(t0 * RATE)
        f = note(m + 12)
        for j in range(start, min(n, start + int(RATE * 1.6))):
            out[j] += 0.5 * celesta(f, (j - start) / RATE)
        t0 += step
        step = max(0.12, step * 0.985)
    for i in range(n):
        t = i / RATE
        swell = min(1.0, t / 4.5) ** 2
        out[i] += 0.18 * swell * (math.sin(2 * math.pi * note(45) * t) + 0.5 * math.sin(2 * math.pi * note(52) * t))
        out[i] += 0.05 * swell * (random.random() * 2 - 1)
        out[i] *= min(1.0, (5.2 - t) / 0.25)
    return out


def tick():
    n = int(RATE * 0.06)
    return [math.sin(2 * math.pi * 2400 * (i / RATE)) * math.exp(-(i / RATE) / 0.012)
            + 0.4 * (random.random() * 2 - 1) * math.exp(-(i / RATE) / 0.004) for i in range(n)]


def reveal():
    # 2,4 s : coup grave + accord majeur brillant + scintillement qui descend
    n = int(RATE * 2.4)
    chord = [69, 73, 76, 81, 85, 88]
    out = []
    for i in range(n):
        t = i / RATE
        v = 0.9 * math.sin(2 * math.pi * 55 * t * (1 - 0.3 * min(1, t / 0.4))) * math.exp(-t / 0.35)
        for k, m in enumerate(chord):
            v += 0.32 * celesta(note(m), t - 0.012 * k)
        v += 0.25 * math.sin(2 * math.pi * note(93 - 6 * t) * t) * math.exp(-t / 0.7) * (0.5 + 0.5 * math.sin(2 * math.pi * 14 * t))
        out.append(v * min(1.0, (2.4 - t) / 0.3))
    return out


if __name__ == '__main__':
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    write(os.path.join(d, 'boite_ouverture.wav'), box_open(), 0.8)
    write(os.path.join(d, 'boite_tick.wav'), tick(), 0.6)
    write(os.path.join(d, 'boite_arme.wav'), reveal(), 0.9)
    print('ok')
