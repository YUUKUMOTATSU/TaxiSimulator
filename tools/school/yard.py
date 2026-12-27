"""What stands on the edge of the course itself: the wall of the hill, the hut and the shelter at the level crossing, the roof over parked cars, the covered way, the side building.

Same axes as town.py. The hill's wall and the covered way run along x and are laid piece by piece along a path; the side building has its south-west corner at the origin.
"""
import numpy as np
from facade import Part, rng_of
from kit import WORLD as X
from kit import Frame
from town import FRONT, bench, cooler, meter, sides, shrub, wall


def sheet(P, x0, x1, a, b, mat, pitch=.13, high=.03, under=None):
    """Corrugated sheet from the line y, z = a to b, its waves running that way."""
    n = max(2, round((x1 - x0) / pitch))
    x = x0 + (x1 - x0) * np.arange(4 * n + 1) / (4 * n)
    w = np.array([0, 0, high, high])[np.arange(4 * n + 1) % 4]
    lo, hi = np.c_[x, np.full(len(x), a[0]), a[1] + w], np.c_[x, np.full(len(x), b[0]), b[1] + w]
    P.m.quads(np.stack((lo[:-1], lo[1:], hi[1:], hi[:-1]), 1), mat)
    d = np.array([0, 0, .004])
    P.m.quads(np.stack((hi[:-1] - d, hi[1:] - d, lo[1:] - d, lo[:-1] - d), 1), under or mat)


def pillar(P, x, y, h, mat="galv", w=.05, foot=True):
    P.b(X, x - w, x + w, y - w, y + w, 0, h, mat, .006)
    if foot:
        P.b(X, x - w - .06, x + w + .06, y - w - .06, y + w + .06, 0, .014, "galv", .002)
        for i in (-1, 1):
            for j in (-1, 1):
                P.m.cyl(X.at(x + i * (w + .035), y + j * (w + .035), 0), .009, .014, .035, "galv", 6)


def hill_wall():
    """2 m of concrete wall along x beside the hill's road, a coping on it, a joint at its end."""
    P = Part("hill_wall")
    P.b(X, -1.012, 1.012, -.095, .095, -.35, .69, "wall_block", .004)
    P.b(X, -1.012, 1.012, -.115, .115, .69, .755, "concrete", .012)
    for s in (-1, 1):
        P.b(X, -1.0, 1.0, s * .095 - .002, s * .095 + .002, .10, .108, "joint_grey", 0), P.b(X, .994, 1.004, s * .096 - .002, s * .096 + .002, -.2, .69, "joint_grey", 0)
        for x in (-.5, .5):                                              # holes that let the water out, and where the shuttering was tied
            P.m.lathe(Frame((x, s * .0955, .16), (-s, 0, 0), (0, 0, 1), (0, s, 0)), [(.022, 0), (.020, .003), (.0001, .003)], "slot", 12)
    return P.done()


