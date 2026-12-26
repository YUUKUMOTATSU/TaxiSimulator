"""Drawing on frames, implicit solids and cutting of surfaces: what the parts of the school's car are made with."""
import math
import os
import sys

import numpy as np
import shapely
from shapely.geometry import LineString, Point, box

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [os.path.join(HERE, "..", "ginza"), os.path.join(HERE, "..", "vehicles")]
from carlib import mesh_sdf, rpoly                                       # noqa: E402
from kit import Frame                                                    # noqa: E402


def facing(x, y, z, lean=0.0, side=0.0):
    """Frame of a panel that looks at the driver: s to the right, z up along the panel, d towards the seat. side: turned towards the driver's side."""
    up = np.array([math.sin(lean), 0, math.cos(lean)])
    t = np.array([math.sin(side), -math.cos(side), 0.0])
    t = t - up * (t @ up)
    return Frame((x, y, z), t, None, up)


def stamp(m, f, geom, mat, depth=.0008, d=0.0):
    """A drawing (shapely, metres, x to the right, y up) raised on a panel."""
    import mapbox_earcut as earcut
    for g in shapely.get_parts(geom):
        if g.geom_type != "Polygon" or g.area < 1e-10:
            continue
        g = shapely.geometry.polygon.orient(g)
        rings = [np.array(r.coords)[:-1] for r in (g.exterior, *g.interiors)]
        v = np.vstack(rings)
        t = np.array(earcut.triangulate_float64(v, np.cumsum([len(r) for r in rings]).astype(np.uint32))).reshape(-1, 3).astype(int)
        p = f.p(np.c_[v[:, 0], np.full(len(v), d + depth), v[:, 1]])
        c = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]) @ f.n
        t[c < 0] = t[c < 0][:, ::-1]
        m.add(p, np.tile(f.n, (len(p), 1)), t, mat)
        for r in rings:
            a, b = r, np.roll(r, -1, 0)
            q = np.stack([f.p(np.c_[k[:, 0], np.full(len(k), h), k[:, 1]]) for k, h in ((a, d), (b, d), (b, d + depth), (a, d + depth))], 1)
            e = b - a
            n = f.v(np.c_[e[:, 1], np.zeros(len(e)), -e[:, 0]] / np.maximum(np.hypot(*e.T), 1e-9)[:, None])
            flip = np.einsum("ij,ij->i", np.cross(q[:, 1] - q[:, 0], q[:, 3] - q[:, 0]), n) < 0
            q[flip] = q[flip][:, ::-1]
            m.quads(q, mat, None, np.repeat(n[:, None], 4, 1))


def pane(m, f, geom, mat, mirrored=False):
    """Flat glass with texture coordinates 0..1 over its box, v downwards. mirrored: u runs from right to left, as the camera behind a mirror sees it."""
    g = shapely.geometry.polygon.orient(geom)
    v = np.array(g.exterior.coords)[:-1]
    x0, y0, x1, y1 = g.bounds
    c = np.array([(x0 + x1) / 2, (y0 + y1) / 2])
    v = np.vstack((c, v))
    u = np.c_[(v[:, 0] - x0) / (x1 - x0), (y1 - v[:, 1]) / (y1 - y0)]
    if mirrored:
        u[:, 0] = 1 - u[:, 0]
    k = np.arange(1, len(v))
    t = np.c_[np.zeros(len(k), int), k, np.roll(k, -1)]
    p = f.p(np.c_[v[:, 0], np.zeros(len(v)), v[:, 1]])
    if np.cross(p[t[0, 1]] - p[t[0, 0]], p[t[0, 2]] - p[t[0, 0]]) @ f.n < 0:
        t = t[:, ::-1]
    m.add(p, np.tile(f.n, (len(p), 1)), t, mat, u)


def solid(m, mat, f, lo, hi, step=.01, target=None):
    v, n, t = mesh_sdf(f, lo, hi, step, target)
    m.add(v, n, t, mat)


