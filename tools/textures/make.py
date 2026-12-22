#!/usr/bin/env python3
"""Generates every bitmap texture the game uses (no third-party images).

    python make.py --fonts ../../game/assets/fonts --out ../../game/assets/textures
"""
import argparse
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy import ndimage

ap = argparse.ArgumentParser()
ap.add_argument("--fonts", required=True)
ap.add_argument("--out", required=True)
A = ap.parse_args()
os.makedirs(A.out, exist_ok=True)
JP = os.path.join(A.fonts, "NotoSansJP_700Bold.ttf")
rng = np.random.default_rng(3)


def font(n):
    return ImageFont.truetype(JP, n)


def text(d, xy, s, f, fill, anchor="mm", spacing=0):
    if spacing:
        w = sum(d.textlength(c, f) for c in s) + spacing * (len(s) - 1)
        x = xy[0] - w / 2
        for c in s:
            d.text((x, xy[1]), c, fill, f, anchor="lm")
            x += d.textlength(c, f) + spacing
    else:
        d.text(xy, s, fill, f, anchor=anchor)


def save(im, name):
    im.save(os.path.join(A.out, name), optimize=True)


def fbm(n, octaves, base=4, seed=0, gain=0.5):
    """Tileable value noise in 0..1."""
    r = np.random.default_rng(seed)
    out, amp, tot, f = np.zeros((n, n)), 1.0, 0.0, base
    for _ in range(octaves):
        g = r.random((f, f))
        z = ndimage.zoom(np.pad(g, 2, mode="wrap"), n / f, order=3, mode="grid-wrap", grid_mode=True)
        o = int(2 * n / f)
        out += amp * z[o:o + n, o:o + n]
        tot += amp
        amp *= gain
        f = min(f * 2, n)
    out /= tot
    return (out - out.min()) / (out.max() - out.min())


