"""Mesh kit for the Ginza slice: everything is built from numpy arrays, in metres, z up.

Boxes carry a small chamfer whose shading normals are those of the big faces, so every
edge catches light like a rounded one without extra subdivision. UVs are world scale:
one unit is one metre.
"""
import math

import numpy as np

Z = np.array([0.0, 0.0, 1.0])


class Frame:
    """Local axes on a wall: s along it, d outwards, z up. Seen from the street s runs left to right."""

    def __init__(self, o=(0, 0, 0), t=(1, 0, 0), n=None, up=Z):
        self.o = np.array(o, float)
        self.t = np.array(t, float) / np.linalg.norm(t)
        self.up = np.array(up, float)
        self.n = np.cross(self.t, self.up) if n is None else np.array(n, float)

    def at(self, s=0.0, d=0.0, z=0.0):
        return Frame(self.o + self.t * s + self.n * d + self.up * z, self.t, self.n, self.up)

    def turn(self, deg):
        a = math.radians(deg)
        t = self.t * math.cos(a) + self.n * math.sin(a)
        return Frame(self.o, t, np.cross(t, self.up), self.up)

    def p(self, q):
        q = np.asarray(q, float)
        return self.o + q[..., :1] * self.t + q[..., 1:2] * self.n + q[..., 2:3] * self.up

    def v(self, q):
        q = np.asarray(q, float)
        return q[..., :1] * self.t + q[..., 1:2] * self.n + q[..., 2:3] * self.up


WORLD = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))

_SG = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float)


