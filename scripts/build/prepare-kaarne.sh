#!/bin/sh
# Apply the final downstream delta to a pristine pinned Kaarne tree.
# CI and the ARM rootfs share this procedure; device sources stay editable.
set -eu
[ "$#" -eq 1 ] || { echo "Usage: $0 KAARNE_SOURCE_DIR" >&2; exit 2; }
repo=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
dest=$(CDPATH= cd -- "$1" && pwd)
test -f "$dest/Makefile"
test -f "$dest/src/keyboard.c"
test ! -e "$dest/src/hid-keyboard.c"

git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-pb626.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-rdp-auth.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-remote-ui.patch"
git -C "$dest" apply --whitespace=error "$repo/patches/kaarne-idle-clock.patch"
for name in settings-pages.inc settings-backend.c pb626-wifi-network.inc pb626-remote-view.inc \
    pb626-gesture.h pb626-gesture-x11.h pb626-page-gestures.inc \
    pb626-picker-gestures.inc pb626-touch-gestures.inc pb626-runtime-policy.h pb626-battery-sample.h \
    pb626-panel-model.h pb626-panel-editor.inc pb626-panel-runtime.inc pb626-panel-actions.inc \
    pb626-tray.h pb626-sni.h pb626-panel-provider.h pb626-dbusmenu.h pb626-tray-host.inc; do
    install -m 644 "$repo/display/kaarne/$name" "$dest/src/$name"
done
install -m 644 "$repo/display/hid/pb626-hid-ui.c" "$dest/src/pb626-hid-ui.c"
cat "$repo/display/hid/Makefile.inc" >> "$dest/Makefile"
for name in kaarne-touch-gestures-symbolic.svg coffee-symbolic.svg kaarne-touchscreen-off-symbolic.svg; do
    install -m 644 "$repo/display/kaarne/$name" "$dest/data/icons/KaarneUI/scalable/actions/$name"
done
