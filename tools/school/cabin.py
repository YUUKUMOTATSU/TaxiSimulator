"""Fittings of the cabin that only make it look like one: visors, roof handles, reading lamp, cloth and loudspeakers in the doors, seams of the seats.

None of them may stand in the learner's view of the road or of a mirror. Axes as in car.py: x forward, y left, z up, metres; the driver sits on the right (y < 0).
"""
import math

import numpy as np
from shapely.geometry import Point, Polygon
from skimage.measure import find_contours

from shapes import local, root, rrect, solid, stamp                      # first: it finds the folders of the other modules
from carlib import grad, mesh_sdf, rbox, smax
from facade import LATIN_SANS
from kit import Frame, put_text


def ceiling(b, x, y):
    x, y = (np.atleast_1d(np.asarray(a, float)) for a in (x, y))
    return root(b.liner, lambda a: (x, y, a), np.full(len(x), b.H + .02), np.full(len(x), 1.0))


def wall(b, x, z, side):
    """The lining beside the seats."""
    x, z = (np.atleast_1d(np.asarray(a, float)) for a in (x, z))
    return side * root(b.liner, lambda a: (x, side * a, z), np.full(len(x), .95), np.full(len(x), .15))


def visors(m, b):
    for s in (1, -1):
        y, x0, x1 = s * .355, .100, .245
        z0, z1 = ceiling(b, [x0, x1], [y, y]) - .016
        up = np.array([x0 - x1, 0, z0 - z1])                             # for somebody who looks at it from the seat
        up /= np.linalg.norm(up)
        t = np.array([0, -1.0, 0])
        f = Frame(((x0 + x1) / 2, y, (z0 + z1) / 2), t, None, up)
        local(m, f, "lining_light", lambda q, d, z: rbox((q, d, z), (0, 0, 0), (.180, .0085, .072), .0075), (-.20, -.02, -.09), (.20, .02, .09), .006)
        rim = rrect(.350, .134, .012)
        stamp(m, f.at(0, .0085, 0), rim.difference(rim.buffer(-.0018)), "slot", .0003)
        label = f.at(s * .06, .0088, 0)                                  # the note about the airbag
        stamp(m, label, rrect(.090, .040, .003), "sign_amber", .0003)
        stamp(m, label.at(-.032, .0003, 0), Polygon([(-.011, -.010), (.011, -.010), (0, .011)]), "sign_ink", .0002)
        put_text(m, label.at(.010, .0003, .006), "WARNING", LATIN_SANS, .0085, "sign_ink", depth=.0002)
        for k in range(3):
            stamp(m, label.at(.010, .0003, -.004 - k * .0045), rrect(.052 - .008 * k, .0012, .0004), "sign_ink", .0002)
        for e in (1, -1):                                                # rod in its foot on the outer side, clip on the inner one
            p = f.p(np.array([e * .186, 0, -.066]))
            top = ceiling(b, p[0], p[1])[0]
            m.tube([p - t * e * .02, p, [p[0], p[1], top + .002]], .0045, "lining_light", 10)
            m.lathe(Frame((p[0], p[1], top + .002), (1, 0, 0), (0, -1, 0), (0, 0, -1)), [(.016, 0), (.015, .006), (.006, .010)], "lining_light", 16)


def handles(m, b):
    """Over the doors of everybody but the driver."""
    for x0, x1, s in ((.02, .24, 1), (-.72, -.50, 1), (-.72, -.50, -1)):
        q = np.linspace(0, 1, 15)
        x = x0 + (x1 - x0) * q
        y = np.full(15, s * .560)
        z = ceiling(b, x, y) + .004
        h = np.clip(np.minimum(q, 1 - q) / .16, 0, 1)
        h = h * h * (3 - 2 * h)
        p = np.c_[x, y - s * .012 * h, z - .038 * h]
        m.tube(p, .0075 + .0025 * (1 - h), "lining_light", 12)
        for i in (0, -1):
            a = p[i] + [0, 0, -.006]
            m.box(Frame(a, (1, 0, 0), (0, -s, 0)), -.020, .020, -.013, .013, -.006, .012, "lining_light", .005)


def reading_lamp(m, b):
    x = .055
    z = ceiling(b, x, 0)[0]
    f = Frame((x, 0, z), (0, -1, 0), (0, 0, -1), (1, 0, 0))
    m.box(f, -.075, .075, -.004, .014, -.045, .045, "lining_light", .008)
    for s in (1, -1):
        m.box(f.at(s * .036, 0, -.006), -.030, .030, .010, .0165, -.026, .026, "panel_white", .005)
        m.box(f.at(s * .036, 0, .032), -.012, .012, .010, .0170, -.006, .006, "car_trim", .003)
    m.box(f.at(0, 0, -.006), -.0035, .0035, .010, .0170, -.022, .022, "car_trim", .001)


