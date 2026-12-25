"""Lanes of the Makuhari slice, where vehicles stand when the level opens, and vehicles that never move. Left-hand traffic."""
import json
import math

import numpy as np
import shapely

import area
from mihama_street import CROSS, HALF, KERB, LANE, OFFSETS, net     # noqa: F401  (OFFSETS is written to the level)

_kerbs = None
A, B = -345.0, 925.0
# model, paint, number plate, company; the first one is the player's
CARS = [("jpntaxi", "car_indigo", ("千葉 500", "あ", "39-48"), "幕張"), ("jpntaxi", "car_black", ("千葉 500", "え", "27-16"), "美浜"), ("comfort", "car_yellow", ("習志野 500", "い", "12-85"), "京葉"),
        ("crown", "car_black", ("千葉 300", "あ", "81-20"), "湾岸"), ("alphard", "car_white", ("千葉 330", "さ", "52-07"), "幕張"), ("alphard", "car_black", ("習志野 330", "す", "70-01"), "幕張"),
        ("prius", "car_silver", ("千葉 301", "た", "44-19"), ""), ("compact", "car_red", ("習志野 502", "ね", "63-30"), ""), ("kei", "car_white", ("千葉 581", "と", "15-92"), ""),
        ("hiace", "car_white", ("千葉 400", "な", "28-74"), ""), ("bus", "car_white", ("千葉 200", "か", "19-05"), ""), ("truck", "car_blue", ("習志野 100", "は", "36-61"), "")]


def crown(x, y):
    return 0.0


def bend(p, r=8.0):
    """Polyline with rounded corners."""
    p = [np.array(q, float) for q in p]
    o = [p[0]]
    for a, b, c in zip(p[:-2], p[1:-1], p[2:]):
        u, v = (a - b) / np.linalg.norm(a - b), (c - b) / np.linalg.norm(c - b)
        t = math.acos(np.clip(u @ v, -1, 1))
        if math.pi - t < .02:
            o.append(b)
            continue
        d = min(r / math.tan(t / 2), .45 * np.linalg.norm(a - b), .45 * np.linalg.norm(c - b))
        q = d * math.tan(t / 2)
        m = b + (u + v) / np.linalg.norm(u + v) * q / math.sin(t / 2)
        a0, a1 = b + u * d - m, b + v * d - m
        w = math.atan2(a0[0] * a1[1] - a0[1] * a1[0], a0 @ a1)
        s = math.atan2(a0[1], a0[0])
        for k in np.linspace(0, 1, max(int(abs(w) * q / 1.6), 3) + 1):
            o.append(m + q * np.array([math.cos(s + w * k), math.sin(s + w * k)]))
    return [[round(float(q[0]), 2), round(float(q[1]), 2), 0] for q in o + [p[-1]]]


def along(pts, x=None, y=None):
    """Distance from the start to where the lane first passes x or y."""
    s, k, v = 0.0, (0 if x is not None else 1), (x if x is not None else y)
    for a, b in zip(pts[:-1], pts[1:]):
        l = math.hypot(b[0] - a[0], b[1] - a[1])
        if (a[k] - v) * (b[k] - v) <= 0 and a[k] != b[k]:
            return round(s + l * (v - a[k]) / (b[k] - a[k]), 2)
        s += l
    raise ValueError((x, y))


