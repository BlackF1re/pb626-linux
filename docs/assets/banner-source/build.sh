#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
# render.py writes its intermediate frames alongside itself.
# Keep originals separate from compose.py's output directory.
if [[ -e frames || -e raw-frames ]]; then
  echo "Remove or move existing frames/raw-frames before building." >&2; exit 1
fi
python render.py --frames 240
mv frames raw-frames
python compose.py raw-frames pb626-linux
python encode.py frames ../banner.webp 94 20
rm -rf raw-frames frames
rm -f header.png debian-x11-input.png debian-eink-levels.png
