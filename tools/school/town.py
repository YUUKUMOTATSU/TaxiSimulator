"""What lies around the driving school: the school's own buildings, the houses and flats of the town, poles and wires, what stands in front of a door.

Everything stands on z = 0. A building's front looks towards -y; a house brings its plot (13 x 14 m) along, the road runs in front of it.
Poles stand 30 m apart along x, their wires hang from one to the next (+x). Where all of it stands is written in Content/Exam/course.json.
"""
import math

import numpy as np
from facade import HEAVY, LATIN_SANS, SANS, Part, letters, rng_of
from kit import WORLD as X
from kit import Frame
from materials import MAT

FRONT = Frame((0, 0, 0), (1, 0, 0))                                      # looks towards -y


def sides(L, W, x=0.0, y=0.0):
    """Frames of the four fronts of a block around x, y, each with its length: front, back, right, left."""
    return ((Frame((x, y - W / 2, 0), (1, 0, 0)), L), (Frame((x, y + W / 2, 0), (-1, 0, 0)), L), (Frame((x + L / 2, y, 0), (0, 1, 0)), W), (Frame((x - L / 2, y, 0), (0, -1, 0)), W))


# ------------------------------------------------------------------ windows
def sash(P, f, a, b, lo, hi, rng, frame="alu", lit=.28, leaves=2, box=False, d=0.0):
    """Sliding windows: a frame in the wall, the leaves one behind the other, behind the glass a room, a lace curtain or a light."""
    t = .045
    for s0, s1, z0, z1 in ((a, b, lo, lo + t), (a, b, hi - t, hi), (a, a + t, lo, hi), (b - t, b, lo, hi)):
        P.b(f, s0, s1, d - .10, d + .012, z0, z1, frame, .004)
    P.b(f, a - .04, b + .04, d, d + .045, lo - .03, lo, frame, .005)       # the sill throws off the rain
    w = (b - a - 2 * t + .04 * (leaves - 1)) / leaves
    r = rng.random()
    pane = "pane_lit" if r < lit else "pane_lace" if r < lit + .42 else "pane_dark"
    for i in range(leaves):
        s, e = a + t + i * (w - .04), d - .045 - .028 * (i % 2)
        for s0, s1, z0, z1 in ((s, s + w, lo + t, lo + t + .05), (s, s + w, hi - t - .04, hi - t), (s, s + .038, lo + t, hi - t), (s + w - .038, s + w, lo + t, hi - t)):
            P.b(f, s0, s1, e - .014, e + .014, z0, z1, frame, .003)
        P.b(f, s + .02, s + w - .02, e - .004, e, lo + t + .02, hi - t - .02, pane, .001)
    if box:                                                              # the shutter is rolled up over it
        P.b(f, a - .06, b + .06, d, d + .17, hi, hi + .27, frame, .012)
        for s in (a - .05, b + .01):
            P.b(f, s, s + .04, d, d + .05, lo, hi, frame, .004)


def wall(P, f, L, z0, z1, holes, mat, rng, frame="alu", deep=.22, d=0.0, lit=.28, open=()):
    """A front from -L/2 to L/2 with windows (s0, s1, bottom, top[, leaves[, shutter box]]) and holes that stay open."""
    P.m.wall(f, L / 2, z1, [h[:4] for h in (*holes, *open)], mat, deep, d, z0=z0, s0=-L / 2)
    for h in holes:
        sash(P, f, *h[:4], rng, frame, lit, h[4] if len(h) > 4 else 2, len(h) > 5 and h[5], d)


# ------------------------------------------------------------------ roofs
def slope(P, eave, ridge, mat, courses, thick=.10, step=.028):
    """One side of a roof, tiled in courses: eave and ridge are lines of two points, both from left to right seen from outside."""
    (a, b), (d, c) = np.asarray(eave, float), np.asarray(ridge, float)
    n = np.cross(b - a, (d + c) / 2 - a)
    n /= np.linalg.norm(n)
    t = np.linspace(0, 1, courses + 1)
    A, B = a + (d - a) * t[:, None], b + (c - b) * t[:, None]
    q = np.stack((A[:-1] + n * step, B[:-1] + n * step, B[1:], A[1:]), 1)
    P.m.quads(q, mat)
    P.m.quads(np.stack((A[:-1] - n * .004, B[:-1] - n * .004, B[:-1] + n * step, A[:-1] + n * step), 1), mat)
    low = -np.array([0, 0, thick])
    P.m.quads([[a + low, b + low, b + n * step, a + n * step], [a + low, d + low, c + low, b + low], [d + low, a + low, a + n * step, d], [b + low, c + low, c, b + n * step]], "roof_edge")


