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
grep -Fxq 'ExecStartPre=/usr/sbin/pb626-device-ctl system-sleep-prepare' boot/debian/rootfs/usr/lib/systemd/system/systemd-suspend.service.d/pb626.conf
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
grep -Fq 'apt-get source --only-source xserver-xorg-video-dummy=1:0.4.0-1' scripts/build/compile-debian-native.sh
grep -Fq -- 'patch --fuzz=0 -p1 < ../xorg-dummy-pb626-shared.patch' scripts/build/compile-debian-native.sh
# The optional ELAN device must not make missing touch a fatal dependency.
grep -Fq 'Wants=pb626-board.service dev-input-pb626_touch.device' "$unitdir/pb626-desktop.service"
grep -Fxq 'JobTimeoutSec=5s' "$unitdir/dev-input-pb626_touch.device.d/60-pb626.conf"
grep -Fq 'ENV{SYSTEMD_ALIAS}+="/dev/input/pb626_touch"' boot/debian/rootfs/usr/lib/udev/rules.d/73-pb626-touch.rules
if grep -q '^ExecStartPost=/bin/sleep' "$unitdir/pb626-final-frame.service"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# The installed-rootfs check resolves target transactions, rather than
# relying on these source-level policy assertions to prove acyclicity.
grep -Fq 'systemd-analyze --man=no --generators=no --recursive-errors=one verify' scripts/build/build-debian-rootfs.sh
# Udev-activated native services must wait for the boot-mode decision.
for unit in pb626-board.service pb626-desktop.service pb626-battery.service pb626-battery-warning.service pb626-usb.service; do
    grep -Fxq 'Requires=pb626-boot-select.service' "$unitdir/$unit"
    grep -Fxq 'After=pb626-boot-select.service' "$unitdir/$unit"
    grep -Fxq 'ConditionPathExists=/run/pb626-normal-boot' "$unitdir/$unit"
done
grep -Fxq 'ConditionPathExists=/run/pb626-charge-mode' "$unitdir/pb626-charge.service"
grep -Fxq 'After=local-fs.target pb626-desktop.service pb626-charge.service' "$unitdir/pb626-final-frame.service"
grep -Fxq 'WantedBy=poweroff.target reboot.target' "$unitdir/pb626-final-frame.service"
grep -Fxq 'ctl set-default pb626-boot.target' scripts/build/build-debian-rootfs.sh
# The board launches a complete DE session, never an alternative desktop.
grep -Fq 'DISPLAY is unset' display/pb626-xsession
grep -Fq 'cannot connect to X server' display/pb626-xsession
grep -Fq 'session=/etc/pb626/session' display/pb626-xsession
grep -Fq 'setxkbmap -model' display/pb626-xsession
grep -Fq 'keyboard-configuration at-spi2-core' scripts/build/build-debian-base.sh
grep -Fq 'test -x /usr/bin/kaarne-keyboard' scripts/build/build-debian-rootfs.sh
grep -Fq 'physical-buttons\t1' display/pb626-desktop-platform
if grep -Eq 'KAARNE_|kaarne|matchbox' display/pb626-xsession display/pb626-session-event; then exit 1; fi
grep -Fq 'display/pb626-kaarne-session "$root/etc/pb626/session"' scripts/build/build-debian-rootfs.sh
grep -Fq 'display/pb626-kaarne-session-event "$root/etc/pb626/session-event"' scripts/build/build-debian-rootfs.sh
if grep -Eq 'matchbox-desktop|matchbox-panel|pb626-taskbar|supervise_client' display/pb626-xsession; then exit 1; fi
# Keep GTK4 E Ink styling; the retired Taku launcher stylesheet must not be shipped.
grep -Fq 'display/gtk4.css' scripts/build/build-debian-rootfs.sh
test ! -e display/gtk.css
test ! -e scripts/apply-live-desktop-fixes.sh
test ! -e scripts/pb626-network.sh
test "$(head -n 1 display/pb626-desktop)" = '#!/bin/bash'
test "$(head -n 1 display/pb626-xsession)" = '#!/bin/sh'
# The physical PE8 power LED is the DTS node named "led"; ignore USB LEDs.
grep -Fq 'led=/sys/class/leds/led' boot/debian/pb626-device-ctl
if grep -Fq 'for led in /sys/class/leds/*' boot/debian/pb626-device-ctl; then
    echo "Unexpected broad LED access" >&2
    exit 1
