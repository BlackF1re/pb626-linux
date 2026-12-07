#!/bin/sh
# Test the real gadget mode/resume scripts using regular files, no USB access.
set -eu
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
mkdir -p "$t/g/configs/c.1" "$t/g/functions/acm.usb0" "$t/run" "$t/udc/test-udc" "$t/bin"
ln -s "$t/g/functions/acm.usb0" "$t/g/configs/c.1/acm.usb0"
printf '#!/bin/sh\nexit 0\n' >"$t/bin/sleep"
chmod +x "$t/bin/sleep"
export PATH="$t/bin:$PATH"
for s in pb626-usb pb626-usb-sleep; do
    sed -e "s|/sys/kernel/config/usb_gadget/pb626|$t/g|g" \
        -e "s|/sys/class/udc|$t/udc|g" -e "s|/run/pb626-|$t/run/pb626-|g" \
        -e "s|/proc/sys/kernel/hostname|$t/hostname|g" \
        "boot/native/$s" >"$t/$s"
done
printf 'test-udc\n' >"$t/g/UDC"
test "$(sh "$t/pb626-usb" mode)" = Console
ln -s "$t/g/functions/ffs.mtp" "$t/g/configs/c.1/ffs.mtp"
if sh "$t/pb626-usb" mode; then exit 1; fi # ACM + MTP is contradictory.
rm "$t/g/configs/c.1/acm.usb0"
test "$(sh "$t/pb626-usb" mode)" = MTP
rm "$t/g/configs/c.1/ffs.mtp"
ln -s "$t/g/functions/acm.usb0" "$t/g/configs/c.1/acm.usb0"
ln -s "$t/g/functions/rndis.tether" "$t/g/configs/c.1/rndis.tether"
test "$(sh "$t/pb626-usb" mode)" = Tethering
rm "$t/g/configs/c.1/rndis.tether"
: >"$t/run/pb626-hid-mode"
if sh "$t/pb626-usb" mode; then exit 1; fi # Bound ACM is not HID.
rm "$t/g/configs/c.1/acm.usb0"
ln -s "$t/g/functions/hid.input" "$t/g/configs/c.1/hid.input"
test "$(sh "$t/pb626-usb" mode)" = HID
: >"$t/run/pb626-usb-charge-only"
if sh "$t/pb626-usb" mode; then exit 1; fi
rm "$t/run/pb626-usb-charge-only"
printf '\n' >"$t/g/UDC"
if sh "$t/pb626-usb" mode; then exit 1; fi
rm "$t/g/configs/c.1/hid.input"
ln -s "$t/g/functions/acm.usb0" "$t/g/configs/c.1/acm.usb0"
test "$(sh "$t/pb626-usb" mode)" = HID
printf 'test-udc\n' >"$t/run/pb626-usb-sleep-udc"
sh "$t/pb626-usb-sleep" post suspend
test -z "$(cat "$t/g/UDC")"
test ! -e "$t/run/pb626-usb-sleep-udc"
test ! -e "$t/udc/test-udc/soft_connect"
rm "$t/run/pb626-hid-mode"
printf '\n' >"$t/g/UDC"
if sh "$t/pb626-usb" mode; then exit 1; fi
touch "$t/run/pb626-usb-charge-only"
test "$(sh "$t/pb626-usb" mode)" = Charge
printf 'test-udc\n' >"$t/g/UDC"
if sh "$t/pb626-usb" mode; then exit 1; fi
printf '\n' >"$t/g/UDC"
printf 'test-udc\n' >"$t/run/pb626-usb-sleep-udc"
sh "$t/pb626-usb-sleep" post suspend
test -z "$(cat "$t/g/UDC")"
rm "$t/run/pb626-usb-charge-only"
printf 'test-udc\n' >"$t/run/pb626-usb-sleep-udc"
sh "$t/pb626-usb-sleep" post suspend
test "$(cat "$t/g/UDC")" = test-udc
test "$(cat "$t/udc/test-udc/soft_connect")" = connect
test ! -e "$t/run/pb626-usb-sleep-udc"
printf 'test-udc\n' >"$t/run/pb626-usb-sleep-udc"
rm "$t/g/UDC"
if sh "$t/pb626-usb-sleep" post suspend; then exit 1; fi
test -f "$t/run/pb626-usb-sleep-udc"
if sh "$t/pb626-usb" mode; then exit 1; fi
# Exercise the actual standalone MTP transition from Charge, not just
# the higher-level controller (which switches to Console first).
printf 'pb626-test\n' >"$t/hostname"
mkdir -p "$t/g/strings/0x409" "$t/g/configs/c.1/strings/0x409" "$t/g/functions/ffs.mtp"
printf '\n' >"$t/g/UDC"
touch "$t/run/pb626-usb-charge-only"
printf '0\n' >"$t/g/functions/ffs.mtp/ready"
if sh "$t/pb626-usb" mtp-on; then exit 1; fi
test "$(sh "$t/pb626-usb" mode)" = Charge
printf '1\n' >"$t/g/functions/ffs.mtp/ready"
sh "$t/pb626-usb" mtp-on
test "$(sh "$t/pb626-usb" mode)" = MTP
test ! -e "$t/run/pb626-usb-charge-only"
sh "$t/pb626-usb" mtp-off
test "$(sh "$t/pb626-usb" mode)" = Console
echo 'USB state and resume recovery: OK'
