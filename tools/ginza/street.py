"""Carriageway, footways and street furniture. Props are separate meshes placed by a list so Unreal can instance them."""
import math

import numpy as np
import shapely

from facade import HEAVY, LATIN_SANS, SANS, SERIF, Part, glazing, letters, loft, rng_of
from kit import Frame, Mesh, arc, put_text, sweep

KERB = .15
HALF = 7.5                              # Chuo-dori carriageway half width
HX0, HX1 = -11.6, 13.4                  # Harumi-dori carriageway edges
MATSUYA, MIYUKI = (116.6, 124.2), (-137.3, -129.9)
BACK = {1: 47.9, -1: -61.8}
X = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))


def block(x0, x1, y0, y1, r):
    """Rounded footway outline; r = corner radii (x0y0, x1y0, x1y1, x0y1)."""
    o = []
    for (cx, cy), a, q in zip(((x0, y0), (x1, y0), (x1, y1), (x0, y1)), (180, 270, 0, 90), r):
        c = (cx + (q if cx == x0 else -q), cy + (q if cy == y0 else -q))
        o.append(arc(c, q, a, a + 90, max(int(q * 3), 3)))
    return np.vstack(o)


BLOCKS = {
    "ne_n": block(HX1, MATSUYA[0], HALF, BACK[1], (6.5, 3, 2, 3)),
    "ne_s": block(HX1, MATSUYA[0], BACK[-1], -HALF, (3, 2, 3, 6.5)),
    "sw_n": block(MIYUKI[1], HX0, HALF, BACK[1], (3, 6.5, 3, 2)),
    "sw_s": block(MIYUKI[1], HX0, BACK[-1], -HALF, (2, 3, 6.5, 3)),
    "e_n": block(MATSUYA[1], 420, HALF, 120, (3, 1, 1, 2)), "e_s": block(MATSUYA[1], 420, -120, -HALF, (2, 1, 1, 3)),
    "w_n": block(-420, MIYUKI[0], HALF, 120, (1, 3, 2, 1)), "w_s": block(-420, MIYUKI[0], -120, -HALF, (1, 2, 3, 1)),
    "h_nw": block(-40, HX0, 54, 420, (2, 4, 1, 1)), "h_ne": block(HX1, 60, 54, 420, (4, 2, 1, 1)),
    "h_sw": block(-60, HX0, -420, -66, (1, 1, 4, 2)), "h_se": block(HX1, 60, -420, -66, (1, 1, 2, 4)),
}
STAIRS = [(31.05, 38.2, 7.98, 10.0, "A9", 1), (-35.95, -28.8, 7.32, 9.02, "A1", -1), (-36.15, -28.97, -10.45, -8.76, "A3", -1)]


