#!/usr/bin/env python3
"""Pedestrians and passengers as smooth implicit figures.

    python make.py --out ../../game/assets/people

Every figure is one GLB node whose surfaces are named after what they are (skin,
hair, top, bottom, shoe, ...). TEXCOORD_0 stores limb id and weight, which the
game's person.gdshader uses to swing arms and legs, so a crowd is one MultiMesh.
"""
import argparse
import multiprocessing as mp
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "vehicles"))
from carlib import mesh_sdf, rbox, smax, smin, write_glb  # noqa: E402

TORSO, LEG_L, LEG_R, ARM_L, ARM_R = range(5)


def cap(p, a, b, ra, rb):
    """Tapered capsule."""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a
    q = [p[i] - a[i] for i in range(3)]
    t = np.clip((q[0] * d[0] + q[1] * d[1] + q[2] * d[2]) / (d @ d), 0, 1)
    return np.sqrt(sum((q[i] - d[i] * t) ** 2 for i in range(3))) - (ra + (rb - ra) * t)


def ell(p, c, r):
    q = [(p[i] - c[i]) / r[i] for i in range(3)]
    k = np.sqrt(sum(v * v for v in q))
    return (k - 1) * min(r)


def person(kind):
    """{material: [(limb, distance function)]}"""
    f = kind["fem"]
    sh, hip = (0.170, 0.150) if f else (0.205, 0.145)
    coat = kind["coat"]
    parts = {}

    def add(m, limb, fn):
        parts.setdefault(m, []).append((limb, fn))
    # head: skull, jaw, nose, ears, neck
    z = 1.60
    add("skin", TORSO, lambda *p: smin(smin(smin(ell(p, (0.0, 0, z + 0.015), (0.096, 0.076, 0.112)), ell(p, (0.022, 0, z - 0.055), (0.066, 0.056, 0.062)), 0.03),
                                            cap(p, (0.086, 0, z + 0.012), (0.106, 0, z - 0.022), 0.008, 0.013), 0.012),
                                       cap(p, (-0.018, 0, z - 0.08), (-0.028, 0, 1.42), 0.047, 0.055), 0.03))
    for s in (1, -1):
        add("skin", TORSO, lambda *p, s=s: ell(p, (-0.005, s * 0.078, z), (0.022, 0.010, 0.030)))
        add("eye", TORSO, lambda *p, s=s: ell(p, (0.083, s * 0.031, z + 0.018), (0.008, 0.013, 0.007)))
    # hair
    skull = lambda *p: ell(p, (-0.010, 0, z + 0.030), (0.109, 0.087, 0.116))
    face = lambda *p: rbox(p, (0.115, 0, z - 0.055), (0.062, 0.075 if not f else 0.058, 0.115), 0.04)
    hair = lambda *p: smax(smax(skull(*p), -face(*p), 0.012), (z - (0.075 if not f else 0.06)) - p[2], 0.01)
    if kind["hair"] == "long":
        add("hair", TORSO, lambda *p: smin(hair(*p), smax(ell(p, (-0.055, 0, z - 0.09), (0.062, 0.085, 0.165)), p[0] - 0.02, 0.02), 0.03))
    elif kind["hair"] == "bun":
        add("hair", TORSO, lambda *p: smin(hair(*p), ell(p, (-0.115, 0, z + 0.05), (0.045, 0.045, 0.045)), 0.02))
    elif kind["hair"] == "cap":
        add("hair", TORSO, hair)
        add("bag", TORSO, lambda *p: smin(smax(ell(p, (-0.005, 0, z + 0.045), (0.114, 0.092, 0.105)), (z + 0.045) - p[2], 0.01),
                                          rbox(p, (0.115, 0, z + 0.052), (0.055, 0.062, 0.006), 0.006), 0.01))
    else:
        add("hair", TORSO, hair)
    # torso
    chest = 0.108 if not f else 0.098
    thick = 0.02 if coat else 0.0
    add("top", TORSO, lambda *p: smin(smin(ell(p, (0.0, 0, 1.27), (chest + thick, sh - 0.012 + thick, 0.20)),
                                           cap(p, (-0.01, sh - 0.03, 1.395), (-0.01, -(sh - 0.03), 1.395), 0.052 + thick, 0.052 + thick), 0.06),
                                      ell(p, (0.0, 0, 1.03), (0.100 + thick, hip - 0.005 + thick, 0.16)), 0.07))
    if f:
        add("top", TORSO, lambda *p: smin(ell(p, (0.075, 0.062, 1.265), (0.055, 0.060, 0.058)), ell(p, (0.075, -0.062, 1.265), (0.055, 0.060, 0.058)), 0.03))
    if kind["suit"]:
        # shirt front, tie and lapels
        add("shirt", TORSO, lambda *p: smax(ell(p, (0.004, 0, 1.27), (chest + 0.008, sh, 0.205)), np.maximum(np.abs(p[1]) - np.clip((p[2] - 1.14) * 0.22, 0, 0.06), 0.02 - p[0]), 0.004))
        if not f:
            add("tie", TORSO, lambda *p: smax(ell(p, (0.010, 0, 1.27), (chest + 0.008, sh, 0.208)), np.maximum(np.maximum(np.abs(p[1]) - 0.017, 0.03 - p[0]), 1.16 - p[2]), 0.004))
    if coat:     # long coat skirt
        add("top", TORSO, lambda *p: smax(ell(p, (0.0, 0, 0.98), (0.150, hip + 0.045, 0.42)), np.maximum(0.62 - p[2], p[2] - 1.12), 0.02))
    # legs
    for s, L in ((1, LEG_L), (-1, LEG_R)):
        y = s * 0.082
        w = 1.0 if not f else 0.92
        leg = lambda *p, y=y, w=w: smin(cap(p, (0, y, 0.90), (0.008, y, 0.50), 0.088 * w, 0.060 * w), cap(p, (0.008, y, 0.50), (-0.012, y, 0.095), 0.058 * w, 0.045 * w), 0.03)
        if kind["skirt"]:
            add("skin" if not kind["tights"] else "tights", L, lambda *p, y=y: smin(cap(p, (0, y, 0.70), (0.008, y, 0.50), 0.066, 0.052), cap(p, (0.0, y, 0.48), (-0.012, y, 0.09), 0.055, 0.034), 0.02))
        else:
            add("bottom", L, leg)
        add("shoe", L, lambda *p, y=y: smax(smin(ell(p, (0.045, y, 0.040), (0.135, 0.047, 0.050)), ell(p, (-0.045, y, 0.055), (0.060, 0.042, 0.060)), 0.03), 0.002 - p[2], 0.008))
    if kind["skirt"]:
        add("bottom", TORSO, lambda *p: smax(np.sqrt((p[0] / 0.95) ** 2 + (p[1] / 1.12) ** 2) - (0.125 + 0.075 * np.clip((1.02 - p[2]) / 0.5, 0, 1)), np.maximum(0.50 - p[2], p[2] - 1.02), 0.02))
    else:
        add("bottom", TORSO, lambda *p: ell(p, (-0.006, 0, 0.93), (0.108, hip, 0.115)))
    # arms
    for s, L in ((1, ARM_L), (-1, ARM_R)):
        a, e, h = (-0.01, s * (sh - 0.012), 1.385), (-0.03, s * (sh + 0.035), 1.115), (0.02, s * (sh + 0.045), 0.875)
        r = 1.0 if not f else 0.86
        add("top", L, lambda *p, a=a, e=e, h=h, r=r: smin(cap(p, a, e, 0.056 * r + thick, 0.045 * r + thick), cap(p, e, h, 0.045 * r + thick * 1.1, 0.034 * r + thick), 0.02))
        add("skin", L, lambda *p, h=h, s=s: smin(ell(p, (h[0] + 0.012, h[1], h[2] - 0.062), (0.030, 0.020, 0.062)), cap(p, (h[0] + 0.03, h[1] - s * 0.006, h[2] - 0.03), (h[0] + 0.05, h[1] - s * 0.012, h[2] - 0.075), 0.011, 0.008), 0.012))
    if kind["bag"] == "brief":
        add("bag", ARM_R, lambda *p: rbox(p, (0.03, -(sh + 0.050), 0.665), (0.19, 0.045, 0.125), 0.02))
        add("bag", ARM_R, lambda *p: rbox(p, (0.03, -(sh + 0.050), 0.80), (0.055, 0.010, 0.022), 0.008))
    elif kind["bag"] == "pack":
        add("bag", TORSO, lambda *p: smin(rbox(p, (-0.165, 0, 1.22), (0.075, 0.135, 0.20), 0.06), rbox(p, (-0.225, 0, 1.15), (0.03, 0.10, 0.09), 0.03), 0.02))
    elif kind["bag"] == "tote":
        add("bag", ARM_L, lambda *p: rbox(p, (0.0, sh + 0.085, 0.93), (0.15, 0.045, 0.13), 0.03))
    elif kind["bag"] == "case":     # rolling suitcase
        add("bag", TORSO, lambda *p: rbox(p, (-0.32, -0.26, 0.36), (0.13, 0.20, 0.29), 0.04))
        add("shoe", TORSO, lambda *p: smin(rbox(p, (-0.30, -0.26, 0.80), (0.010, 0.10, 0.012), 0.008), rbox(p, (-0.32, -0.26, 0.05), (0.12, 0.17, 0.03), 0.02), 0.01))
    return parts


