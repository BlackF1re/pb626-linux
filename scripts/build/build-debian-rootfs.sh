#!/usr/bin/env bash
# Build a real Debian 13 armhf root on eMMC, with the paired kernel and modules.
# Run on a Linux x86_64 host with ARM binfmt, mmdebstrap and Debian archive keys.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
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
content_commit=$(git rev-parse HEAD)
if [ "$(git rev-parse --is-shallow-repository)" != false ]; then
    echo 'Full Git history is required to version PB626 packages' >&2
    exit 1
fi
version="0.3+$(git rev-list --count "$content_commit")+git${content_commit:0:12}"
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
bash scripts/build/configure-megi-kernel.sh --check "$kernel/pb626-megi.config"
release=$(cat "$kernel/KERNELRELEASE")
test -n "$release"
fdtget "$kernel/pb626-elan-emmc-native.dtb" /chosen pb626,emmc-root >/dev/null
test "$(fdtget -t s "$kernel/pb626-elan-emmc-native.dtb" /soc/mmc@1c11000 status)" = okay
check_megi_sd "$kernel/pb626-elan-emmc-native.dtb"

# Reuse a validated independent Debian base, or build it for local use.
base=${3:-"$work/debian-base"}
if [ "$#" -lt 3 ]; then bash scripts/build/build-debian-base.sh "$base"; fi
(cd "$base" && sha256sum -c SHA256SUMS)
sudo tar --numeric-owner --acls --xattrs -xzf "$base/debian-chroots.tar.gz" -C "$work"
for d in "$root" "$build"; do
    sudo cp -L /etc/resolv.conf "$d/etc/resolv.conf"
done
in_root() { sudo chroot "$root" "$@"; }
in_build() { sudo chroot "$build" "$@"; }
# Test-only procfs/devpts and X11 socket isolation. No mounts in the
# firmware root or persistent mounts in the compiler chroot.
in_x11_test() {
    sudo env PB626_TEST_SCREEN="${PB626_TEST_SCREEN:-760x1024}" \
        sh tests/run-chroot-x11-test.sh "$build" "$@"
}
test "$(in_root dpkg --print-architecture)" = armhf
in_root grep -qx 'VERSION_CODENAME=trixie' /etc/os-release

# The cache contains only the tested target executables and required license
# files. Package assembly always runs against the current checkout.
compiled_cache=${4:-"$work/compiled-cache"}
mkdir -p "$pkg/usr/bin" "$pkg/usr/libexec/pb626/bin"
sudo install -d "$build/tmp/pb626-build"
# Independent exact-key groups; never use a fallback for final binaries.
compiled_cache=$(realpath -m "$compiled_cache")
compile_group() {
    local profile=$1
    shift
    local cache="$compiled_cache/$profile"
    if [ -f "$cache/SHA256SUMS" ]; then
        (cd "$cache" && sha256sum -c SHA256SUMS)
        sudo tar --numeric-owner -xzf "$cache/compiled.tar.gz" -C "$build/tmp/pb626-build"
        echo "Reused verified native group: $profile"
    else
        bash scripts/build/compile-debian-native.sh "$build" "$kernel" "$profile"
        mkdir -p "$cache"
        sudo tar --numeric-owner -C "$build/tmp/pb626-build" -czf "$cache/compiled.tar.gz" "$@"
        sudo chown "$(id -u):$(id -g)" "$cache/compiled.tar.gz"
        (cd "$cache" && sha256sum compiled.tar.gz >SHA256SUMS)
    fi
}
compile_group renderer pb626-epd pb626-epd-packed pb626-x11-epd
compile_group charge pb626-charge pb626-charge-init pb626-charge-epd
compile_group xorg xserver-xorg-video-dummy-0.4.0/src/.libs/dummy_drv.so \
    xserver-xorg-video-dummy-0.4.0/debian/copyright xserver-xorg-video-dummy-0.4.0/COPYING
