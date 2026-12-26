"""High-resolution vehicles from the implicit bodies in tools/vehicles.

The drawings (doors, glass, lamps, trim) are cut into the mesh exactly: triangles are refined
along every outline, split on it, and then pushed in or out, so shut lines are real grooves,
glass sits in its frame and lamps have depth. Axes: x forward, y left, z up, ground at 0.
"""
import math
import os
import sys

import numpy as np
import shapely

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "vehicles"))
import cars as C                                                        # noqa: E402
from carlib import FRONT, REAR, SIDE, TOP, Parts, mesh_sdf, grad, rbox, rot_y, smax   # noqa: E402

from facade import HEAVY, LATIN_SANS, SANS, SERIF                         # noqa: E402
from kit import Frame, Mesh, put_text                                    # noqa: E402

LAYERS = ["glass", "gap", "black", "door", "lamp", "chrome", "amber", "red"]
NOSE, STERN = 4, 5                                                       # two more drawings, seen across the corners at the front and at the rear: only a body that asks for them has any


def flat(v, r):
    """Points in the drawing r."""
    x, y, z = v.T
    if r == SIDE:
        return np.c_[x, z]
    if r == TOP:
        return np.c_[x, np.abs(y)]
    if r in (NOSE, STERN):
        return np.c_[(np.abs(y) + (x if r == STERN else -x)) * math.sqrt(.5), z]
    return np.c_[y, z]


def region(n):
    r = np.full(len(n), SIDE)
    ay = np.abs(n[:, 1])
    r[(n[:, 2] > .80) & (ay < .55)] = TOP
    r[(n[:, 0] > .30) & (ay < .72)] = FRONT
    r[(n[:, 0] < -.30) & (ay < .72)] = REAR
    return r


