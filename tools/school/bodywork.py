"""What makes the outside of the school's car more than a painted skin: lamps with something in them, grilles, wheels, seals and small fittings.

A line that runs round a bend of the body is given as points on the metal and drawn in every projection it passes through, so the border between two
drawings does not cut it. The lamps sit on the corners and are drawn as seen across the corner (cars_hd.NOSE and STERN).
Axes as in car.py: x forward, y left, z up, metres.
"""
import math

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box

from shapes import local, put, root                                      # first: it finds the folders of the other modules
import cars_hd as H
from carlib import FRONT, REAR, SIDE, TOP, line, rbox, rpoly, smax, smin
from facade import HEAVY, LATIN_SANS, SANS
from kit import Frame, Mesh, put_text

NOSE, STERN = H.NOSE, H.STERN
LAYERS = [*H.LAYERS, "hole", "fog", "arch", "under", "led", "clear", "reflex", "frit"]
ARCH = .004                                                              # the lining of a wheel arch begins this far outside its radius


# ------------------------------------------------------------------ on the metal
def on(b, how, p, q):
    """Points on the body where the drawing `how` has (p, q); of the two sides the left one."""
    p, q = (np.atleast_1d(np.asarray(a, float)) for a in (p, q))
    n = np.ones(len(p))
    if how == FRONT:
        x = root(b.solid, lambda a: (a, p, q), 2.6 * n, .9 * n)
        return np.c_[x, p, q]
    if how == REAR:
        x = root(b.solid, lambda a: (a, p, q), -2.8 * n, -1.3 * n)
        return np.c_[x, p, q]
    if how == SIDE:
        return np.c_[p, root(b.solid, lambda a: (p, a, q), 1.1 * n, .2 * n), q]
    return np.c_[p, q, root(b.solid, lambda a: (p, q, a), 1.7 * n, .55 * n)]


def bent(pts, times=3):
    """An open line with its corners rounded; the ends stay."""
    p = np.asarray(pts, float)
    for _ in range(times):
        if len(p) < 3:
            break
        a, c = p[:-1] * .75 + p[1:] * .25, p[:-1] * .25 + p[1:] * .75
        p = np.vstack([p[:1], np.stack([a, c], 1).reshape(-1, p.shape[1])[1:-1], p[-1:]])
    return p


def run(b, *pieces, step=.012):
    """One line over the metal; every piece is (drawing, points)."""
    out = []
    for how, pts in pieces:
        g = LineString(bent(pts))
        q = np.array([g.interpolate(d).coords[0] for d in np.arange(0, g.length, step)] + [pts[-1]])
        out.append(on(b, how, *q.T))
    return np.vstack(out)


def draw(art, layer, reg, *geoms):
    art.g.setdefault((layer, reg), []).extend(geoms)


def trace(b, pts):
    """A gap between two panels: kept until the metal is there, then laid into it as a dark line of the same width everywhere."""
    b.gaps = getattr(b, "gaps", []) + [pts]


