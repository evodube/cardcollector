#!/usr/bin/env python3
"""Writes dist/Data/CardCollector.esp (flagged light: it takes no plugin slot).      python tools/make_esp.py [out.esp]

Master: Fallout4.esm only. Nothing of the game's is changed here: shops, loot and the odds are set by the plugin while the
game runs (src/Game.cpp), so there's nothing to conflict with other mods.

    800 KYWD CardCollectorPack       on every pack: the perk below looks for it
    801 PERK CardCollectorOpenPerk   the second choice on a pack lying about: R) Open. The plugin gives it to the player
    802 MGEF CardCollectorPackEffect does nothing: an item in Aid needs an effect
    803 LVLI CardCollectorShop       what a shop gets     \\
    804 LVLI CardCollectorOften      good spots for a pack  > filled by the plugin with the packs of the sets that are installed
    805 LVLI CardCollectorSeldom     everywhere else      /
    900-97F ALCH CardCollectorPack001-128   the packs, one for each set. The plugin names them after their sets

A pack is an Aid item, so using it in the Pip-Boy (or from a favorite) opens it.
Record layouts follow Fallout4.esm's own (Gumdrops, RestoreHealthFood, Cannibal01).
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OWN = 0x01000000
KYWD, PERK, MGEF, SHOP, OFTEN, SELDOM, FIRST_PACK = (OWN | i for i in (0x800, 0x801, 0x802, 0x803, 0x804, 0x805, 0x900))
PACKS = 128
PRICE = 100


def sub(sig, data):
    return sig + struct.pack("<H", len(data)) + data


def z(t):
    return t.encode("cp1252") + b"\0"


def u32(*v):
    return struct.pack(f"<{len(v)}I", *v)


def rec(sig, fid, body, flags=0):
    return sig + struct.pack("<IIIIHH", len(body), flags, fid, 0, 131, 0) + body


def group(sig, body):
    return b"GRUP" + struct.pack("<I", 24 + len(body)) + sig + struct.pack("<iHHI", 0, 0, 0, 0) + body


def w(t):
    return struct.pack("<H", len(t)) + t.encode()


def perk():
    script = "CardCollector_OpenPerk"
    # version 6, object format 2, no scripts of its own; then the fragments: version 3, their script (no properties), one of
    # them: index 0, for the perk's entry 0
    vmad = struct.pack("<HHH", 6, 2, 0) + b"\x03" + w(script) + b"\0" + struct.pack("<H", 0) + struct.pack("<H", 1) + struct.pack("<HhB", 0, 0, 1) + w(script) + w("Fragment_Entry_00")
    # on what's looked at: HasKeyword(CardCollectorPack) == 1
    cond = bytes.fromhex("009b1b00") + struct.pack("<fHHIIIIi", 1.0, 0x230, 0, KYWD, 0, 0, 0, -1)
    assert len(cond) == 32
    return rec(b"PERK", PERK, sub(b"EDID", z("CardCollectorOpenPerk")) + sub(b"VMAD", vmad) + sub(b"FULL", z("Card Collector")) + sub(b"DESC", z(""))
               + sub(b"DATA", bytes([0, 0, 1, 0, 1]))       # not a trait, level 0, one rank, not playable, hidden
               + sub(b"PRKE", bytes([2, 0, 0])) + sub(b"DATA", bytes([0x0E, 0x09, 2]))  # entry point: activate, add a choice
               + sub(b"PRKC", b"\x01") + sub(b"CTDA", cond)
               + sub(b"EPFT", b"\x04") + sub(b"EPFB", struct.pack("<H", 0)) + sub(b"EPF2", z("Open")) + sub(b"EPF3", struct.pack("<H", 0)) + sub(b"PRKF", b""))


def effect():
    d = bytearray(152)
    struct.pack_into("<I", d, 0, 0x8E00)   # hidden, no duration, magnitude or area
    struct.pack_into("<I", d, 64, 1)       # script (with none on it)
    struct.pack_into("<II", d, 80, 1, 0)   # fire and forget, on yourself
    struct.pack_into("<f", d, 112, 1.0)
    struct.pack_into("<I", d, 136, 1)      # as RestoreHealthFood has it
    return rec(b"MGEF", MGEF, sub(b"EDID", z("CardCollectorPackEffect")) + sub(b"FULL", z("Cards")) + sub(b"DATA", bytes(d)) + sub(b"SNDD", b"") + sub(b"DNAM", z("")))


def pack(i):
    return rec(b"ALCH", FIRST_PACK + i, sub(b"EDID", z(f"CardCollectorPack{i + 1:03d}")) + sub(b"OBND", struct.pack("<6h", -3, -1, 0, 3, 1, 9))
               + sub(b"FULL", z("Card Pack")) + sub(b"KSIZ", u32(1)) + sub(b"KWDA", u32(KYWD)) + sub(b"MODL", z("CardCollector\\Pack.nif")) + sub(b"DESC", z(""))
               + sub(b"DATA", struct.pack("<f", 0.1)) + sub(b"ENIT", struct.pack("<iIIfI", PRICE, 1, 0, 0.0, 0)) + sub(b"DNAM", z(""))
               + sub(b"EFID", u32(MGEF)) + sub(b"EFIT", struct.pack("<fII", 0.0, 0, 0)))


def leveled(fid, name):
    return rec(b"LVLI", fid, sub(b"EDID", z(name)) + sub(b"OBND", bytes(12)) + sub(b"LVLD", b"\0") + sub(b"LVLM", b"\0") + sub(b"LVLF", b"\x03"))


def build():
    groups = [(b"KYWD", [rec(b"KYWD", KYWD, sub(b"EDID", z("CardCollectorPack")) + sub(b"CNAM", bytes.fromhex("ffffff00")) + sub(b"TNAM", u32(0)))]),
              (b"MGEF", [effect()]),
              (b"ALCH", [pack(i) for i in range(PACKS)]),
              (b"LVLI", [leveled(SHOP, "CardCollectorShop"), leveled(OFTEN, "CardCollectorOften"), leveled(SELDOM, "CardCollectorSeldom")]),
              (b"PERK", [perk()])]
    count = sum(len(r) for _, r in groups) + len(groups)
    head = sub(b"HEDR", struct.pack("<fiI", 1.0, count, 0xA00)) + sub(b"CNAM", z("evodube")) + sub(b"SNAM", z("Card Collector")) + sub(b"MAST", z("Fallout4.esm")) + sub(b"DATA", bytes(8)) + sub(b"INTV", u32(1))
    return b"TES4" + struct.pack("<IIIIHH", len(head), 0x200, 0, 0, 131, 0) + head + b"".join(group(s, b"".join(r)) for s, r in groups)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "dist/Data/CardCollector.esp")
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    data = build()
    open(out, "wb").write(data)
    print("wrote", out, len(data), "bytes")
