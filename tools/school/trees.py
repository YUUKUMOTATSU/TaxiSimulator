"""Trees and hedges out of real twigs: the branches grow here, the twigs with their leaves are scans that come with Unreal.

The twigs belong to the samples of the engine's plug-in ProceduralVegetationEditor. unreal/build.ps1 -Area exam writes them to
Import/samples before it fills the project (they are not in the repository); without them the trees keep the drawn leaves of tools/ginza/street.py.
"""
import os
import re

import numpy as np
from scipy.spatial import cKDTree

import street
from facade import Part
from kit import Frame

HERE = os.path.dirname(os.path.abspath(__file__))
SAMPLES = os.environ.get("SCHOOL_SAMPLES") or os.path.join(HERE, "..", "..", "unreal", "TokyoTaxi", "Import", "samples")
X = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))


def there():
    return all(os.path.exists(os.path.join(SAMPLES, f)) for f in (*(f"twig{k}.fbx" for k in range(1, 6)), "leaf_diff.png", "leaf_nor.png", "bark_diff.png", "bark_nor.png"))


def twig(path):
    """One twig from a text FBX: vertices in metres (it grows along +z), normals, coordinates, triangles, and which of them are leaf."""
    s = open(path, encoding="latin-1").read()

    def numbers(tag, kind=float):
        m = re.search(tag + r": \*\d+ \{\s*a: ([^}]*)\}", s)
        return np.array(m.group(1).replace("\n", "").split(","), kind)
    v = numbers("Vertices").reshape(-1, 3) / 100
    k = numbers("PolygonVertexIndex", int)
    k = np.where(k < 0, -k - 1, k)
    n = numbers("Normals").reshape(-1, 3)
    uv = numbers("UV").reshape(-1, 2)[numbers("UVIndex", int)]
    leaf = numbers("Materials", int) == 0
    full = np.c_[np.round(v[k], 6), np.round(n, 3), np.round(uv, 5)]
    q, i = np.unique(full, axis=0, return_inverse=True)
    q[:, 7] = 1 - q[:, 7]                                                # v runs downwards from here on
    return q[:, :3], q[:, 3:6], q[:, 6:8], i.reshape(-1, 3), leaf


def twigs(_kept=[]):
    if not _kept:
        _kept.extend(twig(os.path.join(SAMPLES, f"twig{k}.fbx")) for k in range(1, 6))
    return _kept


def put(m, rng, at, way, size, leaf, wood, roll=None):
    """Twigs at many places, each growing along its own way."""
    way = way / np.maximum(np.linalg.norm(way, axis=1), 1e-9)[:, None]
    ref = np.where(np.abs(way[:, 2:3]) < .9, [[0, 0, 1.0]], [[1.0, 0, 0]])
    a = np.cross(ref, way)
    a /= np.linalg.norm(a, axis=1)[:, None]
    b = np.cross(way, a)
    t = rng.uniform(0, 2 * np.pi, len(at)) if roll is None else roll
    a, b = a * np.cos(t)[:, None] + b * np.sin(t)[:, None], b * np.cos(t)[:, None] - a * np.sin(t)[:, None]
    kind = rng.integers(0, 5, len(at))
    for k, (v, n, u, tr, is_leaf) in enumerate(twigs()):
        w = np.where(kind == k)[0]
        if not len(w):
            continue
        R = np.stack((a[w], b[w], way[w]), 1)                            # rows: the axes of the twig in the tree
        V = np.einsum("vi,wij->wvj", v, R) * size[w][:, None, None] + at[w][:, None]
        N = np.einsum("vi,wij->wvj", n, R)
        for part, mat in ((is_leaf, leaf), (~is_leaf, wood)):
            used, i = np.unique(tr[part], return_inverse=True)
            i = i.reshape(-1, 3)
            m.add(V[:, used].reshape(-1, 3), N[:, used].reshape(-1, 3), (i[None] + (np.arange(len(w)) * len(used))[:, None, None]).reshape(-1, 3), mat, np.tile(u[used], (len(w), 1)))


