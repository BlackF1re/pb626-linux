#!/bin/sh
# Runs two offline test executables, not the display worker.
# No changes to services, device nodes, governor, temperature or firmware.
set -eu
export LC_ALL=C
cd "$(dirname "$0")"
printf 'repeat,profile,pattern,style,renderer_bytes,ns_per_frame\n'
for repeat in 1 2 3 4 5; do
    if [ $((repeat % 2)) -eq 0 ]; then profiles='packed unpacked'; else profiles='unpacked packed'; fi
    for profile in $profiles; do
        PB626_BENCH_TRANSITIONS=1 "./test-$profile" |
            awk -v r="$repeat" -v p="$profile" 'NR>1{print r "," p "," $0}'
    done
done
