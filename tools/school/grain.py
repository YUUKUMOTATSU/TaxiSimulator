"""The relief of plastics, leather and cloth as pictures that repeat without a seam: red and green the normal, blue how high a place lies.

    python tools/school/grain.py <folder>       writes <name>_map.png for every entry of ALL
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

N = 1024


def noise(rng, lo, hi):
    """Random relief whose waves are between lo and hi pixels long; mean 0, spread 1."""
    f = np.hypot(np.fft.fftfreq(N)[:, None], np.fft.fftfreq(N)[None])
    band = np.exp(-(np.log(np.maximum(f, 1e-9) * np.sqrt(lo * hi)) / np.log(hi / lo) * 2) ** 2)
    h = np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * band).real
    return (h - h.mean()) / h.std()


def cells(rng, n, jitter=.9):
    """Distance to the nearest and the second nearest of n x n scattered points, in units of their distance."""
    g = (np.stack(np.meshgrid(np.arange(n), np.arange(n), indexing="ij"), -1).reshape(-1, 2) + .5 + (rng.random((n * n, 2)) - .5) * jitter) / n
    tree = cKDTree(g % 1, boxsize=1)
    p = (np.stack(np.meshgrid(np.arange(N), np.arange(N), indexing="ij"), -1).reshape(-1, 2) + .5) / N
    d, i = tree.query(p, 2)
    return (d * n).reshape(N, N, 2), i[:, 0].reshape(N, N)


def pebble(rng):
    """The skin of a dashboard: flat pebbles with narrow valleys between them. 64 across."""
    d, i = cells(rng, 64)
    e = d[..., 1] - d[..., 0]
    return np.clip(e / .42, 0, 1) ** .6 * (.8 + .35 * rng.random(64 * 64)[i]) + noise(rng, 3, 8) * .045


def leather(rng):
    """Larger wrinkled pebbles in groups. 44 across."""
    d, i = cells(rng, 44, 1.0)
    big, _ = cells(rng, 13, 1.0)
    e, g = d[..., 1] - d[..., 0], big[..., 1] - big[..., 0]
    return np.clip(e / .5, 0, 1) ** .7 * (.75 + .4 * rng.random(44 * 44)[i]) + np.clip(g / .16, 0, 1) * .5 + noise(rng, 3, 9) * .05


def satin(rng):
    """The even roughness that is etched into the moulds of hard plastic parts."""
    return np.tanh(noise(rng, 5, 14) * .8) * .5 + noise(rng, 3, 5) * .1


def weave(rng, n=64):
    """Plain weave of n threads each way."""
    x, y = np.meshgrid(np.arange(N) / N * n, np.arange(N) / N * n, indexing="ij")
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = x - i - .5, y - j - .5
    up = ((i + j) % 2) * 2 - 1.0
    warp = np.sqrt(np.clip(1 - (u * 2.1) ** 2, 0, 1)) * (.55 + .45 * up * np.cos(np.pi * v))
    weft = np.sqrt(np.clip(1 - (v * 2.1) ** 2, 0, 1)) * (.55 - .45 * up * np.cos(np.pi * u))
    k = rng.normal(0, .10, (2, n))
    return np.maximum(warp * (1 + k[0][i]), weft * (1 + k[1][j])) + noise(rng, 2, 5) * .06


def knit(rng, n=48):
    """Tricot: columns of small leaning stitches."""
    x, y = np.meshgrid(np.arange(N) / N * n, np.arange(N) / N * n * 1.5, indexing="ij")
    u = x - np.floor(x) - .5
    side = np.where(u < 0, -1, 1)
    s = (y + np.abs(u) * 1.3) % 1 - .5
    across = np.sqrt(np.clip(1 - ((np.abs(u) - .25) * 4.0) ** 2, 0, 1))
    return across * np.sqrt(np.clip(1 - (s * 1.95) ** 2, 0, 1)) * (1 + .05 * side) + noise(rng, 2, 5) * .08


def carpet(rng):
    """Needle felt: short fibres in every direction."""
    a, b = noise(rng, 6, 20), noise(rng, 4, 9)
    return np.abs(a) ** .7 * .6 + np.abs(b) * .35


def fleece(rng):
    """The head lining: a thin fleece."""
    return gaussian_filter(np.abs(noise(rng, 5, 16)), 1, mode="wrap") * .7 + noise(rng, 3, 6) * .16


ALL = {"pebble": (pebble, 5), "leather": (leather, 7), "satin": (satin, 4), "weave": (weave, 6), "knit": (knit, 7), "carpet": (carpet, 7), "fleece": (fleece, 4)}      # and how steep the relief is


def write(folder):
    os.makedirs(folder, exist_ok=True)
    for k, (name, (make, steep)) in enumerate(ALL.items()):
        path = os.path.join(folder, name + "_map.png")
        h = make(np.random.default_rng(100 + k))
        lo, hi = np.percentile(h, (1, 99))
        h = np.clip((h - lo) / (hi - lo), 0, 1)
        gx, gy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2 * steep, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2 * steep
        l = np.sqrt(gx ** 2 + gy ** 2 + 1)
        Image.fromarray(np.uint8(np.round(np.dstack((-gx / l * .5 + .5, -gy / l * .5 + .5, h)) * 255))).save(path)


if __name__ == "__main__":
    write(sys.argv[1])
