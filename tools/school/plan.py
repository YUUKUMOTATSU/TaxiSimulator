"""Draws the plan of the driving school's course as the game understands it: kerbs, paint, things in the way, and with --routes the ways of the test driver.

    exam_test --plan plan.txt          (unreal/tests/exam_test.cpp reads Content/Exam/course.json)
    python tools/school/plan.py plan.txt plan.png [--routes] [--scale 12] [--part x0 y0 x1 y1]
"""
import argparse

from PIL import Image, ImageDraw

PAINT = {"white": "#ffffff", "paint_white": "#ffffff", "asphalt_new": "#4b4b4d", "asphalt": "#5f6062", "paver_light": "#b9b7b1", "lawn": "#7fa35a", "gutter": "#8d8b85", "yellow": "#f0b429", "orange": "#d9772b", "black": "#222222"}
TOP = {"lawn": "#7fa35a", "kerb": "#b9b6ae", "asphalt": "#6b6b6b"}


def main():
    a = argparse.ArgumentParser()
    a.add_argument("plan")
    a.add_argument("out")
    a.add_argument("--routes", action="store_true")
    a.add_argument("--scale", type=float, default=12)
    a.add_argument("--part", type=float, nargs=4, default=(-6, -6, 95, 128))
    a = a.parse_args()
    x0, y0, x1, y1 = a.part
    k = a.scale * 2                                                       # drawn at twice the size and made smaller
    im = Image.new("RGB", (int((x1 - x0) * k), int((y1 - y0) * k)), TOP["lawn"])
    d = ImageDraw.Draw(im)
    for line in open(a.plan, encoding="utf-8"):
        kind, name, pts = line.rstrip("\n").split("|")
        v = [float(q) for q in pts.split()]
        p = [((x - x0) * k, (y1 - y) * k) for x, y in zip(v[::2], v[1::2])]
        if kind == "around":
            d.polygon(p, "#565656")
            d.line(p + p[:1], "#e6e2d8", int(k * .15))
        elif kind == "island":
            d.polygon(p, TOP.get(name, "#a7a39a"))
            d.line(p + p[:1], "#e6e2d8", int(k * .15))
        elif kind == "ramp":
            d.polygon(p, "#474749")
        elif kind == "paint":
            d.polygon(p, PAINT.get(name, "#ff00ff"))
        elif kind == "solid":
            d.polygon(p, "#c03030")
        elif kind == "prop":
            d.ellipse([p[0][0] - k * .3, p[0][1] - k * .3, p[0][0] + k * .3, p[0][1] + k * .3], outline="#1c4fa0", width=3)
            d.line(p, "#1c4fa0", 3)
        elif kind == "route" and a.routes:
            d.line(p, "#ffe14d", 5)
        elif kind == "spot":
            d.polygon(p, outline="#40e0ff", width=4)
    im.resize((im.width // 2, im.height // 2), Image.LANCZOS).save(a.out)


if __name__ == "__main__":
    main()
