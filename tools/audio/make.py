#!/usr/bin/env python3
"""Synthesises every sound effect. No samples are used.

    python make.py --out ../../game/assets/audio
"""
import argparse
import os
import wave

import numpy as np
from scipy import signal

SR = 32000
rng = np.random.default_rng(4)


def save(out, name, x, peak=0.85):
    x = np.asarray(x, float)
    x = x / max(np.abs(x).max(), 1e-9) * peak
    with wave.open(os.path.join(out, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())


def t_(d):
    return np.arange(int(SR * d)) / SR


def noise(d, lo, hi, order=2):
    """Band-limited noise that loops without a click (filtered on a circle)."""
    n = int(SR * d)
    f = np.fft.rfftfreq(n, 1 / SR)
    m = 1 / np.sqrt(1 + (lo / np.maximum(f, 1e-3)) ** (2 * order)) / np.sqrt(1 + (f / hi) ** (2 * order))
    return np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * m, n)


def env(t, a, d):
    return np.minimum(t / a, 1) * np.exp(-np.maximum(t - a, 0) / d)


def engine(cyl_hz, d, rough, harm):
    """Loop of a four cylinder at a fixed speed; the game shifts its pitch."""
    n = int(round(SR * d))
    cycles = round(cyl_hz / 2 * d)            # whole engine cycles so that it loops
    ph = np.arange(n) / n * cycles
    out = np.zeros(n)
    for k in range(1, 60):
        order = k / 2
        amp = harm(order) * (1.0 if k % 4 == 0 else 0.30 if k % 2 == 0 else 0.13)
        out += amp * np.sin(2 * np.pi * k * ph * 1.0 + rng.random() * 6.28)
    pulses = (0.5 + 0.5 * np.cos(2 * np.pi * 4 * ph)) ** 3
    return out / np.abs(out).max() + rough * pulses * noise(d, 180, 2600) * 1.4