class Skin:
    """Triangle mesh with one signed-distance field per drawing layer."""

    def __init__(self, body, art, v, t, scale=1.0, layers=LAYERS):
        self.f, self.v, self.t = body, v, t
        n, _ = grad(body, v)
        self.reg = region(n[t].mean(1))
        self.scale = scale
        self.calm = None                                                 # points -> where no finer triangles are needed, however near a line is
        self.shape = {}
        for c in layers:
            for r in range(6):
                g = art.g.get((c, r))
                if g:
                    u = shapely.union_all(g)
                    if not u.is_empty:
                        shapely.prepare(u)
                        self.shape[c, r] = u
        self.layers = [c for c in layers if any((c, r) in self.shape for r in range(6))]

    def uv(self, v, r):
        return flat(v, r) * self.scale

    def sd(self, c, r, v):
        u = self.shape.get((c, r))
        if u is None:
            return np.full(len(v), -1.0)
        p = shapely.points(self.uv(v, r))
        d = shapely.distance(shapely.boundary(u), p)
        return np.where(shapely.contains(u, p), d, -d)

    def fields(self):
        """min |sd| per vertex over the regions it belongs to, used to decide where to refine."""
        m = np.full(len(self.v), 9.0)
        for r in range(6):
            k = np.unique(self.t[self.reg == r])
            if len(k):
                for c in self.layers:
                    if (c, r) in self.shape:
                        m[k] = np.minimum(m[k], np.abs(self.sd(c, r, self.v[k])))
        if self.calm is not None:
            m[self.calm(self.v)] = 9
        return m

    def refine(self, levels=2, tol=.0035):
        for _ in range(levels):
            m = self.fields()
            t = self.t
            e = np.sort(np.vstack((t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]])), 1)
            u, inv = np.unique(e, axis=0, return_inverse=True)
            l = np.linalg.norm(self.v[u[:, 0]] - self.v[u[:, 1]], axis=1)
            mark = (np.minimum(m[u[:, 0]], m[u[:, 1]]) < l * 1.05) & (l > tol)
            new = np.full(len(u), -1)
            new[mark] = len(self.v) + np.arange(mark.sum())
            p = (self.v[u[mark, 0]] + self.v[u[mark, 1]]) / 2
            for _ in range(2):
                n, d = grad(self.f, p, .003)
                p = p - n * np.clip(d, -.004, .004)[:, None]
            self.v = np.vstack((self.v, p))
            q = new[inv].reshape(3, -1).T
            out, rg = [], []
            c = (q >= 0).sum(1)
            k = c == 0
            out.append(t[k]), rg.append(self.reg[k])
            for i in range(3):
                j, h = (i + 1) % 3, (i + 2) % 3
                k = (c == 1) & (q[:, i] >= 0)
                a, b, d, m1 = t[k, i], t[k, j], t[k, h], q[k, i]
                out += [np.c_[a, m1, d], np.c_[m1, b, d]]
                rg += [self.reg[k]] * 2
                k = (c == 2) & (q[:, i] < 0)                             # edge i whole
                a, b, d, mj, mh = t[k, i], t[k, j], t[k, h], q[k, j], q[k, h]
                out += [np.c_[a, b, mj], np.c_[a, mj, mh], np.c_[mh, mj, d]]
                rg += [self.reg[k]] * 3
            k = c == 3
            a, b, d, x, y, z = *t[k].T, *q[k].T
            out += [np.c_[a, x, z], np.c_[x, b, y], np.c_[z, y, d], np.c_[x, y, z]]
            rg += [self.reg[k]] * 4
            self.t, self.reg = np.vstack(out), np.hstack(rg)

    def cut(self):
        """Split triangles on every outline, then label them: flags[layer] true inside."""
        flags = {c: np.zeros(len(self.t), bool) for c in self.layers}
        for c in self.layers:
            for r in range(6):
                if (c, r) not in self.shape:
                    continue
                k = self.reg == r
                ids = np.unique(self.t[k])
                s = np.full(len(self.v), -1.0)
                s[ids] = self.sd(c, r, self.v[ids])
                s[np.abs(s) < 1e-5] = 1e-5
                T = self.t[k]
                S = s[T] > 0
                cnt = S.sum(1)
                mix = (cnt > 0) & (cnt < 3)
                idx = np.where(k)[0]
                flags[c][idx[cnt == 3]] = True
                if not mix.any():
                    continue
                tm, sm = T[mix], S[mix]
                lone = np.where(sm.sum(1) == 1, sm.argmax(1), (~sm).argmax(1))
                a = tm[np.arange(len(tm)), lone]
                b = tm[np.arange(len(tm)), (lone + 1) % 3]
                d = tm[np.arange(len(tm)), (lone + 2) % 3]
                ins = sm[np.arange(len(tm)), lone]

                def split(p, q):
                    lo, hi = np.minimum(p, q), np.maximum(p, q)
                    return lo, hi
                e = np.vstack((np.stack(split(a, b), 1), np.stack(split(a, d), 1)))
                u, inv = np.unique(e, axis=0, return_inverse=True)
                w = s[u[:, 0]] / (s[u[:, 0]] - s[u[:, 1]])
                nv = self.v[u[:, 0]] + (self.v[u[:, 1]] - self.v[u[:, 0]]) * w[:, None]
                base = len(self.v)
                self.v = np.vstack((self.v, nv))
                x, y = base + inv[:len(a)], base + inv[len(a):]
                old = idx[mix]
                keep = np.ones(len(self.t), bool)
                keep[old] = False
                add = np.vstack((np.c_[a, x, y], np.c_[x, b, d], np.c_[x, d, y]))
                self.t = np.vstack((self.t[keep], add))
                rg = self.reg[old]
                self.reg = np.hstack((self.reg[keep], rg, rg, rg))
                for q in self.layers:
                    fo = flags[q][old]
                    if q == c:
                        flags[q] = np.hstack((flags[q][keep], ins, ~ins, ~ins))
                    else:
                        flags[q] = np.hstack((flags[q][keep], fo, fo, fo))
        self.flags = flags

    def normals(self, soft=.0045):
        """Exact surface normals, rolled over slightly next to shut lines."""
        n, _ = grad(self.f, self.v)
        if "gap" not in self.layers:
            return n
        for r in range(6):
            if ("gap", r) not in self.shape:
                continue
            k = np.unique(self.t[(self.reg == r)])
            d = self.sd("gap", r, self.v[k])
            m = (d > -soft) & (d < .002)
            k = k[m]
            if not len(k):
                continue
            p = shapely.points(self.uv(self.v[k], r))
            q = shapely.get_coordinates(shapely.shortest_line(p, self.shape["gap", r].centroid if False else shapely.boundary(self.shape["gap", r]))).reshape(-1, 2, 2)
            g = q[:, 1] - q[:, 0]
            l = np.linalg.norm(g, axis=1)
            ok = l > 1e-6
            g[ok] /= l[ok][:, None]
            w = np.clip(1 + d[m] / soft, 0, 1)[:, None] * .75
            t = np.zeros((len(k), 3))
            if r == SIDE:
                t[:, 0], t[:, 2] = g.T
            elif r == TOP:
                t[:, 0], t[:, 1] = g[:, 0], g[:, 1] * np.sign(self.v[k, 1])
            elif r in (NOSE, STERN):
                t[:, 0], t[:, 1], t[:, 2] = g[:, 0] * math.sqrt(.5) * (1 if r == STERN else -1), g[:, 0] * math.sqrt(.5) * np.sign(self.v[k, 1]), g[:, 1]
            else:
                t[:, 1], t[:, 2] = g.T
            n[k] = n[k] + t * w
            n[k] /= np.linalg.norm(n[k], axis=1)[:, None]
        return n


