#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "$#" -gt 0 ]; then out=$(realpath -m "$1"); else out="$src/dist"; fi
test "$(dpkg --print-architecture)" = armhf
grep -qx 'VERSION_CODENAME=trixie' /etc/os-release
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
mkdir -p debian pkg/DEBIAN pkg/usr/bin pkg/usr/share/applications \
    pkg/usr/share/icons/hicolor/scalable/apps pkg/usr/share/doc/pb626-browser
cat >debian/control <<'CONTROL'
Source: pb626-browser
Section: web
Priority: optional
Maintainer: PB626 Linux contributors

Package: pb626-browser
Architecture: armhf
Description: E Ink WebKit browser
CONTROL
cc -std=c11 -Os -g0 -Wall -Wextra -Werror -Wno-deprecated-declarations \
    -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=2 \
    $(pkg-config --cflags gtk+-3.0 webkit2gtk-4.1) \
    "$src/pb626-browser.c" -o pkg/usr/bin/pb626-browser \
    -pie -Wl,-z,relro,-z,now $(pkg-config --libs gtk+-3.0 webkit2gtk-4.1)
pkg/usr/bin/pb626-browser --self-test
strip --strip-unneeded pkg/usr/bin/pb626-browser
deps=$(dpkg-shlibdeps -O -e pkg/usr/bin/pb626-browser | sed -n 's/^shlibs:Depends=//p')
test -n "$deps"
cat >pkg/DEBIAN/control <<CONTROL
Package: pb626-browser
Version: 0.1.0
Architecture: armhf
Maintainer: PB626 Linux contributors
Section: web
Priority: optional
Depends: $deps, ca-certificates, bubblewrap, gstreamer1.0-plugins-base, gstreamer1.0-plugins-good
Suggests: gstreamer1.0-libav
Description: Experimental E Ink web browser for PocketBook 626
 Native GTK3 shell using Debian WebKitGTK with bounded live tabs.
CONTROL
install -m644 "$src/pb626-browser.desktop" pkg/usr/share/applications/
install -m644 "$src/pb626-browser.svg" pkg/usr/share/icons/hicolor/scalable/apps/
install -m644 "$src/../LICENSE" pkg/usr/share/doc/pb626-browser/copyright
install -m644 "$src/README.md" pkg/usr/share/doc/pb626-browser/README
(cd pkg && find usr -type f -print0 | sort -z | xargs -0 md5sum >DEBIAN/md5sums)
dpkg-deb --root-owner-group --build pkg "$out/pb626-browser_0.1.0_armhf.deb"
dpkg-deb -f "$out/pb626-browser_0.1.0_armhf.deb" Architecture Depends