def gaps(m, b, r=.0023):
    for pts in b.gaps:
        p = [pts[0]]
        for q in pts[1:]:
            if np.linalg.norm(q - p[-1]) > .004:
                p.append(q)
        p, e = np.array(p), .002
        for _ in range(2):
            p[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
        n = np.stack([b.solid(*(p + e * k).T) - b.solid(*(p - e * k).T) for k in np.eye(3)], 1)
        n /= np.linalg.norm(n, axis=1)[:, None]
        p = p - n * (b.solid(*p.T)[:, None] + r * .62)
        for s in (1, -1):
            m.tube(p * [1, s, 1], r, "car_gap", 8)


def outline(b, reg, pts, r=.012):
    """A closed shape across a corner from points in any drawing."""
    return rpoly(np.vstack([H.flat(on(b, how, p, q), reg) for how, p, q in pts]), r)


# ------------------------------------------------------------------ drawing
def art_of(b, a):
    """Everything on the paint of the front, the rear and the wheel arches. `a` already has doors and windows."""
    ax = b.wb / 2
    draw(a, "arch", SIDE, *[Point(s * ax, b.tyre).buffer(b.arch + ARCH, quad_segs=48) for s in (1, -1)])
    for r in (SIDE, FRONT, REAR):
        draw(a, "under", r, box(-3, -1, 3, b.floor + .010))
    for r in (NOSE, STERN):
        draw(a, "under", r, box(-3, -1, 3, b.floor + .010))
    # bonnet, bumpers, boot
    trace(b, run(b, (TOP, [(1.12, 0.0), (1.13, .56), (1.22, .70), (1.55, .728), (1.777, .700)])))
    trace(b, run(b, (FRONT, [(0, .762), (.30, .760), (.425, .742)])))
    trace(b, run(b, (SIDE, [(1.735, .762), (1.665, .67), (1.600, .478)])))
    trace(b, run(b, (SIDE, [(-1.598, .478), (-1.655, .64), (-1.77, .725), (-1.97, .752), (-2.045, .782)])))
    trace(b, run(b, (REAR, [(.598, .66), (.596, .80), (.592, 1.020)])))
    trace(b, run(b, (REAR, [(0, .655), (.40, .655), (.598, .66)])))
    trace(b, run(b, (TOP, [(-1.80, 0.0), (-1.785, .52), (-1.84, .592), (-2.02, .592), (-2.17, .592)])))
    lid = rpoly([(-1.62, .80), (-1.46, .80), (-1.46, .955), (-1.62, .955)], .03)
    draw(a, "gap", SIDE, lid.buffer(.003).difference(lid.buffer(-.002)))
    # grilles and the holes of the bumper
    up = rpoly([(-.424, .655), (-.415, .738), (.415, .738), (.424, .655)], .018)
    low = rpoly([(-.60, .272), (-.505, .36), (-.475, .525), (.475, .525), (.505, .36), (.60, .272)], .03)
    draw(a, "hole", FRONT, up, low)
    for k in (1, -1):                                                    # two bright wings from the badge to the lamps
        draw(a, "chrome", FRONT, rpoly([(k * .050, .693), (k * .050, .712), (k * .412, .735), (k * .412, .722)], .003), rpoly([(k * .050, .664), (k * .050, .678), (k * .415, .678), (k * .415, .667)], .003))
    oval = Point(0, 0).buffer(1, quad_segs=24).difference(Point(0, 0).buffer(.78, quad_segs=24))      # a plain ring, no maker's badge
    draw(a, "chrome", FRONT, shapely.affinity.translate(shapely.affinity.scale(oval, .052, .034), 0, .694))
    draw(a, "fog", NOSE, outline(b, NOSE, [(FRONT, .668, .315), (FRONT, .682, .45), (FRONT, .725, .425), (FRONT, .782, .335), (FRONT, .775, .312)], .014))
    # lamps
    head = outline(b, NOSE, [(FRONT, .438, .656), (FRONT, .434, .726), (FRONT, .62, .774), (FRONT, .72, .803), (SIDE, 1.70, .838), (SIDE, 1.575, .876), (SIDE, 1.605, .832), (SIDE, 1.75, .742), (FRONT, .70, .640)], .012)
    turn = outline(b, NOSE, [(FRONT, .447, .664), (FRONT, .443, .718), (FRONT, .520, .738), (FRONT, .530, .653)], .010)
    tail = outline(b, STERN, [(REAR, .505, .848), (REAR, .500, .984), (REAR, .68, .992), (SIDE, -2.02, .990), (SIDE, -1.895, .984), (SIDE, -2.00, .84), (SIDE, -2.05, .790), (REAR, .72, .770), (REAR, .64, .786)], .016)
    u = lambda y: float(H.flat(on(b, REAR, y, .85), STERN)[0, 0])
    low_ = tail.buffer(-.007).intersection(box(u(.612), .7, 0, .838)).buffer(-.004).buffer(.004)
    back = tail.buffer(-.008).intersection(box(-3, .80, u(.583), .892)).buffer(-.004).buffer(.004)
    top = tail.buffer(-.012).intersection(box(-3, .850, 3, 1.1))
    keep = box(-3, .902, u(.583), 1.1).union(box(u(.606), .846, 3, 1.1))
    guide = top.buffer(-.004).difference(top.buffer(-.012)).intersection(keep)
    bars = shapely.union_all([box(-3, z - .0055, 3, z + .0055) for z in (.888, .912, .936, .960)]).intersection(top.buffer(-.021)).intersection(keep).buffer(-.002).buffer(.002)
    draw(a, "lamp", NOSE, head)
    draw(a, "amber", NOSE, turn)
    draw(a, "red", STERN, tail)
    draw(a, "amber", STERN, low_)
    draw(a, "clear", STERN, back)
    draw(a, "led", STERN, guide, bars)
    draw(a, "reflex", STERN, outline(b, STERN, [(REAR, .640, .392), (REAR, .640, .424), (REAR, .760, .428), (REAR, .760, .396)], .006))
    draw(a, "chrome", REAR, rpoly([(-.44, .905), (-.44, .928), (.44, .928), (.44, .905)], .004))
    draw(a, "black", REAR, rpoly([(-.60, .205), (-.56, .290), (.56, .290), (.60, .205)], .02))


def regions(b, S):
    """Which drawing each triangle belongs to, where the bend alone would choose badly."""
    c = S.v[S.t].mean(1)
    x, y, z = c[:, 0], np.abs(c[:, 1]), c[:, 2]
    S.reg[(S.reg == TOP) & (y > .42) & (z > 1.25) & (z < 1.44) & (x < .8) & (x > -1.3)] = SIDE      # the doors reach up into the bend of the roof
    S.reg[(x > 1.50) & (y > .431) & (z > .60) & (z < .905) & (S.reg != TOP) | (x > 1.50) & (y > .431) & (z > .60) & (z < .84)] = NOSE
    S.reg[(x > 1.72) & (y > .632) & (z > .23) & (z < .56)] = NOSE
    S.reg[(x < -1.75) & (y > .447) & (z > .70) & (z < 1.005)] = STERN
    S.reg[(x < -1.80) & (y > .612) & (z > .33) & (z < .50)] = STERN
    for ax in (b.wb / 2, -b.wb / 2):
        S.reg[(np.hypot(x - ax, z - b.tyre) < b.arch + .035) & (y > .45)] = SIDE

    def calm(v):
        """Inside the wheel arches and under the car nobody looks closely."""
        a = np.abs(v[:, 1])
        k = (v[:, 2] < b.floor + .004) & (b.solid(v[:, 0], v[:, 1], v[:, 2] + .02) < -.05)
        for ax in (b.wb / 2, -b.wb / 2):
            k |= (np.hypot(v[:, 0] - ax, v[:, 2] - b.tyre) < b.arch + .02) & (a < b.width(v[:, 0], v[:, 2]) - .03)
        return k
    S.calm = calm


# ------------------------------------------------------------------ patches of the skin as parts
def edges(t):
    e = np.vstack((t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]))
    _, inv, cnt = np.unique(np.sort(e, 1), axis=0, return_inverse=True, return_counts=True)
    return e[cnt[inv] == 1]


