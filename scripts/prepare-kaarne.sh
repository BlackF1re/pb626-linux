#!/bin/sh
# Prepare an already extracted, pristine pinned Kaarne tree.
# The caller owns source acquisition and permissions. Both the host checks
# and the ARM rootfs use this exact sequence; do not edit prepared trees.
set -eu
[ "$#" -eq 1 ] || { echo "Usage: $0 KAARNE_SOURCE_DIR" >&2; exit 2; }
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
dest=$(CDPATH= cd -- "$1" && pwd)
test -f "$dest/Makefile"
test -f "$dest/src/keyboard.c"
test ! -e "$dest/src/hid-keyboard.c"

git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-status.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-battery-capacity.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-app-lists-toggle.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-rotation.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-lock-lifecycle.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-hid.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-docks-test.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-personalization-live.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-signal.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-macbook.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-scan.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-network.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-dialog-view.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-dialog-shell.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-list-dividers.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-list-polish.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-wifi-device-feedback.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-bypass.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-power-panel.patch"
cp "$dest/src/keyboard.c" "$dest/src/hid-keyboard.c"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-hid-keyboard.patch"
install -m 644 "$repo/display/hid/pb626-hid-ui.c" "$dest/src/pb626-hid-ui.c"
tee -a "$dest/Makefile" < "$repo/display/hid/Makefile.inc" >/dev/null
install -m 644 "$repo/display/kaarne/settings-pages.inc" "$dest/src/settings-pages.inc"
install -m 644 "$repo/display/kaarne/settings-backend.c" "$dest/src/settings-backend.c"
install -m 644 "$repo/display/kaarne/pb626-wifi-network.inc" "$dest/src/pb626-wifi-network.inc"
python3 "$repo/scripts/apply-kaarne-gestures.py" "$dest"
python3 "$repo/scripts/apply-kaarne-runtime-fixes.py" "$dest"
python3 "$repo/scripts/apply-kaarne-ui-review.py" "$dest"