def emit(m, v, n, t, mat, off=0.0, walls=None):
    """Add a patch, moved along its normals, with walls down to the skin where it was cut."""
    if not len(t):
        return
    u, i = np.unique(t, return_inverse=True)
    i = i.reshape(-1, 3)
    p, q = v[u] + n[u] * off, n[u]
    m.add(p, q, i, mat, np.c_[p[:, 0], p[:, 2]])
    if off and walls:
        e = np.vstack((t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]))
        k = np.sort(e, 1)
        _, inv, cnt = np.unique(k, axis=0, return_inverse=True, return_counts=True)
        b = e[cnt[inv] == 1]
        a0, a1 = v[b[:, 0]], v[b[:, 1]]
        b0, b1 = a0 + n[b[:, 0]] * off, a1 + n[b[:, 1]] * off
        qd = np.stack((a0, a1, b1, b0), 1)
        m.quads(qd if off > 0 else qd[:, [0, 1, 2, 3]], walls)


DETAIL = {"player": dict(step=.017, levels=3, tol=.0045), "traffic": dict(step=.034, levels=3, tol=.0095)}

REMAP = {"piano": "car_trim", "metal": "steel", "leather": "car_trim", "fabric_light": "room_white", "cover": "seat_cover", "acrylic": None, "black_gloss": "car_trim",
         "frame": "car_gap", "rim": "wheel_silver", "wheel_dark": "car_gap", "disc": "steel", "tyre": "tyre", "chrome": "chrome", "dash": "dash", "seat": "seat",
         "paint": "PAINT", "andon": None, "plate": None, "meter": "scr_meter", "nav": "scr_nav", "cluster": "scr_cluster", "rear_ad": "scr_ad", "card": "panel_white",
         "supersign": "scr_sign", "mirror_l": "mirror", "mirror_r": "mirror", "lamp_red": "tail_lamp", "panel": "panel_white"}


def parts(m, P, paint, g=None):
    for mat, (v, n, uv, t) in P.merged().items():
        k = REMAP.get(mat, mat)
        if k is None:
            if mat == "acrylic" and g is not None:
                g.add(v, n, t, "lamp_lens")
            continue
        m.add(v, n, t, paint if k == "PAINT" else k, uv if k.startswith("scr") or k == "mirror" else None)


def plate(m, x, z, face, text=("品川 500", "あ", "39-48"), taxi=True):
    f = Frame((x, 0, z), (0, face, 0))
    a, b = ("plate_green", "plate_text") if taxi else ("panel_white", "car_green")
    m.box(f, -.165, .165, -.004, .004, -.0825, .0825, a, .003)
    put_text(m, f.at(0, .0045, .045), text[0], SANS, .042, b, depth=.0012)
    put_text(m, f.at(-.128, .0045, -.02), text[1], SANS, .042, b, depth=.0012)
    put_text(m, f.at(.022, .0045, -.025), text[2], HEAVY, .092, b, depth=.0012)
    for s in (-.12, .12):
        m.cyl(Frame((f.o + f.t * s + f.up * .062), f.t, -f.up, f.n), .006, .003, .007, "steel", 10)


