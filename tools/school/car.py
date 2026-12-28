"""The driving school's car: a white four-door saloon with everything the learner and the instructor touch or read.

What moves is a mesh of its own with its pivot at the origin; build() also returns where each one sits, about which axis it
turns and by how much. Sizes come from Content/Exam/school_car.json, which the game reads as well.
Axes: x forward, y left, z up, metres, ground at 0, middle of the wheelbase at 0. The driver sits on the right (y < 0).
"""
import json
import math
import os
import sys

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [os.path.join(HERE, "..", "ginza"), os.path.join(HERE, "..", "vehicles")]
import cars as C                                                         # noqa: E402
import cars_hd as H                                                      # noqa: E402
from carlib import FRONT, REAR, SIDE, TOP, Art, Body, Parts, curve, grad, line, mesh_sdf, rbox, rpoly, smax, smin   # noqa: E402
from facade import HEAVY, LATIN_SANS                                     # noqa: E402
from kit import Frame, Mesh, put_text                                    # noqa: E402
import bodywork as W                                                     # noqa: E402
import cabin                                                             # noqa: E402
from shapes import clip, dense, facing, local, pane, put, rebuilt, ring, root, rrect, seg2, slab, solid, stamp      # noqa: E402

NUMBERS = os.path.join(HERE, "..", "..", "unreal", "TokyoTaxi", "Content", "Exam", "school_car.json")
SIZE = json.load(open(NUMBERS, encoding="utf-8"))["size"]

EYE = np.array([-.08, -.36, 1.155])                                      # the learner's eyes, and the instructor's
EYE2 = np.array([-.12, .36, 1.155])
WHEEL, TILT = np.array([.33, -.36, .876]), .42                           # steering wheel: middle, lean
DIALS = (.705, -.36, .880, .34)                                          # instrument cluster: x, y, z, lean
FLOOR = .27
THICK = .045                                                             # from the paint to the lining


# --------------------------------------------------------------------- body
SIDES = [[(.895, .992), (.165, 1.372), (-.185, 1.392), (-.185, .982)], [(-.275, .982), (-.275, 1.390), (-.80, 1.362), (-.965, 1.315), (-.965, .992)],
         [(-1.005, .996), (-1.005, 1.298), (-1.17, 1.215), (-1.315, 1.095), (-1.285, 1.008)]]                                                      # windows, x and z
FRONT_SCREEN, REAR_SCREEN = C.sym((.715, 1.0), (.592, 1.372)), C.sym((.664, 1.086), (.545, 1.365))                                                 # y and z


DOOR = [(.885, .27), (.925, .975), (.165, 1.398), (-.232, 1.422), (-.232, .27)]      # outline of the front doors on the paint
DOOR_IN = [(.868, .335), (.902, .975), (.165, 1.388), (-.212, 1.407), (-.212, .335)]    # and on the lining
HINGE = np.array([.880, -.795, 0])                                       # of the driver's door; it opens towards -y


class School(Body):
    def liner(self, x, y, z):
        """The cabin, going on over the parcel shelf to the rear window."""
        d = self.solid(x, y, z) + THICK
        d = np.maximum(d, x - self.dash_x)
        d = np.maximum(d, np.minimum(self.cabin_r - x, self.shelf - z))
        return np.maximum(d, self.cabin_floor - z)


def shape():
    s = SIZE
    b = School(W=s["width"], H=s["height"], wb=s["wheelbase"], front=s["front_overhang"], rear=s["length"] - s["wheelbase"] - s["front_overhang"], tyre=s["tyre_radius"], arch=.345, tumble=.155, wg_belt=.785,
               prof=curve((.17, .93), (.30, .965), (.58, 1.0), (.80, .99), (.97, .945)),
               deck=curve((-2.35, .90), (-2.2, 1.01), (-1.95, 1.045), (-1.6, 1.03), (0, .95), (1.0, .985), (1.4, .945), (1.8, .872), (2.05, .785), (2.2, .69)),
               belt=curve((-2, .985), (1.2, .955)),
               roof=curve((-1.75, 1.20), (-1.35, 1.345), (-.95, 1.425), (-.35, 1.46), (.1, 1.445), (.45, 1.375), (.7, 1.30)),
               windshield=curve((.90, 1.22), (1.0, 1.06), (1.2, .66), (1.30, .46), (1.36, .33), (1.46, .06)),
               backlight=curve((.95, -1.93), (1.05, -1.75), (1.2, -1.46), (1.35, -1.12), (1.46, -.78)),
               nose=curve((.2, -.10), (.30, -.015), (.46, 0.0), (.60, -.018), (.70, -.07), (.80, -.19)),
               tail=curve((.2, -.10), (.34, 0.0), (.55, 0.0), (.66, -.03), (.80, -.05), (.95, -.05), (1.03, -.025)),
               front_bow=.27, rear_bow=.17, k_edge=.085, k_roof=.10, k_end=.10, k_belt=.03, crease=((.82, .010, .028), (.38, .010, .04)),
               dash_x=1.13, cabin_r=-1.27, cabin_floor=FLOOR, shelf=.965)
    a = Art()
    C.windows(a, SIDES, trim=.018,
              pillars=[[(-.18, .975), (-.18, 1.397), (-.28, 1.397), (-.28, .975)], [(-.96, .985), (-.96, 1.32), (-1.01, 1.30), (-1.01, .985)]])
    d1 = DOOR
    d2 = [(-.232, .27), (-.232, 1.422), (-.86, 1.388), (-1.12, 1.283), (-1.365, 1.09), (-1.36, .97), (-1.22, .77), (-1.02, .57), (-.935, .27)]
    C.door_lines(a, d1, d2)
    a.add("black", SIDE, line([(.93, .963), (-1.34, .982)], .012), box(-.95, .1, .95, .205))
    C.screen(a, FRONT, FRONT_SCREEN, .02)
    C.screen(a, REAR, REAR_SCREEN, .022)
    for r, g, h, v in ((FRONT, FRONT_SCREEN, .022, .009), (REAR, REAR_SCREEN, .026, .012)):      # the dark edge: h at the sides, v above and below, where the glass leans
        g = rpoly(g, .05)
        x0, z0, x1, z1 = g.bounds
        W.draw(a, "frit", r, g.buffer(.002).difference(shapely.affinity.scale(g, 1 - 2 * h / (x1 - x0), 1 - 2 * v / (z1 - z0), origin="center")))
    W.draw(a, "frit", FRONT, rpoly([(-.10, 1.40), (-.065, 1.330), (.065, 1.330), (.10, 1.40)], .010))      # where the mirror is glued on
    W.art_of(b, a)
    return b, a


PLATES = []                                                              # x, z, which way it faces


def plates(m, number):
    for at in PLATES:
        H.plate(m, *at, ("品川 800", "さ", number), False)


def exterior(M):
    b, art = shape()
    step, tol, pad = .017, .0045, .06
    v, _, t = mesh_sdf(b, (b.x_r - pad - .1, -b.hw - .08, b.floor - .04), (b.x_f + pad + .1, b.hw + .08, b.H + .06), step, None, 3)
    S = H.Skin(b, art, v, t, 1.0, W.LAYERS)
    W.regions(b, S)
    S.refine(3, tol)
    S.cut()
    n = S.normals(.0001)                                                 # the lines are thin and dark: no bright edges beside them
    H.panels(M["body"], M["body_glass"], S, n, W.fit(M, b, S, n), b, "car_white", "car_glass_front", False)
    W.fittings(M, b)
    lining(M["body"], b)
    part_door(M, b)
    m, g = M["body"], M["body_glass"]
    P, D = Parts(), Parts()                                              # D: what moves with the driver's door
    P.box("frame", (0, 0, b.floor + .01), (b.wb / 2 - b.arch - .02, b.hw * .86, .02), .015)
    P.cyl("metal", (-1.95, -.52, b.floor + .06), (-2.215, -.52, b.floor + .05), .024)
    for k in (1, -1):
        for x, z in ((-.10, .845), (-1.08, .855)):                       # door handles
            y = float(b.width(np.array([x]), np.array([z]))[0])
            def grip(X, Y, Z, x=x, y=y, z=z, k=k):                        # a bar to reach behind, bowed away from the door, on two feet
                p, out, q = X - x, k * Y - y, Z - z
                bow = .024 - .010 * (p / .098) ** 2
                d = np.sqrt((np.maximum(np.abs(p) - .086, 0)) ** 2 + ((out - bow) * 1.25) ** 2 + (q * .82) ** 2) - .0118
                for e in (-.078, .078):
                    d = smin(d, rbox((p - e, out, q), (0, .006, 0), (.013, .014, .0105), .008), .012)
                return d
            to = M["door"] if k < 0 and x > -.5 else m
            solid(to, "car_white", grip, (x - .11, min(k * (y - .012), k * (y + .045)), z - .024), (x + .11, max(k * (y - .012), k * (y + .045)), z + .024), .0032)
            pan = on_side(b, x, z, k, .064, .027)                        # the hollow behind it
            to.quads(pan, "door_pan")
        if k > 0:
            mirror_case(P, m, g, k)
        else:
            mirror_case(D, M["door"], M["door"], k)
    H.parts(m, P, "car_white", g)
    H.parts(M["door"], D, "car_white", g)
    # number plates of a vehicle for special use, and the school's boards
    zf, zr = .415, .80
    PLATES[:] = [(b.x_f + float(b.nose(zf)) + .014, zf, 1), (b.x_r - float(b.tail(zr)) - .014, zr, -1)]
    plates(m, "20-26")
    for x, y, z, face, turn in ((b.x_f - .022, .345, .455, 1, 11), (b.x_r - .010, .33, .50, -1, -5)):
        f = Frame((x, y, z), (0, face, 0)).turn(-turn)
        m.box(f, -.165, .165, 0, .012, -.09, .09, "car_trim", .004)
        m.box(f, -.155, .155, .012, .0145, -.08, .08, "panel_white", .002)
        put_text(m, f.at(0, .0145, 0), "教習車", HEAVY, .098, "dash", depth=.0008)
        for s in (-.09, .09):
            m.box(f, s - .012, s + .012, -.05, 0, -.03, .03, "car_trim", .003)
    # wipers
    ws = lambda y, z: float(b.windshield(z)) - b.ws_bow * (abs(y) / b.hw) ** 2.2 + .016
    for name, y0, y1, up in (("wipe_driver", -.02, -.62, 86), ("wipe_side", .55, .02, 80)):
        wiper(M[name], ws, name, y0, y1, up)
    # stop lamp in the rear window
    f = Frame((-1.565, 0, 1.052), (0, -1, 0))
    m.box(f, -.10, .10, -.03, .02, -.06, .042, "car_trim", .006)
    m.box(f, -.085, .085, .02, .023, .016, .036, "stop_lamp", .001)
    return b


