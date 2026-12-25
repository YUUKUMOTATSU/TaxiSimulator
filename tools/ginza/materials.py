"""Every surface in the slice. Used for the Blender preview and written to materials.json for Unreal.

kind: solid | glass | light | leaf        tex: Poly Haven asset id (None = plain with noise)
scale: metres covered by one texture tile  dirt: 0..1 streaks and grime  bump: normal strength
"""


def srgb(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [round(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4, 5) for x in c]


def S(color, rough=0.6, metal=0.0, tex=None, scale=1.0, dirt=0.25, bump=0.3, tint=0.0, coat=0.0):
    return dict(kind="solid", color=srgb(color), rough=rough, metal=metal, tex=tex, scale=scale, dirt=dirt, bump=bump,
                tint=tint, coat=coat)


def L(color, power, day=1.0, base=None, rough=None):
    """Light-emitting surface; power in cd/m2 at night. base: how light it looks when it only reflects (0.75 when left out); rough: 0.35 when left out."""
    return dict(kind="light", color=srgb(color), power=power, day=day, **{k: v for k, v in (("base", base), ("rough", rough)) if v is not None})


def G(color="#ffffff", rough=0.0, alpha=0.08):
    return dict(kind="glass", color=srgb(color), rough=rough, alpha=alpha)


MAT = {
    # stone, concrete, tile
    "granite_beige": S("#cdbfa8", .62, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.35),
    "granite_light": S("#b9b6ae", .6, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.3),
    "granite_dark": S("#2b2a2b", .22, tex="asphalt_floor", scale=2.3, tint=0.97, dirt=.12, bump=.1),
    "limestone": S("#ddd5c4", .7, tex="beige_wall_001", scale=3.0, tint=0.85, dirt=.3),
    "concrete": S("#9a9892", .8, tex="concrete_wall_008", scale=2.7, dirt=.5, tint=0.8),
    "concrete_dark": S("#6c6a66", .8, tex="concrete_wall_008", scale=2.7, tint=0.85, dirt=.5),
    "stucco": S("#c9c5bb", .85, tex="beige_wall_001", scale=3.0, tint=0.85, dirt=.55),
    "tile_brown": S("#6e4634", .42, tex="rectangular_facade_tiles", scale=2.0, tint=0.95, dirt=.25),
    "tile_white": S("#d9d8d2", .35, tex="rectangular_facade_tiles", scale=2.0, tint=0.95, dirt=.35),
    "tile_grey": S("#85847f", .4, tex="rectangular_facade_tiles", scale=2.0, tint=0.9, dirt=.35),
    # metal and panels
    "panel_white": S("#e9e9e6", .34, dirt=.18, bump=.05),
    "panel_cream": S("#d8d0bf", .4, dirt=.22, bump=.05),
    "panel_grey": S("#8d9194", .38, .3, dirt=.2, bump=.05),
    "panel_bronze": S("#4a3528", .36, .75, dirt=.15, bump=.05),
    "alu": S("#c3c6c8", .32, 1.0, dirt=.15, bump=.05),
    "alu_dark": S("#3a3c3f", .38, .8, dirt=.12, bump=.05),
    "steel": S("#a9acae", .22, 1.0, dirt=.08, bump=.03),
    "bronze": S("#6b4a2c", .3, 1.0, dirt=.15, bump=.05),
    "copper_green": S("#6f9a86", .7, .1, dirt=.4),
    "gold": S("#c79a3c", .22, 1.0, dirt=.03, bump=.02),
    "black": S("#101113", .4, dirt=.1, bump=.05),
    "galv": S("#8f9496", .5, .9, dirt=.35),
    "paint_grey": S("#74787a", .45, dirt=.25),
    "paint_cream": S("#cfc9b6", .5, dirt=.35),
    "paint_green": S("#2f4a3e", .45, dirt=.25),
    "pole": S("#4b4a47", .38, .5, dirt=.2),
    "red_post": S("#c1201b", .3, dirt=.15, coat=.4),
    "tile_shimmer": S("#a9c6d2", .12, .35, dirt=.05, bump=.02, coat=.5),
    "mesh_sheet": S("#8b9296", .9, dirt=.3),
    # street
    "asphalt": S("#4a4a4a", .86, tex="asphalt_pit_lane", scale=2.0, tint=0.9, dirt=.4, bump=0.9),
    "asphalt_new": S("#363637", .84, tex="asphalt_pit_lane", scale=2.0, tint=0.92, dirt=.25, bump=0.9),
    "asphalt_red": S("#7d4a3c", .86, tex="asphalt_pit_lane", scale=2.0, tint=0.97, dirt=.4, bump=0.9),
    "paint_white": S("#dcdcd6", .62, dirt=.6, bump=.5),
    "paint_yellow": S("#d99a1c", .62, dirt=.55, bump=.5),
    "kerb": S("#b2afa7", .66, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.45),
    "gutter": S("#8f8d87", .75, tex="concrete_wall_008", scale=2.7, dirt=.55, tint=0.85),
    "paver_light": S("#b3aea3", .6, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.4),
    "paver_mid": S("#918c82", .6, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.4),
    "paver_dark": S("#6a6660", .58, tex="asphalt_floor", scale=2.3, tint=0.92, dirt=.4),
    "tactile": S("#d6a21e", .6, dirt=.45),
    "iron": S("#3c3a38", .55, .85, dirt=.5),
    "rubber": S("#17171a", .8, dirt=.3),
    # inside
    "room_white": S("#dedbd2", .8, dirt=.05, bump=.1),
    "room_warm": S("#c4ad8c", .75, dirt=.05, bump=.1),
    "room_dark": S("#3f3a36", .7, dirt=.05, bump=.1),
    "room_floor": S("#8b7355", .35, tex="wood_floor_worn", scale=2.0, dirt=.1),
    "room_stone": S("#c9c3b6", .18, tex="marble_01", scale=2.4, tint=.5, dirt=.03),
    "carpet": S("#5b5a5e", .95, dirt=.1),
    "wood": S("#7a5636", .45, tex="wood_table_001", scale=1.5, tint=0.6, dirt=.08),
    "blind": S("#dcdad4", .7, dirt=.1),
    "curtain": S("#b7a88f", .9, dirt=.1),
    "cloth_a": S("#2d3440", .9), "cloth_b": S("#9c2f2f", .9), "cloth_c": S("#cbb894", .9), "cloth_d": S("#e4e2dc", .9),
    "cloth_e": S("#51624c", .9), "cloth_f": S("#1b1b1d", .9),
    "mannequin": S("#e6e3dd", .3, dirt=.02, bump=0.0),
    # glass
    "glass": G(), "glass_shop": G(alpha=.04), "glass_blue": G("#a9c4cc", alpha=.35), "glass_bronze": G("#8a6f58", alpha=.45),
    "glass_grey": G("#7f8a90", alpha=.4), "glass_frost": G("#e8f0f0", .35, .6),
    # light
    "lit_ceiling": L("#fff1dc", 900), "lit_cool": L("#f2f6ff", 1000), "lit_warm": L("#ffd3a0", 700),
    "lit_shop": L("#fff0dd", 2600), "lit_white": L("#fbfbff", 900, .9), "lit_dim": L("#ffd9ae", 90, .4),
    "sign_white": L("#ffffff", 650), "sign_warm": L("#ffe3b8", 600), "sign_red": L("#ff2a1c", 420), "sign_blue": L("#2a6bff", 420),
    "sign_green": L("#19b35a", 380), "sign_yellow": L("#ffc21f", 520), "sign_teal": L("#4fd0c4", 420), "sign_pink": L("#ff6fa0", 420),
    "clock_face": L("#fff3d6", 260, .7), "lamp_warm": L("#ffdcae", 9000, 0.0), "lamp_white": L("#fff4e2", 9000, 0.0),
    "sig_green": L("#1fffb0", 4200), "sig_red": L("#ff2612", 4200), "sig_yellow": L("#ffb417", 4200),
    "head_lamp": L("#fff8ee", 9000), "tail_lamp": L("#ff1408", 900), "tail_dim": L("#ff1408", 160), "blinker": L("#ff9012", 1500),
    "sig_off": S("#17191a", .3, dirt=.05, bump=0),
    "sig_ped_green": L("#1fffb0", 1500), "sig_ped_red": L("#ff2612", 1500), "sign_blue_panel": L("#0f4fb5", 260, .5),
    "sign_pink_matte": S("#d86a8d", .6, dirt=.02),
    # planting
    "bark": S("#6a5b4c", .9, tex="japanese_zelkova_bark", scale=1.8, dirt=.2, bump=.9, tint=0.45),
    "leaf": dict(kind="leaf", color=srgb("#4f7a2c"), color2=srgb("#a9a03a"), rough=.45),
    "hedge": dict(kind="leaf", color=srgb("#2f5324"), color2=srgb("#4f7a2c"), rough=.5),
    "soil": S("#4a3b2e", .95, dirt=.3, bump=.8),
    # cars
    "car_black": S("#050608", .18, .0, dirt=.05, bump=0, coat=1.0), "car_indigo": S("#0b1026", .18, .3, dirt=.05, bump=0, coat=1.0),
    "car_white": S("#e8e9e8", .2, .0, dirt=.05, bump=0, coat=1.0), "car_silver": S("#9fa3a6", .25, .8, dirt=.05, bump=0, coat=1.0),
    "car_red": S("#6e0d10", .2, .3, dirt=.05, bump=0, coat=1.0), "car_blue": S("#1b2f55", .2, .4, dirt=.05, bump=0, coat=1.0),
    "car_green": S("#1d5a35", .2, .0, dirt=.05, bump=0, coat=1.0), "car_yellow": S("#e0a010", .2, .0, dirt=.05, bump=0, coat=1.0),
    "car_gap": S("#050505", .7, dirt=0, bump=0), "car_trim": S("#121315", .45, dirt=.05, bump=.05), "chrome": S("#dfe2e4", .06, 1.0, dirt=.02, bump=0),
    "car_glass": G("#3c4548", alpha=.55), "car_glass_front": G("#c9d6d4", alpha=.14), "lamp_lens": G("#f4f7f8", alpha=.08), "tail_lens": G("#b00a08", alpha=.45),
    "amber_lens_l": G("#ff9a1a", alpha=.35), "amber_lens_r": G("#ff9a1a", alpha=.35), "scr_digit": L("#ff3c14", 900), "scr_flag": L("#ff2a12", 1400), "rain": G("#c8d2dc", alpha=.3), "car_lining": S("#c9c6bf", .85, dirt=.03), "sign_white_soft": L("#fff6e8", 420, .55), "sign_plain": S("#d9dadb", .4, dirt=.02, bump=0),
    "scr_meter": L("#ff4a20", 60), "scr_nav": L("#3b6ea8", 90), "scr_cluster": L("#9fc4ff", 50), "scr_ad": L("#d8e6ff", 90), "scr_sign": L("#ff3018", 700), "mirror": S("#e8ebec", .02, 1.0, dirt=0, bump=0),
    "seat": S("#8d8b87", .8, dirt=.05), "seat_cover": S("#ecebe6", .85, dirt=.03), "dash": S("#232427", .6, dirt=.05), "tyre": S("#151516", .82, dirt=.35, bump=.4),
    "wheel_silver": S("#a4a8ab", .28, .9, dirt=.15, bump=.02), "plate_green": S("#1c6a3f", .45, dirt=.1, bump=0), "plate_text": S("#f1f3ee", .5, dirt=.05, bump=0),
    # Makuhari: paving, planting, big-building fronts, railway
    "pave_walk": S("#a89f92", .74, tex="floor_pavement", scale=2.0, tint=.8, dirt=.4, bump=.9), "pave_brick": S("#8a6f60", .76, tex="pavement_06", scale=1.8, tint=.8, dirt=.4, bump=.9),
    "pave_plaza": S("#b7b2a6", .62, tex="grey_tiles", scale=2.2, tint=.9, dirt=.35, bump=.6), "pave_deck": S("#9c9a94", .7, tex="floor_pavement", scale=2.0, tint=.9, dirt=.35, bump=.6),
    "pave_yard": S("#8f8c85", .82, tex="concrete_wall_008", scale=2.7, tint=.85, dirt=.5), "grass": S("#5f6d38", .95, tex="leafy_grass", scale=2.0, tint=.55, dirt=.4, bump=.9),
    "water": S("#16282b", .05, dirt=0, bump=.02), "ballast": S("#77716a", .95, dirt=.5, bump=.5), "sand": S("#b9a986", .95, dirt=.2),
    "panel_black": S("#1a1b1e", .42, dirt=.12, bump=.05), "panel_red": S("#b01622", .35, dirt=.1, bump=.05), "panel_brown": S("#3d3533", .5, dirt=.15, bump=.05),
    "panel_sand": S("#cfc3ae", .55, dirt=.25, bump=.05), "panel_pink": S("#d3c4b8", .6, dirt=.3, bump=.05), "panel_silver": S("#c4c9cc", .42, .55, dirt=.2, bump=.05), "panel_blue": S("#3f86c4", .42, dirt=.2, bump=.05),
    "stone_brown": S("#8c7a68", .6, tex="asphalt_floor", scale=2.3, tint=.92, dirt=.3), "train_silver": S("#b9bdc0", .3, .9, dirt=.15, bump=.03), "train_red": S("#a3123f", .35, dirt=.1, bump=.02),
    "glass_sky": G("#86a9bb", alpha=.5), "glass_teal": G("#5f8f92", alpha=.55), "glass_ink": G("#41586a", alpha=.6),
    "leaf_dark": dict(kind="leaf", color=srgb("#2c4720"), color2=srgb("#526b2c"), rough=.42), "leaf_gold": dict(kind="leaf", color=srgb("#b98a24"), color2=srgb("#8a8b34"), rough=.5),
    "palm": dict(kind="leaf", color=srgb("#4c6a2c"), color2=srgb("#7c8540"), rough=.5), "palm_dry": dict(kind="leaf", color=srgb("#8a7350"), color2=srgb("#6f5b3d"), rough=.8),
    "hedge_core": S("#1c2b14", .95, dirt=.1),
    # lit rooms seen from the street: at night walls and ceilings shine by themselves, because the lamps in them are too small to light them from afar
    "glow_wall": L("#e9dcc6", 60, 0.0), "glow_ceiling": L("#f3efe6", 105, 0.0), "glow_warm": L("#ffd7a6", 70, 0.0), "guide_blue": L("#0c3a8c", 240, .1, rough=.85),
    # whole windows with light behind them: dark by day
    "win_on": L("#fff1dc", 420, 0.0, .06), "win_warm": L("#ffd3a0", 320, 0.0, .06), "win_dim": L("#ffd9ae", 90, 0.0, .06), "win_train": L("#f2f6ff", 700, 0.0, .05),
}
