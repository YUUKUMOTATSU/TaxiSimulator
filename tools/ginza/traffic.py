"""Lanes of the slice and where vehicles stand when the level opens. Left-hand traffic."""
import numpy as np

from street import HALF, HX0, HX1, MATSUYA, MIYUKI

LANE = {"out": 5.55, "in": 1.95}                                        # distance of the lane centres from the middle line
END = 330.0


def crown(x, y):
    """Road surface height on Chuo-dori (same formula as street.ground)."""
    if abs(y) > HALF:
        return 0.0
    d = 0 if HX0 - 4 < x < HX1 + 4 else min(abs(x - HX0 + 4), abs(x - HX1 - 4)) / 12
    return .09 * (1 - (y / HALF) ** 2) * min(d, 1)


def lanes():
    """Centre lines with the stop lines on them: (id, points, [(distance, signal phase)], speed km/h)."""
    o = []
    for name, y in LANE.items():
        for d in (1, -1):                                               # +x keeps to y > 0
            x0, x1 = -END * d, END * d
            pts = [[x0, y * d, 0], [x1, y * d, 0]]
            stops = [(-23.9, "A"), (MATSUYA[0] - 5.2, "C"), (MIYUKI[0] - 5.0, "D")] if d > 0 else [(25.3, "A"), (MATSUYA[1] + 5.0, "C"), (MIYUKI[1] + 5.0, "D")]
            o.append(dict(id=f"chuo_{name}_{'p' if d > 0 else 'n'}", pts=pts, stops=sorted((round(abs(s - x0), 2), p) for s, p in stops), speed=40))
    for x, d in ((-6.2, 1), (-2.4, 1), (5.4, -1), (9.4, -1)):            # Harumi-dori, both ways; heading +y keeps to its left (-x)
        pts = [[x, -END * d, 0], [x, END * d, 0]]
        o.append(dict(id=f"harumi_{x:.0f}", pts=pts, stops=[(END - 20.6, "B")], speed=50))
    for (a, b), d, p in ((MATSUYA, -1, "C"), (MIYUKI, 1, "D")):          # one-way side streets
        x = (a + b) / 2
        o.append(dict(id=f"side_{x:.0f}", pts=[[x, -150 * d, 0], [x, 150 * d, 0]], stops=[(150 - 12.2, p + "x")], speed=20))
    return o


def parked():
    """Vehicles for the opening moment, by the clock of phase A just turning green."""
    r = [dict(id="car00", x=-58.0, y=5.35, yaw=0, player=True)]
    q = [("car02", 38, -5.55, 180), ("car05", 31.5, -1.95, 180), ("car06", 39.5, -1.95, 180), ("car01", 47, -5.55, 180), ("car10", 60, -5.5, 180), ("car07", 49, -1.95, 180),
         ("car04", -30, 1.95, 0), ("car09", -38, 1.95, 0), ("car03", -27.5, 5.55, 0), ("car08", 66, 5.5, 0), ("car01", 84, 5.5, 0), ("car06", 97, 1.95, 0),
         ("car11", -9, -46, 90), ("car05", 5.4, 38, -90), ("car02", 5.4, 46, -90), ("car09", 9.4, 40, -90), ("car01", -100, -5.5, 180), ("car04", -88, -1.95, 180), ("car06", -116, -1.95, 180), ("car07", 150, -5.5, 180), ("car03", 170, 5.5, 0), ("car10", 196, -5.5, 180)]
    return r + [dict(id=i, x=x, y=y, yaw=a) for i, x, y, a in q]
