#!/usr/bin/env bash
# Build a real Debian 13 armhf root on eMMC, with the paired kernel and modules.
# Run on a Linux x86_64 host with ARM binfmt, mmdebstrap and Debian archive keys.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
kernel=$(realpath "${1:?kernel-stage directory}")
out=$(realpath -m "${2:?output directory}")
test ! -e "$out" || { echo "Output already exists: $out" >&2; exit 1; }
work=$(mktemp -d)
chmod 755 "$work"
trap 'sudo rm -rf "$work"' EXIT
trap 'echo "Debian build failed at line $LINENO: $BASH_COMMAND" >&2' ERR
root="$work/root"
build="$work/build"
pkg="$work/pkg"
keys="$work/keys"
cd "$repo"
source board/megi/mmc0.sh

# Fail before the expensive foreign-architecture bootstrap if a host
# tool needed to package the final boot image is missing.
for tool in mmdebstrap clang ld.lld fdtget depmod tic git curl patch python3 unshare; do
    command -v "$tool" >/dev/null || { echo "Missing host tool: $tool" >&2; exit 1; }
done

test -s "$kernel/pb626-megi-zImage"
test -s "$kernel/pb626-elan-emmc-native.dtb"
test -s "$kernel/pb626-elan-charge.dtb"
test -s "$kernel/kernel-modules.tar.gz"
test -s "$kernel/uapi/linux/sun5i-eink.h"
bash scripts/configure-megi-kernel.sh --check "$kernel/pb626-megi.config"
release=$(cat "$kernel/KERNELRELEASE")
test -n "$release"
fdtget "$kernel/pb626-elan-emmc-native.dtb" /chosen pb626,emmc-root >/dev/null
test "$(fdtget -t s "$kernel/pb626-elan-emmc-native.dtb" /soc/mmc@1c11000 status)" = okay
check_megi_sd "$kernel/pb626-elan-emmc-native.dtb"

# Reuse a validated independent Debian base, or build it for local use.
base=${3:-"$work/debian-base"}
if [ "$#" -lt 3 ]; then bash scripts/build-debian-base.sh "$base"; fi
(cd "$base" && sha256sum -c SHA256SUMS)
sudo tar --numeric-owner --acls --xattrs -xzf "$base/debian-chroots.tar.gz" -C "$work"
for d in "$root" "$build"; do
    sudo cp -L /etc/resolv.conf "$d/etc/resolv.conf"
done
in_root() { sudo chroot "$root" "$@"; }
in_build() { sudo chroot "$build" "$@"; }
# X11 abstract sockets are network-namespace scoped, not chroot scoped.
# Keep each test's display separate from the host and preceding tests.
# The locker verifies its PID through procfs. Mount it for the test processes
# in a private namespace so it is never exposed by the build root outside tests.
in_x11_test() {
    sudo unshare --net --pid --fork --mount-proc="$build/proc" -- \
        chroot "$build" /tmp/pb626-run-x11-test "$@"
}
test "$(in_root dpkg --print-architecture)" = armhf
in_root grep -qx 'VERSION_CODENAME=trixie' /etc/os-release

# The cache contains only the tested target executables and required license
# files. Package assembly always runs against the current checkout.
compiled_cache=${4:-"$work/compiled-cache"}
mkdir -p "$pkg/usr/bin" "$pkg/usr/libexec/pb626/bin"
sudo install -d "$build/tmp/pb626-build"
if [ -f "$compiled_cache/SHA256SUMS" ]; then
    (cd "$compiled_cache" && sha256sum -c SHA256SUMS)
    sudo tar --numeric-owner -xzf "$compiled_cache/compiled.tar.gz" -C "$build/tmp/pb626-build"
else
    bash scripts/compile-debian-native.sh "$build" "$kernel"
    mkdir -p "$compiled_cache"
    sudo tar --numeric-owner -C "$build/tmp/pb626-build" -czf "$compiled_cache/compiled.tar.gz" \
        pb626-epd pb626-epd-packed pb626-x11-epd pb626-charge pb626-charge-init pb626-charge-epd \
        xserver-xorg-video-dummy-0.4.0/src/.libs/dummy_drv.so \
        xserver-xorg-video-dummy-0.4.0/debian/copyright \
        xserver-xorg-video-dummy-0.4.0/COPYING \
        wm-install/usr/bin/matchbox-window-manager
    sudo chown "$(id -u):$(id -g)" "$compiled_cache/compiled.tar.gz"
    (cd "$compiled_cache" && sha256sum compiled.tar.gz >SHA256SUMS)