def pad(m, b, side, plan, box_, thick, mat, step=.0075):
    """Something soft on the lining beside the seats: plan(x, z) is the distance to its outline."""
    (x0, z0), (x1, z1) = box_
    y = np.abs(wall(b, np.array([x0, x1, x0, x1]), np.array([z0, z0, z1, z1]), side))

    def f(x, Y, z):
        a, c = plan(x, z) + .006, np.abs(b.liner(x, Y, z)) - thick + .006
        return np.sqrt(np.maximum(a, 0) ** 2 + np.maximum(c, 0) ** 2) + np.minimum(np.maximum(a, c), 0) - .006
    lo, hi = sorted((side * (y.min() - .05), side * (y.max() + .05)))
    v, n, t = mesh_sdf(f, (x0 - .02, lo, z0 - .02), (x1 + .02, hi, z1 + .02), step)
    m.add(v, n, t, mat)


def door_cards(M, b):
    for s in (1, -1):
        for x0, x1, front in ((-.10, .56, True), (-.86, -.36, False)):
            m = M["door" if s < 0 and front else "interior"]
            cx, w = (x0 + x1) / 2, (x1 - x0) / 2

            def cloth(x, z, cx=cx, w=w):
                e = .012 * np.clip((x - cx) / w, -1, 1)                  # a little higher in front
                a, c = np.abs(x - cx) - w + .03, np.abs(z - .850 - e) - .070 + .03
                return np.sqrt(np.maximum(a, 0) ** 2 + np.maximum(c, 0) ** 2) + np.minimum(np.maximum(a, c), 0) - .03
            pad(m, b, s, cloth, ((x0, .77), (x1, .94)), .0055, "door_cloth")
            if front:                                                    # loudspeaker, low in front
                c = np.array([.60, wall(b, .60, .455, s)[0], .455])
                n = grad(b.liner, c[None])[0][0] * -1
                t = np.cross((0, 0, 1.0), n)
                t /= np.linalg.norm(t)
                f = Frame(c, t, n, np.cross(n, t))
                m.lathe(Frame(c, t, np.cross(n, t), n), [(.086, -.012), (.085, .005), (.080, .0085), (.075, .006), (.050, .0085), (.0001, .0095)], "door_card", 48, 50)
                dots = [Point(0, 0)] + [Point(.0105 * k * math.cos(2 * math.pi * i / (6 * k)), .0105 * k * math.sin(2 * math.pi * i / (6 * k))) for k in range(1, 7) for i in range(6 * k)]
                for p in dots:
                    q = math.hypot(p.x, p.y)
                    stamp(m, f.at(0, np.interp(q, [0, .050, .075], [.0096, .0087, .0064]), 0), p.buffer(.0027, quad_segs=3), "slot", .0002)


def seams(m, f, y, half, x0, x1, z0, z1, over):
    """The line where the lighter middle of a seat meets its sides, on both sides of it. f: the seat; over: only above this height."""
    X, Z = np.arange(x0, x1, .006), np.arange(z0, z1, .006)
    for s in (1, -1):
        d = f(X[:, None], np.full((1, 1), s * half), Z[None])
        for c in find_contours(np.asarray(d, float), 0):
            p = np.c_[x0 + c[:, 0] * .006, np.full(len(c), y + s * half), z0 + c[:, 1] * .006]
            keep = p[:, 2] > over
            if keep.sum() < 12:
                continue
            i = np.where(~keep)[0]
            if len(i):                                                   # begin where it is out of sight, so that it stays one piece
                p = np.roll(p[:-1], -i[0], 0)
                p = p[p[:, 2] > over]
            if len(p) > 24:
                p = p[::2]
            for _ in range(3):
                p[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
            m.tube(p, .0024, "seat_dark", 6)


def housings(m, b):
    """The rear wheels stand in the cabin: covers over their arches, beside the bench."""
    ax, r = -b.wb / 2, b.arch + .028
    for s in (1, -1):
        def f(x, y, z):
            d = smax(np.sqrt((x - ax) ** 2 + (z - b.tyre) ** 2) - r, b.arch_y - .028 - s * y, .05)
            return np.maximum(d, b.liner(x, y, z) - .012)
        solid(m, "door_card", f, (ax - r - .02, min(s * .48, s * .86), .24), (ax + r + .02, max(s * .48, s * .86), b.tyre + r + .03), .014)


def fit(M, b):
    m = M["interior"]
    visors(m, b)
    handles(m, b)
    reading_lamp(m, b)
    door_cards(M, b)
    housings(m, b)
