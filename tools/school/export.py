"""Writes the driving school's car and the things on its course for Unreal: <out>/meshes/*.glb, materials.json, and school.json with the place of every moving part.

    GINZA_FONTS=<folder of tools/ginza/fetch.py --fonts> python tools/school/export.py --out unreal/TokyoTaxi/Import/school

Content/Python/build_school.py imports the result; build.ps1 -Area exam runs both.
"""
import argparse
import json
import os
import time

import car                                                               # first: it finds the folders of the other modules
import things
from gltf import probe, write
from materials import MAT, L, S
from weather import rain

LAMP = dict(day=4.0, base=.10, rough=.5)                                 # small lamps that have to be seen in the sun, and hardly at all when they are off


def matt(color, rough, spec, dirt=.04):
    """Grained plastic and cloth: their relief swallows most of the shine that smooth plastic has (0.5)."""
    return dict(S(color, rough, dirt=dirt, bump=0), spec=spec)


TABLE = {
    "dash_soft": matt("#26272a", .92, .12), "dash_panel": matt("#1c1d1f", .5, .3), "door_card": matt("#2c2d30", .92, .12), "lining_light": matt("#aeada7", 1, .05, .03), "slot": matt("#060606", 1, 0, 0),
    "mat_dark": matt("#222223", 1, .02, .1), "wheel_grip": matt("#1a1b1c", .62, .25), "seat_dark": matt("#2b2c30", 1, .03), "seat_mid": matt("#505256", 1, .03), "door_cloth": matt("#393b40", 1, .03), "belt": matt("#1c1d1f", .8, .15), "rubber": matt("#18181a", .9, .1),
    "trim_silver": S("#a9acae", .30, .85, dirt=.02, bump=0), "buckle_red": S("#c01818", .4, dirt=0, bump=0),
    "dial_face": S("#08090a", .55, dirt=0, bump=0), "dial_white": L("#f2f6ff", 110, 4.0, rough=.6), "needle_red": L("#ff3a1c", 160, 5.0),
    "lcd_back": L("#e9a24a", 45, 6.0, .55, .5), "lcd_ink": S("#1a0f06", .7, dirt=0, bump=0), "seg_back": S("#05070c", .35, dirt=0, bump=0), "seg_blue": L("#5aa9ff", 420, 6.0), "seg_dim": L("#7fd0ff", 90, 5.0),
    "stop_lamp": L("#ff1408", 900), "head_lamp": L("#fff8ee", 9000, 1.0, .45, .12), "back_lamp": L("#fff4e2", 2500, 2.0, .6, .25), "high_lamp": S("#dfe3e6", .10, .6, dirt=0, bump=0),   # nobody drives with the high beam in here
    "lamp_house": S("#1b1d20", .22, dirt=0, bump=0), "lamp_silver": S("#c9cdd0", .12, .95, dirt=0, bump=0), "tail_house": S("#8e1114", .28, .2, dirt=0, bump=0), "reflex_red": S("#9c0f12", .12, dirt=.05, bump=0, coat=1.0),
    "grille_dark": matt("#0a0b0c", .7, .15), "arch_lining": matt("#0c0c0d", .95, .05, .3), "heat_line": matt("#4a3a30", .7, .2, 0),
    **{f"tell_{k}": L("#23ff6a", 320, **LAMP) for k in ("left", "right", "left2", "right2", "lamps", "start")},
    **{f"tell_{k}": L("#ff2410", 320, **LAMP) for k in ("brake", "belt", "door", "bag", "oil", "battery", "hazard", "brake2")},
    "tell_engine": L("#ff9a12", 320, **LAMP),
    **{f"mirror_{k}": dict(kind="mirror") for k in car.MIRRORS},          # shows what a camera behind the glass sees
}

# signs, obstacles and buildings of the course
TABLE.update({
    "yard_lens": L("#fff0d8", 9000, 0.0, .7, .3), "pane_lit": L("#ffd9a0", 34, 0.0, .035, .10),
    "rail_lamp_l": L("#ff1408", 900, 4.0, .12, .3), "rail_lamp_r": L("#ff1408", 900, 4.0, .12, .3),
    "lawn": S("#4a5f35", .95, tex="leafy_grass", scale=2.0, tint=.75, dirt=.3, bump=.9),
    "paint_orange": S("#c4622a", .7, dirt=.35, bump=.5), "sign_paper": S("#eceeec", .42, dirt=.05, bump=0), "sign_scarlet": S("#c3141d", .4, dirt=.05, bump=0), "sign_navy": S("#0d4aa3", .4, dirt=.05, bump=0),
    "sign_amber": S("#eeb20c", .42, dirt=.08, bump=0), "sign_ink": S("#131416", .5, dirt=.05, bump=0), "cone_red": S("#d8391c", .5, dirt=.12, bump=0), "tail_off": S("#4a0b0c", .25, dirt=.05, bump=0),
    "fence_green": S("#2f6148", .5, .1, dirt=.15, bump=0), "pane_dark": S("#1b242c", .10, dirt=.05, bump=0), "wall_cream": S("#d9d2c0", .8, dirt=.35, bump=.1), "wall_blue": S("#2b5f98", .55, dirt=.15, bump=0),
    "wall_white": S("#dcdcd8", .8, dirt=.35, bump=.1), "wall_grey": S("#a9aaa6", .8, dirt=.35, bump=.1), "wall_brick": S("#9a6f58", .8, dirt=.35, bump=.2), "roof_dark": S("#3b4046", .6, dirt=.3, bump=.2), "roof_brown": S("#6b4a3a", .65, dirt=.3, bump=.2),
})

# the people
TABLE.update({
    "skin_a": matt("#c99a78", .55, .3, 0), "skin_b": matt("#d8ae90", .52, .3, 0), "lip": matt("#a8685a", .5, .3, 0), "eye_white": matt("#d8d6d0", .3, .4, 0), "eye_dark": matt("#1a120d", .15, .5, 0),
    "hair_dark": matt("#15110f", .55, .25, 0), "hair_brown": matt("#3a2417", .55, .25, 0), "bag": matt("#33302d", .6, .3, .05),
    "cloth_navy": matt("#232c42", .9, .1, .05), "cloth_grey": matt("#5c5f64", .92, .08, .05), "cloth_sand": matt("#b7a78c", .95, .05, .05), "cloth_denim": matt("#3a4c68", .95, .06, .08), "cloth_green": matt("#46604c", .95, .05, .05),
    "cloth_black": matt("#1f2023", .92, .08, .05), "cloth_wine": matt("#7a2230", .7, .2, 0), "shoe_dark": matt("#1c1715", .4, .4, .05), "shoe_light": matt("#c9c8c4", .7, .2, .1),
})

COURSE = ("asphalt", "asphalt_new", "lawn", "kerb", "paint_white", "paint_yellow", "paint_orange", "panel_red", "panel_white", "paver_light")      # what the game builds the course from (ExamYard.cpp)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--out", required=True)
    a = a.parse_args()
    t = time.time()
    folder = os.path.join(a.out, "meshes")
    os.makedirs(folder, exist_ok=True)
    meshes, spec = car.build()
    man = []
    kinds = [(m, "car" if m.name in ("body", "wheel", "interior", "steer") else "part") for m in meshes]
    for m, kind in (*kinds, *things.build(meshes), (rain(), "part"), (probe(), "probe")):
        man.append(dict(write(os.path.join(folder, m.name + ".glb"), m), kind=kind, pivot=[0, 0, 0], glass=m.name.endswith("_glass") or m.name == "rain"))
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
