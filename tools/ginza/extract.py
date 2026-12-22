#!/usr/bin/env python3
"""Cut the Ginza 4-chome slice out of the raw Overture layers and turn it into a street-aligned frame.

    python extract.py --raw /path/to/raw/tokyo --out site.json

Frame: metres, origin at the middle of the crossing, +x along Chuo-dori towards 3-chome (north-east),
+y to the north-west, +z up.
"""
import argparse
import json
import math

import numpy as np
import pyarrow.parquet as pq
import shapely
from shapely import wkb

LON, LAT = 139.76503, 35.671224          # middle of the crossing
KX, KY = 111320 * math.cos(math.radians(LAT)), 110950
DIR = np.array([0.6549, 0.7557])          # Chuo-dori, east/north
DIR /= np.hypot(*DIR)
R = np.array([DIR, [-DIR[1], DIR[0]]])
REACH = 430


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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    out = {"lon": LON, "lat": LAT, "north": math.degrees(math.atan2(DIR[0], DIR[1])), "buildings": [], "roads": [], "places": []}
    for b in near(a.raw, "building"):
        if b["is_underground"]:
            continue
        g = frame(wkb.loads(b["geometry"]))
        for p in getattr(g, "geoms", [g]):
            if p.area < 4:
                continue
            p = shapely.geometry.polygon.orient(p.simplify(0.05))
            out["buildings"].append({"name": title(b), "h": b["height"], "f": b["num_floors"],
                                     "ring": np.round(np.array(p.exterior.coords)[:-1], 2).tolist()})
    for s in near(a.raw, "segment"):
        if s["subtype"] == "road":
            c = np.array(frame(wkb.loads(s["geometry"])).coords)
            out["roads"].append({"name": title(s), "cls": s["class"], "sub": s["subclass"], "p": np.round(c, 2).tolist()})
    for p in near(a.raw, "place"):
        c = frame(wkb.loads(p["geometry"]))
        out["places"].append({"name": title(p), "cat": p["basic_category"], "conf": round(p["confidence"] or 0, 2),
                              "p": [round(c.x, 1), round(c.y, 1)]})
    json.dump(out, open(a.out, "w"), ensure_ascii=False, separators=(",", ":"))
    print(len(out["buildings"]), "buildings", len(out["roads"]), "roads", len(out["places"]), "places, north", round(out["north"], 2))


if __name__ == "__main__":
    main()
