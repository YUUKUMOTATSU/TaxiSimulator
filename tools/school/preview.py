"""Pictures of the exported school car without Unreal or Blender: flat colours, one lamp, no shadows. For checking shapes and places only.

    python tools/school/preview.py unreal/TokyoTaxi/Import/school picture.png driver wheel dials ...      (names from VIEWS)
    STATE='{"steer": 90, "handbrake": 1, "selector": "D", "blinker": -1, "belt": 1}' sets the moving parts
"""
import json
import math
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

VIEWS = {  # eye, target, width of the picture in degrees
    "roof": ((-.5, -1.35, 1.72), (-.02, -.62, 1.36), 45), "lid": ((-3.3, -.4, 1.65), (-1.75, 0, 1.03), 45),
    "door": ((-1.6, -3.6, 1.5), (.3, -.8, .75), 42), "door2": ((2.6, -3.2, 1.5), (.3, -.8, .75), 42), "door_in": ((.1, -.2, 1.15), (.3, -.95, .75), 95), "sill": ((.2, -2.2, 1.7), (.3, -.7, .6), 70),
    "driver": ((-.08, -.36, 1.155), (.6, -.30, .98), 86), "wide": ((-.30, -.20, 1.22), (.7, -.10, .75), 95), "dials": ((-.05, -.36, 1.12), (.70, -.36, .893), 34), "wheel": ((-.02, -.36, 1.18), (.33, -.36, .86), 62),
    "centre": ((-.05, -.20, 1.08), (.62, -.02, .79), 40), "console": ((-.25, -.30, 1.05), (.25, -.02, .52), 60), "feet": ((.35, -.36, .80), (.95, -.36, .38), 70), "feet2": ((.35, .36, .80), (.95, .36, .38), 70),
    "left": ((-.08, -.36, 1.155), (.3, .60, 1.02), 80), "right": ((-.08, -.36, 1.155), (.5, -.95, 1.02), 70), "room": ((-.08, -.36, 1.155), (.39, 0, 1.28), 40), "back": ((.2, -.05, 1.15), (-1.2, 0, .85), 90), "belt": ((.55, .0, 1.15), (-.2, -.35, .75), 60),
    "front": ((4.6, 1.9, 1.35), (.3, 0, .68), 40), "rear": ((-4.8, -1.9, 1.5), (-.2, 0, .70), 40), "side": ((0, -7, 1.0), (0, 0, .72), 42), "nose": ((4.6, 0, .85), (2, 0, .62), 40), "tail": ((-4.6, 0, 1.0), (-2, 0, .75), 40), "top": ((-.3, -.01, 6), (-.3, 0, 0), 50), "mirror": ((2.2, -1.8, 1.3), (.68, -.9, 1.02), 30),
}


def glb(path):
    """[(material, vertices, normals, triangles)] in x forward, y left, z up."""
    b = open(path, "rb").read()
    n = struct.unpack_from("<I", b, 12)[0]
    d, raw = json.loads(b[20:20 + n]), b[28 + n:]

    def get(i):
        a = d["accessors"][i]
        v = d["bufferViews"][a["bufferView"]]
        k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        return np.frombuffer(raw, np.uint32 if a["componentType"] == 5125 else np.float32, a["count"] * k, v["byteOffset"]).reshape(-1, k)
    back = lambda q: np.c_[q[:, 0], -q[:, 2], q[:, 1]].astype(float)
    return [(d["materials"][p["material"]]["name"], back(get(p["attributes"]["POSITION"])), back(get(p["attributes"]["NORMAL"])), get(p["indices"]).reshape(-1, 3).astype(int)) for p in d["meshes"][0]["primitives"]]


def turn(axis, deg):
    a = np.asarray(axis, float) / np.linalg.norm(axis)
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    x, y, z = a
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s], [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s], [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


def assemble(folder):
    q = json.load(open(os.path.join(folder, "school.json"), encoding="utf-8"))["car"]
    st = {"steer": 0, "handbrake": 1, "selector": "P", "blinker": 0, "belt": 1, "door": 0, "pane": 0, "speed": 0, "rpm": .75, "fuel": .7, **json.loads(os.environ.get("STATE", "{}"))}
    I, o = np.eye(3), []

    def put(name, at=(0, 0, 0), R=I):
        o.extend((m, v @ R.T + at, n @ R.T, t) for m, v, n, t in glb(os.path.join(folder, "meshes", name + ".glb")))
    for n in ("body", "body_glass", "interior", "interior_glass", "lamps", "belt_on" if st["belt"] else "belt_off"):
        put(n)
    a = turn(q["door"]["axis"], st["door"])
    put("door", q["door"]["at"], a)
    d = turn(q["pane"]["axis"], q["pane"]["move"] * st["pane"])
    for m, v, n, t in glb(os.path.join(folder, "meshes", "door_glass.glb")):
        o.append((m, (v @ d.T + np.array(q["pane"]["at"]) - q["door"]["at"]) @ a.T + q["door"]["at"], n @ d.T @ a.T, t))
    put("steer", q["steer"]["at"], turn(q["steer"]["axis"], st["steer"]))
    put("selector", q["selector"]["at"], turn(q["selector"]["axis"], q["selector"][st["selector"]]))
    for n, k in (("handbrake", st["handbrake"]), ("blinker", st["blinker"]), ("wiper", 0), ("throttle", 0), ("brake", 0), ("brake2", 0)):
        put(n, q[n]["at"], turn(q[n]["axis"], q[n]["move"] * k))
    for k, g in q["needles"].items():
        put(g["mesh"], g["at"], turn(g["axis"], g["zero"] + g["per"] * st[k]))
    for at in q["speed"][:1]:
        put("seg_8", at)
    for i, at in enumerate(q["trip"]):
        put(f"ink_{i}", at)
    put("ink_point", q["point"])
    put("gear_" + st["selector"], q["gear"])
    for k, g in q["mirrors"].items():
        put(f"mirror_{k}", g["at"])
    s = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "unreal", "TokyoTaxi", "Content", "Exam", "school_car.json"), encoding="utf-8"))["size"]
    for x in (1, -1):
        for y in (1, -1):
            put("wheel", (x * s["wheelbase"] / 2, y * s["track_front"] / 2, s["tyre_radius"]), I if y > 0 else turn((0, 0, 1), 180))
    return o


