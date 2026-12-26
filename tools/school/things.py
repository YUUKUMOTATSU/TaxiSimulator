"""What stands about on the driving school's course: signs, signals, the level crossing, obstacles, fence, hedges, trees, buildings.

Where they stand is written in Content/Exam/course.json. Axes: metres, z up, the ground at 0. What faces somebody (signs, signals) looks towards -y, and
a word on the road is read driving towards +y: turned by the driver's direction minus 90 degrees it is right for them. Cars, hedges, fences run along x.
"""
import math
import os
import random
import sys

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [os.path.join(HERE, "..", "ginza"), os.path.join(HERE, "..", "mihama")]
import people                                                            # noqa: E402
import street                                                            # noqa: E402
from bodywork import without                                             # noqa: E402
from car import EYE, EYE2, HINGE, MIRRORS, SIZE, WHEEL, WIPERS, pane_at, plates, stamp      # noqa: E402
from facade import HEAVY, LATIN_SANS, SANS, Part, letters                # noqa: E402
from kit import WORLD as X                                               # noqa: E402
from kit import Frame, Mesh                                              # noqa: E402

FRONT = Frame((0, 0, 0), (1, 0, 0))                                      # looks towards -y
UNLIT = {"stop_lamp": "tail_off", "tail_lamp": "tail_off", "head_lamp": "panel_white", "back_lamp": "panel_white"}


# ------------------------------------------------------------------ signs
def round_off(points, r):
    return Polygon(points).buffer(-r).buffer(r, 12)


def sign(name, plate, back="galv", high=2.35, draw=None):
    """A plate (shapely, metres, origin in its middle) on a post; draw(frame) puts the picture on it."""
    P = Part("sign_" + name)
    P.m.cyl(X, .03, 0, high + plate.bounds[3] * .6, "galv", 14)
    f = FRONT.at(0, .036, high)
    stamp(P.m, f, plate, back, .004, -.004)
    draw(P, f)
    return P.done()


def signs():
    tri = round_off([(0, -.46), (.46, .335), (-.46, .335)], .045)
    inner = tri.buffer(-.028, join_style=1)

    def red(text, size):
        def draw(P, f):
            stamp(P.m, f, tri, "sign_paper", .0015)
            stamp(P.m, f, inner, "sign_scarlet", .0015, .0015)
            letters(P, f, 0, .10, text, size, "sign_paper", d=.003, font=HEAVY, depth=.0012)
        return draw

    def slow(P, f):
        stamp(P.m, f, tri, "sign_paper", .0015)
        stamp(P.m, f, inner.difference(inner.buffer(-.055, join_style=1)), "sign_scarlet", .0012, .0015)
        letters(P, f, 0, .13, "徐行", .20, "sign_navy", d=.0016, font=HEAVY, depth=.0012)
    yield sign("stop", tri, draw=red("止まれ", .205))
    yield sign("slow", tri, draw=slow)

    q = .45 / math.sqrt(2)
    dia = round_off([(0, -q * 1.41), (q * 1.41, 0), (0, q * 1.41), (-q * 1.41, 0)], .04)

    def yellow(picture):
        def draw(P, f):
            stamp(P.m, f, dia, "sign_ink", .0015)
            stamp(P.m, f, dia.buffer(-.022), "sign_amber", .0012, .0015)
            for g in picture:
                stamp(P.m, f, g, "sign_ink", .0012, .0027)
        return draw
    train = box(-.15, -.13, .15, .17).buffer(.02).difference(shapely.union_all([box(-.115, .03, -.012, .13), box(.012, .03, .115, .13), Point(-.09, -.06).buffer(.025), Point(.09, -.06).buffer(.025)]))
    yield sign("rail", dia, draw=yellow([train, box(-.19, -.20, .19, -.175)]))
    up = [Polygon([(-.27, -.13), (.27, -.13), (.27, .15)])]

    def hill(P, f):
        yellow(up)(P, f)
        letters(P, f, .135, -.065, "12%", .10, "sign_amber", d=.0039, font=LATIN_SANS, depth=.0012)
    yield sign("hill", dia, draw=hill)

    house = round_off([(-.42, -.40), (.42, -.40), (.42, .18), (0, .45), (-.42, .18)], .03)

    def walk(P, f):
        stamp(P.m, f, house, "sign_paper", .0015)
        stamp(P.m, f, house.buffer(-.02, join_style=2), "sign_navy", .0012, .0015)
        stamp(P.m, f, Polygon([(-.31, -.33), (.31, -.33), (0, .30)]), "sign_paper", .0012, .0027)
        man = [Point(.0, .115).buffer(.04), LineString([(0, .06), (-.01, -.06), (-.075, -.20)]).buffer(.024), LineString([(-.01, -.06), (.075, -.19)]).buffer(.022), LineString([(-.075, -.03), (0, .045), (.075, -.02)]).buffer(.016)]
        stamp(P.m, f, shapely.union_all(man), "sign_ink", .0012, .0039)
        for i in range(4):
            stamp(P.m, f, box(-.21 + i * .115, -.30, -.15 + i * .115, -.25), "sign_ink", .0012, .0039)
    yield sign("walk", house, draw=walk)

    for name, text in (("board_s", "Ｓ字コース"), ("board_crank", "クランク"), ("board_back", "方向変換"), ("board_side", "縦列駐車"), ("board_sharp", "鋭角コース"), ("board_hill", "坂道コース"), ("board_goal", "発着点")):
        P = Part(name)                                                   # low boards that name the parts of the course
        w = .17 * len(text) + .16
        for s in (-w / 2 + .08, w / 2 - .08):
            P.m.cyl(X.at(s, .03, 0), .02, 0, 1.0, "galv", 10)
        P.b(FRONT, -w / 2, w / 2, -.012, .0, .70, 1.0, "sign_paper", .006)
        P.b(FRONT, -w / 2 + .015, w / 2 - .015, 0, .0012, .715, .985, "sign_navy", .0004)
        letters(P, FRONT, 0, .85, text, .17, "sign_paper", d=.0012, font=SANS, depth=.0012)
        yield P.done()