fi
# Native SSH is enabled only for normal boot and generates host keys on-device.
sshconf=boot/native/sshd_config
sshunit="$unitdir/ssh.service.d/60-pb626.conf"
grep -Fxq 'Include /etc/ssh/pb626-policy.conf' "$sshconf"
grep -Fxq 'PermitEmptyPasswords no' "$sshconf"
for contract in 'PermitRootLogin yes' 'PasswordAuthentication yes' \
    'AllowUsers *@127.0.0.0/8 *@10.0.0.0/8 *@172.16.0.0/12 *@192.168.0.0/16 *@169.254.0.0/16 *@::1/128 *@fc00::/7 *@fe80::/10'; do
    grep -Fxq "$contract" boot/native/pb626-ssh-policy.conf
done
for contract in 'Requires=pb626-boot-select.service' 'After=pb626-boot-select.service' \
    'ConditionPathExists=/run/pb626-normal-boot' 'RuntimeDirectory=sshd' \
    'ExecStartPre=' 'ExecStartPre=/usr/bin/ssh-keygen -A' 'ExecStartPre=/usr/sbin/sshd -t'; do
    grep -Fxq "$contract" "$sshunit"
done
grep -Fxq '  systemd-resolved.service systemd-timesyncd.service pb626-remote-boot.service' scripts/build/build-debian-rootfs.sh
# Only the policy initializer is enabled; socket/listeners remain on-demand.
grep -Fxq 'ExecStart=/usr/libexec/pb626/remote boot' "$unitdir/pb626-remote-boot.service"
grep -Fxq 'ConditionPathExists=/run/pb626-normal-boot' "$unitdir/pb626-remote-boot.service"
grep -Fxq 'WantedBy=multi-user.target' "$unitdir/pb626-remote-boot.service"
grep -Fxq 'ExecStart=/usr/libexec/pb626/remote reconcile' "$unitdir/pb626-remote-reconcile.service"
grep -Fq 'for unit in iwd.service ssh.service ssh.socket man-db.timer' scripts/build/build-debian-rootfs.sh
grep -Fq 'for unit in iwd.service ssh.service nftables.service' scripts/build/build-debian-rootfs.sh
grep -Fq 'sudo rm -f "$root/etc/ssh"/ssh_host_*' scripts/build/build-debian-rootfs.sh
for unit in pb626-battery.timer pb626-battery-event.timer pb626-battery-confirm.timer; do
    grep -Fxq "DefaultDependencies=no" "$unitdir/$unit"
    grep -Fxq "Before=shutdown.target" "$unitdir/$unit"
done
grep -Fxq "WantedBy=multi-user.target" "$unitdir/pb626-battery.timer"
! grep -Fxq "WantedBy=timers.target" "$unitdir/pb626-battery.timer"
grep -Fxq "ctl disable ssh.socket pb626-battery.timer" scripts/build/build-debian-rootfs.sh
echo "Native service contracts passed"

# No desktop policy or sleep visuals in the renderer.
if grep -Eq 'read_idle_policy|idle_suspend\(|sleep_compose|grab_lock\(' display/pb626-x11-epd.c; then exit 1; fi
grep -Fq 'power_action("session-event", "sleep")' display/pb626-x11-epd.c
grep -Fq 'power_action_args("session-event", "wake", "--wait-frame")' display/pb626-x11-epd.c
grep -Fq 'power_action("session-event", "wake-presented")' display/pb626-x11-epd.c
grep -Fq 'unset KAARNE_EXTERNAL_IDLE' display/pb626-kaarne-session
test ! -e display/pb626-shutdown-picker
test ! -e display/pb626-sleep.h

