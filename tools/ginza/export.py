"""Writes the slice for Unreal: glTF meshes, material table and the level description.

    python export.py --out DIR [--cache DIR] [--area mihama]

glTF files are y-up in metres (see `gl`); `probe.glb` lets the importer check how the axes arrive.
The level description stays in slice metres (x along the main road, y to the left, z up).
"""
import argparse
import hashlib
import json
import math
import os
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import area                                                              # noqa: E402
import assets                                                            # noqa: E402
from kit import Frame, Mesh                                              # noqa: E402
from materials import MAT                                                # noqa: E402

buildings, street, traffic = assets.buildings, assets.street, assets.traffic


def gl(v):
    """Slice (x forward, y left, z up) to glTF (right-handed, y up): x -> x, z -> y, y -> -z."""
    return np.c_[v[:, 0], v[:, 2], -v[:, 1]]


def local_uv(u, t, s, mats):
    """Texture coordinates near zero: Nanite keeps 14 bits, too few for hundreds of metres.

    Every connected piece moves by whole texture tiles, so patterns still run through."""
    n = len(u)
    e = np.vstack((t[:, :2], t[:, 1:]))
    _, c = connected_components(coo_matrix((np.ones(len(e), np.int8), (e[:, 0], e[:, 1])), (n, n)), directed=False)
    lo = np.full((c.max() + 1, 2), np.inf)
    np.minimum.at(lo, c, u)
    tile = np.ones(n)
    k = np.array([MAT.get(m, {}).get("scale", 1.0) or 1.0 for m in mats])
    tile[t.ravel()] = np.repeat(k[s], 3)
    first = np.full(c.max() + 1, 1.0)
    first[c] = tile
    return u - np.floor(lo / first[:, None])[c] * first[:, None][c]


