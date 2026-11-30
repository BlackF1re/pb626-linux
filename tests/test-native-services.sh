#!/bin/sh
set -eu
# The documented systemd key is TimerSlackNSec, not TimerSlackNS.
for unit in systemd-journald systemd-resolved systemd-timesyncd; do
    grep -Fxq 'TimerSlackNSec=25ms' "boot/debian/rootfs/usr/lib/systemd/system/$unit.service.d/60-pb626-timers.conf"
done
# Direct systemctl suspend must fail, not silently skip the prepare unit.
sleep_unit=boot/debian/rootfs/usr/lib/systemd/system/pb626-sleep.service
grep -Fxq "Requisite=pb626-desktop.service" "$sleep_unit"
grep -Fxq "Requires=pb626-sleep.service" boot/debian/rootfs/usr/lib/systemd/system/systemd-suspend.service.d/pb626.conf
grep -Fxq "After=pb626-sleep.service" boot/debian/rootfs/usr/lib/systemd/system/systemd-suspend.service.d/pb626.conf
for contract in 'After=pb626-desktop.service' 'Before=sleep.target systemd-suspend.service' \
    'StopWhenUnneeded=yes' 'Type=oneshot' 'RemainAfterExit=yes' \
    'ExecStart=/usr/bin/pb626-x11-epd --sleep-prepare' \
    'ExecStopPost=/usr/bin/pb626-x11-epd --sleep-resume'; do
    grep -Fxq "$contract" "$sleep_unit"
done
sleep_conf=boot/debian/rootfs/etc/systemd/sleep.conf.d/60-pb626.conf
grep -Fxq 'ExecStartPre=/usr/sbin/pb626-admin system-sleep-prepare' boot/debian/rootfs/usr/lib/systemd/system/systemd-suspend.service.d/pb626.conf
for contract in 'MemorySleepMode=' 'SuspendState=mem' \
    'AllowHibernation=no' 'AllowHybridSleep=no' 'AllowSuspendThenHibernate=no'; do
    grep -Fxq "$contract" "$sleep_conf"
done
# Renderer isolation must not protect the entire app service by accident.
unitdir=boot/debian/rootfs/usr/lib/systemd/system
grep -Fxq 'Slice=pb626.slice' "$unitdir/pb626-desktop.service"
grep -Fxq 'MemoryLow=16M' "$unitdir/pb626.slice"
if grep -q '^MemoryLow=' "$unitdir/pb626-desktop.service"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq -- '--property=CPUWeight=200 --property=MemoryLow=16M' display/pb626-desktop
grep -Fq -- '--property=BindsTo=pb626-desktop.service' display/pb626-desktop
grep -Fq -- '--property=After=pb626-desktop.service' display/pb626-desktop
# Device readiness is a bounded PID 1 dependency; no Debian video polling.
grep -Fxq 'BindsTo=dev-video0.device' "$unitdir/pb626-desktop.service"
grep -Fq 'dev-video0.device' "$unitdir/pb626-desktop.service"
grep -Fxq 'RuntimeDirectory=pb626-desktop' "$unitdir/pb626-desktop.service"
grep -Fxq 'JobTimeoutSec=30s' "$unitdir/dev-video0.device.d/60-pb626.conf"
grep -Fq 'ENV{SYSTEMD_WANTS}+="pb626-desktop.service"' boot/debian/rootfs/usr/lib/udev/rules.d/72-pb626-display.rules
# The private DDX must never replace the package driver by default.
grep -Fq 'unset PB626_DDX_SHARED' display/pb626-desktop
grep -Fq '/etc/pb626/ddx-shared-qualified' display/pb626-desktop
grep -Fq -- '-modulepath /usr/lib/pb626/xorg,/usr/lib/xorg/modules' display/pb626-desktop
grep -Fq 'apt-get source --only-source xserver-xorg-video-dummy=1:0.4.0-1' scripts/compile-debian-native.sh
grep -Fq -- 'patch --fuzz=0 -p1 < ../xorg-dummy-pb626-shared.patch' scripts/compile-debian-native.sh
# The optional ELAN device must not make missing touch a fatal dependency.
grep -Fq 'Wants=pb626-board.service dev-input-pb626_touch.device' "$unitdir/pb626-desktop.service"
grep -Fxq 'JobTimeoutSec=5s' "$unitdir/dev-input-pb626_touch.device.d/60-pb626.conf"
grep -Fq 'ENV{SYSTEMD_ALIAS}+="/dev/input/pb626_touch"' boot/debian/rootfs/usr/lib/udev/rules.d/73-pb626-touch.rules
if grep -q '^ExecStartPost=/bin/sleep' "$unitdir/pb626-poweroff-screen.service"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'systemd-analyze --man=no --generators=no --recursive-errors=one verify' scripts/build-debian-rootfs.sh
# Udev-activated native services must wait for the boot-mode decision.
for unit in pb626-board.service pb626-desktop.service pb626-battery.service pb626-battery-warning.service pb626-usb.service; do
    grep -Fxq 'Requires=pb626-boot-select.service' "$unitdir/$unit"
    grep -Fxq 'After=pb626-boot-select.service' "$unitdir/$unit"
    grep -Fxq 'ConditionPathExists=/run/pb626-normal-boot' "$unitdir/$unit"
