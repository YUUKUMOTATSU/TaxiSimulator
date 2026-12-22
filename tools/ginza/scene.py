"""Put the whole slice into Blender for a look: python scene.py out.png "eye,at,fov" [hour|night] [spp] [w h]"""
import json
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bpy

import buildings
import preview as V
import street
from facade import rng_of
from kit import to_blender


def load(only=None, veh=True):
    V.reset()
    site = json.load(open(os.path.join(HERE, "site.json")))
    n = 0
    lib = {}
    for P, _ in buildings.build(site, only):
        to_blender(P.m), to_blender(P.g)
        n += len(P.m.arrays()[3])
    P = street.ground(site, rng_of("street"))
    to_blender(P.m)
    n += len(P.m.arrays()[3])
    hide = bpy.data.collections.new("lib")
    for P in street.props():
        obs = [to_blender(q, hide) for q in (P.m, P.g) if q.n]
        lib[P.name] = obs
        if P.name.startswith(("subway", "koban")):
            place(lib, P.name, 0, 0, 0, 0)

    for name, x, y, yaw, s in street.furniture():
        place(lib, name, x, y, street.KERB, yaw, s)
    for o in street.signals():
        place(lib, o["prop"], o["x"], o["y"], o["z"], o["yaw"])
    if veh:
        try:
            import traffic_preview
            traffic_preview.add(lib, place, hide)
        except ImportError:
            pass
    return n


def place(lib, name, x, y, z, yaw, s=1.0):
    for o in lib[name]:
        q = bpy.data.objects.new(o.name, o.data)
        q.location, q.rotation_euler, q.scale = (x, y, z), (0, 0, math.radians(yaw)), (s, s, s)
        bpy.context.scene.collection.objects.link(q)


if __name__ == "__main__":
    t = time.time()
    n = load()
    night = len(sys.argv) > 3 and sys.argv[3].startswith("night")
    V.shade_all(night, wet=1.0 if night and "wet" in sys.argv[3] else 0.0)
    V.world(15 if night else float(sys.argv[3]) if len(sys.argv) > 3 else 13.0, night=night)
    print("tris", n, "ready", round(time.time() - t, 1), flush=True)
    eye, at, fov = eval(sys.argv[2])
    V.camera(eye, at, fov)
    spp = int(sys.argv[4]) if len(sys.argv) > 4 else 32
    w, h = (int(sys.argv[5]), int(sys.argv[6])) if len(sys.argv) > 6 else (960, 540)
    V.shoot(sys.argv[1], w, h, spp, exposure=.0)
    print("done", round(time.time() - t, 1))
