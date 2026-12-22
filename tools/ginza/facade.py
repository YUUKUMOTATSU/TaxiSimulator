"""Building parts: glazing with rooms behind it, stone, tile, curtain walls, louvres, shop fronts, signs, roofs."""
import os
import zlib

import numpy as np

from kit import Frame, Mesh, put_text, sweep

FONTS = os.environ.get("GINZA_FONTS", os.path.join(os.path.dirname(__file__), "fonts"))
SERIF, SANS, HEAVY = (os.path.join(FONTS, n) for n in ("serif.ttf", "sans.ttf", "heavy.ttf"))
LATIN, LATIN_SANS = (os.path.join(FONTS, n) for n in ("latin.ttf", "latin_sans.ttf"))


def rng_of(*k):
    return np.random.default_rng(zlib.crc32(repr(k).encode()))


class Part:
    """A solid mesh and its glass; boxes are collected and written in one go."""

    def __init__(self, name):
        self.m, self.g, self.q = Mesh(name), Mesh(name + "_glass"), {}
        self.name = name

    def b(self, f, s0, s1, d0, d1, z0, z1, mat, r=0.008):
        k = (id(f), mat, r)
        self.q.setdefault(k, (f, [], []))
        self.q[k][1].append((min(s0, s1), min(d0, d1), min(z0, z1)))
        self.q[k][2].append((max(s0, s1), max(d0, d1), max(z0, z1)))

    def bb(self, f, lo, hi, mat, r=0.008):
        self.m.boxes(f, lo, hi, mat, r)

    def done(self):
        for (_, mat, r), (f, lo, hi) in self.q.items():
            self.m.boxes(f, lo, hi, mat, r)
        self.q = {}
        return self

    def pane(self, f, s0, s1, z0, z1, d, mat="glass", tilt=None):
        q = np.array([[s0, d, z0], [s1, d, z0], [s1, d, z1], [s0, d, z1]], float)
        if tilt is not None:                      # panes are never perfectly flat to each other
            q[:, 1] += tilt[0] * (q[:, 0] - (s0 + s1) / 2) + tilt[1] * (q[:, 2] - (z0 + z1) / 2)
        self.g.quads(f.p(q)[None] if np.dot(np.cross(f.t, f.up), f.n) > 0 else f.p(q[::-1])[None], mat)

    def inside(self, f, q, n, mat):
        """Quad in local coordinates turned to face n (local)."""
        w, nn = f.p(np.array(q, float)), f.v(np.array(n, float))
        if np.cross(w[1] - w[0], w[2] - w[0]) @ nn < 0:
            w = w[::-1]
        self.m.quads(w[None], mat)


# ---------------------------------------------------------------------- rooms
CLOTH = ["cloth_a", "cloth_b", "cloth_c", "cloth_d", "cloth_e", "cloth_f"]


