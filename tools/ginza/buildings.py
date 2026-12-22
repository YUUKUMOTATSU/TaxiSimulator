"""The buildings of the slice: landmarks one by one, the rest of the frontage by type, the city behind in simple form."""
import math

import numpy as np
import shapely

from facade import (HEAVY, LATIN, LATIN_SANS, SANS, SERIF, Part, blade, curtain, floors, glazing, letters, loft, panels, punched, rng_of,
                    roof, room, shade, shopfront, tower_sign)
from kit import Frame, sweep

NEAR = 150.0


def edge(a, b, z=0.0):
    a, b = np.asarray(a, float), np.asarray(b, float)
    return Frame((*a, z), (*(b - a), 0)), float(np.hypot(*(b - a)))


def holed(P, f, rect, holes, mat, depth=.4, d=0.0):
    """Wall panel with openings of any outline (local s,z rings)."""
    import mapbox_earcut as earcut
    s0, s1, z0, z1 = rect
    rs = [np.array([[s0, z0], [s1, z0], [s1, z1], [s0, z1]], float)] + [np.asarray(h, float) for h in holes]
    v = np.vstack(rs)
    t = earcut.triangulate_float64(v, np.cumsum([len(r) for r in rs]).astype(np.uint32)).reshape(-1, 3).astype(int)
    w = f.p(np.c_[v[:, 0], np.full(len(v), d), v[:, 1]])
    g = np.cross(w[t[:, 1]] - w[t[:, 0]], w[t[:, 2]] - w[t[:, 0]]) @ f.n
    t[g < 0] = t[g < 0][:, ::-1]
    P.m.add(w, np.tile(f.n, (len(w), 1)), t, mat)
    for h in rs[1:]:
        c = h.mean(0)
        a, b = h, np.roll(h, -1, 0)
        q = np.stack([np.c_[a[:, 0], np.full(len(a), d), a[:, 1]], np.c_[b[:, 0], np.full(len(a), d), b[:, 1]],
                      np.c_[b[:, 0], np.full(len(a), d - depth), b[:, 1]], np.c_[a[:, 0], np.full(len(a), d - depth), a[:, 1]]], 1)
        m = (a + b) / 2 - c
        for k in range(len(q)):
            P.inside(f, q[k], [-m[k, 0], 0, -m[k, 1]], mat)


def arch(c, w, z0, z1, n=14):
    """Round-headed opening outline."""
    r = w / 2
    a = np.linspace(0, np.pi, n)
    return np.vstack(([[c - r, z0], [c + r, z0]], np.c_[c + r * np.cos(a), z1 - r + r * np.sin(a)]))


