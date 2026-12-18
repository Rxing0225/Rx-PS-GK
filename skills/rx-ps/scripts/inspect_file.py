"""Read Rx-PS file headers and the outer project checksum."""
import json
import os
from pathlib import Path
import stat
import struct
import sys
import zlib


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read(f, size):
    data = f.read(size)
    require(len(data) == size, "Truncated file")
    return data


def rxp(f, size, revision):
    header = read(f, 16)
    w, h, layers, current = struct.unpack(">4I", header)
    require(0 < w <= 16384 and 0 < h <= 16384 and w * h <= 36000000
            and 0 <= current < layers <= 40, f"Invalid {revision} dimensions/layers")
    remaining = size - 24
    require(remaining > 0, f"Missing {revision} payload")
    crc = zlib.crc32(header)
    while remaining:
        data = read(f, min(remaining, 1024 * 1024))
        crc = zlib.crc32(data, crc)
        remaining -= len(data)
    require(read(f, 4) == struct.pack(">I", crc), f"{revision} checksum mismatch")
    return dict(format=revision, width=w, height=h, layers=layers, crc32="OK")


def png(f, size):
    require(read(f, 8) == b"\x00\x00\x00\rIHDR", "Expected PNG IHDR")
    w, h, bits, color, _, _, _ = struct.unpack(">IIBBBBB", read(f, 13))
    names = {0: ("Gray", 1), 2: ("RGB", 3), 3: ("Indexed", 1),
             4: ("Gray+Alpha", 2), 6: ("RGBA", 4)}
    require(color in names and w and h, "Invalid PNG header")
    mode, channels = names[color]
    read(f, 4)
    icc = False
    for _ in range(4096):
        length, kind = struct.unpack(">I4s", read(f, 8))
        require(f.tell() + length + 4 <= size, "Invalid PNG chunk length")
        if kind == b"IDAT":
            return dict(format="PNG", width=w, height=h, bits=bits, mode=mode,
                        channels=channels, icc_tag=icc)
        if kind == b"iCCP" and length:
            icc = True
        f.seek(length + 4, 1)
    raise ValueError("No PNG image data within scan limit")


def tiff(f, size, order):
    def unpack(fmt, buf):
        return struct.unpack(order + fmt, buf)

    offset, = unpack("I", read(f, 4))
    require(8 <= offset <= size - 2, "Invalid TIFF directory")
    f.seek(offset)
    count, = unpack("H", read(f, 2))
    require(count <= 4096, "Too many TIFF fields")
    tags = {}
    for _ in range(count):
        tag, typ, n, buf = unpack("HHI4s", read(f, 12))
        if tag in (256, 257, 258, 262, 277, 332, 338, 339, 34675):
            tags[tag] = typ, n, buf

    def values(tag, default=None):
        if tag not in tags:
            require(default is not None, "Missing TIFF tag " + str(tag))
            return (default,)
        typ, n, buf = tags[tag]
        require(typ in (3, 4) and 1 <= n <= 32, "Unsupported TIFF field")
        fmt = "H" if typ == 3 else "I"
        length = n * (2 if typ == 3 else 4)
        if length > 4:
            f.seek(unpack("I", buf)[0])
            buf = read(f, length)
        return unpack(str(n) + fmt, buf[:length])

    def uniform(tag, default):
        samples = values(tag, default)
        return samples[0] if len(set(samples)) == 1 else samples

    photo = values(262)[0]
    mode = {0: "Gray", 1: "Gray", 2: "RGB", 3: "Indexed", 5: "Separated"}.get(photo, "Other")
    if photo == 5 and values(332, 1)[0] == 1:
        mode = "CMYK"
    sample = uniform(339, 1)
    kind = {1: "unsigned", 2: "signed", 3: "float"}.get(sample, "other")
    return dict(format="TIFF", width=values(256)[0], height=values(257)[0],
                bits=uniform(258, 1), sample=kind, channels=values(277, 1)[0],
                mode=mode, extra_samples=values(338) if 338 in tags else [],
                icc_tag=34675 in tags and tags[34675][1] > 0)


def inspect(path):
    require(not str(path).startswith(("\\\\", "//")), "Use a local file")
    require(stat.S_ISREG(path.stat().st_mode), "Expected a regular file")
    with path.open("rb") as f:
        size = os.fstat(f.fileno()).st_size
        magic = read(f, 4)
        if magic in (b"RXP2", b"RXP3", b"RXP4", b"RXP5", b"RXP6", b"RXP7", b"RXP8", b"RXP9", b"RXPA"):
            return rxp(f, size, "RXP10" if magic == b"RXPA" else magic.decode("ascii"))
        if magic == b"8BPS":
            version, channels, h, w, bits, mode = struct.unpack(">H6xHIIHH", read(f, 22))
            require(version == 1 and w and h, "Unsupported PSD header")
            return dict(format="PSD", width=w, height=h, bits=bits, channels=channels,
                        mode={1: "Gray", 3: "RGB", 4: "CMYK", 9: "Lab"}.get(mode, "Other"))
        if magic == b"\x89PNG" and read(f, 4) == b"\r\n\x1a\n":
            return png(f, size)
        if magic in (b"II*\x00", b"MM\x00*") and path.suffix.lower() in (".tif", ".tiff"):
            return tiff(f, size, "<" if magic[:2] == b"II" else ">")
    raise ValueError("Expected an RXP project, PSD, PNG or classic .tif/.tiff")


def main(args):
    if not args:
        print('Usage: python inspect_file.py "file1" ["file2" ...]', file=sys.stderr)
        return 2
    failed = False
    for path in map(Path, args):
        try:
            result = inspect(path)
        except (OSError, ValueError, struct.error) as exc:
            result = {"error": str(exc)}
            failed = True
        print(json.dumps({"file": path.name, **result}, ensure_ascii=True))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