fi
built="$build/tmp/pb626-build"
sudo install -m 755 "$built"/{pb626-epd,pb626-x11-epd} "$pkg/usr/bin/"
sudo install -D -m 755 "$built/pb626-epd-packed" "$pkg/usr/libexec/pb626-epd-packed"
sudo install -D -m 755 "$built/pb626-charge" "$pkg/usr/libexec/pb626-charge"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/src/.libs/dummy_drv.so" "$pkg/usr/lib/pb626/xorg/drivers/dummy_drv.so"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/debian/copyright" "$pkg/usr/share/doc/pb626-runtime/xorg-dummy-copyright"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/COPYING" "$pkg/usr/share/doc/pb626-runtime/xorg-dummy-COPYING"
sudo install -m 755 "$built/wm-install/usr/bin/matchbox-window-manager" "$pkg/usr/libexec/pb626/bin/"
# Keep the patched window manager in a private PATH; Debian owns its
# normal Matchbox packages, data and libraries.
sudo cp -a boot/debian/rootfs/usr/. "$pkg/usr/"
sudo install -D -m 755 boot/debian/pb626-device-ctl "$pkg/usr/sbin/pb626-device-ctl"
sudo install -D -m 644 boot/debian/button-actions/catalog.tsv "$pkg/usr/libexec/pb626/button-actions/catalog.tsv"
sudo install -m 755 boot/debian/button-actions/control "$pkg/usr/libexec/pb626/button-actions/control"
sudo install -m 755 boot/debian/button-actions/sys-* "$pkg/usr/libexec/pb626/button-actions/"
sudo install -D -m 755 boot/debian/pb626-user-session "$pkg/usr/libexec/pb626-user-session"
sudo install -D -m 755 boot/pb626-native-desktop "$pkg/usr/sbin/pb626-native-desktop"
sudo install -D -m 755 boot/native/pb626-usb "$pkg/usr/libexec/pb626-usb"
sudo install -D -m 755 boot/native/pb626-usb-sleep "$pkg/usr/lib/systemd/system-sleep/pb626-usb"
sudo install -D -m 755 boot/debian/pb626-usb-tether "$pkg/usr/libexec/pb626-usb-tether"
sudo install -D -m 755 boot/debian/pb626-usb-mtp "$pkg/usr/libexec/pb626-usb-mtp"
sudo install -d "$pkg/etc/systemd/system"
sudo ln -s /dev/null "$pkg/etc/systemd/system/umtp-responder.service"
sudo install -D -m 755 scripts/profile-memory.sh "$pkg/usr/sbin/pb626-profile-memory"
sudo install -D -m 755 diagnostics/pb626-diagnostics "$pkg/usr/sbin/pb626-diagnostics"
sudo install -D -m 755 diagnostics/pb626-soak "$pkg/usr/sbin/pb626-soak"
sudo install -D -m 755 diagnostics/pb626-suspend-test "$pkg/usr/sbin/pb626-suspend-test"
sudo install -m 644 BT0-uncaged/read-resume-diagnostic.c "$build/tmp/pb626-resume-status.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-resume-status.c -o /tmp/pb626-resume-status
sudo install -D -m 755 "$build/tmp/pb626-resume-status" "$pkg/usr/sbin/pb626-resume-status"
sudo install -m 644 boot/debian/pb626-wifi-profile.c "$build/tmp/pb626-wifi-profile.c"
in_build /bin/sh -ec 'cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-wifi-profile.c $(pkg-config --cflags --libs gio-2.0) -o /tmp/pb626-wifi-profile'
in_build /tmp/pb626-wifi-profile --self-test
sudo install -D -m 755 "$build/tmp/pb626-wifi-profile" "$pkg/usr/libexec/pb626/wifi-profile"
sudo install -m 644 boot/debian/pb626-power-policy.c "$build/tmp/pb626-power-policy.c"
in_build /bin/sh -ec 'cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-power-policy.c $(pkg-config --cflags --libs glib-2.0) -lm -o /tmp/pb626-power-policy'
in_build /tmp/pb626-power-policy --self-test
sudo install -D -m 755 "$build/tmp/pb626-power-policy" "$pkg/usr/libexec/pb626/power-policy"
sudo install -m 644 display/pb626-rotate-screen.c "$build/tmp/pb626-rotate-screen.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-rotate-screen.c -lX11 -lXrandr -lXi -o /tmp/pb626-rotate-screen
in_build /tmp/pb626-rotate-screen --self-test
sudo install -D -m 755 "$build/tmp/pb626-rotate-screen" "$pkg/usr/libexec/pb626/rotate-screen"
sudo install -m 644 boot/debian/pb626-hid-descriptor.c "$build/tmp/pb626-hid-descriptor.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-hid-descriptor.c -o /tmp/pb626-hid-descriptor
sudo install -D -m 755 "$build/tmp/pb626-hid-descriptor" "$pkg/usr/libexec/pb626/hid-descriptor"
sudo install -m 644 diagnostics/pb626-diag-clock.c "$build/tmp/pb626-diag-clock.c"
in_build cc -O2 -Wall -Wextra -Werror /tmp/pb626-diag-clock.c -o /tmp/pb626-diag-clock
in_build /tmp/pb626-diag-clock resolution
sudo install -D -m 755 "$build/tmp/pb626-diag-clock" "$pkg/usr/sbin/pb626-diag-clock"
sudo install -D -m 755 scripts/inspect-live.sh "$pkg/usr/sbin/inspect-pb626"
sudo install -D -m 755 scripts/probe-device.sh "$pkg/usr/sbin/probe-pb626"
sudo install -m 755 display/pb626-open-document "$pkg/usr/bin/"
sudo install -D -m 755 display/pb626-session-event "$pkg/usr/libexec/pb626/session-event"
sed '1s|^#!/bin/sh$|#!/bin/bash|' display/pb626-desktop | sudo tee "$pkg/usr/bin/pb626-desktop" >/dev/null
sudo chmod 755 "$pkg/usr/bin/pb626-desktop"
sudo install -D -m 755 display/pb626-tether-provider "$pkg/usr/libexec/pb626/tether-provider"
sudo install -D -m 755 display/pb626-storage-provider "$pkg/usr/libexec/pb626/storage-provider"
sudo install -D -m 755 display/pb626-desktop-platform "$pkg/usr/libexec/pb626/desktop-platform"
sudo install -D -m 755 display/pb626-kaarne-wm "$pkg/usr/libexec/pb626/kaarne-wm"
sudo install -d "$pkg/usr/share/icons/hicolor/scalable/apps"
sudo install -m 644 display/native/icons/*.svg "$pkg/usr/share/icons/hicolor/scalable/apps/"
# Debian /bin/sh is dash; the existing X11 session uses wait -n.
sed '1s|^#!/bin/sh$|#!/bin/bash|' display/pb626-xsession | sudo tee "$pkg/usr/bin/pb626-xsession" >/dev/null
sudo chmod 755 "$pkg/usr/bin/pb626-xsession"
sudo install -D -m 644 display/xorg-debian.conf "$pkg/etc/pb626/xorg.conf"
sudo install -D -m 644 display/eink-fonts.conf "$pkg/etc/fonts/conf.d/99-pb626-eink.conf"
sudo install -D -m 644 display/no-color.sh "$pkg/etc/profile.d/pb626-no-color.sh"
sudo install -d "$pkg/usr/share/themes/PB626/matchbox" "$pkg/usr/share/applications"
sudo install -m 644 display/matchbox/PB626/* "$pkg/usr/share/themes/PB626/matchbox/"
sudo install -m 644 display/matchbox/{pb626-calculator,pb626-files}.desktop "$pkg/usr/share/applications/"
sudo install -m 644 display/native/*.desktop "$pkg/usr/share/applications/"
sudo install -m 644 display/matchbox/htop.desktop "$pkg/usr/share/applications/pb626-monitor.desktop"
sudo tic -x -o "$pkg/etc/terminfo" display/matchbox/pb626-mono.terminfo

# Package administration and patched Matchbox are separate from the board runtime.
# The stock image installs both; neither provides settings pages.
settings_pkg="$work/pkg-settings"
matchbox_pkg="$work/pkg-matchbox"
move_payload() {
    local dest=$1 rel=$2
    sudo install -d "$dest/$(dirname "$rel")"
    sudo mv "$pkg/$rel" "$dest/$rel"
}
for rel in usr/libexec/pb626/bin usr/libexec/pb626/kaarne-wm; do
    move_payload "$matchbox_pkg" "$rel"
done
for theme in "$pkg"/usr/share/themes/PB626*; do
    move_payload "$matchbox_pkg" "usr/share/themes/${theme##*/}"