# ------------------------------------------------------------------ landmarks
def wako(P, ring, rng):
    """Seiko House: 1932 neo-renaissance in pale granite, curved corner, clock tower."""
    r = np.array(ring)
    path = r[:11]
    st = "granite_beige"
    bays = []
    for i in range(10):
        f, L = edge(path[i], path[i + 1])
        n = max(int(round(L / 4.1)), 1)
        for k in range(n):
            bays.append((f.at(k * L / n), L / n, L < 4))
    for f, L, tight in bays:
        p = .34 if tight else .5                                      # half pilaster
        a, b, c = p, L - p, L / 2
        P.b(f, 0, L, -.5, .1, 0, .75, "granite_dark", .015)
        holed(P, f, (0, L, .75, 5.0), [[(a + .05, .95), (b - .05, .95), (b - .05, 4.55), (a + .05, 4.55)]], st, .45)
        glazing(P, f, a + .05, b - .05, .95, 4.55, d=-.36, cols=1 if tight else 2, rows=(.78,), frame="bronze", w=.07, glass="glass_shop", rng=rng)
        P.b(f, a, b, -.42, .03, .86, .95, "bronze", .01)
        w = "room_warm"
        P.inside(f, [[a, -1.9, .8], [b, -1.9, .8], [b, -1.9, 4.7], [a, -1.9, 4.7]], [0, 1, 0], w)
        P.inside(f, [[a, -.4, .9], [b, -.4, .9], [b, -1.9, .9], [a, -1.9, .9]], [0, 0, 1], "room_stone")
        P.inside(f, [[a, -.4, 4.6], [b, -.4, 4.6], [b, -1.9, 4.6], [a, -1.9, 4.6]], [0, 0, -1], "room_white")
        for q in (a + .3, b - .3):
            P.b(f, q - .05, q + .05, -.7, -.6, 4.5, 4.58, "lit_shop", .004)
        for q in np.linspace(a + .45, b - .45, 2 if tight else 4):
            h = rng.uniform(.35, .9)
            P.b(f, q - .16, q + .16, -1.25, -.93, .9, .9 + h, "room_white", .008)
            P.b(f, q - .06, q + .06, -1.14, -1.03, .9 + h, .9 + h + .15, "room_dark", .02)
            P.b(f, q - .03, q + .03, -1.03, -1.015, .9 + h + .04, .9 + h + .1, "gold", .01)
        # second and third storey behind one arched order
        wa = (b - a) * (.86 if tight else .8)
        holed(P, f, (0, L, 6.1, 14.6), [arch(c, wa, 7.0, 13.6)], st, .5)
        glazing(P, f, c - wa / 2 - .05, c + wa / 2 + .05, 7.0, 13.65, d=-.44, cols=2 if tight else 3, rows=(.3, .42, .62, .8), frame="bronze", w=.06, glass="glass", rng=rng)
        P.b(f, c - wa / 2, c + wa / 2, -.47, -.38, 9.6, 10.5, "bronze", .01)
        room(P, f, .15, L - .15, 6.9, 10.0, rng, "shop", d=-.55, depth=4.5)
        room(P, f, .15, L - .15, 10.3, 14.2, rng, "shop", d=-.55, depth=4.5)
        ao = arch(c, wa + .34, 7.0, 13.77, 16)[1:]
        ao = np.vstack((ao, [[c - (wa + .34) / 2, 7.0]]))
        for u, v in zip(ao[:-1], ao[1:]):                              # moulded surround
            m = (u + v) / 2
            t = (v - u) / np.linalg.norm(v - u)
            g = Frame(f.p([m[0], 0, m[1]]), f.t * t[0] + f.up * t[1], f.n, np.cross(f.n, f.t * t[0] + f.up * t[1]) * -1)
            l = np.linalg.norm(v - u) / 2 + .012
            P.b(g, -l, l, -.02, .07, -.09, .09, st, .012)
        P.b(f, c - .2, c + .2, 0, .14, 13.62, 14.3, st, .02)            # keystone
        P.b(f, c - wa / 2 - .15, c + wa / 2 + .15, -.45, .13, 6.82, 7.0, st, .015)
        # fourth to sixth storey
        ww = (b - a) * .84
        hs = [(c - ww / 2, c + ww / 2, z, z + 2.15) for z in (15.9, 18.95, 22.0)]
        P.m.wall(f, L, 25.1, hs, st, depth=.36, z0=15.3)
        for q, h in enumerate(hs):
            glazing(P, f, *h, d=-.3, cols=2, rows=(.7,), frame="bronze", w=.05, rng=rng)
            shade(P, f, h[0] + .05, h[1] - .05, h[2] + .05, h[3] - .05, -.42, rng)
            P.b(f, h[0] - .06, h[1] + .06, -.3, .09, h[2] - .12, h[2], st, .012)
            P.b(f, h[0] + .12, h[1] - .12, 0, .035, h[2] - .72, h[2] - .22, st, .012)
            room(P, f, .15, L - .15, h[2] - .7, h[3] + .25, rng, "office", d=-.45, depth=4)
        hs = [(c - ww * .42, c + ww * .42, 27.0, 28.5)]
        P.m.wall(f, L, 29.4, hs, st, depth=.3, z0=26.4)
        glazing(P, f, *hs[0], d=-.25, cols=2, frame="bronze", w=.05, rng=rng)
        room(P, f, .15, L - .15, 26.5, 29.0, rng, "office", d=-.4, depth=3.5)
        # rusticated piers, pilasters with base and capital
        zs = np.arange(.76, 5.0, .53)
        for s0, s1 in ((0, a), (b, L)):
            for z in zs:
                P.b(f, s0 + (.008 if s0 else 0), s1 - (0 if s0 else .008), -.02, .075, z + .008, min(z + .53, 5.0) - .008, st, .014)
            for z0, z1, o in ((6.1, 14.6, .16), (15.3, 25.1, .13)):
                for z in np.arange(z0 + .55, z1 - .7, 1.18):
                    P.b(f, s0 + (.07 if s0 else 0), s1 - (0 if s0 else .07), -.02, o, z + .005, min(z + 1.18, z1 - .62) - .005, st, .01)
                P.b(f, s0 + (.02 if s0 else 0), s1 - (0 if s0 else .02), -.02, o + .06, z0, z0 + .55, st, .02)
                P.b(f, s0 + (.03 if s0 else 0), s1 - (0 if s0 else .03), -.02, o + .05, z1 - .62, z1 - .5, st, .015)
                P.b(f, s0 + (.0 if s0 else 0), s1, -.02, o + .1, z1 - .5, z1, st, .03)
        n = max(int(L / .3), 3)                                        # dentils
        x = (np.arange(n) + .5) * L / n
        P.bb(f, np.c_[x - .075, np.full(n, .1), np.full(n, 25.42)], np.c_[x + .075, np.full(n, .36), np.full(n, 25.66)], st, .008)
        n = max(int(L / .36), 3)                                       # balustrade
        x = (np.arange(n) + .5) * L / n
        for q in x:
            P.m.lathe(f.at(q, -.05, 30.0), [(.08, 0), (.08, .06), (.045, .1), (.085, .3), (.045, .58), (.07, .64), (.07, .7)], st, 10)
        for q in (0, L):
            P.b(f, q - .22 if q else 0, q if q else .22, -.25, .16, 29.95, 30.95, st, .015)
    crv = path
    sweep(P.m, crv, [(.0, 4.95), (.1, 4.98), (.1, 5.35), (.13, 5.4), (.13, 5.62), (.2, 5.68), (.3, 5.8), (.42, 5.86), (.42, 6.0), (.0, 6.12)], st)
    sweep(P.m, crv, [(.0, 14.58), (.16, 14.62), (.16, 14.9), (.26, 15.0), (.32, 15.12), (.32, 15.22), (0, 15.32)], st)
    sweep(P.m, crv, [(.0, 25.05), (.1, 25.08), (.1, 25.4), (.12, 25.68), (.4, 25.72), (.46, 25.86), (.66, 25.95), (.72, 26.12), (.72, 26.26), (.0, 26.45)], st)
    sweep(P.m, crv, [(.0, 29.35), (.12, 29.4), (.2, 29.6), (.34, 29.7), (.34, 29.86), (0, 30.0), (-.3, 30.0)], st)
    sweep(P.m, crv, [(-.2, 30.7), (.12, 30.7), (.15, 30.76), (.15, 30.9), (-.22, 30.92)], st)
    letters(P, bays[-3][0], bays[-3][1] / 2, 5.5, "WAKO", .34, "bronze", d=.14, font=LATIN, depth=.04)
    f, L = edge(r[10], r[11])
    P.m.wall(f, L, 30.0, [], "stucco")
    f, L = edge(r[11], r[0])
    P.m.wall(f, L, 30.0, [], "stucco")
    roof(P, r, 30.0, rng, parapet=.2, mat=st)
    # clock tower
    c = np.array([27.9, 22.0])
    o = np.array([-1, -1]) / math.sqrt(2)
    F = Frame((*c, 30.0), (-o[1], o[0], 0))
    if F.n[:2] @ o < 0:
        F = Frame((*c, 30.0), (o[1], -o[0], 0))

    def tier(h0, z0, z1, mat=st):
        P.b(F, -h0, h0, -h0, h0, z0, z1, mat, .03)
    tier(3.3, 0, 1.2)
    tier(3.05, 1.2, 3.4)
    for z, w in ((3.4, 3.35), (3.6, 3.5), (3.8, 3.3)):
        tier(w, z, z + .2)
    tier(2.55, 4.0, 8.6)
    for z, w in ((8.6, 2.75), (8.8, 2.95), (9.02, 3.1), (9.24, 2.8)):
        tier(w, z, z + .22)
    for a in (-1, 1):                                                  # corner piers and urns
        for b in (-1, 1):
            P.b(F, a * 2.55 - .32, a * 2.55 + .32, b * 2.55 - .32, b * 2.55 + .32, 4.0, 8.6, st, .03)
            P.m.lathe(F.at(a * 2.65, b * 2.65, 9.46), [(.24, 0), (.24, .12), (.1, .2), (.26, .5), (.22, .72), (.08, .84), (.05, 1.05), (.0001, 1.15)], st, 14)
    tier(2.2, 9.46, 10.3)
    P.m.lathe(F.at(0, 0, 10.3), [(2.05, 0), (2.0, .2), (1.7, .55), (1.2, .95), (.7, 1.25), (.42, 1.4), (.42, 1.9), (.55, 1.95), (.5, 2.1), (.2, 2.5), (.09, 2.7), (.07, 4.4), (.0001, 4.45)], "copper_green", 8, 20)
    for k in range(4):
        g = F.turn(90 * k).at(0, 2.55, 6.3)
        disc = Frame(g.o, g.t, -g.up, g.n)
        P.m.lathe(disc, [(1.5, 0), (1.5, .08), (1.44, .14), (1.32, .15), (1.26, .1), (1.26, .02)], "bronze", 48, 25)
        P.m.lathe(disc, [(1.27, .03), (.0001, .03)], "clock_face", 48)
        for h in range(12):
            a = math.radians(30 * h)
            q = Frame(disc.o + (g.t * math.sin(a) + g.up * math.cos(a)) * 1.06, g.t * math.cos(a) - g.up * math.sin(a), g.n, g.t * math.sin(a) + g.up * math.cos(a))
            P.b(q, -.035, .035, .03, .05, -.13, .13, "black", .004)
        for a, l, w in ((math.radians(300), .7, .06), (math.radians(60), 1.02, .042)):
            q = Frame(disc.o, g.t * math.cos(a) - g.up * math.sin(a), g.n, g.t * math.sin(a) + g.up * math.cos(a))
            P.b(q, -w, w, .06, .08, -.2, l, "black", .006)


