#!/bin/sh
# For the PB626 UV Lab #2 ONLY. All state is in RAM. Cold reset restores defaults.
set -eu
export LC_ALL=C
PATH=/bin:/sbin:/usr/bin:/usr/sbin
export PATH
p=/sys/devices/system/cpu/cpufreq/policy0
dt=/sys/firmware/devicetree/base
stress=/usr/libexec/pb626-uv-stress
freqs='408000 432000 480000 528000 576000 600000 624000 648000 672000 696000 720000 744000 768000 816000 864000 912000 960000 1008000'
zero=/run/pb626-uv-zero.bin
random=/run/pb626-uv-random.bin
zdigest=2daeb1f36095b44b318410b3f4e8b5d989dcc7bb023d1426c492dab0a3053e74
stage=guard
worker=
trap 'rc=$?; trap - EXIT; if [ -n "$worker" ]; then kill "$worker" 2>/dev/null || :; wait "$worker" 2>/dev/null || :; fi; if [ "$rc" -ne 0 ]; then printf "Q_FAIL stage=%s rc=%s; cold reset required\n" "$stage" "$rc"; fi; exit "$rc"' EXIT
trap 'exit 130' INT TERM HUP
say() { printf 'Q_STAGE %s\n' "$*"; }
die() { printf 'Q_ERROR %s\n' "$*"; exit 1; }
health() {
    dmesg > /run/qualify-dmesg || die 'dmesg unavailable'
    if grep -Eq 'Internal error: Oops|Oops:|Unable to handle kernel (paging request|NULL pointer)|Kernel panic - not syncing|BUG:|Unhandled fault|Bad mode in|undefined instruction' /run/qualify-dmesg || [ "$(( $(cat /proc/sys/kernel/tainted) & 128 ))" != 0 ]; then
        printf 'Q_KERNEL_FAULT\n'; cat /run/qualify-dmesg; die 'kernel fault'
    fi
}
volt() {
    case "$1" in
        408000|432000) echo 950000;; 480000) echo 975000;; 528000) echo 1000000;;
        576000|600000) echo 1050000;; 624000|648000) echo 1075000;; 672000) echo 1100000;;
        696000|720000|744000) echo 1125000;; 768000) echo 1150000;; 816000) echo 1175000;;
        864000) echo 1200000;; 912000|960000) echo 1250000;; 1008000) echo 1300000;;
        *) die "unexpected frequency $1";;
    esac
}
check() {
    cf=$(cat "$p/scaling_cur_freq"); cv=$(cat "$rail/microvolts")
    [ "$cf" = "$1" ] && [ "$cv" = "$2" ] || die "readback expected=$1/$2 actual=$cf/$cv"
}
point() {
    printf '%s\n' "$1" > "$p/scaling_setspeed"
    sleep 0.05
    check "$1" "$(volt "$1")"
}
sha_check() {
    h=$(sha256sum "$zero") || die 'zero SHA command'
    [ "${h%% *}" = "$zdigest" ] || die "zero SHA mismatch: $h"
    h=$(sha256sum "$random") || die 'random SHA command'
    [ "${h%% *}" = "$rdigest" ] || die "random SHA mismatch: $h"
}
thermal() {
    for t in /sys/class/thermal/thermal_zone*; do
        [ -r "$t/temp" ] || continue
        printf 'Q_TEMP %s %s\n' "$(cat "$t/type")" "$(cat "$t/temp")"
    done
}
# Never proceed on a native DT, the wrong lab revision or a storage-exposing DT.
[ "$(cat /etc/pb626-uv-build)" = 4e0b9458142a765804a81554ef9fe99a870b4acc ] || die 'wrong lab build'
[ "$(tr -d '\000' < "$dt/chosen/pb626,emmc-backup")" = uv-lab-v2 ] || die 'wrong DT marker'
[ ! -e "$dt/chosen/pb626,emmc-root" ] || die 'native DT'
for node in 1c11000 1c0f000; do
    [ "$(tr -d '\000' < "$dt/soc/mmc@$node/status")" = disabled ] || die 'MMC DT enabled'
done
for disk in /dev/mmcblk*; do [ ! -b "$disk" ] || die 'MMC block device exposed'; done
for disk in /sys/block/mmcblk*; do [ ! -e "$disk" ] || die 'MMC sysfs device exposed'; done
if grep -q '/dev/mmcblk' /proc/mounts; then die 'MMC mounted'; fi
[ "$(cat /proc/sys/kernel/panic_on_oops)" = 1 ] || die 'panic_on_oops not enabled'
[ "$(cat /proc/sys/kernel/panic)" = 0 ] || die 'unexpected panic policy'
[ -w "$p/pb626_uv_lab" ] && [ -x "$stress" ] || die 'lab interface missing'
[ "$(cat "$p/scaling_available_frequencies" | xargs)" = "$freqs" ] || die 'wrong OPP grid'
rail=
for d in /sys/class/regulator/regulator*; do
    [ "$(cat "$d/name" 2>/dev/null || :)" != vdd-cpu ] || rail=$d