def lamps(m, g, S, n, t, flags, kind, paint):
    """Reflector bowl, projector or LED bars behind the lens."""
    k = flags & (S.v[S.t].mean(1)[:, 1] > 0)
    for side in (1, -1):
        c = S.v[S.t].mean(1)
        k = flags & (c[:, 1] * side > .05)
        if not k.any():
            continue
        tr = S.t[k]
        ids = np.unique(tr)
        emit(g, S.v, n, tr, "lamp_lens" if kind == "head" else "tail_lens", .0015)
        emit(m, S.v, n, tr, "chrome" if kind == "head" else "tail_dim", -.07 if kind == "head" else -.028, "car_trim")
        fr = ids[np.abs(n[ids, 0]) > .55]
        if not len(fr):
            continue
        p = S.v[fr]
        fw = 1 if kind == "head" else -1
        lo, hi = p.min(0), p.max(0)
        if kind == "head":
            r = min(.05, (hi[2] - lo[2]) * .36)
            for w, rr in ((.38, r), (.72, r * .82)):
                y, z = lo[1] + (hi[1] - lo[1]) * (w if side > 0 else 1 - w), (lo[2] + hi[2]) / 2 + .006
                j = np.argmin((p[:, 1] - y) ** 2 + (p[:, 2] - z) ** 2)
                x = p[j, 0]
                f = Frame((x - .012, y, z), (0, 1, 0), (0, 0, 1), (1, 0, 0))
                m.lathe(f, [(rr * 1.05, -.055), (rr * 1.12, -.012), (rr * 1.02, -.008), (rr * .9, -.02), (rr * .84, -.05)], "chrome", 32)
                m.lathe(f, [(rr * .84, -.045), (rr * .7, -.028), (rr * .4, -.017), (.0001, -.013)], "head_lamp", 28)
        else:
            x0 = p[:, 0].min()
            zs = np.linspace(lo[2] + .05, hi[2] - .05, 9)
            for z in zs:
                j = np.abs(p[:, 2] - z) < .02
                if j.any():
                    ym = p[j, 1].mean()
                    m.box(Frame((p[j, 0].mean() + .02, ym, z), (0, 1, 0), (1, 0, 0)), -.045, .045, -.004, .004, -.007, .007, "tail_lamp", .003)


def panels(m, g, S, n, k, b, paint, glass, arches=True):
    """Turn the cut triangles `k` of a skin into panes, grooves, trim, lamps and painted sheet: solid parts into m, clear ones into g."""
    z = np.zeros(len(S.t), bool)
    fl = {c: S.flags.get(c, z) for c in LAYERS}
    rest = k.copy()

    def take(mask):
        nonlocal rest
        q = rest & mask
        rest &= ~mask
        return q
    emit(g, S.v, n, S.t[take(fl["glass"])], glass, -.0025)
    emit(m, S.v, n, S.t[take(fl["gap"])], "car_gap", -.011, "car_gap")
    emit(m, S.v, n, S.t[take(fl["chrome"])], "chrome", .0045, "chrome")
    q = take(fl["amber"])
    y = S.v[S.t].mean(1)[:, 1]
    emit(g, S.v, n, S.t[q & (y > 0)], "amber_lens_l", .001)            # one slot per side: the game flashes them
    emit(g, S.v, n, S.t[q & (y <= 0)], "amber_lens_r", .001)
    emit(m, S.v, n, S.t[q], "chrome", -.02, "car_trim")
    for kind, c in (("head", "lamp"), ("tail", "red")):
        q = take(fl[c])
        if q.any():
            lamps(m, g, S, n, S.t, q, kind, paint)
    emit(m, S.v, n, S.t[take(fl["black"])], "car_trim", -.0008)
    arch = np.zeros(len(S.t), bool)
    c = S.v[S.t].mean(1)
    for ax in (b.wb / 2, -b.wb / 2) if arches else ():                   # else the drawing has them
        r = np.hypot(c[:, 0] - ax, c[:, 2] - b.tyre)
        arch |= (r < b.arch + .012) & (np.abs(c[:, 1]) < b.hw * b.prof(.45) - .012 if hasattr(b, "prof") else True)
    emit(m, S.v, n, S.t[take(arch | (n[S.t].mean(1)[:, 2] < -.8) & (c[:, 2] < b.floor + .06))], "car_gap")
    emit(m, S.v, n, S.t[rest], paint)


