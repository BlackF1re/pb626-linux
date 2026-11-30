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
for tool in mmdebstrap clang ld.lld fdtget depmod tic git python3; do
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
    bash scripts/compile-debian-native.sh "$build" "$kernel" "$work"
    mkdir -p "$compiled_cache"
    sudo tar --numeric-owner -C "$build/tmp/pb626-build" -czf "$compiled_cache/compiled.tar.gz" \
        pb626-epd pb626-x11-epd pb626-charge pb626-charge-init pb626-charge-epd pb626-taskbar \
        xserver-xorg-video-dummy-0.4.0/src/.libs/dummy_drv.so \
        xserver-xorg-video-dummy-0.4.0/debian/copyright \
        xserver-xorg-video-dummy-0.4.0/COPYING \
        wm-install/usr/bin/matchbox-window-manager \
        keyboard-install/usr/bin/matchbox-keyboard \
        panel-install/usr/bin/matchbox-panel panel-install/usr/bin/mb-applet-battery
    sudo chown "$(id -u):$(id -g)" "$compiled_cache/compiled.tar.gz"
    (cd "$compiled_cache" && sha256sum compiled.tar.gz >SHA256SUMS)
fi
built="$build/tmp/pb626-build"
sudo install -m 755 "$built"/{pb626-epd,pb626-x11-epd,pb626-taskbar} "$pkg/usr/bin/"
sudo install -D -m 755 "$built/pb626-charge" "$pkg/usr/libexec/pb626-charge"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/src/.libs/dummy_drv.so" "$pkg/usr/lib/pb626/xorg/drivers/dummy_drv.so"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/debian/copyright" "$pkg/usr/share/doc/pb626-runtime/xorg-dummy-copyright"
sudo install -D -m 644 "$built/xserver-xorg-video-dummy-0.4.0/COPYING" "$pkg/usr/share/doc/pb626-runtime/xorg-dummy-COPYING"
sudo install -m 755 "$built/wm-install/usr/bin/matchbox-window-manager" \
  "$built/keyboard-install/usr/bin/matchbox-keyboard" \
  "$built/panel-install/usr/bin/matchbox-panel" \
  "$built/panel-install/usr/bin/mb-applet-battery" "$pkg/usr/libexec/pb626/bin/"