def ground(site, rng):
    P = Part("street")
    m = P.m
    # carriageways: wide sheet, slightly crowned main road
    g = np.linspace(-HALF, HALF, 17)
    xs = np.r_[np.linspace(-430, -140, 12), np.linspace(-137, HX0, 22), np.linspace(HX0 + 2, HX1 - 2, 6), np.linspace(HX1, 124, 20), np.linspace(140, 430, 12)]

    def crown(x, y):
        w = np.clip(np.where((x > HX0 - 4) & (x < HX1 + 4), 0, np.minimum(np.abs(x - HX0 + 4), np.abs(x - HX1 - 4)) / 12), 0, 1)
        return .09 * (1 - (y / HALF) ** 2) * w
    A, B = np.meshgrid(xs, g, indexing="ij")
    V = np.stack((A, B, crown(A, B)), -1)
    m.quads(np.stack((V[:-1, :-1], V[1:, :-1], V[1:, 1:], V[:-1, 1:]), 2).reshape(-1, 4, 3), "asphalt")
    m.quads(np.array([[[HX0, y0, 0], [HX1, y0, 0], [HX1, y1, 0], [HX0, y1, 0]] for y0, y1 in ((HALF, 430), (-430, -HALF))]), "asphalt")
    m.quads(np.array([[[x0, y0, -.004], [x1, y0, -.004], [x1, y1, -.004], [x0, y1, -.004]] for x0, x1, y0, y1 in ((-430, HX0, HALF, 430), (HX1, 430, HALF, 430), (-430, HX0, -430, -HALF), (HX1, 430, -430, -HALF))]), "asphalt_new")
    for x0, x1, y0, y1 in ((-96, -71, .3, 3.5), (30, 58, -7.1, -4.0), (62, 66, -7.2, 7.2), (-58, -55.5, -7.2, 7.2)):       # trench repairs
        k = max(int((x1 - x0) / 3), 1)
        a, b = np.meshgrid(np.linspace(x0, x1, k + 1), np.linspace(y0, y1, 5), indexing="ij")
        v = np.stack((a, b, crown(a, b) + .004), -1)
        m.quads(np.stack((v[:-1, :-1], v[1:, :-1], v[1:, 1:], v[:-1, 1:]), 2).reshape(-1, 4, 3), "asphalt_new")

    def paint(x0, x1, y0, y1, mat="paint_white", n=1):
        for a, b in zip(np.linspace(x0, x1, n + 1)[:-1], np.linspace(x0, x1, n + 1)[1:]):
            c = np.array([[a, y0], [b, y0], [b, y1], [a, y1]])
            z = crown(c[:, 0], c[:, 1]) if abs(y0) < HALF and abs(y1) < HALF and not (HX0 < a < HX1) else np.zeros(4)
            m.quads(np.c_[c, z + .007][None], mat)
    # markings
    for s0, s1 in ((-430, -23.5), (25.0, 430)):
        paint(s0, s1, -.09, .09, n=60)
    for y in (-3.75, 3.75):
        for x in np.arange(-425, 425, 10):
            if -52 < x < 47 and not (HX0 - 12 < x < HX1 + 12):
                continue
            if x + 5 < -52 or x > 47:
                if not any(a - 4 < x < b + 1 for a, b in (MATSUYA, MIYUKI)):
                    paint(x, x + 5, y - .075, y + .075, n=2)
        paint(-52, -23.5, y - .075, y + .075, n=4)
        paint(25, 47, y - .075, y + .075, n=4)
    paint(-23.9, -23.45, .1, HALF - .3)                                  # stop lines
    paint(24.9, 25.35, -HALF + .3, -.1)
    for y0, y1 in ((-20.4, -19.95), (19.95, 20.4)):
        paint(HX0 + .3, .8, y0, y1) if y0 < 0 else paint(1.0, HX1 - .3, y0, y1)
    for (x0, x1) in ((-20.6, -14.6), (16.2, 22.2)):                      # zebra across Chuo-dori
        for y in np.arange(-HALF + .45, HALF - .6, .95):
            paint(x0, x1, y, y + .48, n=2)
    for y0, y1 in ((10.4, 16.8), (-16.8, -10.4)):
        for x in np.arange(HX0 + .5, HX1 - .5, .95):
            paint(x, x + .48, y0, y1)
    for x0, x1 in ((MATSUYA[0] - 4.6, MATSUYA[0] - 1.6), (MATSUYA[1] + 1.4, MATSUYA[1] + 4.4), (MIYUKI[0] - 4.4, MIYUKI[0] - 1.4), (MIYUKI[1] + 1.4, MIYUKI[1] + 4.4)):
        for y in np.arange(-HALF + .45, HALF - .6, .95):
            paint(x0, x1, y, y + .48)
    for y0, y1 in ((8.3, 11.3), (-11.3, -8.3)):
        for x0, x1 in (MATSUYA, MIYUKI):
            for x in np.arange(x0 + .35, x1 - .5, .95):
                paint(x, x + .48, y0, y1)
    for x in (-8.0, -4.6, 4.2, 7.8, 11):                                 # Harumi-dori lanes
        for s in (1, -1):
            if (x < 1) != (s < 0) and False:
                continue
            for y in np.arange(22, 400, 10):
                paint(x - .07, x + .07, *sorted((s * y, s * (y + 5))))
    for s in (1, -1):
        paint(.82, 1.0, *sorted((s * 20.4, s * 420)), n=1)

    def arrow(x, y, d, left=False):
        """Straight-on arrow, 5 m, with an optional left branch."""
        p = [[-2.5, -.08], [.9, -.08], [.9, -.26], [2.5, 0], [.9, .26], [.9, .08], [-2.5, .08]]
        q = np.array(p) * [d, d] + [x, y]
        zs = [q[:, 0], q[:, 1]]
        m.poly(np.c_[zs[0], zs[1]], crown(q[:, 0], q[:, 1]) + .008, "paint_white")
        if left:
            p = [[-1.3, .08], [-1.3, .55], [-1.75, .55], [-1.0, 1.05], [-.25, .55], [-.7, .55], [-.7, .08]]
            q = np.array(p) * [d, d] + [x, y]
            m.poly(q, crown(q[:, 0], q[:, 1]) + .008, "paint_white")
    for x in (-34, -47):
        arrow(x, 5.5, 1, True), arrow(x, 1.9, 1)
    for x in (36, 46):
        arrow(x, -5.5, -1, True), arrow(x, -1.9, -1)
    for x, y, d in ((-78, 1.9, 1), (-78, 5.5, 1), (84, -1.9, -1), (84, -5.5, -1)):    # 40 km/h
        f = Frame((x, y, .1), (0, -d, 0), (0, 0, 1), (d, 0, 0))
        q, n, t = _flat_text("40", HEAVY, 1.05)
        q = q * [1, 1, 3.4]
        z = crown(np.array([x]), np.array([y]))[0]
        m.add(f.p(q) * [1, 1, 0] + [0, 0, z + .009], np.tile([0, 0, 1.0], (len(q), 1)), fix(f.p(q), t), "paint_yellow")
    # footways
    holes = [shapely.box(a, c, b, d) for a, b, c, d, *_ in STAIRS]
    for name, ring in BLOCKS.items():
        hs = [np.array(h.exterior.coords)[:-1] for h in holes if shapely.Polygon(ring).contains(h)]
        m.poly(ring, KERB - .03 if name[:2] in ("ne", "sw") else KERB, "paver_light", holes=hs)
        kerbs(P, ring, rng, fine=name[:2] in ("ne", "sw"))
    slabs(P, site, holes, rng)
    for x in np.arange(-125, 115, 19.5):                                 # gutters, gratings, covers
        for s in (1, -1):
            if HX0 - 8 < x < HX1 + 8:
                continue
            P.b(X, x, x + .9, s * (HALF - .06), s * (HALF - .4), -.02, .008, "iron", .003)
            for k in range(9):
                P.b(X, x + .06 + k * .09, x + .1 + k * .09, s * (HALF - .1), s * (HALF - .36), .006, .012, "iron", .002)
    for s in (1, -1):
        for x0, x1 in ((-129, HX0 - 6), (HX1 + 6, 115)):
            v = []
            for a in np.arange(x0, x1, 4.0):
                b = min(a + 4, x1)
                v.append([[a, s * (HALF - .5), .012], [b, s * (HALF - .5), .012], [b, s * HALF, .006], [a, s * HALF, .006]][::s])
            m.quads(np.array(v), "gutter")
    for x, y in ((-88, 5.2), (-61, 1.7), (-41, -5.1), (-9, 3), (3, -5.5), (28, 1.9), (47, -2.2), (71, 5.4), (95, -5.6), (-112, -1.8), (9, 12), (-6, -13)):
        z = float(crown(np.array([float(x)]), np.array([float(y)]))[0])
        f = Frame((x, y, z), (1, 0, 0), (0, 1, 0))
        m.lathe(f, [(.33, 0), (.33, .012), (.305, .012), (.3, .006), (.29, .012), (.0001, .012)], "iron", 40, 20)
        q = [(r * math.cos(a), r * math.sin(a)) for r in (.07, .14, .21, .26) for a in np.linspace(0, 6.283, int(r * 80))[:-1]]
        q = np.array(q)
        P.bb(f, np.c_[q - .014, np.full(len(q), .008)], np.c_[q + .014, np.full(len(q), .018)], "iron", .003)
    return P.done()


