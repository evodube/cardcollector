#!/usr/bin/env python3
"""Makes Meshes/CardCollector/Pack.nif: a foil card pack that lies about like any other loose thing.

    python tools/make_nif.py <the game's Props/Cigar/CigarettePack.nif>

The result is in the repo: only needed again after a change here. The cigarette pack gives the nif its make-up and its loose
physics (one box, 4 x 2 x 10: a card pack is close enough), the shape and textures are ours. Like the cigarette pack it's
stood on end; it falls over as easily.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from niflib import Nif

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H, D = 5.0, 9.0, 1.15          # game units (1 = 1.43 cm): 7 x 13 cm
CRIMP = 0.068
half = lambda v: struct.pack("<e", v)
byte = lambda v: max(0, min(255, int(round((v * 0.5 + 0.5) * 255))))


def thick(u, v):
    """half the pack's thickness at a point: full in the middle, flat at the crimps, thin at the sides"""
    if v <= CRIMP or v >= 1 - CRIMP:
        return 0.05
    k = min(1.0, (v - CRIMP) / 0.10, (1 - CRIMP - v) / 0.10)
    s = min(1.0, u / 0.13, (1 - u) / 0.13)
    return 0.05 + (D / 2 - 0.05) * math.sin(k * math.pi / 2) * math.sin(max(0.0, s) * math.pi / 2)


def pack():
    us = [0, .04, .13, .35, .65, .87, .96, 1]
    vs = [0, CRIMP * .98, CRIMP + .03, CRIMP + .10, .5, 1 - CRIMP - .10, 1 - CRIMP - .03, 1 - CRIMP * .98, 1]
    verts, tris = [], []
    for side in (-1, 1):  # the front looks at -y
        base = len(verts)
        for v in vs:
            for u in us:
                e = 1e-3
                x, z = (u - .5) * W, (1 - v) * H
                y = side * thick(u, v)
                dx = side * (thick(min(1, u + e), v) - thick(max(0, u - e), v)) / ((min(1, u + e) - max(0, u - e)) * W)
                dz = -side * (thick(u, min(1, v + e)) - thick(u, max(0, v - e))) / ((min(1, v + e) - max(0, v - e)) * H)
                n = [-dx * side, side, -dz * side]
                ln = math.sqrt(sum(c * c for c in n))
                n = [c / ln for c in n]
                # the texture: front on the left half; the back, seen from behind, on the right one
                tu = u * .5 if side < 0 else .5 + (1 - u) * .5
                # the game keeps the way the texture runs down in "tangent", the way it runs across in "bitangent"
                def unit(q):
                    ln = math.sqrt(sum(c * c for c in q))
                    return [c / ln for c in q]
                tan = unit([0, -dz, -1])
                sx = 1 if side < 0 else -1
                bit = unit([sx, sx * dx, 0])
                verts.append(((x, y, z), (tu, v), n, tan, bit))
        w = len(us)
        for j in range(len(vs) - 1):
            for i in range(w - 1):
                a, b, c, d = base + j * w + i, base + j * w + i + 1, base + (j + 1) * w + i, base + (j + 1) * w + i + 1
                tris += [(a, c, b), (b, c, d)] if side < 0 else [(a, b, c), (b, d, c)]
    # every triangle must face the way its corners' normals do
    for t in tris:
        p = [verts[i][0] for i in t]
        e, f = [p[1][k] - p[0][k] for k in range(3)], [p[2][k] - p[0][k] for k in range(3)]
        n = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]]
        assert sum(n[k] * verts[t[0]][2][k] for k in range(3)) > 0
    return verts, tris


def main():
    nif = Nif(open(sys.argv[1], "rb").read())
    kinds = [k for k, _ in nif.b]
    shape, shader, textures = (nif.b[kinds.index(k)][1] for k in ("BSTriShape", "BSLightingShaderProperty", "BSShaderTextureSet"))
    verts, tris = pack()
    at = 8 + 4 + 4 + 52 + 4  # name, extra data (none), controller, flags, transform, collision
    assert struct.unpack_from("<I", shape, 4)[0] == 0
    desc, ntri, nvert, size = struct.unpack_from("<QIHI", shape, at + 28)
    assert (desc & 15) * 4 == 20 and size == nvert * 20 + ntri * 6 and len(shape) == at + 46 + size, (desc & 15, ntri, nvert, size, len(shape), at)
    data = b""
    for p, uv, n, t, b in verts:
        data += b"".join(map(half, p)) + half(b[0]) + half(uv[0]) + half(uv[1])
        data += bytes([byte(n[0]), byte(n[1]), byte(n[2]), byte(b[1])]) + bytes([byte(t[0]), byte(t[1]), byte(t[2]), byte(b[2])])
    data += b"".join(struct.pack("<3H", *t) for t in tris)
    radius = math.sqrt((W / 2) ** 2 + (H / 2) ** 2 + (D / 2) ** 2)
    shape[at:] = struct.pack("<4f", 0, 0, H / 2, radius) + shape[at + 16:at + 28] + struct.pack("<QIHI", desc, len(tris), len(verts), len(data)) + data
    names = [b"textures\\CardCollector\\Packs\\Pack000_d.dds", b"textures\\CardCollector\\Pack_n.dds"] + [b""] * 5 + [b"textures\\CardCollector\\Pack_s.dds", b"", b""]
    old = []
    q = 4
    for _ in range(struct.unpack_from("<I", textures, 0)[0]):
        n = struct.unpack_from("<I", textures, q)[0]
        old.append(bytes(textures[q + 4:q + 4 + n]))
        q += 4 + n
    assert [bool(o) for o in old] == [bool(n) for n in names], old  # the same slots as the game's
    textures[:] = struct.pack("<I", len(names)) + b"".join(struct.pack("<I", len(n)) + n for n in names)
    nif.str = [s.replace(b"LowPoly_Pack", b"CardCollectorPack") for s in nif.str]
    out = os.path.join(ROOT, "dist/Data/Meshes/CardCollector/Pack.nif")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    data = nif.write()
    open(out, "wb").write(data)
    assert Nif(data).write() == data
    # every pack item's own: the same, with the texture the plugin paints for its set (src/Wrapper.cpp)
    for i in range(128):
        p = os.path.join(os.path.dirname(out), f"Packs/Pack{i:03d}.nif")
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(data.replace(b"Pack000_d.dds", b"Pack%03d_d.dds" % i))
    # the one they start with, and keep if that texture can't be written
    textures[:] = bytes(textures).replace(b"\x2a\x00\x00\x00textures\\CardCollector\\Packs\\Pack000_d.dds", b"\x21\x00\x00\x00textures\\CardCollector\\Pack_d.dds")
    data = nif.write()
    open(out, "wb").write(data)
    assert Nif(data).write() == data and b"CardCollector\\Pack_d.dds" in data
    print("made", out, len(verts), "corners", len(tris), "triangles")


main()
