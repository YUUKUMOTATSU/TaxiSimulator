"""Writes the driving school's car and the things on its course for Unreal: <out>/meshes/*.glb, materials.json, and school.json with the place of every moving part.

    GINZA_FONTS=<folder of tools/ginza/fetch.py --fonts> python tools/school/export.py --out unreal/TokyoTaxi/Import/school

Content/Python/build_school.py imports the result; build.ps1 -Area exam runs both.
"""
import argparse
import json
import os
import time

import car                                                               # first: it finds the folders of the other modules
import grain
import things
from gltf import probe, write
from materials import MAT, L, S
from weather import rain

LAMP = dict(day=4.0, base=.10, rough=.5)                                 # small lamps that have to be seen in the sun, and hardly at all when they are off


def matt(color, rough, spec, dirt=.04):
    """Grained plastic and cloth: their relief swallows most of the shine that smooth plastic has (0.5)."""
    return dict(S(color, rough, dirt=dirt, bump=0), spec=spec)


def C(color, rough, spec, grain, tile, bump=1.0, deep=.3, dust=.12):
    """Something in the cabin with a relief of grain.py, repeated every `tile` metres; deep: how much darker its valleys are."""
    return dict(kind="cabin", color=S(color, 1)["color"], rough=rough, spec=spec, grain=grain, tile=tile, bump=bump, deep=deep, dust=dust)


TABLE = {
    "dash_soft": C("#2a2b2d", .74, .22, "pebble", .105, .7, .35, .22), "dash_low": C("#47484a", .72, .22, "pebble", .105, .7, .3, .12), "dash_panel": C("#222325", .52, .32, "satin", .10, .45, .2, .10), "car_trim": C("#1b1c1e", .58, .30, "satin", .10, .5, .2, .10),
    "door_card": C("#303134", .74, .22, "pebble", .105, .7, .3, .12), "lining_light": C("#b4b2ab", .96, .10, "fleece", .12, .7, .18, 0), "thread": C("#8a8b8c", .8, .15, "weave", .05, .5, .3, 0), "slot": matt("#060606", 1, 0, 0),
    "mat_dark": C("#2b2b2c", 1, .08, "carpet", .14, 1.2, .55, .3), "wheel_grip": C("#202123", .50, .34, "leather", .075, .45, .3, .03), "seat_dark": C("#303136", .95, .10, "knit", .10, .9, .45, .10), "seat_mid": C("#5b5d62", .95, .10, "weave", .13, 1.0, .55, .06), "door_cloth": C("#45474c", .95, .10, "weave", .13, 1.0, .5, 0), "belt": C("#232427", .7, .22, "weave", .06, .8, .5, 0), "rubber": C("#1c1c1e", .82, .2, "satin", .12, .5, .3, .25),
    "tyre": C("#1f1f21", .84, .22, "satin", .16, .8, .3, .2), "tyre_text": C("#323235", .8, .22, "satin", .16, .6, .3, .2), "wheel_silver": S("#a9adb0", .30, .8, dirt=.12, bump=0, coat=1.0),
    "car_white": S("#e6e7e6", .24, 0, dirt=.07, bump=0, coat=1.0), "door_pan": S("#c4c6c7", .3, 0, dirt=.2, bump=0, coat=1.0),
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
    "sign_paper": S("#eceeec", .42, dirt=.05, bump=0), "sign_scarlet": S("#c3141d", .4, dirt=.05, bump=0), "sign_navy": S("#0d4aa3", .4, dirt=.05, bump=0),
    "sign_amber": S("#eeb20c", .42, dirt=.08, bump=0), "sign_ink": S("#131416", .5, dirt=.05, bump=0), "cone_red": S("#d8391c", .5, dirt=.12, bump=0), "tail_off": S("#4a0b0c", .25, dirt=.05, bump=0),
    "fence_green": S("#2f6148", .5, .1, dirt=.15, bump=0), "pane_dark": S("#1b242c", .10, dirt=.05, bump=0), "wall_cream": S("#d9d2c0", .8, dirt=.35, bump=.1), "wall_blue": S("#2b5f98", .55, dirt=.15, bump=0),
    "wall_white": S("#dcdcd8", .8, dirt=.35, bump=.1), "wall_grey": S("#a9aaa6", .8, dirt=.35, bump=.1), "wall_brick": S("#9a6f58", .8, dirt=.35, bump=.2), "roof_dark": S("#3b4046", .6, dirt=.3, bump=.2), "roof_brown": S("#6b4a3a", .65, dirt=.3, bump=.2),
})