def _flat_text(s, font, size):
    from kit import text
    q, n, t = text(s, font, size, depth=.002)
    k = n[t[:, 0], 1] > .5
    return q, n, t[k]


def fix(w, t):
    g = np.cross(w[t[:, 1]] - w[t[:, 0]], w[t[:, 2]] - w[t[:, 0]])[:, 2] < 0
    t = t.copy()
    t[g] = t[g][:, ::-1]
    return t


def kerbs(P, ring, rng, fine):
    r = np.asarray(ring)
    n = len(r)
    for i in range(n):
        a, b = r[i], r[(i + 1) % n]
        L = float(np.hypot(*(b - a)))
        if L < .02:
            continue
        f = Frame((*a, 0), (*(b - a), 0))
        k = max(int(round(L / 1.0)), 1) if fine else max(int(L / 6), 1)
        x = np.linspace(0, L, k + 1)
        lo = np.c_[x[:-1] + .004, np.full(k, -.18), np.full(k, -.1)]
        hi = np.c_[x[1:] - .004 + (0.012 if L < 1 else 0), np.full(k, .0), np.full(k, KERB)]
        P.bb(f, lo, hi, "kerb", .018)
        mid = (a + b) / 2
        if fine and L > 5 and abs(abs(mid[1]) - HALF) < .5:              # yellow no-stopping paint near the crossing
            for q in np.arange(.5, L, 2.0):
                w = f.p([q, 0, 0])
                if min(abs(w[0] - HX0), abs(w[0] - HX1)) < 40:
                    P.b(f, q, q + 1.0, -.17, .003, .02, KERB + .003, "paint_yellow", .016)


def slabs(P, site, holes, rng):
    """Granite flags, one by one, along the main streets."""
    B = [shapely.Polygon(b["ring"]).buffer(0) for b in site["buildings"]]
    B = [b for b in B if b.bounds[0] < 130 and b.bounds[2] > -140 and b.bounds[1] < 40 and b.bounds[3] > -40 and b.area > 60]
    solid = shapely.unary_union([b.buffer(-.02) for b in B] + holes + [shapely.box(-37.6, 14.5, -18.3, 29.1)])
    shapely.prepare(solid)
    lo, hi, mats = [], [], []
    w, h = .6, .4
    for name in ("ne_n", "ne_s", "sw_n", "sw_s"):
        inner = shapely.Polygon(BLOCKS[name]).buffer(-.185)
        shapely.prepare(inner)
        x0, y0, x1, y1 = inner.bounds
        s = 1 if y1 > 0 else -1
        strips = [(x0, x1, *sorted((s * 7.6, s * 14.6)))]
        hx = (x0, x0 + 12) if x0 > 0 else (x1 - 12, x1)
        strips.append((*hx, *sorted((s * 14.6, s * 34))))
        for a, b, c, d in strips:
            gx, gy = np.meshgrid(np.arange(a, b, w), np.arange(c, d, h), indexing="ij")
            row = np.arange(gx.shape[1])[None] % 2
            gx = gx + row * w / 2
            cx, cy = gx.ravel() + w / 2, gy.ravel() + h / 2
            q = shapely.box(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)
            k = shapely.contains(inner, q) & ~shapely.intersects(solid, q)
            cx, cy = cx[k], cy[k]
            z = KERB + rng.normal(0, .0011, len(cx))
            lo.append(np.c_[cx - w / 2 + .003, cy - h / 2 + .003, z - .04])
            hi.append(np.c_[cx + w / 2 - .003, cy + h / 2 - .003, z])
            v = np.abs(cy)
            u = rng.random(len(cx))
            band = (np.floor(cx / 4.8) % 2 == 0) & (np.abs((v - 11.2)) < 1.0)
            mats.append(np.where(band, np.where(u < .7, 2, 1), np.where(u < .16, 1, 0)))
    lo, hi, mats = np.vstack(lo), np.vstack(hi), np.hstack(mats)
    for i, n in enumerate(("paver_light", "paver_mid", "paver_dark")):
        P.bb(X, lo[mats == i], hi[mats == i], n, .004)
    # guidance blocks
    T, D = [], []
    for s in (1, -1):
        for x0, x1 in ((-128, -17.5), (19.5, 115)):
            for x in np.arange(x0, x1, .3):
                T.append((x, s * 11.9))
    for x0, y0, nx, ny in ((-20.4, 8.1, 19, 2), (16.4, 8.1, 19, 2), (-20.4, -8.7, 19, 2), (16.4, -8.7, 19, 2)):
        for i in range(nx):
            for j in range(ny):
                D.append((x0 + i * .3, y0 + j * .3))
    T, D = np.array(T), np.array(D)
    T = T[~shapely.intersects(solid, shapely.points(T))]
    for q in (T, D):
        P.bb(X, np.c_[q + .002, np.full(len(q), KERB - .02)], np.c_[q + .298, np.full(len(q), KERB + .004)], "tactile", .002)
    for k in range(4):
        P.bb(X, np.c_[T[:, 0] + .02, T[:, 1] + .03 + k * .073, np.full(len(T), KERB)], np.c_[T[:, 0] + .28, T[:, 1] + .06 + k * .073, np.full(len(T), KERB + .009)], "tactile", .006)
    for i in range(5):
        for j in range(5):
            P.bb(X, np.c_[D[:, 0] + .02 + i * .056, D[:, 1] + .02 + j * .056, np.full(len(D), KERB)], np.c_[D[:, 0] + .052 + i * .056, D[:, 1] + .052 + j * .056, np.full(len(D), KERB + .009)], "tactile", .012)