WIPERS = {}                                                              # name: pivot, axis, degrees from where it rests to the other end, where it rests, first and last metre that it wipes


def wiper(m, ws, name, y0, y1, up):
    """Arm and blade as they rest at the foot of the windscreen, about their pivot. They turn about the normal of the plane through the pivot and both ends of the sweep."""
    on = lambda y, z: np.array([ws(y, z), y, z])
    z0, reach, side = 1.000, abs(y1 - y0), math.copysign(1, y1 - y0)
    o = on(y0, z0)

    def tip(deg, r):                                                     # on the glass, r from the pivot
        a, k = math.radians(deg), 1.0
        for _ in range(12):
            q = on(y0 + side * r * k * math.cos(a), z0 + r * k * math.sin(a))
            k *= r / np.linalg.norm(q - o)
        return q
    rest, end = tip(4, reach), tip(4 + up, reach)
    axis = np.cross(rest - o, end - o)
    move = math.degrees(math.atan2(np.linalg.norm(axis), (rest - o) @ (end - o)))
    axis /= np.linalg.norm(axis)
    if axis[0] < 0:                                                      # always out of the glass
        axis, move = -axis, -move
    out = axis * .012
    blade = np.array([tip(4, reach * a) + out for a in np.linspace(.12, 1, 14)]) - o
    m.tube(blade, .0055, "car_trim", 8)
    m.tube(blade - axis * .008, .0035, "rubber", 6)
    u = (rest - o) / np.linalg.norm(rest - o)
    mid = blade[7]
    m.tube(np.array([axis * .012, axis * .030 + u * .05, axis * .034 + mid * .55, mid + axis * .012]), .0075, "car_trim", 8)
    m.box(Frame(mid, u, axis, np.cross(u, axis)), -.030, .030, -.004, .016, -.007, .007, "car_trim", .003)
    m.lathe(Frame(axis * -.02, u, np.cross(axis, u), axis), [(.0001, .055), (.013, .053), (.017, .046), (.018, 0)], "car_trim", 20)
    WIPERS[name] = (o, axis, move, u, (.12 * reach, reach))


def part_door(M, b):
    """Cuts the driver's door out of the body: its paint and its lining, with an edge all round on both sides of the gap, and its glass, which goes down on its own."""
    wall = lambda x, z: root(b, lambda a: (x, a, z), np.full(len(x), .95), np.full(len(x), .15))
    outer, inner = rpoly(DOOR, .05), rpoly(DOOR_IN, .045)

    def inside(g, x, z):
        p = shapely.points(x, z)
        return np.where(shapely.contains(g, p), 1, -1) * shapely.distance(g.exterior, p)
    for mat, v, n, u, t in rebuilt(M["body"]):
        c = v[t]
        near = (c[..., 1].max(1) < -.35) & (c[..., 0].max(1) > -.30) & (c[..., 0].min(1) < 1.0) & (c[..., 2].max(1) > .2)
        put(M["body"], mat, v, n, u, t[~near])
        if not near.any():
            continue
        q, i = np.unique(t[near], return_inverse=True)
        v, n, t = v[q], n[q], i.reshape(-1, 3)
        x, z = v[:, 0], v[:, 2]
        deep = wall(x, z) + v[:, 1]                                      # how far inside the paint
        d = np.where(b.solid(x, v[:, 1], z) > -.024, inside(outer, x, z), np.minimum(inside(inner, x, z), .12 - deep))
        v, n, keep, drop = clip(v, n, t, d)
        put(M["body"], mat, v, n, None, keep)
        put(M["door"], mat, v, n, None, drop)
    # the edges: from the paint to the lining, once for the door and once for the opening
    m = 240
    ring_ = lambda g, w: np.array([g.exterior.interpolate(k, normalized=True).coords[0] for k in w])
    w = np.arange(m) / m
    o, i = ring_(outer, w), ring_(inner, w)
    j = np.argmin(((i[None] - o[:, None]) ** 2).sum(2), 1)               # the point of the inner line next to each of the outer one
    i = i[j]
    at = lambda q, deep: np.c_[q[:, 0], -(wall(q[:, 0], q[:, 1]) - deep), q[:, 1]]
    mid = np.array([.3, -.75, .8])
    lined = at(i, 0)
    out = -grad(b, lined)[0]
    lined = lined + out * (root(b.liner, lambda s: (lined + out * s[:, None]).T, np.zeros(m), np.full(m, .09)) - .001)[:, None]
    for name, grow, deep, sign in (("door", -.005, .012, 1), ("body", .002, .012, -1)):
        e = np.roll(o, -1, 0) - np.roll(o, 1, 0)
        e = np.c_[e[:, 1], -e[:, 0]] / np.maximum(np.hypot(*e.T), 1e-9)[:, None]
        e *= np.where(((o - o.mean(0)) * e).sum(1) > 0, 1, -1)[:, None]
        rows = [at(o + e * grow, .001), at(o + e * grow, deep), lined]
        for A, B in zip(rows[:-1], rows[1:]):
            q = np.stack((A, np.roll(A, -1, 0), np.roll(B, -1, 0), B), 1)
            f = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
            f /= np.maximum(np.linalg.norm(f, axis=1), 1e-12)[:, None]
            flip = ((q.mean(1) - mid) * [1, 0, 1] * f).sum(1).mean() * sign < 0
            if flip:
                q, f = q[:, ::-1], -f
            M[name].quads(q, "car_white" if name == "door" else "rubber" if B is lined else "car_white", None, np.repeat(f[:, None], 4, 1))
    # the pane
    pane_ = rpoly(SIDES[0], .03).buffer(.03)
    for mat, v, n, u, t in rebuilt(M["body_glass"]):
        c = v[t].mean(1)
        k = (c[:, 1] < -.4) & shapely.contains(pane_, shapely.points(c[:, 0], c[:, 2])) & (mat == "car_glass_front")
        put(M["body_glass"], mat, v, n, u, t[~k])
        put(M["door_glass"], mat, v, n, u, t[k])


def pane_down(b):
    """The window goes down on an arc into the door: middle of the arc in the plane across the car, and degrees."""
    y = lambda z, deep: -(root(b, lambda a: (np.full(1, .3), a, np.full(1, z)), np.full(1, .95), np.full(1, .15))[0] - deep)
    a, c = np.array([y(.985, .003), .985]), np.array([y(1.372, .003), 1.372])
    A, B = np.array([y(.575, .022), .575]), np.array([y(.962, .022), .962])
    turn_ = math.atan2(*(B - A)[::-1]) - math.atan2(*(c - a)[::-1])
    R = np.array([[math.cos(turn_), -math.sin(turn_)], [math.sin(turn_), math.cos(turn_)]])
    p, q = (a + c) / 2, (A + B) / 2
    o = np.linalg.solve(np.eye(2) - R, q - R @ p)
    return [0, float(o[0]), float(o[1])], math.degrees(turn_)


def lining(m, b):
    """The inside of the body: cloth above, plastic below, open at the windows, with a frame round every opening."""
    v, n, t = mesh_sdf(b.liner, (b.cabin_r - .75, -b.hw, b.cabin_floor - .05), (b.dash_x + .05, b.hw, b.H + .03), .017)
    openings = []                                                        # drawing plane, outline, and the surfaces along the third axis
    for k in (1, -1):
        for i, w in enumerate(SIDES):
            openings.append((w, .030, lambda q, a, k=k: (q[:, 0], k * a, q[:, 1]), .95, .15, lambda p, k=k: (p[:, 0], p[:, 2], k * p[:, 1]), "car_trim"))
    openings.append((FRONT_SCREEN, .05, lambda q, a: (a, q[:, 0], q[:, 1]), 1.7, .1, lambda p: (p[:, 1], p[:, 2], p[:, 0]), "lining_light"))
    openings.append((REAR_SCREEN, .05, lambda q, a: (-a, q[:, 0], q[:, 1]), 2.05, .7, lambda p: (p[:, 1], p[:, 2], -p[:, 0]), "car_trim"))
    along = lambda p, w: lambda s: (p + w * s[:, None]).T
    for pts, r, make, far, near, plane, mat in openings:
        g = rpoly(pts, r)
        x, z, y = plane(v + n * root(b, along(v, n), np.full(len(v), .08), np.zeros(len(v)))[:, None])      # this spot seen from outside
        x0, z0, x1, z1 = g.bounds
        d = np.full(len(v), -1.0)
        k = (x > x0 - .1) & (x < x1 + .1) & (z > z0 - .1) & (z < z1 + .1) & (y > near)
        p = shapely.points(x[k], z[k])
        inside = shapely.contains(g, p)
        d[k] = np.where(inside, 1, -1) * shapely.distance(g.exterior, p)
        q = np.c_[x[k], z[k]]
        wall = root(b, lambda a: make(q, a), np.full(len(q), far), np.full(len(q), near))
        d[k] = np.minimum(d[k], .03 - np.abs(y[k] - wall))               # only this wall, not the one round the corner
        v, n, t, _ = clip(v, n, t, d)
        # frame: from the glass inwards, then a lip on the lining
        rows = []
        lip = .030 if near > .5 or far > 1 else .012                     # the two screens meet the lining at a slant
        for grow, deep in ((0, None), (0, .003), (lip, .003), (lip + .002, -.001)):
            o = dense(pts, r, 0)
            c = np.array(g.centroid.coords[0])
            if grow:
                e = np.roll(o, -1, 0) - np.roll(o, 1, 0)
                e = np.c_[e[:, 1], -e[:, 0]] / np.hypot(*e.T)[:, None]
                e *= np.where(((o - c) * e).sum(1) > 0, 1, -1)[:, None]
                o = o + e * grow
            p = np.stack(make(o, root(b, lambda s: make(o, s), np.full(len(o), far), np.full(len(o), near))), 1)
            w = -grad(b, p)[0]
            s = np.full(len(p), .006) if deep is None else root(b.liner, along(p, w), np.zeros(len(p)), np.full(len(p), .08)) + deep
            rows.append(p + w * s[:, None])
        mid = np.array([make(np.array([c]), np.array([near]))]).reshape(3)
        A, B = rows[1:3]                                                 # the lip faces the seats, and the rest goes on from it
        turned = (np.cross(np.roll(B, -1, 0) - A, B - np.roll(A, -1, 0)) * (mid - A)).sum() < 0
        for A, B in zip(rows[:-1], rows[1:]):
            q = np.stack((A, np.roll(A, -1, 0), np.roll(B, -1, 0), B), 1)
            w = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
            w /= np.maximum(np.linalg.norm(w, axis=1), 1e-12)[:, None]
            if turned:
                q, w = q[:, ::-1], -w
            s = w + np.roll(w, 1, 0)
            s /= np.maximum(np.linalg.norm(s, axis=1), 1e-9)[:, None]
            nn = np.stack((s, np.roll(s, -1, 0), np.roll(s, -1, 0), s), 1)
            nn = nn if (q[0, 0] == A[0]).all() else nn[:, ::-1]
            foot = (q[:, :, 2].mean(1) < 1.055) & (far > 1) & (far < 2)     # at the foot of the windscreen the dark plastic of the dashboard goes on up to the glass
            for k, use in ((foot, "dash_soft"), (~foot, mat)):
                if k.any():
                    m.quads(q[k], use, None, nn[k])
    v, n, t, _ = clip(v, n, t, v[:, 0] - (b.dash_x - .03))               # open towards the engine: the dashboard stands there
    line_ = np.maximum(.965 + .075 * np.clip((v[:, 0] - .68) / .2, 0, 1), np.where((np.abs(v[:, 1]) > .5) & (v[:, 0] > b.cabin_r), 1.004, 0))
    line_ = np.where(v[:, 0] > .84, np.maximum(line_, 1.055), line_)
    v, n, low, high = clip(v, n, t, v[:, 2] - line_)
    for q, mat in ((low, "door_card"), (high, "lining_light")):
        u, i = np.unique(q, return_inverse=True)
        m.add(v[u], -n[u], i.reshape(-1, 3)[:, ::-1], mat)