done
grep -Fxq 'ConditionPathExists=/run/pb626-charge-mode' "$unitdir/pb626-charge.service"
grep -Fxq 'After=local-fs.target pb626-desktop.service pb626-charge.service' "$unitdir/pb626-poweroff-screen.service"
grep -Fxq 'ctl set-default pb626-boot.target' scripts/build-debian-rootfs.sh
# Debian's packaged Matchbox Desktop 2.x uses --mode; legacy flags terminate
# the client and consequently terminate the xinit-managed session.
grep -Fq 'DISPLAY is unset' display/pb626-xsession
grep -Fq 'cannot connect to X server' display/pb626-xsession
grep -Eq '^[[:space:]]*supervise_client matchbox-desktop --mode desktop & X client must not terminate the X session; only X server loss or the legacy local renderer is fatal.
grep -Fxq 'export MB_KBD_CONFIG=/usr/share/pb626/matchbox-keyboard/keyboard-us.xml' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-keyboard --daemon &' display/pb626-xsession
grep -Fxq 'wm_theme=PB626' display/pb626-xsession
grep -Fxq '        titlebar=no' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-window-manager -theme "$wm_theme" -use_titlebar "$titlebar" &' display/pb626-xsession
grep -Fxq 'if [ -n "$screen" ]; then' display/pb626-xsession
grep -Fxq '    xprop -root -spy _NET_SUPPORTING_WM_CHECK >/dev/null 2>&1 &' display/pb626-xsession
grep -Fxq '    wait "$watcher" || :' display/pb626-xsession
if grep -Fq 'while xset q' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
if grep -q '^wait -n ' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'while :; do' display/pb626-xsession
if grep -Fq 'restart budget exhausted' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'display/keyboard-us.xml' scripts/build-debian-rootfs.sh
python3 tests/test-matchbox-keyboard-layout.py
# The launcher uses a non-layout-affecting monochrome focus outline.
grep -Fq 'display/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq '/home/reader/.config/gtk-3.0/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq 'display/gtk.css' scripts/apply-live-desktop-fixes.sh
grep -Fxq '    box-shadow: inset 0 0 0 2px #000000;' display/gtk.css
grep -Fxq '    -gtk-icon-effect: none;' display/gtk.css
grep -Fxq '    opacity: 1;' display/gtk.css
if grep -Fq '    border: 2px solid' display/gtk.css; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# The physical PE8 power LED is the DTS node named "led"; ignore USB LEDs.
grep -Fq 'led=/sys/class/leds/led' boot/debian/pb626-admin
if grep -Fq 'for led in /sys/class/leds/*' boot/debian/pb626-admin; then
    echo "Unexpected broad LED access" >&2
    exit 1
fi
# Native SSH is enabled only for normal boot and generates host keys on-device.
sshconf=boot/native/sshd_config
sshunit="$unitdir/ssh.service.d/60-pb626.conf"
for contract in 'PermitRootLogin yes' 'PasswordAuthentication yes' 'PermitEmptyPasswords no' \
    'AllowUsers *@127.0.0.0/8 *@10.0.0.0/8 *@172.16.0.0/12 *@192.168.0.0/16 *@169.254.0.0/16 *@::1/128 *@fc00::/7 *@fe80::/10'; do
    grep -Fxq "$contract" "$sshconf"