# ---------------------------------------------------------------------- props
def tree(name, seed, H=7.6, R=1.9, base=2.4, leaves=15000):
    """Katsura: straight stem, upright egg-shaped crown. Branches grow towards free space."""
    from scipy.spatial import cKDTree
    rng = rng_of("tree", seed)
    P = Part(name)
    n = 900
    a, u, k = rng.uniform(0, 6.283, n), rng.random(n) ** .5, rng.random(n)
    z = base + (H - base) * k
    prof = np.sin(np.clip(k * .93 + .07, 0, 1) ** .72 * np.pi) ** .62
    A = np.c_[u * R * prof * np.cos(a), u * R * prof * np.sin(a), z]
    pts = [np.array([0, 0, .0])]
    par = [-1]
    lean = rng.normal(0, .02, 2)
    while pts[-1][2] < base + (H - base) * .62:
        q = pts[-1] + np.array([lean[0] + rng.normal(0, .012), lean[1] + rng.normal(0, .012), .2])
        par.append(len(pts) - 1)
        pts.append(q)
    alive = np.ones(n, bool)
    for _ in range(70):
        T = cKDTree(np.array(pts))
        d, i = T.query(A[alive])
        w = np.where(alive)[0]
        alive[w[d < .22]] = False
        ok = (d >= .22) & (d < 1.5)
        if not ok.any():
            break
        grow = {}
        for j, idx in zip(w[ok], i[ok]):
            v = A[j] - pts[idx]
            grow.setdefault(idx, []).append(v / np.linalg.norm(v))
        for idx, vs in grow.items():
            if pts[idx][2] < base - .2:
                continue
            v = np.mean(vs, 0) + [0, 0, .18] + rng.normal(0, .12, 3)
            v /= np.linalg.norm(v)
            par.append(idx)
            pts.append(pts[idx] + v * .13)
    pts, par = np.array(pts), np.array(par)
    kids = [[] for _ in pts]
    for i, p in enumerate(par):
        if p >= 0:
            kids[p].append(i)
    rad = np.zeros(len(pts))
    for i in range(len(pts) - 1, -1, -1):
        rad[i] = .0045 if not kids[i] else sum(rad[k] ** 2.35 for k in kids[i]) ** (1 / 2.35)
    rad = np.minimum(rad * 1.0, .115)
    done = set()
    for s in range(len(pts)):                                             # one tube per run of branches
        for c in kids[s] if s == 0 or len(kids[s]) > 1 else []:
            run = [s, c]
            while len(kids[run[-1]]) == 1:
                run.append(kids[run[-1]][0])
            r = rad[run].copy()
            r[0] = min(r[0], r[1] * 1.25)
            if s == 0:
                r[0] = r[1] * 1.45
            P.m.tube(pts[run], r, "bark", 10 if r.max() > .03 else 5 if r.max() > .01 else 4, caps=False)
    # leaves in small sprays on the thin wood
    thin = np.where(rad < .012)[0]
    i = thin[rng.integers(0, len(thin), leaves)]
    c = pts[i] + rng.normal(0, .085, (leaves, 3))
    out = c - np.c_[np.zeros((leaves, 2)), np.full(leaves, base + 1.6)]
    out /= np.linalg.norm(out, axis=1)[:, None]
    nrm = out * .55 + np.array([0, 0, .7]) + rng.normal(0, .42, (leaves, 3))
    nrm /= np.linalg.norm(nrm, axis=1)[:, None]
    t = np.cross(nrm, rng.normal(0, 1, (leaves, 3)))
    t /= np.linalg.norm(t, axis=1)[:, None]
    b = np.cross(nrm, t)
    s = rng.uniform(.034, .056, leaves)[:, None]
    shape = np.array([[0, -.85, 0], [.62, -.98, .16], [1.0, -.3, .26], [.72, .5, .18], [0, 1.15, -.05], [-.72, .5, .18], [-1.0, -.3, .26], [-.62, -.98, .16]])
    v = np.stack([c + s * (t * p[0] + b * p[1] + nrm * p[2]) for p in shape], 1)
    f = np.array([[0, 1, 2], [0, 2, 3], [0, 3, 4], [0, 4, 5], [0, 5, 6], [0, 6, 7]])
    tr = (f[None] + (np.arange(leaves) * 8)[:, None, None]).reshape(-1, 3)
    vn = nrm * .5 + out * .7
    P.m.add(v.reshape(-1, 3), np.repeat(vn / np.linalg.norm(vn, axis=1)[:, None], 8, 0), tr, "leaf", np.tile(shape[:, :2], (leaves, 1)))
    return P.done()


def tree_pit():
    P = Part("tree_pit")
    f = X
    P.m.lathe(f, [(.86, -.02), (.86, .012), (.7, .014), (.7, -.02)], "granite_dark", 40)
    P.m.lathe(f, [(.7, .002), (.0001, .002)], "soil", 32)
    rng = rng_of("pit")
    a, r = rng.uniform(0, 6.28, 260), .68 * rng.random(260) ** .5
    q = np.c_[r * np.cos(a), r * np.sin(a)]
    s = rng.uniform(.02, .045, (260, 1))
    P.bb(f, np.c_[q - s, np.zeros(260)], np.c_[q + s, rng.uniform(.012, .03, 260)], "granite_light", .012)
    return P.done()


