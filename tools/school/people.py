"""The people of the driving school: they walk over the zebras, and two sit in each of the other cars.

Somebody is made of stiff parts that overlap in round joints: body with head, upper arm, forearm with hand, thigh, lower leg with shoe. The game turns them
(ExamOthers.cpp). Each part has its joint at the origin and hangs down from it; the body has the ground there. Axes: metres, x is where they look, y left, z up.
"""
import math

import numpy as np

from kit import Frame, Mesh

HIP, KNEE, SHOULDER, ELBOW = (.0, .088, .895), .425, (-.012, .184, 1.376), .285      # hip and shoulder of the left side; length of the thigh and of the upper arm
LOOKS = {  # what they wear
    "a": dict(top="cloth_navy", low="cloth_grey", shoe="shoe_dark", hair="hair_dark", skin="skin_a", coat=1.0, wide=1.0, style="short", tie=True),
    "b": dict(top="cloth_sand", low="cloth_denim", shoe="shoe_light", hair="hair_brown", skin="skin_b", coat=.6, wide=.9, style="bob", bag=True),
    "c": dict(top="cloth_green", low="cloth_black", shoe="shoe_light", hair="hair_dark", skin="skin_a", coat=.35, wide=.96, style="short", pack=True),
}
AROUND = np.linspace(0, 2 * np.pi, 33)[:-1]


def oval(rx, ry, p=2.0):
    c, s = np.cos(AROUND), np.sin(AROUND)
    return rx * np.sign(c) * np.abs(c) ** (2 / p), ry * np.sign(s) * np.abs(s) ** (2 / p)


def skin(m, rings, mat, f=None, ends=True):
    """A closed skin over rings of 32 points each, from below upwards; rounded off by the last rings themselves."""
    r = np.asarray(rings, float)
    k, n = r.shape[:2]
    v = np.vstack([r.reshape(-1, 3), r[0].mean(0), r[-1].mean(0)])
    i, j = np.meshgrid(np.arange(k - 1), np.arange(n), indexing="ij")
    a, b = (i * n + j).ravel(), (i * n + (j + 1) % n).ravel()
    t = [np.c_[a, b, b + n], np.c_[a, b + n, a + n]]
    if ends:
        q = np.arange(n)
        t += [np.c_[np.full(n, k * n), (q + 1) % n, q], np.c_[np.full(n, k * n + 1), (k - 1) * n + q, (k - 1) * n + (q + 1) % n]]
    t = np.vstack(t)
    N = np.zeros_like(v)
    c = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    for e in range(3):
        np.add.at(N, t[:, e], c)
    N /= np.maximum(np.linalg.norm(N, axis=1), 1e-12)[:, None]
    f = f or Frame((0, 0, 0), (1, 0, 0), (0, 1, 0))
    m.add(f.p(v), f.v(N), t if np.dot(np.cross(f.t, f.n), f.up) > 0 else t[:, ::-1], mat)


def limb(m, prof, mat, folds=0.0, seed=0, f=None):
    """prof: (z, rx, ry, cx, cy[, squareness]) from below upwards, smoothed; folds: how deep the cloth is creased."""
    q = np.array([(*p, 2.0)[:6] for p in prof], float)
    d = np.r_[0, np.cumsum(np.maximum(np.linalg.norm(np.diff(q[:, :3], axis=0), axis=1), 1e-4))]
    s = np.linspace(0, d[-1], max(14, int(d[-1] / .012)))
    g = np.stack([smooth(d, q[:, c], s) for c in range(6)], 1)
    rng = np.random.default_rng(seed)
    w = rng.uniform(0, 6.28, (5, 2))
    out = []
    for z, rx, ry, cx, cy, p in g:
        x, y = oval(max(rx, 1e-4), max(ry, 1e-4), max(p, 1.2))
        if folds:
            e = sum(np.sin((3 + h) * AROUND * (1 if h % 2 else -1) + z * (38 + 17 * h) + w[h, 0]) * np.sin(z * (11 + 5 * h) + w[h, 1]) for h in range(5)) / 3
            x, y = x * (1 + folds * e), y * (1 + folds * e)
        out.append(np.c_[x + cx, y + cy, np.full(len(AROUND), z)])
    skin(m, out, mat, f)