def moved(m, S, n, k, lo, hi, mat, walls, bias=(0, 0, 0)):
    """The triangles k of the skin, moved by hi, with walls that go down to lo. A move is metres along the normals (a number) or a direction (x, y outwards, z)."""
    if not k.any():
        return
    t = S.t[k]
    side = np.sign(S.v[:, 1:2])

    def at(d):
        return S.v + n * d if np.isscalar(d) else S.v + np.asarray(d, float) * np.c_[np.ones(len(S.v)), side, np.ones(len(S.v))]
    a, c = at(lo), at(hi)
    u, i = np.unique(t, return_inverse=True)
    m.add(c[u], n[u], i.reshape(-1, 3), mat, np.c_[c[u, 0], c[u, 2]])
    if walls:
        e = edges(t)
        m.quads(np.stack((a[e[:, 0]], a[e[:, 1]], c[e[:, 1]], c[e[:, 0]]), 1), walls)


def rims(S, n, k):
    """The edge of a patch as closed lines in even steps: points, normals of the skin, directions into the patch."""
    after = {a: b for a, b in edges(S.t[k])}
    while after:
        a, b = after.popitem()
        ring = [a, b]
        while ring[-1] in after:
            ring.append(after.pop(ring[-1]))
        if ring[-1] != ring[0] or len(ring) < 12:
            continue
        p, q = S.v[ring], n[ring]
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        t = np.linspace(0, s[-1], int(s[-1] / .004) + 8)
        p, q = (np.stack([np.interp(t, s, c[:, i]) for i in range(3)], 1)[:-1] for c in (p, q))
        q /= np.linalg.norm(q, axis=1)[:, None]
        w = np.cross(q, np.roll(p, -1, 0) - np.roll(p, 1, 0))
        yield p, q, w / np.maximum(np.linalg.norm(w, axis=1), 1e-12)[:, None]