def _box_topology():
    """24 vertices (corner c, axis a -> c*3+a), quads for faces and edges, triangles for corners."""
    ix = {tuple(c): i for i, c in enumerate(_SG.astype(int).tolist())}
    tri = []

    def add(ids, n):
        p = np.array([_SG[i // 3] * (0.9 + 0.1 * (np.arange(3) == i % 3)) for i in ids])
        c = np.cross(p[1] - p[0], p[2] - p[0])
        ids = ids if np.dot(c, n) > 0 else ids[::-1]
        tri.extend([[ids[0], ids[k], ids[k + 1]] for k in range(1, len(ids) - 1)])

    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3
        for s in (-1, 1):
            q = []
            for u, w in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                k = [0, 0, 0]
                k[a], k[b], k[c] = s, u, w
                q.append(ix[tuple(k)] * 3 + a)
            n = np.zeros(3)
            n[a] = s
            add(q, n)
    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3
        for u in (-1, 1):
            for w in (-1, 1):
                k0, k1 = [0, 0, 0], [0, 0, 0]
                k0[a], k1[a] = -1, 1
                k0[b] = k1[b] = u
                k0[c] = k1[c] = w
                i, j = ix[tuple(k0)] * 3, ix[tuple(k1)] * 3
                n = np.zeros(3)
                n[b], n[c] = u, w
                add([i + b, j + b, j + c, i + c], n)
    for i, s in enumerate(_SG):
        add([i * 3, i * 3 + 1, i * 3 + 2], s)
    return np.array(tri)


_BT = _box_topology()


_FN, _FQ = [], []
for _a in range(3):
    for _s in (-1, 1):
        _n = np.zeros(3)
        _n[_a] = _s
        _q = []
        for _u, _w in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            _k = np.zeros(3)
            _k[_a], _k[(_a + 1) % 3], _k[(_a + 2) % 3] = _s, _u, _w
            _q.append(_k)
        _FN.append(_n)
        _FQ.append(_q if _s > 0 else _q[::-1])
_FN, _FQ = np.array(_FN), np.array(_FQ)


class Mesh:
    def __init__(self, name="mesh"):
        self.name = name
        self.V, self.N, self.U, self.T, self.S = [], [], [], [], []
        self.mats = []
        self.n = 0

    def slot(self, mat):
        if mat not in self.mats:
            self.mats.append(mat)
        return self.mats.index(mat)

    def add(self, v, n, t, mat, uv=None):
        v = np.asarray(v, float).reshape(-1, 3)
        n = np.asarray(n, float).reshape(-1, 3)
        t = np.asarray(t, int).reshape(-1, 3)
        if not len(t):
            return
        self.V.append(v)
        self.N.append(n)
        self.U.append(planar(v, n) if uv is None else np.asarray(uv, float).reshape(-1, 2))
        self.T.append(t + self.n)
        self.S.append(np.full(len(t), self.slot(mat)))
        self.n += len(v)

    def merge(self, o, f=None):
        """Append another mesh, optionally placed by a frame (its x,y,z -> s,d,z)."""
        v, n, u, t, s = o.arrays()
        if f is not None:
            flip = np.dot(np.cross(f.t, f.n), f.up) < 0
            v, n = f.p(v), f.v(n)
            t = t[:, ::-1] if flip else t
        for i, m in enumerate(o.mats):
            k = s == i
            if k.any():
                used, inv = np.unique(t[k], return_inverse=True)
                self.add(v[used], n[used], inv.reshape(-1, 3), m, u[used])

    def arrays(self):
        if not self.V:
            return np.zeros((0, 3)), np.zeros((0, 3)), np.zeros((0, 2)), np.zeros((0, 3), int), np.zeros(0, int)
        return np.vstack(self.V), np.vstack(self.N), np.vstack(self.U), np.vstack(self.T), np.hstack(self.S)

    # ------------------------------------------------------------ primitives
    def boxes(self, f, lo, hi, mat, r=0.008):
        lo = np.atleast_2d(np.asarray(lo, float))
        hi = np.atleast_2d(np.asarray(hi, float))
        n = max(len(lo), len(hi))
        lo, hi = np.broadcast_to(lo, (n, 3)), np.broadcast_to(hi, (n, 3))
        k = np.all(hi - lo > 1e-4, axis=1)
        lo, hi = lo[k], hi[k]
        n = len(lo)
        if not n:
            return
        c, h = (lo + hi) / 2, (hi - lo) / 2
        flip = np.dot(np.cross(f.t, f.n), f.up) < 0
        if r <= 0:                                  # small stock and furniture: plain six-sided box
            v = c[:, None, None] + np.stack([[np.array(q) for q in _FQ[k]] for k in range(6)])[None] * h[:, None, None]
            nn = np.broadcast_to(_FN[None, :, None], v.shape)
            i = (np.arange(n * 6) * 4)[:, None]
            t = np.vstack((i + [0, 1, 2], i + [0, 2, 3]))
            self.add(f.p(v.reshape(-1, 3)), f.v(nn.reshape(-1, 3)), t[:, ::-1] if flip else t, mat)
            return
        rr = np.minimum(r, h.min(axis=1) * 0.45)[:, None]
        v = np.empty((n, 24, 3))
        nn = np.empty((n, 24, 3))
        for i, s in enumerate(_SG):
            for a in range(3):
                e = np.eye(3)[a]
                v[:, i * 3 + a] = c + s * (h - rr * (1 - e))
                nn[:, i * 3 + a] = s * e
        t = (_BT[None] + (np.arange(n) * 24)[:, None, None]).reshape(-1, 3)
        self.add(f.p(v.reshape(-1, 3)), f.v(nn.reshape(-1, 3)), t[:, ::-1] if flip else t, mat)

    def box(self, f, s0, s1, d0, d1, z0, z1, mat, r=0.008):
        self.boxes(f, [[s0, d0, z0]], [[s1, d1, z1]], mat, r)

    def quads(self, p, mat, uv=None, n=None):
        """(k,4,3) corner points, counter-clockwise from outside."""
        p = np.asarray(p, float).reshape(-1, 4, 3)
        if n is None:
            n = np.cross(p[:, 2] - p[:, 0], p[:, 3] - p[:, 1])
            n /= np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]
            n = np.repeat(n[:, None], 4, 1)
        i = (np.arange(len(p)) * 4)[:, None]
        t = np.vstack((i + [0, 1, 2], i + [0, 2, 3]))
        self.add(p.reshape(-1, 3), np.asarray(n).reshape(-1, 3), t, mat, uv)

    def face(self, f, s0, s1, z0, z1, d, mat, uv=None):
        """One rectangle on the wall plane facing outwards."""
        q = f.p([[s0, d, z0], [s1, d, z0], [s1, d, z1], [s0, d, z1]])
        if uv is True:
            uv = [[0, 0], [1, 0], [1, 1], [0, 1]]
        n = np.cross(q[1] - q[0], q[3] - q[0])
        if np.dot(n, f.n) < 0:
            q = q[::-1]
            uv = uv[::-1] if uv is not None else None
        self.quads(q[None], mat, uv)

    def poly(self, ring, z, mat, up=True, holes=()):
        """Flat horizontal polygon."""
        import mapbox_earcut as earcut
        rs = [np.asarray(ring, float)[:, :2]] + [np.asarray(h, float)[:, :2] for h in holes]
        v = np.vstack(rs)
        t = earcut.triangulate_float64(v, np.cumsum([len(r) for r in rs]).astype(np.uint32)).reshape(-1, 3).astype(int)
        a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
        cr = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
        w = (cr < 0) if up else (cr > 0)
        t[w] = t[w][:, ::-1]
        zz = np.full(len(v), z) if np.isscalar(z) else np.asarray(z)
        self.add(np.c_[v, zz], np.tile([0, 0, 1.0 if up else -1.0], (len(v), 1)), t, mat)

    def prism(self, ring, z0, z1, mat, top=None, closed=True):
        """Vertical walls on a ring (counter-clockwise from above) with an optional lid."""
        r = np.asarray(ring, float)[:, :2]
        a, b = (r, np.roll(r, -1, 0)) if closed else (r[:-1], r[1:])
        q = np.stack((np.c_[a, np.full(len(a), z0)], np.c_[b, np.full(len(a), z0)],
                      np.c_[b, np.full(len(a), z1)], np.c_[a, np.full(len(a), z1)]), 1)
        self.quads(q, mat)
        if top:
            self.poly(r, z1, top)

    def lathe(self, f, prof, mat, seg=24, smooth=35.0):
        """Revolve (radius, z) points about the frame's z axis."""
        self.sweep_ring(f, [(r, z) for r, z in prof], mat, seg, smooth)

    def sweep_ring(self, f, prof, mat, seg, smooth):
        pr = np.array(prof, float)
        d = np.diff(pr, axis=0)
        fn = np.c_[d[:, 1], -d[:, 0]]
        fn /= np.maximum(np.linalg.norm(fn, axis=1), 1e-9)[:, None]
        a = np.linspace(0, 2 * np.pi, seg + 1)
        ca, sa = np.cos(a), np.sin(a)
        L = np.r_[0, np.cumsum(np.linalg.norm(d, axis=1))]
        cos_lim = math.cos(math.radians(smooth))
        for i in range(len(d)):
            if np.linalg.norm(d[i]) < 1e-7:
                continue
            n0 = fn[i - 1] + fn[i] if i > 0 and fn[i - 1] @ fn[i] > cos_lim else fn[i]
            n1 = fn[i + 1] + fn[i] if i + 1 < len(d) and fn[i + 1] @ fn[i] > cos_lim else fn[i]
            v, n, u = [], [], []
            for (r, z), nn, l in ((pr[i], n0, L[i]), (pr[i + 1], n1, L[i + 1])):
                nn = nn / max(np.linalg.norm(nn), 1e-9)
                v.append(np.c_[r * ca, r * sa, np.full(seg + 1, z)])
                n.append(np.c_[nn[0] * ca, nn[0] * sa, np.full(seg + 1, nn[1])])
                u.append(np.c_[a * max(pr[:, 0].max(), 0.01), np.full(seg + 1, l)])
            j = np.arange(seg)
            t = np.vstack((np.c_[j, j + 1, j + seg + 2], np.c_[j, j + seg + 2, j + seg + 1]))
            if np.dot(np.cross(f.t, f.n), f.up) < 0:
                t = t[:, ::-1]
            self.add(f.p(np.vstack(v)), f.v(np.vstack(n)), t, mat, np.vstack(u))

    def cyl(self, f, r, z0, z1, mat, seg=20, r1=None, caps=True):
        r1 = r if r1 is None else r1
        b = min(0.004, r * 0.2)
        p = [(r - b, z0), (r, z0 + b), (r1, z1 - b), (r1 - b, z1)]
        if caps:
            p = [(1e-5, z0)] + p + [(1e-5, z1)]
        self.lathe(f, p, mat, seg)

    def tube(self, pts, r, mat, seg=10, caps=True):
        """Round pipe along a polyline."""
        p = np.asarray(pts, float)
        r = np.broadcast_to(np.asarray(r, float), len(p))
        d = np.gradient(p, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1), 1e-9)[:, None]
        ref = np.array([0, 0, 1.0]) if abs(d[0, 2]) < 0.9 else np.array([1.0, 0, 0])
        x = np.cross(ref, d[0])
        x /= np.linalg.norm(x)
        a = np.linspace(0, 2 * np.pi, seg + 1)
        V, N, U = [], [], []
        L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        for i in range(len(p)):
            x = x - d[i] * (x @ d[i])
            x /= max(np.linalg.norm(x), 1e-9)
            y = np.cross(d[i], x)
            n = np.outer(np.cos(a), x) + np.outer(np.sin(a), y)
            V.append(p[i] + n * r[i])
            N.append(n)
            U.append(np.c_[a * r[i], np.full(seg + 1, L[i])])
        w = seg + 1
        j = np.arange(seg)
        t = [np.vstack((np.c_[i * w + j, i * w + j + 1, (i + 1) * w + j + 1], np.c_[i * w + j, (i + 1) * w + j + 1, (i + 1) * w + j]))
             for i in range(len(p) - 1)]
        self.add(np.vstack(V), np.vstack(N), np.vstack(t), mat, np.vstack(U))
        if caps:
            for i, s in ((0, -1), (len(p) - 1, 1)):
                c = np.vstack((p[i], V[i][:-1]))
                k = np.arange(seg)
                t = np.c_[np.zeros(seg, int), 1 + k, 1 + (k + 1) % seg]
                self.add(c, np.tile(d[i] * s, (seg + 1, 1)), t if s > 0 else t[:, ::-1], mat)

    def wall(self, f, L, H, holes, mat, depth=0.25, d=0.0, reveal=None, z0=0.0, s0=0.0):
        """Flat wall with rectangular openings (s0,s1,z0,z1) and their reveals."""
        ss = sorted({s0, L} | {x for h in holes for x in h[:2]})
        zz = sorted({z0, H} | {x for h in holes for x in h[2:4]})
        S, ZZ = np.array(ss), np.array(zz)
        cs, cz = (S[:-1] + S[1:]) / 2, (ZZ[:-1] + ZZ[1:]) / 2
        solid = np.ones((len(cs), len(cz)), bool)
        for h in holes:
            solid &= ~((cs[:, None] > h[0]) & (cs[:, None] < h[1]) & (cz[None] > h[2]) & (cz[None] < h[3]))
        q = []
        for j in range(len(cz)):                       # merge runs along s
            i = 0
            while i < len(cs):
                if solid[i, j]:
                    k = i
                    while k + 1 < len(cs) and solid[k + 1, j]:
                        k += 1
                    q.append([[S[i], d, ZZ[j]], [S[k + 1], d, ZZ[j]], [S[k + 1], d, ZZ[j + 1]], [S[i], d, ZZ[j + 1]]])
                    i = k + 1
                else:
                    i += 1
        e = d - depth
        r = []
        for a, b, c, g in (h[:4] for h in holes):
            r += [[[a, d, c], [a, e, c], [a, e, g], [a, d, g]][::-1], [[b, d, c], [b, d, g], [b, e, g], [b, e, c]][::-1],
                  [[a, d, c], [b, d, c], [b, e, c], [a, e, c]], [[a, d, g], [a, e, g], [b, e, g], [b, d, g]]]
        flip = np.dot(np.cross(f.t, f.n), f.up) > 0
        for g, m in ((q, mat), (r, reveal or mat)):
            if g:
                g = f.p(np.array(g))
                self.quads(g[:, ::-1] if flip else g, m)


def planar(v, n):
    """World-scale UVs: walls use (along, height), floors (x, y)."""
    a = np.abs(n[:, 2]) > 0.75
    t = np.c_[-n[:, 1], n[:, 0]]
    l = np.linalg.norm(t, axis=1)
    t = np.where(l[:, None] > 1e-6, t / np.maximum(l, 1e-6)[:, None], [[1.0, 0.0]])
    return np.where(a[:, None], v[:, :2], np.c_[(v[:, :2] * t).sum(1), v[:, 2]])


def arc(c, r, a0, a1, n):
    a = np.radians(np.linspace(a0, a1, n))
    return np.c_[c[0] + r * np.cos(a), c[1] + r * np.sin(a)]


# -------------------------------------------------------------------- blender
def to_blender(m, coll=None):
    import bpy
    v, n, u, t, s = m.arrays()
    me = bpy.data.meshes.new(m.name)
    me.vertices.add(len(v))
    me.vertices.foreach_set("co", v.astype(np.float32).ravel())
    me.loops.add(len(t) * 3)
    me.loops.foreach_set("vertex_index", t.astype(np.int32).ravel())
    me.polygons.add(len(t))
    me.polygons.foreach_set("loop_start", np.arange(0, len(t) * 3, 3, dtype=np.int32))
    me.polygons.foreach_set("material_index", s.astype(np.int32))
    me.polygons.foreach_set("use_smooth", np.ones(len(t), bool))
    uv = me.uv_layers.new(name="UVMap")
    uv.data.foreach_set("uv", u[t.ravel()].astype(np.float32).ravel())
    me.update(calc_edges=True)
    me.normals_split_custom_set_from_vertices(n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None])
    for k in m.mats:
        me.materials.append(bpy.data.materials.get(k) or bpy.data.materials.new(k))
    o = bpy.data.objects.new(m.name, me)
    (coll or bpy.context.scene.collection).objects.link(o)
    return o


