"""Buildings of Makuhari: towers, halls and the station one by one, everything else by type.

Same interface as tools/ginza/buildings.py: prepare, jobs, build. Ids are positions in site.json.
"""
import math
from types import SimpleNamespace

import numpy as np
import shapely
from shapely.geometry.polygon import orient

import buildings as gz
from buildings import clear, edge, names_in
from facade import HEAVY, LATIN_SANS, SANS, SERIF, Part, floors, glazing, letters, panels, punched, rng_of, room, shopfront, tower_sign
from kit import Frame

CLOSE = {166, 174, 175, 176, 177, 178, 182, 184, 187, 188, 189, 196}       # shops on the back streets, dressed like the main road
MAIN = shapely.LineString([(-345, 0), (925, 0)])
NEAR, MID = 125.0, 330.0
I = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))

# height in metres and storeys where the map has none (or only one of the two)
H = {2: (116, 28), 19: (24, 3), 20: (12, 2), 21: (34, 8), 26: (114, 26), 27: (95, 20), 28: (9, 2), 30: (12, 3), 31: (12, 3), 32: (8, 2), 34: (11, 3), 36: (8, 2), 46: (16, 3), 47: (12, 2), 52: (10, 2), 55: (24, 4), 59: (41, 11),
     61: (23, 6), 64: (6, 1), 65: (16, 4), 71: (9, 2), 76: (12, 3), 80: (12, 2), 84: (6, 1), 88: (8, 1), 107: (12, 3), 113: (8, 2), 118: (12, 3), 120: (24, 5), 124: (18, 4), 128: (12, 3), 130: (24, 6), 132: (42, 12), 137: (14, 4),
     143: (16, 4), 147: (12, 3), 164: (62, 18), 173: (40, 12), 175: (13, 3), 182: (38, 9), 183: (64, 17), 184: (13, 3), 187: (34, 8), 189: (30, 7), 192: (28, 6), 196: (13, 3), 202: (15, 2), 209: (28, 6), 220: (8, 2), 223: (32, 7), 224: (34, 8)}
# type and materials of the ordinary ones: ribbon | punch | glass | retail | park | flat | hall
KIND = {21: ("ribbon", "panel_white", "glass_grey"), 26: ("ribbon", "panel_sand", "glass_sky"), 30: ("glass", "panel_white", "glass_teal"), 28: ("retail", "panel_white", ""), 34: ("glass", "panel_white", "glass_sky"),
        40: ("park", "panel_cream", ""), 59: ("punch", "stone_brown", ""), 71: ("retail", "panel_cream", ""), 76: ("ribbon", "panel_cream", "glass_grey"), 123: ("retail", "panel_white", ""), 124: ("retail", "panel_cream", ""), 132: ("flat", "tile_white", ""),
        156: ("punch", "panel_cream", ""), 158: ("punch", "panel_sand", ""), 159: ("punch", "granite_beige", ""), 160: ("punch", "granite_beige", ""), 166: ("retail", "panel_cream", ""), 173: ("punch", "stone_brown", ""), 174: ("retail", "panel_white", ""),
        175: ("retail", "panel_sand", ""), 176: ("retail", "panel_silver", ""), 177: ("retail", "panel_white", ""), 178: ("park", "panel_white", ""), 182: ("ribbon", "tile_grey", "glass_grey"), 183: ("punch", "tile_white", ""),
        184: ("retail", "panel_cream", ""), 187: ("ribbon", "panel_cream", "glass_grey"), 188: ("retail", "panel_sand", ""), 189: ("retail", "panel_brown", ""), 190: ("retail", "panel_cream", ""), 191: ("retail", "panel_silver", ""),
        192: ("ribbon", "panel_white", "glass_ink"), 193: ("ribbon", "panel_grey", "glass_ink"), 195: ("retail", "panel_white", ""), 196: ("retail", "panel_cream", ""), 209: ("ribbon", "panel_white", "glass_ink"),
        211: ("ribbon", "panel_white", "glass_ink"), 214: ("ribbon", "panel_white", "glass_ink"), 218: ("ribbon", "panel_white", "glass_ink")}
NAME = {123: "AEON", 174: "MITSUI OUTLET PARK", 175: "MITSUI OUTLET PARK", 176: "MITSUI OUTLET PARK", 188: "スーク海浜幕張", 189: "aune MAKUHARI", 195: "ROOM DECO", 40: "P"}


def parts(g, least=.5):
    return [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]


def edges(ring):
    r = np.asarray(ring, float)
    for a, b in zip(r, np.roll(r, -1, 0)):
        f, L = edge(a, b)
        if L > .05:
            yield f, L


# ------------------------------------------------------------ building blocks
def q4(f, pts):
    return f.p(np.array(pts, float))


def cells(P, f, s0, s1, z0, z1, d, rng, lit=.42, depth=4.2, w=3.2, lamps=("lit_ceiling", "lit_cool"), dim="lit_dim"):
    """Floors behind strip windows: runs of rooms that are lit together, with ceiling, back wall and lamps."""
    o = {}
    x, e = s0, d - depth
    while x < s1 - .05:
        y = min(x + w * rng.integers(1, 5), s1)
        if s1 - y < 1.2:
            y = s1
        on = rng.random() < lit
        wall = ("glow_warm" if lamps == ("lit_warm",) else "glow_wall") if on else "room_white" if rng.random() < .35 else "room_warm" if rng.random() < .5 else "room_dark"
        o.setdefault(wall, []).extend([[[x, e, z0], [y, e, z0], [y, e, z1], [x, e, z1]], [[x, e, z0], [x, e, z1], [x, d, z1], [x, d, z0]], [[y, e, z0], [y, d, z0], [y, d, z1], [y, e, z1]]])
        o.setdefault("glow_ceiling" if on else "room_white", []).append([[x, e, z1], [y, e, z1], [y, d, z1], [x, d, z1]])
        o.setdefault("carpet", []).append([[x, d, z0], [y, d, z0], [y, e, z0], [x, e, z0]])
        lamp = lamps[rng.integers(len(lamps))] if on else None
        for u in np.arange(x + .5, y - 1.2, 2.4):
            for c in (d - 1.2, d - 3.0):
                o.setdefault(lamp or "room_white", []).append([[u, c - .15, z1 - .02], [u + 1.3, c - .15, z1 - .02], [u + 1.3, c + .15, z1 - .02], [u, c + .15, z1 - .02]])
        x = y
    for m, q in o.items():
        P.m.quads(f.p(np.array(q)), m)


def ribbon(P, f, s0, s1, z0, z1, n, rng, mat="panel_white", glass="glass_sky", sp=.42, bay=1.6, deep=.2, real=0, lit=.42, joint=3.2, frame="alu", second=None, ledge=0.0, lamps=("lit_ceiling", "lit_cool"), kind="office"):
    """Solid bands and strip windows."""
    k = max(int(round((s1 - s0) / bay)), 1)
    x = np.linspace(s0, s1, k + 1)
    for j, (a, b) in enumerate(floors(z0, z1, n)):
        t = a + (b - a) * sp
        P.b(f, s0, s1, -deep - .12, 0, a, t, mat if second is None or j % 2 == 0 else second, 0)
        if ledge:
            P.b(f, s0, s1, 0, ledge, t - .08, t, frame, 0)
        if joint and s1 - s0 > joint * 1.4:
            q = np.linspace(s0, s1, max(int(round((s1 - s0) / joint)), 1) + 1)[1:-1]
            P.bb(f, np.c_[q - .008, np.full(len(q), -.02), np.full(len(q), a)], np.c_[q + .008, np.full(len(q), .003), np.full(len(q), t)], "alu_dark", 0)
        P.bb(f, np.c_[x - .03, np.full(k + 1, -deep - .06), np.full(k + 1, t)], np.c_[x + .03, np.full(k + 1, -deep + .04), np.full(k + 1, b)], frame, 0)
        for i in range(k):
            P.pane(f, x[i], x[i + 1], t, b, -deep, glass, rng.normal(0, .0016, 2))
        i = np.flatnonzero(rng.random(k) < .3)
        if len(i):
            P.bb(f, np.c_[x[i] + .04, np.full(len(i), -deep - .12), b - (b - t) * rng.choice([.25, .4, .7, 1.0], len(i))], np.c_[x[i + 1] - .04, np.full(len(i), -deep - .1), np.full(len(i), b)], "blind", 0)
        if j < real:
            room(P, f, s0 + .1, s1 - .1, a + .15, b - .06, rng, kind, d=-deep - .25)
        else:
            cells(P, f, s0 + .05, s1 - .05, a + .12, b - .02, -deep - .15, rng, lit, lamps=lamps)