def lattice(P, path, z0, z1, w, h, mat, off, dep=.34, bar=.2):
    """White folded lozenge screen on a curved wall (Ginza Place)."""
    p = np.asarray(path, float)
    e = np.diff(p, axis=0)
    l = np.hypot(*e.T)
    S = np.r_[0, np.cumsum(l)]
    nor = np.c_[e[:, 1], -e[:, 0]] / l[:, None]

    def at(s, z, extra=0.0):
        i = np.clip(np.searchsorted(S, s, "right") - 1, 0, len(l) - 1)
        u = (s - S[i]) / l[i]
        q = p[i] + (p[i + 1] - p[i]) * u[..., None]
        w_ = np.clip((u - .5) * 2, -1, 1)
        j = np.clip(i + np.sign(w_).astype(int), 0, len(l) - 1)
        n = nor[i] * (1 - np.abs(w_) / 2)[..., None] + nor[j] * (np.abs(w_) / 2)[..., None]
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        o = off(z) + extra
        return np.concatenate((q + n * np.asarray(o)[..., None], z[..., None]), -1), np.concatenate((n, np.zeros(n.shape[:-1] + (1,))), -1)
    ns, nz = int(round(S[-1] / w)), int(round((z1 - z0) / h))
    w, h = S[-1] / ns, (z1 - z0) / nz
    A, B = [], []
    for j in range(nz):
        for i in range(ns):
            c = ((i + .5) * w, z0 + (j + .5) * h)
            t, b, le, ri = (c[0], c[1] + h / 2), (c[0], c[1] - h / 2), (c[0] - w / 2, c[1]), (c[0] + w / 2, c[1])
            A += [le, t, ri, b]
            B += [t, ri, b, le]
    A, B = np.array(A), np.array(B)
    v, n, t = [], [], []
    k = 0
    pa, na = at(A[:, 0], A[:, 1])
    pb, nb = at(B[:, 0], B[:, 1])
    d = pb - pa
    d /= np.linalg.norm(d, axis=1)[:, None]
    for sgn in (1, -1):
        sa, sb = np.cross(na, d) * sgn, np.cross(nb, d) * sgn
        half = bar / 2
        r0, r1 = pa + na * dep, pb + nb * dep                            # ridge in front, feet behind
        f0, f1 = pa + sa * half * 1.4, pb + sb * half * 1.4
        q = np.stack((r0, r1, f1, f0) if sgn > 0 else (r1, r0, f0, f1), 1)
        g = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
        o = (g * sa).sum(1) + (g * na).sum(1) * .3 < 0
        q[o] = q[o][:, ::-1]
        P.m.quads(q, mat)