def rim(m, S, n, k, up, a, b, mat):
    """A flat band along the edge of a patch, from a to b metres into it (outside: negative), up metres above the skin."""
    for p, q, w in rims(S, n, k):
        A, B, r = p + q * up + w * a, p + q * up + w * b, lambda v: np.roll(v, -1, 0)
        m.quads(np.stack((A, r(A), r(B), B), 1), mat, None, np.stack((q, r(q), r(q), q), 1))


def rail(m, pts, h, d, mat):
    """A slat along points on the metal: h high, d deep, its front face on the points."""
    p = np.asarray(pts, float)
    e = np.gradient(p, axis=0)
    e /= np.linalg.norm(e, axis=1)[:, None]
    up = np.array([0, 0, 1.0])
    out = np.cross(e, up)
    out /= np.linalg.norm(out, axis=1)[:, None]
    out *= np.sign((out @ [1.0, 0, 0]).sum()) * np.sign(p[:, 0].mean())
    r = .3 * h
    ring = [(-h / 2, -d), (-h / 2, -r), (-h / 2 + r, 0), (h / 2 - r, 0), (h / 2, -r), (h / 2, -d)]
    R = [p + up * a + out * c for a, c in ring]
    for A, B in zip(R[:-1], R[1:]):
        q = np.stack((A[:-1], A[1:], B[1:], B[:-1]), 1)
        f = np.cross(q[:, 1] - q[:, 0], q[:, 3] - q[:, 0])
        c = q.mean(1) - (p[:-1] + p[1:]) / 2 + (out[:-1] + out[1:]) / 2 * d / 2
        m.quads(q if (f * c).sum() > 0 else q[:, ::-1], mat)


def bowl(m, b, y, z, r, side, lit, deep=.055, projector=False, mat="lamp_silver"):
    """A reflector that looks forward, far enough behind the lens that nothing of it touches; and what shines in it."""
    a = np.linspace(0, 2 * np.pi, 24)
    x = float(on(b, FRONT, y + r * np.cos(a), z + r * np.sin(a))[:, 0].min()) - .010
    f = Frame((x, side * y, z), (0, 1, 0), (0, 0, 1), (1, 0, 0))
    if projector:                                                        # a glass ball in a ring
        m.lathe(f, [(r * 1.0, -deep), (r * 1.0, -.004), (r * .96, 0), (r * .86, -.001), (r * .80, -.012), (r * .78, -deep)], mat, 48)
        m.lathe(f, [(r * .79, -.030), (r * .72, -.017), (r * .55, -.006), (r * .30, .0005), (.0001, .002)], lit, 40, 60)
        return
    q = np.linspace(0, 1, 9)
    m.lathe(f, [(r * 1.0, -deep), (r * 1.0, -.002), (r * .97, 0), *[(r * (.95 - .72 * t), -.002 - (deep - .012) * (1 - (1 - t) ** 2)) for t in q]], mat, 48, 30)
    m.lathe(f, [(r * .26, -deep + .006), (r * .24, -deep + .020), (r * .16, -deep + .030), (.0001, -deep + .033)], lit, 24, 60)