# the town and the school's own buildings
TABLE.update({
    "side_white": S("#dad9d3", .78, dirt=.16, bump=.05), "side_cream": S("#cfc4a8", .78, dirt=.16, bump=.05), "side_grey": S("#8f9396", .7, dirt=.16, bump=.05), "side_brown": S("#6d5444", .75, dirt=.16, bump=.05), "side_brick": S("#93604a", .8, tex="rectangular_facade_tiles", scale=2.0, tint=.9, dirt=.15, bump=.5),
    "roof_tile": S("#4c5358", .42, dirt=.2, bump=.1), "roof_steel": S("#4b5257", .4, .3, dirt=.15, bump=.02), "roof_edge": S("#58534c", .6, dirt=.1, bump=0),
    "frame_brown": S("#4b3a2e", .4, .3, dirt=.05, bump=0), "frame_dark": S("#2a2b2d", .35, .4, dirt=.05, bump=0), "door_wood": S("#5b3a25", .5, dirt=.05, bump=0), "door_steel": S("#7f8a8c", .45, .1, dirt=.12, bump=0),
    "pane_lace": S("#8f938f", .10, dirt=.02, bump=0), "unit_white": S("#d6d5cd", .5, dirt=.14, bump=0), "unit_grey": S("#9a9d9c", .5, .2, dirt=.15, bump=0), "unit_grille": S("#3b3e40", .6, dirt=.05, bump=0),
    "wall_block": S("#9c9a93", .9, dirt=.45, bump=.2), "joint_grey": S("#5f5d58", .95, dirt=0, bump=0), "gravel": S("#8e8a80", .95, tex="asphalt_floor", scale=.8, tint=.7, dirt=.3, bump=1.0), "brick_red": S("#8a4a36", .85, tex="rectangular_facade_tiles", scale=1.0, tint=.9, dirt=.2, bump=.5),
    "roof_flat": S("#8d9294", .85, dirt=.5, bump=.3), "roof_teal": S("#58b8a8", .5, .1, dirt=.3, bump=.05), "roof_rust": S("#7b4030", .9, .1, dirt=.5, bump=.3),
    "cloth_wash_a": matt("#d9dbdc", .95, .05, .02), "cloth_wash_b": matt("#7d93ad", .95, .05, .02), "cloth_wash_c": matt("#c7a08c", .95, .05, .02),
    "pole_grey": S("#8d8b85", .85, dirt=.3, bump=.1), "wire_black": S("#151516", .6, dirt=0, bump=0), "post_orange": S("#d9601a", .4, dirt=.1, bump=0), "mirror_steel": S("#e8ecee", .02, 1.0, dirt=.02, bump=0), "rail_white": S("#d9dad6", .4, .1, dirt=.2, bump=0),
    "vending_lit": L("#e8f1ff", 260, .5, .8, .2), "can_a": S("#b3201c", .3, .2, dirt=.03, bump=0), "can_b": S("#2b5fa8", .4, .1, dirt=.05, bump=0), "can_c": S("#2f7a45", .3, .2, dirt=.03, bump=0), "can_d": S("#c9a227", .3, .2, dirt=.03, bump=0), "can_e": S("#e2e0da", .3, .2, dirt=.03, bump=0),
})

# the people
TABLE.update({
    "skin_a": matt("#c99a78", .55, .3, 0), "skin_b": matt("#d8ae90", .52, .3, 0), "lip": matt("#a8685a", .5, .3, 0), "eye_white": matt("#d8d6d0", .3, .4, 0), "eye_dark": matt("#1a120d", .15, .5, 0),
    "hair_dark": matt("#15110f", .55, .25, 0), "hair_brown": matt("#3a2417", .55, .25, 0), "bag": matt("#33302d", .6, .3, .05),
    "cloth_navy": matt("#232c42", .9, .1, .05), "cloth_grey": matt("#5c5f64", .92, .08, .05), "cloth_sand": matt("#b7a78c", .95, .05, .05), "cloth_denim": matt("#3a4c68", .95, .06, .08), "cloth_green": matt("#46604c", .95, .05, .05),
    "cloth_black": matt("#1f2023", .92, .08, .05), "cloth_wine": matt("#7a2230", .7, .2, 0), "shoe_dark": matt("#1c1715", .4, .4, .05), "shoe_light": matt("#c9c8c4", .7, .2, .1),
})