_fonts = {}


def text(s, font, size, depth=0.02, bevel=0.0, vertical=False, gap=1.08):
    """Extruded lettering centred on the origin, in the x/z plane facing +y (s, d, z of a Frame)."""
    import bpy
    if font not in _fonts:
        _fonts[font] = bpy.data.fonts.load(font)
    c = bpy.data.curves.new("t", "FONT")
    c.font = _fonts[font]
    c.body = "\n".join(s) if vertical else s
    c.size = size
    c.space_line = gap
    c.align_x, c.align_y = "CENTER", "CENTER"
    c.extrude, c.bevel_depth, c.resolution_u = depth / 2, bevel, 5
    o = bpy.data.objects.new("t", c)
    bpy.context.scene.collection.objects.link(o)
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    me = o.evaluated_get(dg).to_mesh()
    me.calc_loop_triangles()
    v = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", v)
    v = v.reshape(-1, 3).astype(float)
    t = np.empty(len(me.loop_triangles) * 3, np.int32)
    me.loop_triangles.foreach_get("vertices", t)
    t = t.reshape(-1, 3)
    o.evaluated_get(dg).to_mesh_clear()
    bpy.data.objects.remove(o)
    bpy.data.curves.remove(c)
    p = v[t]                                    # flat shading: split everything
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    k = np.linalg.norm(n, axis=1) > 1e-12
    p, n = p[k], n[k]
    n = np.repeat(n / np.linalg.norm(n, axis=1)[:, None], 3, 0)
    p = p.reshape(-1, 3)
    # curve plane x,y with thickness z  ->  x, z with y outwards
    q, n = np.c_[p[:, 0], p[:, 2] + depth / 2, p[:, 1]], np.c_[n[:, 0], n[:, 2], n[:, 1]]
    t = np.arange(len(q)).reshape(-1, 3)[:, ::-1]
    return q, n, t