def fit(p, share):
    """Shift a side street lane sideways until it keeps to its share of the real width between the kerbs (0 left, 1 right)."""
    global _kerbs
    if _kerbs is None:
        N = net(json.load(open(area.SITE, encoding="utf-8")))
        _kerbs = shapely.union_all(N["land"] + N["med"])
        shapely.prepare(_kerbs)
    L = shapely.LineString([q[:2] for q in p])
    s = np.linspace(0, L.length, int(L.length / 3) + 2)
    c = shapely.get_coordinates(shapely.line_interpolate_point(L, s))
    d = np.gradient(c, axis=0)
    n = np.c_[-d[:, 1], d[:, 0]] / np.hypot(*d.T)[:, None]
    off = np.full(len(s), np.nan)
    for i in range(len(s)):
        h = shapely.LineString([c[i] - 11 * n[i], c[i] + 11 * n[i]]).difference(_kerbs)
        for g in getattr(h, "geoms", [h]):                               # the free stretch across the road that the lane is in, or the nearest one
            q = shapely.get_coordinates(g)
            if len(q) < 2:
                continue
            a, b = sorted((q - c[i]) @ n[i])
            if 6.4 < b - a < 9.4 and a < 1.5 and b > -1.5:
                off[i] = b - share * (b - a)
            elif b - a >= 9.4 and a < -6 and 0 < b < 6:                  # no median here: keep to the left kerb
                off[i] = b - share * 7.8
    k = np.isfinite(off)
    if not k.any():
        return p
    off = np.interp(s, s[k], off[k])
    w = np.exp(-.5 * (np.arange(-9, 10) / 3.5) ** 2)
    off = np.convolve(np.pad(off, 9, "edge"), w / w.sum(), "valid")
    q = shapely.LineString(c + n * off[:, None]).simplify(.04)
    return [[round(x, 2), round(y, 2), 0] for x, y in q.coords]


def lanes():
    o = []

    def add(id, pts, stops, speed, r=8.0, share=None):
        p = bend(pts, r)
        if share is not None:
            p = fit(p, share)
        o.append(dict(id=id, pts=p, stops=sorted([along(p, **{k: v}), ph] for k, v, ph in stops), speed=speed))
    up = [("x", c["stop"][0], f"A{i}") for i, c in enumerate(CROSS) if c["stop"][0] is not None]
    dn = [("x", c["stop"][1], f"A{i}") for i, c in enumerate(CROSS) if c["stop"][1] is not None]
    # coming off 海浜大通り round the corner; leaving to it at the other end
    add("kokusai_out_p", [(-334, 330), (-352.6, 31), (-353.2, LANE["out"]), (B, LANE["out"])], up, 50, 10)
    add("kokusai_in_p", [(A, LANE["in"]), (B, LANE["in"])], up, 50)
    add("kokusai_out_n", [(B, -LANE["out"]), (-353.6, -LANE["out"]), (-367.5, -215), (-375, -330)], dn, 50, 9)
    add("kokusai_in_n", [(B, -LANE["in"]), (-371.6, -LANE["in"]), (-371.6, 20), (-352, 330)], dn, 50, 14)
    for i, x in enumerate((-7.75, -4.35)):                              # メッセ大通り, heading +y on the left (-x)
        add(f"messe_p{i}", [(x - 9, -290), (x - 1, -258), (x + 1.4, -222), (x + 1.4, -124), (x, -30), (x, 420)], [("y", -27.5, "B1")], 40, 60, (.26, .72)[i])
    for i, x in enumerate((7.75, 4.35)):
        add(f"messe_n{i}", [(x, 420), (x, -225), (x - 3, -258), (x - 9, -286), (x - 17, -315)], [("y", 27.5, "B1")], 40, 60, (.26, .72)[i])
    for i, x in enumerate((-1.75, 1.75)):                               # ハイテク通り
        add(f"tech_p{i}", [(856 + x, -385), (853 + x, -356), (844 + x, -305), (834 + x, -273), (802 + x, -213), (770 + x, -155), (754 + x, -117), (746 + x, -76), (744 + x, -42), (744 + x, 420)], [("y", -24.8, "B4")], 40, 40, (.26, .72)[i])
        add(f"tech_n{i}", [(754 - x, 420), (754 - x, -43), (757 - x, -85), (766 - x, -119), (777 - x, -146), (799 - x, -186), (826 - x, -235), (843 - x, -270), (856 - x, -312), (865 - x, -358), (866 - x, -394)], [("y", 24.8, "B4")], 40, 40, (.26, .72)[i])
    for i, x in enumerate((-3.6, 0)):                                   # 海浜大通り, straight on
        add(f"kaihin_p{i}", [(-396 + x, -330), (-393 + x, -278), (-375 + x, -5), (-354 + x, 317)], [("y", -24, "B0")], 50, 60)
        add(f"kaihin_n{i}", [(-336 - x - 3.6, 317), (-357 - x - 3.6, -7), (-374 - x - 3.6, -282), (-380 - x - 3.6, -330)], [("y", 24, "B0")], 50, 60)
    # down センターストリート, once round the bus station, and back
    add("station", [(465, 420), (463.6, 200), (460.8, 30), (460.8, -34), (462.2, -56), (462, -88), (417.5, -90), (417, -56), (440.5, -34), (439.6, -8), (436.6, 30), (436.6, 420)], [("y", 23.2, "B3"), ("y", -21.2, "B3")][:1], 30, 9, .5)
    p = o[-1]["pts"]
    s = 0.0
    for a, b in zip(p[:-1], p[1:]):                                     # the second stop line, on the way out
        l = math.hypot(b[0] - a[0], b[1] - a[1])
        if a[1] <= -21.2 < b[1]:
            o[-1]["stops"].append([round(s + l * (-21.2 - a[1]) / (b[1] - a[1]), 2), "B3"])
        s += l
    return o


