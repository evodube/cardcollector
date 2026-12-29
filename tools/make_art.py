#!/usr/bin/env python3
"""Draws the mod's own pictures (needs Pillow and numpy):

    python tools/make_art.py        -> dist/Data/F4SE/Plugins/CardCollector/Art/*.png  and  dist/Data/Textures/CardCollector/*.dds

CardBack.png   the back of every card, unless a set has its own
Foil.png       a grey foil wrapper: the plugin tints it with the set's colour
FoilBack.png   its back, with the seam down the middle
Emblem.png     what's on the front of a pack: a fan of cards behind a star. See-through, for any color of foil
Holo.png       the foil on SSR, UR and LR cards: two patterns of facets side by side, white, only their see-throughness differs
Pack_d/_n/_s.dds  the pack lying in the world (front on the left half, back on the right)
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "dist/Data/F4SE/Plugins/CardCollector/Art")
TEX = os.path.join(ROOT, "dist/Data/Textures/CardCollector")
FONT = os.path.join(ROOT, "assets/fonts/BarlowCondensed-SemiBold.ttf")
rng = np.random.default_rng(11)


def noise(w, h, cell, seed):
    r = np.random.default_rng(seed).random((h // cell + 3, w // cell + 3)).astype("f4")
    im = Image.fromarray((r * 255).astype("u1")).resize(((w // cell + 3) * cell, (h // cell + 3) * cell), Image.BICUBIC)
    return np.asarray(im, "f4")[:h, :w] / 255


def card_back(w=768, h=1152, ss=2):
    W, H = w * ss, h * ss
    yy, xx = np.mgrid[0:H, 0:W].astype("f4")
    cx, cy = W / 2, H / 2
    d = np.hypot((xx - cx) / W, (yy - cy) / H * 1.15)
    a, b = np.array([38, 58, 104], "f4"), np.array([12, 18, 40], "f4")
    t = np.clip(d * 1.7, 0, 1)[..., None]
    img = a * (1 - t) + b * t
    # a lattice of thin diamonds
    s = 64 * ss
    lat = np.minimum(np.abs(((xx + yy * 0.75) % s) - s / 2), np.abs(((xx - yy * 0.75) % s) - s / 2))
    img += (np.clip(1.4 * ss - lat, 0, 1)[..., None]) * np.array([38, 52, 74], "f4") * 0.8
    im = Image.fromarray(np.clip(img, 0, 255).astype("u1")).convert("RGBA")
    gold, pale, teal = (214, 178, 108, 255), (250, 236, 204, 255), (96, 190, 200, 255)
    dr = ImageDraw.Draw(im)

    def frame(m, cut, col, wd):
        m, cut, wd = m * ss, cut * ss, int(wd * ss)
        p = [(m + cut, m), (W - m - cut, m), (W - m, m + cut), (W - m, H - m - cut), (W - m - cut, H - m), (m + cut, H - m), (m, H - m - cut), (m, m + cut)]
        dr.line(p + [p[0], p[1]], fill=col, width=wd, joint="curve")

    frame(26, 34, gold, 5)
    frame(40, 34, (150, 122, 74, 255), 2)

    def star(x, y, r, col, k=0.18, n=4, rot=0.0):
        pts = []
        for i in range(n * 2):
            q = rot + math.pi * i / n - math.pi / 2
            rr = r if i % 2 == 0 else r * k
            pts.append((x + rr * math.cos(q), y + rr * math.sin(q)))
        dr.polygon(pts, fill=col)

    # the medallion: rings, a compass star, and a heart in the middle
    glow = Image.new("RGBA", im.size)
    ImageDraw.Draw(glow).ellipse([cx - 230 * ss, cy - 230 * ss, cx + 230 * ss, cy + 230 * ss], fill=(110, 200, 230, 90))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(60 * ss)))
    dr = ImageDraw.Draw(im)
    dr.ellipse([cx - 226 * ss, cy - 226 * ss, cx + 226 * ss, cy + 226 * ss], fill=(18, 28, 58, 255), outline=gold, width=6 * ss)
    dr.ellipse([cx - 208 * ss, cy - 208 * ss, cx + 208 * ss, cy + 208 * ss], outline=(150, 122, 74, 255), width=2 * ss)
    for i in range(48):
        q = math.tau * i / 48
        r0, r1 = 192 * ss, (204 if i % 4 else 178) * ss
        dr.line([cx + r0 * math.cos(q), cy + r0 * math.sin(q), cx + r1 * math.cos(q), cy + r1 * math.sin(q)], fill=(170, 140, 86, 255), width=2 * ss)
    star(cx, cy, 180 * ss, (60, 122, 150, 255), 0.3, 4, math.pi / 4)
    star(cx, cy, 214 * ss, gold, 0.26)
    star(cx, cy, 196 * ss, (28, 44, 84, 255), 0.24)
    pts = []
    for i in range(200):
        t_ = math.tau * i / 200
        pts.append((cx + 16 * math.sin(t_) ** 3 * 4.6 * ss, cy - 4 * ss - (13 * math.cos(t_) - 5 * math.cos(2 * t_) - 2 * math.cos(3 * t_) - math.cos(4 * t_)) * 4.6 * ss))
    dr.polygon(pts, fill=(236, 92, 134, 255), outline=pale, width=4 * ss)
    dr.ellipse([cx - 46 * ss, cy - 44 * ss, cx - 22 * ss, cy - 20 * ss], fill=(255, 190, 208, 255))
    for sy in (-1, 1):
        star(cx, cy + sy * 330 * ss, 62 * ss, gold, 0.2)
        star(cx, cy + sy * 330 * ss, 34 * ss, teal, 0.3)
        for sx in (-1, 1):
            dr.line([cx + sx * 80 * ss, cy + sy * 330 * ss, cx + sx * 250 * ss, cy + sy * 330 * ss], fill=(170, 140, 86, 255), width=2 * ss)
            star(cx + sx * 160 * ss, cy + sy * 330 * ss, 16 * ss, pale)
            star(cx + sx * 262 * ss, cy + sy * 330 * ss, 11 * ss, gold)
            star(cx + sx * 292 * ss, cy + sy * 482 * ss, 40 * ss, gold, 0.2)
            star(cx + sx * 292 * ss, cy + sy * 482 * ss, 20 * ss, teal, 0.3)
        star(cx, cy + sy * 470 * ss, 18 * ss, pale)
    return im.resize((w, h), Image.LANCZOS)


def emblem(w=768, h=768, ss=2):
    """a sunburst, three cards fanned out, and the card back's star and heart over them"""
    W, H = w * ss, h * ss
    cx, cy = W / 2, H / 2
    gold, deep, pale, ink = (236, 200, 126, 255), (150, 108, 50, 255), (255, 246, 222, 255), (24, 28, 56, 255)
    im = Image.new("RGBA", (W, H))
    # the sunburst: long and short rays, fading out
    rays = Image.new("L", (W, H))
    d = ImageDraw.Draw(rays)
    for i in range(32):
        q, r, k = math.tau * i / 32, (372 if i % 2 == 0 else 318) * ss, 0.046 if i % 2 == 0 else 0.024
        d.polygon([(cx, cy), (cx + r * math.cos(q - k), cy + r * math.sin(q - k)), (cx + r * math.cos(q + k), cy + r * math.sin(q + k))], fill=255)
    yy, xx = np.mgrid[0:H, 0:W].astype("f4")
    dist = np.hypot(xx - cx, yy - cy) / (372 * ss)
    a = np.asarray(rays, "f4") * np.clip(1.15 - dist, 0, 1) * 0.72
    im.alpha_composite(Image.fromarray(np.dstack([np.full((H, W), 255), np.full((H, W), 240), np.full((H, W), 205), a]).astype("u1"), "RGBA"))

    def star(dr, x, y, r, col, k=0.26, rot=0.0):
        pts = []
        for i in range(8):
            q = rot + math.pi * i / 4 - math.pi / 2
            rr = r if i % 2 == 0 else r * k
            pts.append((x + rr * math.cos(q), y + rr * math.sin(q)))
        dr.polygon(pts, fill=col)

    # the cards, held at the bottom like a hand of them
    for turn in (24, -24, 0):
        card = Image.new("RGBA", (W, H))
        c = ImageDraw.Draw(card)
        x0, y0, x1, y1 = cx - 116 * ss, cy - 214 * ss, cx + 116 * ss, cy + 134 * ss
        c.rounded_rectangle([x0, y0, x1, y1], 16 * ss, fill=ink, outline=gold, width=7 * ss)
        c.rounded_rectangle([x0 + 17 * ss, y0 + 17 * ss, x1 - 17 * ss, y1 - 17 * ss], 8 * ss, outline=deep, width=3 * ss)
        for sx in (-1, 1):
            for sy in (y0 + 42 * ss, y1 - 42 * ss):
                star(c, cx + sx * 74 * ss, sy, 20 * ss, gold)
        card = card.rotate(turn, Image.BICUBIC, center=(cx, cy + 250 * ss))
        shadow = Image.new("RGBA", (W, H), (0, 0, 0, 255))
        shadow.putalpha(card.getchannel("A").filter(ImageFilter.GaussianBlur(12 * ss)).point(lambda v: int(v * 0.5)))
        im.alpha_composite(shadow)
        im.alpha_composite(card)
    # the star and the heart
    my = cy - 24 * ss
    d = ImageDraw.Draw(im)
    star(d, cx, my, 150 * ss, (74, 146, 176, 255), 0.34, math.pi / 4)
    star(d, cx, my, 206 * ss, gold)
    star(d, cx, my, 180 * ss, (38, 58, 112, 255), 0.24)
    pts = []
    for i in range(240):
        t = math.tau * i / 240
        pts.append((cx + 16 * math.sin(t) ** 3 * 4.3 * ss, my - 4 * ss - (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) * 4.3 * ss))
    d.polygon(pts, fill=(236, 92, 134, 255))
    d.line(pts + pts[:2], fill=pale, width=5 * ss, joint="curve")
    d.ellipse([cx - 44 * ss, my - 42 * ss, cx - 20 * ss, my - 18 * ss], fill=(255, 196, 212, 255))
    for x, y, r in ((-300, -150, 26), (300, -150, 26), (-330, 60, 16), (330, 60, 16), (-236, -262, 15), (236, -262, 15), (0, -300, 30)):
        star(d, cx + x * ss, cy + y * ss, r * ss, pale, 0.2)
    return im.resize((w, h), Image.LANCZOS)