def room(P, f, s0, s1, z0, z1, rng, kind="office", depth=5.0, d=-0.28, lit=None, sides=True):
    """Something real behind the glass: slab, ceiling lights, partition and furniture."""
    lit = rng.random() < 0.72 if lit is None else lit
    e = d - depth
    fl = {"office": "carpet", "shop": "room_stone", "food": "room_floor", "salon": "room_white"}[kind]
    wl = rng.choice({"office": ["room_white", "room_white", "stucco"], "shop": ["room_white", "room_warm", "room_dark"],
                     "food": ["room_warm", "room_dark", "wood"], "salon": ["room_white", "room_warm"]}[kind])
    lamp = {"office": "lit_cool" if rng.random() < .5 else "lit_ceiling", "shop": "lit_ceiling", "food": "lit_warm", "salon": "lit_ceiling"}[kind]
    P.inside(f, [[s0, d, z0], [s1, d, z0], [s1, e, z0], [s0, e, z0]], [0, 0, 1], fl)
    P.inside(f, [[s0, d, z1], [s1, d, z1], [s1, e, z1], [s0, e, z1]], [0, 0, -1], "room_white" if kind != "food" else "room_dark")
    P.inside(f, [[s0, e, z0], [s1, e, z0], [s1, e, z1], [s0, e, z1]], [0, 1, 0], wl)
    if sides:
        P.inside(f, [[s0, d, z0], [s0, e, z0], [s0, e, z1], [s0, d, z1]], [1, 0, 0], wl)
        P.inside(f, [[s1, d, z0], [s1, e, z0], [s1, e, z1], [s1, d, z1]], [-1, 0, 0], wl)
    L, H = s1 - s0, z1 - z0
    em = lamp if lit else "room_white"
    if kind == "office":
        for k in range(int(depth / 1.8)):
            y = d - 0.9 - k * 1.8
            for x in np.arange(s0 + 0.7, s1 - 1.3, 2.4):
                P.b(f, x, x + 1.25, y - .15, y + .15, z1 - .05, z1 - .005, em, 0)
        for x in np.arange(s0 + 0.6, s1 - 1.6, 1.9):
            if rng.random() < .7:
                y = d - 1.0 - rng.random() * .8
                P.b(f, x, x + 1.4, y - .7, y, z0 + .7, z0 + .73, "room_white", 0)
                P.b(f, x + .05, x + .1, y - .65, y - .05, z0, z0 + .7, "alu_dark", 0)
                P.b(f, x + 1.3, x + 1.35, y - .65, y - .05, z0, z0 + .7, "alu_dark", 0)
                P.b(f, x + .45, x + .95, y - .42, y - .39, z0 + .85, z0 + 1.17, "black", 0)
                P.b(f, x + .5, x + .95, y - 1.25, y - .8, z0 + .42, z0 + .5, "cloth_f", 0)
                P.b(f, x + .5, x + .95, y - 1.3, y - 1.22, z0 + .5, z0 + 1.0, "cloth_f", 0)
        for x in np.arange(s0 + .4, s1 - 1.0, 1.0):
            if rng.random() < .5:
                P.b(f, x, x + .9, e + .02, e + .42, z0, z0 + rng.choice([1.1, 1.8, 2.1]), "paint_grey" if rng.random() < .5 else "room_white", 0)
    else:
        n = max(int(L / 1.5), 1)
        for i in range(n):
            for k in range(3):
                x, y = s0 + (i + .5) * L / n, d - .7 - k * 1.4
                P.b(f, x - .06, x + .06, y - .06, y + .06, z1 - .02, z1 - .001, em if kind != "shop" or not lit else "lit_shop", 0)
        P.b(f, s0 + .2, s1 - .2, e + .05, e + .12, z1 - .35, z1 - .28, em, 0)
        for x in np.arange(s0 + .5, s1 - 1.4, 1.7):
            y = d - 1.1 - rng.random() * 1.6
            if kind == "food":
                P.b(f, x, x + .8, y - .8, y, z0 + .7, z0 + .74, "wood", 0)
                P.b(f, x + .35, x + .45, y - .45, y - .35, z0, z0 + .7, "black", 0)
                for o in (-.55, .95):
                    P.b(f, x + o, x + o + .42, y - .62, y - .2, z0 + .4, z0 + .47, "cloth_b" if rng.random() < .3 else "cloth_f", 0)
                    P.b(f, x + o + (0 if o < 0 else .37), x + o + (.05 if o < 0 else .42), y - .62, y - .2, z0 + .47, z0 + .95, "wood", 0)
                P.b(f, x + .28, x + .52, y - .52, y - .28, z1 - 1.0, z1 - .8, "lit_warm" if lit else "room_white", 0)
                P.b(f, x + .395, x + .405, y - .405, y - .395, z1 - .8, z1, "black", 0)
            else:
                h = rng.choice([.9, 1.1, 1.5])
                P.b(f, x, x + 1.2, y - .5, y, z0, z0 + .08, "room_dark", 0)
                P.b(f, x + .02, x + 1.18, y - .48, y - .02, z0 + .08, z0 + h, "room_white" if rng.random() < .6 else "wood", 0)
                for j in range(4):
                    if rng.random() < .8:
                        w, t = rng.uniform(.12, .24), rng.uniform(.1, .3)
                        P.b(f, x + .08 + j * .28, x + .08 + j * .28 + w, y - .36, y - .14, z0 + h, z0 + h + t, rng.choice(CLOTH), 0)
        for x in np.arange(s0 + .3, s1 - .9, 1.0) if z0 < 7 or rng.random() < .25 else []:   # wall shelving
            for z in np.arange(z0 + .5, min(z0 + 2.3, z1 - .4), .45):
                P.b(f, x, x + .92, e + .01, e + .32, z, z + .025, "wood" if wl != "wood" else "room_white", 0)
                if rng.random() < .75:
                    for j in range(3):
                        P.b(f, x + .06 + j * .29, x + .06 + j * .29 + rng.uniform(.1, .24), e + .06, e + .27, z + .025, z + rng.uniform(.12, .36), rng.choice(CLOTH + ["room_white", "gold"]), 0)