done

# dpkg owns all project executables and units; hardware-specific config
# is applied as local administrator policy below, not by overwriting
# package-owned executables. The .deb is also emitted for local upgrades.
sudo install -d "$pkg/DEBIAN"
version="0.2+$(git rev-parse --short=12 HEAD)"
sudo tee "$pkg/DEBIAN/control" >/dev/null <<CONTROL
Package: pb626-runtime
Version: $version
Architecture: armhf
Maintainer: BlackF1re <55582873+BlackF1re@users.noreply.github.com>
Depends: libc6, bash, dosfstools, exfatprogs, e2fsprogs, evtest, iputils-ping, systemd, dbus, opendoas, util-linux, xinit, xauth, x11-xserver-utils, x11-xkb-utils, x11-utils, xinput, xserver-xorg-core, xserver-xorg-video-dummy, xserver-xorg-input-evdev, libx11-6, libxext6, libxtst6, libxdamage1, libxfixes3, libxrandr2, libxi6, x11-apps, iwd, iw, libglib2.0-0t64, rfkill, dnsmasq-base, umtp-responder, nftables, iproute2, util-linux-extra
Description: PocketBook 626 native E Ink hardware and X11 integration
 Includes the scanout worker, X11 bridge and board-specific services.
 Uses the paired PB626 kernel and DTB. No required desktop environment.
CONTROL
sudo tee "$pkg/DEBIAN/postinst" >/dev/null <<'POSTINST'
#!/bin/sh
set -e
if [ "$1" = configure ] && id reader >/dev/null 2>&1; then
    home=/home/reader
    config=$home/.config
    if [ -d "$home" ] && [ ! -L "$home" ] && [ -d "$config" ] && [ ! -L "$config" ] &&
       [ "$(stat -c %u "$home")" = "$(id -u reader)" ] &&
       [ "$(stat -c %u "$config")" = 0 ]; then
        chown --no-dereference reader:reader "$config"
    fi
fi
POSTINST
sudo chmod 755 "$pkg/DEBIAN/postinst"
(cd "$pkg" && sudo find etc -type f -printf '/%p\n' | LC_ALL=C sort) | sudo tee "$pkg/DEBIAN/conffiles" >/dev/null
sudo install -d "$pkg/usr/share/doc/pb626-runtime"
sudo install -m 644 LICENSE "$pkg/usr/share/doc/pb626-runtime/copyright"
# Match Debian package conventions: non-conffile payload hashes are
# recorded by the package, and conffiles have their own dpkg metadata.
(cd "$pkg" && sudo find usr -type f -print0 | LC_ALL=C sort -z | sudo xargs -0 -r md5sum) |
    sudo tee "$pkg/DEBIAN/md5sums" >/dev/null
test -s "$pkg/DEBIAN/md5sums"
sudo dpkg-deb --root-owner-group --build "$pkg" "$work/pb626-runtime.deb"
build_addon() {
    local dir=$1 name=$2 depends=$3 description=$4
    sudo install -d "$dir/DEBIAN" "$dir/usr/share/doc/$name"
    sudo install -m 644 LICENSE "$dir/usr/share/doc/$name/copyright"
    sudo tee "$dir/DEBIAN/control" >/dev/null <<ADDON
Package: $name
Version: $version
Architecture: armhf
Maintainer: BlackF1re <55582873+BlackF1re@users.noreply.github.com>
Depends: pb626-runtime (= $version), $depends
Description: $description
ADDON
    if [ -d "$dir/etc" ]; then
        (cd "$dir" && sudo find etc -type f -printf '/%p\n' | LC_ALL=C sort) | sudo tee "$dir/DEBIAN/conffiles" >/dev/null
    fi
    (cd "$dir" && sudo find usr -type f -print0 | LC_ALL=C sort -z | sudo xargs -0 -r md5sum) | sudo tee "$dir/DEBIAN/md5sums" >/dev/null
    sudo dpkg-deb --root-owner-group --build "$dir" "$work/$name.deb"
}
sudo install -m 644 display/pb626-package-control.c "$build/tmp/pb626-package-control.c"
in_build /bin/sh -ec 'cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-package-control.c $(pkg-config --cflags --libs glib-2.0) -o /tmp/pb626-package-control'
in_build /tmp/pb626-package-control --self-test
sudo install -D -m 755 "$build/tmp/pb626-package-control" "$settings_pkg/usr/libexec/pb626/package-control"
build_addon "$settings_pkg" pb626-settings "libglib2.0-0t64, dpkg" "PocketBook package administration"
build_addon "$matchbox_pkg" pb626-x11-clients "matchbox-window-manager, matchbox-common, libmatchbox1, libx11-6" "Reader-tuned X11 window manager"
for package in pb626-runtime pb626-settings pb626-x11-clients; do
    sudo install -m 644 "$work/$package.deb" "$root/tmp/$package.deb"
done
in_root dpkg -i /tmp/pb626-runtime.deb /tmp/pb626-settings.deb /tmp/pb626-x11-clients.deb
sudo rm "$root/tmp/"{pb626-runtime,pb626-settings,pb626-x11-clients}.deb