def T(color, alpha, soft, grain, rag):
    """A mark on the ground: how strong it is, the share of its width in which it fades, how fine and how much it is broken up."""
    return dict(kind="stain", color=S(color, 1)["color"], alpha=alpha, soft=soft, grain=grain, rag=rag)


STAINS = {
    "stain_joint": T("#1d1b18", .85, .5, 9.0, .35), "stain_age": T("#4d4a40", .34, .02, 3.0, .55), "stain_dust": T("#48443b", .55, 1.0, 2.6, .8), "stain_tyre": T("#17171a", .30, 1.0, .9, .6),
    "stain_oil": T("#141210", .62, 1.0, 5.0, .5),
}
TABLE.update(STAINS)
TABLE.update({"grass_blade": dict(kind="blade", color=S("#56692f", 1)["color"], color2=S("#958a55", 1)["color"], rough=.6), "weed_leaf": dict(kind="leaf", color=S("#4a6a2c", 1)["color"], color2=S("#8a8440", 1)["color"], rough=.55)})


def R(color, old, paint=None, wear=1.0, bump=1.1):
    """Road (M_Road): the colour of the asphalt, how old it is, and what is painted on it."""
    return dict(kind="road", color=S(color, 1)["color"], old=old, bump=bump, wear=wear, **(dict(paint=S(paint, 1)["color"]) if paint else {}))


TABLE.update({
    "asphalt": R("#525253", 1.0), "asphalt_new": R("#484849", .3), "paint_white": R("#5b5b5a", 1.0, "#dedcd4"), "paint_yellow": R("#5b5b5a", 1.0, "#d99a1c"), "paint_orange": R("#5b5b5a", 1.0, "#c4622a"),
    "lawn": dict(kind="lawn", color=S("#4a5a2a", 1)["color"], color2=S("#877c50", 1)["color"], bump=1.2),
})


def W(a, b, rough=.42, through=(.95, 1.0, .35)):
    """Scanned leaves: what the photograph is multiplied with, between two tints; and the light that comes through."""
    return dict(kind="twig", color=list(a), color2=list(b), rough=rough, through=list(through))


TABLE.update({
    "leaf_photo": W((.72, .80, .80), (1.05, 1.0, .75)), "leaf_photo_dark": W((.48, .62, .85), (.72, .82, .80), .36), "leaf_photo_young": W((1.05, 1.08, .8), (1.3, 1.12, .7)),
    "leaf_photo_hedge": W((.52, .68, .8), (.9, .95, .75), .4), "twig_photo": S("#5d5440", .85, dirt=.1, bump=0),
    "bark_photo": dict(S("#6a5b4c", .9, dirt=.15, bump=.95, scale=1.0), sample="bark"),
})

COURSE = (*STAINS, "gutter", "asphalt", "asphalt_new", "lawn", "kerb", "paint_white", "paint_yellow", "paint_orange", "panel_red", "panel_white", "paver_light")      # what the game builds the course from (ExamYard.cpp)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--out", required=True)
    a = a.parse_args()
    t = time.time()
    grain.write(os.path.join(a.out, "grain"))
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
    mixed = [(m["mesh"], k) for m in man if m["kind"] in ("car", "props") and not m["glass"] for k in m["mats"] if table.get(k, {}).get("kind") in ("glass", "stain")]
    if mixed:                                                            # build_level.py makes these for Nanite, which shows a rough stand-in as soon as one material lets light through
        raise SystemExit(f"light goes through a part of a solid mesh: {mixed}")
    json.dump(dict(level="School", meshes=man, car=spec), open(os.path.join(a.out, "school.json"), "w", encoding="utf-8"), indent=1)
    json.dump({k: table[k] for k in used}, open(os.path.join(a.out, "materials.json"), "w"), indent=1)
    size = sum(os.path.getsize(os.path.join(folder, f)) for f in os.listdir(folder)) / 1e6
    print(f"{len(man)} meshes, {sum(m['tris'] for m in man):,} triangles, {size:.0f} MB, {time.time() - t:.0f} s")


if __name__ == "__main__":
    main()