def shade(P, f, s0, s1, z0, z1, d, rng):
    """Blinds and curtains, no two windows alike."""
    r = rng.random()
    if r < .34:
        P.b(f, s0, s1, d - .02, d, z1 - (z1 - z0) * rng.choice([.15, .3, .45, 1.0, 1.0]), z1, "blind", .002)
    elif r < .46:
        w = (s1 - s0) * rng.uniform(.12, .3)
        for a, b in ((s0, s0 + w), (s1 - w, s1)):
            x = np.arange(a, b, .07)
            P.bb(f, np.c_[x, d - .06 + .03 * (np.arange(len(x)) % 2), np.full(len(x), z0)],
                 np.c_[x + .075, d - .03 + .03 * (np.arange(len(x)) % 2), np.full(len(x), z1)], "curtain", 0)


# -------------------------------------------------------------------- glazing
def glazing(P, f, s0, s1, z0, z1, d=-.12, cols=1, rows=(), frame="alu_dark", w=.05, t=.09, glass="glass", rng=None, outer=True):
    """Framed window; rows are transom heights as fractions."""
    if outer:
        for a, b, c, e in ((s0, s1, z0, z0 + w), (s0, s1, z1 - w, z1), (s0, s0 + w, z0 + w, z1 - w), (s1 - w, s1, z0 + w, z1 - w)):
            P.b(f, a, b, d - t / 2, d + t / 2, c, e, frame, .004)
    xs = np.linspace(s0, s1, cols + 1)
    zs = [z0] + [z0 + (z1 - z0) * r for r in rows] + [z1]
    for x in xs[1:-1]:
        P.b(f, x - w / 2, x + w / 2, d - t / 2, d + t / 2, z0, z1, frame, .004)
    for z in zs[1:-1]:
        P.b(f, s0, s1, d - t / 2 + .005, d + t / 2 - .005, z - w / 2, z + w / 2, frame, .004)
    for i in range(cols):
        for j in range(len(zs) - 1):
            k = None if rng is None else rng.normal(0, .0022, 2)
            P.pane(f, xs[i], xs[i + 1], zs[j], zs[j + 1], d, glass, k)


def floors(z0, z1, n):
    return [(z0 + (z1 - z0) * i / n, z0 + (z1 - z0) * (i + 1) / n) for i in range(n)]


def panels(P, f, s0, s1, z0, z1, holes, pw, ph, mat, gap=.012, th=.05, d=0.0, r=.004, stagger=False, back="concrete_dark", jitter=0.0, rng=None):
    """Cladding cut into real panels with open joints around the openings."""
    def cuts(a, b, step, marks):
        ms = sorted({a, b} | {x for x in marks if a < x < b})
        o = []
        for u, v in zip(ms[:-1], ms[1:]):
            o += list(np.linspace(u, v, max(int(round((v - u) / step)), 1) + 1)[:-1])
        return np.array(o + [b])
    X = cuts(s0, s1, pw, [x for h in holes for x in h[:2]])
    Y = cuts(z0, z1, ph, [x for h in holes for x in h[2:4]])
    a, c = np.meshgrid(np.arange(len(X) - 1), np.arange(len(Y) - 1), indexing="ij")
    a, c = a.ravel(), c.ravel()
    mx, mz = (X[a] + X[a + 1]) / 2, (Y[c] + Y[c + 1]) / 2
    k = np.ones(len(a), bool)
    for h in holes:
        k &= ~((mx > h[0]) & (mx < h[1]) & (mz > h[2]) & (mz < h[3]))
    a, c = a[k], c[k]
    j = 0 if rng is None else rng.normal(0, jitter, len(a))
    P.bb(f, np.c_[X[a] + gap / 2, np.full(len(a), d - th), Y[c] + gap / 2], np.c_[X[a + 1] - gap / 2, d + j * np.ones(len(a)), Y[c + 1] - gap / 2], mat, r)
    P.m.wall(f, s1, z1, holes, back, depth=.2, d=d - th * .6, z0=z0, s0=s0, reveal=mat)


