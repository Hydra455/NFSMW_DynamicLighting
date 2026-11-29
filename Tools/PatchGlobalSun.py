import argparse
import struct
from pathlib import Path


def decode_jdlz(data):
    if len(data) < 16 or data[:8] != b'JDLZ\x02\x10\0\0':
        raise ValueError('Expected a MW JDLZ archive')
    size, packed = struct.unpack_from('<II', data, 8)
    if packed != len(data) or size > 128 * 1024 * 1024:
        raise ValueError('Unexpected archive size')
    out = bytearray()
    pos, f1, f2 = 16, 1, 1
    while len(out) < size:
        if f1 == 1:
            f1 = data[pos] | 256
            pos += 1
        if f2 == 1:
            f2 = data[pos] | 256
            pos += 1
        if f1 & 1:
            a, b = data[pos:pos + 2]
            pos += 2
            if f2 & 1:
                length, distance = (b | ((a & 0xf0) << 4)) + 3, (a & 15) + 1
            else:
                length, distance = (a & 31) + 3, (b | ((a & 0xe0) << 3)) + 17
            if distance > len(out) or len(out) + length > size:
                raise ValueError('Invalid JDLZ backreference')
            for _ in range(length):
                out.append(out[-distance])
            f2 >>= 1
        else:
            out.append(data[pos])
            pos += 1
        f1 >>= 1
    return out


def encode_jdlz(data):
    out = bytearray(b'JDLZ\x02\x10\0\0' + bytes(8))
    recent = {}
    pos, n1, n2, flag1, flag2 = 0, 8, 8, 0, 0
    while pos < len(data):
        if n1 == 8:
            flag1, n1 = len(out), 0
            out.append(0)
        if n2 == 8:
            flag2, n2 = len(out), 0
            out.append(0)
        length, distance = 0, 0
        key = bytes(data[pos:pos + 3])
        previous = recent.get(key, -2065)
        delta = pos - previous
        if len(key) == 3 and 1 <= delta <= 2064:
            limit = min(len(data) - pos, 4098 if delta <= 16 else 34)
            length = 3
            while length < limit and data[pos + length] == data[pos + length - delta]:
                length += 1
            distance = delta
        if length >= 3:
            out[flag1] |= 1 << n1
            run = length - 3
            if distance <= 16:
                out[flag2] |= 1 << n2
                out.extend((((run >> 8) << 4) | (distance - 1), run & 255))
            else:
                dist = distance - 17
                out.extend(((dist >> 8) << 5 | run, dist & 255))
            n2 += 1
        else:
            length = 1
            out.append(data[pos])
        n1 += 1
        for i in range(pos, min(pos + length, len(data) - 2)):
            recent[bytes(data[i:i + 3])] = i
        pos += length
    struct.pack_into('<II', out, 8, len(data), len(out))
    return out


def patch_sun(data):
    tag = struct.pack('<I', 0x34202)
    expected = {b'PARKLAND': 0xb05e7f4c, b'SUNSET': 0x7ad04221,
                b'PROTOTYPE': 0x9ade2875, b'E3DEMO': 0x57bb11dc, b'MIDDAY': 0x6bf26c37}
    candidates = []
    pos = -1
    while (pos := data.find(tag, pos + 1)) >= 0:
        if pos + 8 > len(data):
            continue
        size = struct.unpack_from('<I', data, pos + 4)[0]
        start, end = (pos + 23) & ~15, pos + 8 + size
        if end > len(data) or end - start != len(expected) * 0x110:
            continue
        records = {}
        for off in range(start, end, 0x110):
            version, key = struct.unpack_from('<II', data, off)
            name = bytes(data[off + 8:off + 32]).split(b'\0', 1)[0]
            if version != 2 or expected.get(name) != key or name in records:
                break
            records[name] = off
        if set(records) == set(expected):
            candidates.append((pos, records))
    if len(candidates) != 1:
        raise ValueError('Expected one verified MW SunInfo chunk; no file written')
    offset, records = candidates[0]
    result = bytearray(data)
    for name in (b'SUNSET', b'E3DEMO', b'MIDDAY'):
        off = records[name]
        result[off + 0x38:off + 0xc8] = bytes(4 * 0x24)
    return result, offset


def main():
    parser = argparse.ArgumentParser(description='Create a copy of MW GLOBALB with its four sun sprite layers disabled.')
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.exists() or args.source.resolve() == args.output.resolve():
        parser.error('Output must be a new file; original archive is never overwritten')
    original = args.source.read_bytes()
    decoded = decode_jdlz(original)
    changed, offset = patch_sun(decoded)
    packed = encode_jdlz(changed)
    if decode_jdlz(packed) != changed:
        raise ValueError('Archive round-trip failed; no file written')
    with args.output.open('xb') as target:
        target.write(packed)
    print(f'Patched SunInfo at 0x{offset:X}; wrote {args.output} ({len(packed)} bytes). Original untouched.')


if __name__ == '__main__':
    main()
