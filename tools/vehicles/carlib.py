"""Procedural car bodies.

A body is an implicit surface (smooth unions of bounded profiles), meshed with
marching cubes and shaded with the exact gradient, so highlights stay clean at
any triangle count. Everything drawn on the body - windows, shut lines, lamps,
trim - is vector art in side/front/rear/top projection, stored as signed
distance fields; the game shader cuts glass out of the panels with them.

Axes here: x forward, y left, z up, metres, origin at mid wheelbase on the ground.
Godot axes: X = -y, Y = z, Z = -x.
"""
import json
import struct

import fast_simplification
import numpy as np
import shapely
import shapely.affinity as aff
from PIL import Image, ImageDraw
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import distance_transform_edt
from shapely.geometry import LineString, Point, Polygon, box
from skimage.measure import marching_cubes

ATLAS = 2048
PX = 394.0            # pixels per metre
SDF_RANGE = 0.045     # metres mapped to 0..1 (0.5 = edge)
# region origins in the atlas (pixels), width/height in metres
SIDE, TOP, FRONT, REAR = range(4)
SPAN_X, SPAN_Z, SPAN_Y = 5.2, 2.05, 2.6


def curve(*pts):
    p = np.array(sorted(pts), float)
    f = PchipInterpolator(p[:, 0], p[:, 1], extrapolate=False)
    lo, hi = p[0, 1], p[-1, 1]

    def g(x):
        v = f(np.clip(x, p[0, 0], p[-1, 0]))
        return np.where(x < p[0, 0], lo, np.where(x > p[-1, 0], hi, v))
    return g