def smooth(d, v, s):
    """A curve through the values without overshoot (monotone cubic)."""
    h = np.diff(d)
    g = np.diff(v) / h
    t = np.zeros_like(v)
    t[1:-1] = np.where(g[:-1] * g[1:] > 0, 2 * g[:-1] * g[1:] / np.where(np.abs(g[:-1] + g[1:]) > 1e-12, g[:-1] + g[1:], 1), 0)
    t[0], t[-1] = g[0], g[-1]
    i = np.clip(np.searchsorted(d, s, "right") - 1, 0, len(h) - 1)
    u = (s - d[i]) / h[i]
    return v[i] * (1 + 2 * u) * (1 - u) ** 2 + t[i] * h[i] * u * (1 - u) ** 2 + v[i + 1] * u * u * (3 - 2 * u) + t[i + 1] * h[i] * u * u * (u - 1)


def egg(m, at, r, mat, lean=0.0, turn=0.0):
    """A ball stretched along its axes."""
    a = np.linspace(-np.pi / 2, np.pi / 2, 13)
    c, s, ct, st = math.cos(lean), math.sin(lean), math.cos(turn), math.sin(turn)
    out = []
    for q in a:
        x, y = np.cos(AROUND) * r[0] * max(math.cos(q), .02), np.sin(AROUND) * r[1] * max(math.cos(q), .02)
        z = np.full(len(AROUND), r[2] * math.sin(q))
        x, z = x * c + z * s, -x * s + z * c
        out.append(np.c_[at[0] + x * ct - y * st, at[1] + x * st + y * ct, at[2] + z])
    skin(m, out, mat)


# ------------------------------------------------------------------ head
HEAD = np.array([  # z, half depth, half width, middle forward; from the chin to the crown
    (1.492, .022, .024, .036), (1.500, .040, .036, .030), (1.515, .058, .047, .022), (1.535, .073, .056, .013), (1.56, .085, .063, .006), (1.59, .093, .069, .002), (1.62, .097, .0735, -.002),
    (1.65, .096, .0755, -.004), (1.675, .090, .073, -.006), (1.70, .075, .062, -.008), (1.715, .055, .046, -.009), (1.725, .028, .024, -.010), (1.728, .004, .004, -.010)])


def at_head(z):
    return [np.interp(z, HEAD[:, 0], HEAD[:, c]) for c in (1, 2, 3)]


def face(m, look):
    limb(m, [(z, rx, ry, cx, 0, 2.15) for z, rx, ry, cx in HEAD], look["skin"])
    limb(m, [(1.42, .066, .072, -.022, 0), (1.46, .057, .060, -.014, 0), (1.50, .053, .055, -.006, 0), (1.55, .054, .056, -.006, 0)], look["skin"])
    egg(m, (.0935, 0, 1.578), (.017, .0125, .019), look["skin"], .25)         # nose
    for y in (-1, 1):
        egg(m, (-.004, y * .0735, 1.592), (.017, .007, .029), look["skin"], -.12)      # ears
        egg(m, (.0815, y * .0305, 1.6095), (.0075, .0125, .0052), "eye_white")
        egg(m, (.0868, y * .0305, 1.6095), (.0038, .0052, .0052), "eye_dark")
        egg(m, (.0862, y * .031, 1.6295), (.0065, .0165, .0026), look["hair"], .3)
    egg(m, (.0895, 0, 1.5405), (.0055, .0195, .0036), "lip")