# ------------------------------------------------------------------ the parts of the skin that are not paint
def fit(M, b, S, n):
    """Lamps, grilles, holes, wheel arches; returns the triangles that are left for glass, lines and paint."""
    m, g = M["body"], M["body_glass"]
    none = np.zeros(len(S.t), bool)
    fl = {c: S.flags.get(c, none) for c in LAYERS}
    rest = ~none
    c = S.v[S.t].mean(1)
    left = c[:, 1] > 0

    def take(k):
        nonlocal rest
        k, rest = rest & k, rest & ~k
        return k
    # the fuel lid is on the left only
    lid = ~left & (np.abs(c[:, 0] + 1.54) < .11) & (np.abs(c[:, 2] - .88) < .11)
    S.flags["gap"] = fl["gap"] = fl["gap"] & ~lid
    gap = fl["gap"]
    moved(m, S, n, take(fl["arch"] & ~gap), 0, -.0005, "arch_lining", None)
    moved(m, S, n, take(fl["under"] & ~gap), 0, -.0005, "car_gap", None)
    # head lamps: a dark housing, a bezel along the lens, and in it the lamps
    k = take(fl["lamp"] & ~gap)
    amber = k & fl["amber"]
    for s, q in ((1, left), (-1, ~left)):
        back = (-.075, -.040, 0)
        moved(m, S, n, k & q, 0, back, "lamp_house", "lamp_house")
        rim(m, S, n, k & q, -.003, 0, .0055, "lamp_house")
        rim(m, S, n, k & q, .0006, -.0032, .0004, "car_gap")             # the seam all round
        moved(g, S, n, k & q & ~amber, 0, .0012, "lamp_lens", None)
        moved(g, S, n, amber & q, 0, .0016, "amber_lens_l" if s > 0 else "amber_lens_r", None)
        moved(m, S, n, amber & q, 0, (-.030, 0, 0), "lamp_silver", "lamp_silver")
        bowl(m, b, .600, .7085, .043, s, "high_lamp")
        bowl(m, b, .706, .7190, .045, s, "head_lamp", .062, True)
        p = run(b, (FRONT, [(.585, .750), (.735, .790)]), (SIDE, [(1.70, .812), (1.625, .842)])) * [1, s, 1]      # a bright fin that leads back along the lamp
        rail(m, p - [.012, s * .010, 0], .006, .020, "lamp_silver")
    # tail lamps
    k = take(fl["red"] & ~gap)
    amber, clear, led = k & fl["amber"], k & fl["clear"], k & fl["led"]
    for s, q in ((1, left), (-1, ~left)):
        inwards = (.034, -.014, 0)
        moved(m, S, n, k & q & ~amber & ~clear, 0, inwards, "tail_house", "tail_house")
        moved(m, S, n, led & q, inwards, (.006, -.004, 0), "tail_lamp", "tail_house")
        moved(m, S, n, clear & q, 0, (.026, -.006, 0), "back_lamp", "lamp_silver")
        moved(m, S, n, amber & q, 0, (.024, -.012, 0), "lamp_silver", "lamp_silver")
        moved(g, S, n, k & q & ~amber & ~clear, 0, .0012, "tail_lens", None)
        moved(g, S, n, clear & q, 0, .0012, "lamp_lens", None)
        moved(g, S, n, amber & q, 0, .0012, "amber_lens_l" if s > 0 else "amber_lens_r", None)
        rim(m, S, n, k & q, -.002, 0, .004, "tail_house")
        rim(m, S, n, k & q, .0006, -.0032, .0004, "car_gap")
    moved(m, S, n, take(fl["reflex"] & ~gap), 0, .0025, "reflex_red", "car_trim")
    # grilles
    bright = take(fl["chrome"] & ~gap)
    moved(m, S, n, bright & fl["hole"], (-.020, 0, 0), (.003, 0, 0), "chrome", "chrome")
    moved(m, S, n, bright & ~fl["hole"], 0, .004, "chrome", "chrome")
    k = take(fl["hole"] & ~gap) | bright & fl["hole"]
    for q, deep in ((k & (c[:, 2] > .60), .022), (k & (c[:, 2] <= .60), .045)):
        moved(m, S, n, q, 0, (-deep, 0, 0), "grille_dark", "car_trim")
    y = np.linspace(-1, 1, 41)
    for z in np.linspace(.668, .727, 5):
        w = .414 + (.738 - z) * .10
        rail(m, on(b, FRONT, np.abs(y * w), np.full(41, z)) * np.c_[np.ones(41), np.sign(y) + (y == 0), np.ones(41)] - [.010, 0, 0], .0045, .012, "car_trim")
    for z in np.linspace(.312, .488, 5):
        w = np.interp(z, [.272, .36, .525], [.588, .494, .464])
        rail(m, on(b, FRONT, np.abs(y * w), np.full(41, z)) * np.c_[np.ones(41), np.sign(y) + (y == 0), np.ones(41)] - [.008, 0, 0], .011, .034, "car_trim")
    k = take(fl["fog"] & ~gap)
    for s, q in ((1, left), (-1, ~left)):
        moved(m, S, n, k & q, 0, (-.042, -.012, 0), "car_trim", "car_trim")
        bowl(m, b, .712, .366, .031, s, "lamp_silver", .034, True)
    # dark edges of the glass, where it is glued on; seen from both sides
    k = fl["glass"] & fl["frit"] & ~gap
    moved(m, S, n, k, 0, -.0042, "car_trim", None)
    t = S.t[k][:, ::-1]
    u, i = np.unique(t, return_inverse=True)
    m.add(S.v[u] - n[u] * .0052, -n[u], i.reshape(-1, 3), "car_trim")
    return rest


