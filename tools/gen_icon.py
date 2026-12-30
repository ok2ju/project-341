#!/usr/bin/env python3
"""Writes the icon of the game: icon.ico for the Windows executable, icon.icns for the macOS app.

    python3 tools/gen_icon.py [output folder]

The default folder is assets/icons. The picture is a rounded square in the two team colours of
PLAN 10 with a white crosshair (decision 656). Two runs on one machine give the same bytes. To
change the icon, change the numbers here and run the script again. Do not edit the files by hand.
"""

import math
import struct
import sys
import zlib
from pathlib import Path

# Colours are red, green, blue from 0 to 1.
TEAM_A = (0.25, 0.55, 1.0)
TEAM_B = (1.0, 0.45, 0.15)
WHITE = (1.0, 1.0, 1.0)

# The shapes. The picture goes from -1 to 1 on both axes, and y points down.
BODY_HALF_SIZE = 0.86  # the rounded square leaves a margin, as macOS icons do
BODY_RADIUS = 0.36
RING_RADIUS = 0.40
LINE_HALF_WIDTH = 0.045  # of the ring and of the four ticks
TICK_START = 0.24  # a tick runs from here to TICK_END along its axis
TICK_END = 0.66
DOT_RADIUS = 0.07

ICO_BMP_SIZES = (16, 32, 48)  # Windows reads the small pictures as bitmaps
ICO_PNG_SIZE = 256
# The picture types of an .icns file that hold PNG data, with their sizes in pixels.
ICNS_TYPES = (
    (b"ic11", 32),
    (b"ic12", 64),
    (b"ic07", 128),
    (b"ic13", 256),
    (b"ic08", 256),
    (b"ic14", 512),
    (b"ic09", 512),
    (b"ic10", 1024),
)


def box_distance(x, y, half_width, half_height, radius=0.0):
    """The distance from a point to a box around (0, 0) with round corners. Negative inside."""
    dx = abs(x) - half_width + radius
    dy = abs(y) - half_height + radius
    outside = math.sqrt(max(dx, 0.0) ** 2 + max(dy, 0.0) ** 2)
    return outside + min(max(dx, dy), 0.0) - radius


def crosshair_distance(x, y):
    """The distance to the crosshair: a ring, four ticks and a dot."""
    centre = math.sqrt(x * x + y * y)
    ring = abs(centre - RING_RADIUS) - LINE_HALF_WIDTH
    tick_centre = (TICK_START + TICK_END) / 2.0
    tick_half_length = (TICK_END - TICK_START) / 2.0
    ticks = min(
        box_distance(abs(x) - tick_centre, y, tick_half_length, LINE_HALF_WIDTH),
        box_distance(x, abs(y) - tick_centre, LINE_HALF_WIDTH, tick_half_length),
    )
    return min(ring, ticks, centre - DOT_RADIUS)


def coverage(distance, pixel):
    """How much of a pixel a shape covers, 0 to 1, from the distance of the pixel centre."""
    return min(max(0.5 - distance / pixel, 0.0), 1.0)


def mix(first, second, amount):
    return tuple(a + (b - a) * amount for a, b in zip(first, second))


def render(size):
    """The picture as rows of (red, green, blue, alpha) bytes."""
    pixel = 2.0 / size
    rows = []
    for row in range(size):
        y = (row + 0.5) * pixel - 1.0
        line = []
        for column in range(size):
            x = (column + 0.5) * pixel - 1.0
            # The diagonal from the lower left to the upper right splits the two colours.
            colour = mix(TEAM_B, TEAM_A, coverage((x + y) / math.sqrt(2.0), pixel))
            colour = mix(colour, WHITE, coverage(crosshair_distance(x, y), pixel))
            alpha = coverage(box_distance(x, y, BODY_HALF_SIZE, BODY_HALF_SIZE, BODY_RADIUS), pixel)
            line.append(tuple(int(value * 255.0 + 0.5) for value in (*colour, alpha)))
        rows.append(line)
    return rows


def png(rows):
    """The picture as a PNG file with 8 bits for each of red, green, blue and alpha."""

    def chunk(kind, data):
        checksum = struct.pack(">I", zlib.crc32(kind + data))
        return struct.pack(">I", len(data)) + kind + data + checksum

    size = len(rows)
    # Each row starts with its filter type, 0 for none.
    raw = b"".join(b"\x00" + bytes(value for colour in row for value in colour) for row in rows)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )


def ico_bitmap(rows):
    """The picture as the bitmap of an .ico file: a header, the pixels and a 1-bit mask."""
    size = len(rows)
    # The height counts the pixels and the mask. The rows go from the bottom to the top.
    header = struct.pack("<IiiHHIIiiII", 40, size, 2 * size, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = b"".join(
        bytes((blue, green, red, alpha))
        for row in reversed(rows)
        for red, green, blue, alpha in row
    )
    # A set bit is a transparent pixel. A mask row is a multiple of 32 bits long.
    mask_row_bytes = (size + 31) // 32 * 4
    mask = b""
    for row in reversed(rows):
        last_bit = mask_row_bytes * 8 - 1
        bits = sum(1 << (last_bit - index) for index, colour in enumerate(row) if colour[3] == 0)
        mask += bits.to_bytes(mask_row_bytes, "big")
    return header + pixels + mask


def ico(pictures):
    """An .ico file. `pictures` is a list of (size, data), where data is a bitmap or a PNG file."""
    offset = 6 + 16 * len(pictures)
    entries = b""
    for size, data in pictures:
        # A size of 256 is written as 0.
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    header = struct.pack("<HHH", 0, 1, len(pictures))
    return header + entries + b"".join(data for _, data in pictures)


def icns(pngs):
    """An .icns file. `pngs` maps a size in pixels to its PNG file."""
    body = b"".join(
        kind + struct.pack(">I", 8 + len(pngs[size])) + pngs[size] for kind, size in ICNS_TYPES
    )
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


def main():
    if len(sys.argv) > 2:
        sys.exit(__doc__)
    default = Path(__file__).resolve().parent.parent / "assets" / "icons"
    folder = Path(sys.argv[1]) if len(sys.argv) == 2 else default
    folder.mkdir(parents=True, exist_ok=True)

    sizes = sorted({*ICO_BMP_SIZES, ICO_PNG_SIZE, *(size for _, size in ICNS_TYPES)})
    pictures = {size: render(size) for size in sizes}
    pngs = {size: png(rows) for size, rows in pictures.items()}

    ico_pictures = [(size, ico_bitmap(pictures[size])) for size in ICO_BMP_SIZES]
    ico_pictures.append((ICO_PNG_SIZE, pngs[ICO_PNG_SIZE]))
    (folder / "icon.ico").write_bytes(ico(ico_pictures))
    (folder / "icon.icns").write_bytes(icns(pngs))


if __name__ == "__main__":
    main()