def ginza_place(P, ring, rng):
    r = np.array(ring)
    path = np.vstack((r[0], r[1], r[2], r[3], r[4], [-40.0, -13.17]))
    H = 56.0

    def wave(z):
        z = np.asarray(z, float)
        return .25 + 1.35 * np.clip((z - 15) / 5, 0, 1) ** 1.2 * (.55 + .45 * np.cos((z - 20) / 11.5 * np.pi)) + .4 * np.clip((z - 45) / 11, 0, 1)
    segs = [edge(path[i], path[i + 1]) for i in range(5)]
    for i, (f, L) in enumerate(segs):
        n = max(int(L / 2.4), 1)
        glazing(P, f, 0, L, .1, 9.6, d=-.5, cols=n, rows=(.42,), frame="steel", w=.06, glass="glass_shop", rng=rng)
        P.b(f, 0, L, -.9, -.3, 0, .1, "granite_dark", .01)
        room(P, f, 0, L, .05, 4.6, rng, "shop", depth=9, d=-.8, lit=True, sides=False)
        room(P, f, 0, L, 5.1, 9.5, rng, "shop", depth=8, d=-.8, lit=True, sides=False)
        P.b(f, -.05, L + .05, -.6, -.42, 4.55, 5.1, "panel_white", .01)
        P.b(f, -.1, L + .1, -3.2, .5, 9.6, 10.6, "panel_white", .03)
        P.b(f, 0, L, .47, .52, 10.6, 11.7, "steel", .006)
        P.pane(f, 0, L, 10.65, 11.6, .4, "glass_shop")
        glazing(P, f, 0, L, 10.6, 14.3, d=-2.6, cols=n, frame="alu_dark", w=.06, glass="glass", rng=rng)
        room(P, f, 0, L, 10.6, 14.2, rng, "food", depth=6, d=-2.8, lit=True, sides=False)
        P.b(f, -.1, L + .1, -3.2, .3, 14.3, 15.0, "panel_white", .03)
        for q in np.arange(.8, L, 1.6):
            P.b(f, q - .06, q + .06, -1.4, -1.28, 14.28, 14.3, "lit_shop", .002)
        curtain(P, f, 0, L, 15.0, H - .4, 9, rng, bay=2.2, glass="glass_grey", spandrel="panel_white", d=-.9, depth=4.5, kind="office")
    lattice(P, path, 15.0, H + 1.2, 1.12, 1.55, "panel_white", wave)
    sweep(P.m, path, [(-.6, H), (float(wave(H)) + .2, H + 1.1), (float(wave(H)) + .2, H + 1.4), (-.6, H + 1.4)], "panel_white")
    letters(P, segs[4][0], segs[4][1] * .62, 10.1, "GINZA PLACE", .5, "sign_white", d=.52, font=LATIN_SANS, depth=.05)
    b = [[-40.0, -13.17], *r[5:12], *r[12:], ]
    f, L = edge(b[0], b[1])
    f2, L2 = edge(r[6], r[7])
    shopfront(P, f, 0, L, 5.6, rng, "サッポロ銀座", kind="food", fascia="panel_white", pier="panel_white", ink="black", size=.5)
    curtain(P, f, 0, L, 5.6, 50, 10, rng, bay=1.4, glass="glass_grey", frame="alu", spandrel="panel_white", fin=.22, fin_mat="panel_white")
    P.m.wall(edge(r[5], r[6])[0], .76, 50, [], "tile_white")
    shopfront(P, f2, 0, L2, 5.0, rng, "CARTIER", font=LATIN, fascia="granite_light", pier="granite_light", ink="gold", size=.6, kind="jewel")
    punched(P, f2, 0, L2, 5.0, 50, 11, rng, mat="limestone", bay=2.5, ww=.6, wh=.62, frame="bronze")
    f3, L3 = edge(r[8], r[9])
    shopfront(P, f3, 0, L3, 5.0, rng, "銀座の履物", font=SERIF, kind="goods", size=.5)
    punched(P, f3, 0, L3, 5.0, 50, 11, rng, mat="tile_grey", clad="wall", bay=2.3, kind="food")
    plain(P, r, [(7, 8), (9, 10), (10, 11), (11, 12), (12, 13), (13, 14), (14, 15), (15, 16), (16, 17), (17, 18), (18, 19), (19, 20), (20, 21), (21, 22), (22, 0)], 50, "panel_grey")
    roof(P, r[[4, 5, *range(6, 23), 0, 1, 2, 3]], 50, rng, mat="panel_white")


def plain(P, r, es, H, mat, z0=0.0):
    for a, b in es:
        f, L = edge(r[a], r[b])
        P.m.wall(f, L, H, [], mat, z0=z0)


def slits(P, f, L, z0, z1, n, rng, pitch=.78, mat="panel_white", glass="glass_grey", dens=.42):
    """Department-store wall: white ceramic panels and storey-high slit windows set out irregularly."""
    k = max(int(round(L / pitch)), 1)
    w = L / k
    P.b(f, 0, L, -.5, -.42, z0, z1, "room_white", .004)
    for a, b in floors(z0, z1, n):
        m = (a + b) / 2 if rng.random() < 0 else None
        for i in range(k):
            for u, v in ((a, (a + b) / 2), ((a + b) / 2, b)):
                s = i * w
                if rng.random() < dens:
                    q = w * .46
                    P.b(f, s + .006, s + (w - q) / 2, -.16, .0, u + .006, v - .006, mat, .008)
                    P.b(f, s + (w + q) / 2, s + w - .006, -.16, .0, u + .006, v - .006, mat, .008)
                    P.pane(f, s + (w - q) / 2, s + (w + q) / 2, u, v, -.13, glass)
                    P.b(f, s + (w - q) / 2, s + (w + q) / 2, -.41, -.39, u + .1, v - .1, "lit_dim" if rng.random() < .6 else "room_warm", .004)
                else:
                    P.b(f, s + .006, s + w - .006, -.16, .0 + (.05 if rng.random() < .3 else 0), u + .006, v - .006, mat, .01)


def mitsukoshi(P, ring, rng):
    r = np.array(ring)
    H = 47.0
    for i, (a, b) in enumerate(((2, 3), (3, 4), (4, 5))):
        f, L = edge(r[a], r[b])
        if i != 1:
            slits(P, f, L, 6.4, H, 9, rng)
        else:
            curtain(P, f, 0, L, 6.4, H, 9, rng, bay=1.3, frame="alu", glass="glass_blue", spandrel="panel_white", fin=.18, fin_mat="panel_white", kind="shop", sp=.14)
            P.b(f, L / 2 - 2.6, L / 2 + 2.6, .2, .45, 33.5, 41.5, "panel_white", .03)
            letters(P, f, L / 2, 38.6, "三越", 2.5, "cloth_b", d=.46, font=SERIF, depth=.12)
            letters(P, f, L / 2, 35.4, "MITSUKOSHI", .72, "cloth_b", d=.46, font=LATIN, depth=.06)
        n = max(int(round(L / 11.5)), 1)
        for k in range(n):
            shopfront(P, f, k * L / n, (k + 1) * L / n, 6.4, rng, ["GINZA MITSUKOSHI", "GUCCI", "TASAKI", "資生堂", "GINZA MITSUKOSHI"][(k + i * 2) % 5], font=LATIN if k % 5 != 3 else SERIF,
                      pier="granite_dark", fascia="granite_light", ink="black", size=.5, kind="fashion" if k % 3 else "jewel", fh=1.5, canopy=0, bay=3.1)
        P.b(f, -.2, L + .2, -.1, 1.7, 4.86, 5.12, "steel", .02)
        for q in np.arange(1, L, 1.8):
            P.b(f, q - .07, q + .07, .8, .94, 4.845, 4.86, "lit_shop", .002)
    f, L = edge(r[11], r[12])
    slits(P, f, L, 6.0, H, 9, rng)
    for k in range(4):
        shopfront(P, f, k * L / 4, (k + 1) * L / 4, 6.0, rng, "", fascia="granite_light", kind="fashion", bay=3.2)
    plain(P, r, [(0, 1), (1, 2), (5, 6), (6, 7), (7, 8), (8, 9), (9, 10), (10, 11), (12, 13), (13, 0)], H, "panel_cream")
    roof(P, r, H, rng, mat="panel_white", parapet=1.8)