def hair(m, look):
    """From a line that runs over the brow, above the ears and down to the neck."""
    c = np.cos(AROUND)
    bob = look["style"] == "bob"
    brow, side, neck = (1.662, 1.53 if bob else 1.612, 1.485 if bob else 1.535)
    low = np.where(c > .55, brow, np.where(c > -.15, side + (brow - side) * np.clip((c + .15) / .70, 0, 1) ** (.8 if bob else 1.4), neck + (side - neck) * np.clip((c + 1) / .85, 0, 1) ** 1.6))
    if bob:
        low = np.where(c > .72, brow - .012, low)
    rows = []
    for u in np.linspace(0, 1, 22):
        z = low + (1.738 - low) * np.sin(u * np.pi / 2) ** .85
        rx, ry, cx = at_head(np.clip(z, 1.56 if bob else 1.545, 1.700))
        thick = (.017 if bob else .0105) * np.minimum(1, .15 + u * 9) + .002 * np.sin(AROUND * 9 + z * 60) + .0012 * np.sin(AROUND * 17 - z * 95)
        k = np.where(z > 1.700, np.sqrt(np.clip(1 - ((z - 1.700) / .0382) ** 2, 0, 1)), 1)
        s = np.sin(AROUND)
        x, y = np.sign(c) * np.abs(c) ** (2 / 2.15), np.sign(s) * np.abs(s) ** (2 / 2.15)
        rows.append(np.c_[cx + x * (rx + thick) * k, y * (ry + thick) * k, z])
    under = rows[0] * [1, 1, 1]
    under[:, :2] = (under[:, :2] - under[:, :2].mean(0)) * .72 + under[:, :2].mean(0)      # the hair ends in an edge, not in a gap
    under[:, 2] += .012
    skin(m, [under, *rows], look["hair"], ends=False)


# ------------------------------------------------------------------ parts
def body(look, sits=False):
    m = Mesh("body")
    w = look["wide"]
    face(m, look)
    hair(m, look)
    limb(m, [(.80 if not sits else .86, .04, .10, 0, 0), (.83, .088, .155 * w, 0, 0), (.89, .112, .176 * w, 0, 0, 2.3), (.97, .110, .170 * w, 0, 0, 2.3), (1.04, .100, .155 * w, 0, 0, 2.2), (1.08, .09, .14 * w, 0, 0)], look["low"], .010, 3)
    hem = .84 if look["coat"] > .9 else .895 if look["coat"] > .5 else .92
    chest = [(hem - .012, .098, .168 * w, 0, 0, 2.4), (hem, .121, .187 * w, .001, 0, 2.4), (.98, .117, .176 * w, .002, 0, 2.4), (1.06, .110, .164 * w, .004, 0, 2.4), (1.16, .116, .170 * w, .006, 0, 2.4), (1.26, .123, .184 * w, .004, 0, 2.5),
             (1.34, .116, .196 * w, -.004, 0, 2.5), (1.38, .102, .194 * w, -.010, 0, 2.4), (1.41, .088, .172 * w, -.015, 0, 2.2), (1.435, .078, .134 * w, -.016, 0, 2.1), (1.455, .070, .098, -.015, 0), (1.475, .062, .072, -.012, 0), (1.482, .054, .062, -.011, 0)]
    limb(m, chest, look["top"], .014, 5)
    if look.get("tie"):                                                  # shirt and tie in the opening of the jacket
        for y0, z0, z1, mat, out in ((.034, 1.30, 1.468, "sign_paper", .0035), (.0105, 1.18, 1.445, "cloth_wine", .0065)):
            rows = []
            for z in np.linspace(z0, z1, 14):
                k = (z - z0) / (z1 - z0)
                h = y0 * (.25 + .75 * k) if mat == "sign_paper" else y0 * (1.15 - .35 * k)
                q = np.array([p[:4] for p in chest])
                rx, cx = np.interp(z, q[:, 0], q[:, 1]), np.interp(z, q[:, 0], q[:, 3])
                y = np.linspace(-h, h, 7)
                rows.append(np.c_[cx + rx * np.sqrt(np.maximum(1 - (y / .19) ** 2, 0)) + out, y, np.full(7, z)])
            r = np.array(rows)
            v = r.reshape(-1, 3)
            i, j = np.meshgrid(np.arange(13), np.arange(6), indexing="ij")
            a = (i * 7 + j).ravel()
            t = np.vstack((np.c_[a, a + 1, a + 8], np.c_[a, a + 8, a + 7]))
            m.add(v, np.tile([.995, 0, .1], (len(v), 1)), t, mat)
    if look.get("bag"):                                                  # a bag on the right hip, its strap over the left shoulder
        m.box(Frame((0, -.215, .98), (1, 0, 0), (0, -1, 0)), -.13, .13, -.02, .06, -.11, .09, "bag", .02)
        for f, b in ((.128, 1), (-.125, -1)):
            m.tube([[b * .02, -.205, 1.07], [f * .92, -.10, 1.18], [f, .02, 1.30], [f * .70, .105, 1.425], [0, .125, 1.452]], .011, "bag", 8)
    if look.get("pack"):
        limb(m, [(1.00, .02, .08, -.17, 0, 3), (1.015, .055, .125, -.175, 0, 3.2), (1.10, .075, .140, -.180, 0, 3.2), (1.25, .072, .138, -.178, 0, 3.2), (1.36, .055, .122, -.165, 0, 3), (1.40, .02, .08, -.155, 0, 3)], "bag", .008, 9)
        for y in (-1, 1):
            m.tube([[-.10, y * .10, 1.425], [.0, y * .115, 1.452], [.085, y * .112, 1.37], [.122, y * .118, 1.25], [.10, y * .15, 1.12], [-.08, y * .165, 1.06]], .014, "bag", 8)
    return m


