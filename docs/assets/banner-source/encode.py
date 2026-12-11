"""Encode the static header losslessly and update only the rotating device.
WebP frame rectangles are even-aligned; each replaces the previous pixels.
"""
import io
import struct
import sys
from pathlib import Path

from PIL import Image


def chunk(tag, data):
    return tag + struct.pack('<I', len(data)) + data + (b'\0' if len(data) % 2 else b'')


def u24(n):
    return n.to_bytes(3, 'little')


def image_chunks(im, **options):
    buf = io.BytesIO()
    im.save(buf, format='WEBP', **options)
    data = buf.getvalue()[12:]
    assert data[:4] in (b'VP8 ', b'VP8L')
    return data


def encode(frames, output, quality=94, fps=20):
    first = Image.open(frames[0]).convert('RGB')
    w, h = first.size
    parts = [chunk(b'VP8X', b'\x02\0\0\0' + u24(w-1) + u24(h-1)),
             chunk(b'ANIM', b'\xff\xff\xff\xff\0\0')]
    for i, path in enumerate(frames):
        im = Image.open(path).convert('RGB')
        if i == 0:
            x0, y0, x1, y1 = 0, 0, w, h
            payload = image_chunks(im, lossless=True, quality=90, method=4)
        else:
            # The device region is fixed by compose.py; the text never changes.
            x0, y0, x1, y1 = (786, 28, 1218, 532)
            payload = image_chunks(im.crop((x0, y0, x1, y1)),
                                   quality=quality, method=4)
        duration = round((i+1)*1000/fps) - round(i*1000/fps)
        header = (u24(x0//2) + u24(y0//2) + u24(x1-x0-1) +
                  u24(y1-y0-1) + u24(duration) + b'\x02')
        parts.append(chunk(b'ANMF', header + payload))
    data = b'WEBP' + b''.join(parts)
    output.write_bytes(b'RIFF' + struct.pack('<I', len(data)) + data)


if __name__ == '__main__':
    frames = sorted(Path(sys.argv[1]).glob('*.png'))
    encode(frames, Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv)>3 else 94,
           int(sys.argv[4]) if len(sys.argv)>4 else 20)
