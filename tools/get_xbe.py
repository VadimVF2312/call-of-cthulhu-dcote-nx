#!/usr/bin/env python3
"""Copies default.xbe out of the player's own copy of the game: get_xbe.py <game folder or .iso> <output file>"""
import hashlib
import os
import struct
import sys

SHA1 = "e8b416ebd9925085128268d60e47549b0fe3838d"
SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
# where the game partition starts: a game-only image, then whole disc dumps
PARTITIONS = (0, 0x18300000, 0x0FD90000, 0x02080000)


def from_iso(path, name):
    with open(path, "rb") as f:
        def read(at, size):
            f.seek(at)
            data = f.read(size)
            if len(data) != size:
                raise ValueError("the image is cut short")
            return data

        size = os.path.getsize(path)
        for base in PARTITIONS:
            at = base + 32 * SECTOR
            if at + SECTOR > size or read(at, 20) != MAGIC:
                continue
            root, root_size = struct.unpack("<II", read(at + 20, 8))
            table = read(base + root * SECTOR, root_size)
            todo, seen = [0], set()
            while todo:
                o = todo.pop()
                if o in seen or o + 14 > len(table):
                    continue
                seen.add(o)
                left, right, start, length, _, n = struct.unpack_from("<HHIIBB", table, o)
                if left == 0xFFFF:
                    continue
                if table[o + 14:o + 14 + n].decode("latin-1").lower() == name:
                    return read(base + start * SECTOR, length)
                todo += [x * 4 for x in (left, right) if x]
            raise ValueError("no " + name + " on the disc")
    raise ValueError("not an Xbox disc image")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, out = sys.argv[1:]
    try:
        if os.path.isdir(source):
            names = [n for n in os.listdir(source) if n.lower() == "default.xbe"]
            if not names:
                raise ValueError("no default.xbe in this folder")
            with open(os.path.join(source, names[0]), "rb") as f:
                data = f.read()
        else:
            data = from_iso(source, "default.xbe")
    except (OSError, ValueError) as e:
        sys.exit(f"error: {source}: {e}")
    sha1 = hashlib.sha1(data).hexdigest()
    if sha1 != SHA1:
        sys.exit(f"error: this default.xbe is another release of the game (SHA-1 {sha1}, needed {SHA1})")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(data)
    print("default.xbe is the right release")


if __name__ == "__main__":
    main()