def lamp():
    """Slim twin-lantern post along the footway edge."""
    P = Part("lamp")
    f = X
    P.m.lathe(f, [(.16, 0), (.16, .05), (.12, .08), (.105, .5), (.08, .56), (.062, .62), (.055, 3.2), (.045, 5.6), (.045, 5.62), (.06, 5.66), (.06, 5.72), (.0001, 5.74)], "pole", 20)
    P.m.lathe(f, [(.075, 2.95), (.085, 3.0), (.085, 3.06), (.075, 3.1)], "pole", 20)
    for d in (-1, 1):
        P.m.tube(f.p([[0, 0, 5.2], [0, d * .3, 5.36], [0, d * .62, 5.4], [0, d * .8, 5.36]]), [.028, .026, .022, .02], "pole", 10)
        g = f.at(0, d * .8, 4.55)
        P.m.lathe(g, [(.0001, .02), (.085, .02), (.1, .04), (.1, .1)], "pole", 20)
        P.m.lathe(g, [(.095, .1), (.125, .4), (.125, .62), (.1, .68)], "lamp_warm", 20)
        P.m.lathe(g, [(.14, .66), (.15, .7), (.11, .76), (.04, .82), (.02, .9), (.0001, .91)], "pole", 20)
        for a in np.linspace(0, 6.283, 7)[:-1]:
            c, s = math.cos(a), math.sin(a)
            P.m.tube(g.p([[.1 * c, .1 * s, .08], [.131 * c, .131 * s, .4], [.131 * c, .131 * s, .62], [.11 * c, .11 * s, .7]]), .006, "pole", 6)
    P.b(f, -.2, .2, -.012, .012, 3.35, 4.25, "cloth_b", .004)           # banner
    P.b(f, -.24, .24, -.014, .014, 4.25, 4.28, "pole", .005)
    for d in (1, -1):
        g = Frame((0, d * .013, 3.8), (-d, 0, 0))
        put_text(P.m, g, "銀座", SERIF, .3, "cloth_d", depth=.004, vertical=True)
    return P.done()


def signal(ped=False, arrow=False):
    """LED signal head; each lens is its own material slot so the game can switch it."""
    P = Part("signal_ped" if ped else "signal_car")
    f = Frame((0, 0, 0), (1, 0, 0))
    if ped:
        P.b(f, -.19, .19, -.09, .09, -.4, .4, "paint_grey", .02)
        for z, k in ((.19, "sig_ped_red"), (-.19, "sig_ped_green")):
            P.b(f, -.15, .15, .085, .1, z - .15, z + .15, "black", .01)
            g = f.at(0, .102, z)
            P.m.lathe(Frame(g.o + g.up * .085, g.t, -g.up, g.n), [(.024, .0), (.0001, .0)], k, 16)
            for a, b, c, d in ((-.03, .03, -.04, .055), (-.028, -.004, -.12, -.03), (.004, .028, -.12, -.03), (-.048, -.032, -.03, .05), (.032, .048, -.03, .05)):
                P.b(g, a + (.02 if k.endswith("green") and c < -.1 and a < 0 else 0) - (.03 if k.endswith("green") and c < -.1 and a < 0 else 0), b, 0, .003, c, d, k, .001)
            P.b(f, -.17, .17, .09, .24, z + .155, z + .165, "paint_grey", .003)
        return P.done()
    P.b(f, -.62, .62, -.06, .05, -.2, .2, "paint_grey", .05)
    for i, k in enumerate(("sig_green", "sig_yellow", "sig_red")):       # seen from the road: green on the left
        g = f.at((i - 1) * .4, .05, 0)
        l = Frame(g.o, g.t, -g.up, g.n)
        P.m.lathe(l, [(.175, 0), (.175, .02), (.155, .022)], "black", 32)
        P.m.lathe(l, [(.155, .012), (.1, .02), (.0001, .024)], k, 32)
        a = np.radians(np.linspace(-20, 200, 20))
        for u, v in zip(a[:-1], a[1:]):
            q = np.array([[.17 * math.cos(u), .02, .17 * math.sin(u)], [.17 * math.cos(v), .02, .17 * math.sin(v)],
                          [.17 * math.cos(v), .2 + .06 * math.sin(v), .17 * math.sin(v)], [.17 * math.cos(u), .2 + .06 * math.sin(u), .17 * math.sin(u)]])
            P.m.quads(np.stack((g.p(q), g.p(q[::-1]))), "paint_grey")
    P.b(f, -.04, .04, -.12, -.05, -.12, .3, "galv", .01)
    return P.done()


def signal_pole(arm=4.6, plate="", name=""):
    """Mast with an arm over the carriageway along +x; the head hangs at x = arm."""
    P = Part("signal_pole" + ("_named" if plate else name))
    f = Frame((0, 0, 0), (1, 0, 0))
    P.m.lathe(X, [(.17, 0), (.17, .03), (.115, .06), (.11, .5), (.095, 5.4), (.08, 6.3), (.0001, 6.34)], "pole", 20)
    P.b(f, -.15, .15, .1, .32, 1.1, 1.75, "paint_grey", .02)
    P.m.tube(np.array([[0, 0, 5.75], [.5, 0, 5.95], [arm * .6, 0, 6.02], [arm + .7, 0, 6.02]]), [.05, .048, .042, .036], "pole", 12)
    P.m.tube(np.array([[0, 0, 5.1], [arm * .45, 0, 5.98]]), .022, "pole", 8)
    if plate:
        jp, en = plate
        P.b(f, arm - 3.1, arm - .85, .02, .045, 5.35, 5.88, "panel_white", .008)
        letters(P, f, arm - 1.97, 5.69, jp, .3, "car_blue", d=.047, font=SANS, depth=.003)
        letters(P, f, arm - 1.97, 5.45, en, .13, "car_blue", d=.047, font=LATIN_SANS, depth=.003)
    return P.done()


def bollard():
    P = Part("bollard")
    P.m.lathe(X, [(.075, 0), (.075, .02), (.055, .03), (.05, .66), (.06, .67), (.06, .7), (.05, .71), (.045, .76), (.025, .79), (.0001, .8)], "steel", 24)
    P.m.lathe(X, [(.0515, .52), (.0515, .57)], "sign_warm", 24)
    return P.done()


