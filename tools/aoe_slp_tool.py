#!/usr/bin/env python3
"""Render classic Genie SLP 2.0N sprites from Age of Empires DRS archives to PNG.

Targets the classic SLP 2.0N format used by AoE1 (1997). This is a developer
inspection tool, not an Android runtime decoder. It does not support DE SLPs.
"""
import argparse
import struct
import sys
from pathlib import Path
from PIL import Image

HEADER = struct.Struct("<4sI24s")
FRAME = struct.Struct("<IIIIiiii")
EDGE = struct.Struct("<HH")


def parse_drs(path):
    data = Path(path).read_bytes()
    if len(data) < 64:
        raise ValueError("DRS archive is shorter than 64 bytes")
    _, _, _, table_count, _ = struct.unpack_from("<40s4s12sII", data, 0)
    if table_count > 4096:
        raise ValueError("Unreasonable DRS table count")
    pos, resources = 64, {}
    for _ in range(table_count):
        if pos + 12 > len(data):
            raise ValueError("DRS table header outside archive")
        ext, offset, count = struct.unpack_from("<4sII", data, pos)
        pos += 12
        if count > 10_000_000 or offset + count * 12 > len(data):
            raise ValueError("Invalid DRS table bounds")
        ext = ext.decode("ascii", "replace").strip()
        for i in range(count):
            rid, roff, size = struct.unpack_from("<III", data, offset + i * 12)
            if roff > len(data) or size > len(data) - roff:
                raise ValueError(f"DRS resource {rid} exceeds archive bounds")
            resources[(ext, rid)] = data[roff:roff + size]
    return resources


def parse_palette(raw):
    lines = raw.decode("ascii").replace("\r", "").splitlines()
    if len(lines) < 3 or lines[0].strip() != "JASC-PAL":
        raise ValueError("Palette is not a JASC-PAL file")
    count = int(lines[2].strip())
    colors = []
    for line in lines[3:3 + count]:
        rgb = [int(v) for v in line.split()]
        if len(rgb) != 3 or any(v < 0 or v > 255 for v in rgb):
            raise ValueError("Invalid palette color")
        colors.append(tuple(rgb))
    if len(colors) != count:
        raise ValueError("Palette has fewer colors than declared")
    return colors