def thigh(look):
    m = Mesh("thigh")
    limb(m, [(-.500, .008, .008, .0, 0), (-.492, .042, .042, .0, 0), (-.465, .058, .057, .001, 0), (-KNEE, .062, .060, .001, 0), (-.34, .066, .063, 0, 0), (-.20, .077, .073, 0, 0), (-.06, .086, .082, -.002, 0), (.03, .078, .076, -.004, 0), (.075, .045, .045, -.004, 0), (.085, .008, .008, -.004, 0)], look["low"], .020, 11)
    return m


def shin(look):
    """Below the knee: the ankle is at -0.40, the ground at -(0.895 - 0.425)."""
    m = Mesh("shin")
    G = -(HIP[2] - KNEE)
    limb(m, [(G + .052, .052, .050, -.004, 0), (G + .062, .060, .056, -.004, 0), (G + .12, .056, .053, -.006, 0), (-.24, .059, .056, -.010, 0), (-.12, .064, .060, -.012, 0), (-.03, .062, .060, -.004, 0), (.02, .055, .054, 0, 0), (.05, .035, .035, 0, 0), (.058, .006, .006, 0, 0)], look["low"], .022, 13)
    limb(m, [(G + .03, .034, .032, -.012, 0), (G + .10, .032, .031, -.012, 0)], "sign_ink" if look["shoe"] == "shoe_dark" else "sign_paper")
    along = Frame((-.085, 0, G), (0, 0, 1), (0, -1, 0), (1, 0, 0))        # the shoe is a limb that lies: its z runs from the heel to the toes, its x upwards
    last = [(.0, .020, .020, .030, 0), (.008, .034, .033, .038, 0, 2.6), (.05, .044, .0375, .046, 0, 2.6), (.10, .043, .036, .045, 0, 2.6), (.145, .034, .041, .036, 0, 2.6), (.19, .027, .046, .030, 0, 2.5), (.235, .021, .042, .024, 0, 2.4), (.262, .013, .028, .018, 0, 2.2), (.27, .003, .008, .014, 0)]
    limb(m, last, look["shoe"], f=along)
    limb(m, [(z - (.003 if z < .1 else -.003), .009, ry + .004, .009, 0, 4) for z, _, ry, *_ in last], "sign_paper" if look["shoe"] == "shoe_light" else "sign_ink", f=along)
    return m