# Build the pinned DE revision with the distro patch.
# The pin is included in the native-content cache key.
kaarne_rev=$(cat "$repo/scripts/kaarne-revision")
[[ "$kaarne_rev" =~ ^[0-9a-f]{40}$ ]]
git init -q "$work/kaarne"
git -C "$work/kaarne" fetch -q --depth 1 https://github.com/BlackF1re/kaarne.git "$kaarne_rev"
git -C "$work/kaarne" checkout -q --detach FETCH_HEAD
test "$(git -C "$work/kaarne" rev-parse HEAD)" = "$kaarne_rev"
sudo install -d "$build/tmp/kaarne"
git -C "$work/kaarne" archive HEAD | sudo tar -xf - -C "$build/tmp/kaarne"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-status.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-battery-capacity.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-app-lists-toggle.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-rotation.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-lock-lifecycle.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-hid.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-docks-test.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-personalization-live.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-signal.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-macbook.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-scan.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-network.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-dialog-view.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-dialog-shell.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-list-dividers.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-list-polish.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-wifi-device-feedback.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-bypass.patch"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-power-panel.patch"
sudo cp "$build/tmp/kaarne/src/keyboard.c" "$build/tmp/kaarne/src/hid-keyboard.c"
sudo git -C "$build/tmp/kaarne" apply --whitespace=error "$repo/patches/kaarne-hid-keyboard.patch"
sudo install -m 644 "$repo/display/hid/pb626-hid-ui.c" "$build/tmp/kaarne/src/pb626-hid-ui.c"
sudo tee -a "$build/tmp/kaarne/Makefile" < "$repo/display/hid/Makefile.inc" >/dev/null
sudo install -m 644 "$repo/display/kaarne/settings-pages.inc" "$build/tmp/kaarne/src/settings-pages.inc"
sudo install -m 644 "$repo/display/kaarne/settings-backend.c" "$build/tmp/kaarne/src/settings-backend.c"
sudo install -m 644 "$repo/display/kaarne/pb626-wifi-network.inc" "$build/tmp/kaarne/src/pb626-wifi-network.inc"
sudo python3 "$repo/scripts/apply-kaarne-gestures.py" "$build/tmp/kaarne"
sudo python3 "$repo/scripts/apply-kaarne-runtime-fixes.py" "$build/tmp/kaarne"
sudo python3 "$repo/scripts/apply-kaarne-ui-review.py" "$build/tmp/kaarne"
in_build /bin/bash -euc 'cd /tmp/kaarne; make -j2 all test-binaries build/test-idle-shell; build/kaarne --features | grep -Fxq monolithic-settings-v1; build/settings-backend --pb626-self-test; build/pb626-hid-ui --self-test; strip --strip-unneeded build/pb626-hid-ui; build/test-buttons; build/test-settings-provider; build/test-battery; build/test-input; build/test-visual; sh scripts/package.sh armhf strip'
kaarne_debs=("$build/tmp/kaarne/dist/"kaarne_*_armhf.deb)
test "${#kaarne_debs[@]}" -eq 1
test -f "${kaarne_debs[0]}"
test "$(dpkg-deb -f "${kaarne_debs[0]}" Package)" = kaarne
test "$(dpkg-deb -f "${kaarne_debs[0]}" Architecture)" = armhf
# Test the actual installed ARM package with the exact packaged WM, not
# a mocked settings provider or an Openbox-only geometry model. The build chroot
# is disposable; these test dependencies never enter the device image.
in_build /bin/bash -euc 'dpkg -i /tmp/kaarne/dist/kaarne_*_armhf.deb'
sudo install -m 755 tests/run-x11-test.sh "$build/tmp/pb626-run-x11-test"
in_x11_test /tmp/kaarne/build/test-render
sudo install -m 644 tests/check-lock-lifecycle.py "$build/tmp/pb626-check-lock-lifecycle.py"
in_x11_test python3 /tmp/pb626-check-lock-lifecycle.py /tmp/kaarne/build/test-idle-shell
in_build timeout 10 /usr/libexec/pb626/hid-ui --self-test
in_x11_test /usr/libexec/pb626/hid-ui --layout-test
sudo unshare --net -- chroot "$build" env PB626_TEST_SCREEN=1024x760 /tmp/pb626-run-x11-test /usr/libexec/pb626/hid-ui --layout-test
# Audit all real compiled PB626 settings forms using the same source-level
# X11 fixture as Kaarne, including both display orientations. No test binaries
# or build dependencies are installed into the reader rootfs.
in_build /bin/bash -euc 'cd /tmp/kaarne
  cc -D_GNU_SOURCE -Iinclude -Isrc -Itests -O2 -DKAARNE_HELPER=\"/usr/libexec/kaarne/desktop\" -DKAARNE_WIFI_HELPER=\"/usr/libexec/kaarne/wifi\" -DLOCALEDIR=\"/usr/share/locale\" \
    $(pkg-config --cflags x11 xft fontconfig xext xtst xrender libnl-genl-3.0) \
    tests/export-shell.c src/catalog.c src/config.c src/battery.c src/settings-provider.c \
    src/canvas.c src/controls.c src/input.c tests/export-trace.c src/visual.c \
    $(pkg-config --libs x11 xft fontconfig xext xtst xrender libnl-genl-3.0) -o build/audit-compiled
  /usr/libexec/kaarne/desktop banner-gray /usr/share/kaarne/banner.svg > build/banner-test
  test "$(wc -c < build/banner-test)" -eq 46080'
in_x11_test /tmp/kaarne/build/audit-compiled --audit-compiled
# Xvfb uses the same authenticated runner for the rotated work area.
sudo unshare --net -- chroot "$build" env PB626_TEST_SCREEN=1024x760 /tmp/pb626-run-x11-test /tmp/kaarne/build/audit-compiled --audit-compiled
in_x11_test python3 /tmp/kaarne/tests/docks.py /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager
sudo install -m 644 tests/check-app-lists-toggle.py "$build/tmp/pb626-check-app-lists-toggle.py"
sudo install -m 644 display/reader-buttons.conf "$build/tmp/pb626-reader-buttons.conf"
in_x11_test python3 /tmp/pb626-check-app-lists-toggle.py /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager /tmp/pb626-reader-buttons.conf
in_x11_test dbus-run-session -- \
    python3 /tmp/kaarne/tests/keyboard.py /usr/bin/kaarne-keyboard /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager
sudo install -m 644 "${kaarne_debs[0]}" "$work/kaarne.deb"
sudo install -m 644 "$work/kaarne.deb" "$root/tmp/kaarne.deb"
in_root dpkg -i /tmp/kaarne.deb
sudo rm "$root/tmp/kaarne.deb"

# Optional browser candidate: explicitly supplied immutable package, never
# silently fetch a moving branch or install into the ordinary firmware.
browser_deb=${PB626_BROWSER_DEB:-}
if [ -n "$browser_deb" ]; then
    browser_deb=$(realpath "$browser_deb")
    browser_sha=${PB626_BROWSER_SHA256:?Set expected package SHA256}
    browser_rev=${PB626_BROWSER_REVISION:?Set reviewed browser commit SHA}
    [[ "$browser_sha" =~ ^[0-9a-f]{64}$ && "$browser_rev" =~ ^[0-9a-f]{40}$ ]]
    printf '%s  %s\n' "$browser_sha" "$browser_deb" | sha256sum --check
    test "$(dpkg-deb -f "$browser_deb" Package)" = kaarne-web
    test "$(dpkg-deb -f "$browser_deb" Architecture)" = armhf
    sudo install -m 644 "$browser_deb" "$root/tmp/kaarne-web.deb"
    in_root apt-get update
    in_root env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends /tmp/kaarne-web.deb
    sudo rm "$root/tmp/kaarne-web.deb"
    sudo install -D -m 755 display/pb626-browser-start "$root/usr/libexec/pb626/browser-start"
    sudo install -D -m 755 display/pb626-browser-launch "$root/usr/libexec/pb626/browser-launch"
    # Override only the desktop entry, preserving dpkg ownership of the package.
    sudo install -D -m 644 display/pb626-browser.desktop "$root/usr/local/share/applications/kaarne-web.desktop"
    in_root /usr/bin/kaarne-web --self-test
    in_root /usr/bin/kaarne-web --version
    test "$(in_root dpkg-query -W -f='${Architecture}' kaarne-web)" = armhf
    test -z "$(in_root dpkg --verify kaarne-web)"
    in_root test -x /usr/libexec/pb626/browser-start
    in_root test -x /usr/libexec/pb626/browser-launch
fi

# Upstream Debian/X11 armhf package. Its Debian dependencies are in the base.
koreader_version=2026.07.1
koreader_deb="koreader_${koreader_version}-1_armhf.deb"
curl --fail --location --retry 3 --output "$work/$koreader_deb" \
    "https://github.com/koreader/koreader/releases/download/v$koreader_version/$koreader_deb"
(cd "$work" && printf '%s  %s\n' 4e9326f6c99c0df7fb0380645a0b96b8ec030095d021393f1c6983803211b6bc "$koreader_deb" | sha256sum --check)
# Repackage the verified release instead of diverting individual Lua files.
# A later ordinary KOReader upgrade replaces the whole package coherently.
koreader_tree="$work/koreader-package"
sudo dpkg-deb --raw-extract "$work/$koreader_deb" "$koreader_tree"
test "$(dpkg-deb -f "$work/$koreader_deb" Package)" = koreader
test "$(dpkg-deb -f "$work/$koreader_deb" Architecture)" = armhf
koreader_base_version=$(dpkg-deb -f "$work/$koreader_deb" Version)
test "$koreader_base_version" = "$koreader_version-1"
for fix in display/koreader-{sdl3-x11-timeout,touch-menu}.patch; do
    sudo patch --batch --fuzz=0 --directory "$koreader_tree/usr/lib/koreader" --strip=1 < "$fix"
done
sudo sed -i "s/^Version: .*/Version: ${koreader_base_version}+pb6261/" "$koreader_tree/DEBIAN/control"
# Generate a checksum manifest from the actual package payload. The upstream
# package may not ship md5sums, so do not assume the manifest is present.
sudo bash -euo pipefail -c '
    cd "$1"
    find . -path ./DEBIAN -prune -o -type f -printf "%P\0" |
        LC_ALL=C sort -z | xargs -0 -r md5sum > DEBIAN/md5sums
' _ "$koreader_tree"
sudo dpkg-deb --build "$koreader_tree" "$work/koreader-pb626.deb"
sudo install -m 644 "$work/koreader-pb626.deb" "$root/tmp/koreader-pb626.deb"
in_root dpkg -i /tmp/koreader-pb626.deb
sudo rm "$root/tmp/koreader-pb626.deb"
# Image policy, not a dependency of pb626-runtime. Replace both files to select another DE.
sudo install -D -m 644 display/matchbox/pb626-editor.desktop "$root/usr/local/share/applications/nedit.desktop"
sudo install -D -m 755 display/pb626-kaarne-session "$root/etc/pb626/session"
sudo install -D -m 755 display/pb626-kaarne-session-event "$root/etc/pb626/session-event"
sudo install -D -m 755 display/pb626-connectivity "$root/etc/pb626/connectivity"
sudo install -D -m 644 display/reader.Xresources "$root/etc/pb626/reader.Xresources"
# Image default. Administrators can configure additional XKB layouts with
# Debian's keyboard-configuration, independently of the desktop session.
sudo sed -i 's/^XKBLAYOUT=.*/XKBLAYOUT="us,ru"/' "$root/etc/default/keyboard"
# Cached bases from older builds must not carry the old desktop forward.
for obsolete in matchbox-desktop matchbox-panel matchbox-keyboard iwgtk xidle pb626-matchbox; do
    if in_root dpkg-query -W -f='${db:Status-Status}' "$obsolete" 2>/dev/null | grep -qx installed; then
        in_root dpkg --purge "$obsolete"
    fi
done