def mikimoto(P, ring, rng):
    """40,000 small glass tiles, no two quite in the same plane."""
    r = np.array(ring)
    H = 55.0
    f, L = edge(r[7], r[0])
    shopfront(P, f, 0, L, 6.6, rng, "MIKIMOTO", font=LATIN, size=.95, kind="jewel", pier="tile_shimmer", fascia="tile_shimmer", ink="steel", fh=1.9, bay=4)
    W = []
    for a, b in floors(6.6, H, 11):
        for _ in range(3):
            c, w = rng.uniform(1.5, L - 1.5), rng.uniform(.9, 2.2)
            W.append((c - w / 2, c + w / 2, a + 1.0, b - .7))
    tw, th = .33, .92
    nx, nz = int(L / tw), int((H - 6.6) / th)
    x, z = np.meshgrid(np.arange(nx) * L / nx, 6.6 + np.arange(nz) * (H - 6.6) / nz, indexing="ij")
    x, z = x.ravel(), z.ravel()
    c = np.c_[x + tw / 2, z + th / 2]
    k = np.ones(len(x), bool)
    for w in W:
        k &= ~((c[:, 0] > w[0]) & (c[:, 0] < w[1]) & (c[:, 1] > w[2]) & (c[:, 1] < w[3]))
    x, z = x[k], z[k]
    t = rng.normal(0, .02, (len(x), 2))
    wv = .06 * np.sin(z * .45 + x * .5) + .06
    q = np.stack([np.c_[x + a * L / nx - (a * 2 - 1) * .006, wv + t[:, 0] * (a - .5) + t[:, 1] * (b - .5) * 2, z + b * (H - 6.6) / nz - (b * 2 - 1) * .006] for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))], 1)
    P.m.quads(f.p(q), "tile_shimmer")
    P.m.wall(f, L, H, W, "panel_grey", depth=.4, d=-.06, z0=6.6)
    for w in W:
        glazing(P, f, *w, d=-.3, frame="steel", w=.04, glass="glass_grey")
    for a, b in floors(6.6, H, 11):
        room(P, f, .2, L - .2, a + .1, b - .3, rng, "salon", d=-.5)
    plain(P, r, [(i, (i + 1) % 8) for i in range(7)], H, "panel_grey")
    roof(P, r, H, rng, mat="panel_grey")


def tiffany(P, ring, rng):
    r = np.array(ring)
    H = 44.0
    f, L = edge(r[2], r[3])
    shopfront(P, f, 0, L, 6.2, rng, "TIFFANY & CO.", font=LATIN, size=.72, kind="jewel", pier="granite_dark", fascia="granite_dark", ink="sign_white", fh=1.5, bay=3)
    curtain(P, f, 0, L, 6.2, H, 9, rng, bay=1.6, glass="glass", spandrel="panel_white", d=-.7, kind="salon", depth=4)
    nx, nz = 7, 24
    for i in range(nx):
        for j in range(nz):
            c = f.p([(i + .5) * L / nx, .1, 6.2 + (j + .5) * (H - 6.2) / nz])
            a, b = math.radians(rng.uniform(-13, 13)), math.radians(rng.uniform(-9, 9))
            t = f.t * math.cos(a) + f.n * math.sin(a)
            n = f.n * math.cos(a) - f.t * math.sin(a)
            g = Frame(c, t, n * math.cos(b) + f.up * math.sin(b), f.up * math.cos(b) - n * math.sin(b))
            w, h = L / nx / 2 - .04, (H - 6.2) / nz / 2 - .04
            for q0, q1, z0, z1 in ((-w, w, -h, -h + .035), (-w, w, h - .035, h), (-w, -w + .035, -h, h), (w - .035, w, -h, h)):
                P.b(g, q0, q1, -.03, .03, z0, z1, "steel", .004)
            P.pane(g, -w, w, -h, h, 0, "glass_frost")
    e, l = edge(r[1], r[2])
    punched(P, e, 0, l, 5.5, H, 9, rng, mat="panel_grey", bay=3.2, clad="wall", frame="alu_dark", ww=.7)
    shopfront(P, e, l - 14, l, 5.5, rng, "", kind="goods", bay=3)
    P.m.wall(e, l - 14, 5.5, [], "granite_dark")
    plain(P, r, [(0, 1), (3, 4), (4, 5), (5, 0)], H, "stucco")
    roof(P, r, H, rng)