def parked():
    """Vehicles for the opening moment."""
    r = [dict(id="car00", x=-196.0, y=LANE["out"], yaw=0, player=True)]
    q = [("car06", -168, 5.75, 0), ("car03", -140, 9.05, 0), ("car09", -96, 5.75, 0), ("car05", -72, 9.05, 0), ("car10", 78, 9.05, 0), ("car07", 60, 5.75, 0), ("car01", 122, 9.05, 0), ("car08", 206, 5.75, 0), ("car04", 258, 9.05, 0),
         ("car11", 520, 9.05, 0), ("car06", 486, 5.75, 0), ("car02", 610, 9.05, 0), ("car05", 660, 5.75, 0), ("car08", 845, 9.05, 0),
         ("car02", 40, -9.05, 180), ("car08", 30, -5.75, 180), ("car04", 38, -5.75, 180), ("car11", 96, -9.05, 180), ("car01", 160, -5.75, 180), ("car09", 214, -9.05, 180), ("car07", 288, -5.75, 180), ("car10", 386, -9.05, 180), ("car03", 404, -5.75, 180),
         ("car06", 498, -9.05, 180), ("car05", 540, -5.75, 180), ("car01", 640, -9.05, 180), ("car09", 700, -5.75, 180), ("car04", 830, -9.05, 180), ("car07", -90, -9.05, 180), ("car06", -170, -5.75, 180), ("car08", -262, -9.05, 180),
         ("car09", -7.75, -40, 90), ("car07", -4.35, -36, 90), ("car05", -4.35, -90, 90), ("car03", 7.75, 36, -90), ("car01", 4.35, 40, -90), ("car11", 7.75, 110, -90), ("car06", 4.35, 180, -90),
         ("car08", 742.2, -40, 90), ("car02", 745.8, -60, 90), ("car04", 755.8, 34, -90), ("car10", 755.8, 100, -90), ("car07", 752.2, 60, -90),
         ("car10", 460.8, 60, -90), ("car01", 463, 150, -90), ("car02", 436.6, 90, 90), ("car05", -376, -60, 90), ("car09", -350, 90, -94), ("car11", -390, -220, 86), ("car04", -357.6, -60, -93)]
    return r + [dict(id=i, x=x, y=y, yaw=a) for i, x, y, a in q]


def standing():
    """Vehicles that are part of the scenery: taxi ranks, buses at the station, cars on the lots. (id, x, y, yaw)"""
    o = []
    for i, x in enumerate((293, 300.5, 308, 315.5)):                    # taxi rank on the south side
        o.append((("car02", "car01", "car03", "car01")[i], x, -77.2, 180))
    for i, y in enumerate((-46, -53, -60)):
        o.append((("car01", "car02", "car01")[i], 287.2, y, 90))
    o += [("car10", 428, -71.8, 0), ("car10", 445, -83.0, 0), ("car10", 428, -83.0, 0)]                                     # buses in their bays
    return o