def punched(P, f, s0, s1, z0, z1, n, rng, mat="granite_light", bay=3.0, ww=.62, wh=.6, sill=.24, pw=.9, ph=.6, frame="alu_dark",
            cols=2, rows=(), kind="office", depth=.32, glass="glass", clad="panels", sills=True, detail=True, d=0.0):
    """Solid wall with windows."""
    L = s1 - s0
    nb = max(int(round(L / bay)), 1)
    bw = L / nb
    H = []
    for a, b in floors(z0, z1, n):
        h = b - a
        for i in range(nb):
            c = s0 + (i + .5) * bw
            H.append((c - bw * ww / 2, c + bw * ww / 2, a + h * sill, a + h * (sill + wh)))
    if clad == "panels":
        panels(P, f, s0, s1, z0, z1, H, pw, ph, mat, d=d)
    else:
        P.m.wall(f, s1, z1, H, mat, depth=depth, d=d, z0=z0, s0=s0)
    for h in H:
        P.b(f, h[0], h[1], d - depth - .04, d - depth + .04, h[2], h[3], frame, .004) if not detail else \
            glazing(P, f, *h, d=d - depth + .05, cols=cols, rows=rows, frame=frame, rng=rng, glass=glass)
        if sills:
            P.b(f, h[0] - .04, h[1] + .04, d - depth, d + .05, h[2] - .06, h[2], "alu" if clad != "panels" else mat, .006)
        if detail:
            shade(P, f, h[0] + .05, h[1] - .05, h[2] + .05, h[3] - .05, d - depth - .06, rng)
    for a, b in floors(z0, z1, n):
        room(P, f, s0 + .2, s1 - .2, a + .1, b - .45, rng, kind, d=d - depth - .1)
    return H


def curtain(P, f, s0, s1, z0, z1, n, rng, bay=1.5, frame="alu_dark", glass="glass_grey", spandrel="panel_grey", sp=.24, fin=0.0, fin_mat=None,
            louvre=0, louvre_d=.35, louvre_mat="alu", kind="office", rows=(), slab=0.0, slab_mat="panel_white", d=0.0, depth=5.0):
    """Curtain wall: spandrel band, transparent band, mullions, optional fins, louvres and slab edges."""
    L = s1 - s0
    nb = max(int(round(L / bay)), 1)
    x = np.linspace(s0, s1, nb + 1)
    for a, b in floors(z0, z1, n):
        h = b - a
        z = a + h * sp
        P.b(f, s0, s1, d - .14, d - .05, a, z, spandrel, .004)
        P.pane(f, s0, s1, a, z, d - .02, glass)
        for i in range(nb):
            P.pane(f, x[i], x[i + 1], z, b, d - .02, glass, rng.normal(0, .0018, 2))
            if rng.random() < .55:
                shade(P, f, x[i] + .04, x[i + 1] - .04, z + .02, b - .02, d - .2, rng)
        for zz in (z, *(z + (b - z) * r for r in rows)):
            P.b(f, s0, s1, d - .1, d + .015, zz - .03, zz + .03, frame, .004)
        if slab:
            P.b(f, s0 - .0, s1 + .0, d - .2, d + slab, b - .16, b + .1, slab_mat, .012)
        for k in range(louvre):
            zz = a + h * (k + .5) / louvre
            P.b(f, s0, s1, d + .06, d + .06 + louvre_d, zz - .02, zz + .02, louvre_mat, .006)
        room(P, f, s0 + .1, s1 - .1, a + .12, b - .3, rng, kind, d=d - .3, depth=depth)
    for q in x:
        P.b(f, q - .03, q + .03, d - .12, d + .03, z0, z1, frame, .005)
        if fin:
            P.b(f, q - .02, q + .02, d + .03, d + fin, z0, z1, fin_mat or frame, .006)
    P.b(f, s0, s1, d - .15, d + .05, z1 - .12, z1 + .02, frame, .006)


# ----------------------------------------------------------------------- signs
def letters(P, f, s, z, txt, size, mat, d=.06, font=SANS, depth=.05, vertical=False, gap=1.08):
    return put_text(P.m, f.at(s, d, z), txt, font, size, mat, depth=depth, vertical=vertical, gap=gap)


