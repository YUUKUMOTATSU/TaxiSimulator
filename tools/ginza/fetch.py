"""Downloads what the generators and materials need and the repository does not carry.

    python fetch.py --fonts DIR             five fonts, SIL Open Font License 1.1 (Google Fonts)
    python fetch.py --textures DIR          photo-scanned surfaces, CC0 (Poly Haven), plus means.json
"""
import argparse
import hashlib
import json
import os
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor

G = "https://fonts.gstatic.com/s/"
FONTS = {
    "serif.ttf": ("shipporimincho/v17/VdGDAZweH5EbgHY6YExcZfDoj0B4Z9Cm5A.ttf", "4ba344e2cb808e148da69ae10db7d446"),
    "sans.ttf": ("notosansjp/v57/-F6jfjtqLzI2JPCgQBnw7HFyzSD-AsregP8VFM8k75s.ttf", "5b2d36b6b5b9860d5e0699f60b44a3b5"),
    "heavy.ttf": ("notosansjp/v57/-F6jfjtqLzI2JPCgQBnw7HFyzSD-AsregP8VFLgk75s.ttf", "27acc3065e149d11fcbf8b863f3b0755"),
    "latin.ttf": ("cormorantgaramond/v21/co3umX5slCNuHLi8bLeY9MK7whWMhyjypVO7abI26QOD_iE9GnM.ttf", "9868f4ffd74cfd3bc94ca167ff2d290c"),
    "latin_sans.ttf": ("montserrat/v31/JTUHjIg1_i6t8kCHKm4532VJOt5-QNFgpCtZ6Ew-.ttf", "af37bf893061c3cdadab069f65420975"),
}
PH = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg"
MAPS = ("diff", "nor_gl", "rough")


def get(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 1000:
        return
    r = urllib.request.Request(url, headers={"User-Agent": "asset-fetch/1.0"})
    with urllib.request.urlopen(r, timeout=60) as f:
        data = f.read()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".part", "wb") as f:
        f.write(data)
    os.replace(path + ".part", path)


def fonts(out):
    for name, (url, md5) in FONTS.items():
        p = os.path.join(out, name)
        get(G + url, p)
        if hashlib.md5(open(p, "rb").read()).hexdigest() != md5:
            print(f"note: {name} differs from the version this was made with; lettering may shift slightly")


def textures(out, res):
    import numpy as np
    from PIL import Image

    from materials import MAT
    ids = sorted({m["tex"] for m in MAT.values() if m.get("tex")})
    means, bad = {}, []

    def one(i):
        try:
            for k in MAPS:
                get(f"{PH}/{res}/{i}/{i}_{k}_{res}.jpg", os.path.join(out, i, k + ".jpg"))
        except Exception as e:
            return i, None, e
        a = np.asarray(Image.open(os.path.join(out, i, "diff.jpg")).convert("RGB").resize((256, 256)), float) / 255
        a = np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
        return i, float((a @ [.2126, .7152, .0722]).mean()), None
    with ThreadPoolExecutor(4) as ex:
        for i, m, e in ex.map(one, ids):
            if e:
                bad.append(i)
                print(f"{i}: {e}")
            else:
                means[i] = round(m, 4)
    os.makedirs(out, exist_ok=True)
    json.dump(means, open(os.path.join(out, "means.json"), "w"), indent=1)
    print(f"{len(means)} of {len(ids)} surfaces in {out}")
    return bad


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--fonts")
    a.add_argument("--textures")
    a.add_argument("--res", default="2k", choices=("1k", "2k", "4k"))
    a = a.parse_args()
    if a.fonts:
        fonts(a.fonts)
    if a.textures and textures(a.textures, a.res):
        sys.exit("some surfaces are missing; the materials fall back to plain colours for those")