# ------------------------------------------------------------------ mirrors
def aim(at, eye, view):
    """Normal of a mirror at `at` in which `eye` sees what lies in direction `view`."""
    e, v = np.asarray(eye, float) - at, np.asarray(view, float)
    n = e / np.linalg.norm(e) + v / np.linalg.norm(v)
    return n / np.linalg.norm(n)


def looking(at, n):
    """Frame of a surface with normal n: s to the right for someone who looks at it, z up."""
    t = np.cross((0, 0, 1.0), n)
    t = t / np.linalg.norm(t)
    f = Frame(at, t, n, np.cross(n, t))
    return f


# glass, middle, eye, direction it should show, width, height, corner, radius of curvature (0: flat)
MIRRORS = {"room": ((.395, 0, 1.300), EYE, (-1.9, .0, -.055), .245, .062, .022, 0),
           "left": ((.682, .945, 1.022), EYE, (-1, .11, -.030), .172, .108, .035, 1.4),
           "right": ((.682, -.945, 1.022), EYE, (-1, -.17, -.030), .172, .108, .035, 1.4)}
SECOND = {"room": ((.375, -.02, 1.225), EYE2, (-1.9, .0, -.10), .17, .055, .02, 0),
          "left": ((.690, .925, 1.155), EYE2, (-1, .17, -.05), .10, .068, .025, .6),
          "right": ((.690, -.925, 1.155), EYE2, (-1, -.11, -.05), .10, .068, .025, .6)}


def on_side(b, x, z, k, w, h, n=10):
    """An oval piece of the door's skin, just above the paint."""
    a, r = np.linspace(0, 2 * np.pi, 41), np.linspace(0, 1, n)
    A, Q = np.meshgrid(a, r, indexing="ij")
    X, Z = x + w * Q * np.sign(np.cos(A)) * np.abs(np.cos(A)) ** .7, z + h * Q * np.sign(np.sin(A)) * np.abs(np.sin(A)) ** .7
    p = W.on(b, W.SIDE, X.ravel(), Z.ravel()).reshape(*X.shape, 3) * [1, k, 1] + [0, k * .0006, 0]
    q = np.stack((p[:-1, :-1], p[1:, :-1], p[1:, 1:], p[:-1, 1:]), 2).reshape(-1, 4, 3)
    return q[:, ::-1] if k < 0 else q


def mirror_case(P, m, g, k):
    side = "left" if k > 0 else "right"
    for table, mat in ((MIRRORS, "car_white"), (SECOND, "car_trim")):
        at, eye, view, w, h, r, _ = table[side]
        f = looking(np.array(at), aim(np.array(at), eye, view))
        big = table is MIRRORS
        e, deep = (.020, .085) if big else (.010, .045)

        def case(s, d, z):
            q = np.maximum(-d, 0) / deep                                 # rounder towards the front
            if big:                                                      # lower at the outer end, and drawn in towards the front
                o = -s * k / (w / 2 + e)
                a = rbox((s, d, z + .004 * o), (0, -deep / 2, 0), (w / 2 + e, deep / 2, h / 2 + e - .006 * np.clip(o, -1, 1)), min(.05, h / 2)) + (.030 + .012 * np.clip(o, -1, 1)) * q ** 1.8
            else:
                a = rbox((s, d, z), (0, -deep / 2, 0), (w / 2 + e, deep / 2, h / 2 + e), min(.05, h / 2)) + .0175 * q ** 2
            return smax(a, -rbox((s, d, z), (0, .01, 0), (w / 2 + .004, .016, h / 2 + .004), .012), .004)
        lo, hi = (-w / 2 - e - .02, -deep - .02, -h / 2 - e - .02), (w / 2 + e + .02, .02, h / 2 + e + .02)
        if big:                                                          # the painted cap ends below in a black shell, and before the glass in a black edge
            v, n, t = mesh_sdf(case, lo, hi, .0045)
            cut = np.minimum(v[:, 2] + .034 + .10 * np.maximum(-v[:, 1] - .03, 0), -.013 - v[:, 1])
            v, n, black, white = clip(v, n, t, cut)
            v, n = f.p(v), f.v(n)
            for q, c in ((white, mat), (black, "car_trim")):
                u, i = np.unique(q, return_inverse=True)
                i = i.reshape(-1, 3)
                m.add(v[u], n[u], i if np.dot(np.cross(f.t, f.n), f.up) > 0 else i[:, ::-1], c)
        else:
            local(m, f, mat, case, lo, hi, .006)
        if big:                                                          # turn signal in the front of the case, foot on the door
            q = Frame(f.o - f.n * (deep + .001) - f.up * .012, -f.t, -f.n, f.up)
            local(g, q, "amber_lens_l" if k > 0 else "amber_lens_r", lambda s, d, z: rbox((s, d + .9 * (s - .02 * k) ** 2, z), (.02 * k, -.010, 0), (.048, .012, .008), .007), (-.09, -.04, -.02), (.09, .01, .02), .004)
            solid(m, "car_trim", lambda x, y, z: smin(rbox((x, y, z), (.705, k * .800, .985), (.060, .045, .030), .024), rbox((x, y, z), (.715, k * .860, .985), (.032, .06, .018), .016), .03),
                  (.60, k * .83 - .12, .93), (.80, k * .83 + .12, 1.04), .007)
        else:
            a, z = np.array(at) - f.n * .02, MIRRORS[side][0][2] + .06
            P.cyl("frame", (a[0] + .01, a[1], z), (a[0], a[1], at[2] - h / 2), .008)
            pane(m, f.at(0, -.004, 0), rrect(w, h, r), "mirror")


def room_mirrors(M):
    m = M["interior"]
    for table in (MIRRORS, SECOND):
        at, eye, view, w, h, r, _ = table["room"]
        f = looking(np.array(at), aim(np.array(at), eye, view))
        local(m, f, "car_trim", lambda s, d, z: smax(rbox((s, d, z), (0, -.012, 0), (w / 2 + .008, .016, h / 2 + .008), .014), -rbox((s, d, z), (0, .008, 0), (w / 2 + .001, .012, h / 2 + .001), .010), .003),
              (-w / 2 - .02, -.04, -h / 2 - .02), (w / 2 + .02, .015, h / 2 + .02), .005)
        if table is SECOND:
            pane(m, f.at(0, -.002, 0), rrect(w, h, r), "mirror")
    a = np.array(MIRRORS["room"][0])
    m.tube([a + [.02, 0, .01], a + [.045, 0, .035], a + [.055, 0, .055]], .008, "car_trim", 10)
    m.tube([a + [.02, 0, -.02], np.array(SECOND["room"][0]) + [.018, .02, .03]], .006, "car_trim", 10)
    m.box(Frame(a + [.05, 0, .055], (0, -1, 0)), -.03, .03, -.02, .02, -.012, .012, "car_trim", .006)


# ----------------------------------------------------------------- interior
def dash_shape(b):
    ey, hw = EYE[1], b.hw - .075

    def top(x, y):
        hood = np.exp(-np.abs((y - ey) / .205) ** 4) * np.clip((.90 - x) / .16, 0, 1) ** .8
        return .925 + .035 * np.clip((x - .66) / .36, 0, 1) + .052 * hood - .02 * np.clip((np.abs(y) - .5) / .25, 0, 1) ** 2

    def f(x, y, z):
        face = .655 + .035 * np.clip((.90 - z) / .22, 0, 1) + .055 * np.clip((.74 - z) / .12, 0, 1) ** 1.5 + .03 * np.clip((y - .10) / .06, 0, 1)
        d = smax(smax(z - top(x, y), face - x, .045), np.abs(y) - hw, .02)
        d = smax(d, (.605 + .035 * np.exp(-((y - ey) / .22) ** 2)) - z, .03)
        d = np.maximum(d, x - 1.05)
        # middle: a tower for the instructor's panel and the air conditioning; it runs down into the console
        d = smin(d, smax(rbox((x, y, z), (.70, 0, .765), (.075, .118, .165), .022), (z - .955), .03), .018)
        d = smin(d, rbox((x, y, z), (.72, 0, .56), (.10, .098, .10), .03), .03)
        # opening for the instruments
        q = np.sqrt(((y - ey) / .176) ** 2 + ((z - .877) / .064) ** 4 * .8 + 1e-9)
        d = smax(d, -np.maximum((q - 1) * .064, x - DIALS[0] - .02), .012)
        # vents: two round ones at the ends
        for y0 in (-.665, .665):
            d = smax(d, -np.maximum(np.hypot(y - y0, z - .845) - .047, x - .715), .006)
        return d
    return f, top


