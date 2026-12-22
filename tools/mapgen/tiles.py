"""Cuts the region into 256 m streaming tiles and builds their geometry."""
import math
import time
from collections import defaultdict

import mapbox_earcut as earcut
import numpy as np
import pyarrow.parquet as pq
import shapely
from shapely import STRtree

from geo import CELL, TILE, WATER_DROP, at_dist, bearing, cumlen, cut, normals, offset
from pack import block, compress
from roads import (DECK, GROUND, LANE_W, LIVING, MOTORWAY, RESIDENTIAL, SECONDARY, TERTIARY,
                   UNCLASSIFIED)
import pois as P

# instance types (keep in sync with game/src/world/props.gd)
(LAMP, POLE, TREE_GINKGO, TREE_ZELKOVA, VENDING, POSTBOX, BUSSTOP, GUARD, STOPSIGN, SPEEDSIGN,
 TXT_STOP, TXT_SPEED, ARROW, HEDGE, ROOFUNIT, TANK, MANHOLE, STAND, BOLLARD, CONE) = range(20)

GRASS_CLS = {"park", "grass", "garden", "cemetery", "grave_yard", "forest", "wood", "scrub", "shrubbery",
             "grassland", "meadow", "village_green", "dog_park", "golf_course", "flowerbed", "farmland",
             "recreation_ground", "orchard", "heath", "allotments", "plant_nursery", "greenfield"}
DIRT_CLS = {"pitch", "playground", "track", "schoolyard", "brownfield", "construction", "beach", "sand",
            "school", "stadium"}


def quad(p, h, along, across):
    """Rectangle centred on p, heading h."""
    c, s = math.cos(h) * along / 2, math.sin(h) * along / 2
    u, v = -math.sin(h) * across / 2, math.cos(h) * across / 2
    return [(p[0] - c - u, p[1] - s - v), (p[0] + c - u, p[1] + s - v),
            (p[0] + c + u, p[1] + s + v), (p[0] - c + u, p[1] - s + v)]


def strip_quads(line, width):
    """Solid line of a given width as quads."""
    q = shapely.get_coordinates(shapely.LineString(line).simplify(0.03)) if len(line) > 2 else line
    m = normals(q) * width / 2
    a, b = q + m, q - m
    return [[tuple(a[i]), tuple(a[i + 1]), tuple(b[i + 1]), tuple(b[i])] for i in range(len(q) - 1)
            if math.hypot(*(q[i + 1] - q[i])) > 0.05]


def _robust(op, a, b):
    """Overlay that survives slightly invalid input."""
    try:
        return op(a, b)
    except shapely.errors.GEOSException:
        return op(shapely.make_valid(a), shapely.make_valid(b), grid_size=0.001)


def diff(a, b):
    return _robust(shapely.difference, a, b)


def inter(a, b):
    return _robust(shapely.intersection, a, b)


def union(g):
    try:
        return shapely.union_all(g)
    except shapely.errors.GEOSException:
        return shapely.union_all(shapely.make_valid(np.array(g, dtype=object)), grid_size=0.001)