def local(m, f, mat, fn, lo, hi, step=.006, target=None):
    """Implicit solid drawn in the coordinates of a frame (s, d, z)."""
    v, n, t = mesh_sdf(fn, lo, hi, step, target)
    v, n = f.p(v), f.v(n)
    if np.dot(np.cross(f.t, f.n), f.up) < 0:
        t = t[:, ::-1]
    m.add(v, n, t, mat)


def slab(s, z, d, half, r, d0=0.0):
    """Turn a flat distance (already evaluated in s, z) into a plate of thickness 2 half with rounded edges."""
    a, b = s + r, np.abs(d - d0) - half + r
    return np.sqrt(np.maximum(a, 0) ** 2 + np.maximum(b, 0) ** 2) + np.minimum(np.maximum(a, b), 0) - r


def seg2(s, z, a, b, ra, rb):
    """Distance to a tapering bar from a to b in the plane."""
    dx, dz = b[0] - a[0], b[1] - a[1]
    h = np.clip(((s - a[0]) * dx + (z - a[1]) * dz) / (dx * dx + dz * dz), 0, 1)
    return np.hypot(s - a[0] - dx * h, z - a[1] - dz * h) - (ra + (rb - ra) * h)


def rrect(w, h, r, x=0.0, y=0.0):
    return box(x - w / 2 + r, y - h / 2 + r, x + w / 2 - r, y + h / 2 - r).buffer(r, quad_segs=6)


def ring(r, w, x=0.0, y=0.0, a0=None, a1=None):
    """Circle line, or an arc in degrees clockwise from the top."""
    if a0 is None:
        return Point(x, y).buffer(r + w / 2, quad_segs=24).difference(Point(x, y).buffer(r - w / 2, quad_segs=24))
    a = np.radians(np.linspace(a0, a1, max(3, int(abs(a1 - a0) / 4))))
    return LineString(np.c_[x + r * np.sin(a), y + r * np.cos(a)]).buffer(w / 2, cap_style="flat")


def root(f, make, a, b, n=36):
    """Where f changes its sign between the parameters a (outside) and b (inside), for many points at once."""
    lo, hi = a, b
    for _ in range(n):
        mid = (lo + hi) / 2
        out = f(*make(mid)) > 0
        lo, hi = np.where(out, mid, lo), np.where(out, hi, mid)
    return (lo + hi) / 2


def clip(v, n, t, g):
    """The part of a surface where g (one value per vertex) is negative, cut along g = 0; returns the other part as well."""
    pos = g[t] > 0
    k = pos.sum(1)
    keep, drop = [t[k == 0]], [t[k == 3]]
    V, N, base = [v], [n], len(v)
    for one, pick in ((1, pos), (2, ~pos)):
        q = t[k == one]
        if not len(q):
            continue
        i = pick[k == one].argmax(1)                                     # the corner that is alone on its side
        a, b, c = (q[np.arange(len(q)), (i + j) % 3] for j in range(3))
        cuts = []
        for e in (b, c):
            w = (g[a] / (g[a] - g[e]))[:, None]
            V.append(v[a] + (v[e] - v[a]) * w)
            N.append(n[a] + (n[e] - n[a]) * w)
            cuts.append(np.arange(base, base + len(q)))
            base += len(q)
        ab, ac = cuts
        (drop if one == 1 else keep).append(np.c_[a, ab, ac])
        (keep if one == 1 else drop).extend((np.c_[ab, b, c], np.c_[ab, c, ac]))
    return np.vstack(V), np.vstack(N), np.vstack(keep), np.vstack(drop)


def dense(pts, r, grow=0.0, step=.02):
    """Outline with rounded corners as many points."""
    e = rpoly(pts, r).buffer(grow).exterior
    return np.array([e.interpolate(k).coords[0] for k in np.arange(0, e.length, step)])


def rebuilt(m):
    """The mesh as (material, vertices, normals, coordinates, triangles), and emptied, to be filled again."""
    v, n, u, t, s = m.arrays()
    old = [(mat, v, n, u, t[s == i]) for i, mat in enumerate(m.mats)]
    m.__init__(m.name)
    return old


def put(m, mat, v, n, u, t):
    if len(t):
        q, i = np.unique(t, return_inverse=True)
        m.add(v[q], n[q], i.reshape(-1, 3), mat, None if u is None else u[q])