# Keep the exact patched client binaries in a private PATH; Debian owns its
# normal Matchbox packages, data, libraries and unaffected applets.
sudo cp -a boot/debian/rootfs/usr/. "$pkg/usr/"
sudo install -D -m 755 boot/debian/pb626-admin "$pkg/usr/sbin/pb626-admin"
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
sudo install -D -m 755 diagnostics/pb626-suspend-test "$pkg/usr/sbin/pb626-suspend-test"
sudo install -D -m 755 BT0-uncaged/read-resume-diagnostic.py "$pkg/usr/sbin/pb626-resume-status"
sudo install -m 644 diagnostics/pb626-diag-clock.c "$build/tmp/pb626-diag-clock.c"
in_build cc -O2 -Wall -Wextra -Werror /tmp/pb626-diag-clock.c -o /tmp/pb626-diag-clock
in_build /tmp/pb626-diag-clock resolution
sudo install -D -m 755 "$build/tmp/pb626-diag-clock" "$pkg/usr/sbin/pb626-diag-clock"
sudo install -D -m 755 scripts/inspect-live.sh "$pkg/usr/sbin/inspect-pb626"
sudo install -D -m 755 scripts/probe-device.sh "$pkg/usr/sbin/probe-pb626"
sudo install -m 755 display/pb626-open-document display/pb626-shutdown-picker "$pkg/usr/bin/"
sed '1s|^#!/bin/sh$|#!/bin/bash|' display/pb626-desktop | sudo tee "$pkg/usr/bin/pb626-desktop" >/dev/null
sudo chmod 755 "$pkg/usr/bin/pb626-desktop"
sudo install -m 755 display/pb626-debian-settings "$pkg/usr/bin/pb626-control-center"
sudo install -m 755 display/pb626-display-settings "$pkg/usr/bin/pb626-display-settings"
sudo install -D -m 644 display/pb626-settings-ui.tcl "$pkg/usr/share/pb626/settings-ui.tcl"
sudo install -D -m 755 display/pb626-desktop-platform "$pkg/usr/libexec/pb626/desktop-platform"
sudo install -D -m 755 display/pb626-desktop-keyboard "$pkg/usr/libexec/pb626/desktop-keyboard"
sudo install -D -m 644 display/native/pb626-settings.xpm "$pkg/usr/share/pixmaps/pb626-settings.xpm"
# Debian /bin/sh is dash; the existing X11 session uses wait -n.
sed '1s|^#!/bin/sh$|#!/bin/bash|' display/pb626-xsession | sudo tee "$pkg/usr/bin/pb626-xsession" >/dev/null
sudo chmod 755 "$pkg/usr/bin/pb626-xsession"
sed '1s|^#!/bin/sh$|#!/bin/bash|' display/pb626-matchbox-session | sudo tee "$pkg/usr/bin/pb626-matchbox-session" >/dev/null
sudo chmod 755 "$pkg/usr/bin/pb626-matchbox-session"
sudo install -D -m 644 display/xorg-debian.conf "$pkg/etc/pb626/xorg.conf"
sudo install -D -m 644 display/matchbox/keyboard.desktop "$pkg/etc/pb626/keyboard.desktop"
sudo install -D -m 644 display/matchbox/Xresources "$pkg/etc/X11/pb626.Xresources"
sudo install -D -m 644 display/keyboard-us.xml "$pkg/usr/share/pb626/matchbox-keyboard/keyboard-us.xml"
sudo install -D -m 644 display/eink-fonts.conf "$pkg/etc/fonts/conf.d/99-pb626-eink.conf"
sudo install -D -m 644 display/no-color.sh "$pkg/etc/profile.d/pb626-no-color.sh"
sudo install -d "$pkg/usr/share/themes/PB626/matchbox" "$pkg/usr/share/applications"
sudo install -m 644 display/matchbox/PB626/* "$pkg/usr/share/themes/PB626/matchbox/"
python3 scripts/build-matchbox-themes.py "$work/themes"
for height in 32 48 56 64; do
    sudo install -d "$pkg/usr/share/themes/PB626-$height/matchbox"
    sudo install -m 644 "$work/themes/PB626-$height/matchbox/"* "$pkg/usr/share/themes/PB626-$height/matchbox/"
done
sudo install -m 644 display/matchbox/{pb626-calculator,pb626-editor,pb626-files}.desktop "$pkg/usr/share/applications/"
sudo install -m 644 display/native/*.desktop "$pkg/usr/share/applications/"
sudo install -m 644 display/matchbox/htop.desktop "$pkg/usr/share/applications/pb626-monitor.desktop"
sudo tic -x -o "$pkg/etc/terminfo" display/matchbox/pb626-mono.terminfo

# Optional packages use the same build revision but are not dependencies
# of the hardware runtime. The stock image explicitly installs its profile.
profile="$work/profile"
ui="$work/renderer-ui"
legacy_ui="$work/legacy-ui"
move_payload() {
    local target=$1 path
    shift
    for path in "$@"; do
        sudo install -d "$target/$(dirname "$path")"
        sudo mv "$pkg/$path" "$target/$path"
    done
}
move_payload "$profile" \
    usr/bin/pb626-matchbox-session usr/bin/pb626-taskbar usr/libexec/pb626/bin \
    usr/libexec/pb626/desktop-keyboard etc/pb626/keyboard.desktop etc/X11/pb626.Xresources \
    usr/share/pb626/matchbox-keyboard usr/share/themes/PB626 \
    usr/share/themes/PB626-32 usr/share/themes/PB626-48 usr/share/themes/PB626-56 usr/share/themes/PB626-64 \
    usr/share/applications/pb626-calculator.desktop usr/share/applications/pb626-editor.desktop \
    usr/share/applications/pb626-files.desktop usr/share/applications/pb626-monitor.desktop
move_payload "$ui" usr/bin/pb626-display-settings usr/share/pb626/settings-ui.tcl \
    usr/share/pixmaps/pb626-settings.xpm usr/share/applications/pb626-display-settings.desktop
move_payload "$legacy_ui" usr/bin/pb626-control-center usr/bin/pb626-open-document usr/bin/pb626-shutdown-picker \
    usr/share/applications/pb626-control-center.desktop usr/share/applications/pb626-documents.desktop \
    usr/share/applications/pb626-wifi.desktop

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
Depends: libc6, bash, evtest, iputils-ping, systemd, dbus, opendoas, util-linux, xinit, xauth, x11-xserver-utils, x11-utils, xinput, xserver-xorg-core, xserver-xorg-video-dummy, xserver-xorg-input-evdev, libx11-6, libxext6, libxtst6, libxdamage1, libxfixes3, libxrandr2, iwd, rfkill, dnsmasq-base, umtp-responder, nftables, iproute2, util-linux-extra
Description: PocketBook 626 hardware runtime and X11 scanout
 Includes the scanout worker, X11 bridge and board-specific systemd services.
 Uses the paired PB626 kernel and DTB; does not require a desktop environment.
CONTROL
sudo tee "$pkg/DEBIAN/postinst" >/dev/null <<'POSTINST'
#!/bin/sh
set -e
# Upgrade from the monolithic package: restore Debian's stock keyboard.
# The optional Matchbox profile uses only its private PATH.
if [ "$1" = configure ] &&
   [ "$(dpkg-divert --listpackage /usr/bin/matchbox-keyboard)" = pb626-runtime ]; then
    if [ "$(readlink /usr/bin/matchbox-keyboard || :)" = /usr/libexec/pb626/bin/matchbox-keyboard ]; then
        rm /usr/bin/matchbox-keyboard
    fi
    dpkg-divert --package pb626-runtime --remove --rename --divert /usr/bin/matchbox-keyboard.distrib /usr/bin/matchbox-keyboard
fi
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
build_optional() {
    local staging=$1 name=$2 depends=$3 description=$4
    sudo install -d "$staging/DEBIAN" "$staging/usr/share/doc/$name"
    sudo install -m 644 LICENSE "$staging/usr/share/doc/$name/copyright"
    sudo tee "$staging/DEBIAN/control" >/dev/null <<CONTROL
Package: $name
Version: $version
Architecture: armhf
Maintainer: BlackF1re <55582873+BlackF1re@users.noreply.github.com>
Depends: $depends
Replaces: pb626-runtime (<< 0.2)
Description: $description
CONTROL
    if [ -d "$staging/etc" ]; then
        (cd "$staging" && sudo find etc -type f -printf '/%p\n' | LC_ALL=C sort) | sudo tee "$staging/DEBIAN/conffiles" >/dev/null
    fi
    (cd "$staging" && sudo find usr -type f -print0 | LC_ALL=C sort -z | sudo xargs -0 -r md5sum) |
        sudo tee "$staging/DEBIAN/md5sums" >/dev/null
    sudo dpkg-deb --root-owner-group --build "$staging" "$work/$name.deb"
}
build_optional "$ui" pb626-display-settings "pb626-runtime (= $version), tk" "PocketBook E Ink renderer settings"
build_optional "$legacy_ui" pb626-legacy-settings "pb626-display-settings (= $version), python3-tk, python3-pil.imagetk, mupdf, xterm, mc, iwgtk" "PocketBook transitional settings and device tools"
build_optional "$profile" pb626-matchbox "pb626-runtime (= $version), pb626-legacy-settings (= $version), matchbox-window-manager, matchbox-desktop, matchbox-keyboard, matchbox-panel, matchbox-common, libmatchbox1, htop, nedit, x11-apps, xidle" "Optional PocketBook Matchbox desktop profile"
packages=(pb626-runtime pb626-display-settings pb626-legacy-settings pb626-matchbox)
for name in "${packages[@]}"; do
    sudo install -m 644 "$work/$name.deb" "$root/tmp/$name.deb"
done
in_root dpkg -i /tmp/pb626-runtime.deb /tmp/pb626-display-settings.deb /tmp/pb626-legacy-settings.deb /tmp/pb626-matchbox.deb
for name in "${packages[@]}"; do sudo rm "$root/tmp/$name.deb"; done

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
sudo install -m 600 boot/native/doas.conf "$root/etc/doas.conf"
sudo install -m 644 boot/native/fstab "$root/etc/fstab"
sudo install -m 600 boot/native/sshd_config "$root/etc/ssh/sshd_config"
sudo install -D -m 644 display/gtkrc "$root/etc/gtk-2.0/gtkrc"
for v in 3 4; do sudo install -D -m 644 display/gtk-settings.ini "$root/etc/gtk-$v.0/settings.ini"; done
# Preserve the current launcher organization where the stock package has
# different defaults. These are local settings, not executable replacements.
sudo install -d "$root/etc/matchbox/vfolders"
sudo install -m 644 display/matchbox/{Root.order,*.directory} "$root/etc/matchbox/vfolders/"
printf 'pb626\n' | sudo tee "$root/etc/hostname" >/dev/null
printf '127.0.0.1 localhost pb626\n::1 localhost\n' | sudo tee "$root/etc/hosts" >/dev/null
printf 'pb626-native-debian13-armhf-v1\n' | sudo tee "$root/etc/pb626-image-id" >/dev/null
sudo ln -snf /usr/share/zoneinfo/UTC "$root/etc/localtime"
printf 'UTC\n' | sudo tee "$root/etc/timezone" >/dev/null
in_root groupadd -f netdev
in_root useradd -m -u 1000 -U -G netdev -s /bin/bash reader
in_root passwd -l reader
in_root passwd -l root
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/"{Books,Documents,Downloads}
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/.config"
sudo install -d -m 755 -o 1000 -g 1000 "$root/home/reader/.config/"gtk-{3,4}.0
sudo install -m 644 -o 1000 -g 1000 display/gtk.css "$root/home/reader/.config/gtk-3.0/gtk.css"
sudo install -m 644 -o 1000 -g 1000 display/gtk4.css "$root/home/reader/.config/gtk-4.0/gtk.css"
sudo install -d -m 700 "$root/var/lib/pb626"
sudo install -d "$root/var/log/journal"

# Offline systemctl changes unit links, never runs a daemon in the chroot.
ctl() { sudo systemctl --root="$root" "$@"; }
ctl set-default pb626-boot.target
ctl enable pb626-board.service pb626-desktop.service pb626-usb.service pb626-battery.timer pb626-poweroff-screen.service pb626-reboot-marker.service pb626-suspend-test-recover.service \
  systemd-resolved.service systemd-timesyncd.service ssh.service
# iwd starts on demand; user can enable it persistently from Settings.
# D-Bus activation is permitted for the normal iwgtk/iwctl clients.
for unit in iwd.service ssh.socket nftables.service \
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
  for package in pb626-runtime pb626-display-settings pb626-legacy-settings pb626-matchbox; do
    dpkg -s "$package" | grep -qx "Status: install ok installed"
  done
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
  test -s /usr/share/pb626/matchbox-keyboard/keyboard-us.xml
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
  test -x /usr/libexec/pb626/bin/matchbox-keyboard
  test -z "$(dpkg-divert --listpackage /usr/bin/matchbox-keyboard)"
  test "$(dpkg-query -S /usr/bin/pb626-display-settings | cut -d: -f1)" = pb626-display-settings
  test "$(dpkg-query -S /usr/bin/pb626-matchbox-session | cut -d: -f1)" = pb626-matchbox
  sh -n /usr/libexec/pb626-usb-tether
  sh -n /usr/libexec/pb626-usb-mtp
  test -x /usr/bin/umtprd
  test "$(readlink /etc/systemd/system/umtp-responder.service)" = /dev/null
  bash -n /usr/bin/pb626-xsession
  sh -n /usr/sbin/pb626-admin
  sh -n /usr/sbin/pb626-diagnostics
  /usr/sbin/pb626-diag-clock resolution
  for exe in /usr/bin/pb626-epd /usr/bin/pb626-x11-epd /usr/bin/pb626-taskbar /usr/libexec/pb626/bin/* /usr/lib/pb626/xorg/drivers/dummy_drv.so; do
    ldd "$exe" > /tmp/pb626-ldd
    cat /tmp/pb626-ldd
    if grep -q "not found" /tmp/pb626-ldd; then
      echo "Unresolved runtime library: $exe" >&2
      exit 1
    fi
  done
  rm /tmp/pb626-ldd
  test -x /usr/lib/xorg/Xorg || test -x /usr/bin/Xorg
  for exe in iwgtk iwctl systemctl systemd-run wish mupdf xterm matchbox-desktop xrestop xidle xinput; do command -v "$exe"; done
  for unexpected in apk gcc; do
    if command -v "$unexpected" >/dev/null; then
      echo "Unexpected executable in Debian rootfs: $unexpected" >&2
      exit 1
    fi
  done
  test -x /usr/bin/dbus-run-session
  /usr/libexec/pb626-charge --self-test
  # Validate the installed target units/drop-ins with the target Debian
  # systemd version instead of the host version. No services are started.
  systemd-analyze --man=no --generators=no --recursive-errors=one verify \
    pb626-boot.target pb626-boot-select.service pb626-charge.target pb626-charge.service pb626-charge-fallback.service pb626-reboot-marker.service \
    pb626.slice pb626-desktop.service pb626-board.service pb626-usb.service pb626-usb-tether.service pb626-usb-mtp.service pb626-sd@mmcblk0p1.service \
    pb626-battery.service pb626-battery.timer pb626-battery-confirm.timer \
    pb626-battery-warning.service pb626-poweroff-screen.service pb626-sleep.service pb626-suspend-test-recover.service \
    systemd-suspend.service systemd-journald.service systemd-resolved.service systemd-timesyncd.service \
    serial-getty@ttyGS0.service ssh.service
  udevadm verify /usr/lib/udev/rules.d/7*-pb626-*.rules
'
test "$(ctl get-default)" = pb626-boot.target
for unit in pb626-board.service pb626-desktop.service pb626-usb.service systemd-resolved.service pb626-reboot-marker.service pb626-suspend-test-recover.service ssh.service; do
  test "$(ctl is-enabled "$unit")" = enabled
done
for unit in iwd.service ssh.socket man-db.timer e2scrub_all.timer e2scrub_reap.service; do
  test "$(ctl is-enabled "$unit" || :)" = disabled
done
test "$(ctl is-enabled tmp.mount || :)" = masked
test ! -e "$root/usr/bin/qemu-arm-static"
sudo install -m 644 tests/check-control-center.tcl "$root/tmp/pb626-check-tk.tcl"
in_root tclsh /tmp/pb626-check-tk.tcl /usr/bin/pb626-control-center /usr/bin/pb626-open-document /usr/bin/pb626-display-settings /usr/share/pb626/settings-ui.tcl
sudo rm "$root/tmp/pb626-check-tk.tcl"

grep -Fxq 'MemorySleepMode=' "$root/etc/systemd/sleep.conf.d/60-pb626.conf"
test ! -e "$root/etc/pb626/suspend-qualified"
mkdir -p "$out"
in_root dpkg-query -W -f='${Package}\t${Version}\n' | LC_ALL=C sort > "$out/DEBIAN-PACKAGES.txt"
sudo tar --numeric-owner -C "$root" -czf "$out/pb626-native-rootfs.tar.gz" .
bash "$repo/scripts/build-direct-image.sh" "$root" "$out"
for name in "${packages[@]}"; do
    sudo install -m 644 "$work/$name.deb" "$out/${name}_armhf.deb"
done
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
(cd "$out" && sha256sum pb626-* KERNELRELEASE KERNEL-SOURCE.txt BUILD-COMMIT CONTENT-BUILD-COMMIT raw-linux.img DEBIAN-PACKAGES.txt > SHA256SUMS)
echo "Debian 13 armhf rootfs (on eMMC): $(sudo du -sm "$root" | cut -f1) MiB"
