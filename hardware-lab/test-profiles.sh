#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Recompute profiles from the recorded CSV, not from the production DTS.
csv=hardware-lab/results/2026-12-10/pb626-uv-v2.csv
for spec in nominal:0 individual:75 distribution:150; do
    name=${spec%:*}; margin=${spec#*:}
    diff -u "hardware-lab/profiles/$name.txt" <(awk -F, -v name="$name" -v margin="$margin" 'NR>1 {v=$3+margin; if(name=="nominal" || v>$2)v=$2; print $1*1000,v*1000}' "$csv")
done
diff -u hardware-lab/profiles/distribution.txt <(sed -nE 's/^[[:space:]]*<([0-9]+) ([0-9]+)>[,;]$/\1 \2/p' board/megi/elan-emmc-native.fragment | tac)
if grep -Eq 'hardware-lab|pb626-uv-lab' scripts/build/kernel-patches.list; then
    echo 'Lab patch must not enter the production manifest' >&2
    exit 1
fi
grep -qx 'Q_PASS UV75 fixed=18 pairs=306 random=50 ondemand=75' hardware-lab/results/2026-12-10/uv75-qualification.log
grep -qx 'Q_EXIT=0' hardware-lab/results/2026-12-10/uv75-qualification.log
test "$(grep -c '^Q_PAIR_PASS ' hardware-lab/results/2026-12-10/uv75-qualification.log)" = 306
test "$(grep '^Q_PAIR_PASS ' hardware-lab/results/2026-12-10/uv75-qualification.log | awk '{print $3,$4}' | sort -u | wc -l)" = 306
test "$(grep -c '^Q_FIXED_PASS ' hardware-lab/results/2026-12-10/uv75-qualification.log)" = 18
test "$(grep -c '^Q_STAGE loaded transition ' hardware-lab/results/2026-12-10/uv75-qualification.log)" = 750
test "$(grep -c '^Q_ONDEMAND_PASS ' hardware-lab/results/2026-12-10/uv75-qualification.log)" = 75
(cd hardware-lab/results/2026-12-10 && sha256sum -c SHA256SUMS && printf '%s\n' '2060a9bcb9c0044004e9b05b3231ca7b2253dee217d763d5c584f04015341224  qualify-75-original.sh' | sha256sum -c -)
if grep -Eq '^(Q_ERROR|Q_FAIL|Q_KERNEL_FAULT|UV_STRESS_FAIL|UV_ERROR)' hardware-lab/results/2026-12-10/uv75-qualification.log; then
    echo 'Archived qualification contains a failure marker' >&2
    exit 1
fi
echo 'PASS measured profiles, native DTS and archived qualification counts'
