import argparse
import mmap
import re
import struct
from pathlib import Path


def u32(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


def chunks(data, start, end):
    while start + 8 <= end:
        kind, size = struct.unpack_from('<II', data, start)
        finish = start + 8 + size
        if finish > end:
            return
        yield kind, start + 8, finish
        start = finish


def fingerprint(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def candidate(name):
    return (name.startswith('ARC_') and re.search(r'WIN|GLAS|BLD|BUILD|TOWER|APART|HOTEL|HIGHRISE|SKYSCRAP|OFFICE|CONDO|CITYWEST|CITYEAST|HOUSE|SHOP|STORE|MALL|FACAD|LOD|PANOR|SKYLINE|STADIUM|HOSPITAL|CHURCH|SCHOOL|BANK|FRAT|LOFT|DORM|INDUST|WAREHOUSE', name)
            and not re.search(r'BROKEN|BOARD|FRAME|HIGHLIGHT|_NOR|_SPEC|_MASK|_REFL|_BUMP|_ROOF|WALLROCK', name))


def extract(data, preview=None, native_keys=None):
    found = {}
    cursor = 0
    magic = struct.pack('<I', 0xb3310000)
    while (position := data.find(magic, cursor)) >= 0:
        cursor = position + 4
        end = position + 8 + u32(data, position + 4)
        if end > len(data) or end - position > 4 * 1024 * 1024:
            continue
        info = {kind: (start, finish) for kind, start, finish in chunks(data, position + 8, end)}
        if not all(k in info for k in (0x33310001, 0x33310002, 0x33310004, 0x33310005)):
            continue
        hs, he = info[0x33310004]
        fs, fe = info[0x33310005]
        ks, ke = info[0x33310002]
        count = (ke - ks) // 8
        if not count or he - hs != 124 * count or fe - fs != 32 * count:
            continue
        p = data.find(struct.pack('<I', 0xb3320000), end, min(end + 256, len(data)))
        if p < 0:
            continue
        de = p + 8 + u32(data, p + 4)
        if de > len(data):
            continue
        payload = next(((a, b) for k, a, b in chunks(data, p + 8, de) if k == 0x33320002), None)
        if not payload:
            continue
        ds, de = payload
        ds = (ds + 127) & ~127
        for i in range(count):
            h = hs + 12 + 124 * i
            raw = data[h:h+24].split(b'\0')[0]
            name = raw.decode('ascii', errors='replace')
            if not candidate(name) or u32(data, h+24) != u32(data, ks+8*i):
                continue
            fmt = data[fs+32*i+20:fs+32*i+24]
            if fmt not in (b'DXT1', b'DXT3', b'DXT5'):
                continue
            w, ht = struct.unpack_from('<HH', data, h+56)
            if not (16 <= w <= 2048 and 16 <= ht <= 2048 and w & (w-1) == 0 and ht & (ht-1) == 0):
                continue
            offset, size = u32(data, h+36), u32(data, h+44)
            length = ((w+3)//4)*((ht+3)//4)*(8 if fmt == b'DXT1' else 16)
            if length > size or ds+offset+size > de:
                continue
            pixels = data[ds+offset:ds+offset+length]
            key = (w, ht, fmt.decode(), fingerprint(pixels))
            found[key] = name
            if native_keys is not None:
                native_keys[u32(data, h+24)] = key
            if preview is not None:
                preview[key] = pixels
    return found


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('stream', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    with args.stream.open('rb') as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
        records = extract(data)
    lines = ['#pragma once', '', 'struct WindowTextureKey { UINT width,height; D3DFORMAT format; uint32_t hash; const char* name; };', 'constexpr WindowTextureKey windowTextures[]{']
    for (w,h,fmt,key),name in sorted(records.items()):
        lines.append(f'    {{{w},{h},D3DFMT_{fmt},0x{key:08X}u,"{name}"}},')
    lines.append('};')
    args.output.write_text('\n'.join(lines)+'\n')
    print(f'{len(records)} texture fingerprints, {len(set(records.values()))} distinct names')
