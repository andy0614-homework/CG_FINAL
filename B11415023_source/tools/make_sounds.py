"""Synthesizes the tropical sounds of the game (no recordings, no licenses).

    python tools/make_sounds.py assets/sounds

bgm.wav      a steel-drum / marimba loop over soft waves (about 19 s, loops)
snowman.wav  the coconut crab: claws clacking
boom.wav     a coconut hitting a car: a hollow wooden thud
splash.wav   a splash into the lagoon
event.wav    a conch-like horn when an event starts
"""
import sys, wave, numpy as np

SR = 22050
rng = np.random.default_rng(7)

def save(path, x):
    x = np.clip(x / max(1e-9, np.max(np.abs(x))) * 0.85, -1, 1)
    data = (x * 32767).astype(np.int16)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(data.tobytes())

def env(n, a, d):
    t = np.arange(n) / SR
    return np.minimum(1, t / max(a, 1e-4)) * np.exp(-t / d)

def steel_drum(freq, dur):
    # a few inharmonic partials with fast attack, like a pan
    n = int(dur * SR); t = np.arange(n) / SR
    x = (np.sin(2 * np.pi * freq * t) + 0.5 * np.sin(2 * np.pi * freq * 2.0 * t)
         + 0.25 * np.sin(2 * np.pi * freq * 3.01 * t) + 0.15 * np.sin(2 * np.pi * freq * 4.2 * t))
    return x * env(n, 0.004, 0.35)

def marimba(freq, dur):
    n = int(dur * SR); t = np.arange(n) / SR
    x = np.sin(2 * np.pi * freq * t) + 0.3 * np.sin(2 * np.pi * freq * 4.0 * t) * np.exp(-t / 0.05)
    return x * env(n, 0.002, 0.25)

def lowpass(x, a):
    y = np.empty_like(x); acc = 0.0
    for i, v in enumerate(x):
        acc += a * (v - acc); y[i] = acc
    return y

def waves(dur):
    n = int(dur * SR); t = np.arange(n) / SR
    noise = rng.standard_normal(n)
    swell = 0.55 + 0.45 * np.sin(2 * np.pi * t / 6.0) ** 2
    return lowpass(noise, 0.05) * swell * 0.6

def note(name):
    names = {'C': -9, 'D': -7, 'E': -5, 'F': -4, 'G': -2, 'A': 0, 'B': 2}
    o = int(name[-1]); k = names[name[0]] + (1 if '#' in name else 0)
    return 440.0 * 2 ** ((k + 12 * (o - 4)) / 12)

def bgm(path):
    bpm = 100; beat = 60 / bpm
    melody = ['E5', 'G5', 'A5', 'G5', 'E5', 'D5', 'C5', 'D5', 'E5', 'G5', 'C6', 'A5', 'G5', 'E5', 'D5', 'E5',
              'C5', 'E5', 'G5', 'E5', 'F5', 'A5', 'G5', 'F5', 'E5', 'D5', 'E5', 'G5', 'E5', 'D5', 'C5', '-']
    bass = ['C3', 'C3', 'A2', 'A2', 'F2', 'F2', 'G2', 'G2']
    total = len(melody) * beat / 2 + 1
    n = int(total * SR); out = np.zeros(n)
    for i, m in enumerate(melody):
        if m == '-': continue
        s = steel_drum(note(m), 0.9); k = int(i * beat / 2 * SR)
        out[k:k + len(s)] += s[:max(0, n - k)] * 0.7
    for i, b in enumerate(bass * 2):
        s = marimba(note(b), 1.2); k = int(i * beat * SR)
        out[k:k + len(s)] += s[:max(0, n - k)] * 0.5
    # shaker on the off-beats
    for i in range(int(total / (beat / 2))):
        k = int((i + 0.5) * beat / 2 * SR); m = int(0.05 * SR)
        if k + m < n: out[k:k + m] += rng.standard_normal(m) * env(m, 0.002, 0.015) * 0.12
    out += waves(total) * 0.35
    save(path, out)

def crab(path):
    out = np.zeros(int(0.5 * SR))
    for k0 in (0.0, 0.11, 0.19):
        m = int(0.03 * SR); k = int(k0 * SR)
        click = rng.standard_normal(m) * env(m, 0.0005, 0.006)
        click += np.sin(2 * np.pi * 2400 * np.arange(m) / SR) * env(m, 0.0005, 0.01) * 0.6
        out[k:k + m] += click
    save(path, out)

def coconut(path):
    n = int(0.6 * SR); t = np.arange(n) / SR
    thud = np.sin(2 * np.pi * (180 * np.exp(-t * 6)) * t) * env(n, 0.002, 0.12)
    knock = np.sin(2 * np.pi * 620 * t) * env(n, 0.001, 0.03) * 0.5
    save(path, thud + knock + lowpass(rng.standard_normal(n), 0.2) * env(n, 0.001, 0.05) * 0.4)

def splash(path):
    n = int(0.9 * SR)
    x = lowpass(rng.standard_normal(n), 0.35) * env(n, 0.01, 0.25)
    save(path, x + lowpass(rng.standard_normal(n), 0.08) * env(n, 0.05, 0.4) * 0.6)

def horn(path):
    n = int(1.2 * SR); t = np.arange(n) / SR
    f = 233 * (1 + 0.01 * np.sin(2 * np.pi * 5 * t))
    x = sum(np.sin(2 * np.pi * f * h * t) / h for h in (1, 2, 3, 4))
    save(path, x * np.minimum(1, t / 0.15) * np.minimum(1, (1.2 - t) / 0.3))

d = sys.argv[1] if len(sys.argv) > 1 else '.'
bgm(d + '/bgm.wav'); crab(d + '/snowman.wav'); coconut(d + '/boom.wav'); splash(d + '/splash.wav'); horn(d + '/event.wav')
print('ok')