def words():
    """Lettering on the road, five times as long as it is wide."""
    for name, text, w, h in (("mark_stop", "止まれ", .95, 1.75), ("mark_slow", "徐行", 1.0, 2.0)):
        P = Part(name)
        for i, c in enumerate(text):
            q, n, t = street._flat_text(c, HEAVY, 1.0)
            v = np.c_[q[:, 0] * w, ((len(text) - 1) / 2 - i) * (h + .35) + q[:, 2] * h, np.full(len(q), .007)]
            P.m.add(v, np.tile([0, 0, 1.0], (len(v), 1)), street.fix(v, t), "paint_white")
        yield P.done()


# ------------------------------------------------------------------ level crossing
def crossing():
    P = Part("rail_alarm")                                               # crossbuck, two red lamps, bell
    P.m.cyl(X, .16, 0, .25, "concrete", 20)
    for i in range(9):
        P.m.cyl(X, .055, .25 + i * .32, .57 + i * .32, "sign_amber" if i % 2 else "sign_ink", 18, caps=False)
    P.m.lathe(X, [(.055, 3.13), (.05, 3.16), (.0001, 3.17)], "sign_ink", 18)
    for a in (35, -35):
        g = FRONT.at(0, .075 + (.02 if a > 0 else 0), 2.75)
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        b = Frame(g.o, g.t * c + g.up * s, g.n, g.up * c - g.t * s)
        for i in range(10):
            P.b(b, -.6 + i * .12, -.48 + i * .12, 0, .012, -.075, .075, "sign_amber" if i % 2 else "sign_ink", .001)
    P.b(FRONT, -.42, .42, .05, .09, 2.02, 2.08, "sign_ink", .008)
    for s in (-.3, .3):
        g = FRONT.at(s, .07, 2.05)
        l = Frame(g.o, g.t, -g.up, g.n)
        P.m.lathe(l, [(.0001, -.01), (.19, -.01), (.19, .012), (.155, .014)], "sign_ink", 32)
        P.m.lathe(l, [(.15, .012), (.10, .035), (.0001, .045)], "rail_lamp_l" if s < 0 else "rail_lamp_r", 32)
    P.m.lathe(X.at(0, 0, 3.17), [(.0001, .16), (.07, .13), (.1, .04), (.11, 0), (.0001, 0)], "paint_grey", 20)
    P.b(FRONT, -.2, .2, .05, .22, 1.0, 1.5, "paint_grey", .015)
    yield P.done()

    P = Part("rail_gate")                                                # its arm turns about (0, -.22, .88); the road is to its +x side
    P.b(X, -.2, .2, -.2, .2, 0, .12, "concrete", .015)
    P.b(X, -.17, .17, -.15, .15, .12, 1.05, "sign_amber", .02)
    P.b(X, -.05, .05, -.2, -.15, .78, .98, "sign_ink", .01)
    yield P.done()
    P = Part("rail_arm")                                                 # lies along +x
    f = Frame((0, 0, 0), (1, 0, 0), (0, -1, 0), (0, 0, 1))
    P.b(f, -.55, -.1, -.03, .03, -.09, .09, "paint_grey", .01)
    for i in range(11):
        P.m.cyl(Frame(f.p([[i * .36, 0, 0]])[0], f.n, f.up, f.t), .03 - i * .0012, 0, .36, "sign_ink" if i % 2 else "sign_amber", 12, caps=i == 10)
    yield P.done()

    gauge = 1.067 / 2
    P = Part("track_road")                                               # let into the road: 7.9 m along y
    for s in (-1, 1):
        P.b(X, s * gauge, s * (gauge + .065), -3.95, 3.95, -.05, .011, "steel", .004)
        P.b(X, s * (gauge - .06), s * gauge, -3.95, 3.95, -.05, .0065, "black", .001)
        P.b(X, s * (gauge - .075), s * (gauge - .06), -3.95, 3.95, -.05, .010, "iron", .001)
    yield P.done()
    P = Part("track_side")                                               # and on its bed beyond it: 5 m from the origin towards +y, with a buffer at the end
    rng = street.rng_of("school track")
    P.m.poly([(-1.35, 0), (1.35, 0), (1.35, 5.2), (-1.35, 5.2)], .06, "ballast")
    P.m.quads([[[1.35, 0, .06], [1.75, -.0, -.02], [1.75, 5.4, -.02], [1.35, 5.2, .06]], [[-1.35, 5.2, .06], [-1.75, 5.4, -.02], [-1.75, 0, -.02], [-1.35, 0, .06]]], "ballast")
    n = 3000
    q = np.c_[rng.uniform(-1.6, 1.6, n), rng.uniform(.03, 5.3, n)]
    h = rng.uniform(.018, .034, (n, 1))
    z = np.where(np.abs(q[:, :1]) > 1.35, .06 - (np.abs(q[:, :1]) - 1.35) * .2, .06)
    P.bb(X, np.c_[q - h, z - h], np.c_[q + h * rng.uniform(.7, 1.2, (n, 1)), z + h * .8], "ballast", .006)
    for y in np.arange(.3, 5.0, .6):
        P.b(X, -1.05, 1.05, y - .1, y + .1, .02, .10, "concrete", .012)
    for s in (-1, 1):
        a, b = s * gauge, s * (gauge + .065)
        m = (a + b) / 2
        P.b(X, m - .06, m + .06, 0, 5.0, .10, .115, "iron", .003)
        P.b(X, m - .009, m + .009, 0, 5.0, .115, .21, "iron", .002)
        P.b(X, a, b, 0, 5.0, .21, .25, "steel", .008)
        P.b(X, m - .07, m + .07, 4.6, 4.8, .24, 1.1, "sign_amber", .01)
    P.b(X, -.95, .95, 4.5, 4.62, .85, 1.12, "sign_ink", .01)
    for i in range(5):
        P.b(X, -.9 + i * .4, -.7 + i * .4, 4.49, 4.5, .86, 1.11, "sign_amber", .001)
    yield P.done()


