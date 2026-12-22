#!/usr/bin/env python3
"""Compile downloaded map layers into game/data/maps/<region>.txpk

    python build.py --raw /path/to/raw --out ../../game/data/maps [--region tokyo]
"""
import argparse
import json
import multiprocessing as mp
import os
import time

import mapbox_earcut as earcut
import numpy as np
import shapely
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

import fetch
import pois as P
from buildings import Buildings
from geo import CELL, TILE, Projection, Terrain, at_dist, bearing, cut
from pack import block, compress, write_pack
from regions import REGIONS
from roads import (DECK, F_INTERNAL, F_LINK, F_ONEWAY, F_SIDEWALK, F_YELLOW, GROUND, MOTORWAY,
                   RESIDENTIAL, SECONDARY, UNCLASSIFIED, Network)
from tiles import Region, union

F_DECK, F_MAIN, F_FLAT = 32, 64, 128
_region = None


def _tile(k):
    return _region.tile(*k)


def main_component(net):
    r, c = [], []
    for e in net.edges:
        r.append(e.a)
        c.append(e.b)
        if not e.oneway:
            r.append(e.b)
            c.append(e.a)
    n = len(net.nodes)
    _, lab = connected_components(coo_matrix((np.ones(len(r)), (r, c)), shape=(n, n)), True, "strong")
    big = np.bincount(lab).argmax()
    return lab == big


def graph_block(net, main):
    ei, ef, pts, xw, xo = [], [], [], [], [0]
    n = 0
    for e in net.edges:
        fl = (F_ONEWAY * e.oneway | F_LINK * e.link | F_INTERNAL * e.internal | F_SIDEWALK * (e.sw > 0)
              | F_YELLOW * e.yellow | F_DECK * (e.kind == DECK) | F_FLAT * e.flat
              | F_MAIN * bool(main[e.a] and main[e.b]))
        ei.append([e.a, e.b, e.cls, fl, e.lf, e.lb, e.speed, e.name, e.ca, e.cb, e.stop_a, e.stop_b,
                   e.ga, e.gb, e.mv_a, e.mv_b, n, len(e.p)])
        ef.append([e.w, e.sw, e.ta, e.tb, e.sa, e.sb, e.gap, e.length])
        q = e.p[:, [0, 2, 1]]
        pts.append(q)
        n += len(q)
        xw.extend(e.xw)
        xo.append(len(xw))
    j = net.junctions
    nd = np.array(net.nodes)[:, [0, 2, 1]]
    return block({
        "node": ("f", np.round(nd * 256) / 256), "ei": ("i", ei), "ef": ("f", np.round(np.array(ef) * 64) / 64),
        "pt": ("f", np.round(np.vstack(pts) * 128) / 128), "xw": ("f", xw), "xo": ("i", xo),
        "ji": ("i", [[int(a["signal"]), int(a["big"])] for a in j]),
        "jf": ("f", [[*a["c"], a["r"]] for a in j]),
        "names": ("b", np.frombuffer("\n".join(net.names).encode(), np.uint8)),
    })


def snap(net, main, x, z, reach, ok):
    i = net.nearest_edge((x, z), reach, lambda e: ok(e) and main[e.a] and main[e.b] and not e.internal
                         and e.kind == GROUND and e.length > 22)
    if i is None:
        return None
    e = net.edges[i]
    s = float(np.clip(net.elines[i].project(shapely.Point(x, z)), min(e.ta + 7, e.length / 2),
                      max(e.length - e.tb - 9, e.length / 2)))
    c = at_dist(e.p, [s])[0]
    h = bearing(cut(e.p[:, :2], max(0, s - 3), min(e.length, s + 3)))
    side = (x - c[0]) * np.sin(h) - (z - c[1]) * np.cos(h)
    fwd = bool(e.oneway or side >= 0)
    return {"e": i, "s": round(s, 1), "f": int(fwd)}


def map_background(region):
    """Coarse water and green areas for the navigation map."""
    out = {}
    for nm in ("water", "grass"):
        g = getattr(region, nm)
        g = shapely.make_valid(shapely.simplify(union(g), 4.0)) if len(g) else shapely.Polygon()
        V, I, n = [], [], 0
        for q in shapely.get_parts(g):
            if q.geom_type != "Polygon" or q.area < (400 if nm == "water" else 1500):
                continue
            rings = [shapely.get_coordinates(r)[:-1] for r in (q.exterior, *q.interiors)]
            v = np.vstack(rings)
            V.append(v)
            I.append(earcut.triangulate_float64(v, np.cumsum([len(r) for r in rings]).astype(np.uint32)).astype(int) + n)
            n += len(v)
        if V:
            out[nm + "_v"], out[nm + "_i"] = ("f", np.round(np.vstack(V))), ("i", np.concatenate(I))
    return block(out)


