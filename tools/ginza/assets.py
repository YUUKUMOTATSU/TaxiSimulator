"""Builds every mesh of the slice in parallel and keeps the result on disk.

    python assets.py --cache DIR [--area mihama]            build what is missing or out of date
"""
import argparse
import hashlib
import json
import multiprocessing as mp
import os
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import area                                                              # noqa: E402
import cars_hd                                                           # noqa: E402
from facade import rng_of                                                # noqa: E402
from kit import Mesh                                                     # noqa: E402

buildings, street, traffic = (area.module(n) for n in ("buildings", "street", "traffic"))
OWN = {k: os.path.join(area.AREA["folder"], area.AREA[k] + ".py") for k in ("buildings", "street")}
SRC = {"city": ("kit.py", "facade.py", "buildings.py", area.SITE), "street": ("kit.py", "facade.py", "street.py", area.SITE),
       "props": ("kit.py", "facade.py", "street.py"), "car": ("kit.py", "cars_hd.py", "../vehicles/cars.py", "../vehicles/carlib.py")}
if area.NAME != "ginza":                                                 # the other areas borrow parts from these modules and add their own
    SRC = {"city": (*SRC["city"], OWN["buildings"], OWN["street"]), "street": (*SRC["street"], OWN["street"]), "props": (*SRC["props"], OWN["street"]), "car": SRC["car"]}
# model, paint, number plate, company; the first one is the player's
CARS = [("jpntaxi", "car_indigo", ("品川 500", "あ", "39-48"), "東都"), ("jpntaxi", "car_black", ("練馬 500", "え", "27-16"), "山手"), ("comfort", "car_yellow", ("足立 500", "い", "12-85"), "朝日"),
        ("crown", "car_black", ("品川 300", "あ", "81-20"), "銀星"), ("alphard", "car_white", ("品川 330", "さ", "52-07"), "東都"), ("alphard", "car_black", ("世田谷 330", "す", "70-01"), "東都"),
        ("prius", "car_silver", ("練馬 301", "た", "44-19"), ""), ("compact", "car_red", ("足立 502", "ね", "63-30"), ""), ("kei", "car_white", ("品川 581", "と", "15-92"), ""),
        ("hiace", "car_white", ("足立 400", "な", "28-74"), ""), ("bus", "car_green", ("品川 200", "か", "19-05"), ""), ("truck", "car_blue", ("足立 100", "は", "36-61"), "")]
CARS = getattr(traffic, "CARS", CARS)
PIECES = getattr(street, "PIECES", None)                                 # functions of a street module that comes in several parts


def stamp(kind):
    h = hashlib.sha1()
    for f in SRC[kind]:
        h.update(open(os.path.join(HERE, f), "rb").read())
    return h.hexdigest()[:12]


def save(path, meshes, info):
    d = {}
    for i, m in enumerate(meshes):
        v, n, u, t, s = m.arrays()
        d.update({f"v{i}": v.astype(np.float32), f"n{i}": n.astype(np.float32), f"u{i}": u.astype(np.float32), f"t{i}": t.astype(np.int32), f"s{i}": s.astype(np.int16)})
    info["meshes"] = [dict(name=m.name, mats=m.mats, tris=int(sum(len(t) for t in m.T))) for m in meshes]
    np.savez(path + ".tmp.npz", info=json.dumps(info, ensure_ascii=False), **d)
    os.replace(path + ".tmp.npz", path)


def load(path):
    z = np.load(path)
    info = json.loads(str(z["info"]))
    o = []
    for i, q in enumerate(info["meshes"]):
        m = Mesh(q["name"])
        m.mats, m.V, m.N, m.U, m.T, m.S = q["mats"], [z[f"v{i}"]], [z[f"n{i}"]], [z[f"u{i}"]], [z[f"t{i}"].astype(int)], [z[f"s{i}"]]
        m.n = len(m.V[0])
        o.append(m)
    return o, info


