import argparse
import collections
import csv
import math
import mmap
import re
import struct
from pathlib import Path

from ExtractStreetLights import stadium_rim_anchors


TEXTURES = {
    0x3170524E: ('sign', [(u, .24) for u in (.125, .375, .625, .875)], 1.2, 96),
    0xC4724D23: ('facade', [(.5, .35)], .85, 128),
    0xA38D458C: ('hazard', [(.5, .55)], .65, 64),
    0x47DCA16E: ('hazard', [(.5, .5)], 1.5, 96),
    0x8294983F: ('tunnel_long', [(.25, .5), (.75, .5)], 1.4, 128),
    0x829524A0: ('tunnel_round', [(.15, .5)], 1.0, 128),
    0x452ECD84: ('neon', [(.25, .17), (.75, .17), (.25, .50), (.75, .50), (.25, .83), (.75, .83)], 5.0, 64),
    0x452F59E5: ('neon', [(.5, .17), (.5, .50), (.5, .83)], 5.0, 64),
    0x005FA675: ('neon', [(.15, .5), (.85, .5)], 5.0, 64),
    0xC567BAC7: ('ceiling_bulb', [(x/256,y/256) for x in (20,57,95,132,170,207,245) for y in (38,125,215)], 1.5, 128),
    0x725F13D9: ('ceiling_bulb', [(x/256,y/256) for x in (32,97,159,225) for y in (32,97,159,225)], 1.5, 128),
    0x1FCE36C8: ('ceiling_bulb', [(x/256,y/256) for x in (64,192) for y in (64,192)], 1.5, 128),
    0xFEABCF59: ('ceiling_bulb', [(.5,.52)], .9, 128),
    0x4A7C79D2: ('ceiling_bulb', [(x/256,.5) for x in (29,79,129,178,227)], 1.2, 128),
    0xA3BCC416: ('facade', [(.5,.55)], .9, 128),
    0x4627AED2: ('facade', [(.79,.25)], .9, 128),
    0x2FA656E3: ('ceiling_bulb', [(.5,.5)], 1.0, 128),
}


def u32(data, at):
    return struct.unpack_from('<I', data, at)[0]


def placements(data):
    for match in re.finditer(struct.pack('<I', 0x80034100), data):
        at = match.start()
        if at + 8 > len(data):
            continue
        end = at + 8 + u32(data, at + 4)
        if end > len(data):
            continue
        p = at + 8
        chunks = {}
        while p + 8 <= end:
            kind, length = struct.unpack_from('<II', data, p)
            p += 8
            if p + length > end:
                break
            chunks[kind] = (p, length)
            p += length
        if p != end or not all(k in chunks for k in (0x34101, 0x34102, 0x34103)):
            continue
        hdr, hs = chunks[0x34101]
        infos, size = chunks[0x34102]
        instances, length = chunks[0x34103]
        pad = (-instances) % 16
        if hs < 16 or size % 72 or length < pad or (length - pad) % 64:
            continue
        section = u32(data, hdr + 12)
        overrides = {}
        if 0x34106 in chunks:
            p, size2 = chunks[0x34106]
            if size2 % 4 == 0:
                overrides = {i: o for o, i in struct.iter_unpack('<HH', data[p:p + size2])}
        for ordinal, p in enumerate(range(instances + pad, instances + length, 64)):
            i = struct.unpack_from('<h', data, p + 62)[0]
            if not 0 <= i < size // 72:
                continue
            q = infos + i * 72
            name = data[q:q+24].split(b'\0')[0].decode('ascii', 'replace')
            key = u32(data, q + 24)
            if not section or not name.startswith(('XB_', 'XO_', 'XS_', 'TRN_')):
                continue
            lo = struct.unpack_from('<3f', data, p)
            hi = struct.unpack_from('<3f', data, p + 12)
            origin = struct.unpack_from('<3f', data, p + 32)
            if not all(math.isfinite(v) for v in (*lo, *hi, *origin)) or any(x > y for x, y in zip(lo, hi)):
                continue
            matrix = tuple(v / 8192 for v in struct.unpack_from('<9h', data, p + 44))
            yield key, name, section, ordinal, lo, hi, origin, matrix, u32(data, p + 24), overrides.get(ordinal, -1)