# ------------------------------------------------------------------ small fittings
def fittings(M, b):
    """Mouldings on the roof, aerial, locks, heated rear window, the school's lettering."""
    m = M["body"]
    gaps(m, b)
    for s in (1, -1):
        x = np.linspace(.20, -.98, 40)
        m.tube(on(b, TOP, x, np.interp(x, [-.98, -.3, .20], [.500, .535, .535])) * [1, s, 1], .0042, "car_trim", 8)
        for ax in (b.wb / 2, -b.wb / 2):                                 # the metal is folded over at the wheel arches
            t = np.linspace(-.42, math.pi + .42, 110)
            t = t[b.tyre + (b.arch + .02) * np.sin(t) > b.floor + .012]
            y = on(b, SIDE, ax + (b.arch + .016) * np.cos(t), b.tyre + (b.arch + .016) * np.sin(t))[:, 1]
            m.tube(np.c_[ax + (b.arch + .0045) * np.cos(t), s * (y - .0045), b.tyre + (b.arch + .0045) * np.sin(t)], .0058, "car_white", 10)
    a = on(b, TOP, [-.86], [0.0])[0]
    m.lathe(Frame(a - [0, 0, .004]), [(.024, 0), (.022, .008), (.012, .016), (.006, .022), (.0001, .023)], "car_trim", 20)
    m.tube([a + [0, 0, .012], a + [-.075, 0, .085], a + [-.150, 0, .158]], [.0042, .0032, .0024], "car_trim", 8)
    m.lathe(Frame(a + [-.152, 0, .160]), [(.0001, -.004), (.004, 0), (.0001, .004)], "car_trim", 8, 70)
    for s in (1, -1):
        p = on(b, SIDE, [.035], [.845])[0] * [1, s, 1]
        to = M["door"] if s < 0 else m
        to.lathe(Frame(p, (1, 0, 0), (0, 0, 1), (0, s, 0)), [(.0115, -.002), (.0115, .0015), (.0100, .0025), (.0001, .0025)], "trim_silver", 24)
        f = Frame(on(b, SIDE, [.33], [.665])[0] * [1, s, 1] + [0, s * .0012, 0], (-s, 0, 0), (0, s, 0))
        put_text(to, f, "自動車教習所", SANS, .082, "car_blue", depth=.0008)
        put_text(to, f.at(0, 0, -.074), "DRIVING SCHOOL", LATIN_SANS, .040, "car_blue", depth=.0008)
    m = M["body_glass"]                                                  # the wires go with the glass: the mirrors' cameras look past both, or wires thinner than a pixel become dashes there
    w = np.linspace(-1, 1, 25)
    for z in np.linspace(1.105, 1.335, 11):                              # inside of the rear window
        h = np.interp(z, [1.086, 1.365], [.625, .510])
        q = on(b, REAR, np.abs(w) * h, np.full(25, z))
        q[:, 1] = w * h
        m.tube(q + [.0065, 0, -.003], .0007, "heat_line", 4, False)
    for s in (1, -1):
        z = np.linspace(1.100, 1.340, 9)
        q = on(b, REAR, np.interp(z, [1.086, 1.365], [.632, .517]), z) * [1, s, 1]
        m.tube(q + [.0065, 0, -.003], .0022, "heat_line", 4, False)