def render_frame(slp, palette, frame_index=0, player=1):
    if len(slp) < 32:
        raise ValueError("SLP is shorter than its header")
    version, frame_count, _ = HEADER.unpack_from(slp)
    if version != b"2.0N":
        raise ValueError(f"Unsupported SLP version {version!r}; expected 2.0N")
    if not 1 <= frame_count <= 10000 or 32 + frame_count * 32 > len(slp):
        raise ValueError("Invalid SLP frame count")
    if not 0 <= frame_index < frame_count:
        raise ValueError(f"Frame index must be 0..{frame_count - 1}")
    cmd_table, edge_table, _, _, width, height, hot_x, hot_y = FRAME.unpack_from(
        slp, 32 + frame_index * 32)
    if not 0 < width <= 8192 or not 0 < height <= 8192:
        raise ValueError(f"Invalid frame dimensions {width}x{height}")
    if edge_table + height * 4 > len(slp) or cmd_table + height * 4 > len(slp):
        raise ValueError("Frame tables exceed SLP bounds")

    indices = bytearray(width * height)
    opaque = bytearray(width * height)
    for y in range(height):
        left, right = EDGE.unpack_from(slp, edge_table + y * 4)
        if left == 0x8000 or right == 0x8000:
            continue
        if left + right > width:
            raise ValueError(f"Invalid edge table at row {y}")
        x = left
        pos = struct.unpack_from("<I", slp, cmd_table + y * 4)[0]
        if pos >= len(slp):
            raise ValueError(f"Command offset outside SLP at row {y}")
        ended = False
        steps = 0
        while not ended:
            steps += 1
            if steps > width * 4 + 1024 or pos >= len(slp):
                raise ValueError(f"Malformed command stream at row {y}")
            cmd = slp[pos]
            pos += 1
            kind = cmd & 0x0F

            if kind == 0x0F:
                ended = True
            elif kind in (0x00, 0x04, 0x08, 0x0C):
                count = cmd >> 2
                if count == 0 or pos + count > len(slp):
                    raise ValueError("Invalid lesser draw")
                for color in slp[pos:pos + count]:
                    if x < width:
                        indices[y * width + x] = color
                        opaque[y * width + x] = 255
                    x += 1
                pos += count
            elif kind in (0x01, 0x05, 0x09, 0x0D):
                count = cmd >> 2
                if count == 0:
                    if pos >= len(slp): raise ValueError("Truncated lesser skip")
                    count = slp[pos]
                    pos += 1
                x += count
            elif kind == 0x02:
                if pos >= len(slp): raise ValueError("Truncated greater draw")
                count = ((cmd & 0xF0) << 4) + slp[pos]
                pos += 1
                if count == 0 or pos + count > len(slp): raise ValueError("Invalid greater draw")
                for color in slp[pos:pos + count]:
                    if x < width:
                        indices[y * width + x] = color
                        opaque[y * width + x] = 255
                    x += 1
                pos += count
            elif kind == 0x03:
                if pos >= len(slp): raise ValueError("Truncated greater skip")
                x += ((cmd & 0xF0) << 4) + slp[pos]
                pos += 1
            elif kind in (0x06, 0x07, 0x0A, 0x0B):
                count = cmd >> 4
                if count == 0:
                    if pos >= len(slp): raise ValueError("Truncated run length")
                    count = slp[pos]
                    pos += 1
                if kind == 0x06:
                    if pos + count > len(slp): raise ValueError("Truncated player color draw")
                    for color in slp[pos:pos + count]:
                        idx = color + player * 16
                        if x < width and idx < len(palette):
                            indices[y * width + x] = idx
                            opaque[y * width + x] = 255
                        x += 1
                    pos += count
                elif kind == 0x07:
                    if pos >= len(slp): raise ValueError("Truncated fill color")
                    color = slp[pos]
                    pos += 1
                    for _ in range(count):
                        if x < width:
                            indices[y * width + x] = color
                            opaque[y * width + x] = 255
                        x += 1
                elif kind == 0x0A:
                    if pos >= len(slp): raise ValueError("Truncated fill player color")
                    color = slp[pos] + player * 16
                    pos += 1
                    for _ in range(count):
                        if x < width and color < len(palette):
                            indices[y * width + x] = color
                            opaque[y * width + x] = 255
                        x += 1
                else:
                    x += count  # shadow-only pixels omitted in this PNG preview
            elif kind == 0x0E:
                if cmd in (0x0E, 0x1E, 0x2E, 0x3E):
                    pass
                elif cmd in (0x4E, 0x6E):
                    x += 1
                elif cmd in (0x5E, 0x7E, 0x9E):
                    if pos >= len(slp): raise ValueError("Truncated extended command")
                    count = slp[pos]
                    pos += 1
                    if cmd == 0x9E:
                        if pos + count * 4 > len(slp): raise ValueError("Truncated alpha pixels")
                        pos += count * 4
                    else:
                        x += count
                else:
                    raise ValueError(f"Unsupported extended command 0x{cmd:02x}")
            else:
                raise ValueError(f"Unsupported SLP command 0x{cmd:02x}")
            if x > width + 1:
                raise ValueError(f"Row {y} exceeds frame width")

    rgba = []
    for i, idx in enumerate(indices):
        if opaque[i] and idx < len(palette):
            r, g, b = palette[idx]
            rgba.append((r, g, b, 255))
        else:
            rgba.append((0, 0, 0, 0))
    image = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    image.putdata(rgba)
    return image, (hot_x, hot_y)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("graphics_drs")
    ap.add_argument("resource_id", type=int)
    ap.add_argument("--interface-drs", required=True, help="Interfac.drs containing palette 50500")
    ap.add_argument("--palette-id", type=int, default=50500)
    ap.add_argument("--frame", type=int, default=0)
    ap.add_argument("--player", type=int, default=1, choices=range(1, 9))
    ap.add_argument("--out", default="sprite.png")
    args = ap.parse_args()
    slp = parse_drs(args.graphics_drs).get(("pls", args.resource_id))
    if slp is None:
        raise ValueError(f"SLP resource {args.resource_id} not found")
    palette_data = parse_drs(args.interface_drs).get(("anib", args.palette_id))
    if palette_data is None:
        raise ValueError(f"Palette resource {args.palette_id} not found")
    image, hotspot = render_frame(slp, parse_palette(palette_data), args.frame, args.player)
    image.save(args.out)
    print(f"Rendered {args.resource_id}, frame {args.frame}: {image.width}x{image.height}, "
          f"hotspot={hotspot}, output={args.out}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(2)