def anchors(data, wanted, billboard_only=False):
    out = {}
    marker = struct.pack('<I', 0x134011)
    for match in re.finditer(marker, data):
        h = match.start()
        if h + 8 > len(data):
            continue
        t = h + 8 + u32(data, h + 4)
        if not 80 < t-h < 512 or t + 8 > len(data) or u32(data, t) != 0x134012:
            continue
        size = u32(data, t + 4)
        if size % 8 or size > 2048 or t + 8 + size > len(data):
            continue
        keys = {k for k, _ in struct.iter_unpack('<II', data[t+8:t+8+size])} & TEXTURES.keys()
        if billboard_only:keys &= {0x3170524E}
        if not keys:
            continue
        for name in re.findall(rb'(?:XB_|TRN_|XO_|XS_)[A-Z0-9_ ]{3,80}\x00', data[h:t]):
            solid = 0xffffffff
            for ch in name[:-1]:
                solid = (solid * 33 + ch) & 0xffffffff
            if solid not in wanted or solid in out or struct.pack('<I', solid) not in data[h:h+48]:
                continue
            end = data.find(marker, t + 8)
            if not 0 < end-h < 20_000_000:
                continue
            found = []
            for tex in sorted(keys):
                kind, centers, spacing, limit = TEXTURES[tex]
                if kind == 'ceiling_bulb' and name.startswith((b'XS_LIVEMUSICALTHEATER', b'XS_MUSICALTHEATRE', b'XS_LATESHOW')):
                    kind = 'marquee'
                if tex == 0xC4724D23 and not name.startswith(b'XO_'):
                    continue
                if solid in (0x19796724, 0x1979F385) or b'GASSTATION' in name or b'GASSTATION' in name.replace(b'_', b''):
                    continue
                if kind == 'sign':
                    if billboard_only:
                        if not name.startswith(b'XS_') or name.startswith(b'XS_FWY_SUPPORTLIGHTS'):continue
                        kind='billboard_spot'
                    elif not name.startswith(b'XS_FWY_SUPPORTLIGHTS'):continue
                if kind == 'neon' and not name.startswith(b'TRN_NEON'):
                    continue
                points = stadium_rim_anchors(data[h:end+4], solid, tex, centers, stream_indices=True)
                chosen = []
                for point in points:
                    if all(math.isfinite(v) for v in point) and not any(math.dist(point, q) < spacing for q in chosen):
                        chosen.append(point)
                if 0 < len(chosen) <= limit:
                    found.extend((kind, point) for point in chosen)
            if found:
                out[solid] = found
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('stream', type=Path)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--billboard-only', action='store_true')
    args = parser.parse_args()
    with args.baseline.open(newline='', encoding='utf-8') as f:
        reader = csv.DictReader(f)
        fields = reader.fieldnames
        original = list(reader)
    if args.billboard_only:
        for r in original:
            if r['Model'].lower().startswith('xo_spotlighta_1b_rr') and r['SolidKey'].upper()=='97439DB8':
                r['Kind']='billboard_spot'
    covered = {(int(r['Section']), int(r['Instance'])) for r in original}
    grid = collections.defaultdict(list)
    def cell(p):
        return tuple(math.floor(v) for v in p)
    def register(p):
        grid[cell(p)].append(p)
    def near(p):
        x, y, z = cell(p)
        return any(math.dist(p, q) < .7 for i in range(x-1, x+2) for j in range(y-1, y+2) for k in range(z-1, z+2) for q in grid.get((i,j,k), ()))
    for r in original:
        register(tuple(float(r[k]) for k in ('X', 'Y', 'Z')))
    with args.stream.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        instances = [p for p in placements(data) if (p[2], p[3]) not in covered]
        bulbs = anchors(data, {p[0] for p in instances}, args.billboard_only)
    added = []
    for key, name, section, ordinal, lo, hi, origin, matrix, flags, override in instances:
        for kind, local in bulbs.get(key, ()):
            p = tuple(origin[k] + sum(local[j] * matrix[j*3+k] for j in range(3)) for k in range(3))
            if not all(lo[k]-.35 <= p[k] <= hi[k]+.35 for k in range(3)) or near(p):
                continue
            register(p)
            row = [name, section, *[f'{v:.4f}' for v in (*p, *origin, *lo, *hi)], ordinal, f'{key:08X}', f'{flags:08X}', override, 'texture_anchor', kind]
            added.append(dict(zip(fields, row)))
    if not added:
        raise SystemExit('No additional verified texture anchors')
    with args.output.open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=fields, lineterminator='\n')
        writer.writeheader()
        writer.writerows(original)
        writer.writerows(added)
    print('Original:', len(original), 'Added:', len(added), 'Total:', len(original) + len(added))
    print('Added profiles:', dict(collections.Counter(r['Kind'] for r in added)))
    print('Added owners:', len({(r['Section'], r['Instance']) for r in added}), 'sections:', len({r['Section'] for r in added}))
    for (name, kind), n in collections.Counter((r['Model'],r['Kind']) for r in added).most_common():
        print(name, kind, n)


if __name__ == '__main__':
    main()