def put_text(m, f, s, font, size, mat, **kw):
    q, n, t = text(s, font, size, **kw)
    if not len(t):
        return 0.0
    if np.dot(np.cross(f.t, f.n), f.up) < 0:
        t = t[:, ::-1]
        q = q * [1, 1, 1]
    m.add(f.p(q), f.v(n), t, mat)
    return float(np.ptp(q[:, 0]))


def offset_path(path, d, closed=False):
    """Offset a polyline to its right (outside of a counter-clockwise ring) with mitres."""
    p = np.asarray(path, float)[:, :2]
    e = np.diff(np.vstack((p, p[:1])) if closed else p, axis=0)
    e /= np.maximum(np.linalg.norm(e, axis=1), 1e-9)[:, None]
    n = np.c_[e[:, 1], -e[:, 0]]
    if closed:
        a, b = np.roll(n, 1, 0), n
    else:
        a, b = np.vstack((n[:1], n)), np.vstack((n, n[-1:]))
    m = a + b
    m /= np.maximum((m * a).sum(1), 0.25)[:, None]
    return p + m * d


def sweep(m, path, prof, mat, closed=False, smooth=40.0):
    """Moulding: profile of (outward, height) points, listed bottom to top on the outside."""
    pr = np.asarray(prof, float)
    d = np.diff(pr, axis=0)
    fn = np.c_[d[:, 1], -d[:, 0]]
    fn /= np.maximum(np.linalg.norm(fn, axis=1), 1e-9)[:, None]
    lines = [np.c_[offset_path(path, a, closed), np.full(len(path), z)] for a, z in pr]
    p = np.asarray(path, float)[:, :2]
    k = len(p) if closed else len(p) - 1
    lim = math.cos(math.radians(smooth))
    e = np.roll(p, -1, 0)[:k] - p[:k]
    e /= np.maximum(np.linalg.norm(e, axis=1), 1e-9)[:, None]
    out = np.c_[e[:, 1], -e[:, 0]]
    for i in range(len(d)):
        A, B = lines[i], lines[i + 1]
        q, nn = [], []
        for j in range(k):
            j2 = (j + 1) % len(p)
            q.append([A[j], A[j2], B[j2], B[j]])
            def sm(o):
                if 0 <= o < k or closed:
                    o %= k
                    if out[o] @ out[j] > lim:
                        w = out[o] + out[j]
                        return w / np.linalg.norm(w)
                return out[j]
            row = [sm(j - 1), sm(j + 1), sm(j + 1), sm(j - 1)]
            nn.append([[*(w * fn[i, 0]), fn[i, 1]] for w in row])
        m.quads(np.array(q), mat, None, np.array(nn))
    if not closed:
        for j, s in ((0, 1), (len(p) - 1, -1)):
            ring = np.array([l[j] for l in lines])
            c = ring.mean(0)
            t = np.array([[c, ring[a], ring[(a + 1) % len(ring)]] for a in range(len(ring))])
            nr = np.array([-e[0][0], -e[0][1], 0]) if s > 0 else np.array([e[-1][0], e[-1][1], 0])
            g = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]) @ nr
            t[g < 0] = t[g < 0][:, ::-1]
            m.add(t.reshape(-1, 3), np.tile(nr, (len(t) * 3, 1)), np.arange(len(t) * 3).reshape(-1, 3), mat)