# Power button gestures belong to the DE; renderer validates physical taps only.
if grep -Eq 'read_power_policy|power_gesture\(|POWER_(LOCK|S2IDLE|DEEP|OFF|LIGHT)' display/pb626-x11-epd.c; then exit 1; fi
grep -Fq 'power_action_args("session-event", "power-tap"' display/pb626-x11-epd.c

# The hardware package must not require a specific DE or the settings GUI.
deps=$(sed -n '/^Depends: libc6,/p' scripts/build/build-debian-rootfs.sh)
test -n "$deps"
if printf '%s\n' "$deps" | grep -Eq 'matchbox|iwgtk|xidle|, tk,'; then exit 1; fi
grep -Fq 'build_addon "$settings_pkg" pb626-settings' scripts/build/build-debian-rootfs.sh
grep -Fq 'build_addon "$matchbox_pkg" pb626-x11-clients' scripts/build/build-debian-rootfs.sh
grep -Fq 'in_root dpkg -i /tmp/kaarne.deb' scripts/build/build-debian-rootfs.sh
grep -Eq '^[0-9a-f]{40}$' scripts/build/kaarne-revision
grep -Fq 'sha256sum pb626-* kaarne_armhf.deb KAARNE-REVISION' scripts/build/build-debian-rootfs.sh
grep -Fq 'sha256sum pb626-* kaarne_armhf.deb KAARNE-REVISION' .github/workflows/megi-fel.yml
# Run the actual session dispatcher with a fixture substituted only for the
# administrator's session path. No X server or device is touched.
fixture=$(mktemp -d)
trap 'rm -rf "$fixture"' EXIT
printf '%s\n' '#!/bin/sh' 'exit 0' >"$fixture/xset"
printf '%s\n' '#!/bin/sh' 'printf "%s\n" ok > "$TEST_SESSION_RESULT"' 'printf "%s\n" "$$" > "$TEST_SESSION_PID"' >"$fixture/session"
chmod +x "$fixture/xset" "$fixture/session"
sed "s|^session=/etc/pb626/session$|session=$fixture/session|" display/pb626-xsession >"$fixture/dispatcher"
PATH="$fixture:$PATH" DISPLAY=:99 PB626_EPD_BRIDGE_PID=1 PB626_EPD_SESSION_STARTED="$fixture/ready" TEST_SESSION_RESULT="$fixture/result" TEST_SESSION_PID="$fixture/session-pid" sh "$fixture/dispatcher" &
dispatcher_pid=$!
wait "$dispatcher_pid"
test "$(cat "$fixture/result")" = ok
test "$(cat "$fixture/session-pid")" = "$dispatcher_pid"
test -f "$fixture/ready"
# An alternative DE's exit status must survive dispatcher cleanup.
printf '%s\n' '#!/bin/sh' 'exit 7' >"$fixture/session"
rc=0
PATH="$fixture:$PATH" DISPLAY=:99 PB626_EPD_BRIDGE_PID=1 PB626_EPD_SESSION_STARTED="$fixture/ready" sh "$fixture/dispatcher" || rc=$?
test "$rc" = 7
# Manual rescue owns a separate bridge, and must stop it when the DE exits.
cat >"$fixture/pb626-x11-epd" <<'EOF'
#!/bin/sh
trap 'printf "%s\n" stopped >"$TEST_BRIDGE_STOP"; exit 0' TERM
: >"$TEST_BRIDGE_READY"
while :; do sleep 0.05; done
EOF
cat >"$fixture/session" <<'EOF'
#!/bin/sh
i=0
while [ ! -e "$TEST_BRIDGE_READY" ] && [ "$i" -lt 100 ]; do sleep 0.02; i=$((i+1)); done
test -e "$TEST_BRIDGE_READY"
EOF
chmod +x "$fixture/pb626-x11-epd"
export TEST_BRIDGE_READY="$fixture/bridge-ready" TEST_BRIDGE_STOP="$fixture/bridge-stop"
PATH="$fixture:$PATH" DISPLAY=:99 PB626_EPD_BRIDGE_PID= sh "$fixture/dispatcher" waveform ready
# Cleanup is synchronous: the bridge has exited before the dispatcher returns.
test "$(cat "$TEST_BRIDGE_STOP")" = stopped
rm -f "$fixture/session"
if PATH="$fixture:$PATH" DISPLAY=:99 PB626_EPD_BRIDGE_PID=1 PB626_EPD_SESSION_STARTED="$fixture/ready" sh "$fixture/dispatcher"; then exit 1; fi
test ! -e boot/debian/rootfs/usr/share/applications/pb626-wifi.desktop