def cabinet():
    """Ground-mounted transformer box from the buried power lines."""
    P = Part("cabinet")
    f = Frame((0, 0, 0), (1, 0, 0))
    P.b(f, -.56, .56, -.24, .24, 0, .12, "concrete", .015)
    P.b(f, -.55, .55, -.225, .225, .12, 1.4, "panel_bronze", .02)
    P.b(f, -.58, .58, -.255, .255, 1.4, 1.46, "panel_bronze", .02)
    for d in (-1, 1):
        g = Frame((0, d * -.226, 0), (d, 0, 0))
        P.b(g, -.003, .003, 0, .004, .16, 1.36, "black", .001)
        for z in np.arange(.22, .5, .035):
            P.b(g, -.45, -.1, 0, .012, z, z + .015, "panel_bronze", .004)
        P.b(g, .06, .1, 0, .03, .75, .9, "steel", .008)
    return P.done()


def post_sign(kind):
    P = Part("sign_" + kind)
    f = Frame((0, 0, 0), (1, 0, 0))
    P.m.cyl(X, .038, 0, 3.0, "galv", 14)

    def disc(z, col, rim):
        g = Frame((0, -.05, z), f.t, -f.up, f.n)
        P.m.lathe(g, [(.3, 0), (.3, .004), (.0001, .004)], rim, 48)
        P.m.lathe(g, [(.25, .0055), (.0001, .0055)], col, 48)
        P.m.lathe(g, [(.0001, -.002), (.3, -.002), (.3, 0)], "galv", 48)
        return g
    if kind == "stop":                                                  # no stopping
        g = disc(2.62, "car_blue", "cloth_b")
        for a in (45, -45):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            q = Frame(g.o + f.n * .006, f.t * c + f.up * s, f.n, f.up * c - f.t * s)
            P.b(q, -.26, .26, 0, .001, -.025, .025, "cloth_b", .0003)
        P.b(f, -.2, .2, .05, .055, 2.0, 2.2, "panel_white", .002)
        letters(P, f, 0, 2.1, "8-20", .14, "car_blue", d=.056, font=LATIN_SANS, depth=.001)
    else:
        disc(2.62, "panel_white", "cloth_b")
        letters(P, f, 0, 2.62, "40", .27, "car_blue", d=.057, font=LATIN_SANS, depth=.001)
    return P.done()


def postbox():
    P = Part("postbox")
    f = Frame((0, 0, 0), (1, 0, 0))
    P.b(f, -.13, .13, -.12, .12, 0, .5, "red_post", .015)
    P.b(f, -.33, .33, -.24, .24, .5, 1.28, "red_post", .03)
    P.b(f, -.35, .35, -.26, .26, 1.28, 1.34, "red_post", .025)
    for x in (-.16, .16):
        P.b(f, x - .12, x + .12, .235, .26, 1.08, 1.17, "steel", .006)
        P.b(f, x - .1, x + .1, .258, .262, 1.105, 1.135, "black", .001)
    letters(P, f, 0, .86, "〒", .2, "panel_white", d=.241, font=HEAVY, depth=.003)
    return P.done()


def planter():
    P = Part("planter")
    f = Frame((0, 0, 0), (1, 0, 0))
    P.b(f, -.8, .8, -.28, .28, 0, .42, "granite_dark", .015)
    P.b(f, -.75, .75, -.23, .23, .4, .425, "soil", .003)
    rng = rng_of("planter")
    n = 1700
    c = np.c_[rng.uniform(-.74, .74, n), rng.uniform(-.24, .24, n), .43 + .24 * rng.random(n) ** .6]
    nrm = rng.normal(0, .6, (n, 3)) + [0, 0, .8]
    nrm /= np.linalg.norm(nrm, axis=1)[:, None]
    t = np.cross(nrm, rng.normal(0, 1, (n, 3)))
    t /= np.linalg.norm(t, axis=1)[:, None]
    b = np.cross(nrm, t)
    s = rng.uniform(.018, .034, n)[:, None]
    fl = rng.random(n) < .16
    for k, m in ((~fl, "hedge"), (fl & (np.arange(n) % 2 == 0), "cloth_d"), (fl & (np.arange(n) % 2 == 1), "sign_pink_matte")):
        q = np.stack([c - s * t * .6, c - s * b * .2 + s * nrm * .2, c + s * t * 1.2, c + s * b * .6 + s * nrm * .2], 1)[k]
        q[..., 2] += .06 if m != "hedge" else 0
        P.m.quads(q, m, n=np.repeat(nrm[k][:, None], 4, 1))
    return P.done()