def rebuilding(P, rng):
    """The San-ai corner is a building site: hoarding, scaffold sheets, steel, tower crane."""
    ring = np.array([[-37.5, 14.6], [-21.8, 14.6], [-18.4, 18.0], [-18.4, 29.0], [-37.5, 29.0]])
    H = 38.5
    for i in range(5):
        f, L = edge(ring[i], ring[(i + 1) % 5])
        n = max(int(round(L / .9)), 1)
        x = np.arange(n) * L / n
        P.bb(f, np.c_[x + .004, np.zeros(n), np.zeros(n)], np.c_[x + L / n - .004, np.full(n, .05), np.full(n, 3.0)], "panel_white", .008)
        P.b(f, 0, L, -.02, .07, 2.96, 3.06, "alu", .01)
        P.b(f, 0, L, -.02, .07, 0, .1, "alu", .01)
        g = Frame(f.p([0, -.9, 0]), f.t)
        fl = np.arange(3.2, H, 1.8)
        nb = max(int(round((L - .4) / 1.8)), 1)
        for s in np.linspace(.2, L - .2, nb + 1):
            for d in (0, -.9):
                P.m.cyl(g.at(s, d, 0), .024, 3.0, H + 1.0, "galv", 8)
        for z in fl:
            P.b(g, .2, L - .2, -.85, -.1, z - .02, z + .02, "galv", .004)
            for o in (.45, .9):
                P.m.tube(g.p([[.2, -.9, z + o], [L - .2, -.9, z + o]]), .021, "galv", 6)
        for z0, z1 in zip(fl[:-1:3], list(fl[3::3]) + [H]):               # sheets, laced and slightly slack
            for j in range(nb):
                a, b = .2 + j * (L - .4) / nb, .2 + (j + 1) * (L - .4) / nb
                u, v = np.meshgrid(np.linspace(0, 1, 5), np.linspace(0, 1, 9), indexing="ij")
                bulge = .07 * np.sin(u * np.pi) * np.sin(v * np.pi) * rng.uniform(-.6, 1.4) + .06
                q = g.p(np.stack((a + .01 + (b - a - .02) * u, bulge, z0 + .01 + (z1 - z0 - .02) * v), -1))
                P.m.quads(np.stack((q[:-1, :-1], q[1:, :-1], q[1:, 1:], q[:-1, 1:]), 2).reshape(-1, 4, 3), "mesh_sheet")
    f, L = edge(ring[0], ring[1])
    P.b(f, 1.2, 3.4, .05, .09, .9, 2.5, "panel_white", .008)
    letters(P, f, 2.3, 2.3, "建築工事のお知らせ", .17, "black", d=.095, font=SANS, depth=.006)
    for k in range(6):
        P.b(f, 1.35, 3.25, .091, .094, 1.05 + k * .19, 1.058 + k * .19, "black", .001)
    letters(P, f, 9.5, 1.7, "安全第一", .8, "cloth_e", d=.055, font=HEAVY, depth=.01)
    c = (-29.0, 22.5)
    F = Frame((*c, 0), (1, 0, 0))
    for a in (-.8, .8):
        for b in (-.8, .8):
            P.b(F, a - .07, a + .07, b - .07, b + .07, 30, 58, "red_post", .01)
    zz = np.arange(30, 58, 1.6)
    for i, z in enumerate(zz):
        for g in (F, F.turn(90)):
            for d in (-.8, .8):
                P.m.tube(g.p([[-.8, d, z], [.8, d, z + 1.6]] if i % 2 else [[.8, d, z], [-.8, d, z + 1.6]]), .035, "red_post", 6)
    P.b(F, -1.3, 1.3, -1.3, 1.3, 58, 60.2, "panel_white", .05)
    j = Frame((*c, 59.5), (math.cos(.5), math.sin(.5), 0))
    top = lambda s: [s, 0, s * .55]
    for d in (-.55, .55):
        P.m.tube(j.p([[1, d, .5], [30, d * .4, 17]]), .07, "red_post", 8)
    P.m.tube(j.p([[1, 0, 1.7], [30, 0, 17.4]]), .07, "red_post", 8)
    for k in range(18):
        s = 1 + k * 1.6
        P.m.tube(j.p([[s, -.55 * (1 - k * .03), .5 + (s - 1) * .569], [s + .8, 0, 1.7 + (s - .2) * .54], [s + 1.6, .55 * (1 - k * .03), .5 + (s + .6) * .569]]), .035, "red_post", 6)
    P.b(j, -5, -1, -.9, .9, -.3, 1.4, "concrete", .05)
    P.m.tube(j.p([[29.6, 0, 17], [29.6, 0, -12]]), .012, "black", 6)


# ------------------------------------------------------------- ordinary fronts
def names_in(site, ring, k=14):
    g = shapely.Polygon(ring)
    o, seen = [], set()
    for p in sorted(site["places"], key=lambda p: -p["conf"]):
        n = p["name"].strip()
        if 2 <= len(n) <= 18 and n not in seen and g.contains(shapely.Point(p["p"])) and all(ord(c) < 0xac00 or ord(c) > 0xd7a3 for c in n):
            seen.add(n)
            o.append(n)
        if len(o) >= k:
            break
    return o


INK = [("sign_white", "cloth_b"), ("sign_white", "black"), ("sign_warm", "black"), ("cloth_a", "sign_white"), ("sign_white", "cloth_e"),
       ("cloth_f", "sign_warm"), ("cloth_b", "sign_white"), ("sign_white", "cloth_a"), ("sign_yellow", "black"), ("sign_teal", "black")]


def tenants(names, n, rng):
    o = []
    for i in range(n):
        t = names[i % len(names)] if names else "銀座"
        bg, fg = INK[rng.integers(len(INK))]
        o.append((t, bg, fg, [SANS, SERIF, HEAVY][rng.integers(3)] if any(ord(c) > 0x2fff for c in t) else [LATIN, LATIN_SANS][rng.integers(2)]))
    return o


SPEC = {   # frontage on Chuo-dori: style, height, storeys, shop fascia
    766: dict(h=33, n=8, st="tile", mat="tile_brown", shop="銀座木村家", font=SERIF, kind="sweets", fascia="tile_brown", ink="sign_warm", tower=("銀座木村家", "cloth_c", "cloth_b"), room="food"),
    767: dict(h=41, n=9, st="louvre", mat="alu", glass="glass", shop="山野楽器", font=SANS, kind="goods", fascia="panel_white", ink="black", sub="GINZA 4-CHOME", room="shop"),
    732: dict(h=34, n=8, st="stone", mat="limestone", shop="銀座ヨシノヤ", font=SERIF, kind="goods", fascia="granite_dark", ink="gold", bay=3.0),
    733: dict(h=36, n=9, st="stone", mat="granite_light", shop="教文館", font=SERIF, kind="goods", fascia="granite_light", ink="black", bay=2.6, blade=5, sub="BOOKS KYOBUNKWAN"),
    720: dict(h=38, n=9, st="tile", mat="tile_white", shop="銀座よしや", font=SERIF, kind="sweets", blade=7, bay=2.2, room="food"),
    721: dict(h=44, n=10, st="glass", glass="glass_bronze", mat="panel_bronze", shop="ギンザアクト", font=SANS, kind="goods", blade=8, fascia="panel_bronze"),
    1029: dict(h=40, n=9, st="tile", mat="tile_brown", shop="鳩居堂", font=SERIF, kind="goods", fascia="tile_brown", ink="gold", bay=3.2, ww=.5),
    1028: dict(h=44, n=10, st="glass", glass="glass_grey", mat="panel_grey", shop="銀座 菊秀", font=SERIF, kind="goods", blade=8),
    1030: dict(h=52, n=11, st="fins", glass="glass_blue", mat="panel_white", shop="LONGCHAMP", font=LATIN_SANS, kind="fashion", fascia="panel_white", ink="black"),
    1031: dict(h=55, n=12, st="glass", glass="glass_grey", mat="alu_dark", shop="iliv", font=LATIN_SANS, kind="jewel", fascia="alu_dark", blade=9),
    1035: dict(h=50, n=9, st="slab", glass="glass", mat="panel_white", shop="GU", font=HEAVY, kind="fashion", fascia="panel_white", ink="sign_blue", size=.8, room="shop"),
    933: dict(h=42, n=8, st="louvre", glass="glass", mat="panel_white", shop="EXITMELSA", font=LATIN_SANS, kind="fashion", fascia="panel_white", ink="black", room="shop", size=.6),
    1042: dict(h=45, n=10, st="glass", glass="glass_bronze", mat="panel_bronze", shop="GINZA CORE", font=LATIN_SANS, kind="fashion", fascia="panel_bronze", ink="sign_white", room="shop", tower=("ギンザコア", "panel_bronze", "sign_white")),
    1038: dict(h=36, n=8, st="tile", mat="tile_grey", shop="GEOX", font=LATIN_SANS, kind="goods", blade=6, bay=2.3),
    1039: dict(h=48, n=10, st="slab", glass="glass", mat="panel_white", shop="FANCL", font=LATIN_SANS, kind="goods", fascia="panel_white", ink="cloth_e", room="shop"),
    1037: dict(h=39, n=9, st="tile", mat="tile_white", shop="銀座ナカヤ", font=SERIF, kind="sweets", blade=7, bay=2.4, room="food"),
    1036: dict(h=50, n=10, st="fins", glass="glass_bronze", mat="bronze", shop="LOEWE", font=LATIN, kind="fashion", fascia="granite_beige", pier="granite_beige", ink="black", size=.7),
    1091: dict(h=54, n=11, st="eaves", glass="glass_grey", mat="steel", shop="GINZA SIX", font=LATIN_SANS, kind="fashion", fascia="panel_grey", ink="sign_white", size=.8, room="shop", fl=6.8),
    931: dict(h=52, n=11, st="glass", glass="glass_blue", mat="alu", shop="GINZA SAPPHIRE", font=LATIN_SANS, kind="jewel"),
    592: dict(h=46, n=9, st="slits", mat="panel_white", shop="MATSUYA GINZA", font=LATIN_SANS, kind="fashion", fascia="panel_white", ink="black", size=.7, fl=6.4),
    730: dict(h=38, n=8, st="glass", glass="glass_frost", mat="steel", shop="", kind="goods", fascia="steel"),
    728: dict(h=44, n=10, st="stone", mat="granite_dark", shop="大黒屋", font=SERIF, kind="goods", blade=6),
}
STY = ["tile", "tile", "glass", "stone", "glass", "fins", "slab"]
TILE = ["tile_white", "tile_grey", "tile_brown", "stucco", "concrete"]