def sheer(P, f, s0, s1, z0, z1, n, rng, glass="glass_teal", band="panel_silver", bw=.0, bay=1.6, lit=.4, frame="alu", lamps=("lit_ceiling", "lit_cool"), sp=.22, w=3.2):
    """All-glass skin with thin lines."""
    k = max(int(round((s1 - s0) / bay)), 1)
    x = np.linspace(s0, s1, k + 1)
    P.bb(f, np.c_[x - .03, np.full(k + 1, -.08), np.full(k + 1, z0)], np.c_[x + .03, np.full(k + 1, .03), np.full(k + 1, z1)], frame, 0)
    for a, b in floors(z0, z1, n):
        t = a + (b - a) * sp
        P.b(f, s0, s1, -.2, -.06, a, t, "panel_grey", 0)
        P.b(f, s0, s1, -.08, .02 if not bw else .1, a - .03 - bw / 2, a + .03 + bw / 2, band, 0)
        for i in range(k):
            P.pane(f, x[i], x[i + 1], a, b, -.03, glass, rng.normal(0, .0016, 2))
        i = np.flatnonzero(rng.random(k) < .3)
        if len(i):
            P.bb(f, np.c_[x[i] + .04, np.full(len(i), -.16), b - (b - t) * rng.choice([.3, .6, 1.0], len(i))], np.c_[x[i + 1] - .04, np.full(len(i), -.14), np.full(len(i), b)], "blind", 0)
        cells(P, f, s0 + .05, s1 - .05, a + .1, b - .04, -.22, rng, lit, lamps=lamps, w=w)


def piers(P, f, s0, s1, z0, z1, n, rng, mat, glass, bay=2.7, w=.75, out=.3, lit=.42):
    """Tall vertical piers with glass between them."""
    k = max(int(round((s1 - s0) / bay)), 1)
    x = np.linspace(s0, s1, k + 1)
    for q in x:
        P.b(f, max(q - w / 2, s0), min(q + w / 2, s1), -.3, out, z0, z1, mat, .02)
    for a, b in floors(z0, z1, n):
        P.b(f, s0, s1, -.3, -.12, a, a + (b - a) * .3, "panel_grey", 0)
        for i in range(k):
            P.pane(f, x[i], x[i + 1], a, b, -.1, glass, rng.normal(0, .0016, 2))
        cells(P, f, s0 + .05, s1 - .05, a + .12, b - .02, -.32, rng, lit)


def coarse(P, f, s0, s1, z0, z1, n, rng, mat, glass="glass_ink", sp=.45, warm=False, lit=.36):
    """Distant version of bands and windows."""
    o = {}
    for a, b in floors(z0, z1, n):
        t = a + (b - a) * sp
        o.setdefault(mat, []).append([[s0, 0, a], [s1, 0, a], [s1, 0, t], [s0, 0, t]])
        x = s0
        while x < s1 - .05:
            y = min(x + rng.uniform(4, 16), s1)
            r = rng.random()
            o.setdefault("win_dim" if r < lit * .4 else ("win_warm" if warm else "win_on") if r < lit else "blind" if r < .4 else "room_dark", []).append([[x, -.35, t], [y, -.35, t], [y, -.35, b], [x, -.35, b]])
            x = y
        P.pane(f, s0, s1, t, b, -.12, glass)
    for m, q in o.items():
        P.m.quads(f.p(np.array(q)), m)


def lobby(P, f, s0, s1, h, rng, pier="granite_light", bay=3.2, w=.6, kind="shop", canopy=0.0, d=0.0, step=2):
    """Tall glazed ground floor between stone piers."""
    L = s1 - s0
    k = max(int(round(L / bay)), 1)
    x = np.linspace(s0, s1, k + 1)
    P.b(f, s0, s1, d - .9, d, h - .7, h, pier, .02)
    glazing(P, f, s0, s1, .12, h - .7, d=d - .6, cols=k, rows=(2.6 / max(h - .8, 3),), frame="alu_dark", w=.07, glass="glass_shop", rng=rng)
    for q in x[::step] if k > 2 else x[[0, -1]]:
        P.b(f, max(q - w / 2, s0), min(q + w / 2, s1), d - .75, d + .06, 0, h, pier, .02)
    P.b(f, s0, s1, d - .7, d - .5, 0, .13, pier, .01)
    P.inside(f, [[s0, d - .55, .14], [s1, d - .55, .14], [s1, d, .14], [s0, d, .14]], [0, 0, 1], "pave_plaza")
    room(P, f, s0 + .1, s1 - .1, .14, h - .75, rng, kind, d=d - .7, depth=7, lit=True)
    if canopy:
        c = (s0 + s1) / 2
        P.b(f, c - min(L / 2, 6), c + min(L / 2, 6), d, d + canopy, 3.4, 3.62, "panel_white", .02)
        for q in np.arange(c - min(L / 2, 6) + 1, c + min(L / 2, 6), 2):
            P.b(f, q - .1, q + .1, d + canopy * .5 - .1, d + canopy * .5 + .1, 3.38, 3.4, "lit_shop", 0)


def joints(P, f, s0, s1, z0, z1, mat, pw=3.6, ph=1.2, line="alu_dark"):
    """Panel wall with thin joints."""
    P.m.face(f, s0, s1, z0, z1, 0, mat)
    for v in np.linspace(z0, z1, max(int(round((z1 - z0) / ph)), 1) + 1)[1:-1]:
        P.b(f, s0, s1, -.01, .004, v - .009, v + .009, line, 0)
    x = np.linspace(s0, s1, max(int(round((s1 - s0) / pw)), 1) + 1)[1:-1]
    if len(x):
        P.bb(f, np.c_[x - .009, np.full(len(x), -.01), np.full(len(x), z0)], np.c_[x + .009, np.full(len(x), .004), np.full(len(x), z1)], line, 0)


def plate(P, f, pts, d0, d1, mat, back=True):
    """Upright slab of any outline (s, z), counter-clockwise."""
    import mapbox_earcut as earcut
    v = np.asarray(pts, float)
    t = earcut.triangulate_float64(v, np.array([len(v)], np.uint32)).reshape(-1, 3).astype(int)
    for d, s in ((d1, 1), (d0, -1)) if back else ((d1, 1),):
        w = f.p(np.c_[v[:, 0], np.full(len(v), d), v[:, 1]])
        g = np.cross(w[t[:, 1]] - w[t[:, 0]], w[t[:, 2]] - w[t[:, 0]]) @ f.n * s
        P.m.add(w, np.tile(f.n * s, (len(w), 1)), np.where(g[:, None] < 0, t[:, ::-1], t), mat)
    a, b = v, np.roll(v, -1, 0)
    k = np.hypot(*(b - a).T) > 1e-4
    a, b = a[k], b[k]
    o = lambda q, d: np.c_[q[:, 0], np.full(len(q), d), q[:, 1]]          # noqa: E731
    P.m.quads(f.p(np.stack([o(a, d1), o(a, d0), o(b, d0), o(b, d1)], 1)), mat)


def bow(s0, s1, z0, rise, n=24):
    """Flat segmental arch outline."""
    s = np.linspace(1, -1, n)
    c, w = (s0 + s1) / 2, (s1 - s0) / 2
    return np.vstack(([[s0, z0], [s1, z0]], np.c_[c + w * s, z0 + rise * (1 - s ** 2)][1:-1]))


def drape(P, ring, zf, mat, axis=0, step=3.0):
    """Curved roof over any outline."""
    g = shapely.Polygon(ring).buffer(0) if not hasattr(ring, "area") else ring
    x0, y0, x1, y1 = g.bounds
    lo, hi = (x0, x1) if axis == 0 else (y0, y1)
    e = .05
    for a in np.arange(lo, hi, step):
        s = shapely.box(a, y0, a + step, y1) if axis == 0 else shapely.box(x0, a, x1, a + step)
        for p in parts(g.intersection(s), .02):
            p = orient(p)
            P.m.poly(np.array(p.exterior.coords)[:-1], 0, mat, True, [np.array(h.coords)[:-1] for h in p.interiors])
            v = np.array(P.m.V[-1], float)
            z = lambda i, j: zf(v[:, 0] + i, v[:, 1] + j)                   # noqa: E731
            v[:, 2] = z(0, 0)
            n = np.c_[(z(-e, 0) - z(e, 0)) / (2 * e), (z(0, -e) - z(0, e)) / (2 * e), np.ones(len(v))]
            P.m.V[-1], P.m.N[-1] = v, n / np.linalg.norm(n, axis=1)[:, None]


def skirt(P, f, L, z0, zf, mat, step=3.0, d=0.0):
    """Wall whose top follows the roof."""
    x = np.linspace(0, L, max(int(math.ceil(L / step)), 1) + 1)
    w = f.p(np.c_[x, np.full(len(x), d), np.zeros(len(x))])
    top = np.asarray(zf(w[:, 0], w[:, 1])) * np.ones(len(x))
    a = f.p(np.c_[x, np.full(len(x), d), np.full(len(x), z0)])
    b = f.p(np.c_[x, np.full(len(x), d), top])
    P.m.quads(np.stack([a[:-1], a[1:], b[1:], b[:-1]], 1), mat)
    return x, top