# ------------------------------------------------------------------ in the way
def obstacles():
    P = Part("cone")
    P.b(X, -.19, .19, -.19, .19, 0, .03, "rubber", .012)
    pr = [(.145, .03), (.03, .70)]
    at = lambda z: np.interp(z, [.03, .70], [.145, .03])
    for z0, z1, m in ((.03, .30, "cone_red"), (.30, .42, "sign_paper"), (.42, .53, "cone_red"), (.53, .63, "sign_paper"), (.63, .70, "cone_red")):
        P.m.lathe(X, [(at(z0), z0), (at(z1), z1)], m, 28)
    P.m.lathe(X, [(pr[1][0], .70), (.022, .71), (.0001, .71)], "cone_red", 28)
    yield P.done()
    P = Part("barrier")                                                  # folding A-frame, 1.2 m
    for s in (-1, 1):
        g = Frame((0, 0, .84), (1, 0, 0), None, np.array([0, s * math.sin(.30), math.cos(.30)]))
        g = Frame(g.o, g.t, np.cross(g.t, g.up), g.up)
        for x in (-.57, .57):
            P.b(g, x - .017, x + .017, -.017, .017, -.88, .0, "sign_amber", .006)
        for z in (-.03, -.62):
            P.b(g, -.57, .57, -.015, .015, z - .015, z + .015, "sign_amber", .006)
        for z0, z1 in ((-.27, -.05), (-.55, -.33)):
            P.b(g, -.585, .585, .018 if s > 0 else -.026, .026 if s > 0 else -.018, z0, z1, "sign_amber", .003)
            h = Frame(g.o + g.n * s * .0262, g.t * s, g.n * s, g.up)
            for x in np.arange(-.72, .6, .24):
                stripe = Polygon([(x, z0), (x + .12, z0), (x + .12 + (z1 - z0), z1), (x + (z1 - z0), z1)]).intersection(box(-.58, z0 + .004, .58, z1 - .004))
                stamp(P.m, h, stripe, "sign_ink", .001)
    yield P.done()