def on_top(m, f, x, y, turn, long, wide):
    """A slot in the curved top of the dashboard: a strip that follows it."""
    a = math.radians(turn)
    t, n = np.array([math.cos(a), math.sin(a)]), np.array([-math.sin(a), math.cos(a)])
    s = np.linspace(-long, long, 7)[:, None]
    A, B = np.array([x, y]) + t * s - n * wide, np.array([x, y]) + t * s + n * wide
    lift = lambda p: np.c_[p, root(f, lambda z: np.array([p[:, 0], p[:, 1], z]), np.full(len(p), 1.03), np.full(len(p), .87)) + .0022]
    A, B = lift(A), lift(B)
    q = np.stack((A[:-1], A[1:], B[1:], B[:-1]), 1)
    m.quads(q, "slot", None, np.tile([0, 0, 1.0], (len(q), 4, 1)))


def interior(M, b):
    m = M["interior"]
    f, top = dash_shape(b)
    hw = b.hw - .075
    # the soft upper half and the lower one, with a gap where they meet
    v, n, t = mesh_sdf(f, (.56, -hw - .03, .44), (1.08, hw + .03, 1.02), .0095)
    split = lambda y: .800 - .012 * np.clip((np.abs(y) - .45) / .3, 0, 1)
    v, n, low, up = clip(v, n, t, v[:, 2] - split(v[:, 1]))
    for q, mat in ((up, "dash_soft"), (low, "dash_low")):
        u, i = np.unique(q, return_inverse=True)
        m.add(v[u], n[u], i.reshape(-1, 3), mat)
    solid(m, "slot", lambda x, y, z: f(x, y, z) + .009, (.56, -hw - .03, .44), (1.08, hw + .03, 1.02), .02)      # a dark core: the picture may tear by a pixel between two triangles, and behind the dash lies the white bonnet
    skin = lambda y, z, out=0.0: np.c_[root(f, lambda x: np.array([x, y, z]), np.full(len(y), .55), np.full(len(y), .80)) - out, y, z]      # the face that looks at the driver
    lid = lambda x, y, out=0.0: np.c_[x, y, root(f, lambda z: np.array([x, y, z]), np.full(len(x), 1.03), np.full(len(x), .85)) + out]      # the top
    for a, c in ((-hw + .012, EYE[1] - .185), (EYE[1] + .185, -.112), (.112, hw - .012)):
        y = np.linspace(a, c, 60)
        m.tube(skin(y, split(y)), .0017, "slot", 6)
    e = dense([(.735, .20), (.735, .60), (.905, .60), (.905, .20)], .03, step=.012)      # over the airbag of the passenger's side
    e = np.vstack((e, e[:1]))
    m.tube(lid(e[:, 0], e[:, 1]), .0011, "slot", 6)
    e = dense([(.17, .615), (.17, .745), (.60, .745), (.60, .615)], .022, step=.012)     # the glove box and its handle
    e = np.vstack((e, e[:1]))
    m.tube(skin(e[:, 0], e[:, 1]), .0019, "slot", 6)
    h = skin(np.array([.385]), np.array([.715]))[0]
    m.box(Frame(h, (0, -1, 0), (-1, 0, 0)), -.045, .045, -.010, .0045, -.011, .011, "car_trim", .004)
    m.box(Frame(h, (0, -1, 0), (-1, 0, 0)), -.036, .036, -.006, .0050, -.009, -.002, "slot", .002)
    # seam and bright strip on the passenger's side
    m.box(facing(.722, .43, .772), -.285, .285, -.006, .004, -.004, .003, "trim_silver", .002)
    m.box(facing(.690, .43, .846), -.275, .275, -.012, .006, -.050, .046, "dash_panel", .012)
    # defroster: slots in front of the side windows, and a long grille at the foot of the windscreen
    for y0 in (-.60, .60):
        for i in range(7):
            on_top(m, f, .86, y0 + (i - 3) * .022, 28, .018, .0033)
    for y0 in (-.36, 0, .36):
        for i in range(22):
            on_top(m, f, .985, y0 + (i - 10.5) * .0145, 0, .0085, .0030)
    round_vent(m, facing(.690, -.665, .845))
    round_vent(m, facing(.690, .665, .845))
    cluster(M)
    centre(M)
    column(M)
    lower(M, b)
    console(M)
    pedals(M)
    seats(M, b)
    doors(M, b)
    room_mirrors(M)
    # firewall, carpet, and the covers of the front wheels' housings
    ax = SIZE["wheelbase"] / 2
    for k in (1, -1):
        solid(m, "mat_dark", lambda x, y, z: smax(np.hypot(x - ax, z - SIZE["tyre_radius"]) - b.arch - .028, .515 - k * y, .03), (.88, min(k * .48, k * .80), .26), (1.09, max(k * .48, k * .80), .76), .012)
    m.box(Frame((1.06, 0, .5), (0, -1, 0)), -.72, .72, -.01, .01, -.24, .16, "mat_dark", .004)
    for y in (-.40, .40):
        m.box(Frame((.45, y, FLOOR), (0, -1, 0)), -.27, .27, -.62, .42, -.004, .010, "mat_dark", .004)
    # steps of the instructor's side: a foot rest beside the second brake
    m.box(facing(.955, .50, .365, .60), -.10, .10, -.01, .01, -.105, .105, "rubber", .006)


def round_vent(m, f):
    q = Frame(f.o, f.t, f.up, f.n)
    m.lathe(q, [(.0530, -.012), (.0525, .0), (.0495, .004), (.0440, .0), (.0405, -.02)], "trim_silver", 40)
    m.lathe(q, [(.045, -.045), (.0001, -.045)], "car_gap", 32)
    m.lathe(q, [(.011, -.02), (.010, -.002), (.0001, .0)], "dash_panel", 20)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        c = Frame(f.o, f.t * math.cos(a) + f.up * math.sin(a), f.n, f.up * math.cos(a) - f.t * math.sin(a))
        m.box(c, .008, .042, -.022, -.004, -.0022, .0022, "dash_panel", .001)
    for z in (-.026, -.013, 0, .013, .026):
        w = math.sqrt(.042 ** 2 - z * z)
        m.box(f, -w, w, -.034, -.024, z - .0012, z + .0012, "dash_panel", .0006)


# instruments: middle (right, up), radius, needle at zero (degrees clockwise from the top), degrees per unit, highest value
GAUGES = {"speed": (0, -.004, .058, -140, 230 / 180, 180), "rpm": (-.106, -.012, .043, -150, 25, 8), "fuel": (.106, -.012, .043, 125, -70, 1)}


def person(x, y, k=1.0):
    """Seat belt sign: a head, a body and the belt across."""
    p = shapely.union_all([Point(0, .0032).buffer(.0014), Polygon([(-.0026, -.0045), (.0026, -.0045), (.0022, .0014), (-.0022, .0014)]).buffer(.0004)]).difference(LineString([(-.0028, .0012), (.0026, -.0036)]).buffer(.00045))
    return shapely.affinity.translate(shapely.affinity.scale(p, k, k, origin=(0, 0)), x, y)


def telltales():
    """Name of the lamp: drawing on the cluster, right and up from its middle."""
    T = shapely.affinity.translate
    arrow = Polygon([(-.0085, 0), (-.001, .0068), (-.001, .0030), (.0065, .0030), (.0065, -.0030), (-.001, -.0030), (-.001, -.0068)])
    brake = shapely.union_all([ring(.0038, .0008), box(-.0005, -.0008, .0005, .0023), Point(0, -.0019).buffer(.0006), ring(.0056, .0008, a0=50, a1=130), ring(.0056, .0008, a0=230, a1=310)])
    door = shapely.union_all([box(-.0020, -.0048, .0020, .0048).buffer(.0006), LineString([(-.0025, .001), (-.0062, -.0016)]).buffer(.0005), LineString([(.0025, .001), (.0062, -.0016)]).buffer(.0005)])
    engine = shapely.union_all([box(-.0042, -.0024, .0034, .0024), box(-.0022, .0024, .0014, .0038), box(.0034, -.0012, .0052, .0016), box(-.0058, -.001, -.0042, .0012)])
    battery = shapely.union_all([box(-.0052, -.0032, .0052, .0026).difference(box(-.0044, -.0024, .0044, .0018)), box(-.0040, .0026, -.0022, .0038), box(.0022, .0026, .0040, .0038), box(-.0034, -.0006, -.0016, .0), box(.0016, -.0006, .0034, .0), box(.0022, -.0012, .0028, .0006)])
    oil = shapely.union_all([Polygon([(-.0040, -.0020), (.0024, -.0020), (.0034, .0012), (-.0040, .0012)]), LineString([(.0028, .0002), (.0062, .0020)]).buffer(.0005), Point(.0064, -.0012).buffer(.0007), box(-.0016, .0012, .0004, .0024)])
    light = shapely.union_all([Point(.0012, 0).buffer(.0034).intersection(box(.0012, -.01, .01, .01)), *[LineString([(-.0052, z + .0007), (-.0004, z - .0007)]).buffer(.0004) for z in (-.0024, 0, .0024)]])
    bag = shapely.union_all([Point(-.0010, .0034).buffer(.0014), Polygon([(-.0032, -.0042), (.0014, -.0042), (.0008, .0014), (-.0028, .0014)]), Point(.0036, -.0002).buffer(.0022)])
    return {"tell_left": T(arrow, -.0635, .034), "tell_right": T(shapely.affinity.scale(arrow, -1, 1, origin=(0, 0)), .0635, .034),
            "tell_brake": T(brake, 0, .024), "tell_belt": person(-.0185, .0195, 1.15), "tell_door": T(door, .0185, .0195), "tell_bag": T(bag, -.031, .006),
            "tell_engine": T(engine, -.106, .008), "tell_oil": T(oil, -.106, -.034), "tell_battery": T(battery, -.090, -.034), "tell_lamps": T(light, .094, .010)}


