"""Self-describing binary containers read by game/src/world/map_pack.gd.

Block  = u32 header length, JSON header [[name, dtype, count], ...], raw arrays
         (each array padded to 4 bytes).
Pack   = b"TXPK", u32 header length, JSON header, zstd-compressed blocks.
"""
import json
import struct

import numpy as np
import zstandard

DT = {"f": np.float32, "i": np.int32, "b": np.uint8}


def block(arrays):
    head, body = [], []
    for name, (dt, data) in arrays.items():
        a = np.ascontiguousarray(np.asarray(data), dtype=DT[dt]).ravel()
        if a.size == 0:
            continue
        raw = a.tobytes()
        head.append([name, dt, int(a.size)])
        body.append(raw + b"\0" * (-len(raw) % 4))
    h = json.dumps(head, separators=(",", ":")).encode()
    h += b" " * (-(len(h) + 4) % 4)
    return struct.pack("<I", len(h)) + h + b"".join(body)


def compress(raw):
    return zstandard.ZstdCompressor(level=19).compress(raw)


def write_pack(path, meta, blobs):
    """blobs: {key: (raw_size, compressed bytes)}; key "ix_iz" or a table name."""
    index, off, parts = {}, 0, []
    for k, (n, c) in blobs.items():
        index[k] = [off, len(c), n]
        parts.append(c)
        off += len(c)
    h = json.dumps({**meta, "index": index}, ensure_ascii=False, separators=(",", ":"),
                   default=lambda v: v.item()).encode()
    with open(path, "wb") as f:
        f.write(b"TXPK" + struct.pack("<I", len(h)) + h)
        for p in parts:
            f.write(p)
    return off