def whole(M, put, glass, number):
    """The car with everything that is a mesh of its own in the learner's: door, steering wheel, the mirrors' faces. number: on its plates."""
    body = without(M["body"], "car_green")
    plates(body, number)
    put(body)
    put(M["interior"])
    put(M["door"], X.at(*HINGE))
    put(M["steer"], X.at(*WHEEL))
    for k in ("wipe_driver", "wipe_side"):
        put(M[k], X.at(*WIPERS[k][0]))
    for k in MIRRORS:
        m, face = M["mirror_" + k], Mesh()
        face.merge(m)
        face.mats = ["pane_dark"] * len(face.mats)
        put(face, X.at(*MIRRORS[k][0]))
    glass.merge(M["body_glass"])
    glass.merge(M["interior_glass"])
    glass.merge(M["door_glass"], X.at(*pane_at()))


def others(meshes):
    """The other cars of the school: their lamps can be lit, the wheels are the learner's, a learner and an instructor sit in it."""
    M = {m.name: m for m in meshes}
    solid, glass = Mesh("other_car"), Mesh("other_car_glass")
    whole(M, solid.merge, glass, "31-08")
    people.seated(solid, EYE, "c", WHEEL + [-.02, 0, .02])
    people.seated(solid, EYE2, "a")
    return solid, glass


def parked(meshes):
    """The school's own car as a thing that only stands there: one mesh, and its glass."""
    M = {m.name: m for m in meshes}
    solid, glass = Mesh("parked_car"), Mesh("parked_car_glass")

    def plain(m, f=None):                                                # its lamps are off for good
        lit, m.mats = m.mats, [UNLIT.get(k, k) for k in m.mats]
        solid.merge(m, f)
        m.mats = lit
    whole(M, plain, glass, "17-45")
    for x in (1, -1):
        for y in (1, -1):
            t = y * SIZE["track_front"] / 2
            plain(M["wheel"], Frame((x * SIZE["wheelbase"] / 2, t, SIZE["tyre_radius"]), (y, 0, 0), (0, y, 0)))
    return solid, glass


# ------------------------------------------------------------------ round about
def yard_lamp():
    """8 m pole with a lamp that hangs over the road, which is to its +x side."""
    P = Part("yard_lamp")
    P.b(X, -.22, .22, -.22, .22, -.05, .10, "concrete", .02)
    P.b(X, -.14, .14, -.14, .14, .10, .118, "galv", .003)
    for a in (-.1, .1):
        for b in (-.1, .1):
            P.m.cyl(X.at(a, b, 0), .012, .118, .15, "galv", 6)
    P.m.cyl(X, .075, .118, 8.0, "galv", 20, r1=.045)
    P.b(FRONT, -.05, .05, .055, .075, .55, .95, "galv", .004)           # its little door
    P.m.tube(np.array([[0, 0, 7.8], [.12, 0, 8.02], [.45, 0, 8.14], [1.0, 0, 8.18]]), .03, "galv", 12)
    P.b(X, .85, 1.55, -.14, .14, 8.13, 8.22, "paint_grey", .02)
    P.b(X, .95, 1.50, -.11, .11, 8.118, 8.131, "yard_lens", .002)
    return P.done()


