"""国際大通り in front of Kaihin-Makuhari Station: roads, footways, footbridges, the Keiyo Line viaduct, planting, furniture.

Everything that repeats comes from tools/ginza/street.py; what is drawn here follows the map layers in site.json.
"""
import math

import numpy as np
import shapely
from shapely.ops import substring

import street as gz
from facade import HEAVY, LATIN_SANS, SANS, Part, letters, loft, rng_of
from kit import Frame, Mesh, put_text

KERB = .15
HALF = 11.7                             # middle line to the kerb
MED = 3.6                               # half width of the planted median
LANE = {"in": 5.75, "out": 9.05}        # lane centres
BOX = (-760.0, -520.0, 1130.0, 520.0)
WEST, EAST = -381.0, 946.0              # ends of the main carriageway
TX = np.r_[-760, -560, np.arange(-420, 841, 105), 960, 1130]
TY = np.array([-520, -260, -130, -45, 0, 45, 130, 260, 520.])
X = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))
DECK = 6.0                              # floor of the footbridges
RAIL = 7.4                              # floor of the railway viaduct
# crossings: opening of the median, zebras over the main road, stop lines (+x traffic, -x traffic), right-turn pockets before (+x, -x)
CROSS = [dict(gap=(-400, -338), zebra=(), stop=(None, -340.5), pocket=(0, 0)),
         dict(gap=(-17.5, 17.5), zebra=(), stop=(-20.5, 22.5), pocket=(60, 60)),
         dict(gap=(306.5, 334), zebra=(309.6,), stop=(305.0, 336.0), pocket=(0, 42)),
         dict(gap=(418.5, 476), zebra=(421.6, 472.6), stop=(417.4, 476.8), pocket=(30, 55)),
         dict(gap=(724, 774), zebra=(727.2, 770.8), stop=(722.8, 775.2), pocket=(60, 60)),
         dict(gap=(925, 960), zebra=(), stop=(None, None), pocket=(0, 0))]
SIDE_ZEBRA = [(318.2, 326.2, 17.5), (317.5, 328, -17.5), (434.2, 442, 19.5), (455.4, 463, 19.5), (436, 444, -17.5), (456.5, 464.5, -17.5), (740, 748, 21), (750, 758, 21), (740, 748, -21), (750, 758, -21), (603.8, 612.2, -17.5), (170, 178, -17.5)]
CYCLE = [("A", 45), ("Ay", 3), ("r", 3), ("B", 28), ("By", 3), ("r", 3)]
OFFSETS = [85 - 60, 0, 85 - 22, 85 - 31, 85 - 53]             # a green wave at 50 km/h away from the coast
ROTARY = [shapely.box(405, -99, 470, -12), shapely.box(283, -82, 331, -12)]


def width(r):
    c, one = r["cls"], r["one"]
    if r["name"] == "海浜大通り":
        return 11.4
    if c == "trunk":
        return 11.0 if r["sub"] != "link" else 6.5
    if c == "tertiary":
        return 7.8 if one else 9.0
    return 5.8 if one else 7.0


_net = {}


def parts(g, least=.02):
    return [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]


def lines(g, least=.05):
    return [p for p in getattr(g, "geoms", [g]) if p.geom_type == "LineString" and p.length > least]


def net(site):
    """Areas of the plan: carriageways, blocks, medians, lots, decks, viaduct."""
    if _net:
        return _net
    big = shapely.box(*BOX)
    R, svc = [], []
    for r in site["roads"]:
        c = r["cls"]
        L = shapely.LineString(r["p"])
        if c in ("tertiary", "trunk", "unclassified", "residential") and (r["lv"] <= 0 or r["name"] == "海浜大通り"):
            on_main = np.abs(np.array(r["p"])[:, 1]).max() < 13 and L.length > 15
            R.append((r, L.buffer(width(r) / 2), on_main))
        elif c == "service" and r["lv"] == 0:
            if any(b.contains(L.centroid) for b in ROTARY):
                R.append((dict(r, one=True, name="rotary"), L.buffer(3.6), False))
            else:
                svc.append(L.buffer(2.7))
    main = shapely.box(WEST, -HALF, EAST, HALF)
    roads = shapely.unary_union([main] + [g for _, g, m in R if not m]).intersection(big)
    roads = roads.buffer(.6).buffer(-.6)
    houses = shapely.unary_union([shapely.Polygon(b["ring"]).buffer(0) for b in site["buildings"] if b.get("cls") != "roof"])
    land = []
    for p in parts(big.difference(roads)):
        q = p.buffer(-6, join_style="round").buffer(6) if p.area > 900 else shapely.Polygon()
        if q.area < .9 * p.area:
            q = p.buffer(-.8).buffer(.8)
        land += parts(q.intersection(big), 2)
    roads = big.difference(shapely.unary_union(land)).buffer(0)           # whatever the rounded corners leave over is carriageway
    # raised median: noses at the crossings, pockets for right turns
    med = shapely.box(CROSS[0]["gap"][1], -MED, CROSS[-1]["gap"][0], MED)
    for c in CROSS:
        a, b = c["gap"]
        med = med.difference(shapely.box(a, -9, b, 9))
        p, q = c["pocket"]
        if p:
            med = med.difference(shapely.Polygon([(a - p, .7), (a, .7), (a, 5), (a - p - 22, 5), (a - p - 22, MED)]))
        if q:
            med = med.difference(shapely.Polygon([(b + q, -.7), (b, -.7), (b, -5), (b + q + 22, -5), (b + q + 22, -MED)]))
    med = [p.buffer(-.6).buffer(.6) for p in parts(med.buffer(0))]
    lots = shapely.unary_union(svc).buffer(5.4).buffer(-5.4).difference(roads.buffer(.05)).difference(houses.buffer(.3)).intersection(big)
    blocks = shapely.unary_union(land)
    green = shapely.unary_union([shapely.Polygon(g["ring"], g["holes"]).buffer(0) for g in site["green"]]).intersection(blocks.buffer(-.5)).difference(lots).difference(houses.buffer(.2))
    water = shapely.unary_union([shapely.Polygon(g["ring"], g["holes"]).buffer(0) for g in site["water"]]).difference(houses).difference(roads.buffer(1))
    # footbridges
    D = shapely.unary_union([shapely.LineString(d["p"]).buffer(2.1) for d in site["decks"] if d["cls"] != "steps" and shapely.LineString(d["p"]).length > 1.5])
    rail = shapely.unary_union([shapely.LineString(r["p"]).buffer(2.9) for r in site["rail"]]).buffer(3).buffer(-3).intersection(big)
    stn = next(shapely.Polygon(b["ring"]) for b in site["buildings"] if b["name"] == "海浜幕張")
    D = D.difference(houses.buffer(-.4)).difference(rail.buffer(1.0)).difference(stn.buffer(.3))
    D = shapely.unary_union([p for p in parts(D.buffer(.3).buffer(-.3), 6)])
    shapely.prepare(roads), shapely.prepare(houses)
    _net.update(roads=roads, list=R, blocks=blocks, land=land, med=med, lots=lots, green=green, water=water, decks=D, rail=rail, houses=houses, big=big, station=stn)
    return _net


class Tiles:
    """One Part per tile of the plan, so that every mesh stays small enough for good indirect light."""

    def __init__(self, name):
        self.name, self.q = name, {}

    def at(self, x, y):
        i, j = int(np.clip(np.searchsorted(TX, x, "right") - 1, 0, len(TX) - 2)), int(np.clip(np.searchsorted(TY, y, "right") - 1, 0, len(TY) - 2))
        return self.q.setdefault((i, j), Part(f"{self.name}_{i:02d}_{j}"))

    def flat(self, g, z, mat, up=True):
        if g.is_empty:
            return
        x0, y0, x1, y1 = g.bounds
        shapely.prepare(g)
        for a, b in zip(TX[:-1], TX[1:]):
            for c, d in zip(TY[:-1], TY[1:]):
                if b < x0 or a > x1 or d < y0 or c > y1:
                    continue
                for p in parts(g.intersection(shapely.box(a, c, b, d))):
                    p = shapely.geometry.polygon.orient(p.simplify(.01))
                    self.at((a + b) / 2, (c + d) / 2).m.poly(np.array(p.exterior.coords)[:-1], z, mat, up, [np.array(h.coords)[:-1] for h in p.interiors])

    def done(self):
        return [p.done() for p in self.q.values()]


def stroke(G, line, w, mat="paint_white", z=.007, dash=None, clip=None):
    """Painted line along a path; dash = (on, off)."""
    L = line if hasattr(line, "geom_type") else shapely.LineString(line)
    if clip is not None:
        L = L.difference(clip)
    for q in lines(L, .3):
        ps = [q] if dash is None else [substring(q, a, min(a + dash[0], q.length)) for a in np.arange(0, q.length - dash[0] * .4, sum(dash))]
        for p in ps:
            c = np.array(p.coords)
            for a, b in zip(c[:-1], c[1:]):
                l = np.hypot(*(b - a))
                k = max(int(l / 25), 1)
                n = np.array([-(b - a)[1], (b - a)[0]]) / max(l, 1e-9) * w / 2
                for i in range(k):
                    u, v = a + (b - a) * i / k, a + (b - a) * (i + 1) / k
                    G.at(*((u + v) / 2)).m.quads(np.array([[[*(u - n), z], [*(v - n), z], [*(v + n), z], [*(u + n), z]]]), mat)


def rect(G, x0, x1, y0, y1, mat="paint_white", z=.007):
    G.at((x0 + x1) / 2, (y0 + y1) / 2).m.quads(np.array([[[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]]]), mat)


def arrow(G, x, y, d, kinds):
    """Lane arrows, 5 m long, pointing along d (+1/-1 = x)."""
    m = G.at(x, y).m
    shapes = {"s": [[-2.5, -.08], [.9, -.08], [.9, -.28], [2.5, 0], [.9, .28], [.9, .08], [-2.5, .08]],
              "l": [[-1.3, .06], [-.2, .62], [-.42, .8], [.62, .92], [.2, .12], [0, .38], [-1.1, -.14]]}
    for k in kinds:
        p = np.array(shapes["s" if k == "s" else "l"], float)
        if k == "r":
            p = p[::-1] * [1, -1]
        if k in "lr" and "s" not in kinds:
            stem = np.array([[-2.5, -.08], [-1.2, -.08], [-1.2, .08], [-2.5, .08]]) * [d, d] + [x, y]
            m.poly(stem, .008, "paint_white")
        m.poly(p * [d, d] + [x, y], .008, "paint_white")


