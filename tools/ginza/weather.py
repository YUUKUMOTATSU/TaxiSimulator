"""What the weather needs of meshes."""
import math

import numpy as np
from kit import Mesh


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