def blade(P, f, s, z0, items, w=.95, h=1.15, t=.26, out=.25, frame="alu"):
    """Projecting tenant sign, one lit box per storey, readable from both directions."""
    n = len(items)
    P.b(f, s - t / 2 - .02, s + t / 2 + .02, out - .04, out, z0 - .06, z0 + n * h + .06, frame, .006)
    P.b(f, s - t / 2 - .02, s + t / 2 + .02, out + w, out + w + .04, z0 - .06, z0 + n * h + .06, frame, .006)
    P.b(f, s - t / 2 - .02, s + t / 2 + .02, out - .04, out + w + .04, z0 + n * h, z0 + n * h + .06, frame, .006)
    P.b(f, s - t / 2 - .02, s + t / 2 + .02, out - .04, out + w + .04, z0 - .06, z0, frame, .006)
    for z in np.arange(z0 + .5, z0 + n * h, 2.4):
        P.b(f, s - .04, s + .04, -.05, out, z - .04, z + .04, "galv", .006)
    for i, (txt, bg, fg, font) in enumerate(items):
        z = z0 + (n - 1 - i) * h
        P.b(f, s - t / 2, s + t / 2, out, out + w, z + .01, z + h - .01, bg, .004)
        P.b(f, s - t / 2 - .01, s + t / 2 + .01, out, out + w, z - .012, z + .012, frame, .003)
        jp = any(ord(c) > 0x2fff for c in txt)
        for sd in (-1, 1):
            q = Frame(f.p([s + sd * (t / 2 + .002), out + w / 2, z + h / 2]), np.cross(f.up, f.t * sd))
            lines = wrap(txt, 4 if jp else 9)
            sz = min((w * .86) / max(sum(1 if ord(c) > 0x2fff else .58 for c in l) for l in lines), h * .8 / len(lines) / 1.1)
            for k, l in enumerate(lines):
                put_text(P.m, q.at(0, 0, ((len(lines) - 1) / 2 - k) * sz * 1.12), l, font, sz, fg, depth=.006)


def tower_sign(P, f, s, z0, txt, bg, fg, font=SERIF, size=1.0, t=.32, w=None, out=.3, frame="alu"):
    """Tall projecting sign with vertical lettering."""
    w = w or size * 1.25
    h = len(txt) * size * 1.12 + size * .5
    P.b(f, s - t / 2, s + t / 2, out, out + w, z0, z0 + h, bg, .01)
    for a, b in ((z0 - .06, z0), (z0 + h, z0 + h + .06)):
        P.b(f, s - t / 2 - .03, s + t / 2 + .03, out - .03, out + w + .03, a, b, frame, .006)
    for a in (out - .04, out + w):
        P.b(f, s - t / 2 - .03, s + t / 2 + .03, a, a + .04, z0, z0 + h, frame, .006)
    for z in np.arange(z0 + .6, z0 + h, 2.6):
        P.b(f, s - .05, s + .05, -.05, out, z - .05, z + .05, "galv", .006)
    for sd in (-1, 1):
        q = Frame(f.p([s + sd * t / 2, out + w / 2, z0 + h / 2]), np.cross(f.up, f.t * sd))
        put_text(P.m, q.at(0, .002, 0), txt, font, size, fg, depth=.04, vertical=True, gap=1.12)


def wrap(t, n):
    t = t.strip()
    if " " in t and len(t) > n:
        o, l = [], ""
        for w in t.split():
            if l and len(l) + len(w) + 1 > n + 3:
                o.append(l)
                l = w
            else:
                l = (l + " " + w).strip()
        return (o + [l])[:3]
    return [t[i:i + n] for i in range(0, min(len(t), n * 3), n)] or [""]


# ------------------------------------------------------------------ shop front
def loft(m, rings, mat, cap=True):
    r = np.asarray(rings, float)
    k, n = r.shape[:2]
    du = np.roll(r, -1, 1) - np.roll(r, 1, 1)
    dv = np.gradient(r, axis=0)
    nn = np.cross(du, dv)
    nn /= np.maximum(np.linalg.norm(nn, axis=2), 1e-9)[..., None]
    c = r.mean(1, keepdims=True)
    if ((r - c) * nn).sum() < 0:
        nn = -nn
    i, j = np.meshgrid(np.arange(k - 1), np.arange(n), indexing="ij")
    a, b = (i * n + j).ravel(), (i * n + (j + 1) % n).ravel()
    t = np.vstack((np.c_[a, b, b + n], np.c_[a, b + n, a + n]))
    v, nv = r.reshape(-1, 3), nn.reshape(-1, 3)
    if (np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]) * nv[t[:, 0]]).sum() < 0:
        t = t[:, ::-1]
    m.add(v, nv, t, mat)
    if cap:
        for e, s in ((0, -1), (k - 1, 1)):
            up = (r[-1].mean(0) - r[0].mean(0)) * s
            up = up / max(np.linalg.norm(up), 1e-9)
            w = np.vstack((r[e].mean(0), r[e]))
            q = np.arange(n)
            t = np.c_[np.zeros(n, int), 1 + q, 1 + (q + 1) % n]
            if np.cross(w[t[0, 1]] - w[0], w[t[0, 2]] - w[0]) @ up < 0:
                t = t[:, ::-1]
            m.add(w, np.tile(up, (n + 1, 1)), t, mat)