done
[ -n "$rail" ] && [ -r "$rail/microvolts" ] || die 'CPU rail unavailable'
[ ! -e /run/qualify-75-started ] || die 'already attempted; cold reboot required'
touch /run/qualify-75-started
health
say 'baseline at nominal anchor'
/usr/libexec/pb626-uv-trial.sh prepare
check 408000 1000000
rdigest=$(sha256sum "$random"); rdigest=${rdigest%% *}
sha_check
health
# The lab write interface accepts only inactive OPPs while at 408 or 432 MHz.
# Adjust all others at 408, including 432, then adjust 408 while at 432.
stage=profile
say 'install all 18 candidate OPPs in RAM'
for f in $freqs; do
    [ "$f" = 408000 ] && continue
    v=$(volt "$f")
    say "set OPP $f $v"
    printf '%s %s\n' "$f" "$v" > "$p/pb626_uv_lab"
done
say 'activate 432000 / 950000'; point 432000; health
printf '408000 950000\n' > "$p/pb626_uv_lab"
say 'activate 408000 / 950000'; point 408000; health
# Fixed-frequency endurance, 8 x 15 s per point. Every block checks both digests.
stage=fixed
for f in $freqs; do
    say "fixed $f $(volt "$f")"; point "$f"; health
    for n in $(seq 1 8); do
        say "fixed $f block $n/8"; "$stress" 15
        check "$f" "$(volt "$f")"; sha_check; health; thermal
    done
    printf 'Q_FIXED_PASS %s\n' "$f"
done
# Every ordered distinct pair; log setup and target separately before changing frequency.
stage=pairs
count=0
for src in $freqs; do
    for dst in $freqs; do
        [ "$src" = "$dst" ] && continue
        say "pair setup $src -> $dst"; point "$src"; health
        say "pair target $src -> $dst"; point "$dst"
        "$stress" --selftest; check "$dst" "$(volt "$dst")"; sha_check; health
        count=$((count+1)); printf 'Q_PAIR_PASS %s/306 %s %s\n' "$count" "$src" "$dst"
    done
done
[ "$count" = 306 ] || die 'pair count'
# Deterministic pseudorandom transitions during checked mixed workload.
stage=random
seed=12345
for n in $(seq 1 50); do
    say "loaded random block $n/50"
    "$stress" 12 & worker=$!
    for j in $(seq 1 15); do
        if ! kill -0 "$worker" 2>/dev/null; then
            rc=0; wait "$worker" || rc=$?; worker=
            die "loaded worker ended before transitions finished rc=$rc"
        fi
        seed=$(( (seed*25173+13849) % 65536 )); idx=$((seed%18))
        set -- $freqs; shift "$idx"; f=$1
        say "loaded transition $n/$j -> $f"; point "$f"; health
        sleep 0.15
    done
    rc=0; wait "$worker" || rc=$?; worker=
    [ "$rc" = 0 ] || die "loaded worker rc=$rc"
    sha_check; health; thermal
    printf 'Q_RANDOM_PASS %s/50\n' "$n"
done
# Test production-like ondemand. Do not compare asynchronous frequency and voltage reads.
stage=ondemand
say 'enable ondemand and set production-like tuning'
printf '408000\n' > "$p/scaling_min_freq"
printf '1008000\n' > "$p/scaling_max_freq"
printf 'ondemand\n' > "$p/scaling_governor"
[ "$(cat "$p/scaling_governor")" = ondemand ] || die 'ondemand unavailable'
knobs=
for d in /sys/devices/system/cpu/cpufreq/ondemand "$p/ondemand"; do
    [ ! -w "$d/sampling_rate" ] || knobs=$d
done
[ -n "$knobs" ] || die 'ondemand knobs unavailable'
rate=20000
if [ -r "$knobs/sampling_rate_min" ]; then
    minimum=$(cat "$knobs/sampling_rate_min"); [ "$minimum" -le "$rate" ] || rate=$minimum
fi
printf '%s\n' "$rate" > "$knobs/sampling_rate"
printf '80\n' > "$knobs/up_threshold"
rate=$(cat "$knobs/sampling_rate"); [ "$rate" -gt 0 ] || die 'bad sampling rate'
factor=$(((100000+rate-1)/rate)); [ "$factor" -le 5 ] || factor=5
printf '%s\n' "$factor" > "$knobs/sampling_down_factor"
printf 'Q_GOV rate=%s threshold=%s factor=%s\n' "$rate" "$(cat "$knobs/up_threshold")" "$(cat "$knobs/sampling_down_factor")"
[ ! -r "$p/stats/time_in_state" ] || { echo Q_RESIDENCY_BEFORE; cat "$p/stats/time_in_state"; }
for n in $(seq 1 75); do
    say "ondemand idle/load $n/75"
    sleep 3; health
    "$stress" 5; sha_check; health; thermal
    printf 'Q_ONDEMAND_PASS %s/75\n' "$n"
done
[ ! -r "$p/stats/time_in_state" ] || { echo Q_RESIDENCY_AFTER; cat "$p/stats/time_in_state"; }
health
printf 'Q_PASS UV75 fixed=18 pairs=306 random=50 ondemand=75\n'
# No voltage writes on exit, even on failure. Cold power-cycle to restore nominal OPPs.