def grow(rng, crown, base, fork, lean, reach=1.5, near=.22, step=.13, rise=.18, wild=.12):
    """Branches that grow towards free space inside a crown (points): places, parents."""
    pts, par, way = [np.zeros(3)], [-1], np.r_[lean, 1.0]
    while pts[-1][2] < fork:                                             # the stem
        q = way + np.r_[rng.normal(0, .05, 2), 0]
        par.append(len(pts) - 1)
        pts.append(pts[-1] + q / np.linalg.norm(q) * .16)
        way = way * .9 + np.r_[lean, 1.0] * .1 + np.r_[rng.normal(0, .02, 2), 0]
    alive = np.ones(len(crown), bool)
    for _ in range(90):
        d, i = cKDTree(np.array(pts)).query(crown[alive])
        w = np.where(alive)[0]
        alive[w[d < near]] = False
        ok = (d >= near) & (d < reach)
        if not ok.any():
            break
        pull = {}
        for j, idx in zip(w[ok], i[ok]):
            v = crown[j] - pts[idx]
            pull.setdefault(idx, []).append(v / np.linalg.norm(v))
        for idx, vs in pull.items():
            if pts[idx][2] < base:
                continue
            v = np.mean(vs, 0) + [0, 0, rise] + rng.normal(0, wild, 3)
            par.append(idx)
            pts.append(pts[idx] + v / np.linalg.norm(v) * step)
    return np.array(pts), np.array(par)


def stem(m, rng, pts, r, mat):
    """The trunk: not round, thicker at the foot, where the roots begin."""
    p = pts.copy()
    p = np.vstack((p[0] + [0, 0, -.12], p[0], p[0] + [0, 0, .03], p[0] + [0, 0, .08], p[1:]))
    r = np.r_[r[0], r[0], r[0], r[0], r[1:]]
    a = np.linspace(0, 2 * np.pi, 33)
    lobes = 1 + .5 * np.cos(5 * a + rng.uniform(0, 6)) * rng.uniform(.6, 1) + .3 * np.cos(3 * a + rng.uniform(0, 6))
    f0, f1 = rng.uniform(0, 6, 2)
    L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    V, U = [], []
    for k, (q, c) in enumerate(zip(p, r)):
        foot = np.exp(-max(q[2], 0) / .13)
        w = c * (1 + .05 * np.cos(2 * a + f0 + L[k] * .8) + .035 * np.cos(3 * a + f1 - L[k] * 1.7) + foot * (.55 + .35 * (lobes - 1)))
        V.append(np.c_[q[0] + w * np.cos(a), q[1] + w * np.sin(a), np.full(33, q[2])])
        U.append(np.c_[a / (2 * np.pi), np.full(33, L[k] * .55)])
    V = np.array(V)
    along, round_ = np.gradient(V, axis=0), np.gradient(V, axis=1)
    round_[:, 0] = round_[:, -1] = (round_[:, 0] + round_[:, -1]) / 2
    N = np.cross(round_, along)
    N /= np.linalg.norm(N, axis=2)[..., None]
    j, i = np.meshgrid(np.arange(32), np.arange(len(p) - 1))
    k = (i * 33 + j).ravel()
    m.add(V.reshape(-1, 3), N.reshape(-1, 3), np.vstack((np.c_[k, k + 1, k + 34], np.c_[k, k + 34, k + 33])), mat, np.vstack(U))