class Region:
    def __init__(self, raw, proj, terrain, net, bld, poi, cfg):
        self.raw, self.proj, self.terrain, self.net, self.bld, self.poi = raw, proj, terrain, net, bld, poi
        self.cfg = cfg
        self.rng = np.random.default_rng(11)
        for step in (lambda: self._land(raw), self._road_polys, self._drop_buildings_on_roads, self._signals,
                     self._markings, lambda: self._props(raw), self._decks, self._facades):
            t0 = time.time()
            step()
            print(f"    {time.time() - t0:5.1f}s", flush=True)

    # ------------------------------------------------------------------ land
    def _land(self, raw):
        def polys(layer, want):
            t = pq.read_table(f"{raw}/{layer}.parquet", columns=["class", "level", "geometry"]).to_pylist()
            g = [shapely.from_wkb(r["geometry"]) for r in t if r["class"] in want and (r["level"] or 0) >= 0]
            g = [q for x in g for q in getattr(x, "geoms", [x]) if q.geom_type == "Polygon"]
            if not g:
                return np.array([], dtype=object)
            g = shapely.transform(np.array(g), self.proj.fwd)
            return shapely.make_valid(g)
        water = {"river", "stream", "water", "canal", "moat", "pond", "basin", "reservoir", "bay", "ocean",
                 "sea", "lake", "lagoon", "fishpond", "reflecting_pool"}
        self.water = polys("water", water)
        self.grass = np.concatenate((polys("land_use", GRASS_CLS), polys("land", GRASS_CLS)))
        self.dirt = polys("land_use", DIRT_CLS)
        rail = [shapely.LineString(r["p"][:, :2]).buffer(2.4, cap_style="flat") for r in self.net.rails
                if not r["deck"]]
        self.ballast = np.array(rail, dtype=object)
        self.ltree = {k: STRtree(getattr(self, k)) for k in ("water", "grass", "dirt", "ballast")}

    # ----------------------------------------------------------- road surface
    def _road_polys(self):
        ed = self.net.edges
        self.ground = [i for i, e in enumerate(ed) if e.kind == GROUND]
        lines = [shapely.LineString(ed[i].p[:, :2]) for i in self.ground]
        w = np.array([ed[i].w / 2 for i in self.ground])
        poly = shapely.buffer(np.array(lines), w, cap_style="round", quad_segs=4)
        # the far ends of dead ends and deck joints stay square
        flat = shapely.buffer(np.array(lines), w, cap_style="flat", quad_segs=4)
        single = np.array([len(self.net.inc[ed[i].a]) < 3 and len(self.net.inc[ed[i].b]) < 3
                           for i in self.ground], bool)
        for k in np.flatnonzero([any(len(self.net.inc[n]) == 2 and any(ed[j].kind == DECK for j, _ in self.net.inc[n])
                                     for n in (ed[i].a, ed[i].b)) for i in self.ground]):
            single[k] = True
        poly[single] = flat[single]
        srv = [shapely.LineString(e.p[:, :2]).buffer(e.w / 2, cap_style="flat") for e in self.net.visual]
        self.roadpoly = np.array(list(poly) + srv, dtype=object)
        self.rtree = STRtree(self.roadpoly)
        sw = np.array([ed[i].sw for i in self.ground])
        has = sw > 0.1
        self.sidepoly = shapely.buffer(np.array(lines)[has], (w + sw)[has], cap_style="round", quad_segs=4)
        self.stree = STRtree(self.sidepoly)
        # corner rounding discs
        pts, rad = [], []
        for n, inc in self.net.inc.items():
            if len(inc) < 3 or any(ed[j].kind == DECK for j, _ in inc):
                continue
            ws = sorted((ed[j].w for j, _ in inc), reverse=True)
            big = min(ed[j].cls for j, _ in inc) <= TERTIARY
            pts.append(self.net.nodes[n][:2])
            rad.append(ws[0] / 2 + ws[1] / 2 + (9.0 if big else 4.0))
        self.disc = shapely.buffer(shapely.points(np.array(pts)), np.array(rad), quad_segs=4)
        self.dtree = STRtree(self.disc)

    def surface(self, box):
        """(road polygon, raised sidewalk polygon) inside a box plus margin."""
        m = box.buffer(30, join_style="mitre")
        r = self.roadpoly[self.rtree.query(m)]
        U = union(inter(r, m)) if len(r) else shapely.Polygon()
        d = self.disc[self.dtree.query(m)]
        if len(d) and not U.is_empty:
            D = union(d)
            near = inter(U, D.buffer(8))
            closed = inter(near.buffer(4.5, quad_segs=5).buffer(-4.5, quad_segs=5), D)
            U = union([U, closed]).buffer(0.02).buffer(-0.02)
        U = shapely.make_valid(shapely.simplify(U, 0.04))
        s = self.sidepoly[self.stree.query(m)]
        S = union(inter(s, m)) if len(s) else shapely.Polygon()
        S = diff(shapely.make_valid(shapely.simplify(S, 0.04)), U)
        S = S.buffer(-0.25, join_style="mitre").buffer(0.25, join_style="mitre")
        return U, S

    def _drop_buildings_on_roads(self):
        """Station decks, overpasses and mapping errors that would block a street."""
        b = self.bld
        core = shapely.buffer(np.array([shapely.LineString(e.p[:, :2]) for e in self.net.edges
                                        if e.kind == GROUND]),
                              np.array([min(e.w / 2 * 0.7, 6) for e in self.net.edges if e.kind == GROUND]),
                              cap_style="flat")
        ri, bi = b.tree.query(core, predicate="intersects")
        a = shapely.area(shapely.intersection(core[ri], b.geom[bi]))
        hit = np.zeros(len(b.geom))
        np.add.at(hit, bi, a)
        low = b.minh < 4.0
        mask = (hit > np.minimum(0.12 * b.area, 60)) & low
        # everything else gets trimmed back from the carriageway
        touch = np.flatnonzero((hit > 0.3) & ~mask & low)
        t = STRtree(core)
        for i in touch:
            c = shapely.union_all(core[t.query(b.geom[i], predicate="intersects")])
            g = b.geom[i].difference(c.buffer(0.4))
            g = max(getattr(g, "geoms", [g]), key=lambda q: q.area)
            if g.geom_type == "Polygon" and g.area > 14:
                b.geom[i] = shapely.orient_polygons(shapely.Polygon(g.exterior).simplify(0.3))
            else:
                mask[i] = True
        # clear the motorway decks
        dk = [e for e in self.net.edges if e.kind == DECK and not e.flat]
        if dk:
            D = np.array([shapely.LineString(e.p[:, :2]).buffer(e.w / 2 + 0.8, cap_style="flat") for e in dk])
            top = np.array([float(e.p[:, 2].min()) for e in dk])
            di, bi = b.tree.query(D, predicate="intersects")
            for d, k in zip(di, bi):
                if not mask[k] and b.base[k] + b.h[k] > top[d] - 1.5 and b.minh[k] < 30:
                    if D[d].intersection(b.geom[k]).area > 0.35 * b.area[k]:
                        mask[k] = True
                    else:
                        b.h[k] = max(3.0, top[d] - b.base[k] - 1.8)
                        b.floors[k] = max(1, int(b.h[k] / 3.2))
                        b.pois.pop(int(k), None)
        print(f"  buildings {len(b.geom)}  removed {int(mask.sum())}")
        b.drop(mask)

    # --------------------------------------------------------------- signals
    def _signals(self):
        net = self.net
        rows, sig = [], []
        nodes = np.array(net.nodes)
        for e in net.edges:
            e.sa, e.sb = self._stop_line(e, False), self._stop_line(e, True)
        appr = defaultdict(list)
        for i, e in enumerate(net.edges):
            if e.stop_b == 1:
                appr[e.cb].append((i, True))
            if e.stop_a == 1:
                appr[e.ca].append((i, False))
        for jid, ap in appr.items():
            j = net.junctions[jid]
            hd = {}
            for i, end in ap:
                e = net.edges[i]
                hd[(i, end)] = bearing(e.p if end else e.p[::-1], True)
            lead = min(ap, key=lambda a: (net.edges[a[0]].cls, -net.edges[a[0]].w))
            h0 = hd[lead]
            for i, end in ap:
                e = net.edges[i]
                d = abs((hd[(i, end)] - h0 + math.pi / 2) % math.pi - math.pi / 2)
                g = 0 if d < math.radians(42) else 1
                if end:
                    e.gb = g
                else:
                    e.ga = g
            U, _ = self.surface(shapely.Point(j["c"]).buffer(j["r"] + 25))
            shapely.prepare(U)
            for i, end in ap:
                e = net.edges[i]
                if e.lf == 0 and end or e.lb == 0 and not end:
                    continue
                self._signal_heads(e, end, hd[(i, end)], j, jid, nodes, U, sig)
        self.signals = np.array(sig, float).reshape(-1, 8)
        for i, e in enumerate(net.edges):
            for end in (False, True):
                e_mv = self._moves(i, end)
                if end:
                    e.mv_b = e_mv
                else:
                    e.mv_a = e_mv
        print(f"  signal heads {len(self.signals)}")

    @staticmethod
    def _stop_line(e, end):
        L = e.length
        t = e.tb if end else e.ta
        s = [x for x in e.xw if (L - x if end else x) < t + 14]
        d = max([(L - x if end else x) for x in s], default=None)
        d = t + 0.8 if d is None else d + 3.6
        d = min(d, L * 0.8)
        return L - d if end else d

    def _signal_heads(self, e, end, h, j, jid, nodes, U, out):
        p2 = e.p[:, :2]
        s = e.sb if end else e.sa
        c = at_dist(p2, [s])[0]
        d = np.array([math.cos(h), math.sin(h)])
        left = np.array([d[1], -d[0]])
        off = e.w / 2
        far = max(float(np.dot(nodes[n][:2] - c, d)) for n in j["nodes"])
        wid = max(self.net.edges[k].w for n in j["nodes"] for k, _ in self.net.inc[n])
        g = e.gb if end else e.ga
        spots = [(c + d * (max(far, 0) + wid / 2 + 3.5), 1.0)]
        if e.w >= 7.0:
            spots.append((c + d * 0.4, 0.85))
        for q, _ in spots:
            for k in range(14):
                r = q + left * (off + 0.6 + 0.6 * k)
                if not shapely.contains_xy(U, r[0], r[1]):
                    break
            else:
                continue
            arm = min(2.4 + 0.6 * k + (1.5 if e.w > 9 else 0), 7.0)
            y = float(self.terrain.height(r[0], r[1])) + 0.15
            if e.kind == DECK:
                y = float(at_dist(e.p, [s])[0][2])
            out.append([r[0], y, r[1], h, arm, jid, g, 0])
        # pedestrian heads face across the crossing that belongs to this approach
        L = e.length
        for x in e.xw:
            dist = (L - x) if end else x
            if dist > (e.tb if end else e.ta) + 14:
                continue
            xp = at_dist(p2, [x])[0]
            for side in (1, -1):
                r = xp + left * side * (e.w / 2 + 0.7) + d * 1.9
                if shapely.contains_xy(U, r[0], r[1]):
                    continue
                y = float(self.terrain.height(r[0], r[1])) + 0.15
                out.append([r[0], y, r[1], math.atan2(-left[1] * side, -left[0] * side), 0, jid, 1 - g, 1])

    def _moves(self, i, end):
        """Per-lane permitted movements, 4 bits a lane from the left: 1 L, 2 S, 4 R."""
        net = self.net
        e = net.edges[i]
        n = e.lf if end else e.lb
        c = e.cb if end else e.ca
        if n == 0:
            return 0
        if c < 0:
            return sum(2 << (4 * k) for k in range(n))
        h = bearing(e.p if end else e.p[::-1], True)
        have = 0
        for m in net.junctions[c]["nodes"]:
            for k, at_b in net.inc[m]:
                o = net.edges[k]
                if k == i or o.internal or (at_b and o.oneway):
                    continue
                g = bearing(o.p[::-1] if at_b else o.p)
                t = (g - h + math.pi) % (2 * math.pi) - math.pi
                if abs(t) < math.radians(38):
                    have |= 2
                elif abs(t) < math.radians(155):
                    have |= 4 if t > 0 else 1
        if have == 0:
            have = 2
        lanes = []
        for k in range(n):
            if n == 1:
                m = have
            else:
                m = 2
                if k == 0:
                    m = 3
                if k == n - 1:
                    m = 6 if n == 2 or not have & 2 else 4
                m &= have
                if m == 0:
                    m = have & 2 or (have & 1 if k < n / 2 else have & 4) or have
            lanes.append(m)
        return sum(m << (4 * k) for k, m in enumerate(lanes))

    # -------------------------------------------------------------- markings
    def _markings(self):
        white, yellow, inst = [], [], []

        def dashes(line, on, off_, w, into):
            cl = cumlen(line)[-1]
            s = 0.0
            while s + on * 0.5 < cl:
                q = cut(line, s, min(s + on, cl))
                if q is not None:
                    into.extend(strip_quads(q, w))
                s += on + off_

        def put(t, p, h, param=0, dy=0.0):
            inst.append((t, p[0], p[1], h, param, dy))
        for e in self.net.edges:
            if e.kind != GROUND or e.internal:
                continue
            L, p = e.length, e.p[:, :2]
            t0, t1 = e.ta, L - e.tb
            if t1 - t0 < 6:
                t0, t1 = 0, L
            a0 = e.sa if e.stop_a else t0
            a1 = e.sb if e.stop_b else t1
            mid = cut(p, max(t0, a0 if not e.oneway else t0), min(t1, a1))
            full = cut(p, t0, t1)
            if full is None or mid is None:
                continue
            lanes = e.lf + e.lb
            # crossings interrupt the edge lines
            gaps = [(x - 2.6, x + 2.6) for x in e.xw]

            def pieces(s0, s1):
                cur = s0
                for g0, g1 in gaps:
                    if g1 <= cur or g0 >= s1:
                        continue
                    if g0 - cur > 1:
                        yield cur, g0
                    cur = max(cur, g1)
                if s1 - cur > 1:
                    yield cur, s1
            if e.cls <= TERTIARY:
                half = (e.lf + e.lb) * LANE_W / 2 if lanes > 2 or e.oneway else e.w / 2 - 0.45
                for s0, s1 in pieces(t0, t1):
                    seg = cut(p, s0, s1)
                    if seg is not None:
                        for sd in (1, -1):
                            white.extend(strip_quads(offset(seg, sd * min(half, e.w / 2 - 0.25)), 0.15))
                for s0, s1 in pieces(max(t0, 0), min(t1, a1)):
                    seg = cut(p, s0, s1)
                    if seg is None:
                        continue
                    near = s1 > a1 - 0.5 and e.stop_b == 1 and s1 - s0 > 50
                    # lane lines within each direction
                    for k in range(1, e.lf):
                        self._lane_line(offset(seg, half - LANE_W * k), near, white, dashes)
                    for k in range(1, e.lb):
                        self._lane_line(offset(seg, -half + LANE_W * k), False, white, dashes)
                    if not e.oneway:
                        if lanes >= 4:
                            white.extend(strip_quads(offset(seg, 0.0), 0.2))
                        elif e.yellow:
                            yellow.extend(strip_quads(seg, 0.15))
                        else:
                            dashes(seg, 5.0, 5.0, 0.15, white)
            elif e.w >= 4.4 and e.cls <= LIVING:
                for s0, s1 in pieces(t0, t1):
                    seg = cut(p, s0, s1)
                    if seg is not None:
                        for sd in (1, -1):
                            white.extend(strip_quads(offset(seg, sd * (e.w / 2 - 0.55)), 0.12))
            # stop lines, arrows and lettering for each controlled approach
            for end, kind, s, n in ((True, e.stop_b, e.sb, e.lf), (False, e.stop_a, e.sa, e.lb)):
                if n == 0 or not kind:
                    continue
                h = bearing(cut(p, max(0, s - 6), s), True) if end else bearing(cut(p, s, min(L, s + 6))[::-1], True)
                c = at_dist(p, [s])[0]
                left = np.array([math.sin(h), -math.cos(h)])
                if e.oneway:
                    w, o = e.w - 0.7, 0.0
                else:
                    w, o = e.w / 2 - 0.35, e.w / 4
                white.append(quad(c + left * o, h, 0.45, w))
                room = (s - t0) if end else (t1 - s)
                back = np.array([math.cos(h), math.sin(h)])
                mv = e.mv_b if end else e.mv_a
                if kind == 1 and n >= 2 and e.cls <= TERTIARY:
                    half = (n * LANE_W / 2) if e.oneway else n * LANE_W
                    for d in (9.0, 34.0):
                        if room < d + 8:
                            continue
                        sp = s - d if end else s + d
                        b = at_dist(p, [sp])[0]
                        for k in range(n):
                            m = (mv >> (4 * k)) & 15
                            put(ARROW, b + left * (half - LANE_W * (k + 0.5)), h, m, 0.0)
                elif kind == 2 and room > 9 and e.w >= 3.4:
                    b = at_dist(p, [s - 4.2 if end else s + 4.2])[0]
                    put(TXT_STOP, b + left * (0.0 if e.oneway or e.w < 5 else e.w / 4), h)
                    r = c + left * (e.w / 2 + 0.35)
                    put(STOPSIGN, r, h, 0, 0.0)
            if e.cls <= UNCLASSIFIED and t1 - t0 > 90:
                for end, n in ((True, e.lf), (False, e.lb)):
                    if n == 0:
                        continue
                    s = t0 + 30 if end else t1 - 30
                    c = at_dist(p, [s])[0]
                    q = cut(p, max(0, s - 5), min(L, s + 5))
                    h = bearing(q if end else q[::-1])
                    left = np.array([math.sin(h), -math.cos(h)])
                    sp = int(e.speed)
                    put(SPEEDSIGN, c + left * (e.w / 2 + 0.5), h, sp, 0.15 if e.sw > 0 else 0)
                    if e.cls <= TERTIARY:
                        half = (n * LANE_W / 2) if e.oneway else min(n * LANE_W, e.w / 2)
                        for k in range(n):
                            put(TXT_SPEED, c + left * (half - half * (2 if e.oneway else 1) * (k + 0.5) / n), h, sp)
        # crosswalk stripes run along the traffic direction
        for e in self.net.edges:
            if e.kind != GROUND:
                continue
            p = e.p[:, :2]
            for s in e.xw:
                h = bearing(cut(p, max(0, s - 3), min(e.length, s + 3)))
                c = at_dist(p, [s])[0]
                left = np.array([math.sin(h), -math.cos(h)])
                ln = 4.0 if e.w > 6.5 else 3.0
                n = int((e.w - 0.5) / 0.9)
                for k in range(n):
                    white.append(quad(c + left * (k - (n - 1) / 2) * 0.9, h, ln, 0.45))
        self.white, self.yellow = np.array(white), np.array(yellow).reshape(-1, 4, 2)
        self.inst = inst
        print(f"  marking quads {len(white)} + {len(yellow)}")

    @staticmethod
    def _lane_line(line, solid_end, white, dashes):
        L = cumlen(line)[-1]
        if solid_end:
            white.extend(strip_quads(cut(line, L - 30, L), 0.15))
            line = cut(line, 0, L - 31)
        if line is not None:
            dashes(line, 5.0, 5.0, 0.15, white)

    # ----------------------------------------------------------------- props
    def _props(self, raw):
        rng, inst = self.rng, self.inst
        ed = self.net.edges
        self.wires = []
        u0, v0, u1, v1 = self.cfg.get("undergrounded", (0, 0, 0, 0))
        (ux0, uz1), (ux1, uz0) = self.proj.fwd([[u0, v0], [u1, v1]])
        for i, e in enumerate(ed):
            if e.kind != GROUND or e.internal:
                continue
            L, p = e.length, e.p[:, :2]
            t0, t1 = e.ta + 5, L - e.tb - 5
            if t1 - t0 < 10:
                continue
            nrm = lambda s: self._side(p, s, L)
            clear = lambda s, r: all(abs(s - x) > r for x in e.xw)
            sides = (1,) if e.oneway and e.gap < 25 else (1, -1)
            mx, mz = p[len(p) // 2]
            buried = ux0 < mx < ux1 and uz0 < mz < uz1
            if e.sw >= 1.5 and e.cls <= TERTIARY:
                kind = TREE_GINKGO if (e.name * 7 + e.cls) % 5 < 3 else TREE_ZELKOVA
                trees = e.sw >= 2.4 and (e.name * 13) % 10 < 8
                guard = (e.name * 31 + 5) % 10 < 6
                for sd in sides:
                    if trees:
                        for s in np.arange(t0 + 3, t1, 9.0):
                            if clear(s, 5) and rng.random() < 0.9:
                                c, n, h = nrm(s)
                                inst.append((kind, *(c + n * sd * (e.w / 2 + 1.0)), rng.random() * 6.28,
                                             int(rng.integers(70, 130)), 0.15))
                    if guard:
                        for s in np.arange(t0, t1 - 2, 3.0):
                            if clear(s + 1.5, 4.5):
                                c, n, h = nrm(s + 1.5)
                                inst.append((GUARD, *(c + n * sd * (e.w / 2 + 0.3)), h, 0, 0.15))
                k = 0
                for s in np.arange(t0 + 1, t1, 17.0):
                    sd = sides[k % len(sides)]
                    k += 1
                    if len(sides) == 1 and k % 2:
                        continue
                    c, n, h = nrm(s)
                    # local +x of a lamp points over the road
                    inst.append((LAMP, *(c + n * sd * (e.w / 2 + 0.55)),
                                 math.atan2(-n[1] * sd, -n[0] * sd), 1 if e.cls <= SECONDARY else 0, 0.15))
            if e.oneway and 1.4 < e.gap < 9 and e.cls <= SECONDARY and self._primary_dir(p):
                for s in np.arange(t0 + 2, t1 - 2, 2.0):
                    if clear(s, 6):
                        c, n, h = nrm(s)
                        inst.append((HEDGE, *(c - n * (e.w / 2 + e.gap / 2)), h, int(min(e.gap - 0.7, 2.5) * 40), 0.15))
            if e.sw < 1.5 and UNCLASSIFIED - 1 <= e.cls <= RESIDENTIAL and not (buried and rng.random() < 0.75):
                sd = 1 if (i * 7) % 2 else -1
                last = None
                for s in np.arange(t0 + 2, t1, 28.0):
                    c, n, h = nrm(s)
                    q = c + n * sd * (e.w / 2 + 0.1)
                    a = math.atan2(-n[1] * sd, -n[0] * sd)
                    inst.append((POLE, q[0], q[1], a, 1, 0.0))
                    y = float(self.terrain.height(*q))
                    if last is not None:
                        self.wires.append((*last, q[0], y, q[1]))
                    last = (q[0], y, q[1])
            if e.cls <= RESIDENTIAL:
                for s in np.arange(t0 + 7, t1, 41.0):
                    c, n, h = nrm(s)
                    inst.append((MANHOLE, *(c + n * (e.w / 4) * (1 if rng.random() < .5 else -1)), rng.random() * 6.28, 0, 0.0))
        # objects surveyed in the map itself
        rows = pq.read_table(raw + "/infrastructure.parquet", columns=["class", "geometry"]).to_pylist()
        tree = pq.read_table(raw + "/land.parquet", columns=["class", "geometry"]).to_pylist()
        kinds = {"vending_machine": VENDING, "post_box": POSTBOX, "bus_stop": BUSSTOP}
        for r in rows:
            k = kinds.get(r["class"])
            if k is None:
                continue
            g = shapely.from_wkb(r["geometry"])
            if g.geom_type != "Point":
                continue
            q = self.proj.fwd([[g.x, g.y]])[0]
            j = self.net.nearest_edge(q, 25)
            if j is None:
                continue
            p = ed[j].p[:, :2]
            s = self.net.elines[j].project(shapely.Point(q)) if j < len(self.net.elines) else 0
            c = at_dist(p, [s])[0]
            d = c - q
            h = math.atan2(d[1], d[0])
            dist = float(np.hypot(*d))
            need = ed[j].w / 2 + (0.7 if k == VENDING else 0.5)
            if dist < need:
                q = c - d / max(dist, 0.1) * need if dist > 0.3 else c + self._side(p, s, ed[j].length)[1] * need
            inst.append((k, q[0], q[1], h, int(rng.integers(0, 4)), 0.15 if ed[j].sw > 0 else 0.0))
        for r in tree:
            if r["class"] in ("tree", "tree_row"):
                g = self.proj.fwd(shapely.get_coordinates(shapely.from_wkb(r["geometry"])))
                if r["class"] == "tree_row" and len(g) > 1:
                    g = at_dist(g, np.arange(0, cumlen(g)[-1], 8.0))
                for q in g:
                    inst.append((TREE_ZELKOVA, q[0], q[1], rng.random() * 6.28, int(rng.integers(80, 140)), 0.1))
        # woodland and park planting
        for g in self.grass:
            a = g.area
            if a < 200:
                continue
            n = int(min(a / 170, 400))
            x0, z0, x1, z1 = g.bounds
            q = np.column_stack((rng.uniform(x0, x1, n * 2), rng.uniform(z0, z1, n * 2)))
            q = q[shapely.contains_xy(g, q[:, 0], q[:, 1])][:n]
            for c in q:
                inst.append((TREE_ZELKOVA, c[0], c[1], rng.random() * 6.28, int(rng.integers(80, 150)), 0.02))
        a = np.array(inst, float)
        # nothing solid may stand on the carriageway or inside a building
        solid = np.isin(a[:, 0], [LAMP, POLE, TREE_GINKGO, TREE_ZELKOVA, VENDING, POSTBOX, BUSSTOP, GUARD,
                                  STOPSIGN, SPEEDSIGN, HEDGE])
        pt = shapely.points(a[:, 1:3])
        hit = np.zeros(len(a), bool)
        idx = np.flatnonzero(solid)
        gi, _ = self.rtree.query(pt[idx], predicate="within")
        hit[idx[gi]] = True
        idx = np.flatnonzero(np.isin(a[:, 0], [TREE_GINKGO, TREE_ZELKOVA, LAMP, GUARD, HEDGE]))
        gi, _ = self.bld.tree.query(pt[idx], predicate="within")
        hit[idx[gi]] = True
        idx = np.flatnonzero(np.isin(a[:, 0], [TREE_ZELKOVA, TREE_GINKGO]))
        gi, _ = self.ltree["water"].query(pt[idx], predicate="within")
        hit[idx[gi]] = True
        self.inst = a[~hit]
        print(f"  props {len(self.inst)}  wires {len(self.wires)}")

    @staticmethod
    def _side(p, s, L):
        c = at_dist(p, [s])[0]
        h = bearing(cut(p, max(0, s - 2), min(L, s + 2)))
        return c, np.array([math.sin(h), -math.cos(h)]), h

    @staticmethod
    def _primary_dir(p):
        d = p[-1] - p[0]
        return d[0] > 0 if abs(d[0]) > abs(d[1]) else d[1] > 0

    # ----------------------------------------------------------------- decks
    def _decks(self):
        """Elevated ribbons, split into short pieces that belong to one tile."""
        ed = self.net.edges
        D = [i for i, e in enumerate(ed) if e.kind == DECK]
        poly = [shapely.LineString(ed[i].p[:, :2]).buffer(ed[i].w / 2 + 0.15, cap_style="round") for i in D]
        tree = STRtree(poly) if poly else None
        pieces, piers = [], []
        th = self.terrain.height
        for di, i in enumerate(D):
            e = ed[i]
            n2 = normals(e.p[:, :2])
            swl = e.sw if e.sw > 1 else 0.0
            swr = 0.0 if e.oneway and e.gap < 25 else swl
            bar = np.zeros(len(e.p), int)
            for sd, sw, bit in ((1, swl, 1), (-1, swr, 2)):
                q = e.p[:, :2] + n2 * sd * (e.w / 2 + sw + 0.3)
                pt = shapely.points(q)
                blocked = np.zeros(len(q), bool)
                for a, b in zip(*tree.query(pt, predicate="within")):
                    o = ed[D[b]]
                    if b == di:
                        continue
                    s = shapely.line_locate_point(shapely.LineString(o.p[:, :2]), pt[a])
                    if abs(at_dist(o.p, [s])[0][2] - e.p[a, 2]) < 2.2:
                        blocked[a] = True
                low = e.p[:, 2] - th(e.p[:, 0], e.p[:, 1]) < 0.6
                if low.any():
                    gi, _ = self.rtree.query(pt[low], predicate="within")
                    blocked[np.flatnonzero(low)[gi]] = True
                bar |= np.where(blocked, 0, bit)
            gy = th(e.p[:, 0], e.p[:, 1])
            cl = cumlen(e.p)
            k = 0
            while k < len(e.p) - 1:
                m = k + 1
                while m < len(e.p) - 1 and cl[m] - cl[k] < 60:
                    m += 1
                pieces.append({"e": i, "s0": cl[k], "p": e.p[k:m + 1], "n": n2[k:m + 1], "g": gy[k:m + 1],
                               "bar": bar[k:m + 1], "w": e.w, "swl": swl, "swr": swr})
                k = m
            off = e.p[:, 2] - gy
            if e.level > 0 and off.max() > 4.0 and not e.flat:
                step = 32.0 if e.cls == MOTORWAY else 24.0
                for s in np.arange(step / 2, cl[-1], step):
                    c = at_dist(np.column_stack((e.p, off)), [s], cl)[0]
                    if c[3] < 3.8:
                        continue
                    h = bearing(cut(e.p[:, :2], max(0, s - 3), min(cl[-1], s + 3)))
                    r = self._pier(c[:2], h, e.w)
                    if r is not None:
                        piers.append([c[0], c[2], c[1], h, c[3], e.w / 2, r[0], r[1]])
        for r in self.net.rails:
            if not r["deck"]:
                continue
            p = r["p"]
            cl = cumlen(p)
            for s in np.arange(9, cl[-1], 18.0):
                c = at_dist(np.column_stack((p, r["off"])), [s], cl)[0]
                if c[3] > 3.8:
                    h = bearing(cut(p[:, :2], max(0, s - 3), min(cl[-1], s + 3)))
                    q = self._pier(c[:2], h, 4.0)
                    if q is not None:
                        piers.append([c[0], c[2], c[1], h, c[3], 2.0, q[0], q[1]])
        # parallel tracks share their columns
        seen, keep = set(), []
        for r in piers:
            k = (round(r[0] / 7), round(r[2] / 7))
            if k not in seen:
                seen.add(k)
                keep.append(r)
        piers = keep
        self.deck_pieces, self.piers = pieces, np.array(piers, float).reshape(-1, 8)
        print(f"  deck pieces {len(pieces)}  piers {len(piers)}")

    def _pier(self, c, h, w):
        """Lateral positions of the column(s): centre, or a portal straddling the street."""
        left = np.array([math.sin(h), -math.cos(h)])

        def free(o):
            q = c + left * o
            return len(self.rtree.query(shapely.Point(q).buffer(1.0), predicate="intersects")) == 0
        for o in (0.0, 1.5, -1.5, 3.0, -3.0):
            if abs(o) < w / 2 and free(o):
                return o, o
        a = next((o for o in np.arange(w / 2, 20, 1.0) if free(o)), None)
        b = next((-o for o in np.arange(w / 2, 20, 1.0) if free(-o)), None)
        return (float(a), float(b)) if a is not None and b is not None else None

    # --------------------------------------------------------------- facades
    def _facades(self):
        """Street-facing wall of each building plus its signboards."""
        b, net = self.bld, self.net
        lines = np.array([shapely.LineString(e.p[:, :2]) for e in net.edges if e.kind == GROUND]
                         + [shapely.LineString(e.p[:, :2]) for e in net.visual], dtype=object)
        width = np.array([e.w for e in net.edges if e.kind == GROUND] + [e.w for e in net.visual])
        tree = STRtree(lines)
        cen = shapely.points(np.column_stack((b.cx, b.cz)))
        near = tree.nearest(cen)
        self.front = np.zeros(len(b.geom), int)
        self.roofs = [None] * len(b.geom)
        self.sign_f, self.sign_t = defaultdict(list), defaultdict(list)
        rng = self.rng
        for i in range(len(b.geom)):
            kind, ring = b.roof(i)
            self.roofs[i] = (kind, ring)
            nxt = np.roll(ring, -1, axis=0)
            mid = (ring + nxt) / 2
            d = nxt - ring
            ln = np.hypot(d[:, 0], d[:, 1])
            nn = np.column_stack((d[:, 1], -d[:, 0])) / np.maximum(ln, .01)[:, None]
            rl = lines[near[i]]
            s = shapely.line_locate_point(rl, shapely.points(mid))
            q = shapely.get_coordinates(shapely.line_interpolate_point(rl, s))
            v = q - mid
            dist = np.hypot(v[:, 0], v[:, 1])
            face = np.sum(v * nn, axis=1) / np.maximum(dist, 0.1)
            score = dist - 6 * np.minimum(ln, 8) / 8 + np.where(face > 0.5, 0, 40)
            f = int(np.argmin(score))
            self.front[i] = f
            if i not in b.pois or b.minh[i] > 0:
                continue
            gap = dist[f] - width[near[i]] / 2
            if gap > 16 or ln[f] < 2.5 or face[f] < 0.5:
                continue
            self._signs(i, ring[f], nxt[f], nn[f], ln[f], gap, rng)

    def _signs(self, i, a, c, n, ln, gap, rng):
        b = self.bld
        txt = []
        for k in sorted(b.pois[i], key=lambda k: -self.poi["conf"][k]):
            t = P.sign_text(self.poi, k)
            if t and t not in txt:
                txt.append(t)
        if not txt:
            return
        t = (c - a) / ln
        key = (int((b.cx[i] - self.proj.x0) // TILE), int((b.cz[i] - self.proj.z0) // TILE))
        F, T = self.sign_f[key], self.sign_t[key]
        base = float(b.base[i])
        # shop front board over the ground floor
        w = min(ln * 0.86, 1.0 + 0.62 * len(txt[0]), 9.0)
        m = (a + c) / 2 + n * 0.12
        F.append([m[0], base + 3.35, m[1], math.atan2(n[1], n[0]), w, 0.85, 0, int(rng.integers(0, 16))])
        T.append(txt[0])
        # projecting vertical signs, one per upper floor tenant
        fl = b.floors[i]
        if fl >= 2 and len(txt) > 1 and gap > 0.6:
            col = a + t * 0.6 if rng.random() < 0.5 else c - t * 0.6
            q = col + n * 0.62
            y = base + 4.6
            for s in txt[1:1 + min(fl - 1, 7)]:
                hgt = float(np.clip(0.52 * len(s) + 0.3, 1.6, 4.4))
                if y + hgt > base + b.h[i] + 1.0:
                    break
                F.append([q[0], y + hgt / 2, q[1], math.atan2(t[1], t[0]), 0.85, hgt, 1, int(rng.integers(0, 16))])
                T.append(s)
                y += hgt + 0.12

    # ------------------------------------------------------------------ tiles
    def grid_split(self, geom):
        """Triangulate a polygon so that no triangle crosses a terrain facet."""
        if geom.is_empty:
            return np.zeros((0, 2)), np.zeros(0, int)
        x0, z0, x1, z1 = geom.bounds
        X0, Z0 = self.proj.x0, self.proj.z0
        i0, i1 = int((x0 - X0) // CELL), int(math.ceil((x1 - X0) / CELL))
        j0, j1 = int((z0 - Z0) // CELL), int(math.ceil((z1 - Z0) / CELL))
        tri = []
        for j in range(j0, j1):
            for i in range(i0, i1):
                a = (X0 + i * CELL, Z0 + j * CELL)
                b = (a[0] + CELL, a[1])
                c = (a[0], a[1] + CELL)
                d = (a[0] + CELL, a[1] + CELL)
                tri.append([a, b, d, a])
                tri.append([a, d, c, a])
        cells = shapely.polygons(np.array(tri))
        parts = shapely.get_parts(geom)
        parts = parts[shapely.get_type_id(parts) == 3]
        t = STRtree(cells)
        pi, ci = t.query(parts, predicate="intersects")
        q = shapely.get_parts(inter(shapely.make_valid(parts[pi]), cells[ci]))
        q = q[(shapely.get_type_id(q) == 3)]
        q = q[shapely.area(q) > 0.004]
        V, I, n = [], [], 0
        for g in q:
            rings = [shapely.get_coordinates(r)[:-1] for r in (g.exterior, *g.interiors)]
            v = np.vstack(rings)
            idx = earcut.triangulate_float64(v, np.cumsum([len(r) for r in rings]).astype(np.uint32))
            V.append(v)
            I.append(idx.astype(int) + n)
            n += len(v)
        if not V:
            return np.zeros((0, 2)), np.zeros(0, int)
        return np.vstack(V), np.concatenate(I)

    def quads_split(self, quads):
        """Marking quads; only the few that cross a facet edge need clipping."""
        if len(quads) == 0:
            return np.zeros((0, 2)), np.zeros(0, int)
        u = (quads[:, :, 0] - self.proj.x0) / CELL
        v = (quads[:, :, 1] - self.proj.z0) / CELL
        key = np.floor(u) * 100000 + np.floor(v) * 10 + ((u % 1) > (v % 1))
        same = (key == key[:, :1]).all(axis=1)
        q = quads[same]
        V = [q.reshape(-1, 2)]
        k = np.arange(len(q))[:, None] * 4
        I = [np.hstack((k, k + 1, k + 2, k, k + 2, k + 3)).ravel()]
        n = len(q) * 4
        if (~same).any():
            v2, i2 = self.grid_split(shapely.multipolygons(shapely.polygons(quads[~same])))
            V.append(v2)
            I.append(i2 + n)
        return np.vstack(V), np.concatenate(I).astype(int)

    def lift(self, v, idx, ox, oz, dy):
        """Tile-local vec3 with the terrain height; triangles face up (Godot winding)."""
        y = self.terrain.height(v[:, 0], v[:, 1]) + dy
        a, b, c = (v[idx[k::3]] for k in range(3))
        cr = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
        idx = idx.reshape(-1, 3).copy()
        flip = cr < 0
        idx[flip] = idx[flip][:, [0, 2, 1]]
        p = np.column_stack((v[:, 0] - ox, y, v[:, 1] - oz))
        return np.round(p * 128) / 128, idx.ravel()

    def tile(self, ix, iz):
        ox, oz = self.proj.x0 + ix * TILE, self.proj.z0 + iz * TILE
        box = shapely.box(ox, oz, ox + TILE, oz + TILE)
        out = {}
        U, S = self.surface(box)
        U, S = inter(U, box), inter(S, box)

        def layer(name):
            g = getattr(self, name)
            k = self.ltree[name].query(box, predicate="intersects")
            return union(inter(g[k], box)) if len(k) else shapely.Polygon()
        # Layers are stacked rather than cut out of each other: a few centimetres
        # apart is invisible, and it keeps the vertex count down.
        water = layer("water")
        pit = diff(water, union([U, S]))
        for nm, g, dy in (("road", U, 0.0), ("walk", S, 0.15), ("land", diff(box, pit), -0.04),
                          ("grass", diff(layer("grass"), pit), -0.02), ("dirt", diff(layer("dirt"), pit), -0.03),
                          ("ballast", layer("ballast"), -0.01), ("water", water, -WATER_DROP)):
            v, i = self.grid_split(g)
            if len(i) == 0:
                continue
            p, i = self.lift(v, i, ox, oz, dy)
            out[nm + "_v"], out[nm + "_i"] = ("f", p), ("i", i)
        inner = box.buffer(-0.01, join_style="mitre")
        for nm, a in (("curb", S), ("quay", pit)):
            seg = self._edge_segments(a, inner, U if nm == "curb" else None)
            if len(seg):
                y = self.terrain.height(seg[:, [0, 2]].ravel(), seg[:, [1, 3]].ravel()).reshape(-1, 2)
                out[nm] = ("f", np.round(np.column_stack((seg[:, 0] - ox, y[:, 0], seg[:, 1] - oz,
                                                          seg[:, 2] - ox, y[:, 1], seg[:, 3] - oz)) * 256) / 256)
        for nm in ("white", "yellow"):
            q = self.quad_tiles[nm].get((ix, iz))
            if q is not None:
                v, i = self.quads_split(getattr(self, nm)[q])
                p, i = self.lift(v, i, ox, oz, 0.016)
                out[nm + "_v"], out[nm + "_i"] = ("f", p), ("i", i)
        self._tile_objects(ix, iz, ox, oz, out)
        raw = block(out)
        return f"{ix}_{iz}", len(raw), compress(raw)

    def _edge_segments(self, poly, inner, against):
        if poly.is_empty:
            return np.zeros((0, 4))
        ln = shapely.boundary(poly).intersection(inner)
        if against is not None:
            ln = ln.intersection(against.buffer(0.04))
        ln = shapely.line_merge(ln) if ln.geom_type == "MultiLineString" else ln
        seg = []
        for g in getattr(ln, "geoms", [ln]):
            if g.geom_type != "LineString" or g.length < 0.1:
                continue
            c = shapely.get_coordinates(g)
            for a, b in zip(c[:-1], c[1:]):
                L = math.hypot(*(b - a))
                if L < 0.02:
                    continue
                # solid side must be on the left of a->b
                m = (a + b) / 2 + np.array([b[1] - a[1], -(b[0] - a[0])]) / L * 0.05
                if not shapely.contains_xy(poly, m[0], m[1]):
                    a, b = b, a
                k = max(1, int(math.ceil(L / 16)))
                for t in range(k):
                    seg.append((*(a + (b - a) * t / k), *(a + (b - a) * (t + 1) / k)))
        return np.array(seg).reshape(-1, 4)

    def index(self):
        """Bucket quads, props, decks and buildings by tile (run once before forking)."""
        x0, z0 = self.proj.x0, self.proj.z0

        def bucket(x, z):
            d = defaultdict(list)
            for k, (i, j) in enumerate(zip(((np.asarray(x) - x0) // TILE).astype(int),
                                           ((np.asarray(z) - z0) // TILE).astype(int))):
                d[(int(i), int(j))].append(k)
            return d
        self.quad_tiles = {n: bucket(getattr(self, n)[:, :, 0].mean(1), getattr(self, n)[:, :, 1].mean(1))
                           if len(getattr(self, n)) else {} for n in ("white", "yellow")}
        self.b_tiles = bucket(self.bld.cx, self.bld.cz)
        self.i_tiles = bucket(self.inst[:, 1], self.inst[:, 2])
        self.s_tiles = bucket(self.signals[:, 0], self.signals[:, 2])
        self.p_tiles = bucket(self.piers[:, 0], self.piers[:, 2])
        m = np.array([d["p"][len(d["p"]) // 2, :2] for d in self.deck_pieces]).reshape(-1, 2)
        self.d_tiles = bucket(m[:, 0], m[:, 1])
        w = np.array(self.wires).reshape(-1, 6)
        self.wires = w
        self.w_tiles = bucket(w[:, 0], w[:, 2])
        rp = []
        for r in self.net.rails:
            p = np.column_stack((r["p"], r["off"]))
            for k in range(0, len(p) - 1, 5):
                rp.append((p[k:k + 6], r["deck"]))
        self.rail_pieces = rp
        m = np.array([q[0][len(q[0]) // 2, :2] for q in rp]).reshape(-1, 2)
        self.r_tiles = bucket(m[:, 0], m[:, 1])

    def _tile_objects(self, ix, iz, ox, oz, out):
        key = (ix, iz)
        b = self.bld
        H, Pt, Tr = [], [], []
        for i in self.b_tiles.get(key, ()):
            kind, ring = self.roofs[i]
            tri = b.triangulate(ring)
            H.append([b.style[i], b.seed[i], round(b.h[i] * 100), round(b.minh[i] * 100), round(b.base[i] * 100),
                      b.floors[i], len(ring), kind, self.front[i], len(tri), 1 if i in b.pois else 0])
            Pt.append(ring - (ox, oz))
            Tr.append(tri)
        if H:
            out["b_head"] = ("i", H)
            out["b_pts"] = ("f", np.round(np.vstack(Pt) * 64) / 64)
            out["b_tri"] = ("i", np.concatenate(Tr))
        k = self.i_tiles.get(key)
        if k:
            a = self.inst[k]
            a = np.column_stack((a[:, 0], np.round((a[:, 1] - ox) * 64) / 64, np.round((a[:, 2] - oz) * 64) / 64,
                                 np.round((a[:, 3] % (2 * math.pi)) * 64) / 64, np.round(a[:, 4]), np.round(a[:, 5] * 64) / 64))
            out["inst"] = ("f", a[np.argsort(a[:, 0], kind="stable")])
        k = self.s_tiles.get(key)
        if k:
            a = self.signals[k].copy()
            a[:, 0] -= ox
            a[:, 2] -= oz
            out["signal"] = ("f", a)
        k = self.p_tiles.get(key)
        if k:
            a = self.piers[k].copy()
            a[:, 0] -= ox
            a[:, 2] -= oz
            out["pier"] = ("f", np.round(a * 256) / 256)
        k = self.w_tiles.get(key)
        if k:
            a = self.wires[k].copy()
            a[:, [0, 3]] -= ox
            a[:, [2, 5]] -= oz
            out["wire"] = ("f", np.round(a * 128) / 128)
        k = self.d_tiles.get(key)
        if k:
            h, v = [], []
            for d in (self.deck_pieces[j] for j in k):
                e = self.net.edges[d["e"]]
                h.append([d["e"], len(d["p"]), e.cls, e.lf, e.lb, int(e.oneway), e.level, int(e.flat), int(e.internal),
                          round(d["w"] * 100), round(d["swl"] * 100), round(d["swr"] * 100), round(d["s0"] * 10)])
                v.append(np.column_stack((d["p"][:, 0] - ox, d["p"][:, 2], d["p"][:, 1] - oz, d["n"], d["g"], d["bar"])))
            out["deck_h"], out["deck_v"] = ("i", h), ("f", np.round(np.vstack(v) * 1024) / 1024)
        k = self.r_tiles.get(key)
        if k:
            h, v = [], []
            for p, dk in (self.rail_pieces[j] for j in k):
                h.append([len(p), int(dk)])
                v.append(np.column_stack((p[:, 0] - ox, p[:, 2], p[:, 1] - oz, p[:, 3])))
            out["rail_h"], out["rail_v"] = ("i", h), ("f", np.round(np.vstack(v) * 256) / 256)
        if key in self.sign_f:
            a = np.array(self.sign_f[key])
            a[:, 0] -= ox
            a[:, 2] -= oz
            out["sign"] = ("f", np.round(a * 256) / 256)
            out["sign_t"] = ("b", np.frombuffer("\n".join(self.sign_t[key]).encode(), np.uint8))