def cluster(M):
    m = M["interior"]
    x, y, z, lean = DIALS
    f = facing(x, y, z, lean)
    m.box(f, -.172, .172, -.012, -.004, -.066, .066, "dial_face", .002)
    for name, (s, u, r, zero, per, top) in GAUGES.items():
        q = Frame(f.p([s, 0, u]), f.t, f.up, f.n)
        m.lathe(q, [(r + .0070, -.004), (r + .0060, .0030), (r + .0040, .0050), (r + .0015, .0035), (r + .0005, -.004)], "trim_silver", 72)
        m.lathe(q, [(r + .001, -.0025), (.0001, -.0025)], "dial_face", 64)
        g = f.at(s, -.0025, u)

        def at(v, rr):
            a = math.radians(zero + per * v)
            return rr * math.sin(a), rr * math.cos(a)
        ticks, text = [], []
        if name == "speed":
            for v in range(0, 181, 5):
                a = r - (.0085 if v % 20 == 0 else .0065 if v % 10 == 0 else .0040)
                ticks.append(LineString([at(v, a), at(v, r - .0012)]).buffer(.00065 if v % 10 == 0 else .0004, cap_style="flat"))
            text = [(str(v), at(v, r - .0165), .0088) for v in range(0, 181, 20)]
        elif name == "rpm":
            for i in range(17):
                ticks.append(LineString([at(i / 2, r - (.0065 if i % 2 == 0 else .0040)), at(i / 2, r - .001)]).buffer(.0005, cap_style="flat"))
            text = [(str(i), at(i, r - .0125), .0078) for i in range(0, 9)]
            stamp(m, g, ring(r - .0022, .0022, a0=zero + per * 6.3, a1=zero + per * 8), "needle_red", .0003)
        else:
            for i in range(5):
                ticks.append(LineString([at(i / 4, r - (.0070 if i % 2 == 0 else .0045)), at(i / 4, r - .001)]).buffer(.0006, cap_style="flat"))
            text = [("E", at(0, r - .0135), .0082), ("F", at(1, r - .0135), .0082)]
            pump = shapely.union_all([box(-.0026, -.0036, .0014, .0036), LineString([(.0014, .0004), (.0030, .0004), (.0030, -.0022)]).buffer(.0004)]).difference(box(-.0018, .0008, .0006, .0026))
            stamp(m, g.at(.018, 0, 0), pump, "dial_white", .0003)
        stamp(m, g, shapely.union_all(ticks), "dial_white", .0003)
        for w, (a, c), size in text:
            put_text(m, g.at(a, 0, c), w, LATIN_SANS, size, "dial_white", depth=.0003)
        # hub over the needle
        m.lathe(Frame(q.o + f.n * .004, q.t, q.n, q.up), [(.0085, -.006), (.0085, .001), (.0070, .0025), (.0001, .0028)], "car_trim", 28)
    put_text(m, f.at(-.106, -.0025, -.0275), "x1000r/min", LATIN_SANS, .0042, "dial_white", depth=.0003)
    put_text(m, f.at(.030, -.0025, -.016), "km/h", LATIN_SANS, .0056, "dial_white", depth=.0003)
    # small display in the lower part of the speedometer: gear, trip
    m.box(f.at(.010, 0, -.036), -.024, .030, -.003, -.0012, -.0095, .0095, "lcd_back", .0006)
    put_text(m, f.at(-.0065, -.0012, -.0300), "TRIP A", LATIN_SANS, .0040, "lcd_ink", depth=.0002)
    put_text(m, f.at(.0362, -.0012, -.0415), "km", LATIN_SANS, .0044, "lcd_ink", depth=.0002)
    for mat, g in telltales().items():
        stamp(M["lamps"], f.at(0, -.0022, 0), g, mat, .0004)
    # clear cover, lying back so that it does not mirror the sky
    m2 = M["interior_glass"]
    pane(m2, facing(x - .040, y, z - .004, -.18), rrect(.335, .120, .04), "lamp_lens")


def button(m, f, s, z, w, h, mat="dash_panel", d=.004):
    m.box(f, s - w / 2, s + w / 2, -.004, d, z - h / 2, z + h / 2, mat, .0012)


HORN = shapely.union_all([Polygon([(-.0085, .0048), (-.0060, .0012), (.0060, .0010), (.0060, -.0010), (-.0060, -.0012), (-.0085, -.0048)]), ring(.0024, .0008, .0010, -.0032), box(.0058, -.0016, .0082, .0016)])


def centre(M):
    """From the top: vents with the hazard switch between them, radio, the instructor's panel, three dials for the air."""
    m, l = M["interior"], M["lamps"]
    f = facing(.623, 0, .80, .10)
    p = lambda z, d=0.0: f.at(0, d, z)
    m.box(p(.118), -.104, .104, -.006, .0025, -.032, .030, "dash_panel", .008)
    for s in (-.054, .054):
        m.box(p(.120), s - .042, s + .042, .001, .0032, -.022, .022, "car_gap", .003)
        for k in range(5):
            m.box(p(.120).at(0, 0, -.0165 + k * .00825), s - .040, s + .040, .001, .0065, -.0010, .0010, "dash_panel", .0006)
        for k in (-.02, 0, .02):
            m.box(p(.120), s + k - .0008, s + k + .0008, .001, .0045, -.020, .020, "dash_panel", .0004)
    m.box(p(.0745), -.020, .020, -.004, .0055, -.0085, .0085, "car_trim", .002)
    tri = lambda r: Polygon([(r * math.sin(a), r * math.cos(a) - .001) for a in (0, 2.0944, 4.18879)])
    stamp(l, p(.0745, .0055), tri(.0068).difference(tri(.0046)).union(tri(.0028)), "tell_hazard", .0004)
    # silver frame round radio and instructor's panel
    fr = rrect(.206, .124, .010).difference(rrect(.186, .108, .006))
    stamp(m, p(0, -.002), fr, "trim_silver", .006)
    m.box(p(0), -.094, .094, -.006, .0005, -.055, .055, "dash_panel", .002)
    r = p(.028)                                                          # radio
    m.box(r, -.050, .036, 0, .002, .003, .019, "dial_face", .001)
    put_text(m, r.at(-.018, .002, .011), "FM 80.0", LATIN_SANS, .0105, "seg_dim", depth=.0002)
    for i in range(6):
        button(m, r, -.062 + i * .0158, -.012, .0142, .0105)
        put_text(m, r.at(-.062 + i * .0158, .004, -.012), str(i + 1), LATIN_SANS, .0058, "dial_white", depth=.0002)
    for s, w in ((.044, "∨"), (.0585, "∧")):
        button(m, r, s, -.012, .013, .0105)
        stamp(m, r.at(s, .004, -.012), LineString([(-.0022, .0011), (0, -.0011), (.0022, .0011)] if w == "∨" else [(-.0022, -.0011), (0, .0011), (.0022, -.0011)]).buffer(.0004), "dial_white", .0002)
    button(m, r, .078, -.012, .020, .0105)
    put_text(m, r.at(.078, .004, -.012), "MODE", LATIN_SANS, .0048, "dial_white", depth=.0002)
    for s in (-.076, .066):
        q = Frame(r.p([s, 0, .011]), r.t, r.up, r.n)
        m.lathe(q, [(.0098, 0), (.0098, .009), (.0085, .0105), (.0001, .0108)], "car_trim", 28)
        m.lathe(q, [(.0112, .0), (.0112, .0025), (.0098, .003)], "trim_silver", 28)
    # the instructor's panel: signal lamps, brake lamp, horn, speed in figures
    t = p(-.030)
    m.box(t.at(-.058, 0, .013), -.026, .026, 0, .0016, -.0095, .0095, "dial_face", .001)
    arrow = Polygon([(-.0065, 0), (-.0005, .0052), (-.0005, .0022), (.0055, .0022), (.0055, -.0022), (-.0005, -.0022), (-.0005, -.0052)])
    stamp(l, t.at(-.0745, .0016, .0155), arrow, "tell_left2", .0004)
    stamp(l, t.at(-.0415, .0016, .0155), shapely.affinity.scale(arrow, -1, 1, origin=(0, 0)), "tell_right2", .0004)
    stamp(l, t.at(-.058, .0016, .0155), Point(0, 0).buffer(.0036), "tell_brake2", .0004)
    put_text(m, t.at(-.058, .0016, .0070), "BRAKE", LATIN_SANS, .0050, "dial_white", depth=.0002)
    m.box(t.at(-.058, 0, -.0105), -.020, .020, 0, .005, -.0115, .0105, "car_trim", .002)
    stamp(m, t.at(-.058, .005, -.0105), HORN, "dial_white", .0003)
    m.box(t.at(.032, 0, 0), -.050, .050, 0, .0015, -.0215, .0195, "car_trim", .006)
    m.box(t.at(.022, 0, -.001), -.030, .030, .0008, .0022, -.0135, .0135, "seg_back", .001)
    put_text(m, t.at(.0655, .0016, -.0065), "km/h", LATIN_SANS, .0088, "dial_white", depth=.0002)
    # air conditioning
    c = p(-.098)
    m.box(c, -.104, .104, -.006, .002, -.034, .034, "dash_panel", .006)
    for i, s in enumerate((-.066, 0, .066)):
        q = Frame(c.p([s, .002, 0]), c.t, c.up, c.n)
        m.lathe(q, [(.0275, 0), (.0275, .002), (.0255, .003), (.0245, .002), (.0245, .0)], "trim_silver", 48)
        m.lathe(q, [(.0195, 0), (.0190, .016), (.0170, .0185), (.0001, .0190)], "car_trim", 36)
        h = Frame(c.p([s, .0205, 0]), c.t, c.n, c.up)
        a = math.radians((-60, -30, 40)[i])
        stamp(m, h, LineString([(.008 * math.sin(a), .008 * math.cos(a)), (.0165 * math.sin(a), .0165 * math.cos(a))]).buffer(.0008), "dial_white", .0003)
        for k in range(-4, 5):
            w = math.radians(k * 32)
            stamp(m, c.at(s, .002, 0), Point(.0222 * math.sin(w), .0222 * math.cos(w)).buffer(.0006), ("sign_blue" if k < 0 else "sign_red") if i == 2 and k else "dial_white", .0003)


AXIS = np.array([math.cos(TILT), 0, -math.sin(TILT)])                    # of the steering column, away from the driver