def kerbs(G, ring, rng, lots, fine=True):
    """Kerb stones along a block; where a drive crosses the footway a ramp instead."""
    r = np.asarray(ring)
    for a, b in zip(r, np.roll(r, -1, 0)):
        L = float(np.hypot(*(b - a)))
        mid = (a + b) / 2
        if L < .03 or (min(abs(mid[0] - BOX[0]), abs(mid[0] - BOX[2])) < .1 and abs((b - a)[0]) < .1) or (min(abs(mid[1] - BOX[1]), abs(mid[1] - BOX[3])) < .1 and abs((b - a)[1]) < .1):
            continue
        close = fine and abs(mid[1]) < 60 and -390 < mid[0] < 800
        k = max(int(round(L / (1.0 if close else 6.0))), 1)
        x = np.linspace(0, L, k + 1)
        f = Frame((*a, 0), (*(b - a), 0))
        c = f.p(np.c_[(x[:-1] + x[1:]) / 2, np.zeros(k), np.zeros(k)])[:, :2]
        ramp = shapely.dwithin(lots, shapely.points(c), .5) if lots is not None else np.zeros(k, bool)
        for i in np.unique(np.arange(k) // 20):
            j = np.arange(k)[np.arange(k) // 20 == i]
            P = G.at(*c[j].mean(0))
            s = j[~ramp[j]]
            if len(s):
                P.bb(f, np.c_[x[s] + .004, np.full(len(s), -.18), np.full(len(s), -.1)], np.c_[x[s + 1] - .004 + (.012 if L < 1 else 0), np.zeros(len(s)), np.full(len(s), KERB)], "kerb", .018)
            for q in j[ramp[j]]:
                P.m.quads(f.p([[[x[q], .4, .005], [x[q + 1], .4, .005], [x[q + 1], -.05, KERB], [x[q], -.05, KERB]]])[:, ::-1], "concrete")


def ground(site):
    """Carriageways, markings, footways, grass and water in tiles."""
    N = net(site)
    rng = rng_of("mihama ground")
    G = Tiles("street")
    G.flat(N["roads"], 0, "asphalt")
    for x0, x1, y0, y1 in ((-262, -214, 7.4, 10.8), (96, 141, -7.3, -4.0), (228, 233, -11.6, -3.7), (512, 566, 4.0, 7.3), (642, 650, 3.7, 11.6)):       # trench repairs
        G.flat(shapely.box(x0, y0, x1, y1), .004, "asphalt_new")
    z = KERB - .012
    lots, green, water, blocks = N["lots"], N["green"], N["water"], N["blocks"]
    strip = shapely.union_all([shapely.box(WEST + 40, s, 925, e) for s, e in ((HALF + .2, HALF + 1.75), (-HALF - 1.75, -HALF - .2))])
    open_ = shapely.union_all([shapely.box(a - 5, -30, b + 5, 30) for a, b in (c["gap"] for c in CROSS[:-1])] + [shapely.box(x - 5.5, -30, x + 5.5, 0) for x in (174, 608)] + [shapely.box(380, 0, 405, 30)]
                            + [shapely.box(x - 9, s * HALF - 3, x + 9, s * HALF + 3) for x, s in STOPS] + [lots.buffer(2.0)])
    strip = strip.intersection(blocks.buffer(-.19)).difference(open_)
    band = shapely.box(WEST, -HALF - 7, EAST, HALF + 7).intersection(blocks).difference(lots)
    side = N["roads"].buffer(3.6).intersection(blocks).difference(band).difference(lots).difference(green)
    rest = blocks.difference(shapely.union_all([band, side, lots, green, water]))
    plaza = shapely.union_all([shapely.box(265, -260, 610, -18), shapely.box(20, 18, 320, 260), shapely.box(465, 18, 740, 260), shapely.box(20, -130, 270, -18)])
    G.flat(band.difference(strip).difference(green), z, "pave_walk")
    G.flat(strip, z, "soil")
    G.flat(side, z, "pave_brick")
    G.flat(lots, z, "asphalt_new")
    G.flat(green, z, "grass")
    G.flat(water.intersection(blocks), z, "water")
    G.flat(rest.intersection(plaza), z, "pave_plaza")
    G.flat(rest.difference(plaza), z, "pave_yard")
    G.flat(N["big"], -.06, "asphalt")
    G.flat(blocks.buffer(-.3), z - .03, "pave_yard")
    for p in N["land"]:
        for ring in [p.exterior] + list(p.interiors):
            kerbs(G, np.array(shapely.LinearRing(ring.coords).simplify(.02).coords)[:-1], rng, lots, p.area > 40)
    for p in N["med"]:
        kerbs(G, np.array(shapely.geometry.polygon.orient(p).simplify(.02).exterior.coords)[:-1], rng, None)
        G.flat(p.buffer(-.18), z + .004, "soil")
    markings(G, site, N)
    guidance(G, N, lots)
    for x in np.arange(-330, 920, 24.0):                                 # gutters and gratings along the kerb
        for s in (1, -1):
            if any(c["gap"][0] - 3 < x < c["gap"][1] + 3 for c in CROSS) or not blocks.contains(shapely.Point(x + .5, s * (HALF + .5))):
                continue
            P = G.at(x, s * HALF)
            P.b(X, x, x + .9, s * (HALF - .06), s * (HALF - .4), -.02, .008, "iron", .003)
            P.bb(X, np.c_[x + .06 + np.arange(9) * .09, np.full(9, min(s * (HALF - .1), s * (HALF - .36))), np.full(9, .006)], np.c_[x + .1 + np.arange(9) * .09, np.full(9, max(s * (HALF - .1), s * (HALF - .36))), np.full(9, .012)], "iron", .002)
    for x, y in ((-301, 5.6), (-188, -9.2), (-122, 9.0), (-61, 5.9), (44, -5.6), (118, 9.2), (203, -9.0), (258, 5.6), (372, -5.8), (508, 9.1), (585, -5.9), (668, 9.0), (706, -9.2), (3, 3), (452, -2), (748, 4)):
        P = G.at(x, y)
        P.m.lathe(Frame((x, y, 0), (1, 0, 0), (0, 1, 0)), [(.33, 0), (.33, .012), (.305, .012), (.3, .006), (.29, .012), (.0001, .012)], "iron", 32, 20)
    return G.done()


STOPS = [(105.5, -1), (123.2, 1), (-213.8, 1), (-208.4, -1), (533.6, -1), (658.8, -1), (654.0, 1)]        # bus stops on the main road, from the map


def markings(G, site, N):
    clear = shapely.union_all([shapely.box(c["gap"][0], -HALF, c["gap"][1], HALF) for c in CROSS])
    a, b = CROSS[0]["gap"][1], 925
    for s in (1, -1):
        stroke(G, [(a, s * (HALF - .8)), (b, s * (HALF - .8))], .15, clip=shapely.union_all([clear] + ([shapely.box(169, -20, 179, 0), shapely.box(603, -20, 613, 0)] if s < 0 else [shapely.box(384, 0, 402, 20)])))
        stroke(G, [(a, s * 7.4), (b, s * 7.4)], .15, dash=(5, 5), clip=shapely.union_all([clear] + [shapely.box(st - 32, 0, st, 20) if s > 0 else shapely.box(st, -20, st + 32, 0) for c in CROSS for st in [c["stop"][0 if s > 0 else 1]] if st is not None]))
    for m in N["med"]:                                                   # edge line round the islands
        stroke(G, shapely.LineString(np.array(m.buffer(.42).exterior.coords)), .12, clip=clear)
    for c in CROSS:
        for s, st, pk, g in ((1, c["stop"][0], c["pocket"][0], c["gap"][0]), (-1, c["stop"][1], c["pocket"][1], c["gap"][1])):
            if st is None:
                continue
            far = st - s * 32
            stroke(G, [(far, s * 7.4), (st, s * 7.4)], .15)
            rect(G, *sorted((st, st - s * .45)), *sorted((s * (.95 if pk else MED + .5), s * (HALF - .9))))
            if pk:
                stroke(G, [(g - s * (pk + 8), s * (MED + .42)), (st, s * (MED + .42))], .15, dash=None)
                for q in (9, 32):
                    arrow(G, st - s * q, s * 2.2, s, "r")
            for q in (9, 30):
                arrow(G, st - s * q, s * 5.75, s, "s"), arrow(G, st - s * q, s * 9.05, s, "sl")
        for x in c["zebra"]:
            for y in np.arange(-HALF + .5, HALF - .5, .95):
                rect(G, x - 2, x + 2, y, y + .48)
    for x0, x1, y in SIDE_ZEBRA:
        for x in np.arange(x0 + .2, x1 - .4, .95):
            rect(G, x, x + .48, y - 1.9, y + 1.9)
    for x, s in ((-120, 1), (218, 1), (548, 1), (286, -1), (-96, -1), (690, -1)):       # 50 km/h
        for y in LANE.values():
            f = Frame((x, s * y, .1), (0, -s, 0), (0, 0, 1), (s, 0, 0))
            q, n, t = gz._flat_text("50", HEAVY, 1.15)
            q = q * [1, 1, 3.4]
            G.at(x, s * y).m.add(f.p(q) * [1, 1, 0] + [0, 0, .009], np.tile([0, 0, 1.0], (len(q), 1)), gz.fix(f.p(q), t), "paint_yellow")
    # side roads: edge lines, lane or centre lines, away from the crossings
    ends = {}
    for r, g, m in N["list"]:
        for p in (r["p"][0], r["p"][-1]):
            ends.setdefault(tuple(np.round(p, 1)), []).append(r["name"])
    knots = [shapely.Point(p).buffer(13) for p, v in ends.items() if len(v) >= 3]
    clip = shapely.union_all(knots + [shapely.box(WEST - 20, -HALF - 10.5, EAST + 20, HALF + 10.5)])
    for r, g, m in N["list"]:
        if m or r["name"] == "rotary":
            continue
        L = shapely.LineString(r["p"])
        w = width(r)
        for s in (1, -1):
            stroke(G, L.offset_curve(s * (w / 2 - .45)), .13, clip=clip)
        if r["cls"] in ("tertiary", "trunk"):
            if r["one"]:
                k = (0,) if w < 9 else (-1.75, 1.75)
                for o in k:
                    stroke(G, L.offset_curve(o) if o else L, .13, dash=(5, 5), clip=clip)
            else:
                stroke(G, L, .13, "paint_yellow", clip=clip)
    for x0, x1, y in ((-9.6, -2.3, -27.5), (2.3, 9.6, 27.5), (318.6, 325.8, -21.2), (455.3, 463, 23.2), (436.3, 444, -21.2), (740.4, 747.8, -24.8), (750.2, 757.8, 24.8), (170.4, 173.8, -21), (603.7, 607.8, -21)):
        rect(G, x0, x1, y - .22, y + .22)


def guidance(G, N, lots):
    """Yellow guiding blocks along both footways."""
    q = np.arange(-335, 920, .3)
    for s in (1, -1):
        p = np.c_[q, np.full(len(q), s * (HALF + 4.4))]
        ok = shapely.contains_xy(N["blocks"].buffer(-1.0), p) & ~shapely.contains_xy(N["houses"].buffer(.6), p)
        for k in np.unique(np.searchsorted(TX, p[ok][:, 0], "right")):
            t = p[ok][np.searchsorted(TX, p[ok][:, 0], "right") == k]
            P = G.at(t[0, 0], t[0, 1])
            P.bb(X, np.c_[t + .002, np.full(len(t), KERB - .02)], np.c_[t + .298, np.full(len(t), KERB + .002)], "tactile", 0)
            for i in range(4):
                P.bb(X, np.c_[t[:, 0] + .02, t[:, 1] + .03 + i * .073, np.full(len(t), KERB)], np.c_[t[:, 0] + .28, t[:, 1] + .06 + i * .073, np.full(len(t), KERB + .008)], "tactile", 0)


# ------------------------------------------------------------- footbridges
def flights(site):
    """Centre lines of the stairs from the walkways to the ground, top first."""
    N = net(site)
    D, o = N["decks"], []
    for d in site["decks"]:
        if d["cls"] != "steps":
            continue
        L = shapely.LineString(d["p"])
        a, b = shapely.Point(d["p"][0]), shapely.Point(d["p"][-1])
        if L.length < 4 or min(D.distance(a), D.distance(b)) > 2.5 or max(D.distance(a), D.distance(b)) < 2.5 or L.intersection(N["houses"]).length > 1:
            continue
        p = np.array(d["p"], float) if D.distance(a) < D.distance(b) else np.array(d["p"], float)[::-1]
        o.append(p + aside(p, N))
    return o


def aside(p, N, reach=2.6):
    """How far a flight of stairs moves sideways to keep off the road: the map gives its centre line, not its width."""
    e = p[-1] - p[0]
    n = np.array([-e[1], e[0]]) / np.hypot(*e)
    top = N["decks"].distance(shapely.Point(p[0]))
    best = None
    for k in sorted(np.arange(-reach, reach + .01, .2), key=abs):
        q = shapely.LineString(p + n * k).buffer(1.35, cap_style="flat")
        over = q.intersection(N["roads"]).area
        if q.intersection(N["houses"]).area > .5 or N["decks"].distance(shapely.Point(p[0] + n * k)) > max(top, .3):
            continue
        if best is None or over < best[0] - .3:
            best = over, n * k
    return best[1] if best else 0 * n


def columns(site):
    """Places of the columns under the walkways."""
    N = net(site)
    D, o = N["decks"], []
    for d in site["decks"]:
        L = shapely.LineString(d["p"])
        if d["cls"] == "steps" or L.length < 3:
            continue
        for q in np.arange(min(4, L.length / 2), L.length, 13.0):
            c = np.array(L.interpolate(q).coords[0])
            pt = shapely.Point(c)
            if not D.contains(pt.buffer(1.0)) or N["roads"].distance(pt) < 1.1 and not any(m.buffer(-.6).contains(pt) for m in N["med"]) or N["houses"].distance(pt) < 1 or any(np.hypot(*(c - p)) < 8 for p in o):
                continue
            o.append(c)
    return o


def railing(P, a, b, z, h=1.1, mat="steel", glass=False):
    """Straight piece of handrail between two plan points."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    L = float(np.hypot(*(b - a)))
    if L < .1:
        return
    f = Frame((*a, z), (*(b - a), 0))
    k = max(int(round(L / 1.8)), 1)
    x = np.linspace(0, L, k + 1)
    P.bb(f, np.c_[x - .025, np.full(k + 1, -.09), np.zeros(k + 1)], np.c_[x + .025, np.full(k + 1, -.04), np.full(k + 1, h)], mat, 0)
    P.b(f, 0, L, -.1, -.03, h, h + .045, mat, 0 if L < 3 else .01)
    if glass:
        P.g.quads(f.p([[[0, -.065, .1], [L, -.065, .1], [L, -.065, h - .1], [0, -.065, h - .1]]]), "glass_frost")
        return
    for zz in (.12, .34, .56, .78):
        P.b(f, 0, L, -.08, -.05, zz, zz + .028, mat, 0)


def deck(site):
    """Raised walkways of the business district, their stairs and columns."""
    N = net(site)
    G = Tiles("deck")
    D, roads = N["decks"], N["roads"]
    steps = flights(site)
    holes = shapely.union_all([shapely.LineString(s[:2]).buffer(1.35) for s in steps]) if steps else shapely.Polygon()
    G.flat(D, DECK, "pave_deck")
    G.flat(D.buffer(-.3), DECK - .95, "paint_grey", up=False)
    for p in parts(D):
        p = shapely.geometry.polygon.orient(p.simplify(.04))
        for ring in [p.exterior] + list(p.interiors):
            r = np.array(ring.coords)
            for a, b in zip(r[:-1], r[1:]):
                L = float(np.hypot(*(b - a)))
                if L < .02:
                    continue
                k = max(int(L / 20), 1)
                for i in range(k):
                    u, v = a + (b - a) * i / k, a + (b - a) * (i + 1) / k
                    P = G.at(*((u + v) / 2))
                    f = Frame((*u, DECK), (*(v - u), 0))
                    P.b(f, 0, L / k, -.3, .0, -.95, .06, "panel_white", 0 if L < 3 else .012)
                    P.b(f, 0, L / k, -.02, .04, -.22, -.12, "alu", 0)
                    e = shapely.LineString([u, v]).difference(holes).difference(N["houses"].buffer(.6)).difference(N["station"].buffer(.6))
                    for q in lines(e, .2):
                        c = np.array(q.coords)
                        railing(P, c[0], c[-1], DECK + .06, glass=False)
    for s in steps:                                                      # flights of stairs down to the footway
        L = shapely.LineString(s)
        n = int(round((DECK - KERB) / .165))
        for k in range(n):
            u, v = np.array(L.interpolate(L.length * k / n).coords[0]), np.array(L.interpolate(L.length * (k + 1) / n).coords[0])
            z = DECK - (DECK - KERB) * (k + 1) / n
            f = Frame((*u, 0), (*(v - u), 0))
            P = G.at(*u)
            l = float(np.hypot(*(v - u)))
            P.b(f, 0, l + .03, -1.15, 1.15, z - .3, z, "granite_light", 0)
            P.b(f, l - .06, l, -1.1, 1.1, z - .001, z + .004, "black", 0)
        for a, b in zip(s[:-1], s[1:]):
            la, lb = L.project(shapely.Point(a)), L.project(shapely.Point(b))
            za, zb = (DECK - (DECK - KERB) * q / L.length for q in (la, lb))
            t = b - a
            l = np.hypot(*t)
            nrm = np.array([t[1], -t[0]]) / l
            P = G.at(*a)
            for o in (-1.2, 1.2):
                p, q = a + nrm * o, b + nrm * o
                g = Frame((*p, za), (*t, zb - za), (*nrm, 0), np.array([0, 0, 1.0]))
                sl = math.hypot(l, zb - za)
                P.b(g, 0, sl, -.06, .06, -.42, .1, "panel_white", .01)
                P.m.tube([[*p, za + .95], [*q, zb + .95]], .03, "steel", 8)
                P.m.tube([[*p, za + .55], [*q, zb + .55]], .016, "steel", 6)
                for w in np.linspace(0, 1, max(int(l / 1.6), 1) + 1):
                    c = p + t * w
                    P.b(Frame((*c, za + (zb - za) * w)), -.025, .025, -.025, .025, -.1, .95, "steel", 0)
    for c in columns(site):
        P = G.at(*c)
        P.m.cyl(Frame((*c, 0), (1, 0, 0), (0, 1, 0)), .42, 0, DECK - 1.6, "concrete", 24)
        P.m.lathe(Frame((*c, 0), (1, 0, 0), (0, 1, 0)), [(.42, DECK - 1.7), (1.1, DECK - .96), (.0001, DECK - .95)], "concrete", 24, 20)
        P.m.cyl(Frame((*c, DECK - 1.0), (1, 0, 0), (0, 1, 0)), .16, .0, .04, "lit_shop", 12)
    return G.done()


# ------------------------------------------------------------------ railway
def tracks(site):
    """Centre lines of the tracks as functions of y, west to east."""
    return [np.array(r["p"]) for r in site["rail"]]


def piers(site):
    """Rows of columns under the railway: (y, x of the row's ends, x of the columns)."""
    N = net(site)
    o = []
    for y in np.arange(BOX[1] + 6, BOX[3], 12.0):
        s = N["rail"].intersection(shapely.LineString([(200, y), (500, y)]))
        for q in lines(s, 3):
            x0, x1 = q.bounds[0], q.bounds[2]
            if N["station"].intersects(shapely.LineString([(x0, y), (x1, y)])):
                continue
            k = max(int(round((x1 - x0 - 2) / 7.5)), 1)
            free = [x for x in np.linspace(x0 + 1.3, x1 - 1.3, k + 1) if N["roads"].distance(shapely.Point(x, y)) > .9 or abs(y) < MED - .7 and any(m.contains(shapely.Point(x, y)) for m in N["med"])]
            if free:
                o.append((y, x0, x1, free))
    return o


def viaduct(site):
    """Keiyo Line: four tracks on concrete, 5.5 m clear over the main road."""
    N = net(site)
    G = Tiles("viaduct")
    V = N["rail"]
    G.flat(V, RAIL, "ballast")
    G.flat(V, RAIL - 1.9, "concrete_dark", up=False)
    for p in parts(V, 20):
        p = shapely.geometry.polygon.orient(p.simplify(.05))
        for ring in [p.exterior] + list(p.interiors):
            r = np.array(ring.coords)
            for a, b in zip(r[:-1], r[1:]):
                L = float(np.hypot(*(b - a)))
                if L < .05 or min(abs(a[1] - BOX[1]) + abs(b[1] - BOX[1]), abs(a[1] - BOX[3]) + abs(b[1] - BOX[3])) < .2:
                    continue
                k = max(int(round(L / 6)), 1)
                for i in range(k):
                    u, v = a + (b - a) * i / k, a + (b - a) * (i + 1) / k
                    P = G.at(*((u + v) / 2))
                    f = Frame((*u, RAIL), (*(v - u), 0))
                    l = L / k
                    P.b(f, 0, l, -.35, 0, -1.9, -.55, "concrete", .02)
                    P.b(f, 0, l, -.5, .55, -.55, -.2, "concrete", .02)
                    P.b(f, .01, l - .01, .3, .5, -.2, 1.15, "concrete", .015)
                    P.b(f, .0, l, .26, .54, 1.15, 1.25, "concrete", .015)
                    P.b(f, 0, .05, .28, .52, -.2, 1.15, "concrete_dark", 0)
    for t in tracks(site):                                               # slab, sleepers' plinths and rails
        L = shapely.LineString(t).intersection(N["big"])
        for q in lines(L):
            c = np.array(q.segmentize(18).coords)
            for a, b in zip(c[:-1], c[1:]):
                l = float(np.hypot(*(b - a)))
                f = Frame((*a, RAIL), (*(b - a), 0))
                P = G.at(*((a + b) / 2))
                P.b(f, 0, l, -1.25, 1.25, 0, .18, "concrete", 0)
                for o in (-.57, .57):
                    P.b(f, 0, l, o - .06, o + .06, .18, .22, "iron", 0)
                    P.b(f, 0, l, o - .033, o + .033, .22, .36, "steel", .006)
                P.m.tube([[*a, RAIL + 5.4], [*b, RAIL + 5.4]], .012, "black", 4, caps=False)
                P.m.tube([[*a, RAIL + 6.4], [*b, RAIL + 6.4]], .014, "black", 4, caps=False)
    for y, x0, x1, xs in piers(site):
        for x in xs:
            G.at(x, y).b(X, x - .6, x + .6, y - .6, y + .6, 0, RAIL - 2.6, "concrete", .05)
        G.at(x0, y).b(X, x0 + .4, x1 - .4, y - .75, y + .75, RAIL - 2.7, RAIL - 1.88, "concrete", .03)
    for y in np.arange(-500, 510, 42.0):                                 # catenary portals
        s = V.intersection(shapely.LineString([(200, y), (500, y)]))
        for q in lines(s, 3):
            x0, x1 = q.bounds[0] + .2, q.bounds[2] - .2
            P = G.at(x0, y)
            for x in (x0, x1):
                P.m.cyl(Frame((x, y, RAIL), (1, 0, 0), (0, 1, 0)), .16, 0, 7.4, "galv", 12)
            for zz in (6.7, 7.3):
                P.m.tube([[x0, y, RAIL + zz], [x1, y, RAIL + zz]], .05, "galv", 8)
            n = max(int((x1 - x0) / 1.4), 1)
            w = np.linspace(x0, x1, n + 1)
            for i in range(n):
                P.m.tube([[w[i], y, RAIL + (6.7 if i % 2 else 7.3)], [w[i + 1], y, RAIL + (7.3 if i % 2 else 6.7)]], .022, "galv", 5, caps=False)
    yield from G.done()
    yield from trains(site)


def highways(site):
    """Tokyo Bay Road and the Higashi-Kanto Expressway on their columns at the far end of the street."""
    N = net(site)
    G = Tiles("highway")
    low = {tuple(np.round(q, 1)) for r in site["roads"] if r["lv"] <= 0 and r["cls"] == "trunk" for q in (r["p"][0], r["p"][-1])}
    for r in site["roads"]:
        if r["lv"] < 1 or r["cls"] not in ("motorway", "trunk"):
            continue
        L = shapely.LineString(r["p"])
        w, h = (5.6, 12.5) if r["cls"] == "motorway" else (3.4 if r["sub"] == "link" else 5.2, 6.8)
        up = [tuple(np.round(q, 1)) in low for q in (r["p"][0], r["p"][-1])]
        q = np.linspace(0, L.length, max(int(L.length / 12), 1) + 1)
        c = np.array([L.interpolate(v).coords[0] for v in q])
        z = np.full(len(q), h)
        if up[0]:
            z = np.minimum(z, .02 + q / 14)
        if up[1]:
            z = np.minimum(z, .02 + (L.length - q) / 14)
        t = np.gradient(c, axis=0)
        n = np.c_[-t[:, 1], t[:, 0]] / np.hypot(*t.T)[:, None]
        at = lambda i, o, dz: np.array([*(c[i] + n[i] * o), z[i] + dz])       # noqa: E731
        for i in range(len(q) - 1):
            P = G.at(*((c[i] + c[i + 1]) / 2))
            P.m.quads([[at(i, -w, 0), at(i + 1, -w, 0), at(i + 1, w, 0), at(i, w, 0)]], "asphalt")
            P.m.quads([[at(i, w, -1.5), at(i + 1, w, -1.5), at(i + 1, -w, -1.5), at(i, -w, -1.5)]], "concrete_dark")
            for s in (1, -1):
                tall = 3.0 if r["cls"] == "motorway" else 1.0
                e = [[at(i, s * w, -1.5), at(i + 1, s * w, -1.5), at(i + 1, s * w, 1.0), at(i, s * w, 1.0)], [at(i, s * (w - .2), 0), at(i, s * (w - .2), 1.0), at(i + 1, s * (w - .2), 1.0), at(i + 1, s * (w - .2), 0)],
                     [at(i, s * w, 1.0), at(i + 1, s * w, 1.0), at(i + 1, s * (w - .2), 1.0), at(i, s * (w - .2), 1.0)]]
                P.m.quads(np.array(e)[:, ::-s], "concrete")
                if tall > 1:
                    e = [[at(i, s * (w - .05), 1.0), at(i + 1, s * (w - .05), 1.0), at(i + 1, s * (w - .05), tall), at(i, s * (w - .05), tall)]]
                    P.m.quads(np.array(e)[:, ::-s], "panel_silver"), P.m.quads(np.array(e)[:, ::s], "panel_grey")
                P.m.quads([[at(i, s * (w - .9) - .08, .01), at(i + 1, s * (w - .9) - .08, .01), at(i + 1, s * (w - .9) + .08, .01), at(i, s * (w - .9) + .08, .01)]], "paint_white")
            if i % 3 == 1 and z[i] > 4 and N["roads"].distance(shapely.Point(c[i])) > 1.0 and N["houses"].distance(shapely.Point(c[i])) > 1.5:
                f = Frame((*c[i], 0), (*n[i], 0))
                P.b(f, -1.1, 1.1, -.9, .9, 0, z[i] - 2.6, "concrete", .05)
                P.b(f, -w + .6, w - .6, -1.0, 1.0, z[i] - 2.7, z[i] - 1.45, "concrete", .05)
    return G.done()


def horizon(site):
    """The plain beyond the modelled part, the bay to the south-west, and the outline of the suburbs."""
    P = Part("horizon")
    rng = rng_of("horizon")
    x0, y0, x1, y1 = BOX
    far, sea = 6000.0, -900.0
    for a, b, c, d, m in ((sea, x0, -far, far, "grass"), (x0, x1, y1, far, "asphalt_new"), (x0, x1, -far, y0, "asphalt_new"), (x1, far, -far, far, "asphalt_new"), (sea - 70, sea, -far, far, "sand"), (-9000, sea - 70, -far, far, "water")):
        xs, ys = np.linspace(a, b, max(int((b - a) / 800), 1) + 1), np.linspace(c, d, max(int((d - c) / 800), 1) + 1)
        z = -.35 if m == "water" else -.03
        P.m.quads(np.array([[[u, v, z], [p, v, z], [p, q, z], [u, q, z]] for u, p in zip(xs[:-1], xs[1:]) for v, q in zip(ys[:-1], ys[1:])]), m)
    used = shapely.unary_union([shapely.Polygon(b["ring"]).buffer(30) for b in site["buildings"]] + [shapely.LineString(r["p"]).buffer(16) for r in site["roads"] if len(r["p"]) > 1])
    shapely.prepare(used)
    mats = ("stucco", "tile_white", "panel_cream", "concrete", "tile_grey", "tile_brown", "stucco", "panel_sand")
    U, V = np.meshgrid(np.arange(-780, 3600, 76.0), np.arange(-3000, 3000, 50.0), indexing="ij")
    U, V = U.ravel(), V.ravel()
    cell = shapely.box(U, V, U + 70, V + 44)
    out = ~shapely.intersects(shapely.box(x0, y0, x1, y1), cell)
    free = out & ~shapely.intersects(used, cell)
    o, yard = {}, [(u, v, rng.random() < .55) for u, v in zip(U[out & ~free], V[out & ~free])]
    for u, v in zip(U[free], V[free]):                                   # city blocks: a park, one or two slabs of flats, or two rows of houses
        r = rng.random()
        yard.append((u, v, r < .13))
        if r < .13:
            continue
        if r < .24:
            for k in range(rng.integers(1, 3)):
                a, c, h = rng.uniform(34, 60), rng.uniform(9, 12), 3.0 * rng.integers(7, 15) + 2
                y = v + 5 + k * 22
                m = mats[rng.integers(len(mats))]
                o.setdefault(m, []).append([[u + 4, y, -.1], [u + 4 + a, y + c, h]])
                for z in np.arange(1.4, h - 1.6, 3.0):                   # window strips
                    for q in (y - .05, y + c):
                        x = u + 5
                        while x < u + 3 + a:
                            e = min(x + rng.uniform(5, 14), u + 3 + a)
                            o.setdefault("win_warm" if rng.random() < .3 else "alu_dark", []).append([[x, q, z], [e, q + .05, z + 1.3]])
                            x = e
            continue
        for y in (v + 3, v + 24):
            x = u + 2
            while x < u + 60:
                a, c = rng.uniform(7, 14), rng.uniform(8, 15)
                h = rng.choice([5.6, 6.4, 8.6, 9.4, 14.0], p=[.3, .3, .2, .15, .05])
                o.setdefault(mats[rng.integers(len(mats))], []).append([[x, y, -.1], [x + a, y + c, h]])
                if rng.random() < .35:
                    o.setdefault("win_warm", []).append([[x + 1.5, y - .05, 1.2], [x + 4.2, y, 2.3]])
                x += a + rng.uniform(1.5, 6)
    for m, q in o.items():
        q = np.array(q)
        P.bb(X, q[:, 0], q[:, 1], m, 0)
    for park in (True, False):
        q = np.array([[[u, v, -.01], [u + 70, v, -.01], [u + 70, v + 44, -.01], [u, v + 44, -.01]] for u, v, g in yard if g == park])
        P.m.quads(q, "grass" if park else "pave_yard")
    return [P.done()]


def trains(site):
    """Two Keiyo Line sets: silver cars with a wine-red band. One waits at the platform, one is crossing the main road."""
    T = tracks(site)

    def path(x, y0, y1):
        """Joined track pieces near x at y0, walked from y0 to y1."""
        o = []
        for y in np.arange(y0, y1, 5.0 if y1 > y0 else -5.0):
            c = [a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) for t in T for a, b in zip(t[:-1], t[1:]) if (a[1] - y) * (b[1] - y) <= 0 and a[1] != b[1]]
            if not c:
                break
            x = min(c, key=lambda q: abs(q - x))
            o.append((x, y))
        return shapely.LineString(o)
    for i, (x, y0, y1) in enumerate(((343, -30, -250), (355, 150, -60))):
        L = path(x, y0, y1)
        P = Part(f"train_{i}")
        n = int(L.length // 20)
        for k in range(n):
            a, b = (np.array(L.interpolate(q).coords[0]) for q in (k * 20 + .25, k * 20 + 19.75))
            car(P, Frame((*a, RAIL + .36), (*(b - a), 0)), float(np.hypot(*(b - a))), k == 0, k == n - 1)
        yield P.done()


def car(P, f, L, front, rear):
    w = 1.475
    P.b(f, .1, L - .1, -1.2, 1.2, .25, .95, "car_trim", .05)
    body = [(-w, 1.0), (w, 1.0), (w, 3.2), (w - .12, 3.5), (w - .5, 3.68), (-(w - .5), 3.68), (-(w - .12), 3.5), (-w, 3.2)]
    rings = [f.p(np.array([[x, d, z] for d, z in body])) for x in np.linspace(0, L, 2)]
    loft(P.m, rings, "train_silver")
    P.b(f, 3, L - 3, -.8, .8, 3.68, 3.95, "galv", .06)
    for x in (2.6, L - 2.6):
        for q in (-1.05, 1.05):
            for d in (-.57, .57):
                P.m.cyl(Frame(f.p([x + q, d - .06, .43]), f.t, -f.up, f.n), .43, 0, .12, "iron", 20)
    doors = np.linspace(L * .125, L * .875, 4)
    for s in (1, -1):
        g = f if s > 0 else Frame(f.p([L, 0, 0]), -f.t, -f.n, f.up)
        P.b(g, .1, L - .1, w - .005, w + .008, 1.15, 1.42, "train_red", 0)
        P.b(g, .1, L - .1, w - .005, w + .008, 3.0, 3.12, "train_red", 0)
        P.b(g, .4, L - .4, w - .01, w + .004, 1.75, 2.75, "black", 0)
        for x in doors:
            P.b(g, x - .68, x + .68, w - .01, w + .014, 1.02, 2.95, "train_silver", .004)
            P.b(g, x - .006, x + .006, w, w + .016, 1.02, 2.95, "black", 0)
            for o in (-.36, .36):
                P.b(g, x + o - .23, x + o + .23, w, w + .018, 1.75, 2.7, "win_train", 0)
        for a, b in zip(np.r_[0, doors], np.r_[doors, L]):
            u, v = a + (.95 if a else .7), b - (.95 if b < L else .7)
            if v - u > .4:
                P.b(g, u, v, w - .01, w + .009, 1.82, 2.68, "win_train", 0)
    for on, x, d in ((front, 0, -1), (rear, L, 1)):
        if on:
            g = Frame(f.p([x, 0, 0]), f.n * -d, f.t * d, f.up)
            P.b(g, -1.38, 1.38, -.1, .06, 1.05, 3.3, "black", .06)
            P.b(g, -1.4, 1.4, .0, .07, 1.05, 1.35, "train_red", .02)
            P.b(g, -.55, .55, .05, .075, 2.98, 3.2, "sign_warm", .004)
            for q in (-1.0, 1.0):
                P.b(g, q - .16, q + .16, .05, .08, 1.5, 1.62, "head_lamp" if d < 0 else "tail_lamp", .01)


# -------------------------------------------------------------------- props
def recolour(P, **to):
    P.m.mats = [to.get(k, k) for k in P.m.mats]
    return P


def named(P, name):
    P.name = P.m.name = name
    P.g.name = name + "_glass"
    return P


def sprays(n, c, nrm, size, rng, mat, P):
    """Leaves as small bent quads at c, facing nrm."""
    nrm = nrm / np.linalg.norm(nrm, axis=1)[:, None]
    t = np.cross(nrm, rng.normal(0, 1, (n, 3)))
    t /= np.linalg.norm(t, axis=1)[:, None]
    b = np.cross(nrm, t)
    s = rng.uniform(*size, n)[:, None]
    q = np.stack([c - s * t * .55, c - s * b * .8, c + s * t * .55, c + s * b * .8], 1)
    P.m.quads(q, mat, n=np.repeat(nrm[:, None], 4, 1))


def hedge(name="hedge", L=4.0, W=1.0, H=.72, n=5200):
    P = Part(name)
    rng = rng_of(name)
    P.b(X, -L / 2 + .03, L / 2 - .03, -W / 2 + .06, W / 2 - .06, 0, H - .07, "hedge_core", .03)
    a = np.array([L * W, L * H, L * H, W * H, W * H])
    f = rng.choice(5, n, p=a / a.sum())
    u, v = rng.random(n), rng.random(n)
    c = np.zeros((n, 3))
    nn = np.zeros((n, 3))
    for k, (axis, d) in enumerate(((2, 1), (1, 1), (1, -1), (0, 1), (0, -1))):
        i = f == k
        p = np.stack([(u - .5) * L, (v - .5) * W, u * H if axis == 0 else v * H], 1)[i]
        if axis == 0:
            p[:, 1] = (v[i] - .5) * W
            p[:, 0] = d * L / 2
        elif axis == 1:
            p[:, 1] = d * W / 2
        else:
            p[:, 2] = H
        c[i] = p
        nn[i, axis] = d
    c += rng.normal(0, .022, (n, 3))
    c[:, 2] = np.maximum(c[:, 2], .02)
    sprays(n, c, nn * .8 + rng.normal(0, .5, (n, 3)) + [0, 0, .25], (.024, .042), rng, "leaf_dark", P)
    return P.done()


def palm(name, seed, H=8.4):
    """Washington palm: tall slim trunk with a skirt of dry fronds and fan leaves."""
    P = Part(name)
    rng = rng_of("palm", seed)
    z = np.linspace(0, H, 24)
    lean = rng.normal(0, .012, 2)
    p = np.c_[lean[0] * z + .1 * np.sin(z / H * 2 + seed), lean[1] * z, z]
    P.m.tube(p, np.interp(z, [0, .5, 1.5, H], [.3, .23, .185, .15]), "bark", 14)
    for q in np.arange(.4, H - .5, .16):
        c = np.array([np.interp(q, z, p[:, i]) for i in range(3)])
        P.m.lathe(Frame(c, (1, 0, 0), (0, 1, 0)), [(np.interp(q, [0, 1.5, H], [.27, .19, .155]), 0), (np.interp(q, [0, 1.5, H], [.29, .205, .17]), .05), (np.interp(q, [0, 1.5, H], [.26, .18, .15]), .09)], "bark", 12)
    top = p[-1]
    n = 46
    for i in range(n):
        dry = i > 30
        az = i * 2.39996 + rng.normal(0, .15)
        el = rng.uniform(-1.35, -1.1) if dry else np.interp(i, [0, 30], [1.35, -.55]) + rng.normal(0, .08)
        d = np.array([math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el)])
        l = rng.uniform(.75, 1.05) * (1.0 if not dry else .8)
        droop = np.array([0, 0, -.16 if not dry else -.05])
        a, b = top - [0, 0, .25 if not dry else .55], top + d * l + droop
        P.m.tube([a, (a + b) / 2 + [0, 0, .06], b], [.022, .017, .012], "palm" if not dry else "palm_dry", 5, caps=False)
        side = np.cross(d, [0, 0, 1.0])
        side /= np.linalg.norm(side)
        up = np.cross(side, d)
        q, nr = [], []
        for k in np.linspace(-1.25, 1.25, 19):                           # blades of the fan
            e = d * math.cos(k) + side * math.sin(k)
            r = rng.uniform(.62, .8) * (1 - .18 * abs(k))
            w = np.cross(e, up) * .03
            m = b + e * r * .55 + up * .03
            t = b + e * r + np.array([0, 0, -.18 * r - (.1 if dry else 0)])
            q += [[b - w * .2, m - w, m + w, b + w * .2], [m - w, t, t, m + w]]
            nr += [[up + side * k * .2] * 4] * 2
        P.m.quads(np.array(q), "palm" if not dry else "palm_dry", n=np.array(nr))
    return P.done()


def mast():
    """Street light in the median: white square column with two arms."""
    P = Part("mast")
    P.b(X, -.2, .2, -.2, .2, 0, .06, "galv", .01)
    P.b(X, -.1, .1, -.1, .1, .06, 9.6, "panel_white", .02)
    P.b(X, -.11, .11, .1, .115, .6, 1.2, "alu", .006)
    P.b(X, -.05, .05, -3.0, 3.0, 9.42, 9.54, "panel_white", .02)
    for s in (1, -1):
        P.b(X, -.17, .17, s * 2.1, s * 3.05, 9.32, 9.44, "panel_white", .03)
        P.b(X, -.13, .13, s * 2.18, s * 2.95, 9.305, 9.325, "lamp_white", .004)
    return P.done()


def lamp():
    """Footway light with two globes."""
    P = Part("lamp")
    P.m.lathe(X, [(.14, 0), (.14, .04), (.08, .08), (.07, .7), (.05, .8), (.045, 4.1), (.0001, 4.12)], "panel_white", 18)
    P.m.tube([[0, -.55, 4.0], [0, -.3, 4.16], [0, .3, 4.16], [0, .55, 4.0]], .025, "panel_white", 8)
    for s in (1, -1):
        g = X.at(0, s * .55, 3.98)
        P.m.lathe(g, [(.0001, -.02), (.09, -.01), (.1, .05)], "panel_white", 16)
        P.m.lathe(g, [(.1, .05), (.19, .14), (.225, .27), (.19, .4), (.1, .48), (.0001, .5)], "lamp_warm", 20)
    return P.done()


def fence():
    """White pipe guard rail, 3 m."""
    P = Part("fence")
    for x in (-1.45, 1.45):
        P.m.cyl(X.at(x, 0), .035, 0, .82, "panel_white", 12)
    for z in (.42, .8):
        P.m.tube([[-1.5, 0, z], [1.5, 0, z]], .03, "panel_white", 10)
    for x in np.linspace(-1.2, 1.2, 7):
        P.m.cyl(X.at(x, 0), .011, .42, .8, "panel_white", 6)
    return P.done()


def shelter():
    """Bus shelter: curved translucent roof on white arms; people wait at -y, the bus stops at +y."""
    P = Part("shelter")
    for x in (-3, 0, 3):
        P.b(X, x - .06, x + .06, -1.05, -.93, 0, 2.5, "panel_white", .015)
        P.m.tube([[x, -.99, 2.45], [x, -.5, 2.72], [x, .3, 2.84], [x, 1.1, 2.78]], [.06, .055, .045, .03], "panel_white", 10)
    a = np.linspace(-1.35, 1.25, 9)
    z = 2.88 - .11 * (a + .1) ** 2
    for i in range(8):
        P.g.quads([[[-3.8, a[i], z[i]], [3.8, a[i], z[i]], [3.8, a[i + 1], z[i + 1]], [-3.8, a[i + 1], z[i + 1]]]], "glass_frost")
    for i in (0, 8):
        P.b(X, -3.85, 3.85, a[i] - .04, a[i] + .04, z[i] - .05, z[i] + .02, "panel_white", .008)
    P.b(X, -2.6, 2.6, -.85, -.45, .42, .47, "wood", .01)
    for x in (-2.2, 0, 2.2):
        P.b(X, x - .03, x + .03, -.8, -.5, 0, .42, "alu", .004)
    P.g.quads([[[-2.9, -.99, .3], [2.9, -.99, .3], [2.9, -.99, 2.2], [-2.9, -.99, 2.2]]], "glass_shop")
    P.b(X, -3.5, 3.5, -.06, .0, 2.74, 2.78, "lit_white", .004)
    P.b(X, 3.12, 3.24, -.8, .5, .25, 2.2, "alu", .02)                    # poster box
    for x, n in ((3.11, -1), (3.25, 1)):
        g = Frame((x, -.15, 1.25), (0, n, 0))
        P.b(g, -.55, .55, 0, .004, -.85, .82, "scr_ad", .001)
    return P.done()


def bus_post(name="バス"):
    P = Part("bus_post")
    P.m.cyl(X, .16, 0, .1, "concrete", 20)
    P.m.cyl(X, .03, .1, 2.6, "galv", 12)
    f = Frame((0, 0, 0), (1, 0, 0))
    P.m.lathe(Frame((0, -.03, 2.45), f.t, -f.up, f.n), [(.27, 0), (.27, .05), (.0001, .05)], "panel_white", 40)
    P.m.lathe(Frame((0, .03, 2.45), f.t, f.up, -f.n), [(.27, 0), (.27, .05), (.0001, .05)], "panel_white", 40)
    letters(P, f, 0, 2.45, "バス", .2, "car_blue", d=.082, font=HEAVY, depth=.002)
    letters(P, Frame((0, 0, 0), (-1, 0, 0)), 0, 2.45, "バス", .2, "car_blue", d=.082, font=HEAVY, depth=.002)
    P.b(f, -.22, .22, -.02, .02, 1.05, 1.75, "panel_white", .006)
    P.b(f, -.19, .19, .02, .024, 1.1, 1.7, "sign_plain", .001)
    return P.done()


def treebed():
    """Planted square at the foot of a street tree."""
    P = Part("treebed")
    for a, b, c, d in ((-1.0, 1.0, -.72, -.6), (-1.0, 1.0, .6, .72), (-1.0, -.88, -.6, .6), (.88, 1.0, -.6, .6)):
        P.b(X, a, b, c, d, -.05, .06, "granite_light", .01)
    P.m.poly(np.array([[-.88, -.6], [.88, -.6], [.88, .6], [-.88, .6]]), .02, "soil")
    rng = rng_of("treebed")
    n = 700
    c = np.c_[rng.uniform(-.84, .84, n), rng.uniform(-.56, .56, n), rng.uniform(.03, .22, n)]
    sprays(n, c, rng.normal(0, .4, (n, 3)) + [0, 0, .8], (.03, .055), rng, "leaf_dark", P)
    return P.done()


def bench():
    P = Part("bench")
    for x in (-.7, .7):
        P.b(X, x - .05, x + .05, -.2, .2, 0, .4, "granite_dark", .01)
    for y in (-.16, -.05, .06, .17):
        P.b(X, -.95, .95, y - .045, y + .045, .4, .44, "wood", .01)
    return P.done()


def signal_mast(name, jp, en, arm=4.6):
    return named(gz.signal_pole(arm, (jp, en)), name)


def guide(name, rows, w=5.2, h=2.6):
    """Blue direction sign on a column with an arm; read when driving towards -y."""
    P = Part(name)
    P.m.lathe(X, [(.24, 0), (.24, .04), (.15, .08), (.12, 7.4), (.0001, 7.42)], "galv", 20)
    f = Frame((0, 0, 0), (1, 0, 0))
    for z in (5.6, 6.9):
        P.m.tube([[0, 0, z], [w + .9, 0, z]], .06, "galv", 10)
    x0 = .8
    P.b(f, x0, x0 + w, .08, .12, 5.0, 5.0 + h, "panel_white", .01)
    P.b(f, x0 + .05, x0 + w - .05, .12, .126, 5.05, 5.0 + h - .05, "guide_blue", .003)
    c = x0 + w * .5
    P.b(f, c - .05, c + .05, .126, .13, 5.25, 5.0 + h - .75, "sign_white_soft", .001)      # a plain crossing diagram
    P.b(f, c - 1.0, c + 1.0, .126, .13, 5.62, 5.72, "sign_white_soft", .001)
    q = np.array([[c - .17, 5.0 + h - .8], [c + .17, 5.0 + h - .8], [c, 5.0 + h - .5]])
    P.m.add(f.p(np.c_[q[:, 0], np.full(3, .131), q[:, 1]]), np.tile(f.n, (3, 1)), [[0, 1, 2]], "sign_white_soft")
    for (jp, en), (x, z) in zip(rows, ((c, 5.0 + h - .3), (x0 + .95, 6.12), (x0 + w - .95, 6.12))):
        s = min(.3, 1.72 / max(len(jp), 1))
        letters(P, f, x, z, jp, s, "sign_white_soft", d=.128, font=SANS, depth=.003)
        letters(P, f, x, z - .24, en, .11, "sign_white_soft", d=.128, font=LATIN_SANS, depth=.002)
    return P.done()


def speed_sign():
    P = named(gz.post_sign("stop"), "sign_nostop")
    return P


def ball():
    """The flower baseball on the station square: Chiba Marines' home is a bus ride away."""
    P = Part("flower_ball")
    rng = rng_of("ball")
    P.m.lathe(X, [(1.0, 0), (1.0, .3), (.8, .36), (.0001, .36)], "granite_light", 32)
    n = 9000
    v = rng.normal(0, 1, (n, 3))
    v /= np.linalg.norm(v, axis=1)[:, None]
    v = v[v[:, 2] > -.86]
    c = v * 1.35 + [0, 0, 1.6]
    P.m.lathe(X.at(0, 0, 1.6), [(1.3 * math.cos(a), 1.3 * math.sin(a)) for a in np.linspace(-1.45, 1.55, 20)], "hedge_core", 32)
    t = np.abs(np.abs(v[:, 1]) - .42 - .2 * np.cos(2 * np.arctan2(v[:, 2], v[:, 0]))) < .05
    for k, m in ((t, "cloth_b"), (~t, "cloth_d")):
        sprays(int(k.sum()), c[k], v[k] + rng.normal(0, .3, (int(k.sum()), 3)), (.03, .05), rng, m, P)
    return P.done()


def props():
    for i, (H, R, b) in enumerate(((5.4, 2.0, 1.7), (4.8, 1.75, 1.5), (6.0, 2.2, 1.9))):
        yield recolour(gz.tree(f"evergreen_{i}", 21 + i, H, R, b, 9000), leaf="leaf_dark")
    for i, (H, R, b) in enumerate(((9.2, 2.7, 2.8), (8.2, 2.4, 2.6))):
        yield recolour(gz.tree(f"zelkova_{i}", 31 + i, H, R, b, 12000), leaf="leaf" if i else "leaf_gold")
    yield palm("palm_0", 1)
    yield palm("palm_1", 2, 7.2)
    for f in (hedge, mast, lamp, fence, shelter, bus_post, bench, treebed, ball, speed_sign, gz.bollard, gz.cabinet, gz.planter, gz.ped_post):
        yield f()
    yield gz.signal()
    yield gz.signal(True)
    yield gz.signal_pole()
    for n, jp, en in (("mast_messe", "幕張メッセ", "Makuhari Messe"), ("mast_station", "海浜幕張駅北口", "Kaihin-Makuhari Sta."), ("mast_techno", "テクノガーデン", "Techno Garden"), ("mast_park", "幕張海浜公園", "Kaihin Park")):
        yield signal_mast(n, jp, en)
    yield guide("guide_out", (("国道14号", "Route 14"), ("幕張メッセ", "Makuhari Messe"), ("海浜幕張駅", "Kaihin-Makuhari Sta.")))
    yield guide("guide_in", (("稲毛海岸", "Inage Kaigan"), ("海浜幕張駅", "Kaihin-Makuhari Sta."), ("幕張メッセ", "Makuhari Messe")))


# ------------------------------------------------------------------- layout
def furniture(site):
    """(prop, x, y, yaw, scale[, z]) for everything that repeats."""
    N = net(site)
    rng = rng_of("mihama place")
    o = []
    gaps = [c["gap"] for c in CROSS]
    solid = shapely.union_all([N["houses"].buffer(1.2), N["decks"].buffer(.5), N["rail"].buffer(1.0), *(shapely.LineString(s).buffer(2.4) for s in flights(site))])
    shapely.prepare(solid)
    stops = shapely.union_all([shapely.box(x - 8, s * HALF - 2, x + 8, s * HALF + 7) for x, s in STOPS])
    drives = N["lots"].buffer(2.2)
    zeb = shapely.union_all([shapely.box(a - 3.5, y - 4, b + 3.5, y + 4) for a, b, y in SIDE_ZEBRA] + [shapely.box(x - 4.5, -HALF - 5, x + 4.5, HALF + 5) for c in CROSS for x in c["zebra"]])
    keep = shapely.union_all([stops, drives, zeb])
    shapely.prepare(keep)

    def ok(x, y, r=.6):
        p = shapely.Point(x, y)
        return not solid.dwithin(p, r) and not keep.dwithin(p, r) and N["blocks"].contains(p)
    # median: hedges on both sides, evergreens between them, light columns
    for m in N["med"]:
        x0, y0, x1, y1 = m.bounds
        for x in np.arange(x0 + 2.6, x1 - 2.2, 4.0):
            for y in (-2.5, 0.0, 2.5):
                if m.buffer(-.35).contains(shapely.box(x - 1.95, y - .5, x + 1.95, y + .5)):
                    o.append(("hedge", x, y, 0 if rng.random() < .5 else 180, 1))
        for k, x in enumerate(np.arange(x0 + 7, x1 - 4, 7.6)):
            x += rng.normal(0, .5)
            c = shapely.Point(x, 0).buffer(1.2)
            y = 0 if m.contains(c) else (-1.9 if m.contains(shapely.Point(x, -1.9).buffer(.6)) else 1.9)
            if m.contains(shapely.Point(x, y).buffer(.6)) and not N["decks"].dwithin(shapely.Point(x, y), 2.4) and not N["rail"].dwithin(shapely.Point(x, y), 2.6):
                o.append((f"evergreen_{rng.integers(3)}", x, y, float(rng.uniform(0, 360)), float(rng.uniform(.88, 1.1))))
    for x in LAMPS:
        o.append(("mast", x, LAMP_Y(N, x), 0, 1))
    # footways: hedge strip along the kerb, palms before the World Business Garden, evergreens opposite, zelkovas beyond the railway
    for s in (1, -1):
        k = 0
        for x in np.arange(-332, 918, 4.0):
            near = any(a - 7 < x < b + 7 for a, b in gaps) or (s < 0 and min(abs(x - 174), abs(x - 608)) < 9) or (s > 0 and 378 < x < 408)
            if near or not N["blocks"].contains(shapely.Point(x, s * (HALF + 2))):
                continue
            if not ok(x, s * (HALF + 1), .2):
                continue
            o.append(("hedge", x, s * (HALF + .98), 0 if rng.random() < .5 else 180, 1))
            k += 1
            if k % 2:
                continue
            if solid.dwithin(shapely.Point(x, s * (HALF + 1)), 2.2):
                continue
            t = f"palm_{rng.integers(2)}" if s > 0 and 20 < x < 300 else f"zelkova_{rng.integers(2)}" if x > 470 else f"evergreen_{rng.integers(3)}"
            o.append((t, x + 2, s * (HALF + 1.05), float(rng.uniform(0, 360)), float(rng.uniform(.9, 1.1))))
        for x in np.arange(-320, 915, 27.0):
            if ok(x, s * (HALF + 6.3)) and not any(a - 2 < x < b + 2 for a, b in gaps):
                o.append(("lamp", x, s * (HALF + 6.3), 0, 1))
        for x in np.arange(-333, 920, 3.0):                               # guard rail where there is no hedge, near the crossings
            near = any(0 < a - x < 9 or 0 < x - b < 9 for a, b in gaps[1:5])
            p = shapely.box(x - 1.5, s * (HALF + .3) - .1, x + 1.5, s * (HALF + .3) + .1)
            if near and N["blocks"].contains(p) and not keep.intersects(p) and not (s < 0 and min(abs(x - 174), abs(x - 608)) < 9):
                o.append(("fence", x, s * (HALF + .32), 0, 1))
    for x, s in STOPS:
        o.append(("shelter", x, s * (HALF + 2.6), 0 if s < 0 else 180, 1))
        o.append(("bus_post", x + s * 4.9, s * (HALF + .7), 90, 1))
        o.append(("bench", x - s * 7, s * (HALF + 5.4), 0, 1))
    knots = {}
    for r, g, m in N["list"]:
        for p in (r["p"][0], r["p"][-1]):
            knots.setdefault(tuple(np.round(p, 1)), []).append(1)
    knots = shapely.union_all([shapely.Point(p).buffer(17) for p, v in knots.items() if len(v) >= 3] + [shapely.box(WEST - 20, -34, EAST + 20, 34), *ROTARY])
    row = []
    for r, g, m in N["list"]:                                             # side streets: a row on every footway
        if m or r["cls"] not in ("tertiary", "unclassified") or r["name"] == "rotary":
            continue
        for s in (1, -1):
            for L in lines(shapely.LineString(r["p"]).offset_curve(s * (width(r) / 2 + 1.5)).difference(knots), 6):
                for q in np.arange(5, L.length - 2, 11.0):
                    x, y = L.interpolate(q).coords[0]
                    if -420 < x < 900 and abs(y) < 330 and ok(x, y, 2.0) and all(math.hypot(x - u, y - v) > 6 for u, v in row):
                        row.append((x, y))
                        o.append((f"zelkova_{rng.integers(2)}" if x > 380 or rng.random() < .3 else f"evergreen_{rng.integers(3)}", x, y, float(rng.uniform(0, 360)), float(rng.uniform(.85, 1.1))))
                        o.append(("treebed", x, y, float(math.degrees(math.atan2(*(np.array(L.interpolate(q + 1).coords[0]) - [x, y])[::-1]))), 1))
    # squares and parks
    taken = [(q[1], q[2]) for q in o if q[0].startswith(("evergreen", "palm", "zelkova"))]
    for g, step, kinds in [(p, 10.0, ("evergreen", "zelkova")) for p in parts(N["green"], 25)]:
        x0, y0, x1, y1 = g.bounds
        if x1 < -430 or x0 > 840 or y1 < -270 or y0 > 270:
            step = 21
        for a in np.arange(x0, x1, step):
            for b in np.arange(y0, y1, step):
                x, y = a + rng.uniform(0, step * .7), b + rng.uniform(0, step * .7)
                if g.contains(shapely.Point(x, y)) and not solid.dwithin(shapely.Point(x, y), 1.6) and not N["water"].dwithin(shapely.Point(x, y), 1.0) and all(math.hypot(x - u, y - v) > 4 for u, v in taken):
                    k = kinds[int(rng.random() < .4)]
                    taken.append((x, y))
                    o.append((f"{k}_{rng.integers(3 if k == 'evergreen' else 2)}", x, y, float(rng.uniform(0, 360)), float(rng.uniform(.9, 1.3) * (1.25 if step > 15 else 1))))
    for x0, x1, y0, y1, sx, sy, kinds in ((478, 625, -24, -20, 11, 9, ("zelkova",)), (482, 548, 32, 66, 9.5, 11, ("zelkova",)), (290, 325, -140, -100, 9, 9, ("zelkova",)), (62, 146, -30, -25, 9, 9, ("evergreen",)), (188, 262, -32, -26, 9, 9, ("evergreen",)),
                                          (-160, -100, 22, 28, 9, 9, ("evergreen",)), (-330, -262, -38, -28, 9, 9, ("evergreen",)), (-60, -25, -40, -24, 9, 9, ("evergreen",)), (622, 726, -27, -22, 9, 9, ("zelkova",)), (776, 900, -30, -24, 10, 9, ("evergreen",)), (776, 880, 22, 30, 10, 9, ("evergreen",))):
        for a in np.arange(x0, x1, sx):
            for b in np.arange(y0, y1, sy):
                p = shapely.Point(a, b)
                if N["blocks"].contains(p) and not solid.dwithin(p, 1.8) and not N["lots"].dwithin(p, 1.0) and all(math.hypot(a - u, b - v) > 4 for u, v in taken):
                    k = kinds[0]
                    taken.append((a, b))
                    o.append((f"{k}_{rng.integers(3 if k == 'evergreen' else 2)}", a, b, float(rng.uniform(0, 360)), float(rng.uniform(.9, 1.15))))
                    if rng.random() < .3 and N["blocks"].contains(shapely.Point(a + sx / 2, b)) and not solid.dwithin(shapely.Point(a + sx / 2, b), 1):
                        o.append(("bench", a + sx / 2, b, 0 if rng.random() < .5 else 90, 1))
    o.append(("flower_ball", 300, -112, 0, 1.25))
    for x in np.arange(-315, 800, 30.0):                                  # lights on the walkways
        for y in (-22, 24, 28, -26):
            if N["decks"].contains(shapely.Point(x, y).buffer(.9)):
                o.append(("lamp", x, y, 0, .8, DECK + .02))
                break
    for x, y, yaw, n in ((-92, HALF + .75, -90, "guide_out"), (238, HALF + .75, -90, "guide_out"), (560, -HALF - .75, 90, "guide_in"), (118, -HALF - .75, 90, "guide_in")):
        o.append((n, x, y, yaw, 1))
    for x, s in ((-300, 1), (62, 1), (500, 1), (700, -1), (286, -1), (-60, -1)):
        o.append(("sign_nostop", x, s * (HALF + .35), -90 * s, 1))
    for x, s in ((-19, 1), (26, -1), (332, 1), (414, -1), (480, 1), (720, -1), (779, 1)):
        o.append(("cabinet", x, s * (HALF + 5.8), 0, 1))
    return o


LAMPS = [-318, -282, -246, -210, -174, -138, -102, -30, 32, 104, 140, 176, 212, 248, 284, 392, 540, 576, 612, 640, 790, 826, 862, 898]


def LAMP_Y(N, x):
    return 0.0 if any(m.contains(shapely.Point(x, 0).buffer(.5)) for m in N["med"]) else next((y for y in (-1.8, 1.8) if any(m.contains(shapely.Point(x, y).buffer(.4)) for m in N["med"])), -1.8)


def signals():
    """Poles and heads. Phase letter A = 国際大通り, B = the road that crosses it; the digit is the crossing."""
    o = []

    def mast(x, y, yaw, face, phase, arm=4.6, pole="signal_pole"):
        o.append(dict(prop=pole, x=x, y=y, z=KERB, yaw=yaw))
        a = math.radians(yaw)
        o.append(dict(prop="signal_car", x=x + arm * math.cos(a), y=y + arm * math.sin(a), z=KERB + 5.72, yaw=face, phase=phase))
    y = HALF + .7
    for i, near, far, pole in ((1, -12.6, 12.6, "mast_messe"), (2, 314, 330, "signal_pole"), (3, 430, 468, "mast_station"), (4, 737, 761, "mast_techno")):
        mast(far, y, -90, -90, f"A{i}", pole=pole), mast(near, -y, 90, 90, f"A{i}", pole=pole)
    mast(-22.6, y, -90, -90, "A1"), mast(24.6, -y, 90, 90, "A1")
    mast(-384.5, -6.5, 0, 90, "A0", .4, pole="mast_park")
    # the crossing roads; a head with yaw 0 looks towards -y
    mast(-11.2, HALF + 8, 0, 0, "B1"), mast(11.2, -HALF - 8, 180, 180, "B1")
    mast(318, HALF + 7, 0, 0, "B2", 4.0)
    mast(433.0, HALF + 6, 0, 0, "B3"), mast(465.6, -HALF - 6, 180, 180, "B3")
    mast(738.8, HALF + 6, 0, 0, "B4"), mast(759.2, -HALF - 6, 180, 180, "B4")
    mast(-382, HALF + 8, 0, 0, "B0"), mast(-350.6, -HALF - 8, 180, 180, "B0")
    for i, xs in ((2, (309.6,)), (3, (421.6, 472.6)), (4, (727.2, 770.8))):              # over the main road: walk with B
        for x in xs:
            for s, face in ((1, 0), (-1, 180)):
                ped(o, x + 2.6 * s, s * (HALF + .5), face, f"B{i}")
    for a, b, yy in SIDE_ZEBRA[:10]:                                                     # along the main road: walk with A
        i = 2 if a < 400 else 3 if a < 700 else 4
        for x, face in ((a - .5, 90), (b + .5, -90)):
            if (a in (455.4, 456.5, 750) and face == 90) or (a in (434.2, 436, 740) and face == -90):
                continue
            ped(o, x, yy + 2.4 * (1 if yy > 0 else -1), face, f"A{i}")
    return o


def ped(o, x, y, face, phase):
    o.append(dict(prop="ped_post", x=x, y=y, z=KERB, yaw=face))
    a = math.radians(face)
    o.append(dict(prop="signal_ped", x=x + .13 * math.sin(a), y=y - .13 * math.cos(a), z=KERB + 2.75, yaw=face, phase=phase))


def lights(site):
    """Night light sources. Lumens, metres."""
    N = net(site)
    o = []
    warm, white, cool = [1, .82, .62], [1, .93, .84], [.95, .98, 1]
    for x in LAMPS:
        for s in (1, -1):
            o.append(dict(kind="spot", pos=[x, LAMP_Y(N, x) + s * 2.55, KERB + 9.3], dir=[0, s * .28, -1], color=[1, .95, .88], lumens=26000, angle=74, radius=.18, reach=34))
    for n, x, y, *_ in furniture(site):
        if n == "lamp" and -200 < x < 800:
            z = _[2] if len(_) > 2 else KERB
            o.append(dict(kind="point", pos=[x, y, z + 4.3], color=warm, lumens=7500, radius=.22, reach=20))
        elif n == "shelter":
            o.append(dict(kind="rect", pos=[x, y, KERB + 2.7], dir=[0, 0, -1], color=cool, lumens=3500, size=[6, .1], reach=9))
    for x, y, sx, sy, l, z, c in ((341, 0, .4, 16, 12000, 5.3, cool), (358, 0, .4, 16, 12000, 5.3, cool), (372, 0, .4, 16, 12000, 5.3, cool), (325, -100, 6, 20, 16000, 7.5, white), (404, -80, 3, 26, 14000, 5.4, white),
                                  (433, -52, 4, 20, 9000, 8.5, white), (433, -92, 4, 20, 9000, 8.5, white), (560, -26, 40, .6, 14000, 4.6, white), (505, -26, 30, .6, 12000, 4.6, white)):
        o.append(dict(kind="rect", pos=[x, y, z], dir=[0, 0, -1], color=c, lumens=l, size=[sx, sy], reach=24))
    for x, y, dx, dy, l in ((-58, -34, 0, -1, 40000), (-28, -58, -1, -.2, 40000), (120, 60, 0, .5, 60000), (214, 32, 0, .5, 60000), (36, -34, 0, -1, 16000)):                    # floodlit fronts
        o.append(dict(kind="spot", pos=[x, y, 1.2], dir=[dx * .3, dy * .3, 1], color=[1, .92, .8], lumens=l, angle=36, radius=.15, reach=95))
    return o


def _sight(name, eye, at, light="day", fov=72):
    return dict(name=name, eye=eye, at=at, light=light, fov=fov)


SIGHTS = [                                                                # pictures at the end of the tour (build.ps1 -Step tour)
    _sight("air_south", (-420, -330, 260), (200, 0, 20), fov=50), _sight("air_station", (250, -420, 220), (300, 40, 10), fov=50), _sight("air_north", (900, 300, 280), (250, 0, 20), fov=50),
    _sight("towers", (40, 9, 2.2), (130, 60, 45)), _sight("station", (255, 8, 2.2), (345, -6, 8)), _sight("rotary", (300, -40, 2.2), (372, -90, 8)), _sight("mall", (95, -125, 2.2), (200, -160, 8)),
    _sight("techno_garden", (500, -9, 4.6), (600, 120, 45)), _sight("messe", (-90, -9, 2.2), (-200, 40, 12)), _sight("side_street", (438, 40, 2.2), (440, 250, 20)), _sight("walkway", (150, 24, 7.8), (270, 28, 8)),
    _sight("air_dusk", (-420, -330, 200), (200, 0, 30), "dusk", 50), _sight("station_night", (255, 8, 2.2), (345, -6, 8), "night"), _sight("rotary_night", (300, -40, 2.2), (372, -90, 8), "night"),
    _sight("towers_night", (40, 9, 2.2), (130, 60, 45), "night")]
PIECES = ("ground", "deck", "viaduct", "highways", "horizon")             # each becomes a job of its own in assets.py


def collision(site):
    """Coarse shapes for driving: road, raised blocks, and everything that stops a car."""
    import mihama_buildings
    import mihama_traffic
    N = net(site)
    g, w = Mesh("col_ground"), Mesh("col_walls")
    q = np.arange(-3000, 3001, 500.0)
    g.quads(np.array([[[a, b, 0], [a + 500, b, 0], [a + 500, b + 500, 0], [a, b + 500, 0]] for a in q[:-1] for b in q[:-1]]), "asphalt")

    def ring(p, z0, z1, m, mat, out=0.0):
        """Side faces of an outline; `out` lets them slope."""
        for r in [p.exterior, *p.interiors]:
            r = np.array(r.coords)
            a, b = r[:-1], r[1:]
            k = np.hypot(*(b - a).T) > 1e-4
            a, b = a[k], b[k]
            e = b - a
            n = np.c_[e[:, 1], -e[:, 0]] / np.hypot(*e.T)[:, None] * out
            lo, hi = np.full((len(a), 1), z0), np.full((len(a), 1), z1)
            m.quads(np.stack((np.hstack((a + n, lo)), np.hstack((b + n, lo)), np.hstack((b, hi)), np.hstack((a, hi))), 1), mat)
    for p in N["land"] + N["med"]:
        p = shapely.geometry.polygon.orient(p.simplify(.05))
        g.poly(np.array(p.exterior.coords)[:-1], KERB, "kerb", True, [np.array(h.coords)[:-1] for h in p.interiors])
        ring(p, -.05, KERB, g, "kerb", .05)
    for p in mihama_buildings.walls(site):
        for q in parts(p, 4):
            ring(shapely.geometry.polygon.orient(q.simplify(.1)), 0, 14, w, "concrete")
    lo, hi = [], []

    def post(x, y, r, h=5.0, s=None):
        lo.append((x - r, y - (s or r), 0)), hi.append((x + r, y + (s or r), h))
    for y, _, _, xs in piers(site):
        for x in xs:
            post(x, y, .6)
    for c in columns(site):
        post(*c, .42)
    size = dict(evergreen=.13, zelkova=.15, palm=.24, mast=.14, lamp=.1, bus_post=.1, guide=.18, flower=1.3, cabinet=.4, sign=.06, bench=.5)
    for n, x, y, yaw, *_ in furniture(site):
        k = n.split("_")[0]
        if n in ("hedge", "fence"):
            post(x, y, 2.0 if n == "hedge" else 1.5, .8, .45 if n == "hedge" else .06)
        elif n == "shelter":
            for d in (-3, 0, 3):
                post(x + d, y + (.99 if yaw else -.99), .1)
        elif (n if n in size else k) in size and -420 < x < 960 and abs(y) < 420:
            post(x, y, size[n if n in size else k])
    for s in signals():
        if "phase" not in s:
            post(s["x"], s["y"], .16)
    w.boxes(X, np.array(lo), np.array(hi), "concrete", 0)
    for s in flights(site):
        p = shapely.LineString(s).buffer(1.2, cap_style="flat")
        for q in parts(p, 1):
            ring(shapely.geometry.polygon.orient(q), 0, 5, w, "concrete")
    for i, x, y, yaw in mihama_traffic.standing():
        l, b = (5.4, 1.25) if mihama_traffic.CARS[int(i[3:])][0] in ("bus", "truck") else (2.25, .88)
        a = math.radians(yaw)
        w.box(Frame((x, y, 0), (math.cos(a), math.sin(a), 0)), -l, l, -b, b, 0, 1.6, "concrete", 0)
    return [g, w]
