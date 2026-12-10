#!/bin/sh
# RAM recovery only. Every trial restores its OPP at the anchor.
set -eu
export LC_ALL=C
p=/sys/devices/system/cpu/cpufreq/policy0
file=/run/pb626-uv-zero.bin
random=/run/pb626-uv-random.bin
digest=2daeb1f36095b44b318410b3f4e8b5d989dcc7bb023d1426c492dab0a3053e74
rail=
loadpid=
fail() { echo "UV_ERROR $*" >&2; exit 1; }
[ -w "$p/pb626_uv_lab" ] || fail 'not opt-in UV recovery'
[ "$(blockdev --getro /dev/mmcblk2)" = 1 ] || fail 'eMMC not read-only'
if grep -q '^/dev/mmcblk' /proc/mounts; then fail 'eMMC mounted'; fi
for d in /sys/class/regulator/regulator*; do
    [ "$(cat "$d/name" 2>/dev/null || :)" != vdd-cpu ] || rail=$d
done
[ -n "$rail" ] && [ -r "$rail/microvolts" ] || fail 'DCDC2 readback unavailable'
check_point() {
    [ "$(cat "$p/scaling_cur_freq")" = "$1" ] || fail 'frequency readback mismatch'
    [ "$(cat "$rail/microvolts")" = "$2" ] || fail 'voltage readback mismatch'
}
anchor() {
    echo 408000 > "$p/scaling_setspeed"
    check_point 408000 1000000
}
if [ "$1" = prepare ]; then
    echo userspace > "$p/scaling_governor"
    anchor
    dd if=/dev/zero of="$file" bs=1M count=8 2>/dev/null
    dd if=/dev/urandom of="$random" bs=1M count=2 2>/dev/null
    sha256sum "$random" > /run/pb626-uv-random.sha
    [ "$(sha256sum "$file" | awk '{print $1}')" = "$digest" ] || fail 'RAM baseline'
    echo "UV_READY $(cat "$p/scaling_available_frequencies")"
    exit 0
fi
[ "$1" = trial ] && [ "$#" = 6 ] || fail 'usage'
f=$2; uv=$3; nominal=$4; rounds=$5; power=$6
[ "$rounds" = 12 ] || fail 'round count'
[ "$power" = 0 ] || [ "$power" = 1 ] || fail 'power flag'
[ "$uv" -ge 1000000 ] && [ "$uv" -le "$nominal" ] || fail 'voltage bounds'
[ -f "$file" ] && [ -f /run/pb626-uv-random.sha ] || fail 'prepare first'
[ "$(cat "$p/scaling_governor")" = userspace ] || fail 'governor changed'
anchor
cleanup() {
    if [ -n "$loadpid" ]; then kill "$loadpid" 2>/dev/null || :; wait "$loadpid" 2>/dev/null || :; loadpid=; fi
    anchor
    if [ "$f" != 408000 ]; then
        printf '%s %s\n' "$f" "$nominal" > "$p/pb626_uv_lab"
    fi
}
trap cleanup EXIT
if [ "$f" != 408000 ]; then
    printf '%s %s\n' "$f" "$uv" > "$p/pb626_uv_lab"
fi
echo "$f" > "$p/scaling_setspeed"
sleep 1
check_point "$f" "$uv"
status=PASS
elapsed=NA
if out=$(busybox time -p sh -c '
    i=0
    while [ "$i" -lt "$3" ]; do
        h=$(sha256sum "$1") || exit 1
        [ "${h%% *}" = "$2" ] || exit 2
        i=$((i+1))
    done
' sh "$file" "$digest" "$rounds" 2>&1); then
    elapsed=$(printf '%s\n' "$out" | awk '$1=="real"{print $2}')
    [ -n "$elapsed" ] || fail 'missing timing'
    [ "$(sha256sum "$random")" = "$(cat /run/pb626-uv-random.sha)" ] || status=HASH_FAIL
else
    status=HASH_FAIL
fi
check_point "$f" "$uv"
# Power samples are separate from the timed workload. No energy claim
# if the USB ADC is unavailable or the battery charge state is changing.
if [ "$power" = 1 ] && [ "$status" = PASS ]; then
    usb=; battery=NA
    for d in /sys/class/power_supply/*; do
        case "$(cat "$d/type" 2>/dev/null || :)" in
            USB) [ "$(cat "$d/online" 2>/dev/null || :)" != 1 ] || usb=$d ;;
            Battery) battery=$d ;;
        esac
    done
    if [ -n "$usb" ] && [ -r "$usb/voltage_now" ] && [ -r "$usb/current_now" ]; then
        sample() {
            v=$(cat "$usb/voltage_now" 2>/dev/null || echo NA)
            c=$(cat "$usb/current_now" 2>/dev/null || echo NA)
            b=$(cat "$battery/status" 2>/dev/null || echo NA)
            bc=$(cat "$battery/current_now" 2>/dev/null || echo NA)
            online=$(cat "$usb/online" 2>/dev/null || echo NA)
            printf 'UV_POWER %s %s %s %s %s %s\n' "$1" "$v" "$c" "$b" "$bc" "$online"
        }
        sleep 1; sample idle
        # Single worker, explicitly reaped before returning to the anchor.
        sh -c 'while :; do sha256sum "$1" >/dev/null || exit 1; done' sh "$file" &
        loadpid=$!
        sleep 1; sample load; sleep 1; sample load; sleep 1; sample load
        kill "$loadpid" 2>/dev/null || :; wait "$loadpid" 2>/dev/null || :; loadpid=
    else
        echo 'UV_POWER unavailable'
    fi
fi
cleanup
trap - EXIT
printf 'UV_RESULT %s %s %s %s\n' "$f" "$uv" "$status" "$elapsed"
