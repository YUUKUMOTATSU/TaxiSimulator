"""Look-dev scene in Blender (needs bpy). Builds once, then renders any number of views.

    python scene.py build   CACHE out.blend
    python scene.py render  out.blend out.png "(eye),(at),fov" day|night|wet [hour] [spp] [w h]
"""
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bpy                                                               # noqa: E402

import preview as V                                                      # noqa: E402
import street                                                            # noqa: E402
import traffic                                                           # noqa: E402

KERB = street.KERB


def place(lib, name, x, y, z, yaw, s=1.0):
    for o in lib[name]:
        q = bpy.data.objects.new(o.name, o.data)
        q.location, q.rotation_euler, q.scale = (x, y, z), (0, 0, math.radians(yaw)), (s, s, s)
        bpy.context.scene.collection.objects.link(q)


def fill(cache, only=None):
    import assets
    from kit import to_blender
    hide = bpy.data.collections.new("lib")
    lib, n = {}, 0
    for kind, key, path in assets.ensure(cache):
        if only and kind == "city" and not set(key) & set(only):
            continue
        ms, info = assets.load(path)
        n += sum(len(m.T[0]) for m in ms)
        if kind in ("city", "street"):
            for m in ms:
                to_blender(m)
        elif kind == "props":
            for m in ms:
                lib.setdefault(m.name.replace("_glass", ""), []).append(to_blender(m, hide))
        else:
            sp = info["spec"]
            by = {m.name.split("_", 1)[1]: to_blender(m, hide) for m in ms}
            lib[sp["id"]] = (by, sp)
    for name in list(lib):
        if name.startswith(("subway", "koban")):
            place(lib, name, 0, 0, 0, 0)
    for name, x, y, yaw, s in street.furniture():
        place(lib, name, x, y, KERB, yaw, s)
    heads = {}
    for o in street.signals():
        k = o["prop"]
        if "phase" in o:                                                # one copy of the head per lens that is lit
            on = street.lit(o["phase"], "ped" in k, "A")
            if on not in heads:
                heads[on] = k + on
                lib[k + on] = []
                for q in lib[k]:
                    me = q.data.copy()
                    for i, m in enumerate(me.materials):
                        if m.name.startswith("sig_") and m.name != on:
                            me.materials[i] = bpy.data.materials.get("sig_off") or bpy.data.materials.new("sig_off")
                    lib[k + on].append(bpy.data.objects.new(k + on, me))
            k = heads[on]
        place(lib, k, o["x"], o["y"], o["z"], o["yaw"])
    for c in traffic.parked():
        car(lib, **c)
    return n


def car(lib, id, x, y, yaw, steer=0.0, **_):
    from mathutils import Euler, Matrix, Vector
    by, sp = lib[id]
    W = Matrix.Translation((x, y, traffic.crown(x, y))) @ Matrix.Rotation(math.radians(yaw), 4, "Z")
    for k, o in by.items():
        at = [Matrix.Identity(4)]
        if k == "wheel":
            at = [Matrix.Translation((sx * sp["wheelbase"] / 2, sy * sp["track"] / 2, sp["tyre"])) @ Matrix.Rotation((0 if sy > 0 else math.pi) + (steer if sx > 0 else 0), 4, "Z") for sx in (1, -1) for sy in (1, -1)]
        elif k == "steer":
            at = [Matrix.Translation(sp["steer"])]
        elif k == "andon":
            at = [Matrix.Translation(sp["andon"])]
        for m in at:
            q = bpy.data.objects.new(o.name, o.data)
            q.matrix_world = W @ m
            bpy.context.scene.collection.objects.link(q)


if __name__ == "__main__":
    t = time.time()
    if sys.argv[1] == "build":
        V.reset()
        n = fill(sys.argv[2], eval(sys.argv[4]) if len(sys.argv) > 4 else None)
        bpy.ops.wm.save_as_mainfile(filepath=sys.argv[3], compress=False)
        print(f"{n:,} unique triangles, {time.time() - t:.0f} s")
    else:
        _, _, blend, out, cam, mode, *r = sys.argv
        bpy.ops.wm.open_mainfile(filepath=blend)
        hour, spp = float(r[0]) if r else 13.0, int(r[1]) if len(r) > 1 else 24
        w, h = (int(r[2]), int(r[3])) if len(r) > 3 else (960, 540)
        V.shade_all(mode != "day", 1.0 if mode == "wet" else 0.0)
        V.world(hour, night=mode != "day")
        if mode != "day":
            V.lamps(street.lights())
        V.camera(*eval(cam))
        V.shoot(out, w, h, spp, exposure=float(os.environ.get("EV", .8 if mode == "day" else 1.4)))
        print(os.path.basename(out), f"{time.time() - t:.0f} s")
