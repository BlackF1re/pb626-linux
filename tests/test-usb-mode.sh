#!/bin/sh
# Exercise the controller's actual USB transaction code with isolated state.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/run/lock" "$tmp/net/wlan0/phy80211" "$tmp/bin" "$tmp/state"
export TEST_ROOT="$tmp"
: >"$tmp/run/pb626-normal-boot"
sed -e "s|/usr/libexec/pb626-usb|$tmp/bin/gadget|g" \
    -e "s|/run/pb626-|$tmp/run/pb626-|g" \
    -e "s|/run/lock/pb626-usb-mode.lock|$tmp/run/lock/pb626-usb-mode.lock|g" \
    -e "s|state=/var/lib/pb626|state=$tmp/state|g" \
    -e "s|/sys/class/net|$tmp/net|g" \
    -e "s|export PATH=/sbin:/bin:/usr/sbin:/usr/bin|export PATH=$tmp/bin:/sbin:/bin:/usr/sbin:/usr/bin|" \
    boot/debian/pb626-device-ctl >"$tmp/ctl"
cat >"$tmp/bin/gadget" <<'MOCK'
#!/bin/sh
set -eu
printf 'gadget %s\n' "$*" >>"$TEST_ROOT/log"
case "$1" in
    mode) cat "$TEST_ROOT/mode";;
    start|console) echo Console >"$TEST_ROOT/mode";;
    charge-only|lock-detach)
        [ "${TEST_FAIL_GADGET:-}" != "$1" ] || exit 1
        echo Charge >"$TEST_ROOT/mode";;
    hid-select) echo HID >"$TEST_ROOT/mode";;
    hid-session) test "$2" = touchpad && test "$(cat "$TEST_ROOT/mode")" = HID;;
    *) exit 2;;
esac
MOCK
cat >"$tmp/bin/systemctl" <<'MOCK'
#!/bin/sh
set -eu
printf 'systemctl %s\n' "$*" >>"$TEST_ROOT/log"
case "$1" in
    stop)
        [ "${TEST_FAIL_STOP:-0}" = 0 ] || exit 1
        case "$(cat "$TEST_ROOT/mode")" in MTP|Tethering) echo Console >"$TEST_ROOT/mode";; esac;;
    start)
        [ "${TEST_FAIL_START:-}" != "$2" ] || exit 1
        case "$2" in
            pb626-usb-mtp.service) echo MTP >"$TEST_ROOT/mode";;
            pb626-usb-tether.service) echo Tethering >"$TEST_ROOT/mode";;
            pb626-usb.service) :;;
            *) exit 2;;
        esac;;
    *) exit 2;;
esac
MOCK
cat >"$tmp/bin/ip" <<'MOCK'
#!/bin/sh
printf '1.1.1.1 dev %s src 192.0.2.1\n' "${TEST_UPLINK:-wlan0}"
MOCK
chmod +x "$tmp/bin/"* "$tmp/ctl"
ctl() { sh "$tmp/ctl" "$@"; }
for from in Charge Console MTP Tethering HID Unknown; do
    for to in Charge Console MTP Tethering HID; do
        printf '%s\n' "$from" >"$tmp/mode"; : >"$tmp/log"
        ctl usb-mode "$to"
        test "$(cat "$tmp/mode")" = "$to"
        if [ "$from" = "$to" ]; then test "$(cat "$tmp/log")" = 'gadget mode'; fi
    done
done
echo Console >"$tmp/mode"; : >"$tmp/log"
if TEST_UPLINK=eth0 ctl usb-mode Tethering; then exit 1; fi
test "$(cat "$tmp/log")" = 'gadget mode'
if TEST_FAIL_STOP=1 ctl usb-mode MTP; then exit 1; fi
test "$(cat "$tmp/mode")" = Console
if TEST_FAIL_START=pb626-usb-mtp.service ctl usb-mode MTP; then exit 1; fi
test "$(cat "$tmp/mode")" = Console
grep -Fx 'systemctl stop pb626-usb-mtp.service' "$tmp/log"
if TEST_FAIL_START=pb626-usb.service sh -c 'echo Unknown >"$TEST_ROOT/mode"; sh "$TEST_ROOT/ctl" usb-mode Charge'; then exit 1; fi
echo HID >"$tmp/mode"
ctl hid-session touchpad
if ctl hid-session tablet; then exit 1; fi
(
    flock -x 8
    : >"$tmp/log"
    if ctl usb-mode Charge || ctl hid-session touchpad; then exit 1; fi
    test ! -s "$tmp/log"
) 8>"$tmp/run/lock/pb626-usb-mode.lock"
test "$(ctl usb-default-read)" = Console
ctl usb-default-set MTP
test "$(ctl usb-default-read)" = MTP
ctl usb-lock
test "$(cat "$tmp/mode")" = Charge
for mode in Console MTP HID Tethering; do if ctl usb-mode "$mode"; then exit 1; fi; done
if ctl hid-session touchpad || ctl usb-mtp-on; then exit 1; fi
ctl usb-unlock
test "$(cat "$tmp/mode")" = MTP
test -e "$tmp/run/pb626-usb-authenticated"
test ! -e "$tmp/run/pb626-usb-locked"
TEST_FAIL_STOP=1 ctl usb-lock
test ! -e "$tmp/run/pb626-usb-authenticated"
test -e "$tmp/run/pb626-usb-locked"
test "$(cat "$tmp/mode")" = Charge
if TEST_FAIL_START=pb626-usb-mtp.service ctl usb-unlock; then exit 1; fi
test "$(cat "$tmp/mode")" = Charge
test ! -e "$tmp/run/pb626-usb-locked"
ctl usb-lock
if TEST_FAIL_START=pb626-usb-mtp.service TEST_FAIL_GADGET=charge-only ctl usb-unlock; then exit 1; fi
test -e "$tmp/run/pb626-usb-locked"
if ctl usb-mode Console; then exit 1; fi
ctl usb-unlock
test "$(cat "$tmp/mode")" = MTP
test ! -e "$tmp/run/pb626-usb-locked"
rm "$tmp/run/pb626-normal-boot"
: >"$tmp/log"
if ctl usb-mode Charge || ctl hid-session touchpad; then exit 1; fi
test ! -s "$tmp/log"
echo 'USB mode transaction matrix: OK'
