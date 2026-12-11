#!/usr/bin/env bash
# Build the generic exact-size ext4 image and public Menu hook in CI.
# No device-specific data or password is included. Never open a block device.
set -Eeuo pipefail
root=$(realpath "$1")
out=$(realpath "$2")
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
test -d "$root"
test "$(sudo cat "$root/etc/pb626-image-id")" = pb626-native-debian13-armhf-v1
sudo awk -F: '$1=="root" && $2 ~ /^[!*]/ {n++} END {exit n!=1}' "$root/etc/shadow"
test ! -e "$root/lib/firmware/pb626/default.wbf"
# Same manifest recipe is executed in recovery against the installed
# module tree. File bytes and the set of paths must match, not just vermagic.
sudo bash -euo pipefail -c 'cd "$1/usr/lib/modules"; export LC_ALL=C; find . -type f -print0 | sort -z | xargs -0 sha256sum' _ "$root" >"$work/modules.manifest"
test -s "$work/modules.manifest"
sha256sum <"$work/modules.manifest" | cut -d' ' -f1 >"$out/pb626-modules.sha256"
echo 'Creating exact-size flashable ext4 image (generic, locked root)...'
image_bytes=$(python3 - "$repo/scripts/installer/pb626-layout.json" <<'PY'
import json, sys
with open(sys.argv[1], encoding="utf-8") as f:
    layout = json.load(f)
p1 = next(row for row in layout["partitions"] if row[0] == 1)
print(p1[2] * layout["sector_bytes"])
PY
)
truncate -s "$image_bytes" "$work/p1.ext4"
# Explicit 4 KiB block size and initialized metadata, as in the offline builder.
sudo mke2fs -q -F -t ext4 -b 4096 -E lazy_itable_init=0,lazy_journal_init=0 -d "$root" "$work/p1.ext4"
sudo e2fsck -fn "$work/p1.ext4"
test "$(stat -c %s "$work/p1.ext4")" = "$image_bytes"
python3 "$repo/scripts/build/build-rootfs-bmap.py" "$work/p1.ext4" "$out/pb626-rootfs.bmap.json" "$work/p1.ext4.gz"
mv "$work/p1.ext4.gz" "$out/pb626-rootfs.ext4.gz.partial"
gzip -t "$out/pb626-rootfs.ext4.gz.partial"
mv "$out/pb626-rootfs.ext4.gz.partial" "$out/pb626-rootfs.ext4.gz"
clang --target=armv7a-none-eabi -c "$repo/BT0-uncaged/early-menu.S" -o "$work/menu.o"
ld.lld --image-base=0x0 -Ttext=0x5000 -e _start "$work/menu.o" -o "$work/menu.elf"
llvm-objcopy -O binary -j .text "$work/menu.elf" "$out/pb626-bt0-menu.raw"
python3 "$repo/BT0-uncaged/test_hook.py" --hook-only "$out/pb626-bt0-menu.raw"
echo 'Ready-to-flash rootfs and exact verified BT0 patch assembled.'
