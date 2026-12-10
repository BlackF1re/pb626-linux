#!/bin/sh
# Exercise the actual final-frame dispatch without touching hardware.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/bin" "$tmp/run" "$tmp/home/.config/kaarne" "$tmp/backlight/test" "$tmp/leds"
export TEST_ROOT="$tmp"
cat >"$tmp/bin/systemctl" <<'MOCK'
#!/bin/sh
test "$*" = 'is-active --quiet pb626-desktop.service' || exit 2
test -e "$TEST_ROOT/active"
MOCK
cat >"$tmp/bin/runuser" <<'MOCK'
#!/bin/sh
test "$1" = -u && test "$2" = reader && test "$3" = -- || exit 2
cat "$TEST_ROOT/frame"
MOCK
cat >"$tmp/bin/epd" <<'MOCK'
#!/bin/sh
case "$2" in
    full) cmp "$3" "$TEST_ROOT/frame" || exit 1
          echo full >>"$TEST_ROOT/log"
          test ! -e "$TEST_ROOT/fail-full";;
    reset) echo reset >>"$TEST_ROOT/log";;
    *) exit 2;;
esac
MOCK
chmod 700 "$tmp/bin/"*
sed -e "s|^export PATH=.*|export PATH=$tmp/bin:/usr/bin:/bin|" \
    -e "s|/sys/class/backlight|$tmp/backlight|g" \
    -e "s|/sys/class/leds|$tmp/leds|g" \
    -e "s|/run/pb626-final-frame|$tmp/run/final-frame|g" \
    -e "s|/home/reader|$tmp/home|g" \
    -e "s|/usr/bin/pb626-epd|$tmp/bin/epd|g" \
    -e "s|state=/var/lib/pb626|state=$tmp/state|" \
    boot/debian/pb626-device-ctl >"$tmp/ctl"
touch "$tmp/backlight/test/bl_power"
sh "$tmp/ctl" final-frame
test "$(cat "$tmp/log")" = reset
test "$(cat "$tmp/backlight/test/bl_power")" = 4
printf x >"$tmp/home/.config/kaarne/poweroff.png"
{ printf 'P5\n758 1024\n255\n'; dd if=/dev/zero bs=758 count=1024 status=none; } >"$tmp/frame"
: >"$tmp/log"
sh "$tmp/ctl" final-frame
test "$(cat "$tmp/log")" = full
touch "$tmp/fail-full"
: >"$tmp/log"
sh "$tmp/ctl" final-frame
test "$(cat "$tmp/log")" = "$(printf 'full\nreset')"
printf x >"$tmp/frame"
: >"$tmp/log"
sh "$tmp/ctl" final-frame
test "$(cat "$tmp/log")" = reset
touch "$tmp/active"
: >"$tmp/log"
if sh "$tmp/ctl" final-frame; then exit 1; fi
test ! -s "$tmp/log"
test -z "$(ls -A "$tmp/run")"
echo 'Final frame: custom image, white fallback, desktop exclusion and cleanup OK'