# Exercise the actual launcher with fake device files and no X server.
mkdir -p "$fixture/desktop-work" "$fixture/chosen" "$fixture/input" "$fixture/dev" "$fixture/config"
printf '%s\n' waveform >"$fixture/wave"
touch "$fixture/chosen/pb626,display-bringup" "$fixture/debian_version"
cp display/xorg-debian.conf "$fixture/config/xorg.conf"
printf '%s\n' '#!/bin/sh' 'exit 0' >"$fixture/xauth"
cat >"$fixture/xinit" <<'EOF'
#!/bin/sh
printf '%s\n' "$PB626_BUTTON_DEVICES" "${PB626_POWER_DEVICE:-}" "${PB626_POINTER_FALLBACK:-}" >"$TEST_DESKTOP_ENV"
EOF
chmod +x "$fixture/xauth" "$fixture/xinit"
sed -e "s|^work=/run/pb626-desktop$|work=$fixture/desktop-work|" \
    -e "s|/proc/device-tree/chosen|$fixture/chosen|g" \
    -e "s|/sys/class/input|$fixture/input|g" \
    -e "s|\[ -c \"/dev/input/|[ -f \"$fixture/dev/|g" \
    -e "s|/etc/pb626/|$fixture/config/|g" \
    -e "s|/etc/debian_version|$fixture/debian_version|g" \
    display/pb626-desktop >"$fixture/desktop"
launch_fixture() {
    PATH="$fixture:$PATH" RUNTIME_DIRECTORY="$fixture/desktop-work" \
        PB626_POWER_DEVICE= PB626_POINTER_FALLBACK= PB626_XORG_DEPTH= \
        TEST_DESKTOP_ENV="$fixture/desktop-env" bash "$fixture/desktop" "$fixture/wave"
}
for entry in '0:GPIO Keys' '1:ELAN touchscreen' '2:axp20x-pek' '3:1c22800.lradc' '4:unknown' '5:elan second'; do
    id=${entry%%:*}
    mkdir -p "$fixture/input/event$id/device"
    printf '%s\n' "${entry#*:}" >"$fixture/input/event$id/device/name"
    touch "$fixture/dev/event$id"
done
printf '%s\n' stale >"$fixture/desktop-work/xorg.conf"
launch_fixture
{
    for pair in '1:1' '2:5'; do
        printf 'Section "InputDevice"\n    Identifier "input%s"\n    Driver "evdev"\n    Option "Device" "/dev/input/event%s"\nEndSection\n' "${pair%%:*}" "${pair#*:}"
    done
    cat display/xorg-debian.conf
    printf 'Section "ServerLayout"\n    Identifier "PocketBook"\n    Screen "PocketBook"\n    InputDevice "input1" "CorePointer"\n    InputDevice "input2" "CorePointer"\nEndSection\n'
} >"$fixture/expected-xorg"
cmp "$fixture/expected-xorg" "$fixture/desktop-work/xorg.conf"
printf '%s\n' ' /dev/input/event0 /dev/input/event3' /dev/input/event2 '' >"$fixture/expected-env"
cmp "$fixture/expected-env" "$fixture/desktop-env"
test ! -e "$fixture/desktop-work/layout"
# A missing touch device must leave exactly the base config and enable fallback.
rm "$fixture/dev/event1" "$fixture/dev/event5"
launch_fixture
{
    cat display/xorg-debian.conf
    printf 'Section "ServerLayout"\n    Identifier "PocketBook"\n    Screen "PocketBook"\nEndSection\n'
} >"$fixture/expected-xorg"
cmp "$fixture/expected-xorg" "$fixture/desktop-work/xorg.conf"
printf '%s\n' ' /dev/input/event0 /dev/input/event3' /dev/input/event2 1 >"$fixture/expected-env"
cmp "$fixture/expected-env" "$fixture/desktop-env"