def render(parts, table, eye, to, fov, w=960, h=600, k=1.2):
    W, H = int(w * k), int(h * k)
    f = np.asarray(to, float) - eye
    f /= np.linalg.norm(f)
    r = np.cross(f, (0, 0, 1.0))
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    fl = W / 2 / math.tan(math.radians(fov) / 2)
    depth, img = np.full(W * H, np.inf), np.tile(np.array([.55, .66, .78]), (W * H, 1))
    rng = np.random.default_rng(1)
    sun = np.array([-.35, -.45, .82])
    for mat, v, n, t in parts:
        p = table.get(mat, {})
        if p.get("kind") == "glass" and not mat.startswith(("amber", "tail")):
            continue
        a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
        mid = (a + b + c) / 3 - eye
        size = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
        far = np.maximum(np.linalg.norm(mid, axis=1) - np.linalg.norm(b - a, axis=1), .05)
        big, ahead = np.linalg.norm(b - a, axis=1) + np.linalg.norm(c - a, axis=1), mid @ f
        see = (ahead > .03 - big) & (np.abs(mid @ r) < np.maximum(ahead, 0) * W / 2 / fl + 2 * big) & (np.abs(mid @ u) < np.maximum(ahead, 0) * H / 2 / fl + 2 * big)
        num = np.where(see, np.ceil(np.minimum(size * (fl / far) ** 2 * 3, 4e5)), 0).astype(int)
        if not num.sum():
            continue
        i = np.repeat(np.arange(len(t)), num)
        s, q = rng.random(len(i)), rng.random(len(i))
        x = s + q > 1
        s[x], q[x] = 1 - s[x], 1 - q[x]
        P = a[i] + (b - a)[i] * s[:, None] + (c - a)[i] * q[:, None] - eye
        N = n[t[i, 0]] * (1 - s - q)[:, None] + n[t[i, 1]] * s[:, None] + n[t[i, 2]] * q[:, None]
        z = P @ f
        g = z > .03
        X, Y = (W / 2 + (P[g] @ r) / z[g] * fl).astype(int), (H / 2 - (P[g] @ u) / z[g] * fl).astype(int)
        N, V, z = N[g], P[g], z[g]
        ok = (X >= 0) & (X < W) & (Y >= 0) & (Y < H)
        j, z, N, V = (Y * W + X)[ok], z[ok], N[ok], V[ok]
        N = N / np.maximum(np.linalg.norm(N, axis=1), 1e-9)[:, None]
        back = np.einsum("ij,ij->i", N, V) > 0                           # seen from behind: shown in magenta when it is a solid
        o = np.lexsort((-z, j))
        j, z, N, back = j[o], z[o], N[o], back[o]
        if not len(j):
            continue
        last = np.r_[j[1:] != j[:-1], True]
        j, z, N, back = j[last], z[last], N[last], back[last]
        win = z < depth[j]
        j, z, N, back = j[win], z[win], N[win], back[win]
        col = np.array(p.get("color", [.7, .8, .9]))
        lit = .35 + .25 * N[:, 2] + .45 * np.maximum(N @ sun, 0) if p.get("kind") != "light" else np.full(len(j), 1.0)
        depth[j] = z
        img[j] = np.where(back[:, None], [.9, .1, .8], (np.maximum(col, .018) * lit[:, None]))
    img = np.clip(img, 0, 1).reshape(H, W, 3) ** (1 / 2.2)
    return Image.fromarray((img * 255).astype(np.uint8)).resize((w, h), Image.LANCZOS)


def one(a):
    folder, n = a
    return render(assemble(folder), json.load(open(os.path.join(folder, "materials.json"))), np.array(VIEWS[n][0], float), VIEWS[n][1], VIEWS[n][2])


def main():
    folder, out, names = sys.argv[1], sys.argv[2], sys.argv[3:] or ["driver", "front", "rear"]
    with ProcessPoolExecutor(6) as ex:
        pics = list(ex.map(one, [(folder, n) for n in names]))
    c = 1 if len(pics) == 1 else 2
    sheet = Image.new("RGB", (960 * c, 600 * math.ceil(len(pics) / c)))
    for i, p in enumerate(pics):
        sheet.paste(p, (960 * (i % c), 600 * (i // c)))
    sheet.save(out)


if __name__ == "__main__":
    main()