def arm(look):
    m = Mesh("arm")
    limb(m, [(-.335, .006, .006, 0, 0), (-.328, .032, .031, 0, 0), (-ELBOW, .046, .044, 0, 0), (-.20, .049, .047, 0, 0), (-.08, .055, .050, 0, -.003), (0, .057, .048, 0, -.008), (.022, .049, .040, 0, -.014), (.037, .030, .026, 0, -.020), (.043, .005, .005, 0, -.023)], look["top"], .024, 17)
    return m


def forearm(look):
    m = Mesh("forearm")
    limb(m, [(-.232, .034, .033, .004, 0), (-.225, .038, .036, .004, 0), (-.13, .041, .039, .002, 0), (-.03, .046, .044, 0, 0), (.02, .040, .038, 0, 0), (.042, .006, .006, 0, 0)], look["top"], .026, 19)
    limb(m, [(-.258, .021, .017, .006, 0), (-.215, .023, .019, .005, 0)], look["skin"])
    limb(m, [(-.408, .006, .005, .020, .002), (-.402, .015, .009, .019, .002, 2.6), (-.37, .030, .011, .014, .001, 2.8), (-.325, .040, .0135, .010, 0, 2.6), (-.285, .036, .015, .008, 0, 2.4), (-.25, .023, .017, .006, 0)], look["skin"])      # the hand, a little closed
    limb(m, [(-.352, .004, .004, .050, -.004), (-.345, .009, .009, .049, -.004), (-.30, .011, .011, .040, -.002), (-.275, .012, .011, .026, 0)], look["skin"])
    return m


def walkers():
    for k, look in LOOKS.items():
        for name, make in (("body", body), ("thigh", thigh), ("shin", shin), ("arm", arm), ("forearm", forearm)):
            m = make(look)
            m.name = f"walker_{k}_{name}"
            yield m


# ------------------------------------------------------------------ in a car
def turned(deg, at):
    """A part turned about its joint: positive swings what hangs down forwards."""
    a = math.radians(deg)
    return Frame(at, (math.cos(a), 0, math.sin(a)), (0, 1, 0), (-math.sin(a), 0, math.cos(a)))


def seated(to, eye, look, hands=None):
    """Somebody on a seat with the eyes at this place; hands: where the wheel is held, or they lie on the thighs."""
    k, lean = LOOKS[look], -14
    f = turned(-lean, (0, 0, 0))
    o = np.array(eye, float) - f.p(np.array([.085, 0, 1.61]))
    trunk = Frame(o, f.t, f.n, f.up)
    to.merge(body(k, True), trunk)
    for s in (1, -1):
        hip = trunk.p(np.array([HIP[0], s * HIP[1], HIP[2]]))
        t = turned(80, hip)
        to.merge(thigh(k), t)
        to.merge(shin(k), turned(32, t.p(np.array([0, 0, -KNEE]))))
        a = trunk.p(np.array([SHOULDER[0], s * SHOULDER[1] * k["wide"], SHOULDER[2]]))
        reach = np.array(hands, float) + (0, s * .165, 0) if hands is not None else hip + np.array([.27, -s * .03, .115])
        d = reach - a
        L1, L2, D = ELBOW, .335, min(np.linalg.norm(d), .60)
        d = d / np.linalg.norm(d)
        low = np.array([0, s * .35, -1.0])                                # the elbow hangs down and a little outwards
        low = low - d * (low @ d)
        low /= np.linalg.norm(low)
        c = (L1 * L1 + D * D - L2 * L2) / (2 * L1 * D)
        e = a + d * L1 * c + low * L1 * math.sqrt(max(1 - c * c, 0))
        for part, p, q in ((arm(k), a, e), (forearm(k), e, a + d * D)):
            up = (p - q) / np.linalg.norm(p - q)
            side = np.array([0, 1.0, 0]) - up * up[1]
            side /= np.linalg.norm(side)
            to.merge(part, Frame(p, np.cross(side, up), side, up))