def hedge():
    """2 m of clipped hedge along x, high enough to hide a car behind the corner."""
    rng = street.rng_of("school hedge")
    P, n, L, W, H = Part("hedge"), 5200, 2.0, .7, 1.25
    P.b(X, -L / 2, L / 2, -W / 2 + .1, W / 2 - .1, 0, H - .1, "hedge_core", .05)
    side = rng.random(n)
    u, v = rng.uniform(-1, 1, n), rng.uniform(0, 1, n)
    c = np.where((side < .38)[:, None], np.c_[u * L / 2, np.full(n, -W / 2 + .05), v * (H - .05)], np.where((side < .76)[:, None], np.c_[u * L / 2, np.full(n, W / 2 - .05), v * (H - .05)], np.c_[u * L / 2, (v - .5) * (W - .08), np.full(n, H - .05)]))
    out = np.where((side < .38)[:, None], [[0, -1.0, .2]], np.where((side < .76)[:, None], [[0, 1.0, .2]], [[0, 0, 1.0]]))
    c = c + rng.normal(0, .03, (n, 3))
    nrm = out + rng.normal(0, .55, (n, 3))
    nrm /= np.linalg.norm(nrm, axis=1)[:, None]
    t = np.cross(nrm, rng.normal(0, 1, (n, 3)))
    t /= np.linalg.norm(t, axis=1)[:, None]
    b = np.cross(nrm, t)
    s = rng.uniform(.028, .046, n)[:, None]
    shape = np.array([[0, -1.2], [.75, -.2], [0, 1.2], [-.75, -.2]])
    q = np.stack([c + s * (t * p[0] + b * p[1]) for p in shape], 1)
    tr = (np.array([[0, 1, 2], [0, 2, 3]])[None] + (np.arange(n) * 4)[:, None, None]).reshape(-1, 3)
    vn = nrm * .5 + out * .8
    P.m.add(q.reshape(-1, 3), np.repeat(vn / np.linalg.norm(vn, axis=1)[:, None], 4, 0), tr, "hedge", np.tile(shape, (n, 1)))
    return P.done()


def fence():
    """4 m of green mesh fence along x."""
    P = Part("fence")
    for x in (-2, 0):
        P.b(X, x - .025, x + .025, -.025, .025, 0, 1.85, "fence_green", .006)
    for z in (.12, .95, 1.78):
        P.b(X, -2, 2, -.012, .012, z - .012, z + .012, "fence_green", .003)
    x = np.arange(-1.95, 2, .10)
    P.bb(X, np.c_[x - .003, np.full(len(x), .013), np.full(len(x), .1)], np.c_[x + .003, np.full(len(x), .019), np.full(len(x), 1.8)], "fence_green", 0)
    z = np.arange(.2, 1.8, .15)
    P.bb(X, np.c_[np.full(len(z), -2.0), np.full(len(z), .019), z - .003], np.c_[np.full(len(z), 2.0), np.full(len(z), .025), z + .003], "fence_green", 0)
    return P.done()


def rail(name="hill_rail"):
    """2 m of white hand rail along x, on the kerbs of the hill."""
    P = Part(name)
    P.m.cyl(X.at(-1, 0, 0), .024, 0, .8, "panel_white", 12)
    for z in (.42, .79):
        P.m.tube([[-1, 0, z], [1, 0, z]], .02, "panel_white", 10, caps=False)
    return P.done()


LIT = random.Random(5)                                                   # who is at home in the evening


