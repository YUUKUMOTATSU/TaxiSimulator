"""Turns raw road centre lines into a drivable network: carriageway widths, lane
counts, elevated decks, junction clusters, signals, stop lines and crossings."""
import heapq
import math
from collections import Counter, defaultdict

import numpy as np
import pyarrow.parquet as pq
import shapely
from shapely import STRtree

from geo import at_dist, bearing, cumlen, cut, densify, normals, offset

CLASSES = ["motorway", "trunk", "primary", "secondary", "tertiary",
           "unclassified", "residential", "living_street", "service"]
CID = {c: i for i, c in enumerate(CLASSES)}
MOTORWAY, TRUNK, PRIMARY, SECONDARY, TERTIARY, UNCLASSIFIED, RESIDENTIAL, LIVING, SERVICE = range(9)

GROUND, DECK, TUNNEL = 0, 1, 2
F_ONEWAY, F_LINK, F_INTERNAL, F_SIDEWALK, F_YELLOW = 1, 2, 4, 8, 16

DEFAULT_SPEED = [60, 60, 50, 50, 40, 30, 30, 20, 20]
SIDEWALK = [0, 4.0, 3.8, 3.2, 2.2, 0, 0, 0, 0]
LANE_W = 3.1


class Edge:
    __slots__ = ("a", "b", "p", "cls", "oneway", "link", "kind", "level", "speed", "name",
                 "lf", "lb", "w", "sw", "ta", "tb", "internal", "yellow", "stop_a", "stop_b",
                 "xw", "ca", "cb", "motor_only", "given_w", "flat", "approach",
                 "opp", "gap", "sa", "sb", "ga", "gb", "mv_a", "mv_b")

    def __init__(self, **k):
        self.lf = self.lb = 0
        self.w = self.sw = self.ta = self.tb = 0.0
        self.internal = self.yellow = False
        self.stop_a = self.stop_b = 0  # 0 none, 1 signal, 2 stop sign
        self.xw = []
        self.ca = self.cb = -1
        self.given_w = None
        self.flat = self.approach = False
        self.opp, self.gap = 32.0, 32.0
        self.sa = self.sb = 0.0
        self.ga = self.gb = -1
        self.mv_a = self.mv_b = 0
        for a, v in k.items():
            setattr(self, a, v)

    @property
    def length(self):
        return cumlen(self.p)[-1]


def _intervals(rules, key="value"):
    return [((r["between"] or [0.0, 1.0]), r[key]) for r in (rules or [])]


def _value_at(iv, t, default=None):
    for (a, b), v in iv:
        if a <= t <= b:
            return v
    return default


def _car_denied(restrictions):
    denied = False
    for r in restrictions or []:
        w = r["when"] or {}
        if w.get("heading") or w.get("during") or w.get("vehicle"):
            continue
        mode = w.get("mode")
        rec = w.get("recognized")
        cars = mode is None or any(m in ("car", "motor_vehicle", "vehicle") for m in mode)
        if r["access_type"] == "denied" and cars and not rec:
            denied = True
        if r["access_type"] in ("allowed", "designated") and cars:
            denied = False
    return denied


def _oneway(restrictions):
    f = b = False
    for r in restrictions or []:
        w = r["when"] or {}
        if r["access_type"] != "denied" or w.get("during"):
            continue
        mode = w.get("mode")
        if mode is not None and not any(m in ("car", "motor_vehicle", "vehicle") for m in mode):
            continue
        if w.get("heading") == "backward":
            b = True
        elif w.get("heading") == "forward":
            f = True
    return 1 if b and not f else (-1 if f and not b else 0)


