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
        "boot/native/$s" >"$t/$s"
done
printf 'test-udc\n' >"$t/g/UDC"
test "$(sh "$t/pb626-usb" mode)" = Console
printf '\n' >"$t/g/UDC"
if sh "$t/pb626-usb" mode; then exit 1; fi
touch "$t/run/pb626-usb-charge-only"
test "$(sh "$t/pb626-usb" mode)" = Charge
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
echo 'USB state and resume recovery: OK'