def main(out):
    os.makedirs(out, exist_ok=True)
    save(out, "engine_low", engine(50, 1.6, 0.35, lambda o: 1 / (1 + (o / 5.0) ** 1.5)))
    save(out, "engine_high", engine(100, 1.6, 0.5, lambda o: 1 / (1 + (o / 11.0) ** 1.3)))
    n = int(SR * 1.5)
    ph = np.arange(n) / n
    whine = sum(a * np.sin(2 * np.pi * round(f * 1.5) * ph + p) for f, a, p in ((420, 1, 0), (840, .5, 1), (1260, .22, 2), (2520, .12, .4)))
    save(out, "motor", whine * (1 + 0.1 * np.sin(2 * np.pi * 9 * ph)) + 0.15 * noise(1.5, 300, 3000), 0.5)
    save(out, "road", noise(3.0, 60, 420) * 1.0 + noise(3.0, 500, 2400) * 0.28)
    save(out, "wet_road", noise(3.0, 1200, 7000, 1))
    save(out, "wind", noise(4.0, 140, 900) * (1 + 0.35 * np.sin(2 * np.pi * np.arange(int(SR * 4)) / SR / 2)))
    sk = noise(1.2, 900, 1500, 4)
    tt = np.arange(len(sk)) / SR
    save(out, "skid", sk + 0.6 * np.sin(2 * np.pi * 960 * tt + 3 * np.sin(2 * np.pi * 5 * tt / 1.2 * 1.2)))
    # rain on a roof: many short taps over a hiss
    n = int(SR * 4)
    r = noise(4.0, 1800, 9000, 1) * 0.5
    tap = np.exp(-np.arange(500) / 60) * np.sin(np.arange(500) * 0.55)
    for p in rng.integers(0, n, 900):
        idx = (p + np.arange(500)) % n
        r[idx] += tap * rng.random() ** 2 * 2.6
    save(out, "rain", r)
    # city bed: distant traffic, faint murmur
    save(out, "city", noise(8.0, 50, 260) + 0.35 * noise(8.0, 260, 900) * (1 + 0.4 * np.sin(2 * np.pi * np.arange(SR * 8) / SR / 4)))
    # relay clicks, warm and slightly different on and off
    for nm, f in (("tick", 1500), ("tock", 1130)):
        t = t_(0.06)
        save(out, nm, (np.sin(2 * np.pi * f * t) * np.exp(-t * 170) + 0.8 * rng.standard_normal(len(t)) * np.exp(-t * 520)), 0.5)
    t = t_(0.09)
    save(out, "beep", np.sin(2 * np.pi * 2050 * t) * np.minimum(1, (0.09 - t) * 90) * np.minimum(1, t * 500), 0.45)
    t = t_(0.22)
    save(out, "fare", (np.sin(2 * np.pi * 1320 * t) + 0.4 * np.sin(2 * np.pi * 2640 * t)) * env(t, 0.003, 0.07), 0.4)
    t = t_(0.7)
    save(out, "ring", sum(np.where(t >= s, np.sin(2 * np.pi * f * t) * env(np.maximum(t - s, 0), 0.004, 0.16), 0)
                          for s, f in ((0, 1046.5), (0.12, 1318.5), (0.24, 1568.0), (0.36, 2093.0))), 0.6)
    t = t_(0.9)
    save(out, "success", sum(np.where(t >= s, np.sin(2 * np.pi * f * t) * env(np.maximum(t - s, 0), 0.005, 0.3), 0)
                             for s, f in ((0, 783.99), (0.1, 987.77), (0.2, 1174.66), (0.3, 1567.98))), 0.6)
    t = t_(0.5)
    save(out, "warn", sum(np.where((t >= s) & (t < s + 0.16), np.sin(2 * np.pi * f * t), 0) for s, f in ((0, 740), (0.2, 587))), 0.5)
    # sliding door: motor, latch
    t = t_(1.5)
    m = (np.sin(2 * np.pi * 118 * t) + 0.5 * signal.sawtooth(2 * np.pi * 236 * t)) * np.minimum(t * 8, 1) * (t < 1.3)
    m += noise(1.5, 300, 1800) * 0.25 * (t < 1.3)
    k = np.exp(-np.maximum(t - 1.32, 0) * 60) * (t > 1.32)
    save(out, "door_slide", 0.3 * m + k * (noise(1.5, 80, 900) * 3 + np.sin(2 * np.pi * 85 * t) * 2), 0.7)
    t = t_(0.45)
    thud = np.sin(2 * np.pi * (95 - 60 * t) * t) * np.exp(-t * 22) * 1.6
    save(out, "door_shut", thud + noise(0.45, 200, 2600) * np.exp(-t * 48) * 1.3, 0.8)
    save(out, "door_open", noise(0.45, 400, 3200) * np.exp(-t * 60) + 0.4 * np.sin(2 * np.pi * 130 * t) * np.exp(-t * 34), 0.6)
    # horn: two discs, 420 and 500 Hz
    d = 1.0
    t = np.arange(int(SR * d)) / SR
    h = sum(np.tanh(3 * np.sin(2 * np.pi * f * t)) for f in (420, 500))
    b, a = signal.butter(2, [350, 3800], "band", fs=SR)
    save(out, "horn", signal.filtfilt(b, a, h), 0.8)
    t = t_(0.7)
    save(out, "crash", noise(0.7, 70, 4200, 1) * np.exp(-t * 9) + 1.4 * np.sin(2 * np.pi * 62 * t) * np.exp(-t * 14)
         + 0.5 * noise(0.7, 2500, 9000) * np.exp(-t * 5) * (rng.random(len(t)) > 0.7), 0.95)
    # receipt printer
    t = t_(1.1)
    save(out, "printer", noise(1.1, 900, 6000) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 46 * t))) * (t < 1.0), 0.45)
    t = t_(0.8)
    coin = sum(np.where(t >= s, sum(np.sin(2 * np.pi * f * t + s) * g for f, g in ((4200, 1), (6300, .7), (7900, .5)))
                        * np.exp(-np.maximum(t - s, 0) * 22), 0) for s in (0, .07, .19, .33))
    save(out, "coins", coin, 0.45)
    # crossing signal for blind pedestrians: cuckoo
    t = t_(0.6)
    save(out, "cuckoo", np.where(t < 0.18, np.sin(2 * np.pi * 1180 * t) * env(t, 0.01, 0.12), 0)
         + np.where(t > 0.24, np.sin(2 * np.pi * 930 * t) * env(np.maximum(t - 0.24, 0), 0.01, 0.16), 0), 0.4)
    # passing train
    n = int(SR * 4)
    tr = noise(4.0, 60, 700) + 0.3 * noise(4.0, 900, 3000)
    clack = np.exp(-np.arange(1600) / 260) * np.sin(np.arange(1600) * 0.05)
    for p in range(0, n, SR // 2):
        for o in (0, 2600):
            idx = (p + o + np.arange(1600)) % n
            tr[idx] += clack * 3
    save(out, "train", tr)
    wp = t_(1.2)
    save(out, "wiper", noise(1.2, 250, 1400) * np.abs(np.sin(np.pi * wp / 0.6)) ** 1.5, 0.35)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    main(ap.parse_args().out)