def smax(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.maximum(a, b) + h * h * k * 0.25


def smin(a, b, k):
    return -smax(-a, -b, k)


def rbox(p, c, h, r):
    """Rounded box distance; p tuple of arrays, c centre, h half extents."""
    q = [np.abs(p[i] - c[i]) - (h[i] - r) for i in range(3)]
    out = np.sqrt(sum(np.maximum(v, 0) ** 2 for v in q))
    return out + np.minimum(np.maximum(q[0], np.maximum(q[1], q[2])), 0) - r


def mesh_sdf(f, lo, hi, step, target=None, reproject=2):
    lo, hi = np.array(lo, float), np.array(hi, float)
    n = np.ceil((hi - lo) / step).astype(int) + 1
    ax = [np.linspace(lo[i], lo[i] + step * (n[i] - 1), n[i], dtype=np.float32) for i in range(3)]
    g = np.meshgrid(*ax, indexing="ij", sparse=True)
    d = f(*g).astype(np.float32)
    v, t, _, _ = marching_cubes(np.array(np.broadcast_to(d, n)), 0.0, spacing=(step,) * 3)
    v = v + lo
    t = t[:, ::-1]
    if target and len(t) > target:
        v, t = fast_simplification.simplify(v.astype(np.float32), t.astype(np.int32), target_count=target, agg=4)
        v = v.astype(float)
    nrm = None
    for _ in range(reproject):
        nrm, val = grad(f, v)
        v = v - nrm * np.clip(val, -step, step)[:, None]
    nrm, _ = grad(f, v)
    # triangle orientation from the gradient
    c = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    fl = np.sum(c * nrm[t[:, 0]], axis=1) < 0
    t[fl] = t[fl][:, ::-1]
    return v, nrm, t


def grad(f, v, e=0.004):
    x, y, z = v.T
    g = np.column_stack((f(x + e, y, z) - f(x - e, y, z), f(x, y + e, z) - f(x, y - e, z),
                         f(x, y, z + e) - f(x, y, z - e))) / (2 * e)
    ln = np.maximum(np.linalg.norm(g, axis=1), 1e-6)
    return g / ln[:, None], f(x, y, z) / ln


# ------------------------------------------------------------------- vector art
def rpoly(pts, r=0.03):
    p = Polygon(pts)
    return p.buffer(-r, quad_segs=8).buffer(r, quad_segs=8) if r else p


def line(pts, w=0.006):
    return LineString(pts).buffer(w / 2, cap_style="flat")


def region_px(reg, u, z):
    """Atlas pixel of projected coordinates (u = x for side/top, y for front/rear)."""
    if reg == SIDE:
        return (u + SPAN_X / 2) * PX, (SPAN_Z - z) * PX
    if reg == TOP:
        return (u + SPAN_X / 2) * PX, (SPAN_Z * 2 - 0.02) * PX + z * PX
    ox = 0 if reg == FRONT else SPAN_Y * PX
    return ox + (u + SPAN_Y / 2) * PX, (SPAN_Z * 2 - z) * PX


class Art:
    """Named layers of shapely geometry per projection, rasterised to SDF channels."""
    CH = ["glass", "gap", "black", "door", "lamp", "chrome", "amber", "red"]

    def __init__(self):
        self.g = {(c, r): [] for c in self.CH for r in range(4)}

    def add(self, ch, reg, *geoms, mirror=False):
        for g in geoms:
            self.g[(ch, reg)].append(g)
            if mirror:
                self.g[(ch, reg)].append(aff.scale(g, -1, 1, origin=(0, 0)))

    def raster(self, S=2, scale=1.0):
        out = []
        for c in self.CH:
            im = Image.new("L", (ATLAS * S, ATLAS * S), 0)
            d = ImageDraw.Draw(im)
            for r in range(4):
                if not self.g[(c, r)]:
                    continue
                u = shapely.union_all(self.g[(c, r)])
                for q in shapely.get_parts(u):
                    if q.geom_type != "Polygon":
                        continue
                    for k, ring in enumerate((q.exterior, *q.interiors)):
                        a = shapely.get_coordinates(ring)
                        px, py = region_px(r, a[:, 0] * scale, a[:, 1] * scale)
                        d.polygon([(float(x) * S, float(y) * S) for x, y in zip(px, py)], fill=0 if k else 255)
            a = np.asarray(im) > 127
            if a.any():
                sd = (distance_transform_edt(a) - distance_transform_edt(~a)) / (S * PX)
                sd = sd.reshape(ATLAS, S, ATLAS, S).mean(axis=(1, 3))
            else:
                sd = np.full((ATLAS, ATLAS), -1.0)
            out.append(np.clip(sd / SDF_RANGE * 0.5 + 0.5, 0, 1))
        a = (np.stack(out, -1) * 255 + 0.5).astype(np.uint8)
        return Image.fromarray(a[:, :, :4], "RGBA"), Image.fromarray(a[:, :, 4:], "RGBA")


# --------------------------------------------------------------------- body spec
class Body:
    """Generic passenger body; see cars.py for the parameters of each model."""

    def __init__(self, **k):
        self.__dict__.update(dict(
            tumble=0.10, roof_crown=0.035, hood_crown=0.03, front_bow=0.16, rear_bow=0.12, k_edge=0.09,
            k_roof=0.10, k_belt=0.035, k_end=0.10, arch=0.36, arch_y=0.55, flare=0.012, floor=0.17,
            ws_bow=0.10, crease=(), scale=1.0), **k)
        self.x_f, self.x_r = self.wb / 2 + self.front, -(self.wb / 2 + self.rear)
        self.hw = self.W / 2

    @staticmethod
    def _lean(t):
        t = np.clip(t, -0.3, 1.2)
        return np.sign(t) * np.abs(t) ** 1.25

    def width(self, x, z):
        w = self.hw * self.prof(z)
        for ax in (self.wb / 2, -self.wb / 2):
            r = np.sqrt((x - ax) ** 2 + (z - self.tyre) ** 2)
            w = w + self.flare * np.exp(-(((r - self.arch) / 0.05) ** 2))
        for zc, amp, wd in self.crease:
            w = w + amp * np.exp(-(((z - zc) / wd) ** 2))
        return w

    def solid(self, x, y, z):
        ay = np.abs(y)
        t = np.minimum(ay / self.hw, 1.05)
        nose = self.x_f + self.nose(z) - self.front_bow * t ** 2.6
        tail = self.x_r - self.tail(z) + self.rear_bow * t ** 3.0
        side = ay - self.width(x, z)
        top = z - (self.deck(x) - self.hood_crown * t ** 2)
        ends = smax(x - nose, tail - x, 0.02)
        low = smax(smax(side, top, self.k_edge), ends, self.k_end)
        # greenhouse
        wg = self.wg_belt - self.tumble * self._lean((z - self.belt(x)) / np.maximum(self.H - self.belt(x), 0.1))
        ws = x - (self.windshield(z) - self.ws_bow * t ** 2.2)
        bl = (self.backlight(z) + self.ws_bow * 0.6 * t ** 2.4) - x
        rf = z - (self.roof(x) - self.roof_crown * t ** 2)
        up = smax(smax(ay - wg, rf, self.k_roof), smax(ws, bl, 0.02), 0.05)
        return smin(low, up, self.k_belt)

    def __call__(self, x, y, z):
        d = self.solid(x, y, z)
        ay = np.abs(y)
        for ax in (self.wb / 2, -self.wb / 2):
            r = np.sqrt((x - ax) ** 2 + (z - self.tyre) ** 2) - self.arch
            r = np.maximum(r, self.arch_y - ay)
            d = smax(d, -r, 0.012)
        return smax(d, self.floor - z, 0.03)

    def liner(self, x, y, z):
        """Cabin volume; its surface is the inside trim seen from the seats."""
        d = self.solid(x, y, z) + 0.045
        d = np.maximum(d, x - self.dash_x)
        d = np.maximum(d, self.cabin_r - x)
        return np.maximum(d, self.cabin_floor - z)

    def project(self, v, n, t):
        """Assign each triangle to an art projection and split vertices there."""
        c = v[t].mean(axis=1)
        m = n[t].mean(axis=1)
        reg = np.full(len(t), SIDE)
        ay = np.abs(m[:, 1])
        reg[(m[:, 2] > 0.80) & (ay < 0.55)] = TOP
        reg[(m[:, 0] > 0.30) & (ay < 0.72)] = FRONT
        reg[(m[:, 0] < -0.30) & (ay < 0.72)] = REAR
        # keep the greenhouse sides on the side projection right up to the pillars
        key = t + reg[:, None] * len(v)
        uq, inv = np.unique(key, return_inverse=True)
        vi, r = uq % len(v), uq // len(v)
        x, y, z = v[vi].T
        px = np.zeros((len(vi), 2))
        for k in range(4):
            s = r == k
            a = {SIDE: (x, z), TOP: (x, np.abs(y)), FRONT: (y, z), REAR: (y, z)}[k]
            px[s] = np.column_stack(region_px(k, a[0][s] * self.scale, a[1][s] * self.scale))
        return v[vi], n[vi], px / ATLAS, inv.reshape(-1, 3), reg


# ------------------------------------------------------------------ simple parts
class Parts:
    """Accumulates triangle soups per material name."""

    def __init__(self):
        self.m = {}

    def add(self, mat, v, n, t, uv=None):
        v, n, t = np.asarray(v, float), np.asarray(n, float), np.asarray(t, int)
        uv = np.zeros((len(v), 2)) if uv is None else np.asarray(uv, float)
        self.m.setdefault(mat, []).append((v, n, uv, t))

    def sdf(self, mat, f, lo, hi, step=0.02, target=None):
        v, n, t = mesh_sdf(f, lo, hi, step, target)
        self.add(mat, v, n, t, v[:, [1, 2]])

    def box(self, mat, c, h, r=0.02, rot=None, k=2):
        """Rounded box: cube-sphere patches pushed out to the half extents."""
        h = np.array(h, float)
        r = min(r, min(h) * 0.98)
        q = np.linspace(0, np.pi / 4, k + 1)
        ang = np.concatenate((-q[::-1], q))
        sg = np.concatenate((-np.ones(k + 1), np.ones(k + 1)))
        T = np.tan(ang)
        m = 2 * k + 2
        i, j = np.meshgrid(np.arange(m), np.arange(m), indexing="ij")
        i, j = i.ravel(), j.ravel()
        e = (np.arange(m - 1)[:, None] * m + np.arange(m - 1)).ravel()
        tri = np.vstack((np.column_stack((e, e + m, e + m + 1)), np.column_stack((e, e + m + 1, e + 1))))
        for ax in range(3):
            for s in (1, -1):
                d, g = np.zeros((m * m, 3)), np.zeros((m * m, 3))
                b1, b2 = (ax + 1) % 3, (ax + 2) % 3
                d[:, ax], d[:, b1], d[:, b2] = s, T[i], T[j]
                g[:, ax], g[:, b1], g[:, b2] = s, sg[i], sg[j]
                d /= np.linalg.norm(d, axis=1)[:, None]
                v = g * (h - r) + d * r
                n = d
                uv = v[:, [1, 2]].copy()
                if rot is not None:
                    v, n = v @ rot.T, n @ rot.T
                self.add(mat, v + np.array(c, float), n, tri if s > 0 else tri[:, ::-1], uv)

    def cyl(self, mat, a, b, r, seg=16, r2=None, caps=True):
        a, b = np.array(a, float), np.array(b, float)
        r2 = r if r2 is None else r2
        d = b - a
        L = np.linalg.norm(d)
        d /= L
        u = np.cross(d, [0, 0, 1] if abs(d[2]) < 0.9 else [1, 0, 0])
        u /= np.linalg.norm(u)
        w = np.cross(d, u)
        th = np.linspace(0, 2 * np.pi, seg + 1)
        rn = np.cos(th)[:, None] * u + np.sin(th)[:, None] * w
        v = np.vstack((a + rn * r, b + rn * r2))
        n = np.vstack((rn, rn))
        k = np.arange(seg)
        t = np.vstack((np.column_stack((k, k + 1, k + seg + 2)), np.column_stack((k, k + seg + 2, k + seg + 1))))
        self.add(mat, v, n, t)
        if caps:
            for p, rr, s in ((a, r, -1), (b, r2, 1)):
                vv = np.vstack((p, p + rn * rr))
                nn = np.repeat((d * s)[None], len(vv), 0)
                tt = np.column_stack((np.zeros(seg, int), k + 1, k + 2))
                self.add(mat, vv, nn, tt if s > 0 else tt[:, ::-1])

    def lathe(self, mat, prof, seg=48, axis_y=0.0, hard=True):
        """Revolve (radius, y) pairs around the y axis (a wheel lies in the xz plane)."""
        prof = np.array(prof, float)
        th = np.linspace(0, 2 * np.pi, seg + 1)
        for (r0, y0), (r1, y1) in zip(prof[:-1], prof[1:]):
            d = np.array([r1 - r0, y1 - y0])
            nn = np.array([d[1], -d[0]]) / max(np.linalg.norm(d), 1e-9)
            c, s = np.cos(th), np.sin(th)
            v = np.vstack((np.column_stack((c * r0, np.full_like(c, y0 + axis_y), s * r0)),
                           np.column_stack((c * r1, np.full_like(c, y1 + axis_y), s * r1))))
            n = np.vstack([np.column_stack((c * nn[0], np.full_like(c, nn[1]), s * nn[0]))] * 2)
            k = np.arange(seg)
            t = np.vstack((np.column_stack((k, k + seg + 1, k + 1)), np.column_stack((k + 1, k + seg + 1, k + seg + 2))))
            f = np.cross(v[t[0, 1]] - v[t[0, 0]], v[t[0, 2]] - v[t[0, 0]]) @ n[t[0, 0]]
            uv = np.column_stack((np.tile(th / 6.2832, 2), np.repeat([0, 1], seg + 1)))
            self.add(mat, v, n, t if f > 0 else t[:, ::-1], uv)

    def torus(self, mat, c, R, r, rot, seg=40, ring=10, arc=(0, 2 * np.pi)):
        a = np.linspace(arc[0], arc[1], seg + 1)
        b = np.linspace(0, 2 * np.pi, ring + 1)
        A, B = np.meshgrid(a, b, indexing="ij")
        n = np.stack((np.cos(A) * np.cos(B), np.sin(A) * np.cos(B), np.sin(B)), -1).reshape(-1, 3)
        p = np.stack((np.cos(A) * R, np.sin(A) * R, A * 0), -1).reshape(-1, 3) + n * r
        i, j = np.meshgrid(np.arange(seg), np.arange(ring), indexing="ij")
        k = (i * (ring + 1) + j).ravel()
        t = np.vstack((np.column_stack((k, k + ring + 1, k + ring + 2)), np.column_stack((k, k + ring + 2, k + 1))))
        self.add(mat, p @ rot.T + c, n @ rot.T, t)

    def merged(self):
        out = {}
        for mat, L in self.m.items():
            o, V, N, U, T = 0, [], [], [], []
            for v, n, uv, t in L:
                V.append(v), N.append(n), U.append(uv), T.append(t + o)
                o += len(v)
            out[mat] = (np.vstack(V), np.vstack(N), np.vstack(U), np.vstack(T))
        return out


def rot_y(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rot_z(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def to_godot(v):
    return np.column_stack((-v[:, 1], v[:, 2], -v[:, 0]))


# --------------------------------------------------------------------------- glb
def write_glb(path, nodes):
    """nodes: [(name, {material: (v, n, uv, t)}, pivot)] in tool axes."""
    buf, views, accs, meshes, gn, mats = bytearray(), [], [], [], [], []

    def view(a, target):
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": a.nbytes, "target": target})
        buf.extend(a.tobytes())
        return len(views) - 1
    for name, parts, pivot in nodes:
        pr = []
        pv = to_godot(np.array([pivot], float))[0]
        for mat, (v, n, uv, t) in parts.items():
            if mat not in mats:
                mats.append(mat)
            p = (to_godot(v) - pv).astype(np.float32)
            q = to_godot(n)
            q = (q / np.maximum(np.linalg.norm(q, axis=1), 1e-9)[:, None]).astype(np.float32)
            i = t.astype(np.uint32).ravel()
            base = len(accs)
            accs.append({"bufferView": view(p, 34962), "componentType": 5126, "count": len(p), "type": "VEC3",
                         "min": p.min(0).tolist(), "max": p.max(0).tolist()})
            accs.append({"bufferView": view(q, 34962), "componentType": 5126, "count": len(q), "type": "VEC3"})
            accs.append({"bufferView": view(uv.astype(np.float32), 34962), "componentType": 5126, "count": len(uv), "type": "VEC2"})
            accs.append({"bufferView": view(i, 34963), "componentType": 5125, "count": len(i), "type": "SCALAR"})
            pr.append({"attributes": {"POSITION": base, "NORMAL": base + 1, "TEXCOORD_0": base + 2},
                       "indices": base + 3, "material": mats.index(mat)})
        meshes.append({"name": name, "primitives": pr})
        gn.append({"name": name, "mesh": len(meshes) - 1, "translation": pv.tolist()})
    while len(buf) % 4:
        buf.append(0)
    doc = {"asset": {"version": "2.0", "generator": "taxisim carlib"}, "scene": 0,
           "scenes": [{"nodes": list(range(len(gn)))}], "nodes": gn, "meshes": meshes,
           "materials": [{"name": m, "pbrMetallicRoughness": {}} for m in mats],
           "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(buf)}]}
    j = json.dumps(doc, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(buf)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j)
        f.write(struct.pack("<II", len(buf), 0x004E4942) + bytes(buf))
