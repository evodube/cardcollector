#!/usr/bin/env python3
"""Reads CardCollector.esp back the way the game does: sizes add up, ids fit a light plugin, everything named is there, and the
form ids in src/Forms.h are the ones in the file."""
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = open(os.path.join(ROOT, "dist/Data/CardCollector.esp"), "rb").read()


def subs(b):
    i, out = 0, []
    while i < len(b):
        n = struct.unpack_from("<H", b, i + 4)[0]
        assert i + 6 + n <= len(b)
        out.append((b[i:i + 4], b[i + 6:i + 6 + n]))
        i += 6 + n
    return out


size, flags = struct.unpack_from("<II", d, 4)
assert d[:4] == b"TES4" and flags == 0x200
head = dict(subs(d[24:24 + size]))
at, forms, groups = 24 + size, {}, 0
while at < len(d):
    assert d[at:at + 4] == b"GRUP"
    n, label = struct.unpack_from("<I4s", d, at + 4)
    end, at, groups = at + n, at + 24, groups + 1
    while at < end:
        sig, z, fl, fid = struct.unpack_from("<4sIII", d, at)
        assert sig == label and fid not in forms and fid >> 24 == 1 and 0x800 <= (fid & 0xFFFFFF) <= 0xFFF, hex(fid)
        forms[fid] = (sig.decode(), subs(d[at + 24:at + 24 + z]))
        at += 24 + z
    assert at == end
assert struct.unpack_from("<i", head[b"HEDR"], 4)[0] == len(forms) + groups
edids = [dict(s)[b"EDID"] for _, s in forms.values()]
assert len(set(edids)) == len(edids)
for fid, (sig, s) in forms.items():
    for k, v in s:
        for ref in struct.unpack(f"<{len(v) // 4}I", v) if k in (b"KWDA", b"EFID") else ():
            assert ref in forms, (hex(fid), k, hex(ref))
    if sig == "ALCH":
        q = dict(s)
        assert struct.unpack_from("<i", q[b"ENIT"])[0] == 100 and len(q[b"ENIT"]) == 20 and len(q[b"EFIT"]) == 12
        assert os.path.exists(os.path.join(ROOT, "dist/Data/Meshes", *q[b"MODL"][:-1].decode().split("\\")))
    if sig == "PERK":
        v = dict(s)[b"VMAD"]
        assert v.count(b"CardCollector_OpenPerk") == 2 and v.endswith(b"Fragment_Entry_00")
        psc = open(os.path.join(ROOT, "papyrus/CardCollector_OpenPerk.psc")).read()
        assert re.search(r"^Scriptname CardCollector_OpenPerk Extends Perk", psc, re.M | re.I) and "Function Fragment_Entry_00(ObjectReference" in psc
h = open(os.path.join(ROOT, "src/Forms.h")).read()
ids = {n: int(v, 16) for n, v in re.findall(r"\bk(\w+)\s*=\s*(0x[0-9A-Fa-f]+)", h)}
want = {"Keyword": "KYWD", "Perk": "PERK", "Shop": "LVLI", "Often": "LVLI", "Seldom": "LVLI", "FirstPack": "ALCH"}
for n, sig in want.items():
    assert forms[0x01000000 | ids[n]][0] == sig, n
assert sum(s == "ALCH" for s, _ in forms.values()) == int(re.search(r"kPacks\s*=\s*(\d+)", h)[1])
# every pack item's own model shows its own texture, which the plugin writes; the shared one is what there is before that
for i in range(int(re.search(r"kPacks\s*=\s*(\d+)", h)[1])):
    nif = open(os.path.join(ROOT, f"dist/Data/Meshes/CardCollector/Packs/Pack{i:03d}.nif"), "rb").read()
    assert b"textures\\CardCollector\\Packs\\Pack%03d_d.dds" % i in nif
    assert open(os.path.join(ROOT, f"dist/Data/Textures/CardCollector/Packs/Pack{i:03d}_d.dds"), "rb").read(36)[32:] != b"CCPK"
assert b"textures\\CardCollector\\Pack_d.dds" in open(os.path.join(ROOT, "dist/Data/Meshes/CardCollector/Pack.nif"), "rb").read()
print(len(forms), "records, plugin ok")