done
for contract in 'Requires=pb626-boot-select.service' 'After=pb626-boot-select.service' \
    'ConditionPathExists=/run/pb626-normal-boot' 'RuntimeDirectory=sshd' \
    'ExecStartPre=' 'ExecStartPre=/usr/bin/ssh-keygen -A' 'ExecStartPre=/usr/sbin/sshd -t'; do
    grep -Fxq "$contract" "$sshunit"
done
grep -Fxq '  systemd-resolved.service systemd-timesyncd.service ssh.service' scripts/build-debian-rootfs.sh
grep -Fq 'for unit in iwd.service ssh.socket nftables.service' scripts/build-debian-rootfs.sh
grep -Fq 'sudo rm -f "$root/etc/ssh"/ssh_host_*' scripts/build-debian-rootfs.sh
echo "Native service contracts passed"
 display/pb626-xsession
grep -Fq 'PB626_DESKTOP' display/pb626-xsession
# A broken X client must not terminate the X session; only X server loss or the legacy local renderer is fatal.
grep -Fxq 'export MB_KBD_CONFIG=/usr/share/pb626/matchbox-keyboard/keyboard-us.xml' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-keyboard --daemon &' display/pb626-xsession
grep -Fxq 'wm_theme=PB626' display/pb626-xsession
grep -Fxq '        titlebar=no' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-window-manager -theme "$wm_theme" -use_titlebar "$titlebar" &' display/pb626-xsession
grep -Fxq 'if [ -n "$screen" ]; then' display/pb626-xsession
grep -Fxq '    xprop -root -spy _NET_SUPPORTING_WM_CHECK >/dev/null 2>&1 &' display/pb626-xsession
grep -Fxq '    wait "$watcher" || :' display/pb626-xsession
if grep -Fq 'while xset q' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
if grep -q '^wait -n ' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'while :; do' display/pb626-xsession
if grep -Fq 'restart budget exhausted' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'display/keyboard-us.xml' scripts/build-debian-rootfs.sh
python3 tests/test-matchbox-keyboard-layout.py
# The launcher uses a non-layout-affecting monochrome focus outline.
grep -Fq 'display/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq '/home/reader/.config/gtk-3.0/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq 'display/gtk.css' scripts/apply-live-desktop-fixes.sh
grep -Fxq '    box-shadow: inset 0 0 0 2px #000000;' display/gtk.css
grep -Fxq '    -gtk-icon-effect: none;' display/gtk.css
grep -Fxq '    opacity: 1;' display/gtk.css
if grep -Fq '    border: 2px solid' display/gtk.css; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# The physical PE8 power LED is the DTS node named "led"; ignore USB LEDs.
grep -Fq 'led=/sys/class/leds/led' boot/debian/pb626-admin
if grep -Fq 'for led in /sys/class/leds/*' boot/debian/pb626-admin; then
    echo "Unexpected broad LED access" >&2
    exit 1
fi
# Native SSH is enabled only for normal boot and generates host keys on-device.
sshconf=boot/native/sshd_config
sshunit="$unitdir/ssh.service.d/60-pb626.conf"
for contract in 'PermitRootLogin yes' 'PasswordAuthentication yes' 'PermitEmptyPasswords no' \
    'AllowUsers *@127.0.0.0/8 *@10.0.0.0/8 *@172.16.0.0/12 *@192.168.0.0/16 *@169.254.0.0/16 *@::1/128 *@fc00::/7 *@fe80::/10'; do
    grep -Fxq "$contract" "$sshconf"
done
for contract in 'Requires=pb626-boot-select.service' 'After=pb626-boot-select.service' \
    'ConditionPathExists=/run/pb626-normal-boot' 'RuntimeDirectory=sshd' \
    'ExecStartPre=' 'ExecStartPre=/usr/bin/ssh-keygen -A' 'ExecStartPre=/usr/sbin/sshd -t'; do
    grep -Fxq "$contract" "$sshunit"
