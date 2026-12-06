import argparse
import csv
import math
import mmap
from pathlib import Path
from SupplementStreetLights import placements

parser = argparse.ArgumentParser()
parser.add_argument("stream", type=Path)
parser.add_argument("database", type=Path)
args = parser.parse_args()
with args.stream.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
    owners = {(s, i, f"{k:08X}"): (lo, hi, o, ov)
              for k, n, s, i, lo, hi, o, m, flags, ov in placements(data)}
with args.database.open(newline="", encoding="utf-8") as f:
    rows = list(csv.DictReader(f))
missing = changed = 0
for r in rows:
    entry = owners.get((int(r["Section"]), int(r["Instance"]), r["SolidKey"].upper()))
    if not entry:
        missing += 1
        continue
    lo, hi, origin, override = entry
    fields = ("MinX", "MinY", "MinZ", "MaxX", "MaxY", "MaxZ", "OriginX", "OriginY", "OriginZ")
    if any(abs(a-float(r[k])) > .01 for a, k in zip((*lo, *hi, *origin), fields)) or override != int(r["OverrideIndex"]):
        changed += 1
print(f"Scenery owners: {len(owners)}; light rows: {len(rows)}; missing: {missing}; changed: {changed}")
if missing or changed:
    raise SystemExit(1)