def rim(m, w, R, n=288, k=28):
    """The rim under its leather: thicker where the thumbs lie, a joint where two pieces of leather meet, sewn together along the inside."""
    a, b = np.linspace(0, 2 * np.pi, n + 1), np.linspace(0, 2 * np.pi, k + 1)      # a: clockwise from the top
    off = lambda x, y: np.abs((x - y + np.pi) % (2 * np.pi) - np.pi)
    joints = [math.radians(q) for q in (52, 128, 232, 308)]
    r = .0150 + .0016 * sum(np.exp(-(off(a, math.radians(q)) / .16) ** 2) for q in (66, 294)) - .0011 * sum(np.exp(-(off(a, q) * R / .0011) ** 2) for q in joints)
    a = np.sort(np.r_[a, *(q + np.array([-.012, -.008, -.005, -.0025, .0025, .005, .008, .012]) for q in joints)])
    r = .0150 + .0016 * sum(np.exp(-(off(a, math.radians(q)) / .16) ** 2) for q in (66, 294)) - .0011 * sum(np.exp(-(off(a, q) * R / .0011) ** 2) for q in joints)
    A, B = np.meshgrid(a, b, indexing="ij")
    sew = math.radians(197)                                              # where the seam runs: inside, turned a little to the driver; b = 0 is the outside
    rr = r[:, None] * (1 + .05 * np.cos(2 * B)) - .0011 * np.exp(-(off(B, sew) * .015 / .0011) ** 2)
    ring_ = R + rr * np.cos(B)
    p = np.stack((ring_ * np.sin(A), -rr * np.sin(B) * .96, ring_ * np.cos(A)), -1)
    N = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
    N /= np.maximum(np.linalg.norm(N, axis=2), 1e-12)[..., None]
    N[:, 0] = N[:, -1] = (N[:, 0] + N[:, -1]) / 2
    N[0] = N[-1] = (N[0] + N[-1]) / 2
    if (N[0, 0] @ [0, 0, 1.0]) < 0:
        N = -N
    i, j = np.meshgrid(np.arange(len(a) - 1), np.arange(k), indexing="ij")
    q = (i * (k + 1) + j).ravel()
    t = np.vstack((np.c_[q, q + 1, q + k + 2], np.c_[q, q + k + 2, q + k + 1]))
    V, W = w.p(p.reshape(-1, 3)), w.v(N.reshape(-1, 3))
    c = np.cross(V[t[:, 1]] - V[t[:, 0]], V[t[:, 2]] - V[t[:, 0]])
    m.add(V, W, t if (c * W[t[:, 0]]).sum() > 0 else t[:, ::-1], "wheel_grip")
    on = lambda x, y, up: np.array([(R + (.0150 + up) * math.cos(y)) * math.sin(x), -(.0150 + up) * math.sin(y) * .96, (R + (.0150 + up) * math.cos(y)) * math.cos(x)])
    for x in np.arange(0, 2 * np.pi, .0062 / R):                         # the thread goes to and fro over the seam
        if off(x, math.pi / 2) < .17 or off(x, 1.5 * math.pi) < .17 or min(off(x, math.radians(158)), off(x, math.radians(202))) < .13:
            continue
        m.tube(w.p(np.array([on(x - .009, sew - .16, -.0009), on(x - .006, sew - .09, .0003), on(x + .006, sew + .09, .0003), on(x + .009, sew + .16, -.0009)])), .00048, "thread", 5)


def wheel_frame(o=(0, 0, 0)):
    return Frame(o, (0, -1, 0), -AXIS, (math.sin(TILT), 0, math.cos(TILT)))


def column(M):
    """Steering wheel with its pad and three spokes, two levers behind it, shroud, start button."""
    R, w = .184, wheel_frame()
    m = M["steer"]
    rim(m, w, R)

    def pad(s, d, z):
        half = .060 + .22 * np.clip(z + .02, -.04, .06)                   # wider at the top
        flat = rbox((s * .064 / half, 0 * d, z), (0, 0, -.008), (.064, 1, .056), .028)
        return slab(flat, 0, d + .9 * (s * s + z * z), .021, .012, -.018)

    def spokes(s, d, z):
        a = np.minimum(seg2(np.abs(s), z, (.05, .008), (R, .020), .026, .017), seg2(np.abs(s), z, (.022, -.05), (.070, -.170), .015, .013))
        return slab(a, 0, d, .0085, .007, -.018 + .012 * np.clip((np.hypot(s, z) - .07) / .1, 0, 1))
    local(m, w, "car_trim", spokes, (-.20, -.05, -.20), (.20, .02, .06), .005)
    for k in (-1, 1):                                                    # switches on both sides, in a bright frame
        up = w.v(np.array([-.09 * k, 0, 1]) / math.hypot(.09, 1))           # they lie in the spoke, which leans
        t = w.v(np.array([1, .12 * k, .09 * k]) / math.sqrt(1 + .12 ** 2 + .09 ** 2))
        q = Frame(w.p([k * .1175, -.0036, .0135]), t, np.cross(t, up), up)
        stamp(m, q, rrect(.062, .0300, .011).difference(rrect(.0575, .0255, .009)), "trim_silver", .0016)
        m.box(q, -.0287, .0287, -.004, .0010, -.0127, .0127, "dash_panel", .004)
        if k < 0:
            m.box(q, -.0245, .0245, 0, .0030, -.0095, .0095, "dash_panel", .0026)
            for u, sign in ((-.0165, [[(-.0022, 0), (.0022, 0)]]), (.0165, [[(-.0022, 0), (.0022, 0)], [(0, -.0022), (0, .0022)]])):
                stamp(m, q.at(u, .0030, 0), shapely.union_all([LineString(e).buffer(.00042) for e in sign]), "dial_white", .0002)
            for u in (1, -1):
                stamp(m, q.at(0, .0030, u * .0058), Polygon([(-.0020, -u * .0010), (.0020, -u * .0010), (0, u * .0018)]), "dial_white", .0002)
            put_text(m, q.at(0, .0030, 0), "MODE", LATIN_SANS, .0030, "dial_white", depth=.0002)
        else:
            m.box(q, -.0245, .0245, 0, .0022, -.0095, .0095, "dash_panel", .0022)
    local(m, w, "car_trim", pad, (-.10, -.06, -.09), (.10, .02, .07), .005)
    e = shapely.affinity.scale(Point(0, 0).buffer(1, quad_segs=24).difference(Point(0, 0).buffer(.80, quad_segs=24)), .021, .0145)
    stamp(m, w.at(0, .0015, -.004), e, "chrome", .0022)
    put_text(m, w.at(0, -.0005, -.046), "SRS AIRBAG", LATIN_SANS, .0055, "seat_mid", depth=.0006)
    # levers: right turn signals and lights, left wipers. Pivot on the column
    for k, name in ((1, "blinker"), (-1, "wiper")):
        q = wheel_frame()
        m2 = M[name]
        pts = np.array([[k * .020, -.004, .0], [k * .070, .002, .010], [k * .120, .012, .020], [k * .178, .018, .028]])
        m2.tube(q.p(pts), [.0075, .0070, .0072, .0085], "car_trim", 14)
        m2.tube(q.p(np.array([[k * .150, .0155, .0243], [k * .184, .0188, .0288]])), .0105, "dash_panel", 16)
        m2.tube(q.p(np.array([[k * .1530, .0157, .0247], [k * .1550, .0159, .0250]])), .0108, "dial_white", 16)
        c = q.p([[k * .150, .0275, .0243]])[0]
        g = Frame(c, w.t, w.n, w.up)
        if k > 0:                                                        # arrows that say which way the lever goes
            for u in (1, -1):
                stamp(m2, g.at(-.045, -.0115 + .0030, -.012 + u * .0052), Polygon([(-.0022, -u * .0012), (.0022, -u * .0012), (0, u * .0022)]), "dial_white", .0003)
    m = M["interior"]
    at = WHEEL + AXIS * .085
    f = wheel_frame(at)
    local(m, f, "car_trim", lambda s, d, z: smax(rbox((s, d, z), (0, -.07, -.010), (.050, .085, .050), .024), -rbox((s, d, z), (0, .06, 0), (.03, .05, .03), .01), .01), (-.07, -.17, -.075), (.07, .03, .06), .006)


def lower(M, b):
    """Right of the wheel: start button, mirror switch, small pocket."""
    m, l = M["interior"], M["lamps"]
    f = facing(.683, -.600, .770, .02)
    m.box(f, -.075, .075, -.02, .003, -.040, .034, "dash_panel", .010)
    q = Frame(f.p([-.030, .003, 0]), f.t, f.up, f.n)
    m.lathe(q, [(.0215, 0), (.0215, .003), (.0185, .0045), (.0175, .003), (.0175, 0)], "trim_silver", 44)
    m.lathe(q, [(.0172, 0), (.0170, .0040), (.0001, .0044)], "car_trim", 40)
    for w, z in (("ENGINE", .0045), ("START", -.0010), ("STOP", -.0060)):
        put_text(m, f.at(-.030, .0074, z), w, LATIN_SANS, .0050, "dial_white", depth=.0002)
    stamp(l, f.at(-.030, .0074, .0105), box(-.0030, -.0009, .0030, .0009), "tell_start", .0004)
    for i, s in enumerate((.018, .046)):
        button(m, f, s, .010, .022, .016, "car_trim")
        button(m, f, s, -.014, .022, .016, "car_trim")
    stamp(m, f.at(.018, .004, .010), ring(.0045, .0007).union(LineString([(0, 0), (0, .0045)]).buffer(.0004)), "dial_white", .0002)
    stamp(m, f.at(.046, .004, .010), rrect(.0110, .0060, .002).difference(rrect(.0096, .0046, .0015)), "dial_white", .0002)


# --------------------------------------------------------- between the seats
LEVER = np.array([.40, 0, .455])                                         # pivot of the selector
STEPS = {"P": 21, "R": 11.5, "N": 3, "D": -6, "B": -15}                  # degrees, forwards positive
HAND = np.array([.015, -.030, .475])                                     # pivot of the handbrake