def holo(w=512, h=768):
    def half(seed):
        r = np.random.default_rng(seed)
        # little facets (nearest of a jittered grid of points), each with its own brightness, a few of them bright
        g, ny, nx = 9, h // 9 + 3, w // 9 + 3
        px = (np.arange(nx)[None, :] + r.random((ny, nx)) - 1) * g
        py = (np.arange(ny)[:, None] + r.random((ny, nx)) - 1) * g
        val = r.random((ny, nx)) ** 2.6
        yy, xx = np.mgrid[0:h, 0:w].astype("f4")
        best, second, out = np.full((h, w), 1e9), np.full((h, w), 1e9), np.zeros((h, w))
        cy, cx = (yy // g).astype(int) + 1, (xx // g).astype(int) + 1
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                j, i = np.clip(cy + dy, 0, ny - 1), np.clip(cx + dx, 0, nx - 1)
                d = np.hypot(px[j, i] - xx, py[j, i] - yy)
                near = d < best
                second = np.where(near, best, np.minimum(second, d))
                out = np.where(near, val[j, i], out)
                best = np.where(near, d, best)
        edge = np.clip((second - best) / 1.2, 0, 1)
        a = 0.10 + 0.78 * out * (0.55 + 0.45 * edge)
        # fine lines, as brushed metal has, and a scatter of points
        a += 0.07 * np.sin((xx * 0.8 + yy * 0.6) * 1.5)
        im = Image.new("L", (w, h))
        d = ImageDraw.Draw(im)
        for _ in range(170):
            x, y, s = r.random() * w, r.random() * h, 1.5 + 4.5 * r.random() ** 3
            d.polygon([(x, y - s), (x + s * .2, y - s * .2), (x + s, y), (x + s * .2, y + s * .2), (x, y + s), (x - s * .2, y + s * .2), (x - s, y), (x - s * .2, y - s * .2)], fill=255)
        return np.clip(np.maximum(a, np.asarray(im.filter(ImageFilter.GaussianBlur(0.6)), "f4") / 255), 0, 1)

    a = np.concatenate([half(1), half(2)], 1) * 255
    return Image.fromarray(np.dstack([np.full_like(a, 255)] * 3 + [a]).astype("u1"), "RGBA")


def foil(back, w=576, h=1024):
    """grey foil, brightness 0-255 with 150 or so as its middle; pinked and crimped ends, see-through outside"""
    yy, xx = np.mgrid[0:h, 0:w].astype("f4")
    u, v = xx / w, yy / h
    crimp = 0.068
    # the pouch's roundness: brighter left of the middle, darker to the sides
    g = 150 + 46 * np.cos((u - 0.36) * math.pi * 1.15) - 60 * np.clip(np.abs(u - 0.5) * 2 - 0.80, 0, 1) / 0.2
    # creases, running from the crimps
    cr = np.zeros((h, w), "f4")
    for i in range(26):
        x0, top, ln, sl, st = rng.random() * w, rng.random() < 0.5, 60 + rng.random() * 230, (rng.random() - 0.5) * 0.5, rng.random()
        y = yy - crimp * h if top else (1 - crimp) * h - yy
        dist = xx - (x0 + sl * y)
        f = np.clip(1 - y / ln, 0, 1) * (y > 0)
        cr += f * (np.exp(-(dist / 5) ** 2) - 0.8 * np.exp(-((dist - 9) / 7) ** 2)) * (18 + 30 * st)
    n = noise(w, h, 64, 3) + 0.5 * noise(w, h, 24, 4)
    g += cr + (n - n.mean()) * 34
    gy, gx = np.gradient(noise(w, h, 96, 9))
    g += np.clip((gx + gy) * 1800, -16, 16)
    if back:
        seam = np.abs(xx - w / 2)
        g -= 14
        g += 26 * np.exp(-((seam - 30) / 3) ** 2) * (v > crimp) * (v < 1 - crimp) - 22 * np.exp(-((seam - 36) / 5) ** 2)
        g += (seam < 28) * (8 * np.sin(yy * 0.9))
    body = (v > crimp) & (v < 1 - crimp)
    cz = ~body
    g = np.where(cz, 150 + 52 * np.sin(xx * math.tau / 11.52) + 20 * np.cos((u - 0.4) * 3), g)
    for e in (crimp, 1 - crimp):
        g -= 70 * np.exp(-((v - e) * h / 3.0) ** 2)
        g += 34 * np.exp(-((v - e) * h / 3.0 - 2.4) ** 2)
    # pinking: zigzag at the very ends
    zig = np.abs((xx / (w / 32)) % 1 - 0.5) * 2 * 11
    alpha = np.clip(np.minimum(yy - zig, (h - 1 - yy) - zig), 0, 1) * np.clip(np.minimum(xx, w - 1 - xx) - 0.5, 0, 1)
    g = np.clip(g, 18, 255)
    return Image.fromarray(np.dstack([g, g, g, alpha * 255]).astype("u1"), "RGBA")


def text(img, xy, s, size, fill, anchor="mm", spacing=0):
    d = ImageDraw.Draw(img)
    f = ImageFont.truetype(FONT, size)
    if not spacing:
        d.text(xy, s, fill, f, anchor)
        return
    w = sum(f.getlength(c) + spacing for c in s) - spacing
    x = xy[0] - w / 2
    for c in s:
        d.text((x, xy[1]), c, fill, f, "lm")
        x += f.getlength(c) + spacing


def world_texture(back_art):
    """512 x 512: front left, plain back right (each 256 x 512 seen as 5 x 9)"""
    tint = np.array([205, 78, 132], "f4") / 160
    sheet = Image.new("RGB", (1024, 1024))
    for i, b in enumerate((False, True)):
        f = np.asarray(foil(b).resize((512, 1024), Image.LANCZOS), "f4")
        rgb = np.clip(f[..., :3] * tint, 0, 255).astype("u1")
        im = Image.fromarray(rgb).convert("RGBA")
        if not b:
            art = back_art.resize((480, 480), Image.LANCZOS)
            im.alpha_composite(art, (16, 262))
            text(im, (256, 176), "CARD COLLECTOR", 74, (255, 244, 224), spacing=2)
            text(im, (256, 836), "10 CARDS", 62, (255, 244, 224), spacing=5)
        # wear: the wasteland's been at it
        im = np.asarray(im.convert("RGB"), "f4")
        n = noise(512, 1024, 32, 20 + i) * 0.6 + noise(512, 1024, 8, 30 + i) * 0.4
        dirt = np.clip((n - 0.52) * 3.2, 0, 1)[..., None] * 0.42
        im = im * 0.86 * (1 - dirt) + np.array([74, 62, 46], "f4") * dirt
        sheet.paste(Image.fromarray(np.clip(im, 0, 255).astype("u1")), (512 * i, 0))
    return sheet.resize((512, 512), Image.LANCZOS)


def dds(img, path, kind):
    """BC1 (DXT1) or BC5 (ATI2), whole mip chain"""
    import io
    import struct
    levels, cur = [], img
    while True:
        if kind == "DXT1":
            b = io.BytesIO()
            cur.convert("RGB").save(b, format="DDS", pixel_format="DXT1")
            levels.append(b.getvalue()[128:])
        else:
            levels.append(bc5(np.asarray(cur.convert("RGB"))))
        if cur.size[0] <= 4:
            break
        cur = cur.resize((cur.size[0] // 2, cur.size[1] // 2), Image.LANCZOS)
    w, h = img.size
    head = b"DDS " + struct.pack("<7I", 124, 0xA1007, h, w, len(levels[0]), 0, len(levels)) + bytes(44)
    head += struct.pack("<2I4s5I", 32, 4, b"DXT1" if kind == "DXT1" else b"ATI2", 0, 0, 0, 0, 0) + struct.pack("<5I", 0x401008, 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(head + b"".join(levels))


def bc4(ch):
    h, w = ch.shape
    b = ch.reshape(h // 4, 4, w // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16).astype("i4")
    hi, lo = b.max(1), b.min(1)
    span = np.maximum(hi - lo, 1)
    q = np.rint((hi[:, None] - b) * 7 / span[:, None]).astype("i8")  # 0 = hi ... 7 = lo
    idx = np.where(q == 0, 0, np.where(q == 7, 1, q + 1))
    idx = np.where((hi == lo)[:, None], 0, idx)
    bits = (idx << (3 * np.arange(16))).sum(1)
    out = np.zeros((len(b), 8), "u1")
    out[:, 0], out[:, 1] = hi, lo
    for i in range(6):
        out[:, 2 + i] = (bits >> (8 * i)) & 255
    return out


def bc5(rgb):
    return np.concatenate([bc4(rgb[..., 0]), bc4(rgb[..., 1])], 1).tobytes()


def main():
    os.makedirs(ART, exist_ok=True)
    os.makedirs(TEX, exist_ok=True)
    back = card_back()
    back.convert("RGB").save(os.path.join(ART, "CardBack.png"), optimize=True)
    foil(False).save(os.path.join(ART, "Foil.png"), optimize=True)
    foil(True).save(os.path.join(ART, "FoilBack.png"), optimize=True)
    emb = emblem()
    emb.save(os.path.join(ART, "Emblem.png"), optimize=True)
    holo().save(os.path.join(ART, "Holo.png"), optimize=True)
    d = world_texture(emb)
    dds(d, os.path.join(TEX, "Pack_d.dds"), "DXT1")
    # bumps from the foil's own shading; a shiny wrapper (red: how strong, green: how sharp)
    hgt = np.concatenate([np.asarray(foil(b).resize((256, 512), Image.LANCZOS), "f4")[..., 0] for b in (False, True)], 1)
    gy, gx = np.gradient(hgt / 255 * 5)
    n = np.dstack([-gx, -gy, np.ones_like(gx)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    dds(Image.fromarray(((n * 0.5 + 0.5) * 255).astype("u1")), os.path.join(TEX, "Pack_n.dds"), "ATI2")
    lum = np.asarray(d.convert("L"), "f4")
    dds(Image.fromarray(np.dstack([np.clip(70 + lum * 0.5, 0, 255), np.full_like(lum, 165), np.zeros_like(lum)]).astype("u1")), os.path.join(TEX, "Pack_s.dds"), "ATI2")
    d.save("/tmp/pack_d.png")


if __name__ == "__main__":
    main()
