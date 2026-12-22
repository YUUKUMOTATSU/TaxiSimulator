#!/usr/bin/env python3
"""Download the raw map layers of a region from Overture Maps (OSM-derived) and
the Copernicus 30 m elevation model. Everything lands in <raw>/<region>/.

    python fetch.py --raw /path/to/raw [--region tokyo]
"""
import argparse
import math
import os
import time
import urllib.request

import pyarrow.compute as pc
import pyarrow.dataset as ds
import pyarrow.fs as fs
import pyarrow.parquet as pq

from regions import REGIONS

RELEASE = "2026-12-16.0"
ROOT = f"overturemaps-us-west-2/release/{RELEASE}"
LAYERS = {
    "segment": "theme=transportation/type=segment",
    "building": "theme=buildings/type=building",
    "building_part": "theme=buildings/type=building_part",
    "infrastructure": "theme=base/type=infrastructure",
    "water": "theme=base/type=water",
    "land_use": "theme=base/type=land_use",
    "land": "theme=base/type=land",
    "place": "theme=places/type=place",
}


def fetch_layer(s3, layer, bbox, out):
    w, s, e, n = bbox
    d = ds.dataset(f"{ROOT}/{LAYERS[layer]}", filesystem=s3, format="parquet")
    flt = ((pc.field("bbox", "xmin") < e) & (pc.field("bbox", "xmax") > w)
           & (pc.field("bbox", "ymin") < n) & (pc.field("bbox", "ymax") > s))
    t = d.to_table(filter=flt)
    pq.write_table(t, out, compression="zstd")
    return t.num_rows


def fetch_dem(bbox, folder):
    w, s, e, n = bbox
    for lat in range(math.floor(s), math.floor(n) + 1):
        for lon in range(math.floor(w), math.floor(e) + 1):
            k = f"Copernicus_DSM_COG_10_N{lat:02d}_00_E{lon:03d}_00_DEM"
            out = os.path.join(folder, f"dem_{lat}_{lon}.tif")
            if not os.path.exists(out):
                urllib.request.urlretrieve(
                    f"https://copernicus-dem-30m.s3.amazonaws.com/{k}/{k}.tif", out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", required=True)
    ap.add_argument("--region", choices=REGIONS)
    a = ap.parse_args()
    s3 = fs.S3FileSystem(anonymous=True, region="us-west-2",
                         proxy_options=os.environ.get("HTTPS_PROXY"))
    for rid in ([a.region] if a.region else REGIONS):
        folder = os.path.join(a.raw, rid)
        os.makedirs(folder, exist_ok=True)
        fetch_dem(REGIONS[rid]["bbox"], folder)
        for layer in LAYERS:
            out = os.path.join(folder, layer + ".parquet")
            if os.path.exists(out):
                continue
            t0 = time.time()
            rows = fetch_layer(s3, layer, REGIONS[rid]["bbox"], out)
            print(f"{rid}/{layer}: {rows} rows in {time.time() - t0:.0f}s", flush=True)


if __name__ == "__main__":
    main()