def rail_house():
    """6.4 x 9.6 m, one storey with a flat roof: the instructors' hut by the level crossing. Its door looks to +x."""
    P, rng = Part("rail_house"), rng_of("rail house")
    L, W, H = 6.4, 9.6, 3.05
    F = sides(L, W)
    holes = [[(-2.4, -.8, 1.0, 2.2, 2), (.6, 2.2, 1.0, 2.2, 2)], [(-2.2, -1.0, 1.4, 2.2, 2), (1.0, 1.6, 1.6, 2.2, 1)], [(-4.0, -2.2, .95, 2.2, 2), (.9, 2.7, .95, 2.2, 2), (3.1, 4.3, .95, 2.2, 2)], [(-3.6, -1.8, 1.0, 2.2, 2), (1.2, 3.0, 1.0, 2.2, 2)]]
    for (f, l), h in zip(F, holes):
        wall(P, f, l, .1, H, h, "side_cream", rng)
        P.b(f, -l / 2 - .02, l / 2 + .02, -.3, .03, -.1, .14, "concrete", .012)
        P.b(f, -l / 2 - .06, l / 2 + .06, -.1, .07, H - .02, H + .25, "roof_edge", .01), P.b(f, -l / 2 - .09, l / 2 + .09, -.12, .10, H + .25, H + .285, "alu", .006)
        for z in np.arange(.55, H - .05, .455):                          # panels with their joints
            for a, b in zip([-l / 2, *[q[1] + .05 for q in sorted(h)]], [*[q[0] - .05 for q in sorted(h)], l / 2]):
                P.b(f, a, b, 0, .003, z, z + .010, "joint_grey", 0)
        for s in (-l / 2 + .12, l / 2 - .12) if l > 8 else (l / 2 - .12,):
            P.m.tube(f.p([[s, .07, .05], [s, .07, H + .05]]), .035, "unit_white", 10)
    P.b(X, -L / 2 + .1, L / 2 - .1, -W / 2 + .1, W / 2 - .1, H + .08, H + .16, "roof_flat", .01), P.b(X, -L / 2 + .1, L / 2 - .1, .02, .09, H + .16, H + .19, "alu", .004)
    f = F[2][0]
    P.b(f, -1.5, -.55, -.02, .035, .14, 2.2, "door_steel", .006), P.b(f, -1.38, -.68, .035, .04, 1.35, 2.0, "pane_dark", .004), P.b(f, -1.43, -1.35, .035, .085, 1.0, 1.14, "alu", .004)
    P.b(f, -1.75, -.3, 0, .85, 2.35, 2.41, "alu", .01), P.b(f, -1.75, -.3, 0, .9, -.1, .10, "concrete", .015)
    P.b(f, -.35, .55, .0, .03, 1.05, 1.85, "alu", .008), P.b(f, -.31, .51, .03, .034, 1.09, 1.81, "sign_paper", .002)
    for k in range(6):
        a, z = -.27 + (k % 3) * .26, 1.13 + (k // 3) * .34
        P.b(f, a, a + .21, .034, .036, z, z + .29, str(rng.choice(["unit_white", "cloth_wash_b", "cloth_wash_c"])), 0)
    cooler(P, F[0][0], -.1, 0), cooler(P, F[1][0], .2, 0), meter(P, F[1][0], 2.6, 1.4, 2.9)
    for k, s in enumerate((3.3, 3.75, 4.2)):                             # brooms and a can by the wall
        P.m.tube(f.p([[s, .30, .02], [s + .05, .06, 1.35]]), .012, ("door_wood", "alu", "post_orange")[k], 8)
        P.b(f, s - .14, s + .14, .25, .36, .0, .10, ("post_orange", "can_c", "pane_dark")[k], .01)
    return P.done()


def rail_shelter():
    """2.3 x 4.4 m, 3 m high: a sheet roof over the end of the track, in it the box that works the signals. Rusty where the paint has gone."""
    P = Part("rail_shelter")
    for x in (-1.0, 1.0):
        for y in (-1.95, 0, 1.95):
            pillar(P, x, y, 2.72 + (.1 if x < 0 else 0), "roof_rust" if (x + y) > 1 else "fence_green", .035)
    for y in (-2.0, -.67, .67, 2.0):
        P.b(X, -1.1, 1.1, y - .03, y + .03, 2.70, 2.78, "roof_rust", .005)
    y = np.linspace(-2.2, 2.2, 6)
    for a, b, m in zip(y[:-1], y[1:], ("roof_teal", "roof_teal", "roof_rust", "roof_teal", "roof_rust")):
        n = round((b - a) / .11)
        v = a + (b - a) * np.arange(4 * n + 1) / (4 * n)
        w = np.array([0, 0, .028, .028])[np.arange(4 * n + 1) % 4]
        lo, hi = np.c_[np.full(len(v), -1.15), v, 2.90 + w], np.c_[np.full(len(v), 1.15), v, 2.79 + w]
        P.m.quads(np.stack((lo[:-1], hi[:-1], hi[1:], lo[1:]), 1), m), P.m.quads(np.stack((lo[1:], hi[1:], hi[:-1], lo[:-1]), 1) - [0, 0, .004], "roof_rust")
    x = -1.0 + 2.0 * np.arange(65) / 64                                # a wall of sheet at the far end
    w = np.array([0, 0, .02, .02])[np.arange(65) % 4]
    lo, hi = np.c_[x, 1.93 - w, np.full(65, .25)], np.c_[x, 1.93 - w, np.full(65, 2.7)]
    P.m.quads(np.stack((lo[:-1], lo[1:], hi[1:], hi[:-1]), 1), "roof_teal"), P.m.quads(np.stack((hi[:-1], hi[1:], lo[1:], lo[:-1]), 1) + [0, .004, 0], "roof_teal")
    P.b(X, -.45, .45, 1.1, 1.65, .12, 1.45, "unit_grey", .02), P.b(X, -.55, .55, 1.0, 1.75, 0, .12, "concrete", .01)
    P.b(FRONT, -.40, -.02, -1.10, -1.08, .2, 1.38, "unit_white", .006), P.b(FRONT, .02, .40, -1.10, -1.08, .2, 1.38, "unit_white", .006), P.b(FRONT, -.06, -.04, -1.08, -1.05, .7, .85, "slot", .003)
    P.m.tube([[.3, 1.4, 1.45], [.3, 1.4, 2.2], [.9, 1.9, 2.6]], .02, "unit_grey", 8)
    for k in range(3):                                                   # spare sleepers
        P.b(X, -.95 + k * .24, -.75 + k * .24, -1.6, .6, .0 + .001 * k, .15, "door_wood", .01)
    P.b(X, -.83, -.63, -1.6, .6, .15, .29, "door_wood", .01)
    return P.done()


def car_roof():
    """11.1 x 3.25 m, held from behind (+y): the roof over the first cars of the car park."""
    P = Part("car_roof")
    L, a, b = 11.1, (-1.62, 2.72), (1.62, 2.42)
    sheet(P, -L / 2, L / 2, a, b, "roof_teal", .17, .035)
    for y, z in (a, (.55, 2.519), b):
        P.b(X, -L / 2, L / 2, y - .035, y + .035, z - .10, z - .012, "unit_white", .006)
    for x in (-L / 2, -L / 6, L / 6, L / 2):                             # joints between the four sheets are covered
        x = min(max(x, -L / 2 + .04), L / 2 - .04)
        P.m.quads([[[x - .05, a[0], a[1] + .045], [x + .05, a[0], a[1] + .045], [x + .05, b[0], b[1] + .045], [x - .05, b[0], b[1] + .045]]], "unit_white")
    for x in (-4.6, -1.55, 1.55, 4.6):
        P.m.tube([[x, 1.35, 0], [x, 1.35, 1.6], [x, 1.18, 2.22], [x, .5, 2.42], [x, -1.6, 2.62]], [.07, .07, .065, .055, .04], "unit_white", 12)
        P.b(X, x - .16, x + .16, 1.19, 1.51, 0, .03, "galv", .004)
    P.m.tube([[-L / 2, b[0] + .03, b[1] - .03], [L / 2, b[0] + .03, b[1] - .03]], .045, "unit_white", 8), P.m.tube([[L / 2 - .1, b[0] + .03, b[1] - .05], [4.72, 1.42, 2.0], [4.72, 1.42, .06]], .028, "unit_white", 8)
    return P.done()


def walkway():
    """4 m of covered way along x, 3.7 m wide, open towards the course (-y): people wait here for their car."""
    P = Part("walkway")
    P.b(X, -2.0, 2.0, -1.78, 1.78, -.08, .09, "paver_light", .012)
    P.b(X, -2.005, 2.005, -1.85, 1.85, 2.60, 2.72, "side_grey", .008), P.b(X, -2.0, 2.0, -1.80, 1.80, 2.72, 2.735, "roof_flat", .003)
    for y in (-1.85, 1.85):
        P.b(X, -2.004, 2.004, y - .02, y + .02, 2.52, 2.76, "alu", .006)
    for y in (-1.6, 1.6):
        P.m.cyl(X.at(-1.95, y, 0), .05, .09, 2.6, "alu", 18), P.m.cyl(X.at(-1.95, y, 0), .085, .09, .105, "alu", 18)
    P.b(X, -1.99, -1.91, -1.75, 1.75, 2.48, 2.60, "alu", .008)
    for z in (.55, 1.0):                                                 # a rail towards the road
        P.m.tube([[-1.95, -1.6, z], [2.05, -1.6, z]], .021 if z > .9 else .015, "alu", 10, caps=False)
    P.b(X, -2.0, 2.0, 1.60, 1.68, .09, 1.15, "side_cream", .008), P.b(X, -2.0, 2.0, 1.57, 1.71, 1.15, 1.19, "alu", .006)
    P.b(X, -.6, .6, -.08, .08, 2.575, 2.601, "yard_lens", .003), P.b(X, -.64, .64, -.11, .11, 2.59, 2.602, "unit_white", .003)
    f = Frame((0, 1.42, 0), (1, 0, 0))
    for s in (-1.0, 1.0):
        P.b(f, s - .03, s + .03, -.17, .19, .09, .46, "pane_dark", .008)
    for k in range(4):
        P.b(f, -1.4, 1.4, -.17 + k * .095, -.09 + k * .095, .46, .49, "can_b", .008)
    return P.done()


def annex():
    """The side building in the corner: 11.6 x 19.4 m with a slanting side along the riders' course, two storeys, stairs that end in a hut on the roof."""
    P, rng = Part("annex"), rng_of("annex")
    q = np.array([(-.1, .3), (4.8, .3), (4.8, 3.1), (11.5, 14.6), (11.5, 19.7), (-.1, 19.7)])
    m, H = "wall_grey", 7.1
    for i, (a, b) in enumerate(zip(q, np.roll(q, -1, 0))):
        l, c = np.linalg.norm(b - a), (a + b) / 2
        f = Frame((*c, 0), (*(b - a) / l, 0))
        for k in range(2):
            z, holes = .15 + k * 3.45, []
            n = int(l // 2.7)
            for j in range(n):
                s = -l / 2 + (j + .5) * l / n
                if i == 0 or (i, k, j) in ((5, 0, 3), (3, 0, 0)):
                    continue
                holes.append((s - .85, s + .85, z + .9, z + 2.4, 2))
            if i == 0:
                holes = [(-1.4, 1.4, z + .02, z + 2.5, 2)] if k == 0 else [(-1.7, 1.7, z + .8, z + 2.4, 3)]
            wall(P, f, l, z, z + 3.45, holes, m, rng, "alu", lit=.3)
            for s0, s1, z0, z1, *_ in holes:
                P.b(f, s0 - .06, s1 + .06, 0, .04, z1 + .03, z1 + .08, m, .006)
        P.b(f, -l / 2 - .02, l / 2 + .02, 0, .028, 3.42, 3.58, "wall_white", .004), P.b(f, -l / 2 - .02, l / 2 + .02, -.3, .04, -.15, .15, "concrete", .012)
        P.b(f, -l / 2 - .01, l / 2 + .01, -.18, .0, H - .05, H + .55, m, .01), P.b(f, -l / 2 - .04, l / 2 + .04, -.22, .04, H + .55, H + .60, "alu", .008)
        P.m.tube(f.p([[l / 2 - .3, .07, .1], [l / 2 - .3, .07, H]]), .045, "unit_white", 10)
    c = q + (q.mean(0) - q) * .01
    t = np.array([[0, 1, 2], [0, 2, 3], [0, 3, 5], [3, 4, 5]])
    P.m.add(np.c_[c, np.full(6, H + .12)], np.tile([0, 0, 1.0], (6, 1)), t, "roof_flat")
    for f, l in sides(4.7, 7.6, 2.35, 6.4):                              # the stairs' hut
        wall(P, f, l, H, H + 2.7, [(-.45, .45, H + .15, H + 2.2, 1)] if l < 5 else [], m, rng, "alu", lit=.1), P.b(f, -l / 2 - .12, l / 2 + .12, -.3, .12, H + 2.7, H + 2.82, "concrete", .01)
    P.b(X, .1, 4.6, 2.7, 10.1, H + 2.6, H + 2.75, "roof_flat", .01)
    for k in range(4):
        u = FRONT.at(2.2 + k * 1.25, -13.2, H + .2)
        P.b(u, -.5, .5, -.38, .38, 0, 1.3, "unit_white", .02), P.m.lathe(X.at(2.2 + k * 1.25, 13.2, H + 1.5), [(.32, 0), (.32, .04), (.29, .04), (.29, .01), (.0001, .01)], "unit_grille", 20)
        for z in np.arange(.15, 1.2, .1):
            P.b(u, -.43, .43, .38, .388, z, z + .03, "unit_grille", .001)
    f = Frame((2.35, .3, 0), (1, 0, 0))
    P.b(f, -2.0, 2.0, 0, 1.5, 2.85, 3.0, "panel_white", .012), P.b(f, -2.1, 2.1, 0, 1.6, -.1, .10, "paver_mid", .012), P.b(f, -.9, .9, .2, 1.0, .10, .112, "mat_dark", .004)
    bench(P, 6.2, 1.2, 1.5)
    return P.done()


def planter_row():
    """4 m of flower pots and boxes, along x."""
    P, rng = Part("planter_row"), rng_of("pots")
    x, k = -1.9, 0
    while x < 1.85:
        w = float(rng.uniform(.17, .25))
        P.m.lathe(X.at(x + w, float(rng.uniform(-.05, .05)), 0), [(.0001, 0), (w * .72, 0), (w, .30), (w * 1.06, .30), (w * 1.06, .34), (w * .92, .34), (w * .9, .29), (.0001, .29)], ("brick_red", "unit_white", "post_orange", "pane_dark")[int(rng.integers(4))], 24, 40)
        shrub(P, x + w, 0, w * 1.05, float(rng.uniform(.35, .75)), f"pot{k}", z=.24, near=True)
        x, k = x + 2 * w + float(rng.uniform(.06, .22)), k + 1
    return P.done()


def build():
    for make in (hill_wall, rail_house, rail_shelter, car_roof, walkway, annex, planter_row):
        yield make()