def console(M):
    m = M["interior"]
    solid(m, "dash_soft", lambda x, y, z: smin(rbox((x, y, z), (.42, 0, .40), (.24, .092, .135), .03), rbox((x, y, z), (.02, 0, .36), (.24, .085, .095), .025), .05), (.0 - .24, -.11, .24), (.68, .11, .56), .009)
    solid(m, "dash_soft", lambda x, y, z: rbox((x, y, z), (-.22, 0, .46), (.15, .078, .115), .028), (-.40, -.10, .32), (-.04, .10, .60), .009)      # box with the arm rest
    f = Frame((LEVER[0], 0, .537), (0, -1, 0), (0, 0, 1), (1, 0, 0))     # plate: s right, z forwards, d up
    m.box(f, -.052, .052, -.004, .0022, -.078, .075, "car_trim", .010)
    stamp(m, f.at(0, .0010, 0), rrect(.104, .153, .012).difference(rrect(.098, .147, .010)), "trim_silver", .0022)
    high = .537 - LEVER[2]
    xs = {k: high * math.tan(math.radians(a)) for k, a in STEPS.items()}
    side = {"P": -.009, "R": .0, "N": .0, "D": .0, "B": .009}            # the slot has corners, so that nothing is selected by accident
    slot = LineString([(side["P"], xs["P"]), (side["P"], (xs["P"] + xs["R"]) / 2), (0, (xs["P"] + xs["R"]) / 2), (0, (xs["D"] + xs["B"]) / 2), (side["B"], (xs["D"] + xs["B"]) / 2), (side["B"], xs["B"])]).buffer(.0068)
    stamp(m, f.at(0, .0022, 0), slot, "car_gap", .0003)
    stamp(m, f.at(0, .0022, 0), slot.buffer(.0016).difference(slot), "trim_silver", .0008)
    for k, x in xs.items():
        put_text(m, f.at(.030, .0022, x), k, LATIN_SANS, .0125, "dial_white", depth=.0004)
        stamp(m, f.at(.0205, .0022, x), box(-.0030, -.0004, .0030, .0004), "dial_white", .0004)
    # two cups in front of it
    for y in (-.036, .036):
        q = Frame((.555, y, .530), (1, 0, 0), (0, 1, 0))
        m.lathe(q, [(.033, -.002), (.033, .006), (.029, .007), (.028, -.002)], "dash_panel", 32)
        m.lathe(q, [(.0285, .0045), (.0001, .0045)], "car_gap", 28)
    # selector: rod, grip with its button on the driver's side
    s = M["selector"]
    s.tube([[0, 0, .055], [0, 0, .165]], .0058, "steel", 16)
    s.lathe(Frame((0, 0, .150), (1, 0, 0), (0, 1, 0)), [(.0085, 0), (.0110, .012), (.0125, .020)], "car_trim", 24)
    solid(s, "car_trim", lambda x, y, z: smin(rbox((x, y, z), (-.002, 0, .212), (.0235, .0200, .040), .019), rbox((x, y, z), (.004, 0, .185), (.016, .014, .020), .013), .012), (-.04, -.035, .150), (.04, .035, .265), .005)
    s.box(Frame((-.002, -.0195, .226), (1, 0, 0), (0, -1, 0)), -.009, .009, -.004, .0035, -.0075, .0075, "trim_silver", .003)
    # handbrake: a slotted base, the lever lies forwards, its button at the tip
    m.box(Frame((HAND[0] + .05, HAND[1], .452), (1, 0, 0), (0, 1, 0)), -.10, .11, -.022, .022, -.01, .012, "car_trim", .006)
    h = M["handbrake"]
    pts = np.array([[-.012, 0, -.004], [.06, 0, .016], [.13, 0, .030], [.27, 0, .046]])
    h.tube(pts[:3], [.0095, .0095, .0085], "car_trim", 14)
    a, c = pts[2] + [-.005, 0, -.001], pts[3]
    t = (c - a) / np.linalg.norm(c - a)
    L = np.linalg.norm(c - a)
    h.lathe(Frame(a, np.cross((0, 1, 0), t), (0, 1, 0), t), [(.0100, 0), (.0150, .006), (.0163, .03), (.0150, .06), (.0163, .09), (.0155, L - .012), (.0130, L - .002), (.0075, L)], "wheel_grip", 28)
    h.lathe(Frame(c, np.cross((0, 1, 0), t), (0, 1, 0), t), [(.0062, -.004), (.0062, .010), (.0050, .0125), (.0001, .013)], "chrome", 20)


def pedals(M):
    """Each hangs from its own pivot: throttle, brake, and the brake on the instructor's side."""
    def one(name, w, h, reach, mat="rubber", bend=0.0):
        m = M[name]
        m.tube([[.0, 0, 0], [-.012, bend * .5, -.10], [-.050, bend, -reach + .02]], .0075, "car_trim", 10)
        f = Frame((-.058, bend, -reach), (0, -1, 0), None, (.42, 0, .907))
        m.box(f, -w / 2, w / 2, -.006, .006, -h / 2, h / 2, mat, .004)
        for z in np.arange(-h / 2 + .010, h / 2 - .005, .011):
            m.box(f, -w / 2 + .006, w / 2 - .006, .004, .0085, z - .0022, z + .0022, mat, .001)
        m.box(f, -w / 2 - .002, w / 2 + .002, -.008, .003, -h / 2 - .002, h / 2 + .002, "steel", .003)
    one("throttle", .046, .098, .235)
    one("brake", .092, .056, .200, bend=.01)
    one("brake2", .076, .056, .205)
    m = M["interior"]
    f = Frame((.915, -.155, .375), (0, -1, 0), None, (.62, 0, .785))     # the driver's foot rest
    m.box(f, -.040, .040, -.012, .012, -.095, .095, "rubber", .008)


PEDALS = {"throttle": (.905, -.475, .600), "brake": (.880, -.335, .605), "brake2": (.885, .250, .605)}


def seat_shape(x, z, w):
    """Cushion, back with side supports, head rest; (x, z) is where the hip is."""
    c, s = math.cos(.36), math.sin(.36)

    def f(X, Y, Z):
        p, q = X - x, Z - z
        d = rbox((p, Y, q), (.135, 0, -.085), (.265, w, .070), .055)
        for k in (1, -1):
            d = smin(d, rbox((p, Y, q), (.10, k * (w - .035), -.055), (.22, .040, .060), .035), .04)
        u, v = (p + .115) * c + (q + .05) * s, -(p + .115) * s + (q + .05) * c       # along the leaning back
        d = smin(d, rbox((u, Y, v), (-.045, 0, .285), (.055, w - .015 - .05 * np.clip((v - .30) / .3, 0, 1), .300), .05), .05)
        for k in (1, -1):
            d = smin(d, rbox((u, Y, v), (-.010, k * (w - .045), .235), (.050, .036, .190), .032), .05)
        return d

    def head(X, Y, Z):
        p, q = X - x, Z - z
        u, v = (p + .115) * c + (q + .05) * s, -(p + .115) * s + (q + .05) * c
        return rbox((u, Y, v), (-.050, 0, .690), (.042, .128, .078), .038)
    return f, head


def seats(M, b):
    m = M["interior"]
    hx, hz = EYE[0] - .055, .530
    f, head = seat_shape(hx, hz, .245)
    for y in (-.36, .36):
        g = lambda X, Y, Z: f(X, Y - y, Z)
        v, n, t = mesh_sdf(g, (hx - .48, y - .29, .36), (hx + .45, y + .29, 1.12), .012)
        v, n, mid, side = clip(v, n, t, np.maximum(np.abs(v[:, 1] - y) - .135, .455 - v[:, 2]))      # lighter middle of cushion and back
        for q, mat in ((mid, "seat_mid"), (side, "seat_dark")):
            u, i = np.unique(q, return_inverse=True)
            m.add(v[u], n[u], i.reshape(-1, 3), mat)
        cabin.seams(m, f, y, .135, hx - .50, hx + .30, .36, 1.14, .456)
        solid(m, "seat_dark", lambda X, Y, Z: head(X, Y - y, Z), (hx - .52, y - .16, 1.0), (hx - .22, y + .16, 1.25), .011)
        for k in (-.05, .05):
            m.tube([[hx - .351, y + k, .979], [hx - .390, y + k, 1.082]], .006, "steel", 10)         # out of the back into the head rest, along the lean
        m.box(Frame((hx + .10, y, .335), (0, -1, 0)), -.19, .19, -.22, .24, -.055, .035, "car_trim", .01)
        # buckle on the inner side
        k = 1 if y < 0 else -1
        m.box(Frame((hx - .02, y + k * .262, .535), (1, 0, 0), (0, 1, 0)), -.012, .012, -.008, .008, -.07, .030, "car_trim", .004)
        m.box(Frame((hx - .02, y + k * .262, .566), (1, 0, 0), (0, 1, 0)), -.008, .008, -.005, .005, 0, .003, "buckle_red", .001)
    # rear bench
    w = .60

    def bench(X, Y, Z):
        d = rbox((X, Y, Z), (-.76, 0, .435), (.25, w, .075), .055)
        c, s = math.cos(.42), math.sin(.42)
        p, q = X + 1.00, Z - .48
        u, v = p * c + q * s, -p * s + q * c
        return smin(d, rbox((u, Y, v), (-.055, 0, .245), (.065, w, .270), .055), .05)
    solid(m, "seat_dark", bench, (-1.36, -w - .03, .34), (-.48, w + .03, 1.02), .014)
    for y in (-.36, .36):
        solid(m, "seat_dark", lambda X, Y, Z: rbox((X, Y, Z), (-1.245, y, 1.035), (.042, .125, .062), .036), (-1.31, y - .15, .95), (-1.18, y + .15, 1.12), .011)
    belts(M, hx)


def strap(m, pts, normal, width=.047):
    """Webbing through points; `normal` says which way its face looks, everywhere or at each of the points."""
    p = np.asarray(pts, float)
    turns = np.ndim(normal) == 2
    k = np.linspace(0, len(p) - 1, 84 if turns else 28)                  # finer where it is twisted, or its two faces would cut each other
    q = np.stack([np.interp(k, np.arange(len(p)), p[:, i]) for i in range(3)], 1)
    for _ in range(54 if turns else 6):
        q[1:-1] = (q[:-2] + 2 * q[1:-1] + q[2:]) / 4
    d = np.gradient(q, axis=0)
    d /= np.linalg.norm(d, axis=1)[:, None]
    n = np.asarray(normal, float)
    if turns:
        n = np.stack([np.interp(k, np.arange(len(p)), n[:, i]) for i in range(3)], 1)
    s = np.cross(d, n)
    s /= np.linalg.norm(s, axis=1)[:, None]
    n = np.cross(s, d)
    for e in (1, -1):
        a, c = q + s * width / 2 + n * .0007 * e, q - s * width / 2 + n * .0007 * e
        g = np.stack((a[:-1], c[:-1], c[1:], a[1:]), 1)
        nn = np.stack((n[:-1], n[:-1], n[1:], n[1:]), 1) * e
        if (np.cross(g[0, 1] - g[0, 0], g[0, 3] - g[0, 0]) @ nn[0, 0]) < 0:
            g, nn = g[:, ::-1], nn[:, ::-1]
        m.quads(g, "belt", None, nn)


