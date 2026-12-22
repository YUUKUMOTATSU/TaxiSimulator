"""Footprints to styled building records."""
import math
from collections import defaultdict

import mapbox_earcut as earcut
import numpy as np
import pyarrow.parquet as pq
import shapely
from shapely import STRtree

HOUSE, APARTMENT, ZAKKYO, OFFICE, TOWER, INDUSTRIAL, PUBLIC, TEMPLE, PODIUM = range(9)

CLASS_STYLE = {
    "house": HOUSE, "detached": HOUSE, "semidetached_house": HOUSE, "hut": HOUSE, "terrace": HOUSE,
    "apartments": APARTMENT, "residential": APARTMENT, "dormitory": APARTMENT,
    "commercial": ZAKKYO, "retail": ZAKKYO, "office": OFFICE, "hotel": OFFICE,
    "warehouse": INDUSTRIAL, "industrial": INDUSTRIAL, "parking": INDUSTRIAL, "garage": INDUSTRIAL,
    "garages": INDUSTRIAL, "hangar": INDUSTRIAL, "school": PUBLIC, "university": PUBLIC,
    "college": PUBLIC, "kindergarten": PUBLIC, "hospital": PUBLIC, "public": PUBLIC,
    "government": OFFICE, "library": PUBLIC, "train_station": PODIUM, "temple": TEMPLE,
    "shrine": TEMPLE, "post_office": PUBLIC, "transportation": PODIUM,
}
SKIP_CLASS = {"roof", "carport", "greenhouse", "shelter", "toilets", "bridge_structure", "ger", "tent"}
# modelled by hand in the game (tools/blender or procedural), so not extruded
LANDMARKS = {"東京タワー": "tokyo_tower", "東京スカイツリー": "skytree"}