done
grep -Fxq '  systemd-resolved.service systemd-timesyncd.service ssh.service' scripts/build-debian-rootfs.sh
grep -Fq 'for unit in iwd.service ssh.socket nftables.service' scripts/build-debian-rootfs.sh
grep -Fq 'sudo rm -f "$root/etc/ssh"/ssh_host_*' scripts/build-debian-rootfs.sh
echo "Native service contracts passed"

# Idle policy handoff must be explicit and mutually exclusive.
grep -Fq 'kaarne --features | grep -Fxq idle-suspend-v1' display/pb626-desktop
grep -Fq 'export PB626_SESSION_IDLE=1' display/pb626-desktop
grep -Fq 'getenv("PB626_SESSION_IDLE")' display/pb626-x11-epd.c
grep -Fq 'export KAARNE_EXTERNAL_IDLE=1' display/pb626-xsession
 display/pb626-xsession
# A broken X client must not terminate the X session; only X server loss or the legacy local renderer is fatal.
grep -Fxq 'export MB_KBD_CONFIG=/usr/share/pb626/matchbox-keyboard/keyboard-us.xml' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-keyboard --daemon &' display/pb626-xsession
grep -Fxq 'wm_theme=PB626' display/pb626-xsession
grep -Fxq '        titlebar=no' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-window-manager -theme "$wm_theme" -use_titlebar "$titlebar" &' display/pb626-xsession
grep -Fxq 'if [ -n "$screen" ]; then' display/pb626-xsession
grep -Fxq '    xprop -root -spy _NET_SUPPORTING_WM_CHECK >/dev/null 2>&1 &' display/pb626-xsession
grep -Fxq '    wait "$watcher" || :' display/pb626-xsession
if grep -Fq 'while xset q' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
if grep -q '^wait -n ' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'while :; do' display/pb626-xsession
if grep -Fq 'restart budget exhausted' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'display/keyboard-us.xml' scripts/build-debian-rootfs.sh
python3 tests/test-matchbox-keyboard-layout.py
# The launcher uses a non-layout-affecting monochrome focus outline.
grep -Fq 'display/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq '/home/reader/.config/gtk-3.0/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq 'display/gtk.css' scripts/apply-live-desktop-fixes.sh
grep -Fxq '    box-shadow: inset 0 0 0 2px #000000;' display/gtk.css
grep -Fxq '    -gtk-icon-effect: none;' display/gtk.css
grep -Fxq '    opacity: 1;' display/gtk.css
if grep -Fq '    border: 2px solid' display/gtk.css; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# The physical PE8 power LED is the DTS node named "led"; ignore USB LEDs.
grep -Fq 'led=/sys/class/leds/led' boot/debian/pb626-admin
if grep -Fq 'for led in /sys/class/leds/*' boot/debian/pb626-admin; then
    echo "Unexpected broad LED access" >&2
    exit 1
fi
# Native SSH is enabled only for normal boot and generates host keys on-device.
sshconf=boot/native/sshd_config
sshunit="$unitdir/ssh.service.d/60-pb626.conf"
for contract in 'PermitRootLogin yes' 'PasswordAuthentication yes' 'PermitEmptyPasswords no' \
    'AllowUsers *@127.0.0.0/8 *@10.0.0.0/8 *@172.16.0.0/12 *@192.168.0.0/16 *@169.254.0.0/16 *@::1/128 *@fc00::/7 *@fe80::/10'; do
    grep -Fxq "$contract" "$sshconf"
done
for contract in 'Requires=pb626-boot-select.service' 'After=pb626-boot-select.service' \
    'ConditionPathExists=/run/pb626-normal-boot' 'RuntimeDirectory=sshd' \
    'ExecStartPre=' 'ExecStartPre=/usr/bin/ssh-keygen -A' 'ExecStartPre=/usr/sbin/sshd -t'; do
    grep -Fxq "$contract" "$sshunit"
done
grep -Fxq '  systemd-resolved.service systemd-timesyncd.service ssh.service' scripts/build-debian-rootfs.sh
grep -Fq 'for unit in iwd.service ssh.socket nftables.service' scripts/build-debian-rootfs.sh
grep -Fq 'sudo rm -f "$root/etc/ssh"/ssh_host_*' scripts/build-debian-rootfs.sh
echo "Native service contracts passed"
 display/pb626-xsession