def stairs(i, x0, x1, y0, y1, code, d):
    """Subway entrance: granite parapet, steps going down, glass canopy, station sign."""
    P = Part(f"subway_{i}")
    f = X
    L = x1 - x0
    w = .2
    for a, b, c, e in ((x0, x1, y0, y0 + w), (x0, x1, y1 - w, y1), ((x1 - w, x1) if d > 0 else (x0, x0 + w)) + (y0 + w, y1 - w)):
        P.b(f, a, b, c, e, -4.5, .15, "granite_dark", .01)
        n = max(int((b - a) / 1.1), 1) if b - a > 1 else 1
        for k in range(n):
            P.b(f, a + (b - a) * k / n + .003, a + (b - a) * (k + 1) / n - .003, c, e, .15, 1.12, "granite_light", .01)
        P.b(f, a - .02, b + .02, c - .02, e + .02, 1.12, 1.18, "granite_dark", .012)
    n = 25
    for k in range(n):                                                    # treads run down from the open end
        q = (x0 + .1 + k * .29) if d > 0 else (x1 - .1 - k * .29)
        z = .15 - .165 * (k + 1)
        P.b(f, q, q + d * .31, y0 + w, y1 - w, z - .3, z, "granite_light", .008)
        P.b(f, q + d * .02, q + d * .06, y0 + w + .05, y1 - w - .05, z - .001, z + .004, "tactile" if k in (0, 1) else "black", .002)
    for y in (y0 + w + .07, y1 - w - .07):
        P.m.tube([[x0 + (.1 if d > 0 else L - .1), y, 1.0], [x0 + (L * .97 if d > 0 else L * .03), y, 1.0 - 3.9]], .02, "steel", 10)
    for x in np.linspace(x0 + .15, x1 - .15, 4):
        for y in (y0 + .1, y1 - .1):
            P.b(f, x - .035, x + .035, y - .035, y + .035, 1.18, 2.75, "steel", .006)
    P.b(f, x0 - .35, x1 + .35, y0 - .25, y1 + .25, 2.75, 2.85, "steel", .012)
    P.g.quads(f.p([[[x0 - .3, y0 - .2, 2.92], [x1 + .3, y0 - .2, 2.92], [x1 + .3, y1 + .2, 2.92], [x0 - .3, y1 + .2, 2.92]]]), "glass_frost")
    for y in (y0 + .1, y1 - .1):
        for a, b in zip(np.linspace(x0 + .18, x1 - .18, 4)[:-1], np.linspace(x0 + .18, x1 - .18, 4)[1:]):
            P.g.quads(f.p([[[a, y, 1.25], [b, y, 1.25], [b, y, 2.6], [a, y, 2.6]]]), "glass_shop")
    P.b(f, x0 + .3, x1 - .3, (y0 + y1) / 2 - .06, (y0 + y1) / 2 + .06, 2.69, 2.75, "lit_white", .004)
    e = x0 - .34 if d > 0 else x1 + .34
    g = Frame((e, (y0 + y1) / 2, 0), (0, -d, 0))
    P.b(g, -.95, .95, -.05, .05, 2.86, 3.3, "sign_blue_panel", .01)
    letters(P, g, -.1, 3.13, "銀座駅", .25, "sign_white", d=.055, font=SANS, depth=.004)
    letters(P, g, -.1, 2.95, "Ginza Station", .11, "sign_white", d=.055, font=LATIN_SANS, depth=.004)
    P.b(g, .52, .88, .05, .058, 2.92, 3.24, "sign_yellow", .004)
    letters(P, g, .7, 3.08, code, .2, "black", d=.06, font=LATIN_SANS, depth=.004)
    return P.done()


def koban():
    P = Part("koban")
    f = Frame((-11.1, 24.0, .15), (1, 0, 0), (0, 1, 0))
    P.m.lathe(f, [(1.72, 0), (1.72, .9)], "granite_light", 40)
    P.g.lathe(f, [(1.68, .9), (1.68, 2.5)], "glass_shop", 40)
    for a in np.linspace(0, 6.283, 13)[:-1]:
        P.m.cyl(f.at(1.7 * math.cos(a), 1.7 * math.sin(a)), .03, .9, 2.5, "steel", 8)
    P.m.lathe(f, [(1.5, 2.45), (1.95, 2.5), (1.95, 2.95), (1.7, 3.05), (.9, 3.5), (.0001, 3.7)], "panel_bronze", 40, 30)
    P.m.lathe(f, [(1.5, .02), (.0001, .02)], "room_white", 32)
    P.m.lathe(f, [(.0001, 2.44), (1.5, 2.45)], "lit_white", 32)
    P.m.cyl(f, .5, 0, 2.4, "room_white", 20)
    for a in (-90, 0, 180):
        t = math.radians(a)
        n = np.array([math.cos(t), math.sin(t), 0])
        g = Frame(f.o + n * 1.96 + [0, 0, 2.72], np.cross([0, 0, 1], n))
        letters(P, g, 0, 0, "KOBAN", .2, "gold", d=0, font=LATIN_SANS, depth=.03)
    P.m.lathe(f.at(0, 0, 3.7), [(.07, 0), (.12, .1), (.1, .24), (.0001, .3)], "sign_red", 16)
    return P.done()


def furniture():
    """(prop, x, y, yaw degrees) for everything repeated."""
    o = []
    rng = rng_of("place")
    for s in (1, -1):
        y = s * (HALF + .95)
        k = 0
        for x0, x1 in ((-124, -27), (29, 111)):
            for x in np.arange(x0, x1, 9.0):
                if any(a - 2.6 < x < b + 2.6 and c < y + .8 and d > y - .8 for a, b, c, d, *_ in STAIRS):
                    continue
                o.append((f"tree_{(k * 7 + (s > 0)) % 3}", x, y, float(rng.uniform(0, 360)), float(rng.uniform(.9, 1.08))))
                o.append(("tree_pit", x, y, 0, 1))
                if k % 3 == 1:
                    o.append(("lamp", x + 4.5, s * (HALF + .5), 0, 1))
                elif k % 3 == 2:
                    o.append(("cabinet", x + 3.4, s * (HALF + .62), 0, 1))
                    o.append(("cabinet", x + 4.7, s * (HALF + .62), 0, 1))
                else:
                    o.append(("planter", x + 3.6, s * (HALF + .6), 0, 1))
                    o.append(("planter", x + 5.4, s * (HALF + .6), 0, 1))
                k += 1
        for x in (-22.6, -13.6, 15.4, 23.2):
            o.append(("bollard", x, s * (HALF + .45), 0, 1))
        for x in np.linspace(-20, -15.2, 4):
            o.append(("bollard", x, s * (HALF + .45), 0, 1))
        for x in np.linspace(16.8, 21.6, 4):
            o.append(("bollard", x, s * (HALF + .45), 0, 1))
    o += [("sign_stop", -98, HALF + .4, -90, 1), ("sign_speed", -70, HALF + .4, -90, 1), ("sign_stop", 98, -HALF - .4, 90, 1), ("sign_speed", 66, -HALF - .4, 90, 1),
          ("postbox", -50.2, HALF + .72, 180, 1), ("postbox", 58, -HALF - .72, 0, 1)]
    return o