# Merge /usr correctly: don't extract a lib/ directory over Debian's
# /lib symlink. Modules are kept paired with this raw boot image.
sudo mkdir "$work/modules"
sudo tar --numeric-owner -xzf "$kernel/kernel-modules.tar.gz" -C "$work/modules"
sudo install -d "$root/usr/lib/modules" "$root/usr/lib/firmware/pb626"
sudo cp -a "$work/modules/lib/modules/." "$root/usr/lib/modules/"
sudo rm -f "$root/usr/lib/modules/$release"/{build,source}
sudo depmod -b "$root" "$release"
test -s "$root/usr/lib/modules/$release/modules.dep"
in_root test -s /lib/firmware/rtlwifi/rtl8188eufw.bin
# Factory waveform remains owner-supplied at offline installation.
# Trixie uses /etc/locale.conf; /etc/default/locale is a compatibility
# symlink and must never be overwritten from outside the chroot.
sudo cp -r boot/debian/rootfs/etc/. "$root/etc/"
in_root grep -qx "LANG=C.UTF-8" /etc/locale.conf
in_root grep -qx "LANG=C.UTF-8" /etc/default/locale
printf '%s\n' 'en_US.UTF-8 UTF-8' 'ru_RU.UTF-8 UTF-8' | sudo tee "$root/etc/locale.gen" >/dev/null
in_root locale-gen
sudo install -m 600 boot/native/doas.conf "$root/etc/doas.conf"
if [ -n "$browser_deb" ]; then
    # OpenDoas 'args' with no following words permits exactly zero arguments.
    printf '%s\n' 'permit nopass reader as root cmd /usr/libexec/pb626/browser-start args' | sudo tee -a "$root/etc/doas.conf" >/dev/null
    in_root doas -C /etc/doas.conf
fi
sudo install -m 644 boot/native/fstab "$root/etc/fstab"
sudo install -m 600 boot/native/sshd_config "$root/etc/ssh/sshd_config"
sudo install -D -m 644 display/gtkrc "$root/etc/gtk-2.0/gtkrc"
for v in 3 4; do sudo install -D -m 644 display/gtk-settings.ini "$root/etc/gtk-$v.0/settings.ini"; done
printf 'pb626\n' | sudo tee "$root/etc/hostname" >/dev/null
printf '127.0.0.1 localhost pb626\n::1 localhost\n' | sudo tee "$root/etc/hosts" >/dev/null
printf 'pb626-native-debian13-armhf-v1\n' | sudo tee "$root/etc/pb626-image-id" >/dev/null
sudo ln -snf /usr/share/zoneinfo/UTC "$root/etc/localtime"
printf 'UTC\n' | sudo tee "$root/etc/timezone" >/dev/null
in_root groupadd -f netdev
in_root groupadd -f pb626-package-admin
in_root useradd -m -u 1000 -U -G netdev -s /bin/bash reader
in_root passwd -l reader
in_root passwd -l root
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/"{Books,Documents,Downloads}
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/.config"
sudo install -d -m 700 -o 1000 -g 1000 "$root/home/reader/.config/kaarne"
sudo install -m 600 -o 1000 -g 1000 display/reader-desktop.conf "$root/home/reader/.config/kaarne/desktop.conf"
sudo install -m 600 -o 1000 -g 1000 display/reader-buttons.conf "$root/home/reader/.config/kaarne/button-bindings.conf"
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/.config/"gtk-{3,4}.0
sudo install -m 644 -o 1000 -g 1000 display/gtk.css "$root/home/reader/.config/gtk-3.0/gtk.css"
sudo install -m 644 -o 1000 -g 1000 display/gtk4.css "$root/home/reader/.config/gtk-4.0/gtk.css"
sudo install -d -m 700 "$root/var/lib/pb626"
sudo install -d "$root/var/log/journal"

# Offline systemctl changes unit links, never runs a daemon in the chroot.
ctl() { sudo systemctl --root="$root" "$@"; }
ctl set-default pb626-boot.target
# Remove old early links before enabling the late normal-boot units.
ctl disable ssh.socket pb626-battery.timer
ctl enable pb626-board.service pb626-desktop.service pb626-usb.service pb626-battery.timer pb626-final-frame.service pb626-reboot-marker.service pb626-suspend-test-recover.service \
  systemd-resolved.service systemd-timesyncd.service ssh.socket
# iwd starts on demand; user can enable it persistently from Settings.
# D-Bus activation is permitted for the normal iwd clients.
for unit in iwd.service ssh.service nftables.service \
  apt-daily.timer apt-daily-upgrade.timer man-db.timer e2scrub_all.timer e2scrub_reap.service \
  systemd-networkd.service \
  systemd-networkd.socket systemd-networkd-wait-online.service getty@tty1.service; do
  if ctl is-enabled "$unit" >/dev/null 2>&1; then ctl disable "$unit"; fi
done
ctl mask tmp.mount systemd-backlight@.service
sudo rm -f "$root/etc/resolv.conf"
sudo ln -s /run/systemd/resolve/stub-resolv.conf "$root/etc/resolv.conf"
# A fresh unique machine ID and SSH keys must be generated on the device.
sudo truncate -s 0 "$root/etc/machine-id"
sudo rm -f "$root/var/lib/dbus/machine-id"
sudo ln -s /etc/machine-id "$root/var/lib/dbus/machine-id"
sudo rm -f "$root/etc/ssh"/ssh_host_* "$root/usr/sbin/policy-rc.d"
sudo rm -rf "$root/var/lib/apt/lists/"*
in_root apt-get clean
sudo chmod 1777 "$root/tmp"
test "$(sudo stat -c '%a:%u:%g' "$root/usr/bin/doas")" = 4755:0:0