class Buildings:
    def __init__(self, raw, proj, terrain, pois):
        self.landmarks = []
        self._load(raw, proj, terrain, pois)

    def _load(self, raw, proj, terrain, pois):
        cols = ["id", "names", "height", "min_height", "is_underground", "num_floors", "min_floor",
                "subtype", "class", "roof_shape", "geometry"]
        rows = pq.read_table(raw + "/building.parquet", columns=cols + ["has_parts"]).to_pylist()
        try:
            parts = pq.read_table(raw + "/building_part.parquet", columns=[
                "building_id", "height", "min_height", "is_underground", "num_floors", "min_floor",
                "roof_shape", "geometry"]).to_pylist()
        except FileNotFoundError:
            parts = []
        by_parent = defaultdict(list)
        for p in parts:
            by_parent[p["building_id"]].append(p)
        out = []
        for r in rows:
            nm = (r["names"] or {}).get("primary") or ""
            g = shapely.from_wkb(r["geometry"])
            if nm in LANDMARKS and (r["height"] or 0) > 100:
                c = proj.fwd([[g.centroid.x, g.centroid.y]])[0]
                self.landmarks.append({"id": LANDMARKS[nm], "x": float(c[0]), "z": float(c[1]),
                                       "height": float(r["height"])})
                continue
            if r["is_underground"] or r["class"] in SKIP_CLASS:
                continue
            ps = [p for p in by_parent.get(r["id"], []) if not p["is_underground"]
                  and (p["height"] or p["num_floors"])]
            area = shapely.area(shapely.union_all([shapely.from_wkb(p["geometry"]) for p in ps])) if ps else 0
            if ps and area > 0.6 * g.area:
                for p in ps:
                    p.update({"class": r["class"], "subtype": r["subtype"], "names": r["names"]})
                    out.append((p, shapely.from_wkb(p["geometry"])))
            else:
                out.append((r, g))
        rec, geo = [], []
        for r, g in out:
            for q in getattr(g, "geoms", [g]):
                if q.geom_type == "Polygon":
                    rec.append(r)
                    geo.append(shapely.Polygon(q.exterior))
        geo = shapely.transform(np.array(geo), proj.fwd)
        geo = shapely.simplify(geo, 0.35)
        ok = shapely.is_valid(geo) & (shapely.area(geo) > 14)
        self.geom = shapely.orient_polygons(geo[ok])
        rec = [r for r, o in zip(rec, ok) if o]
        self.tree = STRtree(self.geom)
        self._attributes(rec, terrain, pois)

    def _attributes(self, rec, terrain, pois):
        n = len(rec)
        c = shapely.centroid(self.geom)
        self.cx, self.cz = shapely.get_x(c), shapely.get_y(c)
        area = shapely.area(self.geom)
        above = np.maximum(terrain.above_ground(self.cx, self.cz), 0)
        self.pois = defaultdict(list)
        pts = shapely.points(pois["xz"])
        pi, bi = self.tree.query(pts, predicate="dwithin", distance=4.0)
        seen = set()
        for p, b in zip(pi, bi):
            if p not in seen:
                seen.add(p)
                self.pois[b].append(int(p))
        rng = np.random.default_rng(7)
        u = rng.random((n, 4))
        self.style = np.zeros(n, int)
        self.h = np.zeros(n)
        self.minh = np.zeros(n)
        self.floors = np.zeros(n, int)
        self.names = []
        for i, r in enumerate(rec):
            k = len(self.pois.get(i, ()))
            a = area[i]
            fl, h = r["num_floors"], r["height"]
            st = CLASS_STYLE.get(r["class"])
            if h is None and fl is None:
                est = above[i] * 1.25
                if a < 130:
                    f = 2 + (u[i, 0] < 0.35) + (min(6, k * 1.2) if k else 0) * u[i, 1]
                    if k and est > 12:
                        f = max(f, min(est, 32) / 3.4 * (0.7 + 0.5 * u[i, 1]))
                    if st == HOUSE:
                        f = 2 + (u[i, 0] < 0.25)
                elif a < 450:
                    f = np.clip(max(est, 7) / 3.3 * (0.75 + 0.6 * u[i, 1]), 2, 13)
                else:
                    f = np.clip(max(est, 8) / 3.7 * (0.85 + 0.35 * u[i, 1]), 2, 24)
                fl = int(round(f))
            if fl is None:
                fl = max(1, int(round(h / (3.0 if h < 40 else 3.7))))
            fl = max(1, int(fl))
            if st is None:
                if k >= 2 or (k == 1 and fl >= 3):
                    st = ZAKKYO if a < 700 else OFFICE
                elif a < 140 and fl <= 3:
                    st = HOUSE
                elif fl <= 2 and a > 600:
                    st = INDUSTRIAL
                elif a > 900 and fl >= 7:
                    st = OFFICE
                elif a < 320 and fl >= 4 and u[i, 2] < 0.45:
                    st = ZAKKYO
                else:
                    st = APARTMENT
            if h is None:
                h = fl * {HOUSE: 2.9, APARTMENT: 3.0, ZAKKYO: 3.4, OFFICE: 4.0}.get(st, 3.8) + 0.8
            if h > 75 and st in (OFFICE, ZAKKYO, PUBLIC, PODIUM):
                st = TOWER
            if st == HOUSE and (h > 13 or a > 320):
                st = APARTMENT
            self.style[i], self.h[i], self.floors[i] = st, h, fl
            self.minh[i] = r["min_height"] or 0.0
            self.names.append((r["names"] or {}).get("primary") or "")
        self.area = area
        self.seed = rng.integers(0, 256, n)
        # base: lowest ground under the footprint so nothing floats on slopes
        self.base = np.zeros(n)
        for i, g in enumerate(self.geom):
            q = shapely.get_coordinates(g)
            self.base[i] = terrain.height(q[:, 0], q[:, 1]).min()

    def drop(self, mask):
        keep = ~mask
        m = np.cumsum(keep) - 1
        self.pois = {int(m[b]): v for b, v in self.pois.items() if keep[b]}
        for k in ("geom", "cx", "cz", "style", "h", "minh", "floors", "area", "seed", "base"):
            setattr(self, k, getattr(self, k)[keep])
        self.names = [x for x, o in zip(self.names, keep) if o]
        self.tree = STRtree(self.geom)

    def roof(self, i):
        """(roof kind, footprint ring). Small rectangular houses get a pitched roof."""
        g = self.geom[i]
        ring = shapely.get_coordinates(g.exterior)[:-1]
        if self.style[i] in (HOUSE, TEMPLE) and self.minh[i] == 0:
            r = shapely.minimum_rotated_rectangle(g)
            if r.geom_type == "Polygon" and g.area > 0.82 * r.area and self.seed[i] < 215:
                q = shapely.get_coordinates(shapely.orient_polygons(r).exterior)[:-1]
                kind = 2 if self.style[i] == TEMPLE or self.seed[i] % 2 else 1
                return kind, q
        return 0, ring

    @staticmethod
    def triangulate(ring):
        return earcut.triangulate_float64(ring, np.array([len(ring)], np.uint32)).astype(int)