def windows(P, f, s0, s1, z0, z1, n, w, sill, head, wall, d=0.0):
    """A plain front: a wall with n panes, their frames, and a dark room behind the glass that is only painted."""
    step = (s1 - s0) / n
    P.b(f, s0, s1, d - .3, d, z0, z0 + sill, wall, .01)
    P.b(f, s0, s1, d - .3, d, z0 + head, z1, wall, .01)
    for i in range(n + 1):
        a, b = (s0 if i == 0 else s0 + i * step - (step - w) / 2), (s1 if i == n else s0 + i * step + (step - w) / 2)
        P.b(f, a, b, d - .3, d, z0 + sill, z0 + head, wall, .01)
    for i in range(n):
        a, b = s0 + i * step + (step - w) / 2, s0 + (i + 1) * step - (step - w) / 2
        P.b(f, a, b, d - .2, d - .16, z0 + sill, z0 + head, "pane_lit" if LIT.random() < .3 else "pane_dark", .001)
        for q in (a, (a + b) / 2 - .03, b - .06):
            P.b(f, q, q + .06, d - .17, d - .12, z0 + sill, z0 + head, "alu", .004)
        for q in (sill, head - .06):
            P.b(f, a, b, d - .17, d - .11, z0 + q, z0 + q + .06, "alu", .004)


def box_house(P, L, W, z1, wall, trim="concrete", parapet=.6):
    """The flat roof and the parapet of a building L along x and W along y."""
    P.b(X, -L / 2 + .2, L / 2 - .2, -W / 2 + .2, W / 2 - .2, z1 - .2, z1, trim, .01)
    for a, b, c, d in ((-L / 2, L / 2, -W / 2, -W / 2 + .2), (-L / 2, L / 2, W / 2 - .2, W / 2), (-L / 2, -L / 2 + .2, -W / 2, W / 2), (L / 2 - .2, L / 2, -W / 2, W / 2)):
        P.b(X, a, b, c, d, z1 - .3, z1 + parapet, wall, .01)
        P.b(X, a - .03, b + .03, c - .03, d + .03, z1 + parapet, z1 + parapet + .05, "alu", .01)


def sides(L, W):
    """Frames of the four fronts, each with its length."""
    return ((Frame((0, -W / 2, 0), (1, 0, 0)), L), (Frame((0, W / 2, 0), (-1, 0, 0)), L), (Frame((L / 2, 0, 0), (0, 1, 0)), W), (Frame((-L / 2, 0, 0), (0, -1, 0)), W))