# ARM-side checks verify real target loader, package state and privilege
# metadata rather than accidentally resolving host paths.
in_root /bin/bash -euo pipefail -c '
  test "$(dpkg --print-architecture)" = armhf
  for package in pb626-runtime pb626-settings pb626-x11-clients kaarne koreader hicolor-icon-theme ncdu less file zip unzip; do
    dpkg -s "$package" | grep -qx "Status: install ok installed"
    test -z "$(dpkg --verify "$package")"
  done
  ! dpkg-query -W -f="\${Depends}" pb626-runtime | grep -Eq "matchbox|iwgtk|xidle|(^|, )tk(,|$)"
  audit=$(dpkg --audit)
  test -z "$audit" || { printf "%s\n" "$audit" >&2; exit 1; }
  test -s /var/lib/dpkg/info/pb626-runtime.md5sums
  verify=$(dpkg --verify pb626-runtime)
  test -z "$verify" || { printf "%s\n" "$verify" >&2; exit 1; }
  apt-get -o Dir::Cache::pkgcache="" -o Dir::Cache::srcpkgcache="" check
  test -x /sbin/init
  test "$(readlink -f /sbin/init)" = /usr/lib/systemd/systemd
  test "$(id -u reader)" = 1000
  id -nG reader | grep -qw netdev
  for version in 3 4; do
    css="/home/reader/.config/gtk-$version.0/gtk.css"
    test -s "$css"
    test "$(stat -c "%u:%g" "$css")" = 1000:1000
  done
  test "$(runuser -u reader -- id -u)" = 1000
  test "$(stat -c %u:%g /home/reader/.config)" = 1000:1000
  runuser -u reader -- test -w /home/reader/.config
  awk -F: '\''($1=="root" || $1=="reader") && $2 ~ /^[!*]/ {n++} END {exit n!=2}'\'' /etc/shadow
  test "$(/usr/bin/pb626-epd --protocol)" = pb626-epd-shm-5
  test "$(/usr/libexec/pb626-epd-packed --protocol)" = pb626-epd-shm-5
  test -s /etc/default/keyboard
  # Validate the actual ARM sshd configuration with an ephemeral host key.
  # No private key generated on the build host is retained in the image.
  sshcheck=$(mktemp -d /tmp/pb626-ssh.XXXXXX)
  ssh_runtime_created=0
  if [ ! -d /run/sshd ]; then
    mkdir -m 755 /run/sshd
    ssh_runtime_created=1
  fi
  ssh-keygen -q -t ed25519 -N "" -f "$sshcheck/host"
  /usr/sbin/sshd -t -h "$sshcheck/host"
  /usr/sbin/sshd -T -h "$sshcheck/host" > "$sshcheck/config"
  grep -Fxq "permitrootlogin yes" "$sshcheck/config"
  grep -Fxq "passwordauthentication yes" "$sshcheck/config"
  grep -Fxq "permitemptypasswords no" "$sshcheck/config"
  for cidr in 127.0.0.0/8 10.0.0.0/8 172.16.0.0/12 192.168.0.0/16 169.254.0.0/16 ::1/128 fc00::/7 fe80::/10; do
    grep -Fxq "allowusers *@$cidr" "$sshcheck/config"
  done
  test "$(grep -c "^allowusers " "$sshcheck/config")" = 8
  rm -rf "$sshcheck"
  if [ "$ssh_runtime_created" = 1 ]; then rmdir /run/sshd; fi
  test -z "$(find /etc/ssh -maxdepth 1 -name "ssh_host_*" -print)"
  test -x /usr/sbin/dnsmasq
  /usr/sbin/dnsmasq --test --conf-file=/dev/null --bind-interfaces --interface=pb626usb0 --except-interface=lo --listen-address=192.168.77.1 --dhcp-range=192.168.77.10,192.168.77.50,255.255.255.0,1h --dhcp-authoritative --no-resolv --server=127.0.0.53 --no-hosts --leasefile-ro --pid-file=
  command -v hwclock
  test ! -e /usr/libexec/pb626/bin/matchbox-keyboard
  test -x /usr/bin/kaarne-keyboard
  test -z "$(dpkg-divert --listpackage /usr/bin/matchbox-keyboard)"
  sh -n /usr/libexec/pb626-usb-tether
  sh -n /usr/libexec/pb626-usb-mtp
  test -x /usr/bin/umtprd
  test "$(readlink /etc/systemd/system/umtp-responder.service)" = /dev/null
  bash -n /usr/bin/pb626-xsession
  sh -n /usr/sbin/pb626-device-ctl
  sh -n /usr/libexec/pb626/button-actions/control
  /usr/libexec/pb626/desktop-platform discover | grep -E "^operations[[:space:]].*locale"
  if /usr/libexec/pb626/button-actions/control button-action sys-unknown ||
     /usr/libexec/pb626/button-actions/control button-action sys-../control ||
     /usr/libexec/pb626/button-actions/control operation final-frame; then
    exit 1
  fi
  sh -n /usr/sbin/pb626-diagnostics
  sh -n /usr/sbin/pb626-soak
  /usr/sbin/pb626-diag-clock resolution
  for exe in /usr/bin/pb626-epd /usr/libexec/pb626-epd-packed /usr/bin/pb626-x11-epd /usr/bin/kaarne /usr/bin/kaarne-keyboard /usr/libexec/pb626/power-policy /usr/libexec/pb626/rotate-screen /usr/libexec/pb626/bin/* /usr/lib/pb626/xorg/drivers/dummy_drv.so; do
    ldd "$exe" > /tmp/pb626-ldd
    cat /tmp/pb626-ldd
    if grep -q "not found" /tmp/pb626-ldd; then
      echo "Unresolved runtime library: $exe" >&2
      exit 1
    fi
  done
  rm /tmp/pb626-ldd
  test -x /usr/lib/xorg/Xorg || test -x /usr/bin/Xorg
  for exe in iwctl systemctl systemd-run mupdf koreader ncdu xterm kaarne kaarne-session xrestop xinput; do command -v "$exe"; done
  test -s /usr/share/icons/hicolor/index.theme
  for id in rocks.koreader.KOReader nedit pb626-calculator pb626-disk-usage pb626-monitor debian-xterm mc; do
    if [ "$(KAARNE_DEBUG_ICONS=1 runuser -u reader -- /usr/libexec/kaarne/desktop icons "$id.desktop" | od -An -tu1 -N1)" -ne 1 ]; then
      echo "Application icon failed to load: $id" >&2
      exit 1
    fi
  done
  test "$(tput -T pb626-mono colors || :)" = -1
  for unexpected in apk gcc matchbox-desktop matchbox-panel matchbox-keyboard pb626-taskbar iwgtk xidle pb626-device-settings pb626-display-settings pb626-usb-settings pb626-battery-settings pb626-applications-settings kaarne-system-settings kaarne-wifi-settings kaarne-poweroff-picker; do
    if command -v "$unexpected" >/dev/null; then
      echo "Unexpected executable in Debian rootfs: $unexpected" >&2
      exit 1
    fi
  done
  test -x /usr/bin/dbus-run-session
  /usr/libexec/pb626-charge --self-test
  /usr/libexec/pb626/power-policy --self-test
  /usr/libexec/pb626/rotate-screen --self-test
  # Validate the installed target units/drop-ins with the target Debian
  # systemd version instead of the host version. No services are started.
  systemd-analyze --man=no --generators=no --recursive-errors=one verify \
    pb626-boot.target pb626-boot-select.service pb626-charge.target pb626-charge.service pb626-charge-fallback.service pb626-reboot-marker.service \
    pb626.slice pb626-desktop.service pb626-board.service pb626-usb.service pb626-usb-tether.service pb626-usb-mtp.service pb626-sd@mmcblk0p1.service \
    pb626-battery.service pb626-battery.timer pb626-battery-event.timer pb626-battery-confirm.timer \
    pb626-scheduled-poweroff.timer pb626-scheduled-poweroff.service \
    pb626-battery-warning.service pb626-final-frame.service pb626-sleep.service pb626-suspend-test-recover.service \
    systemd-suspend.service systemd-journald.service systemd-resolved.service systemd-timesyncd.service \
    serial-getty@ttyGS0.service pb626-ssh-guard.service ssh.service ssh.socket
  udevadm verify /usr/lib/udev/rules.d/*-pb626-*.rules
  command -v fsck.fat
  command -v fsck.exfat
'
test "$(ctl get-default)" = pb626-boot.target
for unit in pb626-board.service pb626-desktop.service pb626-usb.service pb626-battery.timer systemd-resolved.service pb626-reboot-marker.service pb626-suspend-test-recover.service ssh.socket; do
  test "$(ctl is-enabled "$unit")" = enabled
done
for unit in ssh.socket pb626-battery.timer; do
  test -L "$root/etc/systemd/system/multi-user.target.wants/$unit"
  for dir in etc usr/lib; do
    test ! -L "$root/$dir/systemd/system/sockets.target.wants/$unit"
    test ! -L "$root/$dir/systemd/system/timers.target.wants/$unit"
  done
done
for unit in iwd.service ssh.service man-db.timer e2scrub_all.timer e2scrub_reap.service; do
  test "$(ctl is-enabled "$unit" || :)" = disabled
done
test "$(ctl is-enabled tmp.mount || :)" = masked
test ! -e "$root/usr/bin/qemu-arm-static"
in_root test ! -e /usr/libexec/pb626/settings-provider
in_root test ! -e /usr/share/pb626/kaarne-settings.tsv
in_root test ! -e /usr/share/kaarne/providers.d/pb626.conf
in_root test ! -e /usr/share/kaarne/builtin-settings.tsv
in_root sh -c 'kaarne --features | grep -Fxq monolithic-settings-v1'
in_root /usr/libexec/kaarne/settings-backend --pb626-self-test

grep -Fxq 'MemorySleepMode=' "$root/etc/systemd/sleep.conf.d/60-pb626.conf"
mkdir -p "$out"
in_root dpkg-query -W -f='${Package}\t${Version}\n' | LC_ALL=C sort > "$out/DEBIAN-PACKAGES.txt"
sudo tar --numeric-owner -C "$root" -czf "$out/pb626-native-rootfs.tar.gz" .
bash "$repo/scripts/build-direct-image.sh" "$root" "$out"
for package in pb626-runtime pb626-settings pb626-x11-clients; do
    sudo install -m 644 "$work/$package.deb" "$out/${package}_armhf.deb"
done
sudo install -m 644 "$work/kaarne.deb" "$out/kaarne_armhf.deb"
printf '%s\n' "$kaarne_rev" > "$out/KAARNE-REVISION"
if [ -n "$browser_deb" ]; then
    install -m 644 "$browser_deb" "$out/kaarne-web_armhf.deb"
    printf '%s\n' "$browser_rev" > "$out/KAARNE-WEB-REVISION"
fi
cp "$kernel/pb626-megi-zImage" "$out/pb626-native-zImage"
cp "$kernel/"{pb626-elan-emmc-native.dtb,KERNELRELEASE,KERNEL-SOURCE.txt,pb626-megi.config} "$out/"
/usr/bin/python3 boot/debian/charge-initramfs.py "$built/pb626-charge-init" "$built/pb626-charge-epd" \
    /usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf "$work/charge-initramfs"
python3 BT0-uncaged/pack-kernel.py "$out/pb626-native-zImage" "$out/pb626-elan-emmc-native.dtb" \
    "$out/raw-linux.img" --initrd "$work/charge-initramfs" --charge-dtb "$kernel/pb626-elan-charge.dtb"
python3 - "$out" <<'PY'
import runpy
import sys
from pathlib import Path

installer = runpy.run_path("scripts/installer/install-direct.py")
out = Path(sys.argv[1])
raw = (out / "raw-linux.img").read_bytes()
installer["validate_native_pair"](raw, (out / "pb626-native-zImage").read_bytes(),
                                  (out / "pb626-elan-emmc-native.dtb").read_bytes())
slot = installer["WBF_SLOT"]
assert raw.count(slot) == 1
waveform = bytes([0xef]) * len(slot)
personalized = installer["charge_waveform"](raw, waveform)
assert len(personalized) == len(raw) and slot not in personalized and waveform in personalized
installer["validate_native_pair"](personalized, (out / "pb626-native-zImage").read_bytes(),
                                  (out / "pb626-elan-emmc-native.dtb").read_bytes())
PY
git rev-parse HEAD > "$out/BUILD-COMMIT"
cp "$out/BUILD-COMMIT" "$out/CONTENT-BUILD-COMMIT"
(cd "$out" && sha256sum pb626-* kaarne_armhf.deb KAARNE-REVISION KERNELRELEASE KERNEL-SOURCE.txt BUILD-COMMIT CONTENT-BUILD-COMMIT raw-linux.img DEBIAN-PACKAGES.txt > SHA256SUMS)
if [ -n "$browser_deb" ]; then
    (cd "$out" && sha256sum kaarne-web_armhf.deb KAARNE-WEB-REVISION >> SHA256SUMS)
fi
echo "Debian 13 armhf rootfs (on eMMC): $(sudo du -sm "$root" | cut -f1) MiB"