def mannequin(P, f, s, d, z, rng, h=1.78):
    """Headless shop dummy with a coat or dress."""
    a = np.linspace(0, 2 * np.pi, 21)[:-1]
    k = h / 1.78

    def body(prof, mat, ox=0.0, oy=0.0):
        loft(P.m, [f.p(np.c_[s + ox + rx * k * np.cos(a), d + oy + cy + ry * k * np.sin(a), np.full(20, z + zz * k)]) for zz, rx, ry, cy in prof], mat)
    dress = rng.random() < .5
    c1, c2 = rng.choice(CLOTH, 2)
    body([(1.42, .05, .05, 0), (1.5, .048, .05, 0), (1.56, .05, .052, .01), (1.58, .03, .03, .01)], "mannequin")
    if dress:
        body([(.42, .27, .2, 0), (.6, .24, .18, 0), (.88, .175, .13, 0), (1.05, .13, .1, 0), (1.22, .16, .12, .015), (1.36, .185, .1, 0), (1.44, .12, .075, 0), (1.46, .06, .055, 0)], c1)
        for o in (-.07, .07):
            body([(.02, .04, .09, .03), (.08, .038, .045, 0), (.3, .055, .055, -.01), (.5, .06, .06, 0)], "mannequin", o)
    else:
        body([(.82, .2, .15, 0), (1.05, .17, .125, 0), (1.22, .19, .135, .01), (1.36, .215, .115, 0), (1.45, .13, .08, 0), (1.48, .07, .06, 0)], c1)
        for o in (-.085, .085):
            body([(.03, .05, .11, .03), (.09, .055, .07, 0), (.5, .07, .075, 0), (.86, .09, .095, 0)], c2, o)
    for o in (-1, 1):
        pts = f.p([[s + o * .2 * k, d, z + 1.38 * k], [s + o * .25 * k, d - .02, z + 1.12 * k], [s + o * .24 * k, d + .05, z + .86 * k]])
        P.m.tube(pts, [.05 * k, .042 * k, .03 * k], c1 if not dress else "mannequin", 12)
    P.m.cyl(f.at(s, d, z), .17, -.015, 0.0, "steel", 24)