_site = None


def work(job):
    global _site
    kind, key, path = job
    t = time.time()
    if _site is None:
        _site = json.load(open(area.SITE, encoding="utf-8"))
    out = []
    if kind == "city":
        for P, k in buildings.build(_site, set(key)):
            out += [(P.m, k), (P.g, k)]
    elif kind == "street":
        if PIECES:
            for P in getattr(street, key)(_site):
                out += [(P.m, "street"), (P.g, "street")]
        else:
            out = [(street.ground(_site, rng_of("street")).m, "street")]
    elif kind == "props":
        for P in street.props():
            out += [(P.m, "prop"), (P.g, "prop")]
    else:
        name, paint, text, company = CARS[key]
        M, spec = cars_hd.build(name, paint, **cars_hd.DETAIL["player" if key == 0 else "traffic"], text=text, company=company)
        if key:                                                         # traffic: body and glass, wheels apart
            a, g = cars_hd.assemble({k: m for k, m in M.items() if k != "wheel"}, spec)
            M = {"body": a, "body_glass": g, "wheel": M["wheel"]}
        for k, m in M.items():
            m.name = f"car{key:02d}_{k}"
            out.append((m, "car"))
        save(path, [m for m, _ in out if m.n], dict(kind=kind, spec=dict(spec, id=f"car{key:02d}", paint=paint)))
        return path, time.time() - t, sum(m.n for m, _ in out)
    save(path, [m for m, _ in out if m.n], dict(kind=kind, tags=[k for m, k in out if m.n]))
    return path, time.time() - t, sum(m.n for m, _ in out)


def plan(cache, cars=True):
    site = json.load(open(area.SITE, encoding="utf-8"))
    own, rest = buildings.jobs(site)
    q = [("city", [i], f"b{i:04d}") for i in own]
    blocks = {}
    for i in rest:                                                      # whole blocks so that merged meshes stay together
        c = np.array(site["buildings"][i]["ring"]).mean(0)
        blocks.setdefault((int(c[0] // 120), int(c[1] // 120)), []).append(i)
    q += [("city", v, f"far_{a}_{b}") for (a, b), v in blocks.items()]
    q += [("street", k, f"street_{k}") for k in PIECES] if PIECES else [("street", 0, "street")]
    q += [("props", 0, "props")]
    if cars:
        q += [("car", i, f"car{i:02d}") for i in range(len(CARS))]
    st = {k: stamp(k) for k in SRC}
    return [(k, key, os.path.join(cache, f"{n}.{st[k]}.npz")) for k, key, n in q]


def ensure(cache, cars=True, procs=None):
    os.makedirs(cache, exist_ok=True)
    q = plan(cache, cars)
    todo = [j for j in q if not os.path.exists(j[2])]
    if todo:
        todo.sort(key=lambda j: {"car": 0, "street": 1, "props": 1, "city": 2 if len(j[1] if isinstance(j[1], list) else [0]) == 1 else 3}[j[0]])
        t = time.time()
        with mp.Pool(procs or min(os.cpu_count(), 8)) as pool:
            for i, (p, dt, n) in enumerate(pool.imap_unordered(work, todo)):
                if dt > 12 or i % 40 == 39:
                    print(f"{i + 1}/{len(todo)} {os.path.basename(p).split('.')[0]} {n:,} vertices {dt:.0f} s", flush=True)
        print(f"built {len(todo)} files in {time.time() - t:.0f} s", flush=True)
        keep = {j[2] for j in q}
        for f in os.listdir(cache):                                     # older versions of the same files
            p = os.path.join(cache, f)
            if f.endswith(".npz") and p not in keep and (cars or not f.startswith("car")):
                os.remove(p)
    return q


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--cache", required=True)
    a.add_argument("--no-cars", action="store_true")
    a.add_argument("--area", help="see area.py")
    a = a.parse_args()
    ensure(a.cache, not a.no_cars)