compile_group matchbox wm-install/usr/bin/matchbox-window-manager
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
sudo install -D -m 755 boot/debian/pb626-user-session "$pkg/usr/libexec/pb626-user-session"
sudo install -D -m 755 boot/pb626-native-desktop "$pkg/usr/sbin/pb626-native-desktop"
sudo install -D -m 755 boot/native/pb626-usb "$pkg/usr/libexec/pb626-usb"
sudo install -D -m 755 boot/native/pb626-usb-sleep "$pkg/usr/lib/systemd/system-sleep/pb626-usb"
sudo install -D -m 755 boot/debian/pb626-usb-tether "$pkg/usr/libexec/pb626-usb-tether"
sudo install -D -m 755 boot/debian/pb626-usb-mtp "$pkg/usr/libexec/pb626-usb-mtp"
sudo install -D -m 755 display/pb626-rdp "$pkg/usr/libexec/pb626/rdp"
sudo install -D -m 755 display/pb626-rdp-auth "$pkg/usr/libexec/pb626/rdp-auth"
sudo install -m 644 display/pb626-rdp-password.c "$build/tmp/pb626-rdp-password.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-rdp-password.c -lcrypt -o /tmp/pb626-rdp-password
sudo install -D -m 755 "$build/tmp/pb626-rdp-password" "$pkg/usr/libexec/pb626/rdp-password"
sudo install -D -m 644 display/pb626-rdp-pam.conf "$pkg/usr/libexec/pb626/rdp-pam.conf"
sudo install -D -m 644 display/pb626-rdp-sesman.ini "$pkg/usr/libexec/pb626/rdp-sesman.ini"
sudo install -D -m 755 display/pb626-rdp-profile "$pkg/usr/libexec/pb626/rdp-profile"
sudo install -D -m 755 display/pb626-remote "$pkg/usr/libexec/pb626/remote"
sudo install -D -m 755 display/pb626-rdp-audit "$pkg/usr/libexec/pb626/rdp-audit"
sudo install -D -m 755 display/pb626-remote-log "$pkg/usr/libexec/pb626/remote-log"
sudo install -D -m 755 display/pb626-fail2ban "$pkg/usr/libexec/pb626/fail2ban"
sudo install -D -m 755 display/pb626-ssh-policy "$pkg/usr/libexec/pb626/ssh-policy"
sudo install -m 644 display/pb626-ssh-disconnect.c "$build/tmp/pb626-ssh-disconnect.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-ssh-disconnect.c -o /tmp/pb626-ssh-disconnect
sudo install -D -m 755 "$build/tmp/pb626-ssh-disconnect" "$pkg/usr/libexec/pb626/ssh-disconnect"
sudo install -D -m 755 display/pb626-copy "$pkg/usr/libexec/pb626/copy"
sudo install -m 644 display/pb626-rdp-vnc.c "$build/tmp/pb626-rdp-vnc.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-rdp-vnc.c -lX11 -o /tmp/pb626-rdp-vnc
sudo install -D -m 755 "$build/tmp/pb626-rdp-vnc" "$pkg/usr/libexec/pb626/rdp-vnc"
sudo install -d "$pkg/etc/systemd/system"
sudo ln -s /dev/null "$pkg/etc/systemd/system/umtp-responder.service"
sudo install -D -m 755 diagnostics/pb626-diagnostics "$pkg/usr/sbin/pb626-diagnostics"
sudo install -D -m 755 diagnostics/pb626-soak "$pkg/usr/libexec/pb626/diagnostics/pb626-soak"
sudo install -D -m 755 diagnostics/pb626-suspend-test "$pkg/usr/libexec/pb626/diagnostics/pb626-suspend-test"
sudo install -m 644 BT0-uncaged/read-resume-diagnostic.c "$build/tmp/pb626-resume-status.c"
in_build cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-resume-status.c -o /tmp/pb626-resume-status
sudo install -D -m 755 "$build/tmp/pb626-resume-status" "$pkg/usr/sbin/pb626-resume-status"
sudo install -m 644 boot/debian/pb626-wifi-profile.c "$build/tmp/pb626-wifi-profile.c"
in_build /bin/sh -ec 'cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror /tmp/pb626-wifi-profile.c $(pkg-config --cflags --libs gio-2.0) -lnftables -o /tmp/pb626-wifi-profile'
in_build /tmp/pb626-wifi-profile --self-test
sudo install -D -m 755 "$build/tmp/pb626-wifi-profile" "$pkg/usr/libexec/pb626/wifi-profile"
sudo install -m 644 boot/debian/pb626-power-policy.c "$build/tmp/pb626-power-policy.c"
sudo install -m 644 display/kaarne/{pb626-battery-sample.h,pb626-fuel-gauge.h} "$build/tmp/"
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
sudo install -D -m 755 diagnostics/inspect-live.sh "$pkg/usr/libexec/pb626/diagnostics/inspect-live.sh"
sudo install -D -m 755 diagnostics/probe-device.sh "$pkg/usr/libexec/pb626/diagnostics/probe-device.sh"
sudo install -m 755 display/pb626-open-document "$pkg/usr/bin/"
sudo install -D -m 755 display/pb626-session-event "$pkg/usr/libexec/pb626/session-event"
sudo install -D -m 755 display/pb626-desktop "$pkg/usr/bin/pb626-desktop"
sudo install -D -m 755 display/pb626-tether-provider "$pkg/usr/libexec/pb626/tether-provider"
sudo install -D -m 755 display/pb626-storage-provider "$pkg/usr/libexec/pb626/storage-provider"
sudo install -D -m 755 display/pb626-desktop-platform "$pkg/usr/libexec/pb626/desktop-platform"
sudo install -D -m 755 display/pb626-kaarne-wm "$pkg/usr/libexec/pb626/kaarne-wm"
sudo install -d "$pkg/usr/share/icons/hicolor/scalable/apps"
sudo install -m 644 display/native/icons/*.svg "$pkg/usr/share/icons/hicolor/scalable/apps/"
sudo install -D -m 755 display/pb626-xsession "$pkg/usr/bin/pb626-xsession"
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
move_payload "$matchbox_pkg" usr/share/themes/PB626

# dpkg owns all project executables and units; hardware-specific config
# is applied as local administrator policy below, not by overwriting
# package-owned executables. The .deb is also emitted for local upgrades.
sudo install -d "$pkg/DEBIAN"
sudo install -d "$pkg/usr/lib/pb626"
printf '%s\n' "$version" | sudo tee "$pkg/usr/lib/pb626/runtime-version" >/dev/null
sudo tee "$pkg/DEBIAN/control" >/dev/null <<CONTROL
Package: pb626-runtime
Version: $version
Architecture: armhf
Maintainer: BlackF1re <55582873+BlackF1re@users.noreply.github.com>
Depends: libc6, bash, dosfstools, exfatprogs, e2fsprogs, evtest, iputils-ping, systemd, dbus, opendoas, util-linux, xinit, xauth, x11-xserver-utils, x11-xkb-utils, x11-utils, xinput, xserver-xorg-core, xserver-xorg-video-dummy, xserver-xorg-input-evdev, libx11-6, libxext6, libxtst6, libxdamage1, libxfixes3, libxrandr2, libxi6, x11-apps, lxterminal, iwd, iw, libglib2.0-0t64, rfkill, dnsmasq-base, umtp-responder, nftables, libnftables1, iproute2, util-linux-extra, xrdp (>= 0.10.7), x11vnc, libpam-modules, openssl, openssh-server, fail2ban, python3-systemd, xclip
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
sudo install -d "$pkg/usr/share/doc/pb626-runtime"
sudo install -m 644 LICENSE "$pkg/usr/share/doc/pb626-runtime/copyright"
# Use the same metadata generator for every project package.
sudo bash scripts/build/debian-package-metadata.sh "$pkg" usr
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
    sudo bash scripts/build/debian-package-metadata.sh "$dir" usr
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
kaarne_rev=$(cat "$repo/scripts/build/kaarne-revision")
[[ "$kaarne_rev" =~ ^[0-9a-f]{40}$ ]]
# Cache the tested desktop build tree separately from the firmware image.
# Installed-package and X11 regressions below still run on every image build.
kaarne_cache=$(realpath -m "${5:-$work/kaarne-cache}")
if [ -f "$kaarne_cache/SHA256SUMS" ]; then
    (cd "$kaarne_cache" && sha256sum -c SHA256SUMS)
    sudo tar --numeric-owner -xzf "$kaarne_cache/kaarne.tar.gz" -C "$build/tmp"
    echo 'Reused verified Kaarne build'
else
    bash scripts/build/build-kaarne-native.sh "$build"
    mkdir -p "$kaarne_cache"
    sudo tar --numeric-owner -C "$build/tmp" -czf "$kaarne_cache/kaarne.tar.gz" kaarne
    sudo chown "$(id -u):$(id -g)" "$kaarne_cache/kaarne.tar.gz"
    (cd "$kaarne_cache" && sha256sum kaarne.tar.gz >SHA256SUMS)
fi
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
sudo install -m 644 tests/test-hid-replay.sh "$build/tmp/pb626-test-hid-replay.sh"
in_build timeout 10 sh /tmp/pb626-test-hid-replay.sh /usr/libexec/pb626/hid-ui
in_x11_test /usr/libexec/pb626/hid-ui --layout-test
PB626_TEST_SCREEN=1024x760 in_x11_test /usr/libexec/pb626/hid-ui --layout-test
# Audit all real compiled PB626 settings forms using the same source-level
# X11 fixture as Kaarne, including both display orientations. No test binaries
# or build dependencies are installed into the reader rootfs.
in_build /bin/bash -euc 'cd /tmp/kaarne
  cc -D_GNU_SOURCE -Iinclude -Isrc -Itests -O2 -DKAARNE_HELPER=\"/usr/libexec/kaarne/desktop\" -DKAARNE_WIFI_HELPER=\"/usr/libexec/kaarne/wifi\" -DLOCALEDIR=\"/usr/share/locale\" \
    $(pkg-config --cflags x11 xft fontconfig xext xtst xrender libnl-genl-3.0 gio-2.0) \
    tests/export-shell.c src/catalog.c src/config.c src/battery.c src/settings-provider.c \
    src/canvas.c src/controls.c src/input.c tests/export-trace.c src/visual.c \
    $(pkg-config --libs x11 xft fontconfig xext xtst xrender libnl-genl-3.0 gio-2.0) -o build/audit-compiled
  /usr/libexec/kaarne/desktop banner-gray /usr/share/kaarne/banner.svg > build/banner-test
  test "$(wc -c < build/banner-test)" -eq 46080'
in_build timeout 15 /tmp/kaarne/build/audit-compiled --audit-jobs
in_x11_test /tmp/kaarne/build/audit-compiled --audit-compiled
# Xvfb uses the same authenticated runner for the rotated work area.
PB626_TEST_SCREEN=1024x760 in_x11_test /tmp/kaarne/build/audit-compiled --audit-compiled
# Actual rendered fixture screens; never part of the device payload.
sudo mkdir -p "$build/tmp/pb626-review/"{portrait,landscape}
in_x11_test /tmp/kaarne/build/audit-compiled --snapshots /tmp/pb626-review/portrait
PB626_TEST_SCREEN=1024x760 in_x11_test /tmp/kaarne/build/audit-compiled --snapshots /tmp/pb626-review/landscape
in_x11_test python3 /tmp/kaarne/tests/docks.py /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager
sudo install -m 644 tests/check-app-lists-toggle.py "$build/tmp/pb626-check-app-lists-toggle.py"
sudo install -m 644 display/reader-buttons.conf "$build/tmp/pb626-reader-buttons.conf"
in_x11_test python3 /tmp/pb626-check-app-lists-toggle.py /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager /tmp/pb626-reader-buttons.conf
in_x11_test dbus-run-session -- \
    python3 /tmp/kaarne/tests/keyboard.py /usr/bin/kaarne-keyboard /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager
sudo install -m 644 tests/test-app-osk.py "$build/tmp/pb626-test-app-osk.py"
in_x11_test dbus-run-session -- \
    python3 /tmp/pb626-test-app-osk.py /usr/bin/kaarne-keyboard /tmp/pb626-build/wm-install/usr/bin/matchbox-window-manager mousepad lxterminal
sudo install -m 644 "${kaarne_debs[0]}" "$work/kaarne.deb"
sudo install -m 644 "$work/kaarne.deb" "$root/tmp/kaarne.deb"
in_root dpkg -i /tmp/kaarne.deb
sudo rm "$root/tmp/kaarne.deb"

# Upstream Debian/X11 armhf package. Its Debian dependencies are in the base.
koreader_cache=$(realpath -m "${6:-$work/koreader-cache}")
if [ -f "$koreader_cache/SHA256SUMS" ]; then
    (cd "$koreader_cache" && sha256sum -c SHA256SUMS)
    echo 'Reused verified KOReader package'
else
    mkdir -p "$koreader_cache"
    bash scripts/build/build-koreader-package.sh "$koreader_cache/koreader-pb626.deb"
    (cd "$koreader_cache" && sha256sum koreader-pb626.deb >SHA256SUMS)
fi
cp "$koreader_cache/koreader-pb626.deb" "$work/koreader-pb626.deb"
test "$(dpkg-deb -f "$work/koreader-pb626.deb" Package)" = koreader
test "$(dpkg-deb -f "$work/koreader-pb626.deb" Architecture)" = armhf
sudo install -m 644 "$work/koreader-pb626.deb" "$build/tmp/koreader-pb626.deb"
in_build dpkg -i /tmp/koreader-pb626.deb
sudo install -m 644 tests/test-koreader-x11.lua "$build/tmp/pb626-test-koreader-x11.lua"
in_x11_test timeout 45 env -u SDL_APP_ID SDL_VIDEO_DRIVER=x11 SDL_RENDER_DRIVER=software \
    sh -ec 'cd /usr/lib/koreader; ./luajit /tmp/pb626-test-koreader-x11.lua'
sudo install -m 644 "$work/koreader-pb626.deb" "$root/tmp/koreader-pb626.deb"
in_root dpkg -i /tmp/koreader-pb626.deb
sudo rm "$root/tmp/koreader-pb626.deb"
# Image policy, not a dependency of pb626-runtime. Replace both files to select another DE.
sudo install -D -m 644 display/matchbox/pb626-editor.desktop "$root/usr/local/share/applications/mousepad.desktop"
sudo install -D -m 755 display/pb626-kaarne-session "$root/etc/pb626/session"
sudo install -D -m 755 display/pb626-kaarne-session-event "$root/etc/pb626/session-event"
sudo install -D -m 755 display/pb626-connectivity "$root/etc/pb626/connectivity"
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
for module in ehci_platform ohci_platform rtl8xxxu; do
    in_root modprobe --set-version "$release" --show-depends "$module"
done
in_root test -s /lib/firmware/rtlwifi/rtl8188eufw.bin
# This kernel trusts the upstream wireless-regdb signing keys.
in_root update-alternatives --set regulatory.db /lib/firmware/regulatory.db-upstream
in_root test -s /lib/firmware/regulatory.db
in_root test -s /lib/firmware/regulatory.db.p7s
# Factory waveform remains owner-supplied at offline installation.
# Trixie uses /etc/locale.conf; /etc/default/locale is a compatibility
# symlink and must never be overwritten from outside the chroot.
sudo cp -r boot/debian/rootfs/etc/. "$root/etc/"
in_root grep -qx "LANG=C.UTF-8" /etc/locale.conf
in_root grep -qx "LANG=C.UTF-8" /etc/default/locale
printf '%s\n' 'en_US.UTF-8 UTF-8' 'ru_RU.UTF-8 UTF-8' | sudo tee "$root/etc/locale.gen" >/dev/null
in_root locale-gen
sudo install -m 600 boot/native/doas.conf "$root/etc/doas.conf"
sudo install -m 644 boot/native/fstab "$root/etc/fstab"
sudo install -m 600 boot/native/sshd_config "$root/etc/ssh/sshd_config"
sudo install -m 644 boot/native/pb626-ssh-policy.conf "$root/etc/ssh/pb626-policy.conf"
sudo install -D -m 644 display/gtkrc "$root/etc/gtk-2.0/gtkrc"
for v in 3 4; do sudo install -D -m 644 display/gtk-settings.ini "$root/etc/gtk-$v.0/settings.ini"; done
printf 'pb626\n' | sudo tee "$root/etc/hostname" >/dev/null
printf '127.0.0.1 localhost pb626\n::1 localhost\n' | sudo tee "$root/etc/hosts" >/dev/null
printf 'pb626-native-debian13-armhf-v1\n' | sudo tee "$root/etc/pb626-image-id" >/dev/null
printf '%s\n' "$content_commit" | sudo tee "$root/etc/pb626-build-commit" >/dev/null
sudo install -D -m 644 boot/debian/sensors-pb626.conf "$root/etc/sensors.d/pb626.conf"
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
sudo install -m 644 -o 1000 -g 1000 display/gtk4.css "$root/home/reader/.config/gtk-4.0/gtk.css"
sudo install -D -m 600 -o 1000 -g 1000 display/lxterminal.conf "$root/home/reader/.config/lxterminal/lxterminal.conf"
sudo chown 1000:1000 "$root/home/reader/.config/lxterminal"
# LXTerminal starts an interactive non-login Bash; profile.d alone is insufficient.
printf '\n# PB626 local graphical terminal defaults\n[ ! -r /etc/profile.d/pb626-no-color.sh ] || . /etc/profile.d/pb626-no-color.sh\n' | sudo tee -a "$root/home/reader/.bashrc" >/dev/null
sudo chown 1000:1000 "$root/home/reader/.bashrc"
sudo install -d -m 700 "$root/var/lib/pb626"
sudo install -d "$root/var/log/journal"

# Offline systemctl changes unit links, never runs a daemon in the chroot.
ctl() { sudo systemctl --root="$root" "$@"; }
ctl set-default pb626-boot.target
# Remove old early links before enabling the late normal-boot units.
ctl disable ssh.socket pb626-battery.timer
# The local ssh.socket replaces the vendor's explicit early ordering.
test -f "$root/etc/systemd/system/ssh.socket"
ctl enable pb626-board.service pb626-desktop.service pb626-usb.service pb626-battery.timer pb626-final-frame.service pb626-reboot-marker.service pb626-suspend-test-recover.service \
  systemd-resolved.service systemd-timesyncd.service pb626-remote-boot.service
# iwd starts on demand; user can enable it persistently from Settings.
# D-Bus activation is permitted for the normal iwd clients.
for unit in iwd.service ssh.service nftables.service \
  apt-daily.timer apt-daily-upgrade.timer man-db.timer e2scrub_all.timer e2scrub_reap.service \
  systemd-networkd.service \
  systemd-networkd.socket systemd-networkd-wait-online.service getty@tty1.service; do
  if ctl is-enabled "$unit" >/dev/null 2>&1; then ctl disable "$unit"; fi
done
ctl disable xrdp.service xrdp-sesman.service fail2ban.service
ctl mask xrdp.service xrdp-sesman.service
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
# metadata rather than accidentally resolving host paths. The package check
# is a test-only helper, not part of the installed payload.
sudo install -m 755 tests/check-installed-packages.sh "$root/tmp/pb626-check-installed-packages"
in_root /tmp/pb626-check-installed-packages
sudo rm "$root/tmp/pb626-check-installed-packages"
in_root grep -Fxq "$version" /usr/lib/pb626/runtime-version
for package in pb626-runtime pb626-settings pb626-x11-clients; do
    test "$(in_root dpkg-query -W -f='${Version}' "$package")" = "$version"
done
in_root /bin/bash -euo pipefail -c '
  test "$(dpkg --print-architecture)" = armhf
  test -s /var/lib/dpkg/info/pb626-runtime.md5sums
  apt-get -o Dir::Cache::pkgcache="" -o Dir::Cache::srcpkgcache="" check
  test -x /sbin/init
  test "$(readlink -f /sbin/init)" = /usr/lib/systemd/systemd
  test "$(id -u reader)" = 1000
  id -nG reader | grep -qw netdev
  css="/home/reader/.config/gtk-4.0/gtk.css"
  test -s "$css"
  test "$(stat -c "%u:%g" "$css")" = 1000:1000
  test ! -e /home/reader/.config/gtk-3.0/gtk.css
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
  sh -n /usr/bin/pb626-xsession
  sh -n /usr/sbin/pb626-device-ctl
  sh -n /usr/libexec/pb626/button-actions/control
  /usr/libexec/pb626/desktop-platform discover | grep -E "^operations[[:space:]].*locale"
  if /usr/libexec/pb626/button-actions/control button-action sys-unknown ||
     /usr/libexec/pb626/button-actions/control button-action sys-../control ||
     /usr/libexec/pb626/button-actions/control operation final-frame; then
    exit 1
  fi
  sh -n /usr/sbin/pb626-diagnostics
  sh -n /usr/libexec/pb626/diagnostics/pb626-soak
  /usr/sbin/pb626-diagnostics --probe --help
  /usr/sbin/pb626-diagnostics --qualify-suspend --help
  for old in pb626-profile-memory inspect-pb626 probe-pb626 pb626-soak pb626-suspend-test; do
    test ! -e "/usr/sbin/$old"
  done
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
  for exe in iwctl systemctl systemd-run mupdf koreader ncdu lxterminal mousepad kaarne kaarne-session xrestop xinput; do command -v "$exe"; done
  test -s /usr/share/icons/hicolor/index.theme
  for id in rocks.koreader.KOReader mousepad pb626-calculator pb626-disk-usage pb626-monitor lxterminal mc; do
    if [ "$(KAARNE_DEBUG_ICONS=1 runuser -u reader -- /usr/libexec/kaarne/desktop icons "$id.desktop" | od -An -tu1 -N1)" -ne 1 ]; then
      echo "Application icon failed to load: $id" >&2
      exit 1
    fi
  done
  test "$(tput -T pb626-mono colors || :)" = -1
  env -u SSH_CONNECTION -u SSH_TTY DISPLAY=:0 TERM=xterm-256color COLORTERM=truecolor sh -ec '\''. /etc/profile.d/pb626-no-color.sh; test "$TERM" = pb626-mono; test "$NO_COLOR" = 1; test -z "${COLORTERM:-}"'\''
  env DISPLAY=:0 SSH_CONNECTION=test TERM=xterm-256color sh -ec '\''. /etc/profile.d/pb626-no-color.sh; test "$TERM" = xterm-256color'\''
  for unexpected in apk gcc nedit xterm matchbox-desktop matchbox-panel matchbox-keyboard pb626-taskbar iwgtk xidle pb626-device-settings pb626-display-settings pb626-usb-settings pb626-battery-settings pb626-applications-settings kaarne-system-settings kaarne-wifi-settings kaarne-poweroff-picker; do
    if command -v "$unexpected" >/dev/null; then
      echo "Unexpected executable in Debian rootfs: $unexpected" >&2
      exit 1
    fi
  done
  test -x /usr/bin/dbus-run-session
  /usr/libexec/pb626-charge --self-test
  /usr/libexec/pb626/power-policy --self-test
  /usr/libexec/pb626/rotate-screen --self-test
  # Resolve the actual installed boot, normal/charge, suspend and shutdown
  # dependency transactions with target systemd and enabled-unit symlinks.
  # An optional job dropped to break a cycle is also a failed check.
  graph_log=$(mktemp /tmp/pb626-unit-graph.XXXXXX)
  graph_rc=0
  LC_ALL=C systemd-analyze --man=no --generators=no --recursive-errors=one verify \
    default.target multi-user.target sleep.target suspend.target poweroff.target reboot.target \
    pb626-boot.target pb626-boot-select.service pb626-charge.target pb626-charge.service pb626-charge-fallback.service pb626-reboot-marker.service \
    pb626.slice pb626-desktop.service pb626-board.service pb626-usb.service pb626-usb-tether.service pb626-usb-mtp.service pb626-sd@mmcblk0p1.service \
    pb626-battery.service pb626-battery.timer pb626-battery-event.timer pb626-battery-confirm.timer \
    pb626-scheduled-poweroff.timer pb626-scheduled-poweroff.service iwd.service \
    pb626-battery-warning.service pb626-final-frame.service pb626-sleep.service pb626-suspend-test-recover.service \
    systemd-suspend.service systemd-journald.service systemd-resolved.service systemd-timesyncd.service \
    serial-getty@ttyGS0.service pb626-ssh-guard.service ssh.service ssh.socket pb626-rdp.service pb626-rdp-revoke.path pb626-rdp-revoke.service pb626-rdp-hostname.path pb626-rdp-hostname.service pb626-remote-boot.service pb626-remote-reconcile.service pb626-remote-reconcile.timer \
    >"$graph_log" 2>&1 || graph_rc=$?
  cat "$graph_log"
  if [ "$graph_rc" -ne 0 ] ||
     grep -Ei "ordering cycle|deleted to break.*cycle|cyclic order" "$graph_log"; then
    rm -f "$graph_log"
    exit 1
  fi
  rm -f "$graph_log"
  echo "Installed boot/suspend/shutdown unit graph: OK"
  udevadm verify /usr/lib/udev/rules.d/*-pb626-*.rules
  command -v fsck.fat
  command -v fsck.exfat
'
test "$(ctl get-default)" = pb626-boot.target
for unit in pb626-board.service pb626-desktop.service pb626-usb.service pb626-battery.timer systemd-resolved.service pb626-reboot-marker.service pb626-suspend-test-recover.service pb626-remote-boot.service; do
  test "$(ctl is-enabled "$unit")" = enabled
done
for unit in pb626-battery.timer; do
  test -L "$root/etc/systemd/system/multi-user.target.wants/$unit"
  for dir in etc usr/lib; do
    test ! -L "$root/$dir/systemd/system/sockets.target.wants/$unit"
    test ! -L "$root/$dir/systemd/system/timers.target.wants/$unit"
  done
done
for unit in iwd.service ssh.service ssh.socket man-db.timer e2scrub_all.timer e2scrub_reap.service; do
  test "$(ctl is-enabled "$unit" || :)" = disabled
done
test "$(ctl is-enabled tmp.mount || :)" = masked
for unit in xrdp.service xrdp-sesman.service; do test "$(ctl is-enabled "$unit" || :)" = masked; done
for unit in pb626-rdp.service pb626-rdp-revoke.path pb626-rdp-revoke.service pb626-rdp-hostname.path pb626-rdp-hostname.service pb626-remote-reconcile.service pb626-remote-reconcile.timer; do test "$(ctl is-enabled "$unit" || :)" = static; done
test ! -e "$root/usr/bin/qemu-arm-static"
in_root test ! -e /usr/libexec/pb626/settings-provider
in_root test ! -e /usr/share/pb626/kaarne-settings.tsv
in_root test ! -e /usr/share/kaarne/providers.d/pb626.conf
in_root test ! -e /usr/share/kaarne/builtin-settings.tsv
in_root sh -c 'kaarne --features | grep -Fxq monolithic-settings-v1'
in_root /usr/libexec/kaarne/settings-backend --pb626-self-test
about=$(in_root /usr/libexec/kaarne/settings-backend settings-read kaarne.about)
grep -Fxq "$(printf 'value\tbuild\t%s' "${content_commit:0:12}")" <<<"$about"
grep -Fxq "$(printf 'value\truntime-version\t%s' "$version")" <<<"$about"
sudo install -m 644 tests/test-font-settings.sh "$root/tmp/pb626-test-font-settings"
in_root runuser -u reader -- sh /tmp/pb626-test-font-settings /usr/libexec/kaarne/settings-backend
sudo rm "$root/tmp/pb626-test-font-settings"
in_root grep -Fxq "$content_commit" /etc/pb626-build-commit
for dir in misc 75dpi; do in_root test -s "/usr/share/fonts/X11/$dir/fonts.dir"; done

grep -Fxq 'MemorySleepMode=' "$root/etc/systemd/sleep.conf.d/60-pb626.conf"
mkdir -p "$out"
in_root dpkg-query -W -f='${Package}\t${Version}\n' | LC_ALL=C sort > "$out/DEBIAN-PACKAGES.txt"
mkdir -p "$out/review"
sudo cp -r "$build/tmp/pb626-review/." "$out/review/"
sudo chown -R "$(id -u):$(id -g)" "$out/review"
python3 - "$out/review" <<'PY'
from pathlib import Path
from PIL import Image
import sys

for p in Path(sys.argv[1]).rglob("*.pgm"):
    with Image.open(p) as im:
        im.save(p.with_suffix(".png"), optimize=True)
    p.unlink()
PY
# Review exact installed sizes and hard dependency relations. No APT mutation.
printf 'package\tversion\tinstalled_kib\tpriority\tessential\tpre-depends\tdepends\n' > "$out/review/packages.tsv"
in_root dpkg-query -W -f='${binary:Package}\t${Version}\t${Installed-Size}\t${Priority}\t${Essential}\t${Pre-Depends}\t${Depends}\n' | LC_ALL=C sort >> "$out/review/packages.tsv"
in_root apt-mark showmanual | LC_ALL=C sort > "$out/review/manual-packages.txt"
in_root env LC_ALL=C apt-get -s autoremove > "$out/review/autoremove.txt"
printf '%s\n' "$content_commit" > "$out/review/BUILD-COMMIT"

# Inventory names, types, modes, ownership and symlink targets without
# rereading file contents. The existing rootfs archive hash covers bytes.
sudo python3 scripts/build/rootfs-inventory.py --tree "$root" | gzip -n > "$out/pb626-rootfs-payload.jsonl.gz"
sudo tar --numeric-owner -C "$root" -czf "$out/pb626-native-rootfs.tar.gz" .
bash "$repo/scripts/build/build-direct-image.sh" "$root" "$out"
for package in pb626-runtime pb626-settings pb626-x11-clients; do
    sudo install -m 644 "$work/$package.deb" "$out/${package}_armhf.deb"
done
sudo install -m 644 "$work/kaarne.deb" "$out/kaarne_armhf.deb"
printf '%s\n' "$kaarne_rev" > "$out/KAARNE-REVISION"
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
printf '%s\n' "$content_commit" > "$out/BUILD-COMMIT"
cp "$out/BUILD-COMMIT" "$out/CONTENT-BUILD-COMMIT"
(cd "$out" && sha256sum pb626-* kaarne_armhf.deb KAARNE-REVISION KERNELRELEASE KERNEL-SOURCE.txt BUILD-COMMIT CONTENT-BUILD-COMMIT raw-linux.img DEBIAN-PACKAGES.txt > SHA256SUMS)
echo "Debian 13 armhf rootfs (on eMMC): $(sudo du -sm "$root" | cut -f1) MiB"
