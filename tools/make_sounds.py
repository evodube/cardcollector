#!/usr/bin/env python3
"""Makes dist/Data/F4SE/Plugins/CardCollector/Sounds from recordings that are free for any use (CC0). The results are in the
repo: only needed again after a change here. Needs ffmpeg, numpy, and these npm packages unpacked in one folder:

    npm pack game-sound-effects @fastmotion/sfx media-cut-workbench-sounds-sfx
    python tools/make_sounds.py <that folder>

  casino/   Casino Audio, by Kenney (kenney.nl): cards slid, placed, a pack of cards opened and taken out
  kit/      SFX Kit, by Wyzowl: whooshes, shimmers, stings
  tear      Micro Pack - CaptSubtle - Melon, by Ben Burnes (abstractionmusic.com): a paper rip

Any of them can be replaced: 16 bit wav, the same name. "Flip 2.wav" to "Flip 4.wav" are played in turn with "Flip.wav".
"""
import base64
import glob
import os
import re
import subprocess
import sys
import wave

import numpy as np

SR = 44100
SRC = sys.argv[1]
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "dist/Data/F4SE/Plugins/CardCollector/Sounds")


def find(name):
    hits = [f for f in glob.glob(os.path.join(SRC, "**", name), recursive=True)]
    assert hits, name
    return hits[0]


def load(name, trim=True):
    kind, name = name.split("/")
    data = None
    if kind == "casino":
        path = find(os.path.join("casino-audio", name + ".js"))
        data = base64.b64decode(re.search(r'= "([^"]+)"', open(path).read())[1] + "==")
        path = "-"
    else:
        path = find(name + (".flac" if kind == "kit" else ".wav"))
    y = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "2", "-ar", str(SR), "-f", "f32le", "-"], input=data, capture_output=True, check=True).stdout, "f4").reshape(-1, 2).copy()
    if trim:  # from just before it's first heard, so it comes exactly when it's wanted
        loud = np.where(np.abs(y).max(1) > np.abs(y).max() * 0.05)[0]
        y = y[max(0, loud[0] - 200):]
    return y / np.abs(y).max()


def mix(*parts, cut=None, fade=0.05):
    """(sound, starts at, how loud)..."""
    n = max(int(at * SR) + len(y) for y, at, _ in parts)
    out = np.zeros((n, 2))
    for y, at, v in parts:
        i = int(at * SR)
        out[i:i + len(y)] += y * v
    if cut:
        out = out[:int(cut * SR)]
    k = min(len(out), int(fade * SR))
    out[-k:] *= np.linspace(1, 0, k)[:, None]
    return out


L = load
SOUNDS = {
    "Whoosh": (.42, lambda: mix((L("kit/whoosh-medium-soft"), 0, 1))),
    # the crimp goes with a snap, then it rips across
    "Tear": (.85, lambda: mix((L("cut/164-paper-tear"), 0, 1), (L("casino/cards-pack-open-2"), .02, .55), (L("casino/cards-pack-open-1"), .52, .5), cut=1.15, fade=.35)),
    "Slide": (.6, lambda: mix((L("casino/cards-pack-take-out-2"), 0, 1))),
    "Flip": (.62, lambda: mix((L("casino/card-slide-2"), 0, 1))),
    "Flip 2": (.62, lambda: mix((L("casino/card-slide-5"), 0, 1))),
    "Flip 3": (.62, lambda: mix((L("casino/card-slide-4"), 0, 1))),
    "Deal": (.5, lambda: mix((L("casino/card-place-4"), 0, 1))),
    "Deal 2": (.5, lambda: mix((L("casino/card-slide-7"), 0, 1))),
    "Deal 3": (.5, lambda: mix((L("casino/card-slide-6"), 0, 1))),
    "Click": (.4, lambda: mix((L("kit/click-tap-medium"), 0, 1), fade=.005)),
    "ShineS": (.42, lambda: mix((L("kit/shimmer-short-bright"), 0, 1))),
    "ShineSR": (.5, lambda: mix((L("kit/shimmer-medium-bright"), 0, 1), (L("kit/shimmer-short-sparkle"), .12, .4))),
    "ShineSSR": (.7, lambda: mix((L("kit/sting-bright-short"), 0, 1), (L("kit/shimmer-medium-sparkle"), .3, .3))),
    "ShineUR": (.78, lambda: mix((L("kit/sting-bright-long"), 0, 1), (L("kit/boom-hit-soft"), 0, .6), (L("kit/shimmer-long-sparkle"), .5, .3))),
    "ShineLR": (.88, lambda: mix((L("kit/sting-bold-long"), 0, 1), (L("kit/sting-bright-long"), .15, .5), (L("kit/shimmer-long-bright"), .9, .5))),
}

os.makedirs(OUT, exist_ok=True)
for old in glob.glob(os.path.join(OUT, "*.wav")):
    os.remove(old)
for name, (level, make) in SOUNDS.items():
    y = make()
    y = y / np.abs(y).max() * level
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    print(f"{name:10s}{len(y) / SR:5.2f} s")
