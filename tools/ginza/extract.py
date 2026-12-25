#!/usr/bin/env python3
"""Cut one area out of the raw Overture layers (tools/mapgen/fetch.py) and turn it into its street-aligned frame.

    python extract.py --raw /path/to/raw/tokyo --out site.json
    python extract.py --area mihama --raw /path/to/raw/chiba --out ../mihama/site.json

Frame: see area.py; for Ginza +x runs along Chuo-dori towards 3-chome (north-east) and +y to the north-west.
"""
import argparse
import json
import math

import numpy as np
import pyarrow.parquet as pq
import shapely
from shapely import wkb

from area import AREA

LON, LAT = AREA["lon"], AREA["lat"]       # middle of the crossing
KX, KY = 111320 * math.cos(math.radians(LAT)), 110950
DIR = np.array(AREA["dir"])               # main road, east/north
DIR /= np.hypot(*DIR)
R = np.array([DIR, [-DIR[1], DIR[0]]])
REACH = AREA["reach"]
BOX = shapely.box(*AREA["box"]) if "box" in AREA else None        # everything inside it, and only towers beyond


def frame(g):
    return shapely.transform(g, lambda c: (R @ np.c_[(c[:, 0] - LON) * KX, (c[:, 1] - LAT) * KY].T).T)


def near(raw, name):
    t = pq.read_table(f"{raw}/{name}.parquet")
    b = t["bbox"].combine_chunks()
    x0, x1, y0, y1 = (b.field(k).to_numpy() for k in ("xmin", "xmax", "ymin", "ymax"))
    rx, ry = REACH / KX, REACH / KY
    return t.filter((x1 > LON - rx) & (x0 < LON + rx) & (y1 > LAT - ry) & (y0 < LAT + ry)).to_pylist()


def title(o):
    return (o.get("names") or {}).get("primary") or ""


def parts(g):
    return [p for p in getattr(g, "geoms", [g]) if not p.is_empty]


def pts(c):
    return np.round(np.asarray(c)[:, :2], 2).tolist()


def level(s):
    """Highest level of a road or track: 1 = on a deck or a viaduct."""
    return max([r["value"] or 0 for r in s["level_rules"] or []], default=0)


def more(raw, out):
    """Layers of the areas with a box: tracks, footbridges, planting, water, signals and stops."""
    out.update(rail=[], decks=[], green=[], water=[], points=[])
    for s in near(raw, "segment"):
        g = frame(wkb.loads(s["geometry"]))
        if not g.intersects(BOX):
            continue
        for p in parts(g.intersection(BOX)):
            if p.geom_type != "LineString":
                continue
            if s["subtype"] == "rail":
                out["rail"].append(dict(name=title(s), lv=level(s), p=pts(p.coords)))
            elif s["class"] in ("footway", "steps", "path", "pedestrian") and level(s) > 0:
                out["decks"].append(dict(cls=s["class"], lv=level(s), p=pts(p.coords)))
    for layer, key, want in (("land_use", "green", ("park", "grass", "garden", "recreation_ground", "flowerbed")), ("land", "green", ("forest", "wood", "grass", "scrub", "shrub")), ("water", "water", None)):
        for r in near(raw, layer):
            g = wkb.loads(r["geometry"])
            if g.geom_type not in ("Polygon", "MultiPolygon") or (want and r["class"] not in want):
                continue
            for p in parts(shapely.make_valid(frame(g)).intersection(BOX)):
                if p.geom_type == "Polygon" and p.area > 12:
                    out[key].append(dict(cls=r["class"], ring=pts(p.simplify(.1).exterior.coords)[:-1], holes=[pts(h.coords)[:-1] for h in p.simplify(.1).interiors]))
    for r in near(raw, "infrastructure"):
        g = wkb.loads(r["geometry"])
        if g.geom_type == "Point" and r["class"] in ("traffic_signals", "crossing", "bus_stop") and frame(g).intersects(BOX):
            c = frame(g)
            out["points"].append(dict(cls=r["class"], name=title(r), p=[round(c.x, 1), round(c.y, 1)]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--area")
    a = ap.parse_args()
    out = {"lon": LON, "lat": LAT, "north": math.degrees(math.atan2(DIR[0], DIR[1])), "buildings": [], "roads": [], "places": []}
    for b in near(a.raw, "building"):
        if b["is_underground"]:
            continue
        g = frame(wkb.loads(b["geometry"]))
        for p in getattr(g, "geoms", [g]):
            if p.area < 4:
                continue
            if BOX is not None and not p.intersects(BOX) and ((b["height"] or 0) < 45 and (b["num_floors"] or 0) < 13):
                continue
            p = shapely.geometry.polygon.orient(p.simplify(0.05))
            q = {"name": title(b), "h": b["height"], "f": b["num_floors"], "ring": np.round(np.array(p.exterior.coords)[:-1], 2).tolist()}
            if BOX is not None:
                q["cls"] = b["class"]
            out["buildings"].append(q)
    for s in near(a.raw, "segment"):
        if s["subtype"] == "road":
            g = frame(wkb.loads(s["geometry"]))
            if BOX is not None and not g.intersects(BOX):
                continue
            q = {"name": title(s), "cls": s["class"], "sub": s["subclass"], "p": np.round(np.array(g.coords), 2).tolist()}
            if BOX is not None:
                q["lv"] = level(s)
                q["one"] = any(r["access_type"] == "denied" and (r["when"] or {}).get("heading") == "backward" for r in s["access_restrictions"] or [])
            out["roads"].append(q)
    for p in near(a.raw, "place"):
        c = frame(wkb.loads(p["geometry"]))
        if BOX is not None and not c.intersects(BOX):
            continue
        out["places"].append({"name": title(p), "cat": p["basic_category"], "conf": round(p["confidence"] or 0, 2),
                              "p": [round(c.x, 1), round(c.y, 1)]})
    if BOX is not None:
        more(a.raw, out)
    json.dump(out, open(a.out, "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
    print(len(out["buildings"]), "buildings", len(out["roads"]), "roads", len(out["places"]), "places, north", round(out["north"], 2))


if __name__ == "__main__":
    main()
