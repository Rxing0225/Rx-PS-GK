from pathlib import Path
from struct import pack
import sys
import zlib


def u16(v):
    return pack('>H', v & 65535)


def u32(v):
    return pack('>I', v)


def block(data):
    return u32(len(data)) + data


def header(width, height, depth, channels=3, mode=3):
    return pack('>4sH6xHIIHHII', b'8BPS', 1, channels, height, width, depth, mode, 0, 0)


def predict(row, depth):
    if depth == 16:
        values = [int.from_bytes(row[i:i+2], 'big') for i in range(0, len(row), 2)]
        return b''.join(u16(value - previous) for value, previous in zip(values, [0] + values))
    if depth == 32:
        row = b''.join(row[i::4] for i in range(4))
    return bytes((value - previous) % 256 for value, previous in zip(row, [0, *row]))


def compressed(rows, depth, compression):
    data = b''.join(predict(row, depth) if compression == 3 else row for row in rows)
    return u16(compression) + (zlib.compress(data) if compression else data)


def clipping_case(output, mismatch, grouped=False):
    def layer(name, clip, color, alpha):
        data = [compressed([bytes(channel)], 8, 3) for channel in [*color, alpha]]
        record = pack('>IIIIH', 0, 0, 1, 2, 4)
        record += b''.join(u16(c) + u32(len(chunk)) for c, chunk in zip((0, 1, 2, -1), data))
        extra = u32(0) + u32(0) + b'\x03' + name
        return record + b'8BIMnorm' + bytes((255, clip, 0, 0)) + block(extra), b''.join(data)

    clip, clip_data = layer(b'top', 1, [[20]*2, [180]*2, [220]*2], [255, 255])
    base, base_data = layer(b'low', 0, [[200]*2, [60]*2, [40]*2], [255, 0])
    if grouped:
        def marker(kind, name):
            info = u32(kind) + (b'8BIMpass' if kind == 1 else b'')
            extra = u32(0) + u32(0) + b'\x03' + name + b'8BIMlsct' + block(info)
            return bytes(18) + b'8BIMnorm' + bytes((255, 0, 0, 0)) + block(extra)
        layers = u16(-4) + marker(3, b'end') + base + clip + marker(1, b'art') + base_data + clip_data
    else:
        layers = u16(-2) + clip + base + clip_data + base_data
    layers += b'\0' * (len(layers) % 2)
    preview = [bytes(c) for c in ((120 if mismatch else 20, 255), (180, 255), (220, 255), (255, 0))]
    kind = 'group' if grouped else 'clipping'
    (output / f'{kind}-preview-{int(mismatch)}.psd').write_bytes(
        header(2, 1, 8, 4) + block(block(layers) + u32(0)) + compressed(preview, 8, 2))


def generate(output):
    for depth in (8, 16, 32):
        for mode in (3, 4):
            channels = 3 if mode == 3 else 4
            rows = []
            for c in range(channels):
                for y in range(3):
                    values = [(c * 59 + x * 87 + y * 19) % 256 for x in range(5)]
                    rows.append(bytes(values) if depth == 8 else
                                b''.join(u16(v * 251) for v in values) if depth == 16 else
                                b''.join(pack('>f', (v - 10) / 256) for v in values))
            for comp in (0, 2, 3):
                data = header(5, 3, depth, channels, mode) + u32(0) + compressed(rows, depth, comp)
                (output / f'composite-{depth}-{mode}-{comp}.psd').write_bytes(data)

    rows = [bytes((c * 29 + x * 79 + y * 11) % 256 for x in range(7))
            for c in range(3) for y in range(5)]
    for comp, clip, group, broken in ((2, 0, 0, 0), (3, 0, 0, 0), (3, 1, 0, 0),
                                      (3, 0, 1, 0), (2, 0, 0, 1)):
        data = [compressed(rows[c*5:c*5+5], 8, comp) for c in range(3)]
        if broken:
            data[0] = data[0][:-2]
        record = pack('>IIIIH', 0, 0, 5, 7, 3)
        record += b''.join(u16(c) + u32(len(chunk)) for c, chunk in enumerate(data))
        extra = u32(0) + u32(0) + b'\x03zip'
        if group:
            extra += b'8BIMlsct' + block(u32(1))
        record += b'8BIMnorm' + bytes((255, clip, 0, 0)) + block(extra)
        layer = u16(1) + record + b''.join(data)
        if len(layer) % 2:
            layer += b'\0'
        layered = block(block(layer) + u32(0))
        (output / f'layer-{comp}-{clip}-{group}-{broken}.psd').write_bytes(
            header(7, 5, 8) + layered + compressed(rows, 8, 2))
    bad = (output / 'composite-8-3-2.psd').read_bytes()
    (output / 'invalid.psd').write_bytes(bad[:-2])
    payload = zlib.compress(bytes(46))
    (output / 'overlong.psd').write_bytes(header(5, 3, 8) + u32(0) + u16(2) + payload)
    for mismatch in (False, True):
        clipping_case(output, mismatch)
        clipping_case(output, mismatch, grouped=True)


if __name__ == '__main__':
    generate(Path(sys.argv[1]))
