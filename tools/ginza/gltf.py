"""One mesh to one binary glTF file, the way the importer scripts in Unreal expect it."""
import hashlib
import json
import os
import struct

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

from kit import Frame, Mesh
from materials import MAT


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
    lit = [q in ("rain", "scr_meter", "scr_nav", "scr_cluster", "scr_ad", "scr_sign") or q.startswith("mirror") for q in m.mats]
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


def probe():
    """Asymmetric block: tells the importer script how glTF axes and units arrive."""
    m = Mesh("probe")
    m.box(Frame((0, 0, 0), (1, 0, 0), (0, 1, 0)), 0, 3, 0, 2, 0, 1, "probe", 0)
    return m