# Hardware bridge forwards raw edges; it cannot choose user actions.
if grep -Eq 'dispatch_binding|default_button_bindings|load_button_bindings|keyboard_focus\(|XTestFake' display/pb626-x11-epd.c; then exit 1; fi
grep -Fq '_LINUX_DESKTOP_BUTTON' display/pb626-x11-epd.c
grep -Fq '_LINUX_EINK_REQUEST' display/pb626-x11-epd.c

# New installations seed user-owned policy without altering Kaarne's generic defaults.
cat > "$fixture/expected-bindings" <<'EOF'
v2 500 350
0 Left none none
1 Right none none
2 desktop-home recent-apps none
3 applications refresh light-toggle
4 sleep none poweroff
EOF
cmp "$fixture/expected-bindings" display/reader-buttons.conf
test ! -e display/reader-power-button.conf
grep -Fxq 'sleep_mode=2' display/reader-desktop.conf
grep -Fxq 'fontname=DejaVu Sans Mono 16' display/lxterminal.conf
test ! -e display/reader.Xresources
# The common emulator is a hard dependency; optional utilities declare TryExec.
grep -Eq '^Depends: .* lxterminal,' scripts/build/build-debian-rootfs.sh
grep -Fxq 'TryExec=mc' display/matchbox/pb626-files.desktop
grep -Fxq 'TryExec=htop' display/matchbox/htop.desktop
grep -Fxq 'TryExec=ncdu' display/native/pb626-disk-usage.desktop
sh -n display/pb626-connectivity
grep -Fq 'display/reader-buttons.conf "$root/home/reader/.config/kaarne/button-bindings.conf"' scripts/build/build-debian-rootfs.sh

# Touch power: keep the evdev node while cutting the regulator.
grep -Fq 'static DEVICE_ATTR_RW(touch_enabled);' patches/ektf2227-pocketbook-touch.patch
if grep -Fq 'ts->wanted' patches/ektf2227-pocketbook-touch.patch; then exit 1; fi
sed -n '/^+static int ektf2227_resume(/,/^+}/p' patches/ektf2227-pocketbook-touch.patch | grep -Fxq "$(printf '+\tret = ektf2227_recover(client, ts);')"
grep -Fq 'regulator_disable(ts->vcc)' patches/ektf2227-pocketbook-touch.patch
grep -Fq '/sys/bus/i2c/drivers/ektf2227/*/touch_enabled' boot/debian/pb626-device-ctl
grep -Fq "printf 'touch-state" display/pb626-desktop-platform
for script in boot/debian/pb626-device-ctl display/pb626-desktop-platform display/pb626-kaarne-session; do sh -n "$script"; done

# Discovery is a read-only platform contract. Check the full response, not
# only whether the implementation contains particular strings.
platform="$fixture/platform"
mkdir -p "$platform/button-actions" "$platform/touch/one" "$platform/touch/two"
sed -e "s|/usr/libexec/pb626|$platform|g" \
    -e "s|/sys/bus/i2c/drivers/ektf2227|$platform/touch|g" \
    display/pb626-desktop-platform >"$fixture/discover"
