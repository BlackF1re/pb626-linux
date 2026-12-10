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
health() {
    dmesg > /run/pb626-uv-dmesg || fail 'dmesg unavailable'
    if grep -Eq 'Internal error: Oops|Oops:|Unable to handle kernel (paging request|NULL pointer)|Kernel panic - not syncing|BUG:|Unhandled fault|Bad mode in|undefined instruction' /run/pb626-uv-dmesg ||
       [ "$(( $(cat /proc/sys/kernel/tainted) & 128 ))" != 0 ]; then
        echo 'UV_KERNEL_FAULT'
        cat /run/pb626-uv-dmesg
        # Do not touch DVFS or continue in potentially corrupted kernel.
        trap - EXIT
        exit 90
    fi
}
[ "$(cat /proc/sys/kernel/panic_on_oops)" = 1 ] || fail 'panic_on_oops not enabled'
[ -w "$p/pb626_uv_lab" ] || fail 'not opt-in UV recovery'
for disk in /dev/mmcblk*; do [ ! -b "$disk" ] || fail "MMC exposed"; done
[ "$(tr -d '\000' </sys/firmware/devicetree/base/chosen/pb626,emmc-backup)" = uv-lab-v2 ] || fail "wrong lab"
for d in /sys/class/regulator/regulator*; do
    [ "$(cat "$d/name" 2>/dev/null || :)" != vdd-cpu ] || rail=$d
done
[ -n "$rail" ] && [ -r "$rail/microvolts" ] || fail 'DCDC2 readback unavailable'
check_point() {
    actual_f=$(cat "$p/scaling_cur_freq")
    actual_uv=$(cat "$rail/microvolts")
    [ "$actual_f" = "$1" ] || fail "frequency readback mismatch: expected $1 actual $actual_f"
    [ "$actual_uv" = "$2" ] || fail "voltage readback mismatch: expected $2 actual $actual_uv"
}
a=408000
anchor() {
    echo "$a" > "$p/scaling_setspeed"
    check_point "$a" 1000000
}
if [ "$1" = prepare ]; then
    health
    echo userspace > "$p/scaling_governor"
    anchor
    dd if=/dev/zero of="$file" bs=1M count=8 2>/dev/null
    dd if=/dev/urandom of="$random" bs=1M count=2 2>/dev/null
    sha256sum "$random" > /run/pb626-uv-random.sha
    [ "$(sha256sum "$file" | awk '{print $1}')" = "$digest" ] || fail 'RAM baseline'
    echo "UV_READY $(cat /etc/pb626-uv-build) $(cat "$p/scaling_available_frequencies")"
    exit 0
fi
[ "$1" = trial ] && [ "$#" = 6 ] || fail 'usage'
f=$2; uv=$3; nominal=$4; rounds=$5; mode=$6
[ "$rounds" = 2 ] || fail 'round count'
case "$mode" in
    baseline|scan) duration=3; cycles=3; power=0 ;;
    confirm) duration=30; cycles=12; power=0 ;;
    power) duration=3; cycles=3; power=1 ;;
    *) fail 'unknown mode' ;;
esac
health
[ "$uv" -ge 700000 ] && [ "$uv" -le "$nominal" ] || fail 'voltage bounds'
[ -f "$file" ] && [ -f /run/pb626-uv-random.sha ] || fail 'prepare first'
[ "$(cat "$p/scaling_governor")" = userspace ] || fail 'governor changed'
[ "$f" != 408000 ] || a=432000
anchor
cleanup() {
    if [ -n "$loadpid" ]; then kill "$loadpid" 2>/dev/null || :; wait "$loadpid" 2>/dev/null || :; loadpid=; fi
    anchor
    if [ "$f" != "$a" ]; then
        printf '%s %s\n' "$f" "$nominal" > "$p/pb626_uv_lab"
    fi
}
trap 'rc=$?; health; cleanup; exit "$rc"' EXIT
if [ "$f" != "$a" ]; then
    printf '%s %s\n' "$f" "$uv" > "$p/pb626_uv_lab"
fi
echo "UV_STAGE transition"
echo "$f" > "$p/scaling_setspeed"
sleep 0.25
check_point "$f" "$uv"
health
echo "UV_STAGE sha"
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
health
if [ "$status" = PASS ]; then
    echo "UV_STAGE mixed"
    if /usr/libexec/pb626-uv-stress "$duration"; then :; else status=STRESS_FAIL; fi
fi
health
if [ "$status" = PASS ]; then
    echo "UV_STAGE transitions"
    for n in $(seq 1 "$cycles"); do
        anchor
        echo "$f" > "$p/scaling_setspeed"
        check_point "$f" "$uv"
        if ! /usr/libexec/pb626-uv-stress --selftest; then status=STRESS_FAIL; break; fi
        sleep 0.15
    done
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
        echo "UV_STAGE power"
        sleep 1; for n in $(seq 1 10); do sample idle; sleep 0.2; done
        # Single worker, explicitly reaped before returning to the anchor.
        /usr/libexec/pb626-uv-stress 12 &
        loadpid=$!
        sleep 1; for n in $(seq 1 20); do sample load; sleep 0.25; done
        if wait "$loadpid"; then :; else status=STRESS_FAIL; fi; loadpid=
    else
        echo 'UV_POWER unavailable'
    fi
fi
health
cleanup
trap - EXIT
health
printf 'UV_RESULT %s %s %s %s\n' "$f" "$uv" "$status" "$elapsed"
