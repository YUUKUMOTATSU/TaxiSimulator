"""Projection, terrain and small geometry helpers shared by the pipeline."""
import math
import os

import numpy as np
import tifffile
from scipy import ndimage

TILE = 256.0      # metres, edge of a streaming tile
CELL = 64.0       # metres, terrain grid spacing (two triangles per cell)
FINE = 32.0       # sampling of the source elevation model
WATER_DROP = 3.2  # water surface below the surrounding ground


class Projection:
    """Local metric frame: x east, z south (so -z is north), origin at bbox centre."""

    def __init__(self, bbox):
        w, s, e, n = bbox
        self.lon0, self.lat0 = (w + e) / 2, (s + n) / 2
        p = math.radians(self.lat0)
        self.kx = 111412.84 * math.cos(p) - 93.5 * math.cos(3 * p)
        self.kz = 111132.92 - 559.82 * math.cos(2 * p) + 1.175 * math.cos(4 * p)
        hx = math.ceil((e - w) / 2 * self.kx / TILE)
        hz = math.ceil((n - s) / 2 * self.kz / TILE)
        self.nx, self.nz = 2 * hx, 2 * hz
        self.x0, self.z0 = -hx * TILE, -hz * TILE

    def fwd(self, c):
        """(n,2) lon/lat -> (n,2) x/z"""
        c = np.asarray(c, float)
        return np.column_stack(((c[:, 0] - self.lon0) * self.kx,
                                -(c[:, 1] - self.lat0) * self.kz))

    def inv(self, x, z):
        return self.lon0 + x / self.kx, self.lat0 - z / self.kz


class Terrain:
    """Bare-earth estimate from the Copernicus surface model.

    The source is a surface model, so building tops are removed with a
    morphological opening before smoothing. Heights are piecewise linear over
    CELL-sized right triangles (diagonal from the north-west corner to the
    south-east corner); the game evaluates exactly the same function.
    """

    def __init__(self, proj, raw):
        self.p = proj
        fx, fz = int(proj.nx * TILE / FINE) + 1, int(proj.nz * TILE / FINE) + 1
        X, Z = np.meshgrid(proj.x0 + np.arange(fx) * FINE, proj.z0 + np.arange(fz) * FINE)
        self.dsm = self._sample_dsm(X, Z, raw)
        # 20 cells / sigma 3 gave the lowest error (4.4 m rms) against a set of
        # known station elevations; the residual bias of +1.7 m is taken off.
        g = ndimage.grey_opening(ndimage.median_filter(self.dsm, 3), size=(20, 20))
        g = np.maximum(ndimage.gaussian_filter(g, 3.0) - 1.7, 1.0)
        k = int(CELL / FINE)
        self.h = np.round(g[::k, ::k] * 128) / 128
        self.fine = g
        self.gz, self.gx = self.h.shape

    def _sample_dsm(self, X, Z, raw):
        lon, lat = self.p.inv(X, Z)
        out = np.zeros_like(lon)
        for la in range(int(lat.min()), int(lat.max()) + 1):
            for lo in range(int(lon.min()), int(lon.max()) + 1):
                f = os.path.join(raw, f"dem_{la}_{lo}.tif")
                if not os.path.exists(f):
                    continue
                a = tifffile.imread(f)
                m = (np.floor(lat) == la) & (np.floor(lon) == lo)
                r = (la + 1 - lat[m]) * a.shape[0] - 0.5
                c = (lon[m] - lo) * a.shape[1] - 0.5
                out[m] = ndimage.map_coordinates(a, [r, c], order=1, mode="nearest")
        return out

    def height(self, x, z):
        x, z = np.asarray(x, float), np.asarray(z, float)
        u = np.clip((x - self.p.x0) / CELL, 0, self.gx - 1.0001)
        v = np.clip((z - self.p.z0) / CELL, 0, self.gz - 1.0001)
        i, j = u.astype(int), v.astype(int)
        fu, fv = u - i, v - j
        h = self.h
        a, b, c, d = h[j, i], h[j, i + 1], h[j + 1, i], h[j + 1, i + 1]
        return np.where(fu > fv, a + (b - a) * fu + (d - b) * fv,
                        a + (d - c) * fu + (c - a) * fv)

    def above_ground(self, x, z):
        i = np.clip(np.round((np.asarray(x, float) - self.p.x0) / FINE), 0, self.fine.shape[1] - 1).astype(int)
        j = np.clip(np.round((np.asarray(z, float) - self.p.z0) / FINE), 0, self.fine.shape[0] - 1).astype(int)
        return self.dsm[j, i] - self.fine[j, i]


def cumlen(p):
    d = np.hypot(np.diff(p[:, 0]), np.diff(p[:, 1]))
    return np.concatenate(([0.0], np.cumsum(d)))


def at_dist(p, s, cl=None):
    """Point(s) at arc length s on polyline p (columns interpolated)."""
    cl = cumlen(p) if cl is None else cl
    return np.column_stack([np.interp(s, cl, p[:, k]) for k in range(p.shape[1])])


def cut(p, s0, s1):
    """Sub-polyline between arc lengths s0..s1."""
    cl = cumlen(p)
    s0, s1 = max(0.0, s0), min(cl[-1], s1)
    if s1 - s0 < 0.05:
        return None
    m = (cl > s0 + 1e-3) & (cl < s1 - 1e-3)
    return np.vstack((at_dist(p, [s0], cl), p[m], at_dist(p, [s1], cl)))


def densify(p, step):
    cl = cumlen(p)
    n = max(1, int(math.ceil(cl[-1] / step)))
    s = np.unique(np.concatenate((cl, np.linspace(0, cl[-1], n + 1))))
    s = s[np.concatenate(([True], np.diff(s) > 0.02))]
    s[-1] = cl[-1]
    return at_dist(p, s, cl)


def normals(p):
    """Unit left-hand normals at each vertex (left when travelling along p)."""
    d = np.diff(p[:, :2], axis=0)
    d /= np.maximum(np.hypot(d[:, 0], d[:, 1])[:, None], 1e-9)
    t = np.vstack((d[:1], d[:-1] + d[1:], d[-1:]))
    ln = np.maximum(np.hypot(t[:, 0], t[:, 1])[:, None], 1e-9)
    t /= ln
    # miter correction, limited so that sharp bends do not explode
    cosh = np.ones(len(p))
    if len(p) > 2:
        cosh[1:-1] = np.clip(np.sum(t[1:-1] * d[:-1], axis=1), 0.6, 1)
    n = np.column_stack((t[:, 1], -t[:, 0])) / cosh[:, None]
    return n


def offset(p, off):
    """Polyline shifted by off metres to the left of travel."""
    q = p.copy()
    q[:, :2] = p[:, :2] + normals(p) * np.asarray(off).reshape(-1, 1)
    return q


def bearing(p, at_end=False, reach=12.0):
    cl = cumlen(p)
    r = min(reach, cl[-1])
    a, b = (at_dist(p, [cl[-1] - r], cl)[0], p[-1]) if at_end else (p[0], at_dist(p, [r], cl)[0])
    return math.atan2(b[1] - a[1], b[0] - a[0])