def buildings():
    P = Part("school_house")                                             # 42 x 8 m, two storeys; its front looks onto the course
    L, W = 42.0, 8.0
    for i, (f, l) in enumerate(sides(L, W)):
        for k in range(2):
            z = .15 + k * 3.5
            if i == 0 and k == 0:                                        # the hall with the glass front in the middle
                windows(P, f, -l / 2, -5, z, z + 3.5, 8, 1.7, .8, 2.6, "wall_cream")
                windows(P, f, 5, l / 2, z, z + 3.5, 8, 1.7, .8, 2.6, "wall_cream")
                windows(P, f, -5, 5, z, z + 3.5, 5, 1.85, .05, 2.75, "wall_cream")
            else:
                windows(P, f, -l / 2, l / 2, z, z + 3.5, max(2, round(l / 2.1)), 1.7 if l > 20 else 1.2, .8, 2.6, "wall_cream")
        P.b(f, -l / 2 - .02, l / 2 + .02, 0, .03, 3.35, 3.65, "wall_blue", .005)
        P.b(f, -l / 2, l / 2, -.3, .02, -.1, .15, "concrete", .01)
    box_house(P, L, W, 7.15, "wall_cream")
    f = FRONT.at(0, W / 2, 0)
    P.b(f, -5.5, 5.5, 0, 2.4, 3.05, 3.3, "panel_white", .02)
    for s in (-5.2, 5.2):
        P.m.cyl(X.at(s, -W / 2 - 2.2, 0), .07, 0, 3.05, "panel_white", 16)
    letters(P, f, 0, 7.15, "自動車教習所", .75, "wall_blue", d=.0, font=HEAVY, depth=.06)
    P.b(X, 12, 16, -1.5, 1.5, 7.15, 9.0, "wall_cream", .02)
    yield P.done()

    P = Part("small_house")                                              # 8 x 5 m, the shed near the level crossing
    for f, l in sides(8.0, 5.0):
        windows(P, f, -l / 2, l / 2, .1, 2.9, max(1, round(l / 2.6)), 1.4, .9, 2.1, "wall_grey")
        P.b(f, -l / 2, l / 2, -.3, .02, -.1, .1, "concrete", .01)
    box_house(P, 8.0, 5.0, 2.9, "wall_grey", parapet=.2)
    yield P.done()

    for name, L, W, n, wall in (("flats_a", 44.0, 11.0, 10, "wall_cream"), ("flats_b", 30.0, 12.0, 7, "wall_brick")):      # far away: slabs, balconies, dark glass
        P = Part(name)
        P.b(X, -L / 2, L / 2, -W / 2 + 1.4, W / 2 - 1.2, 0, n * 2.9 + .6, wall, .02)
        P.b(X, -2.2, 2.2, -2, 2, n * 2.9 + .6, n * 2.9 + 3.2, wall, .02)
        k = round(L / 6)
        for i in range(n):
            z = i * 2.9 + .3
            for s, d in ((-1, 1.4), (1, 1.2)):
                e = s * W / 2
                P.b(X, -L / 2, L / 2, min(e, e - s * d), max(e, e - s * d), z - .2, z, "concrete", .01)
                P.b(X, -L / 2, L / 2, min(e, e - s * .12), max(e, e - s * .12), z, z + 1.1, "wall_white", .01)
            for j in range(k):
                a = -L / 2 + j * L / k
                P.b(X, a - .06, a + .06, -W / 2 + .1, -W / 2 + 1.4, z, z + 2.7, wall, .01)
                P.b(X, a + .7, a + L / k - .9, -W / 2 + 1.34, -W / 2 + 1.42, z + .05, z + 2.15, "pane_dark", .001)
                P.b(X, a + 1.2, a + 2.1, W / 2 - 1.22, W / 2 - 1.17, z, z + 2.1, "paint_grey", .002)
                P.b(X, a + 2.8, a + 4.0, W / 2 - 1.22, W / 2 - 1.17, z + .9, z + 2.0, "pane_dark", .002)
        yield P.done()

    for name, wall, roof in (("home_a", "wall_white", "roof_dark"), ("home_b", "wall_grey", "roof_brown"), ("home_c", "wall_brick", "roof_dark")):
        P = Part(name)                                                   # 9 x 7 m, two storeys, gable along x
        L, W = 9.0, 7.0
        for f, l in sides(L, W):
            for k in range(2):
                windows(P, f, -l / 2, l / 2, .3 + k * 2.8, 3.1 + k * 2.8, 3 if l > 8 else 2, 1.5, .9, 2.1, wall)
            P.b(f, -l / 2, l / 2, -.3, .03, -.1, .3, "concrete", .01)
        z, top, o = 5.9, 7.6, .5
        for s in (-1, 1):
            a = np.array([[-L / 2 - o, s * (W / 2 + o), z - .22], [L / 2 + o, s * (W / 2 + o), z - .22], [L / 2 + o, 0, top], [-L / 2 - o, 0, top]])
            up = a + [0, 0, .12]
            P.m.quads([up if s < 0 else up[::-1], a[::-1] if s < 0 else a], roof)
            P.m.quads([[a[0], a[1], up[1], up[0]] if s < 0 else [a[1], a[0], up[0], up[1]]], roof)
        for s in (-1, 1):
            x = s * L / 2
            g = np.array([[x, -W / 2, z - .02], [x, W / 2, z - .02], [x, 0, top - .02]])
            g = g if s > 0 else g[::-1]
            P.m.add(g, np.tile([s, 0, 0.0], (3, 1)), [[0, 1, 2]], wall)
            for t in (-1, 1):                                            # barge boards close the ends of the roof
                b = np.array([[x + s * o, t * (W / 2 + o), z - .22], [x + s * o, 0, top], [x + s * o, 0, top + .12], [x + s * o, t * (W / 2 + o), z - .10]])
                P.m.quads([b if s * t < 0 else b[::-1]], roof)
        yield P.done()


def build(car_meshes):
    """[(mesh, kind)] of everything."""
    out = []
    for P in (*signs(), *words(), *crossing(), *obstacles(), yard_lamp(), hedge(), fence(), rail(), *buildings(), street.signal(), street.signal(True), street.signal_pole(3.2), street.ped_post(), street.tree("tree_a", 11, 6.4, 1.7, 2.2, 9000), street.tree("tree_b", 12, 7.4, 2.0, 2.4, 10000)):
        out.append((P.m, "props"))
        if P.g.n:
            out.append((P.g, "props"))
    return [*out, *((m, "props") for m in (*parked(car_meshes), *others(car_meshes))), *((m, "part") for m in people.walkers())]
