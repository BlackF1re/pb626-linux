#!/usr/bin/env python3
"""Package the RAM charging environment and the installer waveform slot."""

import argparse
import gzip
import io
import stat
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def glyphs(font_path):
    font = ImageFont.truetype(str(font_path), 104)
    result = bytearray()
    for char in "0123456789%-FUL":
        width = round(font.getlength(char))
        if not 0 < width <= 128:
            raise ValueError(f"Unexpected advance for {char}")
        # Rasterize at panel resolution with hinted outlines and a binary mask.
        image = Image.new("L", (128, 128))
        ImageDraw.Draw(image).text((0, 107), char, 255, font=font, anchor="ls")
        result.append(width)
        result.extend(image.point([0] * 128 + [255] * 128, "1").tobytes())
    return result


def archive(entries):
    out = bytearray()
    for inode, (name, mode, data, major, minor) in enumerate(
        [*entries, ("TRAILER!!!", 0, b"", 0, 0)], 1
    ):
        name = name.encode() + b"\0"
        fields = (inode, mode, 0, 0, 1, 0, len(data), 0, 0, major, minor, len(name), 0)
        out.extend(b"070701" + b"".join(f"{value:08x}".encode() for value in fields))
        out.extend(name)
        out.extend(bytes(-len(out) % 4))
        out.extend(data)
        out.extend(bytes(-len(out) % 4))
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("init", "renderer", "font", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    entries = [
        (name, stat.S_IFDIR | 0o755, b"", 0, 0)
        for name in ("dev", "sys", "proc", "run", "newroot")
    ]
    entries.extend([
        ("dev/console", stat.S_IFCHR | 0o600, b"", 5, 1),
        ("init", stat.S_IFREG | 0o755, args.init.read_bytes(), 0, 0),
        ("epd", stat.S_IFREG | 0o755, args.renderer.read_bytes(), 0, 0),
        ("glyphs", stat.S_IFREG | 0o444, glyphs(args.font), 0, 0),
    ])
    # This separate uncompressed member is personalized by the installer.
    marker = b"PB626_FACTORY_WBF_SLOT_V1\0"
    slot = marker.ljust(103662, b"\0")
    waveform = archive([("default.wbf", stat.S_IFREG | 0o444, slot, 0, 0)])
    buffer = io.BytesIO()
    with gzip.GzipFile(fileobj=buffer, mode="wb", mtime=0) as compressed:
        compressed.write(archive(entries))
    packed = buffer.getvalue()
    args.output.write_bytes(packed + bytes(-len(packed) % 4) + waveform)


if __name__ == "__main__":
    main()
