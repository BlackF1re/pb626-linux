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
ffmpeg -hide_banner -loglevel error -y -framerate 20 -i frames/%04d.png \
  -c:v libwebp_anim -quality 85 -compression_level 6 -loop 0 \
  ../banner.webp
rm -rf raw-frames frames
rm -f header.png debian-x11-input.png debian-eink-levels.png