def front(P, f, L, c, rng, first=True, names=()):
    """One street face in the given style, over a shop."""
    h, n = c["h"], c["n"]
    fl = c.get("fl", 5.2)
    k = max(int(round(L / 13)), 1)
    for i in range(k):
        a, b = i * L / k, (i + 1) * L / k
        shopfront(P, f, a, b, fl, rng, c.get("shop", "") if first and i == k // 2 else "", font=c.get("font", SANS), size=min(c.get("size", .55), (L / k - 1) / max(len(c.get("shop", "")) * .75, 1)), kind=c.get("kind", "goods"),
                  fascia=c.get("fascia", "panel_grey"), pier=c.get("pier", "granite_dark"), ink=c.get("ink", "sign_white"), sub=c.get("sub", "") if i == k // 2 and first else "",
                  bay=2.2 if L < 8 else 2.8, pw=.3 if L < 8 else .45)
    st, m, rm = c["st"], c["mat"], c.get("room", "office")
    g = c.get("glass", "glass_grey")
    if st in ("stone", "tile"):
        punched(P, f, 0, L, fl, h, n - 1, rng, mat=m, bay=c.get("bay", 2.9), ww=c.get("ww", .66), wh=.58, clad="panels" if st == "stone" else "wall", kind=rm, frame=c.get("frame", "alu_dark"))
    elif st == "glass":
        curtain(P, f, 0, L, fl, h, n - 1, rng, bay=1.5, glass=g, spandrel=m, kind=rm)
    elif st == "fins":
        curtain(P, f, 0, L, fl, h, n - 1, rng, bay=.95, glass=g, spandrel="panel_grey", fin=.42, fin_mat=m, kind=rm)
    elif st == "slab":
        curtain(P, f, 0, L, fl, h, n - 1, rng, bay=2.0, glass=g, spandrel="panel_white", slab=.22, slab_mat=m, kind=rm, sp=.1)
    elif st == "louvre":
        curtain(P, f, 0, L, fl, h, n - 1, rng, bay=1.8, glass=g, spandrel="panel_grey", louvre=7, louvre_mat=m, kind=rm, sp=.1)
    elif st == "eaves":
        curtain(P, f, 0, L, fl, h, n - 1, rng, bay=1.6, glass=g, spandrel="panel_grey", slab=1.15, slab_mat=m, kind=rm, sp=.12)
    elif st == "slits":
        slits(P, f, L, fl, h, n - 1, rng)
    if first and c.get("blade"):
        q = min(c["blade"], int((h - fl - 2) / 1.2))
        blade(P, f, .35, fl + 1.2, tenants(list(names), q, rng))
    if first and c.get("tower"):
        t, bg, fg = c["tower"]
        tower_sign(P, f, L - .45, fl + 3, t, bg, fg, size=1.35)


def lite(P, f, L, z0, H, n, rng, mat, far):
    """City fabric out of the player's reach: openings, panes, lit or dark rooms, nothing more."""
    fs = floors(z0, H, n)
    if far:
        for a, b in fs:
            h = b - a
            P.m.face(f, 0, L, a, a + h * .42, 0, mat)
            P.m.face(f, 0, L, a + h * .42, b, -.12, "alu_dark" if rng.random() < .6 else "panel_grey")
            P.g.quads(np.array([[f.p([0, -.1, a + h * .42]), f.p([L, -.1, a + h * .42]), f.p([L, -.1, b]), f.p([0, -.1, b])]]), "glass_grey")
        return
    k = max(int(round(L / 2.7)), 1)
    w = L / k
    ww = rng.uniform(.5, .8)
    hs = [(i * w + w * (1 - ww) / 2, (i + 1) * w - w * (1 - ww) / 2, a + (b - a) * .26, a + (b - a) * .84) for a, b in fs for i in range(k)]
    P.m.wall(f, L, H, hs, mat, depth=.16, z0=z0)
    for h in hs:
        r = rng.random()
        P.m.face(f, h[0] - .3, h[1] + .3, h[2] - .3, h[3] + .3, -.75, "blind" if r < .25 else "room_white" if r < .4 else "lit_dim" if r < .62 else "room_dark")
        P.pane(f, *h[:2], *h[2:], -.13, "glass")


