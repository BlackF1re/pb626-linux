#!/usr/bin/env bash
# CPU-only renderer tests; no /dev/video0 access and no waveform output.
set -Eeuo pipefail
export LC_ALL=C
repo=$(cd "$(dirname "$0")/.." && pwd)
uapi=$(realpath "${1:?kernel UAPI}")
out=$(realpath -m "${2:?output directory}")
arch=${3:?expected architecture}
test "$(dpkg --print-architecture)" = "$arch"
mkdir -p "$out"
read -ra cppflags <<< "$(dpkg-buildflags --get CPPFLAGS)"
read -ra cflags <<< "$(dpkg-buildflags --get CFLAGS)"
read -ra ldflags <<< "$(dpkg-buildflags --get LDFLAGS)"
printf 'profile\ttext\tdata\tbss\n' >"$out/sections.tsv"
cc -v >"$out/compiler.txt" 2>&1
for profile in unpacked packed; do
    extra=()
    if [ "$profile" = packed ]; then extra=(-DPB626_PACKED_TRANSITIONS); fi
    cc "${cppflags[@]}" "${cflags[@]}" "${ldflags[@]}" -Wl,-z,max-page-size=4096 \
        -O3 -Wall -Wextra -Werror -I "$uapi" "${extra[@]}" \
        "$repo/display/test-pb626-epd.c" -o "$out/test-$profile"
    "$out/test-$profile"
    size "$out/test-$profile" | awk -v p="$profile" 'NR==2{printf "%s\t%s\t%s\t%s\n",p,$1,$2,$3}' >>"$out/sections.tsv"
    readelf -h -l -A "$out/test-$profile" >"$out/$profile-elf.txt"
done
# QEMU validates the ARM executable and exact renderer tests, not speed.
if [ "$arch" = amd64 ]; then
    printf 'repeat,profile,pattern,style,renderer_bytes,ns_per_frame\n' >"$out/host-bench.csv"
    for repeat in 1 2 3 4 5; do
        profiles=(unpacked packed)
        if ((repeat % 2 == 0)); then profiles=(packed unpacked); fi
        for profile in "${profiles[@]}"; do
            PB626_BENCH_TRANSITIONS=1 "$out/test-$profile" |
                awk -v r="$repeat" -v p="$profile" 'NR>1{print r "," p "," $0}' >>"$out/host-bench.csv"
        done
    done
    cat "$out/host-bench.csv"
fi
cp "$repo/scripts/run-epd-bench.sh" "$out/run-epd-bench.sh"
cat "$out/sections.tsv"
