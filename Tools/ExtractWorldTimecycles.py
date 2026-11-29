import argparse
import csv
import struct
from pathlib import Path

NAMES = dict(zip(
    ("day1_1", "day1_1a", "day1_2", "day1_3", "day1_4", "day1_5", "day1_5a", "day1_6", "night"),
    (0x8433112C, 0xFF427B86, 0x9CB1DD86, 0xEA535580, 0x4819F738, 0x48C9BBC0, 0xB6407D30, 0xA24A07E5, 0x796D5F9A)))
FIELDS = {
    "DiffuseRGB": (0x7623FEB2, 3),
    "AmbientRGB": (0x52194D72, 3),
    "SpecularRGB": (0x5855B1E7, 3),
    "FogHazeRGB": (0xC91C60C7, 3),
    "FogSkyRGB": (0x1D76EA96, 3),
    "FogDistanceScale": (0x72606030, 1),
    "FogHazeColourScale": (0x02C1F6CA, 1),
    "FogSkyColourScale": (0x9095E8B8, 1),
    "EnvSkyBrightness": (0x747F53A9, 1),
    "CarSpecScale": (0xB656E7C6, 1),
    "FogInLightScatter": (0x00756239, 1),
    "FogSunFalloff": (0x2EF8A8BF, 1),
}

def extract(path):
    b = Path(path).read_bytes()
    u = lambda p: struct.unpack_from("<I", b, p)[0]
    assert b[:4] == b"VPAK" and u(4) == 1
    bases = (u(0x20), u(0x1c))
    chunks = {}
    p = bases[0]
    while p + 8 <= len(b):
        size = u(p + 4)
        if size < 8 or p + size > len(b):
            break
        chunks[b[p:p+4]] = (p+8, p+size)
        p += size
    start, end = chunks[b"NrtP"]
    rel = {}
    base = 0
    for p in range(start, end-11, 12):
        offset, kind, target, dest = struct.unpack_from("<IHHI", b, p)
        if kind == 0:
            break
        if kind == 2:
            base = target
        elif kind == 3:
            rel[base, offset] = bases[target] + dest
    def resolve(p):
        return rel[0, p-bases[0]]
    start, end = chunks[b"NtaD"]
    cls = 0x399ED882
    header = next(p for p in range(start, end-32, 4)
                  if u(p) == cls and u(p+8) == 40 and (0, p+12-bases[0]) in rel)
    table = resolve(header+12)
    field_table = {}
    for i in range(u(header+8)):
        key, typ, offset, size, unk, count, flags = struct.unpack_from("<IIHBBHH", b, table+16*i)
        field_table[key] = (offset, size, count, flags)
    records = {}
    for p in range(start, end-32, 4):
        if u(p+4) != cls or (0, p+28-bases[0]) not in rel:
            continue
        key, _, parent, cap, unk, count, types, _ = struct.unpack_from("<8I", b, p)
        if count > 256 or (types & 0xffff) > 64:
            continue
        records[key] = (p, parent, resolve(p+28), count, types & 0xffff)
    def value(key, field, n):
        p, parent, layout, count, types = records[key]
        for q in range(p+32+4*((types+1)&~1), p+32+4*((types+1)&~1)+12*count, 12):
            if u(q) == field:
                loc = resolve(q+4) if n > 1 else q+4
                return struct.unpack_from("<"+"f"*n, b, loc)
        offset, size, _, flags = field_table[field]
        if offset + n*4 <= u(header+24) and offset != 0xffff:
            return struct.unpack_from("<"+"f"*n, b, layout+offset)
        if parent in records:
            return value(parent, field, n)
        raise ValueError(f"Missing {field:08X} in {key:08X}")
    rows = {}
    for name, key in NAMES.items():
        rows[name] = {name: value(key, field, n) for name, (field, n) in FIELDS.items()}
    return rows

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("attributes")
    args = parser.parse_args()
    rows = extract(args.attributes)
    import sys
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["collection", *FIELDS])
    for name, fields in rows.items():
        writer.writerow([name, *(",".join(format(v, ".9g") for v in fields[k]) for k in FIELDS)])