def normal(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.dstack((-dx, dy, np.ones_like(h)))
    n /= np.linalg.norm(n, axis=2)[..., None]
    return n * 0.5 + 0.5


# ---------------------------------------------------------------- number plates
def plates():
    """4 x 8 atlas. Rows 0-3 green (commercial), 4-6 white (private), 7 yellow (kei)."""
    W, H = 512, 256
    im = Image.new("RGB", (W * 4, H * 8))
    kana_b, kana_p = "あいうえかきくけこを", "さすせそたちつてとなにぬねのはひふほまみむめもやゆよらりるろ"
    for k in range(32):
        r, c = divmod(k, 4)
        com, kei = r < 4, r == 7
        bg, fg = ((12, 92, 58), (240, 244, 240)) if com else ((244, 200, 20), (15, 15, 15)) if kei else ((238, 240, 236), (14, 96, 62))
        d0 = Image.new("RGB", (W, H), bg)
        d = ImageDraw.Draw(d0)
        d.rounded_rectangle((3, 3, W - 4, H - 4), 14, outline=fg, width=3)
        place = ["品川", "足立", "練馬", "千葉"][r % 4 if com else c]
        if com:
            place = ["品川", "品川", "足立", "千葉"][r]
        num = "500" if com else "580" if kei else str(rng.choice([300, 330, 500, 502, 530]))
        text(d, (W / 2 - 20, 52), f"{place} {num}", font(66), fg)
        text(d, (52, 158), str(rng.choice(list(kana_b if com else kana_p))), font(58), fg)
        n = rng.integers(10, 99, 2)
        text(d, (W / 2 + 38, 156), f"{n[0]}-{n[1]}", font(132), fg, spacing=2)
        for x in (W * 0.23, W * 0.77):
            d.ellipse((x - 8, 14, x + 8, 30), fill=(150, 150, 150))
        im.paste(d0, (c * W, r * H))
    save(im.resize((1024, 1024), Image.LANCZOS), "plates.png")


# --------------------------------------------------------------- LED "空車" sign
SIGNS = [("空車", (255, 74, 24)), ("賃走", (70, 255, 90)), ("迎車", (70, 255, 90)), ("回送", (255, 190, 40)),
         ("支払", (255, 190, 40)), ("割増", (70, 255, 90)), ("予約", (70, 255, 90)), ("貸切", (255, 190, 40))]


def supersign():
    """One row per state, drawn as a 48 x 16 dot matrix."""
    dw, dh, s = 72, 24, 7
    im = Image.new("RGB", (dw * s, dh * s * len(SIGNS)), (4, 4, 5))
    for k, (t, col) in enumerate(SIGNS):
        g = Image.new("L", (dw * 8, dh * 8), 0)
        d = ImageDraw.Draw(g)
        text(d, (dw * 4, dh * 4 - 4), t, font(180), 255, spacing=48)
        g = np.asarray(g.resize((dw, dh), Image.BOX)) / 255
        d = ImageDraw.Draw(im)
        for y in range(dh):
            for x in range(dw):
                v = 1.0 if g[y, x] > 0.42 else 0.05
                c = tuple(int(q * v) for q in col)
                d.ellipse((x * s + 1, (k * dh + y) * s + 1, x * s + s - 2, (k * dh + y) * s + s - 2), fill=c)
    save(im, "supersign.png")


def andon():
    """Roof lamps of the (fictional) companies, one row each; front face art."""
    rows = [("東都", "TOTO TAXI", (20, 40, 130)), ("さくら", "SAKURA", (200, 40, 90)), ("緑丸", "MIDORIMARU", (10, 110, 60)),
            ("個人", "KOJIN TAXI", (20, 20, 20)), ("湾岸", "WANGAN", (0, 90, 160)), ("京葉", "KEIYO", (170, 60, 10))]
    W, H = 512, 192
    im = Image.new("RGB", (W, H * len(rows)), (255, 246, 220))
    d = ImageDraw.Draw(im)
    for k, (a, b, c) in enumerate(rows):
        y = k * H
        text(d, (W / 2, y + 78), a, font(104 if len(a) < 3 else 84), c, spacing=18)
        text(d, (W / 2, y + 158), b, font(34), c, spacing=5)
    save(im, "andon.png")


# --------------------------------------------------------------- road lettering
def road_text():
    """8 x 4 atlas: 0 止まれ, 1..7 speeds 20..80 (orange), 8.. arrow masks 1..7, worn paint."""
    C = 256
    im = Image.new("L", (C * 8, C * 4), 0)
    col = np.zeros((C * 4, C * 8, 3), np.uint8) + 235
    d = ImageDraw.Draw(im)
    g = Image.new("L", (C, C), 0)
    dg = ImageDraw.Draw(g)
    for i, ch in enumerate("止まれ"):
        text(dg, (C / 2, 44 + i * 84), ch, font(88), 255)
    im.paste(g, (0, 0))
    for k, v in enumerate((20, 30, 40, 50, 60, 70, 80)):
        text(d, ((k + 1) * C + C / 2, C / 2), str(v), font(196), 255)
        col[0:C, (k + 1) * C:(k + 2) * C] = (238, 160, 40)
    for m in range(1, 8):
        x0, y0 = m * C, C
        cx = x0 + C / 2
        w = 20
        d.rectangle((cx - w / 2, y0 + (70 if m & 2 else 120), cx + w / 2, y0 + 248), fill=255)
        if m & 2:
            d.polygon([(cx, y0 + 6), (cx - 34, y0 + 84), (cx + 34, y0 + 84)], fill=255)
        for bit, s in ((1, -1), (4, 1)):
            if m & bit:
                yy = y0 + 132
                d.rectangle((min(cx, cx + s * 62), yy - w / 2, max(cx, cx + s * 62), yy + w / 2), fill=255)
                d.polygon([(cx + s * 116, yy), (cx + s * 56, yy - 38), (cx + s * 56, yy + 38)], fill=255)
    a = np.asarray(im).astype(float) / 255
    wear = np.clip((np.tile(fbm(256, 5, 8, 5), (4, 8)) - 0.22) * 6, 0, 1)
    a *= 0.35 + 0.65 * wear
    save(Image.fromarray(np.dstack((col, (a * 255).astype(np.uint8))), "RGBA"), "road_text.png")


# ------------------------------------------------------------------ road signs
def signs():
    """8 x 2 atlas on transparent: stop, limits 20..80, no parking, one way, crossing..."""
    C = 256
    im = Image.new("RGBA", (C * 8, C * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    red, blue = (200, 20, 32, 255), (12, 62, 160, 255)
    d.polygon([(6, 20), (C - 6, 20), (C / 2, C - 14)], fill=(245, 245, 245, 255))
    d.polygon([(16, 26), (C - 16, 26), (C / 2, C - 28)], fill=red)
    text(d, (C / 2, 82), "止まれ", font(56), (255, 255, 255, 255), spacing=2)
    text(d, (C / 2, 128), "STOP", font(28), (255, 255, 255, 255))
    for k, v in enumerate((20, 30, 40, 50, 60, 70, 80)):
        x = (k + 1) * C
        d.ellipse((x + 8, 8, x + C - 8, C - 8), fill=(250, 250, 250, 255))
        d.ellipse((x + 12, 12, x + C - 12, C - 12), fill=red)
        d.ellipse((x + 40, 40, x + C - 40, C - 40), fill=(250, 250, 250, 255))
        text(d, (x + C / 2, C / 2 - 4), str(v), font(118), blue)
    x, y = 0, C      # bus stop disc
    d.ellipse((x + 8, y + 8, x + C - 8, y + C - 8), fill=(20, 130, 80, 255))
    text(d, (x + C / 2, y + C / 2 - 20), "バス", font(72), (255, 255, 255, 255))
    text(d, (x + C / 2, y + C / 2 + 50), "BUS STOP", font(30), (255, 255, 255, 255))
    x = C            # taxi stand
    d.rounded_rectangle((x + 8, y + 8, x + C - 8, y + C - 8), 22, fill=(20, 70, 170, 255))
    text(d, (x + C / 2, y + 70), "タクシー", font(50), (255, 255, 255, 255))
    text(d, (x + C / 2, y + 134), "のりば", font(56), (255, 255, 255, 255))
    text(d, (x + C / 2, y + 200), "TAXI", font(54), (255, 220, 60, 255))
    x = 2 * C        # no parking
    d.ellipse((x + 8, y + 8, x + C - 8, y + C - 8), fill=red)
    d.ellipse((x + 38, y + 38, x + C - 38, y + C - 38), fill=blue)
    d.line((x + 60, y + 60, x + C - 60, y + C - 60), fill=red, width=26)
    x = 3 * C        # crossing
    d.polygon([(x + C / 2, y + 6), (x + C - 8, y + 96), (x + C - 40, y + C - 8), (x + 40, y + C - 8), (x + 8, y + 96)], fill=blue)
    d.polygon([(x + C / 2, y + 70), (x + 50, y + C - 34), (x + C - 50, y + C - 34)], fill=(250, 250, 250, 255))
    save(im, "signs.png")


# ---------------------------------------------------------------- vending machine
def vending():
    """Front art of four machines side by side."""
    W, H = 256, 512
    im = Image.new("RGB", (W * 4, H))
    for k, body in enumerate(((196, 24, 30), (24, 74, 170), (236, 238, 240), (20, 120, 110))):
        x0 = k * W
        d = ImageDraw.Draw(im)
        d.rectangle((x0, 0, x0 + W, H), fill=body)
        d.rounded_rectangle((x0 + 14, 26, x0 + W - 14, 292), 6, fill=(236, 244, 250))
        for r in range(3):
            y = 44 + r * 82
            for c in range(9):
                x = x0 + 24 + c * 24
                col = tuple(int(v) for v in rng.integers(30, 235, 3))
                d.rounded_rectangle((x, y, x + 17, y + 48), 4, fill=col)
                d.rectangle((x + 3, y + 16, x + 14, y + 30), fill=(245, 245, 245))
                d.rectangle((x, y + 54, x + 17, y + 62), fill=(220, 40, 40) if rng.random() < 0.35 else (40, 80, 210))
        d.rectangle((x0 + 164, 316, x0 + 238, 400), fill=(60, 62, 66))
        d.rectangle((x0 + 176, 330, x0 + 226, 350), fill=(20, 240, 120))
        d.rectangle((x0 + 24, 420, x0 + 150, 480), fill=(24, 24, 26))
        text(d, (x0 + 84, 356), "あったか〜い", font(20), (250, 250, 250) if k != 2 else (200, 30, 30))
    save(im, "vending.png")


# ----------------------------------------------------------------- materials
def asphalt():
    n = 1024
    agg = rng.random((n, n))
    agg = ndimage.gaussian_filter(agg, 0.9, mode="wrap")
    agg = (agg - agg.min()) / (agg.max() - agg.min())
    stones = np.clip((agg - 0.5) * 3 + 0.5, 0, 1)
    big = fbm(n, 5, 3, 21)
    h = stones * 0.7 + fbm(n, 4, 32, 22) * 0.3
    col = 0.40 + 0.22 * (stones - 0.5) + 0.20 * (big - 0.5)
    save(Image.fromarray((np.clip(np.dstack((col, h, big)), 0, 1) * 255).astype(np.uint8)), "asphalt.png")
    save(Image.fromarray((normal(h, 2.2) * 255).astype(np.uint8)), "asphalt_n.png")
    # cracks and patch seams, used at a larger scale
    cr = np.abs(fbm(n, 6, 4, 31, 0.6) - 0.5)
    cr = np.clip(1 - cr * 46, 0, 1) * (fbm(n, 3, 3, 33) > 0.60)
    st = fbm(n, 6, 5, 35)
    save(Image.fromarray((np.dstack((cr, st, fbm(n, 5, 2, 36))) * 255).astype(np.uint8)), "road_wear.png")


def pavers():
    """Interlocking 200 x 100 mm sidewalk blocks; 1.6 m tile."""
    n = 1024
    bw, bh = 128, 64
    h, tone = np.ones((n, n)), np.zeros((n, n))
    for r in range(n // bh):
        off = (r % 2) * bw // 2
        for c in range(n // bw + 1):
            x0 = c * bw + off
            xs = np.arange(x0, x0 + bw) % n
            tone[np.ix_(range(r * bh, (r + 1) * bh), xs)] = rng.random()
            h[r * bh:(r + 1) * bh, x0 % n] = 0
            h[r * bh:(r + 1) * bh, (x0 + 1) % n] = 0
        h[r * bh:r * bh + 2] = 0
    h = ndimage.gaussian_filter(h, 1.4, mode="wrap")
    g = fbm(n, 5, 64, 41)
    save(Image.fromarray((np.clip(np.dstack((tone, h, g)), 0, 1) * 255).astype(np.uint8)), "pavers.png")
    save(Image.fromarray((normal(h * 1.0 + g * 0.12, 3.0) * 255).astype(np.uint8)), "pavers_n.png")


def ground():
    n = 512
    save(Image.fromarray((np.dstack((fbm(n, 6, 8, 51), fbm(n, 6, 32, 52), fbm(n, 5, 3, 53))) * 255).astype(np.uint8)), "noise.png")
    # grass blades seen from above
    im = Image.new("L", (n, n), 60)
    d = ImageDraw.Draw(im)
    for _ in range(16000):
        x, y = rng.random(2) * n
        a, l = rng.random() * 6.28, 5 + rng.random() * 11
        dx, dy = np.cos(a) * l, np.sin(a) * l
        v = int(70 + rng.random() * 170)
        for ox in (-n, 0, n):
            for oy in (-n, 0, n):
                if -20 < x + ox < n + 20 and -20 < y + oy < n + 20:
                    d.line((x + ox, y + oy, x + ox + dx, y + oy + dy), fill=v)
    g = np.asarray(im) / 255
    save(Image.fromarray((np.dstack((g, g, fbm(n, 4, 6, 55))) * 255).astype(np.uint8)), "grass.png")
    save(Image.fromarray((normal(g, 2.0) * 255).astype(np.uint8)), "grass_n.png")


def leaves():
    """Alpha-tested foliage clumps: left half broad leaves, right half ginkgo fans."""
    n = 512
    im = Image.new("RGBA", (n * 2, n), (0, 0, 0, 0))
    for half in range(2):
        d = ImageDraw.Draw(im)
        for k in range(330):
            a, r = rng.random() * 6.283, np.sqrt(rng.random()) * n * 0.44
            x, y = n / 2 + np.cos(a) * r + half * n, n / 2 + np.sin(a) * r
            v = 0.45 + 0.55 * rng.random()
            col = (int(255 * v), int(255 * v), int(120 + 135 * rng.random()), 255)
            t = rng.random() * 6.283
            s = 11 + rng.random() * 12
            u = np.array([np.cos(t), np.sin(t)])
            w = np.array([-u[1], u[0]])
            if half == 0:
                pts = [(-1.3, 0), (-0.6, 0.45), (0.3, 0.5), (1.4, 0), (0.3, -0.5), (-0.6, -0.45)]
            else:
                pts = [(-1.1, 0), (0.2, 0.95), (0.75, 0.62), (0.95, 0.12), (0.7, 0), (0.95, -0.12), (0.75, -0.62), (0.2, -0.95)]
            d.polygon([tuple(np.array([x, y]) + (u * p + w * q) * s) for p, q in pts], fill=col)
    a = np.asarray(im).copy()
    for half in range(2):      # bleed colour into the transparent texels
        s = a[:, half * n:(half + 1) * n]
        i = ndimage.distance_transform_edt(s[..., 3] == 0, return_distances=False, return_indices=True)
        s[..., :3] = s[i[0], i[1], :3]
    save(Image.fromarray(a), "leaves.png")
    # bark
    b = fbm(256, 5, 4, 61)
    b = np.clip(0.35 + 0.65 * np.abs(np.sin(np.linspace(0, 40 * np.pi, 256)[None, :] + b * 14)) * fbm(256, 4, 16, 62), 0, 1)
    save(Image.fromarray((np.dstack((b, b, b)) * 255).astype(np.uint8)), "bark.png")


for f in (plates, supersign, andon, road_text, signs, vending, asphalt, pavers, ground, leaves):
    f()
print(sorted(os.listdir(A.out)))