def write(path, m, pivot=(0, 0, 0)):
    v, n, u, t, s = m.arrays()
    v = v - np.asarray(pivot, float)
    n = n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
    lit = [q in ("mirror", "rain", "scr_meter", "scr_nav", "scr_cluster", "scr_ad", "scr_sign") for q in m.mats]
    raw = u.copy()
    u = local_uv(u, t, s, m.mats)
    for i, q in enumerate(lit):                                          # displays keep their 0..1 coordinates
        if q:
            k = np.unique(t[s == i])
            u[k] = raw[k]
    buf, views, accs, prims, mats = bytearray(), [], [], [], []

    def put(a, target):
        while len(buf) % 4:
            buf.append(0)
        views.append(dict(buffer=0, byteOffset=len(buf), byteLength=a.nbytes, target=target))
        buf.extend(a.tobytes())
        return len(views) - 1
    for i, q in enumerate(m.mats):
        k = s == i
        if not k.any():
            continue
        used, inv = np.unique(t[k], return_inverse=True)
        p, w = gl(v[used]).astype(np.float32), gl(n[used]).astype(np.float32)
        b = len(accs)
        accs.append(dict(bufferView=put(p, 34962), componentType=5126, count=len(p), type="VEC3", min=p.min(0).tolist(), max=p.max(0).tolist()))
        accs.append(dict(bufferView=put(w, 34962), componentType=5126, count=len(w), type="VEC3"))
        accs.append(dict(bufferView=put(u[used].astype(np.float32), 34962), componentType=5126, count=len(w), type="VEC2"))
        accs.append(dict(bufferView=put(inv.astype(np.uint32).ravel(), 34963), componentType=5125, count=inv.size, type="SCALAR"))
        prims.append(dict(attributes=dict(POSITION=b, NORMAL=b + 1, TEXCOORD_0=b + 2), indices=b + 3, material=len(mats)))
        mats.append(dict(name=q, pbrMetallicRoughness=dict(baseColorFactor=[*MAT.get(q, {}).get("color", [1, 0, 1]), 1], metallicFactor=0)))
    while len(buf) % 4:
        buf.append(0)
    doc = dict(asset=dict(version="2.0", generator="tokyo-taxi"), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(name=m.name, mesh=0)],
               meshes=[dict(name=m.name, primitives=prims)], materials=mats, accessors=accs, bufferViews=views, buffers=[dict(byteLength=len(buf))])
    j = json.dumps(doc, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4)
    with open(path + ".tmp", "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 20 + len(j) + 8 + len(buf)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j)
        f.write(struct.pack("<II", len(buf), 0x004E4942))
        f.write(buf)
    os.replace(path + ".tmp", path)
    return dict(mesh=m.name, hash=hashlib.sha1(buf + j).hexdigest()[:12], tris=int(len(t)), min=np.round(v.min(0), 4).tolist(), max=np.round(v.max(0), 4).tolist(), mats=[q["name"] for q in mats])


def collision(site):
    """Coarse shapes for driving: road, footways with their kerb, and house walls."""
    g, w = Mesh("col_ground"), Mesh("col_walls")
    xs = np.r_[-420, np.linspace(-137, street.HX0 - 4, 14), street.HX0, street.HX1, np.linspace(street.HX1 + 4, 124, 14), 420]
    ys = np.linspace(-street.HALF, street.HALF, 9)
    A, B = np.meshgrid(xs, ys, indexing="ij")
    Z = np.vectorize(traffic.crown)(A, B)
    V = np.stack((A, B, Z), -1)
    g.quads(np.stack((V[:-1, :-1], V[1:, :-1], V[1:, 1:], V[:-1, 1:]), 2).reshape(-1, 4, 3), "asphalt")
    for y0, y1 in ((street.HALF, 420), (-420, -street.HALF)):
        g.quads(np.array([[[-420, y0, 0], [420, y0, 0], [420, y1, 0], [-420, y1, 0]]], float), "asphalt")
    I = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))
    for ring in street.BLOCKS.values():
        r = np.asarray(ring)
        g.poly(r, street.KERB, "kerb")
        a, b = r, np.roll(r, -1, 0)
        e = b - a
        o = np.c_[e[:, 1], -e[:, 0]] / np.maximum(np.hypot(*e.T), 1e-6)[:, None] * .05   # slightly sloped, kinder to the tyres
        z0, z1 = np.full((len(a), 1), -.05), np.full((len(a), 1), street.KERB)
        g.quads(np.stack((np.hstack((a + o, z0)), np.hstack((b + o, z0)), np.hstack((b, z1)), np.hstack((a, z1))), 1), "kerb")
    skip = buildings.prepare(site)["skip"]
    G = buildings.prepare(site)["G"]
    for i, q in enumerate(G):
        if q.area < 1 or (i in skip and i != 1044) or min(abs(q.bounds[0]), abs(q.bounds[2])) > 420:
            continue
        r = np.array(q.exterior.coords)[:-1]
        if np.sum(r[:, 0] * np.roll(r[:, 1], -1) - np.roll(r[:, 0], -1) * r[:, 1]) < 0:
            r = r[::-1]
        a, b, h = r, np.roll(r, -1, 0), np.full((len(r), 1), 14.0)
        w.quads(np.stack((np.hstack((a, h * 0)), np.hstack((b, h * 0)), np.hstack((b, h)), np.hstack((a, h))), 1), "concrete")
    for a, b, c, d, *_ in street.STAIRS:
        w.box(I, a, b, c, d, -.2, 1.2, "concrete", 0)
    return [g, w]