def tree(name, seed, crown, base, fork, foot, twig_size=(.62, .92), gap=.135, leaf="leaf_photo", droop=0.0, **how):
    """crown(rng) gives the points that the branches grow to; foot: radius of the stem at the ground."""
    rng = street.rng_of("tree of twigs", seed)
    P = Part(name)
    pts, par = grow(rng, crown(rng), base, fork, rng.normal(0, .035, 2), **how)
    kids = [[] for _ in pts]
    for i, p in enumerate(par):
        if p >= 0:
            kids[p].append(i)
    rad = np.zeros(len(pts))
    for i in range(len(pts) - 1, -1, -1):
        rad[i] = .0042 if not kids[i] else sum(rad[k] ** 2.3 for k in kids[i]) ** (1 / 2.3)
    rad = np.maximum(rad, .0042) * np.where(rad > .012, 1 + (foot / rad[0] - 1) * np.clip((rad - .012) / (rad[0] - .012), 0, 1), 1)
    main = [0]                                                           # the stem follows the thickest branch
    while kids[main[-1]] and rad[main[-1]] > .022:
        main.append(max(kids[main[-1]], key=lambda k: rad[k]))
    stem(P.m, rng, pts[main], rad[main], "bark_photo")
    on = set(zip(main, main[1:]))
    for s in range(len(pts)):                                            # one tube per run of branches
        for c in kids[s] if s == 0 or len(kids[s]) > 1 or s in main else []:
            if (s, c) in on:
                continue
            run = [s, c]
            while len(kids[run[-1]]) == 1:
                run.append(kids[run[-1]][0])
            r = rad[run].copy()
            r[0] = min(r[0], r[1] * 1.3)
            m = P.m
            before = len(m.U)
            m.tube(pts[run], r, "bark_photo", 14 if r.max() > .03 else 8 if r.max() > .01 else 5, caps=False)
            u = m.U[before]
            u[:, 0] = u[:, 0] / max(np.ptp(u[:, 0]), 1e-6) * (.25 if r.max() < .02 else .5)
            u[:, 1] *= .8
    # twigs at every tip and along the thin wood
    way = np.zeros_like(pts)
    way[1:] = pts[1:] - pts[par[1:]]
    run = np.zeros(len(pts))
    at, dirs = [], []
    for i in range(1, len(pts)):
        run[i] = run[par[i]] + np.linalg.norm(way[i])
        tip = not kids[i]
        if rad[i] < .0135 and (tip or run[i] >= gap):
            run[i] = 0
            d = way[i] / max(np.linalg.norm(way[i]), 1e-9)
            if not tip:                                                  # a side shoot leaves the branch at an angle
                side = np.cross(d, rng.normal(0, 1, 3))
                d = d * .55 + side / max(np.linalg.norm(side), 1e-9) * .8
            at.append(pts[i])
            dirs.append(d + [0, 0, .12 - droop] + rng.normal(0, .16, 3))
    at, dirs = np.array(at), np.array(dirs)
    put(P.m, rng, at, dirs, rng.uniform(*twig_size, len(at)), leaf, "twig_photo")
    print(f"{name}: {len(pts)} pieces of wood, {len(at)} twigs, {sum(len(t) for t in P.m.T):,} triangles")
    return P.done()


def egg(n, H, R, low, wide=.5, power=.5):
    """A crown between the heights low and H, widest at the share `wide` of it."""
    def make(rng):
        a, u, k = rng.uniform(0, 2 * np.pi, n), rng.random(n) ** power, rng.random(n)
        prof = np.where(k < wide, np.sqrt(np.clip(1 - ((wide - k) / wide) ** 2 * .82, 0, 1)), np.sqrt(np.clip(1 - ((k - wide) / (1 - wide)) ** 2, 0, 1)))
        bumps = 1 + .16 * np.sin(3 * a + k * 5) + .10 * np.sin(5 * a - k * 9)
        return np.c_[u * R * prof * bumps * np.cos(a), u * R * prof * bumps * np.sin(a), low + (H - low) * k]
    return make


def vase(n, H, R, low):
    """Like a zelkova: narrow where it begins, widest near the top, flat above."""
    def make(rng):
        a, u, k = rng.uniform(0, 2 * np.pi, n), rng.random(n) ** .45, rng.random(n) ** .8
        prof = np.where(k < .72, .28 + .72 * (k / .72) ** .8, np.sqrt(np.clip(1 - ((k - .72) / .28) ** 2 * .93, 0, 1)))
        bumps = 1 + .14 * np.sin(4 * a + k * 4) + .08 * np.sin(7 * a)
        return np.c_[u * R * prof * bumps * np.cos(a), u * R * prof * bumps * np.sin(a), low + (H - low) * k]
    return make