def shopfront(P, f, s0, s1, h, rng, name="", font=SANS, size=.42, frame="alu_dark", pier="granite_dark", fascia="panel_grey", ink="sign_white", door=None,
              kind="fashion", fh=.95, pw=.45, sub="", depth=6.5, d=0.0, canopy=0.0, glow=False, bay=2.6):
    """Ground floor: piers, big panes, automatic door, lit fascia, stocked interior."""
    L = s1 - s0
    top = h - fh
    P.b(f, s0, s1, d - .35, d + .04, top, h, fascia, .01)
    P.b(f, s0, s1, d - .3, d + .07, top - .05, top, frame, .006)
    for a, b in ((s0, s0 + pw), (s1 - pw, s1)):
        n = max(int(round(top / 1.2)), 1)
        for z0, z1 in floors(0, top - .05, n):
            P.b(f, a + .004, b - .004, d - .5, d + .02, z0 + .004, z1 - .004, pier, .006)
    a, b = s0 + pw, s1 - pw
    n = max(int(round((b - a) / bay)), 1)
    x = np.linspace(a, b, n + 1)
    door = n // 2 if door is None else door
    set_ = d - .22
    for i in range(n):
        u, v = x[i], x[i + 1]
        if i == door:
            e = set_ - .9                                         # recessed entrance
            for q in (u, v):
                P.b(f, q - .04, q + .04, e, set_ + .05, 0, top - .05, frame, .006)
                P.g.quads(f.p([[[q, e, .1], [q, set_, .1], [q, set_, top - .06], [q, e, top - .06]]]), "glass_shop")
            c = (u + v) / 2
            for q0, q1 in ((max(u + .06, c - 1.1), c - .01), (c + .01, min(v - .06, c + 1.1))):
                glazing(P, f, q0, q1, .03, 2.45, d=e, frame="steel", w=.045, t=.04, glass="glass_shop")
                P.b(f, (q1 - .12) if q0 < c - .5 else (q0 + .09), (q1 - .09) if q0 < c - .5 else (q0 + .12), e + .04, e + .07, .85, 1.5, "steel", .01)
            P.b(f, u, v, e - .1, e + .1, 2.45, 2.62, frame, .006)
            if top - .1 > 2.8:
                glazing(P, f, u, v, 2.62, top - .05, d=e, frame=frame, w=.04, glass="glass_shop")
            P.inside(f, [[u, e, top - .06], [v, e, top - .06], [v, set_, top - .06], [u, set_, top - .06]], [0, 0, -1], "room_white")
            for q in np.arange(u + .4, v - .3, .9):
                P.b(f, q - .06, q + .06, e + .4, e + .52, top - .08, top - .062, "lit_shop", .002)
            P.inside(f, [[u, e, .02], [v, e, .02], [v, d + .02, .02], [u, d + .02, .02]], [0, 0, 1], "granite_light")
            P.b(f, u + .1, v - .1, e + .1, set_ + .4, .002, .016, "cloth_f", .004)
        else:
            glazing(P, f, u, v, .12, top - .05, d=set_, frame=frame, w=.045, glass="glass_shop", rng=rng)
            P.b(f, u, v, d - .3, d - .06, 0, .13, pier, .008)
            P.b(f, u + .06, v - .06, set_ - 1.5, set_ - .1, .02, .22, "room_white" if rng.random() < .6 else "wood", .01)     # display plinth
            back = rng.choice(["room_white", "room_warm", "sign_warm", "room_dark"])
            if rng.random() < .6:
                P.b(f, u + .2, v - .2, set_ - 1.55, set_ - 1.5, .22, 2.7, back, .01)
            c = (u + v) / 2
            if kind == "fashion":
                k = max(int((v - u) / 1.0), 1)
                for j in range(k):
                    mannequin(P, f, u + (j + .5) * (v - u) / k + rng.normal(0, .06), set_ - .75 + rng.normal(0, .12), .235, rng, rng.uniform(1.72, 1.84))
            else:
                for j in range(int((v - u) / .55)):
                    w, t = rng.uniform(.26, .42), rng.uniform(.5, 1.1)
                    q = u + .3 + j * .55
                    P.b(f, q - w / 2, q + w / 2, set_ - .9, set_ - .9 + w, .22, .22 + t, rng.choice(["room_white", "room_stone", "wood", "room_dark"]), .006)
                    if kind == "sweets":
                        for m_ in range(3):
                            P.b(f, q - .11 + m_ * .01, q + .11 - m_ * .01, set_ - .8, set_ - .62, .22 + t + m_ * .075, .22 + t + m_ * .075 + .07, rng.choice(["cloth_b", "cloth_d", "gold", "cloth_c"]), .008)
                    elif kind == "jewel":
                        P.b(f, q - .07, q + .07, set_ - .8, set_ - .66, .22 + t, .22 + t + .16, "room_dark", .02)
                        P.b(f, q - .025, q + .025, set_ - .66, set_ - .64, .22 + t + .06, .22 + t + .1, "gold", .01)
                    else:
                        P.b(f, q - .1, q + .1, set_ - .82, set_ - .66, .22 + t, .22 + t + rng.uniform(.14, .26), rng.choice(CLOTH), .025)
            for j in range(max(int((v - u) / .7), 1)):
                q = u + (j + .5) * .7
                P.b(f, q - .04, q + .04, set_ - .5, set_ - .42, top - .12, top - .075, "lit_shop", .004)
    room(P, f, s0 + .3, s1 - .3, .02, top - .06, rng, "food" if kind == "sweets" else "shop", depth=depth, d=set_ - 1.6 if n > 1 else set_ - .95, lit=True)
    for q0, q1 in ((s0 + .3, None), (s1 - .3, None)):             # side cheeks of the display zone
        P.inside(f, [[q0, set_ - .05, 0], [q0, set_ - 1.6, 0], [q0, set_ - 1.6, top], [q0, set_ - .05, top]], [1 if q0 < (s0 + s1) / 2 else -1, 0, 0], "room_white")
    P.inside(f, [[s0 + .3, set_ - .05, .015], [s1 - .3, set_ - .05, .015], [s1 - .3, set_ - 1.65, .015], [s0 + .3, set_ - 1.65, .015]], [0, 0, 1], "room_stone")
    P.inside(f, [[s0 + .3, set_ - .05, top - .055], [s1 - .3, set_ - .05, top - .055], [s1 - .3, set_ - 1.65, top - .055], [s0 + .3, set_ - 1.65, top - .055]], [0, 0, -1], "room_white")
    if name:
        letters(P, f, (s0 + s1) / 2, top + fh * (.5 if not sub else .6), name, size, ink, d=d + .1, font=font, depth=.045)
        if sub:
            letters(P, f, (s0 + s1) / 2, top + fh * .2, sub, size * .36, ink, d=d + .08, font=LATIN_SANS, depth=.02)
        if glow:
            P.b(f, s0 + .3, s1 - .3, d + .06, d + .1, top + .03, top + .06, "sign_warm", .003)
    if canopy:
        P.b(f, s0 + pw * .5, s1 - pw * .5, d, d + canopy, top - .02, top + .1, "steel", .012)
        for q in np.arange(s0 + pw + .5, s1 - pw, 1.4):
            P.b(f, q - .05, q + .05, d + canopy * .5 - .05, d + canopy * .5 + .05, top - .035, top - .02, "lit_shop", .002)