class Network:
    def __init__(self, raw, proj, terrain, buildings):
        self.proj, self.terrain = proj, terrain
        self.edges, self.visual, self.rails, self.crosswalks = [], [], [], []
        self.nodes = []            # [x, z, y]
        self.names = [""]
        self._load(raw)
        self._widths(buildings)
        self._merge()
        self._smooth_lanes()
        self._split_approaches()
        self._junctions(raw)
        self._elevations()

    # ---------------------------------------------------------------- loading
    def _load(self, raw):
        rows = pq.read_table(raw + "/segment.parquet", columns=[
            "id", "names", "subtype", "class", "subclass", "connectors", "road_flags", "rail_flags",
            "width_rules", "level_rules", "access_restrictions", "speed_limits", "geometry"]).to_pylist()
        keep = []
        use = Counter()
        for r in rows:
            g = shapely.from_wkb(r["geometry"])
            r["p"] = self.proj.fwd(shapely.get_coordinates(g))
            if r["subtype"] == "rail":
                if r["class"] in ("standard_gauge", "narrow_gauge", "light_rail", "tram", "monorail", "unknown"):
                    self._rail(r)
                continue
            if r["subtype"] != "road":
                continue
            if r["class"] == "footway" and r["subclass"] == "crosswalk":
                if not any(v == "is_tunnel" for g in (r["road_flags"] or []) for v in g["values"]):
                    self.crosswalks.append(r["p"])
                continue
            if r["class"] not in CID or r["subclass"] in ("driveway", "parking_aisle"):
                continue
            flags = {v for g in (r["road_flags"] or []) for v in g["values"]}
            if "is_under_construction" in flags or "is_abandoned" in flags or "is_indoor" in flags:
                continue
            if _car_denied(r["access_restrictions"]):
                continue
            keep.append(r)
            if r["class"] != "service":
                for c in r["connectors"]:
                    use[c["connector_id"]] += 1
        name_ids = {"": 0}
        node_ids = {}

        def node(key, xz):
            if key not in node_ids:
                node_ids[key] = len(self.nodes)
                self.nodes.append([xz[0], xz[1], 0.0])
            return node_ids[key]

        for r in keep:
            p, cl = r["p"], cumlen(r["p"])
            if cl[-1] < 0.3:
                continue
            cls = CID[r["class"]]
            lv, fl = _intervals(r["level_rules"]), _intervals(r["road_flags"], "values")
            nm = (r["names"] or {}).get("primary") or ""
            if nm not in name_ids:
                name_ids[nm] = len(self.names)
                self.names.append(nm)
            sp = [s["max_speed"]["value"] for s in (r["speed_limits"] or []) if s["max_speed"]]
            wd = [w["value"] for w in (r["width_rules"] or [])]
            ow = _oneway(r["access_restrictions"])
            is_link = r["subclass"] == "link"
            cuts = {0.0: None, 1.0: None}
            if cls != SERVICE:
                for c in r["connectors"]:
                    if use[c["connector_id"]] > 1 or c["at"] in (0.0, 1.0):
                        cuts[c["at"]] = c["connector_id"]
            for (a, b), _ in lv + fl:
                cuts.setdefault(a, None)
                cuts.setdefault(b, None)
            ts = sorted(cuts)
            for t0, t1 in zip(ts[:-1], ts[1:]):
                q = cut(p, t0 * cl[-1], t1 * cl[-1])
                if q is None:
                    continue
                m = (t0 + t1) / 2
                level = _value_at(lv, m, 0)
                f = set()
                for (a, b), v in fl:
                    if a <= m <= b:
                        f |= set(v)
                kind = GROUND
                if "is_tunnel" in f or level < 0:
                    kind = TUNNEL
                elif "is_bridge" in f or level > 0:
                    kind = DECK
                if kind == TUNNEL:
                    continue
                if ow == -1:
                    q = q[::-1]
                e = Edge(p=q, cls=cls, oneway=ow != 0, link=is_link, kind=kind,
                         level=max(level, 1) if kind == DECK else 0,
                         speed=int(sp[0]) if sp else 0, name=name_ids[nm], a=-1, b=-1,
                         motor_only=cls == MOTORWAY)
                e.given_w = float(np.median(wd)) if wd else None
                if cls == SERVICE:
                    e.w = 3.4
                    self.visual.append(e)
                    continue
                k0 = cuts[t0] or (r["id"], t0)
                k1 = cuts[t1] or (r["id"], t1)
                if ow == -1:
                    k0, k1 = k1, k0
                e.a, e.b = node(k0, q[0]), node(k1, q[-1])
                if e.a == e.b and e.length < 5:
                    continue
                self.edges.append(e)
        print(f"  edges {len(self.edges)}  nodes {len(self.nodes)}  service {len(self.visual)}")

    def _rail(self, r):
        p, cl = r["p"], cumlen(r["p"])
        lv = _intervals(r["level_rules"])
        fl = _intervals(r["rail_flags"], "values")
        ts = sorted({0.0, 1.0} | {t for (a, b), _ in lv + fl for t in (a, b)})
        for t0, t1 in zip(ts[:-1], ts[1:]):
            q = cut(p, t0 * cl[-1], t1 * cl[-1])
            if q is None:
                continue
            m = (t0 + t1) / 2
            level = _value_at(lv, m, 0)
            f = {v for (a, b), vs in fl if a <= m <= b for v in vs}
            if "is_tunnel" in f or level < 0 or "is_abandoned" in f or "is_disused" in f:
                continue
            self.rails.append({"p": densify(q, 12.0), "deck": "is_bridge" in f or level > 0,
                               "level": max(1, level) if ("is_bridge" in f or level > 0) else 0,
                               "key": (tuple(np.round(q[0], 1)), tuple(np.round(q[-1], 1)))})

    # ----------------------------------------------------------------- widths
    def _widths(self, buildings):
        """Carriageway width from the real gap between building fronts."""
        tree = STRtree(buildings)
        main = [e for e in self.edges]
        rays, owner, side = [], [], []
        R = 32.0
        for i, e in enumerate(main):
            L = e.length
            for f in ((0.5,) if L < 40 else (0.2, 0.4, 0.6, 0.8)):
                c = at_dist(e.p, [f * L])[0]
                h = bearing(cut(e.p, max(0, f * L - 3), min(L, f * L + 3)))
                n = (math.sin(h), -math.cos(h))
                for s in (1, -1):
                    rays.append([(c[0], c[1]), (c[0] + s * n[0] * R, c[1] + s * n[1] * R)])
                    owner.append(i)
                    side.append(s)
        rays = shapely.linestrings(np.array(rays))
        dist = np.full(len(rays), R)
        ri, bi = tree.query(rays, predicate="intersects")
        org = shapely.points(shapely.get_coordinates(rays)[::2])
        d = shapely.distance(org[ri], shapely.intersection(rays[ri], buildings[bi]))
        np.minimum.at(dist, ri, d)
        # opposite carriageway of dual roads
        lines = np.array([shapely.LineString(e.p) for e in main])
        ltree = STRtree(lines)
        owner, side = np.array(owner), np.array(side)
        opp = np.full(len(rays), R)
        ri, li = ltree.query(rays, predicate="intersects")
        ok = np.array([main[l].oneway and main[o].oneway and l != o and main[l].cls == main[o].cls
                       and main[l].kind == main[o].kind for l, o in zip(li, owner[ri])], bool)
        ri, li = ri[ok], li[ok]
        d = shapely.distance(org[ri], shapely.intersection(rays[ri], lines[li]))
        far = d > 2.5
        np.minimum.at(opp, ri[far], d[far])
        L, Rr, O = {}, {}, {}
        order = np.argsort(owner, kind="stable")
        for idx in np.split(order, np.flatnonzero(np.diff(owner[order])) + 1):
            i = owner[idx[0]]
            l, r = idx[side[idx] == 1], idx[side[idx] == -1]
            L[i], Rr[i] = float(np.median(dist[l])), float(np.median(dist[r]))
            O[i] = float(np.median(opp[r]))
        for i, e in enumerate(main):
            self._assign_width(e, L.get(i, 32), Rr.get(i, 32), O.get(i, 32))

    @staticmethod
    def _assign_width(e, cl, cr, opp):
        c = e.cls
        e.opp = opp
        row = cl + cr
        if c == MOTORWAY:
            n = 1 if e.link else 2
            e.lf, e.w = n, n * 3.25 + 1.5
            if not e.oneway:
                e.lf, e.lb, e.w = 1, 1, 8.0
        elif e.oneway:
            hi = {TRUNK: 4, PRIMARY: 4, SECONDARY: 3, TERTIARY: 2}.get(c, 1)
            lo = 1
            if e.link:
                hi = 2
            if c <= TERTIARY:
                need = 1.8 if c == TERTIARY else 2.6
                room = 2 * min(cl - need, opp / 2 if opp < 30 else 99)
                if opp >= 30:
                    room = min(room, row - 2 * need)
                # a dual carriageway almost always has at least two lanes
                if c <= SECONDARY and not e.link:
                    lo = 2 if opp < 30 else 1
                n = int(np.clip(math.floor(room / LANE_W), lo, hi if row < 60 else min(hi, 3)))
                e.lf, e.w = n, n * LANE_W + (1.0 if n > 1 else 1.4)
            else:
                e.lf, e.w = 1, float(np.clip(row - 0.8, 3.4, 5.2))
        else:
            if c <= SECONDARY:
                # suburban plots are set back from the street, so ask for more room
                # than the lanes strictly need before widening beyond one per side
                n = 2
                if row > (19.5 if c <= PRIMARY else 23.0) and (row < 50 or c <= PRIMARY):
                    n = 4
                if c == TRUNK and 33 < row < 60:
                    n = 6
                e.lf = e.lb = n // 2
                e.w = n * LANE_W + 1.0
            elif c == TERTIARY:
                e.lf = e.lb = 1
                e.w = float(np.clip(row - 2 * 1.4, 5.6, 7.2))
            else:
                e.lf = e.lb = 1
                e.w = float(np.clip(row - 0.8, 3.6, 5.8 if c == UNCLASSIFIED else 5.2))
        if e.given_w and c >= TERTIARY and 2.5 < e.given_w < 12:
            e.w = max(e.given_w, 3.2)
        side_room = (cl if e.oneway else row / 2) - e.w / 2
        e.sw = float(np.clip(side_room, 0, SIDEWALK[c]))
        if e.sw < 1.0:
            e.sw = 0.0 if c > SECONDARY else 1.5
        if e.motor_only:
            e.sw = 0.0
        if not e.speed:
            e.speed = 40 if e.link and c == MOTORWAY else DEFAULT_SPEED[c]

    # ------------------------------------------------------- topology cleanup
    def _merge(self):
        """Join edges through degree-2 nodes when nothing changes there."""
        inc = defaultdict(list)
        for i, e in enumerate(self.edges):
            inc[e.a].append(i)
            inc[e.b].append(i)
        dead = set()

        def same(a, b):
            return (a.cls == b.cls and a.oneway == b.oneway and a.link == b.link and a.kind == b.kind
                    and a.level == b.level and a.name == b.name)

        for n in list(inc):
            if len(inc[n]) != 2 or inc[n][0] == inc[n][1]:
                continue
            i, j = inc[n]
            a, b = self.edges[i], self.edges[j]
            if not same(a, b) or a.length + b.length > 900:
                continue
            if a.oneway:
                if a.a == n and b.b == n:
                    i, j, a, b = j, i, b, a
                if not (a.b == n and b.a == n):
                    continue
                qa, qb = a.p, b.p
            else:
                qa = a.p if a.b == n else a.p[::-1]
                qb = b.p if b.a == n else b.p[::-1]
            other_a = a.a if a.b == n else a.b
            other_b = b.b if b.a == n else b.a
            if other_a == other_b:
                continue
            la, lb = a.length, b.length
            big = a if la >= lb else b
            a.p = np.vstack((qa, qb[1:]))
            a.a, a.b = other_a, other_b
            a.lf, a.lb, a.speed = big.lf, big.lb, big.speed
            a.w = big.w if a.cls <= SECONDARY else (a.w * la + b.w * lb) / (la + lb)
            a.sw = (a.sw * la + b.sw * lb) / (la + lb)
            dead.add(j)
            inc[n] = []
            inc[other_b] = [i if k == j else k for k in inc[other_b]]
        self.edges = [e for i, e in enumerate(self.edges) if i not in dead]
        # drop tiny spurs, isolated fragments and compact node ids
        parent = list(range(len(self.nodes)))

        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        for e in self.edges:
            parent[find(e.a)] = find(e.b)
        size = Counter()
        for e in self.edges:
            size[find(e.a)] += e.length
        self.edges = [e for e in self.edges if size[find(e.a)] > 400 or e.kind == DECK]
        self._compact()
        print(f"  merged to {len(self.edges)} edges / {len(self.nodes)} nodes")

    def _compact(self):
        used = sorted({n for e in self.edges for n in (e.a, e.b)})
        m = {o: i for i, o in enumerate(used)}
        self.nodes = [self.nodes[o] for o in used]
        for e in self.edges:
            e.a, e.b = m[e.a], m[e.b]
        self.inc = defaultdict(list)
        for i, e in enumerate(self.edges):
            self.inc[e.a].append((i, False))
            self.inc[e.b].append((i, True))

    def _smooth_lanes(self):
        """Length-weighted vote so the same street keeps the same lane count."""
        for _ in range(3):
            new = []
            for e in self.edges:
                if e.cls > SECONDARY or e.cls == MOTORWAY:
                    new.append(None)
                    continue
                v = Counter({(e.lf, e.lb): e.length})
                for n in (e.a, e.b):
                    for j, _ in self.inc[n]:
                        o = self.edges[j]
                        if o is not e and o.cls == e.cls and o.name == e.name and o.oneway == e.oneway:
                            v[(o.lf, o.lb)] += min(o.length, 250)
                new.append(v.most_common(1)[0][0])
            for e, v in zip(self.edges, new):
                if v:
                    e.lf, e.lb = v
                    e.w = (e.lf + e.lb) * LANE_W + (1.0 if e.lf + e.lb > 1 else 1.4)
        for e in self.edges:
            e.gap = max(0.0, e.opp - e.w) if e.oneway and e.opp < 30 else 32.0
            e.yellow = (not e.oneway and e.lf == 1 and e.cls in (TRUNK, PRIMARY, SECONDARY))

    # --------------------------------------------------------------- junctions
    def _junctions(self, raw):
        self._trims()
        N = len(self.nodes)
        parent = list(range(N))

        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        deg = [len(self.inc[n]) for n in range(N)]
        big = [any(self.edges[j].cls <= TERTIARY and self.edges[j].cls != MOTORWAY
                   for j, _ in self.inc[n]) and deg[n] >= 3 for n in range(N)]
        for e in self.edges:
            if e.cls != MOTORWAY and big[e.a] and big[e.b]:
                if e.length < (34 if e.cls <= SECONDARY else 22):
                    parent[find(e.a)] = find(e.b)
        # signals from the map
        inf = pq.read_table(raw + "/infrastructure.parquet", columns=["class", "geometry"]).to_pylist()
        sig, stop, cross = [], [], []
        for r in inf:
            if r["class"] in ("traffic_signals", "stop", "crossing"):
                g = shapely.from_wkb(r["geometry"])
                if g.geom_type == "Point":
                    q = self.proj.fwd([[g.x, g.y]])[0]
                    {"traffic_signals": sig, "stop": stop, "crossing": cross}[r["class"]].append(q)
        nodes = np.array(self.nodes)[:, :2]
        cid = {}
        self.junctions = []
        members = defaultdict(list)
        for n in range(N):
            if deg[n] >= 3:
                members[find(n)].append(n)
        for k, ms in members.items():
            c = nodes[ms].mean(axis=0)
            r = float(np.hypot(*(nodes[ms] - c).T).max())
            for n in ms:
                cid[n] = len(self.junctions)
            self.junctions.append({"nodes": ms, "c": c, "r": r, "signal": False,
                                   "big": any(big[n] for n in ms)})
        jt = STRtree(shapely.points(np.array([j["c"] for j in self.junctions])))
        for q in sig:
            best, bd = None, 1e9
            for i in jt.query(shapely.Point(q).buffer(75)):
                j = self.junctions[i]
                if not j["big"]:
                    continue
                d = min(np.hypot(*(nodes[n] - q)) for n in j["nodes"])
                if d < bd:
                    best, bd = j, d
            if best is not None and bd < 38:
                best["signal"] = True
        for e in self.edges:
            e.ca, e.cb = cid.get(e.a, -1), cid.get(e.b, -1)
            e.internal = e.ca >= 0 and e.ca == e.cb and e.length < 45
        # give-way control
        lines = [shapely.LineString(e.p) for e in self.edges]
        self.etree = STRtree(lines)
        self.elines = lines
        for q in stop:
            i = self.nearest_edge(q, 6.0)
            if i is None:
                continue
            e = self.edges[i]
            s = lines[i].project(shapely.Point(q))
            L = lines[i].length
            if L - s <= s and e.cb >= 0 and L - s < 30:
                e.stop_b = 2
            elif e.ca >= 0 and s < 30 and not e.oneway:
                e.stop_a = 2
        for e in self.edges:
            if e.internal or e.cls == MOTORWAY:
                continue
            if e.cb >= 0 and self.junctions[e.cb]["signal"]:
                e.stop_b = 1
            if e.ca >= 0 and self.junctions[e.ca]["signal"] and not e.oneway:
                e.stop_a = 1
            # unmarked minor approach to a bigger road: treat as stop
            for end, c in (("stop_b", e.cb), ("stop_a", e.ca)):
                if c < 0 or getattr(e, end) or e.cls < UNCLASSIFIED or (end == "stop_a" and e.oneway):
                    continue
                if self.junctions[c]["big"]:
                    setattr(e, end, 2)
        self._place_crosswalks(cross)
        print(f"  junctions {len(self.junctions)}  signalised {sum(j['signal'] for j in self.junctions)}"
              f"  crosswalks {sum(len(e.xw) for e in self.edges)}")

    def nearest_edge(self, q, dmax, ok=lambda e: True):
        pt = shapely.Point(q)
        c = [(self.elines[i].distance(pt), i) for i in self.etree.query(pt.buffer(dmax))
             if ok(self.edges[i])]
        c = [x for x in c if x[0] <= dmax]
        return min(c)[1] if c else None

    def _trims(self):
        """How far each edge end reaches into its junction."""
        for n, inc in self.inc.items():
            if len(inc) < 2:
                continue
            br = [bearing(self.edges[i].p[::-1] if end else self.edges[i].p) for i, end in inc]
            for (i, end), h in zip(inc, br):
                e = self.edges[i]
                t = 0.0
                for (j, _), g in zip(inc, br):
                    if (j, _) == (i, end) or len(inc) < 3:
                        continue
                    o = self.edges[j]
                    th = abs((g - h + math.pi) % (2 * math.pi) - math.pi)
                    if th > math.radians(150) or th < math.radians(12):
                        continue
                    t = max(t, (o.w / 2 + e.w / 2 * math.cos(th)) / math.sin(th))
                t = min(t + (1.5 if t > 0 else 0), 26.0, e.length * 0.45)
                if end:
                    e.tb = max(0.0, t)
                else:
                    e.ta = max(0.0, t)

    def _place_crosswalks(self, points):
        """Real crossings as (arc position, half width) on the edge they span."""
        def add(i, s):
            e = self.edges[i]
            if e.cls == MOTORWAY or e.kind == TUNNEL or not (1.5 < s < e.length - 1.5):
                return
            if all(abs(s - o) > 9 for o in e.xw):
                e.xw.append(float(s))
        for p in self.crosswalks:
            ln = shapely.LineString(p)
            for i in self.etree.query(ln, predicate="intersects"):
                x = ln.intersection(self.elines[i])
                if x.geom_type != "Point":
                    x = x.centroid
                add(i, self.elines[i].project(x))
        for q in points:
            i = self.nearest_edge(q, 1.0, lambda e: e.cls <= TERTIARY)
            if i is not None:
                add(i, self.elines[i].project(shapely.Point(q)))
        for e in self.edges:
            # crossings that sit inside the junction area are pushed to its rim
            L = e.length
            out = []
            for s in e.xw:
                if not e.internal:
                    if s < e.ta + 3.2:
                        s = e.ta + 3.2
                    elif s > L - e.tb - 3.2:
                        s = L - e.tb - 3.2
                if 2 < s < L - 2 and all(abs(s - o) > 9 for o in out):
                    out.append(s)
            e.xw = sorted(out)

    # -------------------------------------------------------------- elevations
    def _split_approaches(self):
        """Mark canal bridges as flat and cut out the ramps leading to flyovers."""
        self._mark_flat_decks()
        deck_nodes = {n for e in self.edges if e.kind == DECK and not e.flat for n in (e.a, e.b)}
        for i in range(len(self.edges)):
            e = self.edges[i]
            if e.kind != GROUND:
                continue
            reach = 150.0 if e.cls == MOTORWAY else 55.0
            for end in (True, False):
                n = e.b if end else e.a
                if n not in deck_nodes or len(self.inc[n]) != 2:
                    continue
                L = e.length
                if L < reach + 15:
                    e.approach = True
                    continue
                s = L - reach if end else reach
                m = len(self.nodes)
                q = at_dist(e.p, [s])[0]
                self.nodes.append([q[0], q[1], 0.0])
                r = Edge(**{k: getattr(e, k) for k in Edge.__slots__})
                r.xw, r.approach = [], True
                if end:
                    e.p, r.p = cut(e.p, 0, s), cut(e.p, s, L)
                    r.a, r.b, e.b = m, e.b, m
                else:
                    r.p, e.p = cut(e.p, 0, s), cut(e.p, s, L)
                    r.a, r.b, e.a = e.a, m, m
                self.edges.append(r)
        self._compact()

    def _mark_flat_decks(self):
        lines = [shapely.LineString(e.p[:, :2]) for e in self.edges]
        tree = STRtree(lines)
        rail = [shapely.LineString(r["p"]) for r in self.rails if not r["deck"]]
        rtree = STRtree(rail) if rail else None
        for i, e in enumerate(self.edges):
            if e.kind != DECK or e.cls == MOTORWAY:
                continue
            hit = rtree is not None and len(rtree.query(lines[i], predicate="intersects")) > 0
            for j in tree.query(lines[i], predicate="intersects"):
                o = self.edges[j]
                if j != i and not (o.kind == DECK and o.level >= e.level) \
                        and not ({o.a, o.b} & {e.a, e.b}):
                    hit = True
            e.flat = not hit

    def _elevations(self):
        """Deck heights above the terrain with bounded ramp gradients.

        Every vertex at ground level is a zero; decks climb away from those at
        the maximum gradient until they reach the clearance for their level."""
        tgt, adj = [], defaultdict(list)
        vid, nv, fixed = [], {}, set()

        def vnode(n):
            if n not in nv:
                nv[n] = len(tgt)
                tgt.append(1e9)
            return nv[n]
        for e in self.edges:
            e.p = densify(e.p[:, :2], 10.0 if e.kind == DECK or e.approach else 24.0)
            ids = [vnode(e.a)] + [len(tgt) + k for k in range(len(e.p) - 2)]
            tgt.extend([1e9] * (len(e.p) - 2))
            ids.append(vnode(e.b))
            vid.append(ids)
            if e.kind == DECK:
                if e.cls == MOTORWAY:
                    t = 9.0 + 6.5 * (min(e.level, 4) - 1)
                elif e.flat:
                    t = 0.35
                else:
                    t = 5.9 + 5.5 * (min(e.level, 3) - 1)
                for v in ids:
                    tgt[v] = min(tgt[v], t)
            elif not e.approach:
                fixed.update(ids)
            g = 0.055 if e.cls == MOTORWAY and not e.link else 0.08
            cl = cumlen(e.p)
            for k in range(1, len(ids)):
                d = float(cl[k] - cl[k - 1])
                adj[ids[k]].append((ids[k - 1], d, d * g))
                adj[ids[k - 1]].append((ids[k], d, d * g))
        off = np.array(tgt)
        off[off > 1e8] = 7.0            # approaches; also decks cut at the border
        off[list(fixed)] = 0.0
        heap = [(o, i) for i, o in enumerate(off)]
        heapq.heapify(heap)
        while heap:                     # lower envelope with bounded slope
            o, v = heapq.heappop(heap)
            if o > off[v] + 1e-9:
                continue
            for u, _, w in adj[v]:
                if o + w < off[u] - 1e-6:
                    off[u] = o + w
                    heapq.heappush(heap, (off[u], u))
        free = [v for v in range(len(tgt)) if v not in fixed and adj[v]]
        wt = {v: (np.array([u for u, _, _ in adj[v]]),
                  np.array([1 / max(d, 0.3) for _, d, _ in adj[v]])) for v in free}
        for _ in range(6):
            nxt = off.copy()
            for v in free:
                u, w = wt[v]
                nxt[v] = 0.5 * off[v] + 0.5 * float(off[u] @ w / w.sum())
            off = nxt
        for e, ids in zip(self.edges, vid):
            y = self.terrain.height(e.p[:, 0], e.p[:, 1]) + off[ids]
            if e.flat:
                y = np.maximum(y, np.interp(cumlen(e.p), [0, e.length], [y[0], y[-1]]))
            e.p = np.column_stack((e.p[:, 0], e.p[:, 1], y))
            if e.kind == GROUND and off[ids].max() > 0.1:
                e.kind, e.level = DECK, 0      # raised approach: retaining-wall ramp
        for n in range(len(self.nodes)):
            j, end = self.inc[n][0]
            self.nodes[n][2] = float(self.edges[j].p[-1 if end else 0][2])
        for e in self.visual:
            q = densify(e.p[:, :2], 24)
            e.p = np.column_stack((q, self.terrain.height(q[:, 0], q[:, 1])))
        self._rail_heights()

    def _rail_heights(self):
        ends = defaultdict(list)
        for i, r in enumerate(self.rails):
            for k, key in enumerate(r["key"]):
                ends[key].append((i, k))
        H = [6.8 + 6.0 * (r["level"] - 1) if r["deck"] else 0.0 for r in self.rails]
        val = {}
        for key, v in ends.items():
            val[key] = float(np.mean([H[i] for i, _ in v]))
        for i, r in enumerate(self.rails):
            p = r["p"]
            cl = cumlen(p)
            a, b = val[r["key"][0]], val[r["key"][1]]
            g = 0.035
            da = np.maximum(0, np.abs(a - H[i]) - cl * g) * np.sign(a - H[i])
            db = np.maximum(0, np.abs(b - H[i]) - (cl[-1] - cl) * g) * np.sign(b - H[i])
            o = H[i] + da + db
            y = self.terrain.height(p[:, 0], p[:, 1]) + np.maximum(o, 0)
            r["off"] = np.maximum(o, 0)
            r["p"] = np.column_stack((p, y))
            r["deck"] = bool(r["off"].max() > 0.6)