def belts(M, hx):
    """Hanging on the pillar; the driver's one a second time, fastened."""
    for y, on, off in ((-.36, "belt_on", "belt_off"), (.36, None, "interior")):
        k = -1 if y < 0 else 1                                           # outwards
        top, low = np.array([-.233, y + k * .322, 1.15]), np.array([-.20, y + k * .300, .36])
        tongue = np.array([hx - .02, y - k * .262, .590])
        m = M[on] if on else Mesh()
        strap(m, [top, [-.12, y + k * .17, 1.06], [.045, y + k * .06, .88], [.10, y - k * .09, .70], tongue], [(0, -k, 0), (.1, -k * .6, .7), (.8, 0, .55), (.8, 0, .55), (.8, 0, .55)])      # it leaves the pillar with its face inwards and turns onto the chest
        strap(m, [tongue, [.10, y - k * .12, .60], [.12, y + k * .10, .585], [-.05, y + k * .275, .50], low], (.55, 0, .8))
        m.box(Frame(tongue, (1, 0, 0), (0, 1, 0)), -.011, .011, -.003, .003, -.02, .014, "steel", .001)
        m = M[off]
        strap(m, [top, [-.250, y + k * .325, .90], [-.245, y + k * .335, .62], low], (0, -k, 0))
        m.box(Frame((-.248, y + k * .322, .80), (1, 0, 0), (0, 1, 0)), -.028, .028, -.004, .004, -.012, .012, "car_trim", .002)
        m.box(Frame((-.248, y + k * .322, .775), (1, 0, 0), (0, 1, 0)), -.011, .011, -.002, .002, -.02, .0, "steel", .001)
        M["interior"].box(Frame(top + [0, k * .008, 0], (1, 0, 0), (0, 1, 0)), -.031, .031, -.012, .012, -.036, .036, "lining_light", .008)
        ring_ = Frame(top + [0, -k * .0045, 0], (.62, 0, .78), (0, 1, 0), (-.78, 0, .62)) if on else Frame(top + [0, -k * .0045, 0], (1, 0, 0), (0, 1, 0))      # the ring turns the way the belt pulls it
        M["interior"].box(ring_, -.030, .030, -.0022, .0022, -.009, .009, "car_trim", .002)
        M["interior"].box(ring_, -.0255, .0255, -.0027, .0027, -.0035, .0035, "slot", .0005)


def doors(M, b):
    """Inner side of the doors: arm rest, handle, window switches."""
    for k in (1, -1):
        y = k * .765
        for x, dx in ((-.62, .27), (.28, .34)):
            m = M["door" if k < 0 and x > 0 else "interior"]
            solid(m, "dash_soft", lambda X, Y, Z: smin(rbox((X, Y, Z), (x, y, .705), (dx, .040, .030), .024), rbox((X, Y, Z), (x, k * .795, .62), (dx, .022, .085), .02), .03), (x - dx - .03, y - .09, .50), (x + dx + .03, y + .09, .76), .010)
            m.box(Frame((x + dx * .45, k * .762, .835), (1, 0, 0), (0, -k, 0)), -.070, .070, -.012, .008, -.030, .030, "dash_panel", .012)
            m.box(Frame((x + dx * .45 + .006, k * .762, .835), (1, 0, 0), (0, -k, 0)), -.045, .045, .008, .020, -.011, .011, "trim_silver", .005)
        f = Frame((.36, k * .745, .7365), (0, -1, 0), (0, 0, 1), (1, 0, 0))
        m.box(f, -.026, .026, -.004, .002, -.085, .085, "car_trim", .005)
        n = ((.045, -.012), (.045, .012), (.005, -.012), (.005, .012)) if k < 0 else ((.03, 0),)
        for z, s in n:
            m.box(f, s - .009, s + .009, .002, .0065, z - .013, z + .013, "dash_panel", .003)


# -------------------------------------------------- figures and letters that are swapped
SEG = {0: "abcdef", 1: "bc", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgedc", 7: "abc", 8: "abcdefg", 9: "abfgcd"}


def digit(m, n, h, mat, lean=.10):
    """Seven segments, middle at the origin, drawn on a panel that faces the driver."""
    w, t = h * .52, h * .115
    H2 = h / 2
    s = dict(a=[(-w / 2, H2), (w / 2, H2)], g=[(-w / 2, 0), (w / 2, 0)], d=[(-w / 2, -H2), (w / 2, -H2)], f=[(-w / 2, 0), (-w / 2, H2)], b=[(w / 2, 0), (w / 2, H2)], e=[(-w / 2, -H2), (-w / 2, 0)], c=[(w / 2, -H2), (w / 2, 0)])
    g = shapely.union_all([LineString(np.array(s[k]) * .86 + np.mean(s[k], 0) * .14).buffer(t / 2, cap_style="square", join_style="mitre") for k in SEG[n]])
    return shapely.affinity.skew(g, 7, 0, origin=(0, 0))


def swaps(lean_speed, lean_dial):
    o = []
    for n in range(10):
        a, b = Mesh(f"seg_{n}"), Mesh(f"ink_{n}")
        stamp(a, facing(0, 0, 0, lean_speed), digit(a, n, .0175, None), "seg_blue", .0004)
        stamp(b, facing(0, 0, 0, lean_dial), digit(b, n, .0072, None), "lcd_ink", .0002)
        o += [a, b]
    m = Mesh("ink_point")
    stamp(m, facing(0, 0, 0, lean_dial), box(-.0004, -.0004, .0004, .0004), "lcd_ink", .0002)
    o.append(m)
    for g in "PRNDB":
        m = Mesh(f"gear_{g}")
        put_text(m, facing(0, 0, 0, lean_dial), g, HEAVY, .0130, "lcd_ink", depth=.0002)
        o.append(m)
    for name, r in (("needle_l", .050), ("needle_s", .037)):
        m = Mesh(name)
        f = facing(0, 0, 0, lean_dial)
        stamp(m, f, Polygon([(-.0016, -.012), (.0016, -.012), (.0006, r), (-.0006, r)]), "needle_red", .0012)
        o.append(m)
    for n, (_, _, _, w, h, r, _) in MIRRORS.items():
        at, eye, view = MIRRORS[n][:3]
        m = Mesh(f"mirror_{n}")
        g = looking(np.zeros(3), aim(np.array(at), eye, view))
        pane(m, g, rrect(w, h, r), f"mirror_{n}", True)
        o.append(m)
    return o


NAMES = ("body", "body_glass", "door", "door_glass", "interior", "interior_glass", "lamps", "steer", "blinker", "wiper", "selector", "handbrake", "throttle", "brake", "brake2", "belt_on", "belt_off", "wheel", "wipe_driver", "wipe_side")


PANE = []                                                                # where the glass of the driver's door belongs, once the car is built


def pane_at():
    return PANE[0]


def build():
    """Every mesh, and where the moving ones belong."""
    M = {k: Mesh(k) for k in NAMES}
    b = exterior(M)
    interior(M, b)
    cabin.fit(M, b)
    W.wheel(M["wheel"], SIZE["tyre_radius"], SIZE["tyre_width"])
    x, y, z, lean = DIALS
    f = facing(x, y, z, lean)
    c = facing(.623, 0, .80, .10).at(0, 0, -.030)
    r = lambda v: [round(float(q), 5) for q in v]
    o, down = pane_down(b)
    PANE[:] = [np.array(o)]
    for m, at in (("door", HINGE), ("door_glass", np.array(o))):         # their pivots
        M[m].V = [v - at for v in M[m].V]
    spec = dict(
        eye=r(EYE), bonnet=[1.35, 0, 1.12], fov=86, hull=[SIZE["length"] / 2, SIZE["width"] / 2, .68], hull_z=.99, hull_x=round((b.x_f + b.x_r) / 2, 4),
        beams=[[2.02, .58, .70], [2.02, -.58, .70]],
        door=dict(at=r(HINGE), axis=[0, 0, 1], reach=round(float(HINGE[0] - DOOR[-1][0]), 3)), pane=dict(at=r(o), axis=[1, 0, 0], move=round(down, 3)),
        steer=dict(at=r(WHEEL), axis=r(AXIS)),
        blinker=dict(at=r(WHEEL + AXIS * .075), axis=r(AXIS), move=8), wiper=dict(at=r(WHEEL + AXIS * .075), axis=r(AXIS), move=8),
        selector=dict(at=r(LEVER), axis=[0, 1, 0], P=STEPS["P"], R=STEPS["R"], N=STEPS["N"], D=STEPS["D"], B=STEPS["B"]),
        handbrake=dict(at=r(HAND), axis=[0, -1, 0], move=27),
        throttle=dict(at=PEDALS["throttle"], axis=[0, -1, 0], move=16), brake=dict(at=PEDALS["brake"], axis=[0, -1, 0], move=13), brake2=dict(at=PEDALS["brake2"], axis=[0, -1, 0], move=13),
        **{k: dict(at=r(o), axis=r(a), move=round(d, 2), rest=r(u), span=r(s)) for k, (o, a, d, u, s) in WIPERS.items()},
        needles={k: dict(at=r(f.p([s, .0015, u])), axis=r(-f.n), mesh="needle_l" if k == "speed" else "needle_s", zero=zero, per=per, top=top) for k, (s, u, _, zero, per, top) in GAUGES.items()},
        speed=[r(c.p([.022 + .0185 - i * .0145, .0023, -.001])) for i in range(3)],                                                # figures from the right
        trip=[r(f.p([.0305 - i * .0052 - (.0024 if i else 0), -.0011, -.0400])) for i in range(4)], point=r(f.p([.0268, -.0011, -.0436])),
        gear=r(f.p([-.0075, -.0011, -.0402])),
        mirrors={k: dict(at=r(at), n=r(aim(np.array(at), eye, view)), w=w, h=h, bend=bend) for k, (at, eye, view, w, h, _, bend) in MIRRORS.items()})
    return [m for m in M.values() if m.n] + swaps(.10, lean), spec