def top(P, ring, z, rng, mat="panel_white", parapet=1.2, kit=1.0, rail=False):
    """Flat roof with parapet, plant room and a few units, also for very large roofs."""
    r = np.asarray(ring, float)
    g = shapely.Polygon(r).buffer(0)
    P.m.poly(r, z, "concrete")
    for f, L in edges(r):
        P.b(f.at(0, 0, z), 0, L, -.25, 0, -.02, parapet, mat, 0)
        P.b(f.at(0, 0, z), 0, L, -.28, .03, parapet, parapet + .06, "alu", 0)
    if not kit:
        return
    q = g.buffer(-3)
    if q.is_empty:
        return
    e = np.roll(r, -1, 0) - r
    t = e[np.argmax(np.hypot(*e.T))]
    c = np.array(q.representative_point().coords[0])
    F = Frame((*c, z), (*t, 0))
    w = min(math.sqrt(g.area) * .22, 9)
    P.b(F, -w, w, -w * .6, w * .6, 0, 4.4 * kit, mat, .03)
    P.b(F, -w - .1, w + .1, -w * .6 - .1, w * .6 + .1, 4.4 * kit, 4.4 * kit + .15, "alu", .02)
    for k in range(int(min(g.area / 160, 26))):
        for _ in range(8):
            p = np.array([rng.uniform(*q.bounds[::2]), rng.uniform(*q.bounds[1::2])])
            if q.contains(shapely.Point(p)) and np.hypot(*(p - c)) > w * 1.5:
                G = Frame((*p, z), (*t, 0))
                P.b(G, -1.6, 1.6, -.9, .9, .3, 2.1, "paint_cream" if k % 3 else "galv", .02)
                for a in (-.8, .8):
                    P.m.cyl(G.at(a), .55, 2.1, 2.25, "alu_dark", 16)
                break


def beacon(P, x, y, z):
    """Red obstruction light."""
    P.m.cyl(I.at(x, y, z), .06, 0, 1.6, "galv", 8)
    P.m.lathe(I.at(x, y, z + 1.6), [(.0001, 0), (.16, 0), (.18, .2), (.12, .34), (.0001, .38)], "sign_red", 12)


def sign(P, f, s, z, txt, size, mat, font=HEAVY, d=.18, back=None, pad=.5):
    """Free-standing letters, on a board if there is one."""
    w = sum(1 if ord(c) > 0x2fff else .62 for c in txt) * size * 1.08
    if back:
        P.b(f, s - w / 2 - pad, s + w / 2 + pad, 0, d, z - size * .5 - pad * .6, z + size * .5 + pad * .6, back, .02)
    letters(P, f, s, z, txt, size, mat, d=d + .04 if not back else d + .02, font=font, depth=.08 if not back else .03)


def main_face(ring):
    """The longest edge that looks at the main road."""
    best = max(edges(ring), key=lambda q: q[1] * (1 if q[0].n[1] * -np.sign(q[0].p([q[1] / 2, 0, 0])[1]) > .7 else .05))
    return best


# ------------------------------------------------------------------ landmarks
def wbg(P, r, rng, c):
    """World Business Garden: twin 157 m towers, white bands and strip windows, bowed crown."""
    top_, base = 148.0, 9.0
    x0, y0, x1, y1 = shapely.Polygon(r).bounds
    for f, L in edges(r):
        if L > 30:
            lobby(P, f, 0, L, base, rng, pier="panel_white", bay=3.4, w=.9, canopy=2.6)
            a, b = L * .29, L * .71
            ribbon(P, f, 0, a, base, top_, 34, rng, lit=.42, real=1)
            ribbon(P, f, b, L, base, top_, 34, rng, lit=.42, real=1)
            piers(P, f, a, b, base, top_, 34, rng, "panel_white", "glass_sky", bay=2.9, w=.85, out=.28)
            P.b(f, 0, L, -.6, .3, top_, top_ + 1.4, "panel_white", .03)
            plate(P, f, bow(0, L, top_ + 1.4, 8.4), -1.0, .1, "panel_white")
            plate(P, f, bow(L * .1, L * .9, top_ + 1.9, 5.6), .1, .14, "panel_grey", back=False)
            deep = (y1 - y0) if abs(f.n[1]) > .7 else (x1 - x0)
            s = np.linspace(-1, 1, 25)
            p = np.c_[L / 2 + L / 2 * s, top_ + 1.4 + 8.4 * (1 - s ** 2)]
            if f.n[0] + f.n[1] > 0:                                      # one barrel for each pair of faces
                u = f.p(np.c_[p[:, 0], np.full(25, -.9), p[:, 1]])
                v = f.p(np.c_[p[:, 0], np.full(25, -deep + .9), p[:, 1]])
                P.m.quads(np.stack([u[:-1], u[1:], v[1:], v[:-1]], 1), "panel_silver")
        elif L > 2:
            sheer(P, f, 0, L, 0, top_, 36, rng, "glass_teal", bay=1.5)
            P.b(f, 0, L, -.4, .1, top_, top_ + 1.4, "panel_white", .02)
        else:
            P.m.face(f, 0, L, 0, top_ + 1.4, 0, "panel_white")
    P.m.poly(r, top_ + .8, "concrete")
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    beacon(P, cx, cy, top_ + 9.6)
    for f, L in edges(r):
        if L > 30 and f.n[1] < -.7:
            letters(P, f, L / 2, top_ + 4.2, "WBG", 2.6, "sign_white", d=.2, font=LATIN_SANS, depth=.12)


def malibu(P, r, rng, c):
    """Barrel-vaulted hall at the foot of the towers."""
    x0, y0, x1, y1 = shapely.Polygon(r).bounds
    cx, w = (x0 + x1) / 2, (x1 - x0) / 2
    tall = c.h
    zf = lambda x, y: tall * .58 + tall * .42 * (1 - np.clip(np.abs((x - cx) / w), 0, 1) ** 2)   # noqa: E731
    drape(P, r, zf, "panel_silver")
    first = True
    for f, L in edges(r):
        ends = zf(*f.p([[0, 0, 0], [L, 0, 0]])[:, :2].T)
        zl = min(ends)
        x, t = skirt(P, f, L, 6.0 if L > 4 else 0, zf, "panel_white")
        P.m.tube(f.p(np.c_[x, np.full(len(x), .12), t + .05]), .22, "panel_white", 8)
        if L <= 4:
            continue
        if L > 14:
            k = max(int(L / 13), 1)
            for i in range(k):
                shopfront(P, f, i * L / k, (i + 1) * L / k, 6.0, rng, "", kind="goods", fascia="panel_white", pier="panel_white", bay=3.0)
            m = L / 2                                                     # great round-headed window
            q = min(L * .3, 9)
            P.b(f, m - q - .3, m + q + .3, 0, .12, 6.4, 6.7, "panel_white", .02)
            for i in range(9):
                u, v = m - q + i * q * 2 / 9, m - q + (i + 1) * q * 2 / 9
                hh = lambda s: min(6.7 + (zl - 6.7 + 3.2) * math.sqrt(max(1 - ((s - m) / (q * 1.05)) ** 2, .05)), 1e3)      # noqa: E731
                P.m.quads(f.p([[[u, .03, 6.7], [v, .03, 6.7], [v, .03, hh(v)], [u, .03, hh(u)]]]), "lit_dim")
                P.g.quads(f.p([[[u, .1, 6.7], [v, .1, 6.7], [v, .1, hh(v)], [u, .1, hh(u)]]]), "glass_sky")
                P.b(f, u - .05, u + .05, .04, .16, 6.7, hh(u), "panel_white", 0)
            if f.n[1] < -.7 and first and c.i == 43:
                sign(P, f, L * .5, 5.45, "マリブダイニング", .62, "sign_warm", d=.1)
                first = False
        else:
            lobby(P, f, 0, L, 6.0, rng, pier="panel_white")


def dome(P, r, rng, c):
    """Round pavilion between the towers and the station."""
    x, y = np.mean(r, 0)
    R = 13.2
    F = I.at(x, y)
    k = 28
    for i in range(k):
        a, b = 2 * math.pi * i / k, 2 * math.pi * (i + 1) / k
        f, L = edge((x + R * math.cos(a), y + R * math.sin(a)), (x + R * math.cos(b), y + R * math.sin(b)))
        glazing(P, f, 0, L, .15, 5.4, d=-.1, cols=2, rows=(.55,), frame="panel_white", w=.08, glass="glass_shop", rng=rng)
        P.b(f, -.12, .12, -.3, .1, 0, 5.6, "panel_white", .02)
        P.inside(f, [[0, -5, .1], [L, -5, .1], [L, -5, 5.4], [0, -5, 5.4]], [0, 1, 0], "room_warm" if i % 3 else "lit_dim")
    P.m.lathe(F, [(R + 1.4, 5.5), (R + 1.4, 5.9), (R, 6.1), (R * .86, 7.6), (R * .6, 9.0), (R * .3, 9.8), (.0001, 10.0)], "panel_white", 56)
    P.m.cyl(F, R + 1.2, 5.35, 5.5, "room_white", 56)
    P.m.cyl(F, R - .2, .1, .14, "room_stone", 48)