# ------------------------------------------------------------------------ roof
def roof(P, ring, z, rng, parapet=1.1, mat="concrete", kit=True, cop="alu"):
    import shapely
    r = np.asarray(ring, float)
    P.m.poly(r, z - .02, "concrete")
    path = np.vstack((r, r[:1]))
    sweep(P.m, r, [(0.0, z - .05), (0.0, z + parapet)], mat, closed=True, smooth=5)
    sweep(P.m, r, [(-.22, z + parapet), (-.22, z)], mat, closed=True, smooth=5)
    sweep(P.m, r, [(.03, z + parapet), (.03, z + parapet + .05), (-.25, z + parapet + .06), (-.25, z + parapet)], cop, closed=True, smooth=5)
    if not kit:
        return
    g = shapely.Polygon(r).buffer(-1.4)
    if g.is_empty:
        return
    e = np.diff(path, axis=0)
    t = e[np.argmax(np.hypot(*e.T))]
    F = Frame((0, 0, z), (t[0], t[1], 0))
    inv = np.array([F.t[:2], F.n[:2]])
    x0, y0, x1, y1 = g.bounds
    used = []

    def place(w, d, tries=40):
        for _ in range(tries):
            q = np.array([rng.uniform(x0, x1), rng.uniform(y0, y1)])
            s, n = inv @ q
            c = shapely.Polygon([F.p([s + a * w / 2, n + b * d / 2, 0])[:2] for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            if g.contains(c) and not any(c.intersects(u) for u in used):
                used.append(c.buffer(.4))
                return s, n
        return None
    q = place(4.6, 3.6) or place(3.0, 2.4)
    if q:                                                       # lift and stair house
        s, n = q
        h = rng.uniform(3.0, 4.6)
        P.b(F, s - 1.9, s + 1.9, n - 1.5, n + 1.5, 0, h, mat, .02)
        P.b(F, s - 2.0, s + 2.0, n - 1.6, n + 1.6, h, h + .12, cop, .02)
        P.b(F, s - .45, s + .45, n + 1.5, n + 1.55, .1, 2.1, "paint_grey", .01)
    for _ in range(int(g.area / 26) + 1):                       # outdoor units
        q = place(2.4, 1.0)
        if q:
            s, n = q
            P.b(F, s - 1.05, s + 1.05, n - .4, n + .4, .18, 1.75, "paint_cream", .02)
            P.b(F, s - 1.05, s + 1.05, n - .35, n + .35, 0, .18, "galv", .01)
            for o in (-.52, .52):
                P.m.cyl(F.at(s + o, n, 0), .36, 1.75, 1.86, "alu_dark", 20)
            zz = np.linspace(.4, 1.6, 16)
            P.bb(F, np.c_[np.full(16, s - 1.0), np.full(16, n + .4), zz], np.c_[np.full(16, s + 1.0), np.full(16, n + .425), zz + .03], "galv", .004)
    if rng.random() < .6:
        q = place(2.4, 2.4)
        if q:
            s, n = q
            for a in (-.8, .8):
                for b in (-.8, .8):
                    P.b(F, s + a - .06, s + a + .06, n + b - .06, n + b + .06, 0, 1.6, "galv", .01)
            P.b(F, s - 1.05, s + 1.05, n - 1.05, n + 1.05, 1.6, 3.6, "panel_cream", .03)
            for a in (-.35, .35):
                P.b(F, s + a - .02, s + a + .02, n - 1.07, n + 1.07, 1.62, 3.58, "panel_cream", .01)