grep -Fq 'PB626_DESKTOP' display/pb626-xsession
# A broken X client must not terminate the X session; only X server loss or the legacy local renderer is fatal.
grep -Fxq 'export MB_KBD_CONFIG=/usr/share/pb626/matchbox-keyboard/keyboard-us.xml' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-keyboard --daemon &' display/pb626-xsession
grep -Fxq 'wm_theme=PB626' display/pb626-xsession
grep -Fxq '        titlebar=no' display/pb626-xsession
grep -Fxq 'supervise_client matchbox-window-manager -theme "$wm_theme" -use_titlebar "$titlebar" &' display/pb626-xsession
grep -Fxq 'if [ -n "$screen" ]; then' display/pb626-xsession
grep -Fxq '    xprop -root -spy _NET_SUPPORTING_WM_CHECK >/dev/null 2>&1 &' display/pb626-xsession
grep -Fxq '    wait "$watcher" || :' display/pb626-xsession
if grep -Fq 'while xset q' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
if grep -q '^wait -n ' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'while :; do' display/pb626-xsession
if grep -Fq 'restart budget exhausted' display/pb626-xsession; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
grep -Fq 'display/keyboard-us.xml' scripts/build-debian-rootfs.sh
python3 tests/test-matchbox-keyboard-layout.py
# The launcher uses a non-layout-affecting monochrome focus outline.
grep -Fq 'display/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq '/home/reader/.config/gtk-3.0/gtk.css' scripts/build-debian-rootfs.sh
grep -Fq 'display/gtk.css' scripts/apply-live-desktop-fixes.sh
grep -Fxq '    box-shadow: inset 0 0 0 2px #000000;' display/gtk.css
grep -Fxq '    -gtk-icon-effect: none;' display/gtk.css
grep -Fxq '    opacity: 1;' display/gtk.css
if grep -Fq '    border: 2px solid' display/gtk.css; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# The physical PE8 power LED is the DTS node named "led"; ignore USB LEDs.
grep -Fq 'led=/sys/class/leds/led' boot/debian/pb626-admin
if grep -Fq 'for led in /sys/class/leds/*' boot/debian/pb626-admin; then
    echo "Unexpected broad LED access" >&2
    exit 1
fi
# Native SSH is enabled only for normal boot and generates host keys on-device.
sshconf=boot/native/sshd_config
sshunit="$unitdir/ssh.service.d/60-pb626.conf"
for contract in 'PermitRootLogin yes' 'PasswordAuthentication yes' 'PermitEmptyPasswords no' \
    'AllowUsers *@127.0.0.0/8 *@10.0.0.0/8 *@172.16.0.0/12 *@192.168.0.0/16 *@169.254.0.0/16 *@::1/128 *@fc00::/7 *@fe80::/10'; do
    grep -Fxq "$contract" "$sshconf"
done
for contract in 'Requires=pb626-boot-select.service' 'After=pb626-boot-select.service' \
    'ConditionPathExists=/run/pb626-normal-boot' 'RuntimeDirectory=sshd' \
    'ExecStartPre=' 'ExecStartPre=/usr/bin/ssh-keygen -A' 'ExecStartPre=/usr/sbin/sshd -t'; do
    grep -Fxq "$contract" "$sshunit"
done
grep -Fxq '  systemd-resolved.service systemd-timesyncd.service ssh.service' scripts/build-debian-rootfs.sh
grep -Fq 'for unit in iwd.service ssh.socket nftables.service' scripts/build-debian-rootfs.sh
grep -Fq 'sudo rm -f "$root/etc/ssh"/ssh_host_*' scripts/build-debian-rootfs.sh
echo "Native service contracts passed"

# Idle policy handoff must be explicit and mutually exclusive.
grep -Fq 'kaarne --features | grep -Fxq idle-suspend-v1' display/pb626-desktop
grep -Fq 'export PB626_SESSION_IDLE=1' display/pb626-desktop
grep -Fq 'getenv("PB626_SESSION_IDLE")' display/pb626-x11-epd.c
grep -Fq 'export KAARNE_EXTERNAL_IDLE=1' display/pb626-xsession