def qvc(P, r, rng, c):
    """QVC Square: dark box with tall white-framed windows, parking behind louvres below, red cube at the corner."""
    x0, y0, x1, y1 = shapely.Polygon(r).bounds
    for f, L in edges(r):
        road = f.n[1] > .7
        if road or f.n[0] < -.7:
            k = max(int(round(L / 14)), 1)
            for i in range(k):
                shopfront(P, f, i * L / k, (i + 1) * L / k, 5.0, rng, "", kind="goods" if i % 2 else "fashion", fascia="panel_black", pier="panel_black", bay=3.2)
        else:
            joints(P, f, 0, L, 0, 5.0, "panel_black", 3.6, 1.6, "alu")
        for j in range(3):                                                # parking levels
            z = 5.0 + j * 3.0
            P.b(f, 0, L, -.3, 0, z, z + 1.05, "panel_black", .01)
            q = np.arange(.15, L, .3)
            P.bb(f, np.c_[q - .02, np.full(len(q), -.2), np.full(len(q), z + 1.05)], np.c_[q + .02, np.full(len(q), -.05), np.full(len(q), z + 3.0)], "alu_dark", 0)
            cells(P, f, .1, L - .1, z + .3, z + 2.9, -.35, rng, .9, depth=9, w=8, lamps=("lit_cool",))
        z0, z1 = 14.0, 32.0
        hs, s = [], 2.2
        while s < L - 4:
            w = rng.choice([1.5, 1.5, 2.4, 3.4])
            a = z0 + rng.choice([1.2, 2.6, 4.2])
            b = z1 - rng.choice([1.4, 3.0, 5.2, 8.0])
            if rng.random() < .82:
                hs.append((s, s + w, a, b))
            s += w + rng.choice([1.2, 1.8, 2.8, 4.4])
        panels(P, f, 0, L, z0, z1, hs, 1.2, 4.5, "panel_black", gap=.02, th=.05, r=0)
        for h in hs:
            for a, b, u, v in ((h[0] - .22, h[0], h[2] - .22, h[3] + .22), (h[1], h[1] + .22, h[2] - .22, h[3] + .22), (h[0], h[1], h[2] - .22, h[2]), (h[0], h[1], h[3], h[3] + .22)):
                P.b(f, a, b, -.3, .22, u, v, "panel_white", .015)
            glazing(P, f, *h, d=-.2, cols=1 if h[1] - h[0] < 2 else 2, rows=(.25, .5, .75), frame="alu_dark", rng=rng, glass="glass_grey")
            for a, b in floors(h[2], h[3], 3 if h[3] - h[2] > 9 else 2):
                cells(P, f, h[0], h[1], a, b, -.3, rng, .55)
        P.b(f, 0, L, -.5, .05, z1, z1 + .8, "panel_black", .02)
        g = f.at(0, -5.0)
        ribbon(P, g, 5, L - 5, z1 + .2, 37, 1, rng, "panel_red", "glass_grey", sp=.35, lit=.5)
        P.b(g, 4.7, L - 4.7, -.6, .3, 37, 38, "panel_black", .02)
    P.m.poly(np.array([[x0, y0], [x1, y0], [x1, y1], [x0, y1]]), 32.2, "concrete")
    P.m.poly(np.array([[x0 + 5, y0 + 5], [x1 - 5, y0 + 5], [x1 - 5, y1 - 5], [x0 + 5, y1 - 5]]), 37.6, "concrete")
    b = np.array([[x1 - 9.5, y1 + .0], [x1 + 1.6, y1], [x1 + 1.6, y1 + 1.7], [x1 - 9.5, y1 + 1.7]])                       # the red cube on the road corner
    for f, L in edges(b):
        P.b(f, 0, L, -.8, 0, 14.6, 24.6, "panel_red", .03)
        if L > 8 and f.n[1] > .7:
            letters(P, f, L / 2, 19.6, "Q", 7.0, "sign_white", d=.05, font=LATIN_SANS, depth=.12)
    f, L = main_face(r)
    sign(P, f, 11, 27.2, "QVC SQUARE", 1.5, "sign_white", LATIN_SANS, d=.1)