printf '#!/bin/sh\nexit 99\n' >"$platform/button-actions/control"
chmod +x "$platform/button-actions/control"
catalog="$platform/button-actions/catalog.tsv"
printf 'action\tplain\tLabel\tTranslation\noperation\tzeta\t0\t0\noperation\talpha\t1\t1\n' >"$catalog"
{
    printf 'version\t1\nbuttons\t%s\noperations\tzeta alpha\n' "$catalog"
    printf 'physical-buttons\t1\npower-key\t1\nsleep-modes\t1\n'
} >"$fixture/discover.expected"
sh "$fixture/discover" discover >"$fixture/discover.actual"
cmp "$fixture/discover.expected" "$fixture/discover.actual"
for kind in settings confirm; do
    printf 'action\tflagged\tLabel\tTranslation\t%s\n' "$kind" >>"$catalog"
    printf '1\n' >"$platform/touch/one/touch_enabled"
    cp "$platform/button-actions/control" "$platform/storage-provider"
    {
        printf 'version\t1\nbuttons\t%s\noperations\tzeta alpha\nsettings-actions\t1\n' "$catalog"
        printf 'physical-buttons\t1\npower-key\t1\nsleep-modes\t1\n'
        printf 'storage\t%s\ntouch-state\t%s\n' "$platform/storage-provider" "$platform/touch/one/touch_enabled"
    } >"$fixture/discover.expected"
    sh "$fixture/discover" discover >"$fixture/discover.actual"
    cmp "$fixture/discover.expected" "$fixture/discover.actual"
    printf '1\n' >"$platform/touch/two/touch_enabled"
    sh "$fixture/discover" discover >"$fixture/discover.actual"
    sed '/^touch-state/d' "$fixture/discover.expected" | cmp - "$fixture/discover.actual"
    rm "$platform/touch/two/touch_enabled"
    sed -i '/^action.*flagged/d' "$catalog"
done
if sh "$fixture/discover" discover extra; then exit 1; fi
rm "$platform/button-actions/control"
if sh "$fixture/discover" discover; then exit 1; fi

# Exercise the actual privileged dispatcher on a private mock sysfs.
mkdir -p "$fixture/touch-driver/0-0010"
printf '1\n' > "$fixture/touch-driver/0-0010/touch_enabled"
sed -e "s|^state=/var/lib/pb626$|state=$fixture/touch-state|" \
    -e "s|/sys/bus/i2c/drivers/ektf2227|$fixture/touch-driver|g" \
    boot/debian/pb626-device-ctl > "$fixture/touch-ctl"
sh "$fixture/touch-ctl" touch-toggle
test "$(cat "$fixture/touch-driver/0-0010/touch_enabled")" = 0
sh "$fixture/touch-ctl" touch-toggle
test "$(cat "$fixture/touch-driver/0-0010/touch_enabled")" = 1
if sh "$fixture/touch-ctl" touch-toggle /dev/null; then exit 1; fi
mkdir -p "$fixture/touch-driver/0-0011"
printf '1\n' > "$fixture/touch-driver/0-0011/touch_enabled"
if sh "$fixture/touch-ctl" touch-toggle; then exit 1; fi
test "$(cat "$fixture/touch-driver/0-0010/touch_enabled")" = 1
test "$(cat "$fixture/touch-driver/0-0011/touch_enabled")" = 1
rm -rf "$fixture/touch-driver"
if sh "$fixture/touch-ctl" touch-toggle; then exit 1; fi
echo 'Touch power provider: toggle, argument validation, ambiguous and absent device OK'

# MTP exposes one internal storage plus the mounted SD card, not each folder.
grep -Fq 'mount --bind /home/reader "$state/internal"' boot/debian/pb626-usb-mtp
grep -Fq 'storage "/internal" "Internal storage" "rw"' boot/debian/pb626-usb-mtp
grep -Fq 'storage "/sdcard" "Memory card" "rw"' boot/debian/pb626-usb-mtp
! grep -Fq 'for folder in Books Documents Downloads' boot/debian/pb626-usb-mtp
sh -n boot/debian/pb626-usb-mtp

# A drop-in cannot delete the vendor Before=sockets.target ordering edge.
ssh_socket=boot/debian/rootfs/etc/systemd/system/ssh.socket
test ! -e "$unitdir/ssh.socket.d/60-pb626.conf"
for contract in 'DefaultDependencies=no' 'Requires=pb626-boot-select.service pb626-ssh-guard.service' 'After=pb626-boot-select.service pb626-ssh-guard.service' 'ConditionPathExists=/run/pb626-normal-boot' 'ConditionPathExists=!/etc/ssh/sshd_not_to_be_run' 'ListenStream=22' 'Accept=no' 'WantedBy=multi-user.target'; do
    grep -Fxq "$contract" "$ssh_socket"
done
if grep -Eq '^Before=.*sockets\.target|^WantedBy=.*sockets\.target' "$ssh_socket"; then exit 1; fi
