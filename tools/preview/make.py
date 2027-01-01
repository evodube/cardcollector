#!/usr/bin/env python3
"""A video of the mod's screens, without the game (Linux; needs g++, ffmpeg, numpy, Pillow and Dear ImGui 1.90's source):

    python tools/preview/make.py <imgui folder> <cards folder> <script> <out.mp4> [width height]

<cards folder> is laid out like Data/CardCollector. The script's commands are at the end of preview.cpp: own, packs, pull,
open, collection, mouse, click, act, run <seconds>, skip <seconds>...
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FPS = 30


def raw(im, path):
    im = im.convert("RGBA")
    with open(path, "wb") as f:
        f.write(struct.pack("<ii", *im.size) + im.tobytes())


def key(path):
    return "".join(c if c.isascii() and c.isalnum() else "_" for c in path)


def material(work, cards):
    for d in ("img", "vid"):
        os.makedirs(os.path.join(work, d))
    shutil.copytree(os.path.join(ROOT, "assets/fonts"), os.path.join(work, "fonts"))
    root = shutil.copytree(cards, os.path.join(work, "CardCollector"))
    for at, _, files in os.walk(root):
        for f in files:
            p = os.path.join(at, f)
            ext = os.path.splitext(f)[1].lower()
            if ext in (".jpg", ".jpeg", ".png", ".webp"):
                im = Image.open(p)
                im.thumbnail((768, 1152), Image.LANCZOS)
                raw(im, os.path.join(work, "img", key(p)))
            elif ext == ".mp4":
                out = os.path.join(work, "vid", key(p))
                os.makedirs(out)
                b = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-vf", "fps=12,scale=600:900", "-frames:v", "72", "-f", "rawvideo", "-pix_fmt", "rgba", "-"], capture_output=True, check=True).stdout
                n = 600 * 900 * 4
                for i in range(len(b) // n):
                    with open(os.path.join(out, f"{i + 1:03d}"), "wb") as o:
                        o.write(struct.pack("<ii", 600, 900) + b[i * n:(i + 1) * n])
    for a in ("CardBack", "Foil", "FoilBack", "Emblem"):
        raw(Image.open(os.path.join(ROOT, f"dist/Data/F4SE/Plugins/CardCollector/Art/{a}.png")), os.path.join(work, "img", a))
    y, x = np.mgrid[0:270, 0:480]
    raw(Image.fromarray(np.dstack([150 - y * .25, 150 - y * .2, 118 - y * .18]).astype("u1")), os.path.join(work, "img/bg"))


def soundtrack(work, seconds):
    names = ["Whoosh", "Tear", "Slide", "Flip", "Deal", "Click", "ShineS", "ShineSR", "ShineSSR", "ShineUR", "ShineLR"]
    mix = np.zeros(int((seconds + 4) * 44100))
    for turn, line in enumerate(open(os.path.join(work, "sounds.txt"))):
        at, which, vol, pitch = line.split()
        base = os.path.join(ROOT, "dist/Data/F4SE/Plugins/CardCollector/Sounds", names[int(which)])
        takes = [f for f in [base + ".wav"] + [f"{base} {i}.wav" for i in (2, 3, 4)] if os.path.exists(f)]
        with wave.open(takes[turn % len(takes)]) as w:
            y = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).mean(1) / 32768
        y = np.interp(np.arange(0, len(y) - 1, float(pitch)), np.arange(len(y)), y) * float(vol)
        i = int(float(at) * 44100)
        if i < len(mix):  # (a script that skips time has sounds past the end)
            mix[i:i + len(y)] += y[: len(mix) - i]
    out = os.path.join(work, "sound.wav")
    with wave.open(out, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes((np.clip(mix * .8, -1, 1) * 32767).astype("<i2").tobytes())
    return out


def main():
    imgui, cards, script, out = sys.argv[1:5]
    w, h = (sys.argv[5], sys.argv[6]) if len(sys.argv) > 6 else ("1280", "720")
    with tempfile.TemporaryDirectory() as work:
        exe = os.path.join(work, "preview")
        src = [os.path.join(ROOT, p) for p in ("tools/preview/preview.cpp", "src/View.cpp", "src/Cards.cpp", "src/Etch.cpp", "src/Wrapper.cpp")] + [os.path.join(imgui, f"imgui{p}.cpp") for p in ("", "_draw", "_tables", "_widgets")]
        subprocess.run(["g++", "-std=c++23", "-O3", "-march=native", "-DIMGUI_DEFINE_MATH_OPERATORS", "-I" + imgui, "-o", exe, *src], check=True)
        material(work, cards)
        silent = os.path.join(work, "silent.mp4")
        p = subprocess.Popen([exe, work, script, w, h, str(FPS)], stdout=subprocess.PIPE)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w}x{h}", "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-crf", "20", "-pix_fmt", "yuv420p", silent], stdin=p.stdout, check=True)
        if p.wait():
            sys.exit("the preview stopped early")
        s = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", silent], capture_output=True, text=True).stdout)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", silent, "-i", soundtrack(work, s), "-c:v", "copy", "-c:a", "aac", "-shortest", "-movflags", "+faststart", out], check=True)


main()
