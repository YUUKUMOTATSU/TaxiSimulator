"""Writes the driving school's car for Unreal: <out>/meshes/*.glb, materials.json, and school.json with the place of every moving part.

    GINZA_FONTS=<folder of tools/ginza/fetch.py --fonts> python tools/school/export.py --out unreal/TokyoTaxi/Import/school

Content/Python/build_school.py imports the result; build.ps1 -Area exam runs both.
"""
import argparse
import json
import os
import time

import car                                                               # first: it finds the folders of the other modules
from gltf import probe, write
from materials import MAT, L, S

LAMP = dict(day=4.0, base=.10, rough=.5)                                 # small lamps that have to be seen in the sun, and hardly at all when they are off


def matt(color, rough, spec, dirt=.04):
    """Grained plastic and cloth: their relief swallows most of the shine that smooth plastic has (0.5)."""
    return dict(S(color, rough, dirt=dirt, bump=0), spec=spec)


TABLE = {
    "dash_soft": matt("#26272a", .92, .12), "dash_panel": matt("#1c1d1f", .5, .3), "door_card": matt("#2c2d30", .92, .12), "lining_light": matt("#aeada7", 1, .05, .03), "slot": matt("#060606", 1, 0, 0),
    "carpet_dark": matt("#222223", 1, .02, .1), "wheel_grip": matt("#1a1b1c", .62, .25), "seat_dark": matt("#2b2c30", 1, .03), "seat_mid": matt("#505256", 1, .03), "belt": matt("#1c1d1f", .8, .15), "rubber": matt("#18181a", .9, .1),
    "trim_silver": S("#a9acae", .30, .85, dirt=.02, bump=0), "buckle_red": S("#c01818", .4, dirt=0, bump=0),
    "dial_face": S("#08090a", .55, dirt=0, bump=0), "dial_white": L("#f2f6ff", 110, 4.0, rough=.6), "needle_red": L("#ff3a1c", 160, 5.0),
    "lcd_back": L("#e9a24a", 45, 6.0, .55, .5), "lcd_ink": S("#1a0f06", .7, dirt=0, bump=0), "seg_back": S("#05070c", .35, dirt=0, bump=0), "seg_blue": L("#5aa9ff", 420, 6.0), "seg_dim": L("#7fd0ff", 90, 5.0),
    "stop_lamp": L("#ff1408", 900),
    **{f"tell_{k}": L("#23ff6a", 320, **LAMP) for k in ("left", "right", "left2", "right2", "lamps", "start")},
    **{f"tell_{k}": L("#ff2410", 320, **LAMP) for k in ("brake", "belt", "door", "bag", "oil", "battery", "hazard", "brake2")},
    "tell_engine": L("#ff9a12", 320, **LAMP),
    **{f"mirror_{k}": dict(kind="mirror") for k in car.MIRRORS},          # shows what a camera behind the glass sees
}

COURSE = ("asphalt", "asphalt_new", "grass", "kerb", "paint_white", "panel_red", "panel_white")      # what the game builds the course from (ExamYard.cpp)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--out", required=True)
    a = a.parse_args()
    t = time.time()
    folder = os.path.join(a.out, "meshes")
    os.makedirs(folder, exist_ok=True)
    meshes, spec = car.build()
    man = []
    for m in (*meshes, probe()):
        man.append(dict(write(os.path.join(folder, m.name + ".glb"), m), kind="probe" if m.name == "probe" else "car" if m.name in ("body", "wheel", "interior", "steer") else "part", pivot=[0, 0, 0], glass=m.name.endswith("_glass")))
    keep = {m["mesh"] + ".glb" for m in man}
    for f in os.listdir(folder):
        if f.endswith(".glb") and f not in keep:
            os.remove(os.path.join(folder, f))
    table = {**MAT, **TABLE}
    used = sorted({k for m in man for k in m["mats"]} - {"probe"} | {k for k in COURSE if k in table})
    miss = [k for k in used if k not in table]
    if miss:
        raise SystemExit(f"undefined materials: {miss}")
    json.dump(dict(level="School", meshes=man, car=spec), open(os.path.join(a.out, "school.json"), "w", encoding="utf-8"), indent=1)
    json.dump({k: table[k] for k in used}, open(os.path.join(a.out, "materials.json"), "w"), indent=1)
    size = sum(os.path.getsize(os.path.join(folder, f)) for f in os.listdir(folder)) / 1e6
    print(f"{len(man)} meshes, {sum(m['tris'] for m in man):,} triangles, {size:.0f} MB, {time.time() - t:.0f} s")


if __name__ == "__main__":
    main()
