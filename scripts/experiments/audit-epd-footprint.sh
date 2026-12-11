#!/usr/bin/env bash
# CPU-only renderer tests; no /dev/video0 access and no waveform output.
set -Eeuo pipefail
export LC_ALL=C
repo=$(cd "$(dirname "$0")/../.." && pwd)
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
cp "$repo/scripts/experiments/run-epd-bench.sh" "$out/run-epd-bench.sh"
# QEMU validates the ARM executable and exact renderer tests, not speed.
if [ "$arch" = amd64 ]; then
    sh "$out/run-epd-bench.sh" > "$out/host-bench.csv"
    cat "$out/host-bench.csv"
fi
cat "$out/sections.tsv"