SEG = {0: "abcdef", 1: "bc", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgedc", 7: "abc", 8: "abcdefg", 9: "abfgcd"}


def displays():
    """Parts the game switches: meter digits (facing the driver) and the roof-front flag (facing the street)."""
    from cars_hd import C
    from facade import HEAVY
    from kit import put_text
    o = []
    w, h, t = .0125, .0215, .0036
    seg = dict(a=(-w / 2, w / 2, h, 1), d=(-w / 2, w / 2, -h, 1), g=(-w / 2, w / 2, 0, 1), b=(w / 2, h / 2, 0, 0), c=(w / 2, -h / 2, 0, 0), f=(-w / 2, h / 2, 0, 0), e=(-w / 2, -h / 2, 0, 0))
    f = Frame((0, 0, 0), (0, -1, 0))                                    # reads left to right for someone looking forward
    for k, on in SEG.items():
        m = Mesh(f"digit_{k}")
        for s in on:
            a, b, c, flat = seg[s]
            if flat:
                m.box(f, a + t * .7, b - t * .7, 0, .0012, c - t / 2, c + t / 2, "scr_digit", 0)
            else:
                m.box(f, a - t / 2, a + t / 2, 0, .0012, b - h / 2 + t * .7, b + h / 2 - t * .7, "scr_digit", 0)
        o.append(m)
    b = C.MODELS["jpntaxi"]()[0]
    x, y, z, tilt = b.sign
    c, s = math.cos(tilt), math.sin(tilt)
    f = Frame((x + .004 * c, y, z - .004 * s), (0, 1, 0), (s, 0, c), (c, 0, -s))
    for k, w in (("vacant", "空車"), ("hired", "賃走"), ("pay", "支払"), ("off", "回送")):
        m = Mesh(f"flag_{k}")
        put_text(m, f, w, HEAVY, .098, "scr_flag", depth=.0015)
        o.append(m)
    return o


def rain(n=5200, R=11.0, H=9.0):
    """Streaks around the camera. The material moves them; u = random phase, v = position along the streak."""
    r = np.random.default_rng(5)
    m = Mesh("rain")
    a, d = r.uniform(0, 2 * math.pi, n), R * np.sqrt(r.uniform(.004, 1, n))
    c = np.round(np.c_[d * np.cos(a), d * np.sin(a), r.uniform(0, H, n)] * 50) / 50       # on a 2 cm grid: the RAIN shader finds the middle of a streak by rounding
    p = np.floor(r.uniform(0, 1, n) * 2048) / 2048                             # exact in the half floats that texture coordinates are stored in
    w, l = r.uniform(.0009, .0018, n), .16 + .18 * np.modf(p * 7.13)[0]        # same length as in the RAIN shader
    t = np.c_[-np.sin(a), np.cos(a), np.zeros(n)] * w[:, None]
    up = np.array([0, 0, 1.0]) * l[:, None]
    q = np.stack((c - t, c + t, c + t + up, c - t + up), 1)
    uv = np.stack([np.c_[p, np.full(n, v)] for v in (0, 0, 1, 1)], 1)
    m.quads(q, "rain", uv)
    return m


def probe():
    """Asymmetric block: tells the importer script how glTF axes and units arrive."""
    m = Mesh("probe")
    m.box(Frame((0, 0, 0), (1, 0, 0), (0, 1, 0)), 0, 3, 0, 2, 0, 1, "probe", 0)
    return m


def one(a):
    path, out, kind = a
    ms, info = assets.load(path)
    r = []
    for m in ms:
        pivot = (0, 0, 0)
        if kind == "city" or (kind == "street" and m.name != "street") or (kind == "props" and m.name.startswith(("subway", "koban"))):
            v = m.V[0]
            pivot = tuple(float(q) for q in np.round([(v[:, 0].min() + v[:, 0].max()) / 2, (v[:, 1].min() + v[:, 1].max()) / 2, 0], 2))
        q = write(os.path.join(out, m.name + ".glb"), m, pivot)
        q.update(kind=kind, pivot=pivot, glass=m.name.endswith("_glass"))
        r.append(q)
    return r, info.get("spec")


def standing(cars):
    """Vehicles that never move: body, glass and wheels as plain instances."""
    spec, o = {c["id"]: c for c in cars}, []
    for i, x, y, yaw in getattr(traffic, "standing", list)():
        c, a = spec[i], math.radians(yaw)
        o.append(dict(prop=f"{i}_body", pos=[x, y, 0], yaw=yaw, scale=1))
        for sx in (1, -1):
            for sy in (1, -1):
                u, v = sx * c["wheelbase"] / 2, sy * c["track"] / 2
                o.append(dict(prop=f"{i}_wheel", pos=[round(x + u * math.cos(a) - v * math.sin(a), 3), round(y + u * math.sin(a) + v * math.cos(a), 3), c["tyre"]], yaw=yaw if sy > 0 else yaw + 180, scale=1))
    return o


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--out", required=True)
    a.add_argument("--cache")
    a.add_argument("--area", help="see area.py")
    a = a.parse_args()
    t = time.time()
    mesh = os.path.join(a.out, "meshes")
    os.makedirs(mesh, exist_ok=True)
    q = assets.ensure(a.cache or os.path.join(a.out, "cache"))
    man, cars = [], []
    with ProcessPoolExecutor(min(os.cpu_count(), 6)) as ex:
        for r, spec in ex.map(one, [(p, mesh, k) for k, _, p in q]):
            man += r
            if spec:
                cars.append(spec)
    site = json.load(open(area.SITE, encoding="utf-8"))
    for m in (*(street.collision(site) if hasattr(street, "collision") else collision(site)), probe(), *displays(), rain()):
        k = m.name.split("_")[0]
        man.append(dict(write(os.path.join(mesh, m.name + ".glb"), m), kind={"col": "collision", "probe": "probe"}.get(k, "part"), pivot=[0, 0, 0], glass=k == "rain"))
    keep = {m["mesh"] + ".glb" for m in man}
    if len(keep) < len(man):
        seen = [m["mesh"] for m in man]
        raise SystemExit(f"two meshes share a name and one overwrote the other: {sorted({n for n in seen if seen.count(n) > 1})}")
    for f in os.listdir(mesh):
        if f.endswith(".glb") and f not in keep:
            os.remove(os.path.join(mesh, f))
    local = assets.PIECES is not None                                     # these modules read the map again
    inst = [dict(prop=n, pos=[round(float(x), 3), round(float(y), 3), round(float(z[0]), 3) if z else street.KERB], yaw=round(float(yaw), 1), scale=round(float(s), 3)) for n, x, y, yaw, s, *z in (street.furniture(site) if local else street.furniture())]
    inst += standing(cars)
    heads = []
    for o in street.signals():
        d = dict(prop=o["prop"], pos=[round(o["x"], 3), round(o["y"], 3), round(o["z"], 3)], yaw=o["yaw"])
        (heads if "phase" in o else inst).append(dict(d, phase=o["phase"]) if "phase" in o else dict(d, scale=1))
    A = area.AREA
    level = dict(area=area.NAME, level=A["level"], title=A["title"], tariff=A["tariff"], night=A.get("night", []), offset=getattr(traffic, "OFFSETS", []), north=A["north"], latitude=A["lat"], longitude=A["lon"], kerb=street.KERB, meshes=man, instances=inst, signals=heads, cycle=street.CYCLE, lights=street.lights(site) if local else street.lights(), sights=getattr(street, "SIGHTS", []),
                 lanes=traffic.lanes(), parked=traffic.parked(), cars=cars)
    json.dump(level, open(os.path.join(a.out, "level.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    used = sorted({k for m in man for k in m["mats"]} | {"sig_off"})
    json.dump({k: MAT[k] for k in used if k in MAT}, open(os.path.join(a.out, "materials.json"), "w"), indent=1)
    miss = [k for k in used if k not in MAT and k != "probe"]
    size = sum(os.path.getsize(os.path.join(mesh, f)) for f in os.listdir(mesh)) / 1e6
    print(f"{len(man)} meshes, {sum(m['tris'] for m in man):,} triangles, {size:.0f} MB, {len(inst)} instances, {time.time() - t:.0f} s", *(["undefined materials:", *miss] if miss else []))


if __name__ == "__main__":
    main()