# ------------------------------------------------------------------ wheel
def wheel(m, r, w):
    """Tyre 175/65R15, steel rim and a full cap, outer face towards +y."""
    axis = Frame((0, 0, 0), (0, 0, 1), (1, 0, 0), (0, 1, 0))
    h, R = w / 2, .1905 + .006                                           # 15 inches: where the bead sits
    seg = 96
    # tread: four grooves all round, cut shoulders, fine cuts across the ribs
    y = np.array([-1, -.86, -.70, -.62, -.60, -.56, -.54, -.30, -.18, -.16, -.09, -.07, .07, .09, .16, .18, .30, .54, .56, .60, .62, .70, .86, 1]) * (h - .012)
    groove = np.isin(np.round(np.abs(y) / (h - .012), 2), (.56, .60, .09, .16))
    turn = np.repeat(np.linspace(0, 2 * np.pi, 72, endpoint=False), 4) + np.tile([0, .60, .62, .98], 72) * 2 * np.pi / 72
    cut = np.tile([0, 0, 1, 1], 72)
    n = len(turn)
    A, Y = np.meshgrid(turn, y, indexing="ij")
    edge = np.abs(Y) > .66 * (h - .012)
    shift = np.where(edge, 0, .35 * np.abs(Y) / h)                       # the cuts lean inside the ribs
    q = r - .0025 * (np.abs(Y) / h) ** 3 - np.where(groove, .0065, 0) - np.where((cut[:, None] == 1) & (np.abs(Y) > .60 * (h - .012)), .0045, 0)
    V = np.stack((q * np.sin(A + shift), Y, q * np.cos(A + shift)), 2)
    i, j = np.meshgrid(np.arange(n), np.arange(len(y) - 1), indexing="ij")
    p = np.stack((V[i, j], V[i, j + 1], V[(i + 1) % n, j + 1], V[(i + 1) % n, j]), 2).reshape(-1, 4, 3)
    f = np.cross(p[:, 1] - p[:, 0], p[:, 3] - p[:, 0])
    if (f * p.mean(1) * [1, 0, 1]).sum() < 0:
        p = p[:, ::-1]
    m.quads(p, "tyre")
    for s in (1, -1):                                                    # side walls, a little fuller where the car stands on them
        wall = [(r - .0026, h - .012), (r - .006, h - .006), (r - .014, h - .001), (r - .026, h + .0035), (r - .040, h + .005), (r - .0405, h + .0062), (r - .0425, h + .0062), (r - .043, h + .0045), (r - .060, h + .003),
                (R + .024, h - .001), (R + .022, h + .001), (R + .016, h + .001), (R + .012, h - .004), (R + .004, h - .010), (R - .004, h - .016)]
        m.lathe(axis if s > 0 else Frame((0, 0, 0), (0, 0, 1), (-1, 0, 0), (0, -1, 0)), wall, "tyre", seg, 32)
    for text, mid in (("175/65R15 84S", 90), ("STEEL BELTED RADIAL", 270)):
        for i, ch in enumerate(text):
            if ch == " ":
                continue
            a = math.radians(mid + (i - (len(text) - 1) / 2) * 4.7)      # clockwise for somebody who stands beside the car
            up = np.array([math.cos(a), 0, math.sin(a)])
            put_text(m, Frame(up * (r - .0535) + [0, h + .0026, 0], np.cross(up, (0, 1, 0)), (0, 1, 0), up), ch, HEAVY, .0145, "tyre_text", depth=.0017)
    # rim, seen between the cap and the tyre, and the dark steel wheel behind the openings
    m.lathe(axis, [(R - .002, h - .018), (R + .007, h - .006), (R + .008, h - .001), (R + .002, h + .001), (R - .006, h - .004), (R - .012, h - .014), (R - .014, -h + .012), (R + .004, -h + .006)], "wheel_silver", seg, 40)
    m.lathe(axis, [(R - .014, h - .050), (.118, h - .058), (.100, h - .046), (.070, h - .046), (.0001, h - .046)], "car_gap", 64)
    m.lathe(axis, [(R - .015, -h + .02), (.0001, -h + .02)], "car_gap", 48)

    # cap: eight pairs of spokes that fall towards a small hub, and dark openings between the pairs
    def cap(s, d, z):
        q, a = np.hypot(s, z), np.arctan2(z, s)
        q_, w = q / (R - .006), 2 * np.pi / 8
        a = (a + w / 2) % w - w / 2                                      # 0 in the middle of an opening
        face = .0125 * np.clip(1 - q_ ** 2, 0, 1) ** .7 - .013 * np.exp(-((q - .060) / .022) ** 2) + .0030 * np.exp(-((q_ - .97) / .030) ** 2)
        half = np.abs(np.abs(a) - w / 2) * q                             # from the middle of a pair of spokes
        face = face - .0052 * np.exp(-(half / (.0040 + .012 * q_)) ** 4) * np.clip((q - .055) / .03, 0, 1) * np.clip((R - .020 - q) / .012, 0, 1)
        body = smax(np.maximum(d - (h - .002) - face, (h - .012) + face - d), q - (R - .006), .0035)
        hole = smax(smax(q - (R - .026), .078 - q, .010), np.abs(a) * q - (.0045 + .235 * (q - .070)), .008)
        body = smax(body, -hole, .0045)
        hub = smax(np.maximum(d - (h + .0085) + 1.6 * q ** 2, (h - .010) - d), q - .0305, .0035)
        ring_ = np.hypot(q - .0325, d - (h + .0010)) - .0016             # the joint round the hub
        return smax(smin(body, hub, .003), -ring_, .001)
    local(m, Frame((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)), "wheel_silver", cap, (-R, h - .022, -R), (R, h + .022, R), .0024)
    for a in np.linspace(0, 2 * np.pi, 200, endpoint=False):             # fine ribs on the side wall, over the bead
        up = np.array([math.cos(a), 0, math.sin(a)])
        m.box(Frame(up * (R + .0315), np.cross((0, 1, 0), up), (0, 1, 0), up), -.0011, .0011, h - .001, h + .0042, -.0050, .0050, "tyre", 0)
    a = math.radians(70)
    m.tube([[(R - .012) * math.cos(a), h - .012, (R - .012) * math.sin(a)], [(R - .028) * math.cos(a), h + .004, (R - .028) * math.sin(a)]], .0035, "rubber", 8)


def without(m, *mats, only=False):
    """A copy of a mesh that lacks some materials, or has nothing but them."""
    out = Mesh(m.name)
    v, n, u, t, s = m.arrays()
    for i, k in enumerate(m.mats):
        if (k in mats) == only:
            put(out, k, v, n, u, t[s == i])
    return out