def far_block(region):
    """Tall buildings only, as oriented boxes, for the distant skyline."""
    b = region.bld
    rows = []
    for i in np.flatnonzero(b.h > 21):
        r = shapely.minimum_rotated_rectangle(b.geom[i])
        q = shapely.get_coordinates(shapely.orient_polygons(r).exterior)
        if len(q) != 5:
            continue
        k = float(np.sqrt(np.clip(b.area[i] / max(r.area, 1), 0.3, 1)))
        c = q[:4].mean(0)
        q = c + (q[:4] - c) * k
        ix, iz = (c[0] - region.proj.x0) // TILE, (c[1] - region.proj.z0) // TILE
        rows.append([ix, iz, *q.ravel(), b.base[i] + b.minh[i], b.base[i] + b.h[i], b.style[i], b.seed[i], b.floors[i]])
    a = np.array(rows)
    a = a[np.lexsort((a[:, 0], a[:, 1]))]
    return block({"far": ("f", np.round(a * 16) / 16)})


def build(rid, raw, out):
    global _region
    t0 = time.time()
    cfg = REGIONS[rid]
    folder = os.path.join(raw, rid)
    proj = Projection(cfg["bbox"])
    terrain = Terrain(proj, folder)
    poi = P.load(folder, proj)
    bld = Buildings(folder, proj, terrain, poi)
    print(f"[{rid}] {proj.nx}x{proj.nz} tiles, {len(bld.geom)} buildings  {time.time() - t0:.0f}s", flush=True)
    net = Network(folder, proj, terrain, bld.geom)
    print(f"[{rid}] network {time.time() - t0:.0f}s", flush=True)
    region = _region = Region(folder, proj, terrain, net, bld, poi, cfg)
    region.index()
    print(f"[{rid}] region {time.time() - t0:.0f}s", flush=True)
    main = main_component(net)
    st = P.stations(folder, proj, poi)
    half = (proj.nx * TILE / 2 - 60, proj.nz * TILE / 2 - 60)
    dest = []
    for d in P.destinations(poi, st):
        if abs(d["x"]) > half[0] or abs(d["z"]) > half[1]:
            continue
        s = snap(net, main, d["x"], d["z"], 90, lambda e: MOTORWAY < e.cls <= RESIDENTIAL)
        if s:
            dest.append({"n": d["n"], "k": d["k"], "a": d["a"], **s})
    stands = []
    for n, x, z in st:
        s = snap(net, main, x, z, 130, lambda e: MOTORWAY < e.cls <= UNCLASSIFIED and e.length > 45 and e.w > 5)
        if s and all(o["e"] != s["e"] for o in stands):
            stands.append({"n": n, **s})
    gx, gz = proj.fwd([cfg["garage"]])[0]
    garage = snap(net, main, gx, gz, 400, lambda e: MOTORWAY < e.cls <= UNCLASSIFIED and e.length > 60)
    keys = [(ix, iz) for iz in range(proj.nz) for ix in range(proj.nx)]
    with mp.get_context("fork").Pool() as pool:
        blobs = {k: (n, c) for k, n, c in pool.imap_unordered(_tile, keys, chunksize=12)}
    for nm, b in (("graph", graph_block(net, main)), ("mapbg", map_background(region)), ("far", far_block(region)),
                  ("terrain", block({"h": ("f", terrain.h)}))):
        blobs[nm] = (len(b), compress(b))
    meta = {"region": rid, "name": cfg["name"], "sub": cfg["sub"], "fare": cfg["fare"], "plate": cfg["plate"],
            "origin": [proj.lon0, proj.lat0], "scale": [proj.kx, proj.kz], "tile": TILE, "cell": CELL,
            "x0": proj.x0, "z0": proj.z0, "nx": proj.nx, "nz": proj.nz, "gx": terrain.gx, "gz": terrain.gz,
            "garage": {"n": cfg["garage_name"], **garage}, "stands": stands, "dest": dest,
            "landmarks": bld.landmarks, "source": f"Overture Maps {fetch.RELEASE} (© OpenStreetMap contributors), "
                                                  "Copernicus DEM GLO-30"}
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, rid + ".txpk")
    n = write_pack(path, meta, blobs)
    raw_n = sum(v[0] for v in blobs.values())
    print(f"[{rid}] {n / 1e6:.1f} MB ({raw_n / 1e6:.0f} MB raw)  dest {len(dest)}  stands {len(stands)}"
          f"  main nodes {main.mean():.3f}  {time.time() - t0:.0f}s", flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--region", choices=REGIONS)
    a = ap.parse_args()
    for r in ([a.region] if a.region else REGIONS):
        build(r, a.raw, a.out)