def clear(tree, geoms, me, p, n, reach=9.0):
    """Metres of open air in front of a wall point."""
    l = shapely.LineString([p + n * .15, p + n * reach])
    best = reach
    for i in tree.query(l):
        if i != me and geoms[i].intersects(l):
            best = min(best, geoms[i].distance(shapely.Point(p)))
    return best


_prep = {}


def prepare(site):
    if "tree" in _prep:
        return _prep
    B = site["buildings"]
    G = [shapely.Polygon(b["ring"]).buffer(0) for b in B]
    skip = {1044, 1045, 764, 1046, 1047, 1003, 762}
    # drop outlines that sit inside another one
    tree = shapely.STRtree(G)
    for i, g in enumerate(G):
        for j in tree.query(g):
            if j != i and G[j].area > g.area and G[j].intersection(g).area > .6 * g.area:
                skip.add(i)
    G = [g if i not in skip or i == 1044 else shapely.Point(1e4, 1e4 + i).buffer(.1) for i, g in enumerate(G)]
    G[1044] = shapely.box(-37.5, 14.6, -18.4, 29.0)
    _prep.update(tree=shapely.STRtree(G), G=G, skip=skip)
    return _prep


def is_near(i, b):
    c = np.array(b["ring"]).mean(0)
    return float(np.hypot(max(abs(c[0]) - 130, 0), max(abs(c[1]) - 20, 0))) < 34


CUSTOM = {763: "wako", 1048: "ginza_place", 719: "mitsukoshi", 765: "mikimoto", 722: "tiffany"}


def jobs(site):
    """Ids that become meshes of their own, and the rest that is merged by city block."""
    k = prepare(site)["skip"]
    own = [i for i, b in enumerate(site["buildings"]) if i not in k and (i in CUSTOM or i in SPEC or is_near(i, b))]
    s = set(own)
    return [1044] + own, [i for i in range(len(site["buildings"])) if i not in k and i not in s]


def build(site, only=None):
    """Yields finished parts."""
    B = site["buildings"]
    q = prepare(site)
    tree, G, skip = q["tree"], q["G"], q["skip"]
    custom = {i: globals()[n] for i, n in CUSTOM.items()}
    far = {}
    if only is None or 1044 in only:
        P = Part("b1044_site")
        rebuilding(P, rng_of("sanai"))
        yield P.done(), "hero"
    for i, b in enumerate(B):
        if i in skip or (only is not None and i not in only):
            continue
        ring = np.array(b["ring"])
        c = ring.mean(0)
        rad = np.abs(ring).max(1).min()
        r = rng_of("b", i)
        if i in custom:
            P = Part(f"b{i:04d}")
            custom[i](P, b["ring"], r)
            yield P.done(), "hero"
            continue
        s = dict(SPEC.get(i) or {})
        dist = float(np.hypot(max(abs(c[0]) - 130, 0), max(abs(c[1]) - 20, 0)))
        area = G[i].area
        if not s:
            n = int(b["f"] or r.integers(6, 13 if area > 90 else 10))
            h = b["h"] or n * r.uniform(3.5, 4.0) + 1
            h = min(h, 56)
            st = STY[r.integers(len(STY))]
            s = dict(h=h, n=max(n, 2), st=st, mat=TILE[r.integers(len(TILE))] if st == "tile" else ["granite_light", "limestone", "granite_dark"][r.integers(3)] if st == "stone" else ["panel_grey", "alu_dark", "panel_white", "panel_bronze"][r.integers(4)],
                     glass=["glass_grey", "glass_blue", "glass_bronze", "glass"][r.integers(4)], kind=["goods", "fashion", "sweets", "jewel"][r.integers(4)], room=["office", "food", "office", "shop"][r.integers(4)], blade=int(r.integers(4, 8)))
        hero = i in SPEC
        near = not hero and is_near(i, b)
        key = f"b{i:04d}" if hero or near else f"far_{int(c[0] // 120)}_{int(c[1] // 120)}"
        P = Part(key) if hero or near else far.setdefault(key, Part(key))
        H = s["h"]
        names = names_in(site, b["ring"]) if hero or near else []
        if (hero or near) and "shop" not in s:
            s["shop"] = names[0][:12] if names else ""
        first = True
        base = s["mat"] if s["st"] in ("tile", "stone") else ["stucco", "tile_grey", "concrete", "tile_white"][r.integers(4)]
        order = sorted(range(len(ring)), key=lambda k: -front_weight(ring, k))
        for k in order:
            p, q = ring[k], ring[(k + 1) % len(ring)]
            f, L = edge(p, q)
            if L < .05:
                continue
            nrm = f.n[:2]
            op = min(clear(tree, G, i, p + (q - p) * t, nrm) for t in (.2, .5, .8))
            mid = (p + q) / 2
            on_chuo = abs(mid[1]) < 17 and abs(nrm[1]) > .8
            on_harumi = abs(mid[0]) < 24 and abs(nrm[0]) > .8
            if (hero and L > 2.4 and op > 4.5) or (near and L > 3 and op > 4.5 and (on_chuo or on_harumi)):
                front(P, f, L, s, r, first, names)
                first = False
            elif op > 2.5 and L > 2.2:
                far_ = dist > NEAR
                P.m.wall(f, L, 4.0, [], base)
                if near:
                    pass
                lite(P, f, L, 4.0, H, max(s["n"] - 1, 1), r, base, far_)
            else:
                P.m.wall(f, L, H, [], base)
        if dist < 60:
            roof(P, ring, H, r, mat=base)
        else:
            P.m.poly(ring, H, "concrete")
            if area > 60 and dist < NEAR + 60:
                g = G[i].buffer(-2.5)
                if not g.is_empty:
                    q = g.representative_point()
                    F = Frame((q.x, q.y, H), (*(ring[1] - ring[0]), 0))
                    P.b(F, -1.8, 1.8, -1.5, 1.5, 0, 3.4, base, .02)
                    P.b(F, 2.2, 4.0, -.5, .5, 0, 1.7, "paint_cream", .02)
        if hero or near:
            yield P.done(), "hero"
    for P in far.values():
        yield P.done(), "far"


def front_weight(ring, k):
    p, q = ring[k], ring[(k + 1) % len(ring)]
    t = q - p
    L = np.hypot(*t)
    n = np.array([t[1], -t[0]]) / max(L, 1e-6)
    m = (p + q) / 2
    return L * (4 if n[1] * -np.sign(m[1]) > .8 and abs(m[1]) < 18 else 1)