def cap(P, a, b, mat, r=.09):
    """The row of round tiles on a ridge."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    k = max(2, round(np.linalg.norm(b - a) / .32))
    for i in range(k):
        p, q = a + (b - a) * i / k, a + (b - a) * (i + 1.08) / k
        P.m.tube([p, q], [r, r * .9], mat, 10)


def gutter(P, a, b, z, down, frame):
    """Along the eave from a to b, with a pipe down to the ground at the points of `down` (x, y at the wall)."""
    P.m.tube([[*a, z], [*b, z]], .052, frame, 8)
    for (x, y), e in down:
        P.m.tube([[*e, z], [*e, z - .12], [x, y, z - .45], [x, y, .05]], .032, frame, 8)
        for q in np.arange(1.2, z - .6, 1.6):
            P.m.cyl(X.at(x, y, 0), .042, q, q + .03, frame, 8)


def house_roof(P, L, W, z, kind, mat, frame, x=0.0, y=0.0, o=.55, rise=.42, wall_mat="wall_white"):
    """gable (ridge along x), hip, or shed (rises to the back) over a block L x W; z: top of its walls."""
    a, b, c, d = x - L / 2 - o, x + L / 2 + o, y - W / 2 - o, y + W / 2 + o
    e = z - o * rise
    n = max(4, round((W / 2 + o) / .29))
    if kind == "shed":
        top = z + W * .16
        e = z - o * .16
        slope(P, [[a, c, e], [b, c, e]], [[a, d, top + o * .16], [b, d, top + o * .16]], mat, n * 2, step=.012)
        for s in (-1, 1):
            q = np.array([[x + s * L / 2, y - W / 2, z - .02], [x + s * L / 2, y + W / 2, z - .02], [x + s * L / 2, y + W / 2, top - .03]])
            P.m.add(q if s > 0 else q[::-1], np.tile([s, 0, 0.0], (3, 1)), [[0, 1, 2]], wall_mat)
        P.m.quads([[[x + L / 2, y + W / 2, z - .02], [x - L / 2, y + W / 2, z - .02], [x - L / 2, y + W / 2, top - .03], [x + L / 2, y + W / 2, top - .03]]], wall_mat)
        gutter(P, (a, c - .03), (b, c - .03), e - .05, [((x - L / 2 + .12, y - W / 2 - .06), (x - L / 2 + .12, c - .03))], frame)
        return top
    top = e + (W / 2 + o) * rise
    r = 0 if kind == "gable" else W / 2 + o
    m0, m1 = [a + r, y, top], [b - r, y, top]
    slope(P, [[a, c, e], [b, c, e]], [m0, m1], mat, n)
    slope(P, [[b, d, e], [a, d, e]], [m1, m0], mat, n)
    cap(P, m0, m1, mat)
    if kind == "gable":
        for s in (-1, 1):
            q = np.array([[x + s * L / 2, y - W / 2, z - .02], [x + s * L / 2, y + W / 2, z - .02], [x + s * L / 2, y, top - .06]])
            P.m.add(q if s > 0 else q[::-1], np.tile([s, 0, 0.0], (3, 1)), [[0, 1, 2]], wall_mat)
            P.b(Frame((x + s * L / 2, y, 0), (0, s, 0)), -.22, .22, 0, .03, top - .95, top - .65, frame, .01)      # a vent under the ridge
    else:
        slope(P, [[b, c, e], [b, d, e]], [m1, m1], mat, n)
        slope(P, [[a, d, e], [a, c, e]], [m0, m0], mat, n)
        for p, m in (((a, c), m0), ((b, c), m1), ((b, d), m1), ((a, d), m0)):
            cap(P, [*p, e + .03], m, mat, .075)
    gutter(P, (a, c - .03), (b, c - .03), e - .05, [((x - L / 2 + .12, y - W / 2 - .06), (x - L / 2 + .12, c - .03))], frame)
    gutter(P, (a, d + .03), (b, d + .03), e - .05, [((x + L / 2 - .12, y + W / 2 + .06), (x + L / 2 - .12, d + .03))], frame)
    return top


# ------------------------------------------------------------------ small things
def cooler(P, f, s, z, d=.12):
    """The outside unit of an air conditioner, its fan behind a grille, the pipes in a duct up the wall."""
    P.b(f, s - .4, s + .4, d, d + .29, z + .08, z + .68, "unit_white", .02)
    for q in (s - .3, s + .24):
        P.b(f, q, q + .06, d - .02, d + .31, z, z + .08, "pane_dark", .01)
    g = Frame(f.p([s - .1, d + .29, z + .38]), f.t, f.up, f.n)
    P.m.lathe(g, [(.25, 0), (.25, .012), (.235, .014), (.235, .004), (.0001, .004)], "unit_grille", 28)
    for r in (.06, .11, .16, .21):
        P.m.lathe(g, [(r - .003, .004), (r - .003, .012), (r + .003, .012), (r + .003, .004)], "unit_white", 24)
    P.b(f, s + .30, s + .37, .0, .07, z + .5, z + 2.0, "unit_white", .012)


def meter(P, f, s, z, top=4.5):
    P.b(f, s - .11, s + .11, 0, .14, z, z + .34, "unit_white", .02)
    P.b(f, s - .08, s + .08, .14, .15, z + .15, z + .30, "pane_dark", .003)
    P.m.tube(f.p([[s, .05, z], [s, .05, .1]]), .017, "unit_white", 8)
    P.m.tube(f.p([[s, .05, z + .34], [s, .05, top]]), .017, "unit_white", 8)


def dish(P, at, f):
    """A small aerial for satellites, looking to the south-west."""
    P.m.tube([at, np.array(at) + [0, 0, .5]], .018, "galv", 8)
    n = np.array([-.55, -.62, .56])
    P.m.lathe(Frame(np.array(at) + [0, 0, .5], (.75, -.66, 0), np.cross(n, (.75, -.66, 0)), n), [(.0001, 0), (.12, .012), (.225, .045), (.23, .05), (.22, .055), (.12, .024), (.0001, .012)], "unit_white", 24, 60)


def blocks(P, f, s0, s1, d0, h, mat="wall_block", t=.12):
    """A garden wall of concrete blocks with its flat stones on top."""
    P.b(f, s0, s1, d0 - t / 2, d0 + t / 2, 0, h, mat, .004)
    P.b(f, s0 - .01, s1 + .01, d0 - t / 2 - .012, d0 + t / 2 + .012, h, h + .05, mat, .008)
    n = round(h / .2)
    for k in range(1, n):
        P.b(f, s0, s1, d0 - t / 2 - .0012, d0 + t / 2 + .0012, k * h / n - .004, k * h / n + .004, "joint_grey", 0)
    c = [(s0 + .4 * i + .2 * (k % 2), k) for k in range(n) for i in range(1, int((s1 - s0) / .4) + 1) if s0 + .4 * i + .2 * (k % 2) < s1 - .05]
    if c:
        c = np.array(c)
        lo = np.c_[c[:, 0] - .004, np.full(len(c), d0 - t / 2 - .0012), c[:, 1] * h / n]
        P.bb(f, lo, lo + [.008, t + .0024, h / n], "joint_grey", 0)


def shrub(P, x, y, r, h, seed, mat="hedge", z=0.0):
    """A clipped bush: leaves on a rounded body that stands on z."""
    rng = rng_of("shrub", seed)
    n = int(700 * r / .4)
    u = rng.normal(0, 1, (n, 3))
    u[:, 2] = np.abs(u[:, 2])
    u /= np.linalg.norm(u, axis=1)[:, None]
    c = np.array([x, y, z + h * .42]) + u * [r, r, h * .58] * rng.uniform(.86, 1.04, n)[:, None]
    nrm = u + rng.normal(0, .45, (n, 3))
    nrm /= np.linalg.norm(nrm, axis=1)[:, None]
    t = np.cross(nrm, rng.normal(0, 1, (n, 3)))
    t /= np.linalg.norm(t, axis=1)[:, None]
    b, s = np.cross(nrm, t), rng.uniform(.03, .055, n)[:, None]
    shape = np.array([[0, -1.2], [.75, -.2], [0, 1.2], [-.75, -.2]])
    q = np.stack([c + s * (t * p[0] + b * p[1]) for p in shape], 1)
    P.m.add(q.reshape(-1, 3), np.repeat(u, 4, 0), (np.array([[0, 1, 2], [0, 2, 3]])[None] + (np.arange(n) * 4)[:, None, None]).reshape(-1, 3), mat, np.tile(shape, (n, 1)))
    P.m.lathe(X.at(x, y, z), [(r * .5, 0), (r * .86, h * .3), (r * .84, h * .6), (r * .5, h * .88), (.0001, h * .94)], "hedge_core", 16, 60)


# ------------------------------------------------------------------ houses
def house(name, L, W, wall_a, wall_b, roof, kind, frame, seed, door=-1, lean=True, flat=False):
    """A house of two storeys with its porch, balcony, garden wall and place for a car. door: which side of the front the entrance is on."""
    rng, P = rng_of("house", seed), Part(name)
    y0, base, h = 1.2, .42, 2.78                                          # the middle of the house lies behind the middle of the plot
    z1, z2 = base + h, base + 2 * h
    F = sides(L, W, 0, y0)
    for f, l in F:
        P.b(f, -l / 2 - .01, l / 2 + .01, -.24, .015, -.05, base, "concrete", .01)
        for s in np.arange(-l / 2 + 1.0, l / 2 - .6, 2.4):
            P.b(f, s, s + .4, .0, .018, .16, .30, "pane_dark", .003)     # air for the space under the floor
    e, g = door * (L / 2 - 1.35), -door                                  # the entrance, and the side of the living room
    big = sorted((g * (L / 2 - .7), g * (L / 2 - .7 - 2.55)))
    front = [(e - .48, e + .48, base + .02, base + 2.32, 1), (big[0], big[1], base + .05, base + 2.05, 2, True)]
    if L > 8.6:
        front.append((-.25 - .4, -.25 + .4, base + 1.1, base + 2.0, 1))
    up = sorted((g * (L / 2 - .8), g * (L / 2 - .8 - 2.5)))
    second = [(up[0], up[1], z1 + .06, z1 + 2.05, 2, False), (e - .8, e + .8, z1 + .85, z1 + 2.0, 2, True)]
    wall(P, F[0][0], L, base, z1, front[1:], wall_a, rng, frame, open=[(e - .54, e + .54, base + .001, base + 2.36)])
    wall(P, F[0][0], L, z1, z2, second, wall_b, rng, frame)
    for i, n in ((1, 3), (2, 2), (3, 2)):
        f, l = F[i]
        for k, (a, b, m) in enumerate(((base, z1, wall_a), (z1, z2, wall_b))):
            holes = []
            for j in range(n):
                if rng.random() < .16:
                    continue
                c, w, t = -l / 2 + (j + .5) * l / n + rng.uniform(-.2, .2), rng.choice([.32, .8, .8]), rng.choice([.55, .9])
                holes.append((c - w, c + w, a + 2.0 - t, a + 2.0, 1 if w < .5 else 2, k == 1 and w > .5 and rng.random() < .4))
            wall(P, f, l, a, b, holes, m, rng, frame)
            for s in rng.uniform(-l / 2 + .4, l / 2 - .4, 2):            # hoods of the fans
                if all(not h[0] - .2 < s < h[1] + .2 for h in holes):
                    P.m.lathe(Frame(f.p([s, 0, a + 2.25]), f.t, f.up, f.n), [(.085, 0), (.085, .05), (.06, .09), (.0001, .095)], frame, 14)
        P.b(f, -l / 2, l / 2, 0, .018, z1 - .07, z1 + .07, "roof_edge" if wall_a == wall_b else frame, .004)
    P.b(F[0][0], -L / 2, L / 2, 0, .018, z1 - .07, z1 + .07, "roof_edge" if wall_a == wall_b else frame, .004)
    top = house_roof(P, L, W, z2, kind, roof, frame, 0, y0, wall_mat=wall_b)
    # the entrance: a recess would cost the hall, so it stands out under a small roof
    f = F[0][0]
    P.b(f, e - .5, e + .5, -.12, -.04, base, base + 2.32, "door_wood", .01)
    P.b(f, e - .58, e - .5, -.10, .03, base, base + 2.4, frame, .006), P.b(f, e + .5, e + .58, -.10, .03, base, base + 2.4, frame, .006), P.b(f, e - .58, e + .58, -.10, .03, base + 2.32, base + 2.4, frame, .006)
    P.b(f, e + .30, e + .36, -.04, .02, base + .85, base + 1.35, "alu", .012)
    P.b(f, e - .32, e - .10, -.045, -.034, base + .5, base + 2.0, "pane_lit", .002)
    P.b(f, e - 1.05, e + 1.05, 0, 1.25, base - .14, base - .02, "paver_mid", .01), P.b(f, e - 1.05, e + 1.05, 0, 1.6, -.02, base - .28, "paver_mid", .01), P.b(f, e - 1.05, e + 1.05, 0, 1.4, -.02, base - .14, "paver_mid", .01)
    P.b(f, e - 1.1, e + 1.1, 0, 1.3, base + 2.62, base + 2.76, wall_b, .012), P.b(f, e - 1.12, e + 1.12, 0, 1.33, base + 2.76, base + 2.80, frame, .008)
    P.b(f, e + door * .95 - .06, e + door * .95 + .06, 1.12, 1.24, base - .14, base + 2.62, wall_b, .008)
    P.b(f, e - .75, e - .63, .0, .10, base + 1.75, base + 1.98, "pane_lit", .02)
    # the balcony over the living room
    a, b = up[0] - .35, up[1] + .35
    P.b(f, a + .02, b - .02, 0, 1.13, z1 - .16, z1 - .02, wall_b, .01)
    for s0, s1, d0, d1 in ((a, b, 1.03, 1.15), (a, a + .12, 0, 1.15), (b - .12, b, 0, 1.15)):
        P.b(f, s0, s1, d0, d1, z1 - .30, z1 + .82, wall_a if wall_a != wall_b else wall_b, .01)
        P.b(f, s0 - .01, s1 + .01, d0 - .01, d1 + .01, z1 + .82, z1 + .86, frame, .006)
    P.m.tube(f.p([[a + .06, 1.09, z1 + 1.02], [b - .06, 1.09, z1 + 1.02]]), .022, frame, 8)
    for s in np.linspace(a + .06, b - .06, 4):
        P.m.tube(f.p([[s, 1.09, z1 + .86], [s, 1.09, z1 + 1.02]]), .014, frame, 6)
    for z in (1.75, 1.95):                                               # poles for the washing
        P.m.tube(f.p([[a + .2, .62, z1 + z], [b - .2, .62, z1 + z]]), .014, "alu", 8)
    if rng.random() < .7:
        for s in np.arange(a + .5, b - .6, .42):
            if rng.random() < .75:
                q = rng.uniform(.5, .9)
                P.b(f, s, s + rng.uniform(.28, .38), .605, .625, z1 + 1.74 - q, z1 + 1.74, rng.choice(["cloth_wash_a", "cloth_wash_b", "cloth_wash_c"]), .004)
    cooler(P, F[2][0], rng.uniform(-1, 1.5), 0), cooler(P, F[3][0], rng.uniform(-2, 0), 0)
    meter(P, F[2 if door > 0 else 3][0], -W / 2 + .7 if door > 0 else W / 2 - .7, 1.55)
    dish(P, [b * .5 + a * .5 + (b - a) * .42, y0 - W / 2 - 1.09, z1 + .86], f)
    # the plot: gravel, a paved place for the car, the wall to the road and to the neighbours
    P.b(X, -6.4, 6.4, -6.9, 6.9, -.3, .02, "gravel", 0)
    c = g * 4.35
    P.b(X, c - 1.75, c + 1.75, -6.95, y0 - W / 2 - .15, -.3, .035, "concrete", .004)
    P.b(X, e - .7, e + .7, -6.95, y0 - W / 2 - 1.4, -.3, .03, "paver_light", .004)
    hw = float(rng.choice([1.0, 1.2, 1.4]))
    w = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))
    gaps = sorted(((c - 1.8, c + 1.8), (e - .75, e + .75)))
    edges = [-6.4, *gaps[0], *gaps[1], 6.4]
    for s0, s1 in zip(edges[::2], edges[1::2]):
        if s1 - s0 > .3:
            blocks(P, w, s0, s1, -6.8, hw)
    for s in (-1, 1):
        blocks(P, Frame((s * 6.38, 0, 0), (0, 1, 0), (1, 0, 0)), -6.74, 6.8, 0, hw)
    p = e + door * -.98
    P.b(w, p - .2, p + .2, -6.92, -6.68, 0, 1.55, wall_b, .012), P.b(w, p - .13, p + .13, -6.94, -6.92, 1.1, 1.22, "alu", .003), P.b(w, p - .16, p + .16, -6.95, -6.92, .75, .98, "door_wood", .008)
    for k in range(5):
        s = e - door * rng.uniform(1.6, 2.6) if k < 2 else rng.uniform(-5.9, 5.9)
        q = rng.uniform(-6.3, -5.0) if k < 2 else 6.2
        if abs(s - c) > 2.2 or k >= 2:
            shrub(P, s, q, rng.uniform(.3, .5), rng.uniform(.6, 1.3), f"{seed}{k}")
    return P.done()


def houses():
    yield house("home_a", 9.4, 7.4, "side_white", "side_white", "roof_dark", "gable", "alu", 1)
    yield house("home_b", 8.6, 7.8, "side_brown", "side_cream", "roof_brown", "hip", "frame_brown", 2, door=1)
    yield house("home_c", 9.0, 7.2, "side_brick", "side_brick", "roof_dark", "gable", "frame_dark", 3, door=1)
    yield house("home_d", 8.2, 8.0, "side_grey", "side_white", "roof_steel", "shed", "frame_dark", 4)
    yield house("home_e", 9.6, 7.6, "side_cream", "side_cream", "roof_tile", "hip", "frame_brown", 5)


# ------------------------------------------------------------------ flats
def flats(name, L, W, n, wall_mat, seed):
    """Slabs of flats seen from afar: balconies on the front, open corridors with doors on the back."""
    rng, P = rng_of("flats", seed), Part(name)
    k = round(L / 6)
    P.b(X, -L / 2, L / 2, -W / 2 + 1.5, W / 2 - 1.4, 0, n * 2.9 + .6, wall_mat, .02)
    P.b(X, -2.2, 2.2, -2, 2, n * 2.9 + .6, n * 2.9 + 3.2, wall_mat, .02)
    P.b(X, -1.8, -1.2, -1.6, -1.0, n * 2.9 + 3.2, n * 2.9 + 4.4, "unit_white", .02)
    f, r = FRONT.at(0, W / 2 - 1.5, 0), Frame((0, W / 2 - 1.4, 0), (-1, 0, 0))
    for s in (-1, 1):
        P.b(X, s * L / 2 - (s > 0) * .25, s * L / 2 + (s < 0) * .25, -W / 2, W / 2, 0, n * 2.9 + .5, wall_mat, .01)
    for i in range(n):
        z = i * 2.9 + .3
        for q, d in ((f, 1.5), (r, 1.4)):
            P.b(q, -L / 2, L / 2, 0, d, z - .2, z, "concrete", .01)
            P.b(q, -L / 2, L / 2, d - .12, d, z - .2, z + 1.08, "side_white" if q is f else wall_mat, .01)
            P.b(q, -L / 2, L / 2, d - .14, d + .02, z + 1.08, z + 1.13, "alu", .006)
        for j in range(k):
            a, b = -L / 2 + j * L / k, -L / 2 + (j + 1) * L / k
            P.b(f, a - .05, a + .05, 0, 1.4, z, z + 2.7, "side_white", .006)
            for s0, s1 in ((a + .5, a + 2.6), (a + 3.1, b - .6)):
                sash(P, f, s0, s1, z + .04, z + 2.02, rng, "alu", .25, 2, False, .06)
            if rng.random() < .8:
                P.b(f, b - .55, b - .12, .12, .42, z + .02, z + .58, "unit_white", .01)
            if rng.random() < .45:
                s = a + rng.uniform(.6, 2.0)
                for t in range(rng.integers(2, 6)):
                    P.b(f, s + t * .45, s + t * .45 + .36, .9, .92, z + 1.0, z + 1.75, rng.choice(["cloth_wash_a", "cloth_wash_b", "cloth_wash_c"]), .003)
                P.m.tube(f.p([[a + .2, .91, z + 1.78], [b - .2, .91, z + 1.78]]), .015, "alu", 5, caps=False)
            P.b(r, a + 1.0, a + 1.95, -.02, .03, z, z + 2.1, "door_steel", .006), P.b(r, a + 1.05, a + 1.12, .03, .07, z + .95, z + 1.1, "alu", .004)
            sash(P, r, a + 2.7, a + 3.9, z + .95, z + 2.0, rng, "alu", .3, 2, False, .05)
            P.b(r, a + 2.68, a + 3.92, .12, .14, z + .92, z + 2.03, "alu", .004) if rng.random() < .4 else None
            P.b(r, a + 4.3, a + 4.75, 0, .22, z, z + 1.7, "door_steel", .006)
    for s in np.linspace(-L / 2 + .4, L / 2 - .4, k + 1):
        P.m.tube([[s, -W / 2 + .12, .1], [s, -W / 2 + .12, n * 2.9 + .3]], .05, "unit_white", 6, caps=False)
    P.b(X, -L / 2 - .02, L / 2 + .02, -W / 2 + 1.4, -W / 2 + 1.6, n * 2.9 + .6, n * 2.9 + 1.0, "side_white", .01)
    return P.done()


def skyline():
    """The town further out, one ring of plain blocks that only their outlines tell of."""
    rng, P = rng_of("skyline"), Part("skyline")
    for k in range(620):
        a, r = rng.uniform(0, 2 * np.pi), rng.uniform(330, 1500)
        L, W, h = rng.uniform(9, 46), rng.uniform(8, 18), float(rng.choice([6, 7, 8, 12, 15, 20, 30, 42], p=[.2, .2, .15, .15, .12, .1, .05, .03]))
        f = Frame((r * math.cos(a), r * math.sin(a), 0), (math.cos(b := rng.choice([0, 1.571]) + rng.normal(0, .05)), math.sin(b), 0))
        P.b(f, -L / 2, L / 2, -W / 2, W / 2, -1, h, m := rng.choice(["side_white", "side_cream", "side_grey", "side_brick", "concrete"]), .05)
        P.b(f, -L / 2 - .2, L / 2 + .2, -W / 2 - .2, W / 2 + .2, h, h + .6, "roof_dark" if h < 10 else m, .05)
        for z in np.arange(1.2, h - 1.2, 3.0):
            for d in (-1, 1):
                P.b(f, -L / 2 + .8, L / 2 - .8, d * W / 2 - .03, d * W / 2 + .03, z, z + 1.3, "pane_dark", 0)
    return P.done()


# ------------------------------------------------------------------ the road outside
def pole():
    """A concrete pole of 11 m with its cross arms, insulators, a transformer, a street lamp over the road (-y side), and 30 m of wires to the next one."""
    P = Part("utility_pole")
    H, rng = 11.0, rng_of("pole")
    P.m.cyl(X, .165, -.2, H, "pole_grey", 24, r1=.10)
    for z in np.arange(2.2, H - 1, .45):                                 # steps for whoever climbs it
        a = (z / .45 % 2) * math.pi
        P.m.tube([[0, .10 * math.cos(a), z], [0, .30 * math.cos(a), z + .02]], .010, "galv", 6)
    P.b(FRONT, -.12, .12, .155, .17, 1.4, 2.3, "sign_amber", .004)      # yellow against cars, and the number of the pole
    for k in range(3):
        P.b(FRONT, -.12, .12, .169, .172, 1.45 + k * .3, 1.58 + k * .3, "sign_ink", .001)
    P.b(FRONT, -.10, .10, .150, .162, 2.6, 2.95, "unit_white", .004)
    letters(P, FRONT, 0, 2.86, "教 7", .07, "sign_ink", d=.162, font=SANS, depth=.002)
    wires = []
    for z, w, n in ((10.6, 1.0, 3), (8.6, .8, 3)):
        P.b(X, -.04, .04, -w, w, z - .04, z + .04, "galv", .006)
        P.m.tube([[.0, -.1, z - .5], [.0, -w * .7, z - .05]], .014, "galv", 6)
        for y in np.linspace(-w + .12, w - .12, n):
            y += .18 if abs(y) < .1 else 0
            P.m.lathe(X.at(0, y, z + .04), [(.03, 0), (.055, .02), (.03, .05), (.05, .07), (.03, .11), (.02, .15), (.0001, .155)], "unit_white", 12)
            wires.append((y, z + .19, .008 if z > 10 else .011, .5))
    P.m.cyl(X.at(.05, .42, 0), .24, 7.0, 7.85, "unit_grey", 24)           # the transformer
    for a in (-.1, .1):
        P.m.lathe(X.at(.05 + a, .42, 7.85), [(.035, 0), (.05, .03), (.03, .06), (.05, .09), (.02, .16), (.0001, .165)], "unit_white", 12)
        P.m.tube([[.05 + a, .42, 8.0], [.05 + a, .30, 8.35], [0, .2, 8.62]], .008, "wire_black", 6)
    P.b(X, -.05, .15, .05, .45, 6.95, 7.0, "galv", .005), P.b(X, -.05, .15, .05, .2, 7.7, 7.75, "galv", .005)
    for z, r in ((6.3, .022), (5.9, .03), (5.55, .018)):                  # telephone and television
        P.b(X, -.03, .03, -.3, .3, z - .02, z + .02, "galv", .004)
        wires.append((-.25, z - .02, r, .42))
    P.b(X, .45, 1.15, -.33, -.17, 5.74, 5.92, "wire_black", .03)         # a joint box hangs on the wire
    for y, z, r, sag in wires:
        t = np.linspace(0, 1, 15)
        P.m.tube(np.c_[t * 30, np.full(15, y), z - sag * 4 * t * (1 - t)], r, "wire_black", 5, caps=False)
    P.m.tube([[0, -.1, 5.0], [0, -.5, 5.35], [0, -1.1, 5.45]], .022, "galv", 8)
    P.b(X, -.09, .09, -1.55, -1.0, 5.40, 5.50, "unit_grey", .02), P.b(X, -.07, .07, -1.5, -1.1, 5.39, 5.402, "yard_lens", .002)
    P.m.tube([[.09, .15, .3], [.09, .14, 3.2], [.08, .13, 6.9]], .025, "unit_grey", 8)
    return P.done()


def mirror_post():
    """An orange post with a round mirror for a corner without a view."""
    P = Part("corner_mirror")
    P.m.cyl(X, .038, 0, 2.9, "post_orange", 16)
    P.b(X, -.15, .15, -.15, .15, -.05, .06, "concrete", .02)
    f = Frame((0, -.10, 2.45), (1, 0, 0), (0, -.10, .995), (0, -.995, -.10))
    P.m.lathe(f, [(.0001, -.06), (.25, -.05), (.33, -.02), (.335, .02), (.325, .03), (.312, .022)], "post_orange", 40, 60)
    q = np.linspace(1, 0, 12)
    P.m.lathe(f, [(.312 * max(t, 1e-4), .02 + .035 * (1 - t * t)) for t in q], "mirror_steel", 48, 80)
    P.b(FRONT, -.34, .34, .06, .12, 2.80, 2.84, "post_orange", .01)
    P.b(FRONT, -.14, .14, .05, .06, 1.75, 1.95, "sign_paper", .004)
    letters(P, FRONT, 0, 1.85, "注意", .10, "sign_scarlet", d=.06, font=HEAVY, depth=.002)
    return P.done()


def guard():
    """4 m of white guard rail along x, its face to -y."""
    P = Part("guard_rail")
    for x in (-2, 0):
        P.m.cyl(X.at(x, .10, 0), .057, 0, .74, "rail_white", 14)
    z = np.array([.42, .45, .50, .55, .60, .65, .70, .73])
    d = np.array([.0, .03, .045, .0, .0, .045, .03, .0])
    a = np.stack((np.c_[np.full(8, -2.0), -d, z], np.c_[np.full(8, 2.0), -d, z]))
    P.m.quads(np.stack((a[0, :-1], a[1, :-1], a[1, 1:], a[0, 1:]), 1), "rail_white")
    P.m.quads(np.stack((a[1, :-1], a[0, :-1], a[0, 1:], a[1, 1:]), 1) + [0, .003, 0], "rail_white")
    for x in (-2, 0):
        P.b(X, x - .05, x + .05, 0, .06, .5, .62, "rail_white", .005)
    return P.done()


# ------------------------------------------------------------------ the school
def vending(P, x, y, seed, body):
    """A drinks machine, 1 m wide, looking to -y."""
    rng, f = rng_of("vending", seed), FRONT.at(x, -y, 0)
    P.b(f, -.52, .52, -.72, 0, .06, 1.83, body, .015), P.b(f, -.46, .46, -.68, -.04, 0, .06, "pane_dark", .004)
    P.b(f, -.46, .46, 0, .006, .82, 1.74, "vending_lit", .002)
    for j, z in enumerate((1.44, 1.16, .88)):
        P.b(f, -.45, .45, .004, .05, z - .02, z, "unit_white", .003)
        for i in range(10):
            s, w = -.405 + i * .09, .026
            c = rng.choice(["can_a", "can_b", "can_c", "can_d", "can_e"])
            P.m.cyl(f.at(s, .03, z), w, 0, .16 if j else .20, str(c), 10)
            P.b(f, s - .025, s + .025, .05, .054, z - .05, z - .025, "vending_lit", .001)
    P.b(f, -.47, .47, 0, .03, 1.74, 1.80, "unit_white", .004)
    P.b(f, -.46, .15, 0, .02, .30, .62, "pane_dark", .01), P.b(f, .22, .44, 0, .02, .55, .76, "unit_grille", .006), P.b(f, .25, .33, .02, .03, .64, .70, "alu", .002), P.b(f, .28, .42, 0, .02, .32, .46, "pane_dark", .006)


def bench(P, x, y, L=1.8):
    f = FRONT.at(x, -y, 0)
    for s in (-L / 2 + .2, L / 2 - .2):
        P.b(f, s - .03, s + .03, -.22, .20, 0, .38, "pane_dark", .008), P.b(f, s - .03, s + .03, -.26, -.20, .3, .82, "pane_dark", .008)
    for k in range(4):
        P.b(f, -L / 2, L / 2, -.20 + k * .10, -.12 + k * .10, .38, .41, "can_b", .008)
    for z in (.55, .68):
        P.b(f, -L / 2, L / 2, -.225, -.195, z, z + .09, "can_b", .008)


def planter(P, x, y, L, seed):
    P.b(X, x - L / 2, x + L / 2, y - .22, y + .22, 0, .42, "brick_red", .015), P.b(X, x - L / 2 + .05, x + L / 2 - .05, y - .17, y + .17, .42, .425, "gravel", 0)
    for k, s in enumerate(np.arange(x - L / 2 + .25, x + L / 2 - .1, .42)):
        shrub(P, s, y, .22, .40, f"p{seed}{k}", z=.36)


def school():
    """42 x 8 m, two storeys: hall with a glass front and a canopy in the middle, class rooms, stairs outside, machines on the roof."""
    P, rng = Part("school_house"), rng_of("school")
    L, W = 42.0, 8.0
    F = sides(L, W)
    m = "wall_cream"
    for i, (f, l) in enumerate(F):
        for k in range(2):
            z, holes = .15 + k * 3.5, []
            n = round(l / 2.1) if l > 20 else 3
            for j in range(n):
                c = -l / 2 + (j + .5) * l / n
                if i == 0 and k == 0 and abs(c) < 5.6 or i == 3 and k == 1 and j == 1 or i == 2 and k == 0 and j == 1:
                    continue
                w = .85 if l > 20 else .6
                holes.append((c - w, c + w, z + .85, z + 2.6, 2))
            if i == 0 and k == 0:
                holes += [(-5.2, -1.6, z + .02, z + 2.75, 3), (1.6, 5.2, z + .02, z + 2.75, 3), (-1.4, 1.4, z + .02, z + 2.75, 2)]
            wall(P, f, l, z, z + 3.5, holes, m, rng, "alu", lit=.38)
            for s0, s1, z0, z1, *_ in holes:                             # a thin moulding casts a line of shadow over every window
                P.b(f, s0 - .08, s1 + .08, 0, .05, z1 + .03, z1 + .09, m, .008)
        P.b(f, -l / 2 - .02, l / 2 + .02, 0, .03, 3.40, 3.62, "wall_blue", .005)
        P.b(f, -l / 2 - .03, l / 2 + .03, -.3, .05, -.1, .15, "concrete", .015)
        for s in (-20.7, -12.6, -6.3, 6.3, 12.6, 20.7) if l > 20 else (-3.7, 3.7):
            P.m.tube(f.p([[s, .07, .12], [s, .07, 7.1]]), .045, "unit_white", 10)
            for z in (1.0, 3.0, 5.0, 6.8):
                P.b(f, s - .07, s + .07, 0, .11, z, z + .03, "galv", .004)
    P.b(X, -L / 2 + .2, L / 2 - .2, -W / 2 + .2, W / 2 - .2, 6.95, 7.15, "concrete", .01)
    for a, b, c, d in ((-L / 2, L / 2, -W / 2, -W / 2 + .2), (-L / 2, L / 2, W / 2 - .2, W / 2), (-L / 2, -L / 2 + .2, -W / 2, W / 2), (L / 2 - .2, L / 2, -W / 2, W / 2)):
        P.b(X, a, b, c, d, 7.1, 7.75, m, .01)
        P.b(X, a - .03, b + .03, c - .03, d + .03, 7.75, 7.80, "alu", .01)
    f = F[0][0]
    # canopy, steps, doormat, lights and signs of the entrance
    P.b(f, -5.5, 5.5, 0, 2.4, 3.05, 3.3, "panel_white", .02), P.b(f, -5.52, 5.52, 0, 2.43, 3.3, 3.36, "alu", .01)
    for s in (-3.4, 0, 3.4):
        P.b(f, s - .5, s + .5, 1.1, 1.3, 3.035, 3.052, "yard_lens", .003)
    for s in (-5.2, 5.2):
        P.m.cyl(X.at(s, -W / 2 - 2.2, 0), .07, 0, 3.05, "panel_white", 20), P.m.cyl(X.at(s, -W / 2 - 2.2, 0), .10, 0, .05, "alu", 20)
    P.b(f, -5.6, 5.6, 0, 2.5, -.06, .10, "paver_mid", .012), P.b(f, -1.3, 1.3, .3, 1.3, .10, .112, "mat_dark", .004)
    P.b(f, 5.5, 7.1, 0, 2.5, -.06, .02, "paver_mid", .01)
    letters(P, f, 0, 7.05, "自動車教習所", .75, "wall_blue", d=.0, font=HEAVY, depth=.06)
    letters(P, f, 0, 3.27, "受付・配車", .17, "wall_blue", d=2.43, font=HEAVY, depth=.012)
    P.b(f, 7.4, 9.6, .0, .06, .95, 2.15, "alu", .012), P.b(f, 7.46, 9.54, .055, .065, 1.01, 2.09, "sign_paper", .003)      # the notice board
    letters(P, f, 8.5, 1.99, "本日の教習・検定", .12, "sign_navy", d=.066, font=HEAVY, depth=.002)
    for r in range(3):
        for c in range(5):
            P.b(f, 7.56 + c * .39, 7.56 + c * .39 + .30, .065, .068, 1.08 + r * .28, 1.08 + r * .28 + .21, rng.choice(["unit_white", "cloth_wash_b", "cloth_wash_c"]), .001)
    g = Frame(f.p([-8.5, .0, 5.25]), f.t, f.up, f.n)                      # the clock
    P.m.lathe(g, [(.46, 0), (.46, .08), (.43, .10), (.42, .085), (.0001, .085)], "sign_ink", 48), P.m.lathe(g, [(.415, .086), (.0001, .088)], "sign_paper", 48)
    for k in range(12):
        a = k * math.pi / 6
        q = f.at(-8.5 + .36 * math.sin(a), .09, 5.25 + .36 * math.cos(a))
        P.b(q, -.012, .012, 0, .003, -.03, .03, "sign_ink", .001)
    for a, l, w in ((-.95, .22, .020), (.05, .33, .014)):
        P.m.tube([f.p([-8.5, .097, 5.25]), f.p([-8.5 + l * math.sin(a), .097, 5.25 + l * math.cos(a)])], w, "sign_ink", 6)
    # in front of it: drinks, benches, flowers
    for i, b in enumerate(("can_a", "unit_white")):
        vending(P, -7.0 - i * 1.15, -W / 2 - .85, i, b)
    P.b(X, -9.9, -9.3, -W / 2 - .7, -W / 2 - .2, 0, .95, "can_b", .02)
    bench(P, 7.0, -W / 2 - .55), bench(P, 9.4, -W / 2 - .55)
    planter(P, -13.5, -W / 2 - .5, 3.0, 1), planter(P, 13.5, -W / 2 - .5, 3.0, 2), planter(P, 17.5, -W / 2 - .5, 3.0, 3), planter(P, -17.5, -W / 2 - .5, 3.0, 4)
    # what a roof carries
    P.b(X, 12, 16, -1.5, 1.5, 7.15, 9.6, m, .02), P.b(X, 11.8, 16.2, -1.7, 1.7, 9.6, 9.72, "concrete", .02), P.b(X, 11.96, 12, -.45, .45, 7.2, 9.2, "door_steel", .005)
    for k in range(6):
        u = FRONT.at(-15 + k * 1.5, 1.0, 7.25)
        P.b(u, -.6, .6, -.4, .4, 0, 1.6, "unit_white", .02)
        P.m.lathe(X.at(-15 + k * 1.5, -1.0, 8.85), [(.36, 0), (.36, .05), (.33, .05), (.33, .01), (.0001, .01)], "unit_grille", 24)
        for z in np.arange(.15, 1.5, .09):
            P.b(u, -.52, .52, .4, .41, z, z + .03, "unit_grille", .001)
    P.b(X, 17.2, 19.2, -1.0, 1.0, 7.3, 8.9, "unit_white", .1)
    for y in (-W / 2 + .5, W / 2 - .5):
        P.m.tube([[-L / 2 + .5, y, 8.1], [11, y, 8.1]], .02, "galv", 8), P.m.tube([[-L / 2 + .5, y, 7.8], [11, y, 7.8]], .015, "galv", 8)
        for s in np.arange(-L / 2 + .5, 11.1, 1.75):
            P.m.tube([[s, y, 7.15], [s, y, 8.1]], .018, "galv", 8)
    # stairs outside, at the left end
    q = F[3][0]
    P.b(q, -.6, .6, -.02, .03, 3.65, 5.75, "door_steel", .006), P.b(F[2][0], -.6, .6, -.02, .03, .15, 2.25, "door_steel", .006)
    P.b(q, -.8, 3.0, 0, 1.3, 3.53, 3.62, "galv", .006)
    n = 18
    for k in range(n):
        s, z = -.8 - (k + 1) * .27, 3.62 - (k + 1) * 3.62 / (n + 1)
        P.b(q, s, s + .29, .08, 1.22, z - .03, z, "galv", .004)
    for d in (.08, 1.22):
        P.m.tube(q.p([[-.8, d, 3.56], [-.8 - n * .27, d, .1]]), .05, "galv", 8), P.m.tube(q.p([[3.0, d, 4.62], [-.8, d, 4.62], [-.8 - n * .27, d, 1.15]]), .022, "galv", 8) if d > 1 else None
    for s in np.linspace(-.8, 3.0, 5):
        P.m.tube(q.p([[s, 1.22, 3.6], [s, 1.22, 4.62]]), .016, "galv", 6)
    for s in np.linspace(-.8 - n * .27, -.8, 6)[:-1]:
        z = .1 + (s + .8 + n * .27) / (n * .27) * 3.5
        P.m.tube(q.p([[s, 1.22, z], [s, 1.22, z + 1.05]]), .016, "galv", 6)
    for s in (2.9, -.7):
        P.m.cyl(Frame(q.p([s, 1.2, 0])), .05, 0, 3.55, "galv", 12)
    for s in (-13.0, -10.5, 10.5, 13.0, 15.5):
        cooler(P, F[1][0], s, 0)
    return P.done()


def shed():
    """8 x 5 m, near the level crossing: tools and tyres of the school."""
    P, rng = Part("small_house"), rng_of("shed")
    F = sides(8.0, 5.0)
    holes = [[(-3.4, -2.0, 1.0, 2.1, 2), (.0, 1.4, 1.0, 2.1, 2)], [(-3.0, -1.4, 1.0, 2.1, 2), (1.2, 2.8, 1.0, 2.1, 2)], [(-1.6, -.2, 1.0, 2.1, 2)], [(-.6, .6, 1.2, 2.1, 2)]]
    for (f, l), h in zip(F, holes):
        wall(P, f, l, .1, 2.9, h, "side_grey", rng)
        P.b(f, -l / 2 - .02, l / 2 + .02, -.3, .03, -.1, .12, "concrete", .012)
        for z in np.arange(.35, 2.8, .2):                                # boards
            for a, b in zip([-l / 2, *[q[1] + .05 for q in sorted(h)]], [*[q[0] - .05 for q in sorted(h)], l / 2]):
                P.b(f, a, b, 0, .008, z, z + .012, "joint_grey", 0)
    f = F[0][0]
    P.b(f, 2.2, 3.15, -.02, .035, .12, 2.15, "door_steel", .006), P.b(f, 2.28, 2.36, .035, .08, 1.0, 1.14, "alu", .004), P.b(f, 2.05, 3.3, 0, .7, 2.35, 2.40, "alu", .01), P.b(f, 2.0, 3.35, 0, 1.0, -.1, .08, "concrete", .015)
    slope(P, [[-4.35, -2.95, 2.95], [4.35, -2.95, 2.95]], [[-4.35, 2.9, 3.5], [4.35, 2.9, 3.5]], "roof_steel", 14, .12, .01)
    for s in (-1, 1):
        q = np.array([[s * 4.0, -2.5, 2.88], [s * 4.0, 2.5, 2.88], [s * 4.0, 2.5, 3.42]])
        P.m.add(q if s > 0 else q[::-1], np.tile([s, 0, 0.0], (3, 1)), [[0, 1, 2]], "side_grey")
    P.m.quads([[[4, 2.5, 2.88], [-4, 2.5, 2.88], [-4, 2.5, 3.42], [4, 2.5, 3.42]]], "side_grey")
    gutter(P, (-4.35, -2.98), (4.35, -2.98), 2.86, [((-3.9, -2.56), (-3.9, -2.98))], "alu")
    cooler(P, F[3][0], 1.4, 0), meter(P, F[2][0], 1.6, 1.4, 2.8)
    for k in range(4):                                                   # old tyres
        P.m.lathe(X.at(-4.55, -1.2, .02 + k * .2), [(.2, .01), (.29, 0), (.315, .04), (.315, .15), (.29, .19), (.2, .18), (.18, .1), (.2, .01)], "tyre", 28)
    return P.done()


CARS = (("kei", "car_white", ("足立 581", "ひ", "62-14")), ("compact", "car_silver", ("品川 502", "め", "17-03")), ("prius", "car_blue", ("品川 301", "つ", "44-90")), ("compact", "car_red", ("練馬 501", "ぬ", "80-52")))


def car(i):
    """A neighbour's car, parked: (mesh, glass)."""
    from cars_hd import assemble
    from cars_hd import build as make
    kind, paint, plate = CARS[i]
    solid, glass = assemble(*make(kind, paint, .022, 2, .009, plate, ""))
    solid.mats = ["panel_white" if MAT[m]["kind"] == "light" else m for m in solid.mats]
    solid.name, glass.name = f"town_car_{i + 1}", f"town_car_{i + 1}_glass"
    return solid, glass


def build():
    yield school()
    yield shed()
    yield from houses()
    yield flats("flats_a", 44.0, 11.0, 10, "side_cream", 1)
    yield flats("flats_b", 30.0, 12.0, 7, "side_brick", 2)
    yield skyline()
    yield pole()
    yield mirror_post()
    yield guard()