def lining(M, b, art, tol):
    """The inside of the body as seen from the seats, open where the glass is."""
    lv, _, lt = mesh_sdf(b.liner, (b.cabin_r - .1, -b.hw, b.cabin_floor - .1), (b.dash_x + .1, b.hw, b.H + .05), .02 if tol < .006 else .036)
    L = Skin(b.liner, art, lv, lt, b.scale, ["glass", "door"])
    L.refine(2, .008 if tol < .006 else .016)
    L.cut()
    ln, _ = grad(b.liner, L.v)
    k = ~L.flags["glass"]
    c = L.v[L.t].mean(1)
    dr = L.flags["door"] & (c[:, 1] > .4) & k
    rf = c[:, 2] > b.H - .28
    front_open = c[:, 0] > b.dash_x - .03
    for q, w, mt in ((k & ~dr & rf, "body", "car_lining"), (k & ~dr & ~rf & ~front_open, "body", "dash"), (dr, "door", "dash")):
        tt = L.t[q]
        u, i = np.unique(tt, return_inverse=True)
        M[w].add(L.v[u], -ln[u], i.reshape(-1, 3)[:, ::-1], mt)


def build(name, paint="car_indigo", step=.017, levels=3, tol=.0045, text=("品川 500", "あ", "39-48"), company="東都", wheels=True):
    b, art, o = C.MODELS[name]()
    taxi = name in C.TAXIS
    pad = .06
    lo, hi = (b.x_r - pad - .1, -b.hw - .08, b.floor - .04), (b.x_f + pad + .1, b.hw + .08, b.H + .06)
    v, _, t = mesh_sdf(b, lo, hi, step, None, 3)
    S = Skin(b, art, v, t, b.scale)
    S.refine(levels, tol)
    S.cut()
    n = S.normals()
    z = np.zeros(len(S.t), bool)
    M = {k: Mesh(f"{name}_{k}") for k in ("body", "body_glass", "door", "door_glass", "interior", "interior_glass", "steer", "wheel", "andon")}
    left = S.v[S.t].mean(1)[:, 1] > .4
    door = S.flags.get("door", z) & left if taxi else z
    for where, k in (("body", ~door), ("door", door)):
        if k.any():
            panels(M[where], M[where + "_glass"], S, n, k, b, paint, "car_glass_front" if taxi else "car_glass")
    if taxi:
        lining(M, b, art, tol)
        P = Parts()
        C.interior(P, b, o["eye"], *o["dash"], taxi=True, row3=o["row3"], tall=o.get("tall", 0))
        parts(M["interior"], P, paint, M["interior_glass"])
        sx, sz, tilt = o["steer"]
        R = rot_y(-tilt)
        W = Parts()
        for mat, l in C.steering_wheel().m.items():
            for vv, nn, uv, tt in l:
                W.add(mat, vv @ R.T, nn @ R.T, tt, uv)
        parts(M["steer"], W, paint)
        # roof lamp
        ax, az = o["andon"]
        m = M["andon"]
        f = lambda x, y, z: smax(rbox((x, y, z), (0, 0, .085), (.095 + 0 * x, .24, .085), .055), .012 - z, .01)
        vv, nn, tt = mesh_sdf(f, (-.13, -.28, -.02), (.13, .28, .2), .008)
        m.add(vv, nn, tt, "sign_white_soft")
        m.box(Frame((0, 0, 0)), -.1, .1, -.235, .235, -.004, .016, "car_trim", .006)
        for s in (1, -1):
            g_ = Frame((s * .0955, 0, .088), (0, s, 0))
            put_text(m, g_, company, SERIF, .115, "car_blue", depth=.002)
    P = o.get("extra") or Parts()
    mx, my, mz = o["mx"]
    for k in (1, -1):
        if o["mirror"] == "fender":
            C.fender_mirror(P, mx, my, mz, k)
        elif o["mirror"] == "door":
            C.door_mirror(P, mx, my, mz, k, .9 if name in ("kei", "keitruck") else 1.0, "paint" if name not in ("truck", "keitruck") else "black_gloss")
        else:
            P.box("black_gloss", (mx + .25, k * (my + .12), mz), (.05, .10, .20), .05)
            P.cyl("black_gloss", (mx, k * my, mz + .35), (mx + .25, k * (my + .12), mz + .2), .02)
    pf, pr = o["plate"]
    plate(M["body"], b.x_f + float(b.nose(pf)) + .012, pf, 1, text, taxi)
    rx = b.x_r - float(b.tail(pr)) - .012
    if name in ("truck", "keitruck"):
        rx, pr = (-3.09 if name == "truck" else -1.885), .5
    plate(M["body"], rx, pr, -1, text, taxi)
    P.box("frame", (0, 0, b.floor + .01), (b.wb / 2 - b.arch - .02, b.hw * .86, .02), .015)
    P.cyl("metal", (rx + .28, -b.hw * .62, b.floor + .06), (rx + .02, -b.hw * .62, b.floor + .05), .027)
    if taxi:
        zb = o["dash"][1] + .06
        ws = lambda yy, zz: b.windshield(zz) - b.ws_bow * (abs(yy) / b.hw) ** 2.2 + .018
        for y0, y1 in ((-.05, -.62), (.52, -.02)):
            q = np.linspace(0, 1, 8)
            pts = np.array([[float(ws(y0 + (y1 - y0) * a, zb + .03 * a)), y0 + (y1 - y0) * a, zb + .03 * a] for a in q])
            M["body"].tube(pts, .006, "car_trim", 8)
            M["body"].tube(pts - [.008, 0, .006], .004, "rubber", 6)
        # company lettering and the taxi crest on the doors
        yy = lambda x, zz: float(b.width(np.array([x]), np.array([zz]))[0])
        for s in (1, -1):
            f = Frame((.52, s * (yy(.52, .72) + .0015), .72), (-s, 0, 0))
            put_text(M["body"], f, company + "タクシー", SANS, .085, "sign_plain", depth=.0008)
            put_text(M["body"], f.at(0, 0, -.085), "TOTO TAXI", LATIN_SANS, .045, "sign_plain", depth=.0008)
    parts(M["body"], P, paint, M["body_glass"])
    w = C.wheel(b.tyre, o["wheel"][1], o["wheel"][0])
    parts(M["wheel"], w, paint)
    spec = dict(name=name, wheelbase=b.wb, track=round(b.W - o["wheel"][1] - .05, 3), tyre=b.tyre, width=b.W, height=b.H, front=round(b.x_f, 3), rear=round(b.x_r, 3), tyre_w=o["wheel"][1])
    if taxi:
        spec.update(eye=list(o["eye"]), andon=[o["andon"][0], 0, o["andon"][1]], steer=[o["steer"][0], o["eye"][1], o["steer"][1]], tilt=o["steer"][2], door=o["door"][0])
    return {k: m for k, m in M.items() if m.n}, spec


def assemble(M, spec, with_door=True, steer=0.0):
    """All parts of one car at its origin, for previews and static traffic."""
    solid, glass = Mesh(spec["name"]), Mesh(spec["name"] + "_glass")
    I = Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))
    for k, m in M.items():
        if k == "wheel":
            for sx in (1, -1):
                for sy in (1, -1):
                    f = Frame((sx * spec["wheelbase"] / 2, sy * spec["track"] / 2, spec["tyre"]), (sy, 0, 0) if True else None, (0, sy, 0))
                    solid.merge(m, f)
        elif k == "steer":
            solid.merge(m, Frame(spec["steer"], (1, 0, 0), (0, 1, 0)))
        elif k == "andon":
            solid.merge(m, Frame(spec["andon"], (1, 0, 0), (0, 1, 0)))
        else:
            (glass if k.endswith("glass") else solid).merge(m, I)
    return solid, glass