def all_():
    """The trees of the course; the heights leave room for a car under every crown."""
    yield tree("tree_a", 11, vase(820, 7.4, 2.05, 2.55), 2.1, 2.6, .115)
    yield tree("tree_b", 12, egg(900, 7.0, 1.95, 2.45, .45), 2.2, 3.9, .125, leaf="leaf_photo_dark", gap=.17)
    yield tree("tree_c", 13, vase(700, 6.5, 1.85, 2.45), 2.1, 2.4, .10)
    yield tree("tree_d", 14, egg(700, 6.2, 1.55, 2.35, .4), 2.1, 4.1, .095, leaf="leaf_photo_dark")
    yield tree("tree_e", 15, egg(560, 5.4, 1.5, 2.2, .5), 1.9, 2.6, .08, leaf="leaf_photo_young")


def bush(m, rng, x, y, z, r, h, near=True):
    """A clipped bush that stands on z; far ones have fewer and larger twigs."""
    size, inset = (.30, .11) if near else (.5, .17)
    n = int((150 if near else 60) * 2 * np.pi * r * h)
    u = rng.normal(0, 1, (n, 3))
    u[:, 2] = np.abs(u[:, 2]) * 1.2 - .15
    u /= np.linalg.norm(u, axis=1)[:, None]
    lumps = 1 + .07 * np.sin(3 * np.arctan2(u[:, 1], u[:, 0]) + rng.uniform(0, 6)) + .05 * np.sin(7 * u[:, 2] + rng.uniform(0, 6))
    at = [x, y, z + h * .38] + u * [max(r - inset, .05), max(r - inset, .05), max(h * .62 - inset, .05)] * (lumps * rng.uniform(.75, 1.05, n))[:, None]
    put(m, rng, at, u + [0, 0, .35] + rng.normal(0, .35, (n, 3)), rng.uniform(.82, 1.18, n) * size, "leaf_photo_hedge" if near else "leaf_photo_dark", "twig_photo")


def hedge():
    """2 m of clipped hedge along x, high enough to hide a car behind the corner."""
    rng = street.rng_of("hedge of twigs")
    P, L, W, H = Part("hedge"), 2.0, .7, 1.25
    P.b(X, -L / 2 + .06, L / 2 - .06, -W / 2 + .16, W / 2 - .16, 0, H - .16, "hedge_core", .05)
    n = 1500
    kind = rng.random(n)
    u, v = rng.uniform(-1, 1, n), rng.random(n)
    flat = np.zeros(n)
    long_ = np.c_[u * L / 2, np.where(kind < .36, -1, 1) * (W / 2 - .17), .02 + v * (H - .17)]
    top = np.c_[u * L / 2, (v - .5) * (W - .3), np.full(n, H - .18)]
    ends = np.c_[np.where(u < 0, -1, 1) * (L / 2 - .1), (np.abs(u) - .5) * (W - .3), .02 + v * (H - .17)]
    at = np.where((kind < .72)[:, None], long_, np.where((kind < .92)[:, None], top, ends))
    out = np.where((kind < .72)[:, None], np.c_[flat, np.where(kind < .36, -1.0, 1.0), flat + .55], np.where((kind < .92)[:, None], np.c_[flat, flat, flat + 1], np.c_[np.where(u < 0, -1.0, 1.0), flat, flat + .5]))
    put(P.m, rng, at + rng.normal(0, .02, (n, 3)), out + rng.normal(0, .3, (n, 3)), rng.uniform(.34, .46, n), "leaf_photo_hedge", "twig_photo")
    print(f"hedge: {n} twigs, {sum(len(t) for t in P.m.T):,} triangles")
    return P.done()