def signals():
    """Poles and heads. phase: A = Chuo-dori, B = Harumi-dori, C = the two side streets' cross traffic on Chuo-dori."""
    o = []

    def mast(x, y, yaw, face, phase, arm=4.6, named=False):
        """yaw: direction of the arm; face: direction the lens looks."""
        o.append(dict(prop="signal_pole_named" if named else "signal_pole", x=x, y=y, z=KERB, yaw=yaw))
        a = math.radians(yaw)
        o.append(dict(prop="signal_car", x=x + arm * math.cos(a), y=y + arm * math.sin(a), z=KERB + 5.72, yaw=face, phase=phase))
    # yaw 0 of a head looks towards -y; looking towards -x is yaw -90
    mast(24.2, 8.2, -90, -90, "A", named=True)                           # facing traffic driving +x
    mast(-24.0, -8.2, 90, 90, "A", named=True)
    mast(14.2, 22.4, 180, 180, "B", 4.4) if False else None
    mast(-12.4, 21.6, 0, 0, "B", 4.6)
    mast(14.2, -21.6, 180, 180, "B", 4.6)
    mast(MATSUYA[1] + .8, 8.2, -90, -90, "C")
    mast(MATSUYA[0] - .8, -8.2, 90, 90, "C")
    mast(MIYUKI[1] + .8, 8.2, -90, -90, "D")
    mast(MIYUKI[0] - .8, -8.2, 90, 90, "D")
    for x, y, face, ph in ((-21.4, 8.0, 0, "B"), (-21.4, -8.0, 180, "B"), (23.0, 8.0, 0, "B"), (23.0, -8.0, 180, "B"),
                           (-12.2, 17.6, 90, "A"), (14.0, 17.6, -90, "A"), (-12.2, -17.6, 90, "A"), (14.0, -17.6, -90, "A")):
        o.append(dict(prop="ped_post", x=x, y=y, z=KERB, yaw=face))
        a = math.radians(face)
        o.append(dict(prop="signal_ped", x=x + .13 * math.sin(a), y=y - .13 * math.cos(a), z=KERB + 2.75, yaw=face, phase=ph))
    return o


def lights():
    """Night light sources: street lamps, floodlit clock tower, light spilling out of the shops. Lumens, metres."""
    o = []
    warm, white = [1, .82, .62], [1, .93, .84]
    for name, x, y, yaw, _ in furniture():
        if name == "lamp":
            for d in (-.8, .8):
                o.append(dict(kind="point", pos=[x, y + d, KERB + 4.98], color=warm, lumens=5200, radius=.12, reach=22))
    for s in (1, -1):
        for x0, x1 in ((-124, -21), (18, 111)):
            for x in np.arange(x0 + 3, x1, 7.0):
                if s > 0 and -40 < x < -17:                             # building site: dark
                    continue
                o.append(dict(kind="rect", pos=[float(x), s * 13.75, 3.6], dir=[0, -s * .8, -.6], color=white, lumens=6000, size=[5.5, .5], reach=16))
    ledge = np.array([[20.3, 41], [20.2, 35], [20.1, 29], [20.6, 23.9], [22.7, 20.0], [25.8, 16.9], [29.7, 14.8], [35, 14.05], [41, 13.95]])
    d = np.gradient(ledge, axis=0)
    for (x, y), (tx, ty) in zip(ledge, d / np.hypot(*d.T)[:, None]):     # Wako: floodlights standing off the first-floor ledge
        nx, ny = ty, -tx
        o.append(dict(kind="spot", pos=[float(x + nx * 2.0), float(y + ny * 2.0), 6.2], dir=[float(-nx * .3), float(-ny * .3), 1], color=[1, .85, .62], lumens=30000, angle=52, radius=.12, reach=38))
        o.append(dict(kind="rect", pos=[float(x + nx * 1.1), float(y + ny * 1.1), 5.2], dir=[float(-nx * .55), float(-ny * .55), -1], color=[1, .87, .66], lumens=4500, size=[2.4, .3], reach=12))
    for a in (0, 90, 180, 270):
        t = math.radians(a)
        o.append(dict(kind="spot", pos=[27.9 + 5.4 * math.cos(t), 22.0 + 5.4 * math.sin(t), 32.5], dir=[-math.cos(t) * .45, -math.sin(t) * .45, 1], color=[1, .88, .68], lumens=14000, angle=35, radius=.1, reach=22))
    for a, b, c, d, *_ in STAIRS:
        o.append(dict(kind="rect", pos=[(a + b) / 2, (c + d) / 2, 2.6], dir=[0, 0, -1], color=[.95, .98, 1], lumens=3000, size=[4.5, .15], reach=8))
    return o


# lens shown in each phase of the cycle; heads carry the phase they belong to
CYCLE = [("A", 38), ("Ay", 3), ("r", 3), ("B", 30), ("By", 3), ("r", 3)]


def lit(phase, ped, state):
    """Which lens of a head glows while the crossing is in `state`."""
    p = phase if phase in "AB" else "A"                                 # the side streets run with Harumi-dori
    if ped:
        return "sig_ped_green" if state == p else "sig_ped_red"
    return "sig_green" if state == p else "sig_yellow" if state == p + "y" else "sig_red"


def ped_post():
    P = Part("ped_post")
    P.m.lathe(X, [(.09, 0), (.09, .02), (.055, .04), (.05, 3.3), (.0001, 3.32)], "pole", 16)
    return P.done()


def props():
    yield tree("tree_0", 1)
    yield tree("tree_1", 2, 7.1, 1.75)
    yield tree("tree_2", 3, 8.2, 2.05)
    for f in (tree_pit, lamp, bollard, cabinet, postbox, planter, ped_post, koban):
        yield f()
    yield signal()
    yield signal(True)
    yield signal_pole()
    yield signal_pole(plate=("銀座四丁目", "Ginza 4"))
    yield post_sign("stop")
    yield post_sign("speed")
    for i, s in enumerate(STAIRS):
        yield stairs(i, *s)