def plena(P, r, rng, c):
    """Plena Makuhari: striped cream base, brown box on top, metal letters."""
    names = [n for n in c.names if n not in ("プレナ幕張",)]
    mid = shapely.Polygon(r).centroid
    k = 0
    for f, L in edges(r):
        op = c.open(f, L)
        if L < 2.5 or op < 3:
            P.m.face(f, 0, L, 0, 28.0, 0, "panel_cream")
            continue
        m = max(int(round(L / 11)), 1)
        for i in range(m):
            t = names[k % len(names)][:12] if names else ""
            k += 1
            shopfront(P, f, i * L / m, (i + 1) * L / m, 5.2, rng, t, size=min(.55, (L / m - 1.4) / max(len(t) * .8, 1)), kind=("goods", "sweets", "fashion")[k % 3], fascia=("panel_brown", "panel_cream", "tile_brown")[k % 3], ink="sign_warm", pier="stone_brown")
        ribbon(P, f, 0, L, 5.2, 15.4, 2, rng, "panel_cream", "glass_bronze", sp=.5, real=2, kind="food", lit=.8, second=None)
        for z in np.arange(5.8, 15.2, .62):
            if (z - 5.2) % 5.1 < 2.5:
                P.b(f, 0, L, -.02, .05, z, z + .2, "panel_brown", .004)
        P.b(f, 0, L, -.3, .35, 15.4, 15.9, "panel_brown", .02)
        joints(P, f, 0, L, 15.9, 27.0, "panel_brown", 1.8, 1.4, "black")
        named = max(f.n[1], f.n[0]) > .7 and L > 24
        for i in range(int(L // 13)):
            u = 5 + i * 13
            if rng.random() < .75 and not (named and abs(u + 2.5 - L / 2) < 11):
                P.m.quads(f.p([[[u, .02, 18], [u + 5, .02, 18], [u + 5, .02, 24.5], [u, .02, 24.5]]]), "lit_dim")
                glazing(P, f, u, u + 5, 18, 24.5, d=.1, cols=4, rows=(.33, .66), frame="panel_brown", glass="glass_bronze", rng=rng)
        P.b(f, 0, L, -.3, .08, 27.0, 28.0, "panel_brown", .02)
    P.m.poly(np.asarray(r), 27.4, "concrete")
    s = shapely.Polygon(r).buffer(-6)
    for f, L in edges(np.array(orient(max(parts(s), key=lambda q: q.area)).exterior.coords)[:-1]):
        q = np.arange(.1, L, .5)
        P.b(f, 0, L, -.2, -.05, 27.4, 32, "panel_sand", 0)
        P.bb(f, np.c_[q - .05, np.full(len(q), -.06), np.full(len(q), 27.4)], np.c_[q + .05, np.full(len(q), .04), np.full(len(q), 32)], "panel_cream", 0)
    f, L = main_face(r)
    sign(P, f, L / 2, 21.8, "PLENA", 3.2, "sign_warm", LATIN_SANS, d=.2)
    sign(P, f, L / 2, 18.2, "プレナ幕張", 1.0, "sign_white", SANS, d=.1)
    f, L = max(edges(r), key=lambda q: q[1] * (q[0].n[0] > .7))             # towards the station square
    sign(P, f, L / 2, 22, "PLENA", 2.6, "sign_white", LATIN_SANS, d=.2)


def techno(P, r, rng, c):
    """Makuhari Techno Garden B and D: white octagonal towers with blue-black strips and a tall blank crown."""
    n, body = 23, 92.0
    for f, L in edges(r):
        if L > 3:
            lobby(P, f, 0, L, 6.4, rng, pier="panel_white", bay=3.0, canopy=2.2 if L > 20 else 0)
            ribbon(P, f, 0, L, 6.4, body, n - 1, rng, "panel_white", "glass_ink", sp=.46, bay=1.5, real=1, lit=.32)
        else:
            P.m.face(f, 0, L, 0, body, 0, "panel_white")
        joints(P, f, 0, L, body, 106.0, "panel_white", 3.0, 2.3, "alu")
        P.b(f, 0, L, -.35, .06, 106, 106.5, "alu", .01)
        for z in (95.5, 96.7, 97.9):
            P.b(f, 1.2, L - 1.2, -.05, .02, z, z + .5, "alu_dark", 0)
    P.m.poly(np.asarray(r), 105.0, "concrete")
    x, y = np.mean(r, 0)
    beacon(P, x, y, 105.5)
    f, L = max(edges(r), key=lambda q: q[1] * (q[0].n[1] < -.7 or c.i == 217 and q[0].n[1] < -.7))
    sign(P, f, L / 2, 101.8, "TECHNO GARDEN", 1.9, "sign_white", LATIN_SANS, d=.1)


def plaza_hall(P, r, rng, c):
    """Techno Garden F: low white restaurants round the court, glass pyramid."""
    x, y = c.g.representative_point().coords[0]
    names = c.names
    k = 0
    for f, L in edges(r):
        if L < 4 or c.open(f, L) < 3:
            P.m.face(f, 0, L, 0, 7.2, 0, "panel_white")
            continue
        m = max(int(round(L / 9)), 1)
        for i in range(m):
            t = names[k % len(names)][:10] if names else ""
            k += 1
            shopfront(P, f, i * L / m, (i + 1) * L / m, 4.6, rng, t, size=min(.45, (L / m - 1.4) / max(len(t) * .8, 1)), kind=("sweets", "goods")[k % 2], fascia="panel_white", ink="cloth_a", pier="panel_white")
        joints(P, f, 0, L, 4.6, 7.2, "panel_white", 2.4, 1.3, "alu")
    top(P, r, 6.6, rng, "panel_white", .6, 0)
    a = shapely.Point(540, 92)
    if c.g.contains(a):
        q = np.array([[531, 83], [549, 83], [549, 101], [531, 101.0]])
        t = np.array([540, 92, 17.0])
        for u, v in zip(q, np.roll(q, -1, 0)):
            for i in range(6):
                for j in range(6):
                    w = lambda s, h: (1 - h) * np.array([*(u + (v - u) * s), 6.6]) + h * t      # noqa: E731
                    a0, a1, b0, b1 = w(i / 6, j / 6), w((i + 1) / 6, j / 6), w(i / 6, (j + 1) / 6), w((i + 1) / 6, (j + 1) / 6)
                    P.g.quads(np.array([[a0, a1, b1, b0]]), "glass_sky")
                    P.m.tube([a0, a1], .05, "panel_white", 5, caps=False)
                P.m.tube([w(i / 6, 0), t], .05, "panel_white", 5, caps=False)
            P.m.tube([[*u, 6.6], t], .11, "panel_white", 6)


def apa(P, r, rng, c):
    """APA Hotel & Resort Tokyo Bay Makuhari (built as the Prince): 50 storeys of blue-green glass."""
    warm = ("lit_warm", "lit_ceiling")
    for f, L in edges(r):
        if L > 1.6:
            lobby(P, f, 0, L, 8.0, rng, pier="granite_light", kind="salon", canopy=5 if L > 20 and f.n[0] > .3 else 0)
            sheer(P, f, 0, L, 8.0, 170, 47, rng, "glass_teal", "panel_silver", bw=.34, bay=2.1, lit=.3, lamps=warm, w=4.2)
        else:
            P.m.face(f, 0, L, 0, 170, 0, "panel_silver")
        P.b(f, 0, L, -.4, .12, 170, 172.4, "panel_silver", .03)
    P.m.poly(np.asarray(r), 171.0, "concrete")
    x, y = shapely.Polygon(r).centroid.coords[0]
    for s in range(3):
        a = math.radians(30 + s * 120)
        F = Frame((x + 7 * math.cos(a), y + 7 * math.sin(a), 171), (-math.sin(a), math.cos(a), 0))
        P.b(F, -9, 9, -5, 0, 0, 9, "panel_silver", .05)
        plate(P, F, [(-5.4, 9.2), (5.4, 9.2), (0, 18.2)], -.6, .0, "panel_red")
        letters(P, F, 0, 11.6, "APA", 2.7, "sign_warm", d=.05, font=HEAVY, depth=.12)
        letters(P, F, 0, 4.6, "APA HOTEL", 2.2, "sign_white", d=.1, font=HEAVY, depth=.12)
    beacon(P, x, y, 189)


def otani(P, r, rng, c):
    """Hotel New Otani Makuhari: two beige slabs with a dark glass joint."""
    r = np.asarray(r)
    hs = 102.0
    for f, L in edges(r):
        if L > 15:
            punched(P, f, 0, L, 14, 22, 2, rng, "granite_beige", bay=3.4, ww=.62, wh=.55, clad="wall", kind="salon", frame="bronze", sills=False)
            gz.lite(P, f, L, 22.0, hs, 25, rng, "granite_beige", False)
            P.m.face(f, 0, L, 0, 14, 0, "granite_beige")
        elif L > 6 and f.n @ np.array([-.7, .7, 0]) > .5:
            sheer(P, f, 0, L, 14, 106, 27, rng, "glass_ink", "alu_dark", bay=2, lit=.3, lamps=("lit_warm",))
            P.m.face(f, 0, L, 0, 14, 0, "granite_beige")
        else:
            joints(P, f, 0, L, 0, hs, "granite_beige", 3, 3.4, "stone_brown")
        P.b(f, 0, L, -.4, .15, hs, hs + 5, "granite_beige", .03)
        P.b(f, 0, L, -.1, .3, hs + 5, hs + 5.5, "bronze", .02)
    P.m.poly(r, hs + 4.0, "concrete")
    x, y = np.mean(r, 0)
    F = Frame((-56, -86, hs + 4), (.7, -.7, 0))
    P.b(F, -14, 14, -4.5, 4.5, 0, 5.2, "stone_brown", .05)
    P.b(F, -14.4, 14.4, -5, 5, 5.2, 5.7, "panel_red", .04)
    for s, n in ((1, F), (-1, Frame(F.o, -F.t, -F.n))):
        letters(P, n, 0, 2.6, "NEW OTANI", 2.4, "sign_warm", d=4.6, font=LATIN_SANS, depth=.12)
    beacon(P, x, y, hs + 9.8)


def podium(P, r, rng, c):
    """Banquet wing and drive of the New Otani."""
    done = False
    for f, L in edges(r):
        if L < 3 or c.open(f, L) < 3:
            P.m.face(f, 0, L, 0, 16, 0, "granite_beige")
            continue
        lobby(P, f, 0, L, 6.4, rng, pier="granite_beige", bay=3.6, kind="salon")
        ribbon(P, f, 0, L, 6.4, 16, 2, rng, "granite_beige", "glass_bronze", sp=.4, real=0, lit=.6, frame="bronze", lamps=("lit_warm",))
        P.b(f, 0, L, -.3, .4, 16, 16.7, "bronze", .02)
        if f.n[1] > .7 and L > 15 and not done:                           # porte-cochere towards the main road
            done = True
            m = L / 2
            P.b(f, m - 12, m + 12, 0, 13, 6.0, 6.9, "granite_beige", .05)
            P.b(f, m - 12.2, m + 12.2, -.1, 13.2, 6.9, 7.1, "bronze", .03)
            for a in (-10.5, 10.5):
                for b in (3.4, 11.6):
                    P.b(f, m + a - .7, m + a + .7, b - .7, b + .7, 0, 6.0, "granite_beige", .04)
            for a in np.arange(-9, 9.1, 3):
                for b in (4, 7.5, 11):
                    P.b(f, m + a - .25, m + a + .25, b - .25, b + .25, 5.96, 6.0, "lit_warm", 0)
            letters(P, f, m, 6.45, "HOTEL NEW OTANI MAKUHARI", .62, "sign_warm", d=13.05, font=LATIN_SANS, depth=.06)
    top(P, r, 16, rng, "granite_beige", 1.0)


def francs(P, r, rng, c):
    """Hotel Francs: sand-coloured, copper-green mansard, round-headed windows."""
    st = "granite_beige"
    g = shapely.Polygon(r).buffer(0)
    for f, L in edges(r):
        if L < 3 or c.open(f, L) < 2.5:
            P.m.face(f, 0, L, 0, 19, 0, st)
            continue
        lobby(P, f, 0, L, 5.2, rng, pier=st, bay=3.4, kind="food")
        P.b(f, 0, L, -.1, .3, 5.2, 5.6, st, .03)
        k = max(int(L / 3.6), 1)
        w = L / k
        gz.holed(P, f, (0, L, 5.6, 9.6), [gz.arch((i + .5) * w, w * .55, 6.2, 9.2, 10) for i in range(k)], st, .35)
        cells(P, f, .1, L - .1, 5.7, 9.5, -.4, rng, .6, lamps=("lit_warm",))
        for i in range(k):
            glazing(P, f, (i + .5) * w - w * .28, (i + .5) * w + w * .28, 6.2, 9.2, d=-.3, cols=2, rows=(.6,), frame="panel_white", glass="glass", rng=rng)
        gz.lite(P, f, L, 9.6, 19, 3, rng, st, False)
        P.b(f, 0, L, -.2, .45, 19, 19.6, "panel_white", .03)
    a = g.buffer(-.1)
    for i in range(6):                                                    # mansard in steps that read as one slope
        q = a.buffer(-i * .32)
        for p in parts(q, 5):
            for f, L in edges(np.array(orient(p).exterior.coords)[:-1]):
                P.m.quads(f.p([[[0, 0, 19.6 + i * .8], [L, 0, 19.6 + i * .8], [L, -.32, 20.4 + i * .8], [0, -.32, 20.4 + i * .8]]]), "copper_green")
                if i == 1 and L > 6:
                    for s in np.arange(3, L - 2, 4.2):                      # dormers
                        P.b(f, s - .9, s + .9, -1.6, .25, 0 + 20.2, 22.4, "copper_green", .02)
                        P.b(f, s - .65, s + .65, .2, .28, 20.5, 22.0, "lit_dim" if rng.random() < .4 else "room_dark", 0)
    for p in parts(a.buffer(-1.9), 5):
        P.m.poly(np.array(orient(p).exterior.coords)[:-1], 24.4, "copper_green")
    f, L = main_face(r)
    f, L = max(edges(r), key=lambda q: q[1] * (q[0].n[0] > .7))
    sign(P, f, L / 2, 17.6, "HOTEL FRANCS", 1.5, "sign_warm", SERIF, d=.2)


def aeon_annex(P, r, rng, c):
    """AEON Tower Annex: stone frame round a sheet of blue glass, white truss on top."""
    h = 90.0
    for f, L in edges(r):
        lobby(P, f, 0, L, 7.0, rng, pier="limestone", bay=3.4)
        e = 4.2 if L > 35 else 3.0
        for a, b in ((0, e), (L - e, L)):
            punched(P, f, a, b, 7, h, 20, rng, "limestone", bay=2.2, ww=.4, wh=.5, clad="wall", detail=False, sills=False)
        sheer(P, f, e, L - e, 7, h - 3, 20, rng, "glass_sky", "alu", bay=1.6)
        P.b(f, 0, L, -.5, .25, h - 3, h, "limestone", .03)
        x = np.arange(0, L + .1, L / max(int(L / 4), 1))
        for u, v in zip(x[:-1], x[1:]):
            P.m.tube(f.p([[u, -.3, h], [(u + v) / 2, -.3, h + 4], [v, -.3, h]]), .11, "panel_white", 8)
        P.m.tube(f.p([[0, -.3, h + 4], [L, -.3, h + 4]]), .13, "panel_white", 8)
        letters(P, f, L / 2, h - 1.5, "AEON", 2.3, "sign_pink", d=.3, font=LATIN_SANS, depth=.12)
    top(P, r, h - .5, rng, "limestone", .5)


def messe(P, r, rng, c):
    """Makuhari Messe exhibition halls: long silver vault, glazed ends, white ribs."""
    g = c.g
    x0, y0, x1, y1 = g.bounds
    cx, w = (x0 + x1) / 2, (x1 - x0) / 2 + 1
    zf = lambda x, y: 13 + 17 * np.clip(1 - ((x - cx) / w) ** 2, 0, 1)      # noqa: E731
    for p in parts(g):
        drape(P, p, zf, "panel_silver", 0, 4.0)
    for y in np.arange(y0 + 6, y1, 18.0):                                 # ribs across the roof
        for q in getattr(g.intersection(shapely.LineString([(x0 - 1, y), (x1 + 1, y)])), "geoms", [g.intersection(shapely.LineString([(x0 - 1, y), (x1 + 1, y)]))]):
            if q.geom_type == "LineString" and q.length > 20:
                a, b = q.bounds[0], q.bounds[2]
                x = np.linspace(a, b, max(int((b - a) / 6), 2))
                P.m.tube(np.c_[x, np.full(len(x), y), zf(x, y) + .25], .32, "panel_white", 8)
    for f, L in edges(r):
        m = f.p([L / 2, 0, 0])
        near = abs(m[1]) < 140
        x, t = skirt(P, f, L, 0 if L < 6 else 8.0, zf, "panel_silver", 4.0)
        if L < 6:
            continue
        P.b(f, 0, L, -.3, .5, min(t) - .5, min(t), "panel_white", .03)
        for z in np.arange(10.6, min(t) - 1, 2.6):                          # broad sheets of cladding, a strip of windows under the eaves
            P.b(f, 0, L, -.01, .03, z - .04, z + .04, "alu", 0)
        q = np.arange(3, L, 3.0)
        if len(q):
            P.bb(f, np.c_[q - .03, np.full(len(q), -.01), np.full(len(q), 8.2)], np.c_[q + .03, np.full(len(q), .03), np.full(len(q), min(t))], "alu", 0)
        if min(t) > 15:
            P.m.quads(f.p([[[.6, .04, min(t) - 3.4], [L - .6, .04, min(t) - 3.4], [L - .6, .04, min(t) - 1.2], [.6, .04, min(t) - 1.2]]]), "lit_dim")
            P.g.quads(f.p([[[.6, .1, min(t) - 3.4], [L - .6, .1, min(t) - 3.4], [L - .6, .1, min(t) - 1.2], [.6, .1, min(t) - 1.2]]]), "glass_sky")
        glass = abs(f.n[1]) > .7 or f.n[0] > .7
        if glass:
            k = max(int(L / 3.4), 1)
            glazing(P, f, 0, L, .3, 8.0, d=-.15, cols=k, rows=(.33, .66), frame="panel_white", w=.09, glass="glass_sky", rng=rng)
            P.b(f, 0, L, -.4, 0, 0, .3, "concrete", .01)
            if near:
                room(P, f, .2, L - .2, .3, 7.9, rng, "salon", d=-.4, depth=8, lit=True)
            else:
                cells(P, f, .1, L - .1, .3, 7.9, -.4, rng, .8, depth=8)
        else:
            joints(P, f, 0, L, 0, 8.0, "panel_silver", 6, 2.6, "alu_dark")
        for s in np.linspace(0, L, max(int(L / 9), 1) + 1):
            P.b(f, s - .25, s + .25, -.1, .7, 0, 11.5, "panel_white", .03)
    f, L = max(edges(r), key=lambda q: q[1] * (q[0].n[1] < -.7) * (abs(q[0].o[1]) < 60))
    if L > 10:
        sign(P, f, L / 2, 10.6, "幕張メッセ  MAKUHARI MESSE", 1.5, "sign_blue", HEAVY, d=.75)


def congress(P, r, rng, c):
    """International Conference Hall: white panels, glass foyer, curved roof."""
    x0, y0, x1, y1 = c.g.bounds
    zf = lambda x, y: 17 + 7 * np.sin(np.clip((y - y0) / (y1 - y0), 0, 1) * math.pi * .8 + .3)     # noqa: E731
    for p in parts(c.g):
        drape(P, p, zf, "panel_silver", 1, 4.0)
    for f, L in edges(r):
        x, t = skirt(P, f, L, 0 if L < 4 else 15.0, zf, "panel_white")
        P.m.tube(f.p(np.c_[x, np.full(len(x), .3), t]), .25, "panel_white", 8)
        if L < 4:
            continue
        if f.n[1] < -.7 or f.n[0] > .7:
            lobby(P, f, 0, L, 6.0, rng, pier="granite_light", kind="salon")
            sheer(P, f, 0, L, 6, 15, 2, rng, "glass_sky", "panel_white", bay=2.0, lit=.75)
        else:
            joints(P, f, 0, L, 0, 15, "panel_white", 3, 1.5, "alu")
    f, L = max(edges(r), key=lambda q: q[1] * (q[0].n[1] < -.7))
    sign(P, f, L / 2, 14.2, "国際会議場", 1.6, "sign_blue", HEAVY, d=.3)


def event_hall(P, r, rng, c):
    x0, y0, x1, y1 = c.g.bounds
    cx, cy, a, b = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 + 1, (y1 - y0) / 2 + 1
    zf = lambda x, y: 12 + 15 * np.clip(1 - ((x - cx) / a) ** 2 * .7 - ((y - cy) / b) ** 2 * .7, 0, 1)      # noqa: E731
    for p in parts(c.g):
        drape(P, p, zf, "panel_silver", 0, 5)
    for f, L in edges(r):
        skirt(P, f, L, 0, zf, "panel_white", 5)


def station(P, r, rng, c):
    """Kaihin-Makuhari Station: shops under the viaduct, long grey screen with slits, roof over the platforms."""
    import mihama_street as st
    z1, z2 = st.RAIL - 1.5, 14.6
    names = [n for n in c.names if "駅" not in n]
    k = 0
    r = np.asarray(r, float)
    for f, L in edges(r):
        if L < 60:                                                        # ends: open for the tracks
            P.b(f, 0, L, -.4, .1, 0, z1 - .4, "panel_grey", .02)
            lobby(P, f, 3, L - 3, z1 - .5, rng, pier="panel_white", bay=3, d=.45)
            for a, b in ((0, 3.2), (L - 3.2, L)):
                joints(P, f, a, b, z1 - .4, z2, "panel_grey", 1.6, 1.2)
            P.b(f, 0, L, -.6, .3, z2 - 2.6, z2, "panel_grey", .03)
            P.b(f, L / 2 - 9.5, L / 2 + 9.5, .3, .42, z2 - 2.45, z2 - .15, "panel_blue", .02)
            letters(P, f, L / 2 + 1.4, z2 - 1.0, "海浜幕張駅", 1.15, "sign_white", d=.44, font=HEAVY, depth=.04)
            letters(P, f, L / 2 + 1.4, z2 - 2.05, "Kaihin-Makuhari Station", .5, "sign_white", d=.44, font=LATIN_SANS, depth=.03)
            letters(P, f, L / 2 - 7.2, z2 - 1.3, "JR", 1.35, "sign_white", d=.44, font=HEAVY, depth=.04)
            continue
        m = int(L // 9)
        for i in range(m):
            a, b = i * L / m, (i + 1) * L / m
            gate = i in (m // 2, m // 2 + 1)
            if gate:                                                      # concourse running right through
                P.b(f, a, b, -.4, .05, z1 - 1.4, z1, "panel_blue", .01)
                if i == m // 2:
                    letters(P, f, b, z1 - .7, "海浜幕張駅", .8, "sign_white", d=.08, font=HEAVY, depth=.03)
                room(P, f, a, b, .1, z1 - 1.4, rng, "salon", d=-.3, depth=10, lit=True, sides=False)
                continue
            t = names[k % len(names)][:10] if names else ""
            k += 1
            shopfront(P, f, a, b, z1, rng, t, size=min(.5, (b - a - 1.4) / max(len(t) * .8, 1)), kind=("sweets", "goods")[k % 2], fascia=("panel_silver", "panel_white")[k % 2], ink="cloth_a", pier="panel_silver", fh=1.1)
        joints(P, f, 0, L, z1, z2, "panel_grey", 3.0, 1.3)                  # screen with vertical slits
        q = np.arange(1.5, L - 1, 3.0)
        for o in (-.55, 0, .55):
            P.bb(f, np.c_[q + o - .1, np.full(len(q), -.02), np.full(len(q), z1 + 2.4)], np.c_[q + o + .1, np.full(len(q), .012), np.full(len(q), z2 - 1.4)], "lit_dim" if o == 0 else "black", 0)
        P.b(f, 0, L, -.3, .5, z2, z2 + .35, "panel_silver", .03)
        P.b(f.at(L * .8, 0), -9, 9, .0, .16, z2 - 3.3, z2 - .9, "panel_blue", .02)
        letters(P, f, L * .8, z2 - 2.1, "JR 海浜幕張駅", 1.4, "sign_white", d=.18, font=HEAVY, depth=.04)
    a, b = r[0], r[1]
    for t in np.linspace(0, 1, 1):
        P.m.poly(r, z2 + .3, "panel_silver")
        P.m.poly(r, z2 - .1, "room_white", up=False)
    # platforms between the tracks, their edge stones, lamps and name boards
    T = st.tracks(c.site)
    for y0 in np.arange(-216, -26, 10.0):
        xs = sorted({round(float(np.interp(y0, *np.array(sorted((q[1], q[0]) for q in t)).T)), 1) for t in T if min(t[:, 1]) <= y0 <= max(t[:, 1])})
        ok = [(u + 1.55, v - 1.55) for u, v in zip(xs[:-1], xs[1:]) if 6 < v - u < 14]
        for u, v in ok:
            P.b(I, u, v, y0, y0 + 10, st.RAIL + .1, st.RAIL + 1.46, "concrete", 0)
            P.b(I, u + .7, u + 1.0, y0, y0 + 10, st.RAIL + 1.46, st.RAIL + 1.475, "tactile", 0)
            P.b(I, v - 1.0, v - .7, y0, y0 + 10, st.RAIL + 1.46, st.RAIL + 1.475, "tactile", 0)
            P.b(I, (u + v) / 2 - .18, (u + v) / 2 + .18, y0 + 4.8, y0 + 5.2, st.RAIL + 1.4, z2, "panel_white", .02)
            for q in (u + .9, v - .9):
                P.b(I, q - .09, q + .09, y0 + 1, y0 + 9, z2 - 1.1, z2 - 1.02, "lit_cool", 0)


def canopy_south(P, r, rng, c):
    """Low white roofs over the taxi and bus ranks: round heads with a small glass pyramid."""
    x0, y0, x1, y1 = c.g.bounds
    z = 4.0
    P.m.poly(np.asarray(r), z + .35, "panel_white")
    P.m.poly(np.asarray(r), z, "room_white", up=False)
    for f, L in edges(r):
        P.b(f, 0, L, -.2, 0, z, z + .4, "panel_white", .01)
    for x in np.arange(x0 + 5, x1 - 3, 9.0):
        for y in np.arange(y0 + 3.5, y1 - 2, 8.0):
            if not c.g.contains(shapely.Point(x, y).buffer(1.6)):
                continue
            P.m.lathe(I.at(x, y), [(.26, 0), (.2, .1), (.19, 3.2), (.5, 3.7), (1.3, 4.0)], "panel_white", 24)
            q = np.array([[x - 1.1, y - 1.1], [x + 1.1, y - 1.1], [x + 1.1, y + 1.1], [x - 1.1, y + 1.1]])
            for u, v in zip(q, np.roll(q, -1, 0)):
                P.g.quads(np.array([[[*u, z + .36], [*v, z + .36], [x, y, z + 1.7], [x, y, z + 1.7]]]), "glass_sky")
                P.m.tube([[*u, z + .36], [x, y, z + 1.7]], .035, "panel_white", 5)
            P.b(I, x + 2.4, x + 3.4, y - .12, y + .12, z - .03, z, "lit_white", 0)


CUSTOM = {33: wbg, 35: wbg, 43: malibu, 29: malibu, 36: dome, 37: qvc, 167: plena, 217: techno, 210: techno, 213: plaza_hall, 60: apa, 66: otani, 65: podium, 61: francs, 27: aeon_annex, 53: messe, 55: congress, 19: event_hall,
          172: station, 170: canopy_south, 171: canopy_south, 42: canopy_south}


# ------------------------------------------------------------------ all others
def ordinary(P, i, r, rng, c, near):
    """Block by type; `near` ones are seen from the driver's seat."""
    kind, mat, glass = c.kind
    h, n = c.h, c.n
    names = c.names
    title = NAME.get(i, "")
    k = 0
    f0 = main_face(r)[0]
    for f, L in edges(r):
        op = c.open(f, L)
        if L < 1.8 or op < 2.5:
            P.m.face(f, 0, L, 0, h, 0, mat)
            continue
        if kind == "retail":
            fl = min(5.0, h)
            if near and op > 6:
                m = max(int(round(L / 12)), 1)
                for j in range(m):
                    t = names[k % len(names)][:12] if names else ""
                    k += 1
                    shopfront(P, f, j * L / m, (j + 1) * L / m, fl, rng, t, size=min(.6, (L / m - 1.4) / max(len(t) * .8, 1)), kind=("goods", "fashion", "sweets")[k % 3], fascia=(mat, "panel_grey", "panel_white")[k % 3], ink=("sign_white", "cloth_a", "black")[k % 3], pier=mat, bay=3.0)
            else:
                P.m.face(f, 0, L, 0, 1.0, 0, "concrete")
                coarse(P, f, 0, L, 1.0, fl, 1, rng, mat, "glass_grey", .1, lit=.9)
            if h > fl + 1:
                joints(P, f, 0, L, fl, h, mat, 3.6, 1.3) if near else P.m.face(f, 0, L, fl, h, 0, mat)
                for s in np.arange(6, L - 5, 13.0):                         # big windows and lit boards
                    q = rng.random()
                    if h - fl > 6 and q < .55 and not (title and abs(s - L / 2) < max(len(title), 6) * 1.1):
                        P.m.quads(f.p([[[s - 3.4, .01, fl + 1.4], [s + 3.4, .01, fl + 1.4], [s + 3.4, .01, h - 1.6], [s - 3.4, .01, h - 1.6]]]), "lit_dim" if q < .4 else "room_dark")
                        glazing(P, f, s - 3.4, s + 3.4, fl + 1.4, h - 1.6, d=.1, cols=4, rows=[a / max(n - 1, 1) for a in range(1, max(n - 1, 1))], frame="alu", glass="glass_grey", rng=rng)
                    elif names and near and q < .85:
                        t = names[(k + int(s)) % len(names)][:10]
                        bg, fg = [("sign_white", "cloth_b"), ("cloth_b", "sign_white"), ("cloth_a", "sign_white"), ("sign_yellow", "black")][rng.integers(4)]
                        size = min(1.1, 6.0 / max(sum(1 if ord(a) > 0x2fff else .62 for a in t), 1))
                        sign(P, f, s, (fl + h) / 2, t, size, fg, HEAVY, d=.16, back=bg)
        elif kind == "park":
            for j, (a, b) in enumerate(floors(0, h, n or max(int(h / 3), 1))):
                P.b(f, 0, L, -.25, 0, a if j else 0, a + 1.1, mat, .01)
                cells(P, f, .1, L - .1, a + .2, b - .05, -.3, rng, .9, depth=10, w=8, lamps=("lit_cool",))
                x = np.linspace(.3, L - .3, max(int(L / 8), 1) + 1)
                P.bb(f, np.c_[x - .3, np.full(len(x), -.6), np.full(len(x), a)], np.c_[x + .3, np.full(len(x), -.05), np.full(len(x), b)], "concrete", 0)
        else:
            fl = 5.0 if h > 14 else 0.0
            if fl:
                if near and op > 5:
                    lobby(P, f, 0, L, fl, rng, pier=mat, kind="food" if kind == "punch" else "shop")
                else:
                    coarse(P, f, 0, L, 0, fl, 1, rng, mat, "glass_grey", .2, lit=.8)
            m = max(n - (1 if fl else 0), 1)
            if not near and c.far:
                coarse(P, f, 0, L, fl, h, m, rng, mat, "glass_ink", .45, warm=kind in ("punch", "flat"))
            elif kind == "ribbon":
                ribbon(P, f, 0, L, fl, h, m, rng, mat, glass, real=1 if near else 0)
            elif kind == "glass":
                sheer(P, f, 0, L, fl, h, m, rng, glass, mat)
            elif kind == "flat":                                          # flats: balconies along the long sides
                gz.lite(P, f, L, fl, h, m, rng, mat, False)
                if L > 9:
                    for a, b in floors(fl, h, m):
                        P.b(f, .2, L - .2, 0, 1.3, a - .1, a + .08, mat, 0)
                        P.b(f, .2, L - .2, 1.22, 1.3, a + .08, a + 1.15, "panel_cream", 0)
                        x = np.linspace(.2, L - .2, max(int(L / 6), 1) + 1)
                        P.bb(f, np.c_[x - .06, np.zeros(len(x)), np.full(len(x), a)], np.c_[x + .06, np.full(len(x), 1.28), np.full(len(x), b - .1)], mat, 0)
            else:
                gz.lite(P, f, L, fl, h, m, rng, mat, False)
                P.b(f, 0, L, -.05, .18, fl, fl + .35, mat, .01)
    if near or not c.far:
        top(P, r, h, rng, mat, 1.0 if h > 8 else .5, 1.0 if c.g.area > 150 and h > 6 else 0)
    else:
        P.m.poly(np.asarray(r), h, "concrete")
    if h > 90:
        beacon(P, *np.mean(r, 0), h)
    if i == 123:
        f, L = main_face(r)
        for g, s in ((f, L / 2), (max(edges(r), key=lambda q: q[1] * (q[0].n[0] < -.6))[0], 6)):
            sign(P, g, s, h - 2.0, "ÆON", 2.6, "sign_pink", LATIN_SANS, d=.2)
    elif i == 189:
        for f, L in edges(r):
            if c.open(f, L) > 5:
                tower_sign(P, f, 1.2, 9, "aune幕張", "panel_brown", "sign_white", font=HEAVY, size=1.6)
                sign(P, f, L / 2, h - 2.4, "aune", 2.6, "sign_white", LATIN_SANS, d=.1)
    elif i == 40:
        f, L = main_face(r)
        sign(P, f, L / 2, h - .2, "P", 2.4, "sign_white", HEAVY, d=.2, back="sign_blue_panel")
    elif title and h > 8:
        done = 0
        for f, L in sorted(edges(r), key=lambda q: -q[1]):
            if c.open(f, L) > 6 and done < 3 and L > len(title) * 1.2:
                sign(P, f, L / 2, h - 1.6, title, min(1.8, L / len(title) * .9), "sign_white" if mat not in ("panel_white", "panel_cream") else "cloth_b", HEAVY if ord(title[0]) > 0x2fff else LATIN_SANS, d=.12)
                done += 1
    elif near and names and h > 30 and kind in ("ribbon", "punch"):
        f, L = max(edges(r), key=lambda q: q[1] * (c.open(*q) > 8))
        t = names[0][:14]
        sign(P, f, L / 2, h - .3, t, min(1.7, L / max(len(t), 1) * .8), "sign_white", HEAVY, d=.15)


# ------------------------------------------------------------------ interface
_prep = {}


def prepare(site):
    if "tree" in _prep:
        return _prep
    B = site["buildings"]
    G = [shapely.Polygon(b["ring"]).buffer(0) for b in B]
    skip = set()
    tree = shapely.STRtree(G)
    for i, g in enumerate(G):                                             # outlines inside others, and sheds in the road
        if g.area < 6:
            skip.add(i)
        for j in tree.query(g):
            if j != i and G[j].area > g.area and G[j].intersection(g).area > .6 * g.area and B[j].get("cls") != "roof":
                skip.add(i)
    skip -= {i for i in CUSTOM}
    G = [g if i not in skip else shapely.Point(1e4, 1e4 + i).buffer(.1) for i, g in enumerate(G)]
    _prep.update(tree=shapely.STRtree(G), G=G, skip=skip)
    return _prep


def walls(site):
    """Outlines a car cannot drive through."""
    q = prepare(site)
    return [g for i, g in enumerate(q["G"]) if i not in q["skip"] and site["buildings"][i].get("cls") != "roof" and i not in (170, 171, 42)]


def distance(g):
    return g.distance(MAIN)


def jobs(site):
    q = prepare(site)
    ids = [i for i in range(len(site["buildings"])) if i not in q["skip"]]
    own = [i for i in ids if i in CUSTOM or (distance(q["G"][i]) < MID and q["G"][i].area > 400)]
    s = set(own)
    return own, [i for i in ids if i not in s]


def build(site, only=None):
    """Yields finished parts."""
    B, q = site["buildings"], prepare(site)
    tree, G, skip = q["tree"], q["G"], q["skip"]
    own = set(jobs(site)[0])
    far = {}
    for i, b in enumerate(B):
        if i in skip or (only is not None and i not in only):
            continue
        r = np.array(orient(max(parts(G[i], .1), key=lambda p: p.area)).exterior.coords)[:-1]
        rng = rng_of("mihama", i)
        d = distance(G[i])
        area = G[i].area
        h, n = H.get(i, (None, None))
        if h is None:
            n = b["f"]
            h = b["h"] or (n * 3.9 + 1.5 if n else 14 if area > 1500 else 9 if area > 300 else 4.5 if area > 60 else 3.2)
        n = int(b["f"] or n or max(round(h / 3.9), 1))
        kind = KIND.get(i)
        if kind is None:
            if b.get("cls") == "apartments":
                kind = ("flat", ["tile_white", "tile_brown", "panel_cream"][rng.integers(3)], "")
            elif area > 1200 and h < 20:
                kind = ("retail", ["panel_cream", "panel_silver", "panel_white"][rng.integers(3)], "")
            else:
                kind = ("ribbon" if h > 9 else "punch", ["panel_white", "panel_cream", "tile_white", "panel_grey", "panel_sand"][rng.integers(5)], ["glass_grey", "glass_sky", "glass_ink"][rng.integers(3)])

        def open_(f, L, i=i):
            return min(clear(tree, G, i, f.p([L * t, 0, 0])[:2], f.n[:2]) for t in (.2, .5, .8))
        c = SimpleNamespace(i=i, g=G[i], h=h, n=n, kind=kind, names=names_in(site, b["ring"], 24) if d < MID else [], open=open_, site=site, far=d > MID)
        mid = np.array(b["ring"]).mean(0)                                # the same squares as in assets.plan(): one job makes a whole square
        key = f"b{i:04d}" if i in own else f"far_{int(mid[0] // 120)}_{int(mid[1] // 120)}"
        P = Part(key) if i in own else far.setdefault(key, Part(key))
        if i in CUSTOM:
            CUSTOM[i](P, r, rng, c)
        elif b.get("cls") == "roof":
            canopy_south(P, r, rng, c)
        else:
            ordinary(P, i, r, rng, c, d < NEAR or i in CLOSE)
        if i in own:
            yield P.done(), "hero" if d < NEAR else "far"
    for P in far.values():
        yield P.done(), "far"
