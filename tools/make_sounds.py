#!/usr/bin/env python3
"""Makes the sounds (numpy): dist/Data/F4SE/Plugins/WaifuCards/Sounds/*.wav. Replace any of them with a 16 bit wav of your own."""
import os
import wave

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "dist/Data/F4SE/Plugins/WaifuCards/Sounds")
SR = 44100
rng = np.random.default_rng(4)


def t(s):
    return np.arange(int(s * SR)) / SR


def band(x, lo, hi):
    f = np.fft.rfft(x)
    q = np.fft.rfftfreq(len(x), 1 / SR)
    f *= 1 / (1 + (lo / np.maximum(q, 1)) ** 4) / (1 + (q / hi) ** 4)
    return np.fft.irfft(f, len(x))


def env(x, a, d):
    return np.minimum(x / a, 1) * np.exp(-np.maximum(x - a, 0) / d)


def whoosh():
    x = t(0.45)
    n = rng.standard_normal(len(x))
    k = np.sin(np.pi * np.clip(x / 0.42, 0, 1)) ** 2
    return band(n, 250, 1400) * k + 0.5 * band(n, 900, 3800) * k ** 3


def tear():
    x = t(0.72)
    n = rng.standard_normal(len(x))
    # foil: a dense run of tiny snaps under a hiss that climbs
    snaps = np.zeros(len(x))
    for at in np.cumsum(rng.exponential(0.0042, 150)) + 0.03:
        i = int(at * SR)
        if i < len(x) - 400:
            snaps[i:i + 400] += rng.standard_normal(400) * np.exp(-np.arange(400) / (18 + 50 * rng.random())) * (0.4 + rng.random())
    k = np.minimum(x / 0.03, 1) * np.clip((0.62 - x) / 0.10, 0, 1)
    out = band(n, 1800, 9000) * k * (0.5 + 0.9 * x / 0.6) + 1.5 * band(snaps, 1200, 11000)
    i = int(0.56 * SR)
    pop = rng.standard_normal(3000) * np.exp(-np.arange(3000) / 260)
    out[i:i + 3000] += 2.0 * band(pop, 500, 6000)
    return out


def slide():
    x = t(0.55)
    n = rng.standard_normal(len(x))
    return band(n, 1400, 5200) * np.sin(np.pi * np.clip(x / 0.5, 0, 1)) ** 1.5 * (1 + 0.35 * np.sin(x * 2 * np.pi * 34))


def flip():
    x = t(0.26)
    n = rng.standard_normal(len(x))
    out = band(n, 700, 4200) * env(x, 0.05, 0.035)
    i = int(0.15 * SR)
    m = len(x) - i
    out[i:] += 1.7 * band(rng.standard_normal(m), 500, 2600) * np.exp(-np.arange(m) / 420)
    return out


def click():
    x = t(0.07)
    return np.sin(2 * np.pi * 1250 * x) * np.exp(-x / 0.008) + 0.4 * band(rng.standard_normal(len(x)), 1500, 6000) * np.exp(-x / 0.004)


def bell(f, s, d, bright=1.0):
    x = t(s)
    y = sum(a * np.sin(2 * np.pi * f * r * x + p) * np.exp(-x / (d / (1 + 0.8 * (r - 1)))) for r, a, p in ((1, 1, 0), (2.0, 0.42 * bright, 1), (3.01, 0.22 * bright, 2), (4.17, 0.13 * bright, 0.5), (5.43, 0.08 * bright, 1.4)))
    return y * np.minimum(x / 0.003, 1)


def notes(seq, s, d, bright=1.0):
    out = np.zeros(int(s * SR))
    for at, f, v in seq:
        b = bell(f, s - at, d, bright) * v
        i = int(at * SR)
        out[i:i + len(b)] += b[: len(out) - i]
    for delay, g in ((0.061, 0.26), (0.097, 0.2), (0.151, 0.14), (0.233, 0.1)):  # a little room
        i = int(delay * SR)
        out[i:] += out[:-i] * g
    return out


def shimmer(s, d):
    x = t(s)
    y = np.zeros(len(x))
    for _ in range(34):
        at = rng.random() * d
        b = bell(rng.choice([2093, 2637, 3136, 3951, 4186, 5274]), 0.5, 0.10, 0.3) * 0.12
        i = int(at * SR)
        y[i:i + len(b)] += b[: len(y) - i]
    return y


E5, G5, B5, C6, D6, E6, G6, A5, C5, B6 = 659.3, 784, 987.8, 1046.5, 1174.7, 1318.5, 1568, 880, 523.3, 1975.5
SOUNDS = {
    "Whoosh": whoosh, "Tear": tear, "Slide": slide, "Flip": flip, "Click": click,
    "ShineLow": lambda: notes([(0, E5, .8), (.07, B5, .9)], 1.1, .32),
    "ShineHigh": lambda: notes([(0, C5, .6), (.07, G5, .7), (.14, C6, .8), (.21, E6, 1)], 1.9, .5) + shimmer(1.9, .8) * .8,
    "ShineTop": lambda: notes([(0, C5 / 2, .9), (0, C5, .6), (.08, G5, .7), (.16, C6, .8), (.24, E6, .9), (.32, G6, 1), (.62, C6, .5), (.62, E6, .6), (.62, B6, .5), (.62, G6, .7)], 3.0, .8) + shimmer(3.0, 1.6) * 1.2,
}
LEVEL = {"Whoosh": .5, "Tear": .75, "Slide": .45, "Flip": .6, "Click": .4, "ShineLow": .5, "ShineHigh": .62, "ShineTop": .75}

os.makedirs(OUT, exist_ok=True)
for name, make in SOUNDS.items():
    y = make()
    y[-400:] *= np.linspace(1, 0, 400)
    y = y / np.abs(y).max() * LEVEL[name]
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
print("made", len(SOUNDS), "sounds")