BASE = dict(fem=False, coat=False, suit=False, skirt=False, tights=False, hair="short", bag=None)
KINDS = {
    "suit_m": dict(suit=True, bag="brief"), "casual_m": dict(bag="pack"), "coat_m": dict(coat=True, suit=True),
    "suit_f": dict(fem=True, suit=True, hair="bun", bag="tote"), "skirt_f": dict(fem=True, skirt=True, tights=True, hair="long", bag="tote"),
    "coat_f": dict(fem=True, coat=True, hair="long"), "cap_m": dict(hair="cap"), "travel_f": dict(fem=True, hair="short", bag="case"),
}


def weights(limb, v):
    z = v[:, 2]
    if limb == TORSO:
        w = np.zeros(len(v))
    elif limb in (LEG_L, LEG_R):
        w = np.clip((0.98 - z) / 0.14, 0, 1)
    else:
        w = np.clip((1.44 - z) / 0.08, 0, 1)
    return np.column_stack((np.full(len(v), limb, float), w))


def make(a):
    name, out = a
    parts = person({**BASE, **KINDS[name]})
    tri = {"top": 620, "bottom": 420, "skin": 460, "hair": 420, "shoe": 160, "bag": 180}
    out_parts = {}
    n = 0
    for mat, fs in parts.items():
        V, N, U, T, o = [], [], [], [], 0
        step = 0.005 if mat in ("eye",) else 0.0075 if mat in ("skin", "hair", "tie", "shirt") else 0.012
        for limb, f in fs:
            big = 1.9 if limb != TORSO or mat in ("top", "bottom", "bag", "shoe") else 1.8
            box = ((-0.5, -0.5, -0.02), (0.3, 0.5, big))
            if mat in ("skin", "hair", "eye") and limb == TORSO:
                box = ((-0.2, -0.16, 1.32), (0.2, 0.16, 1.82))
            if limb in (ARM_L, ARM_R):
                s = 1 if limb == ARM_L else -1
                y = sorted((s * 0.08, s * 0.40))
                box = ((-0.25, y[0], 0.5), (0.28, y[1], 1.5))
            if limb in (LEG_L, LEG_R):
                s = 1 if limb == LEG_L else -1
                y = sorted((s * -0.04, s * 0.22))
                box = ((-0.2, y[0], -0.02), (0.25, y[1], 1.05))
            v, nn, t = mesh_sdf(f, *box, step, tri.get(mat, 80))
            V.append(v)
            N.append(nn)
            U.append(weights(limb, v))
            T.append(t + o)
            o += len(v)
        out_parts[mat] = (np.vstack(V), np.vstack(N), np.vstack(U), np.vstack(T))
        n += len(out_parts[mat][3])
    write_glb(os.path.join(out, name + ".glb"), [(name, out_parts, (0, 0, 0))])
    return name, n


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    with mp.Pool() as pool:
        for r in pool.imap(make, [(k, a.out) for k in KINDS]):
            print(*r, flush=True)
