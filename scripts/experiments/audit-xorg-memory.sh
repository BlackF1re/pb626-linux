#!/usr/bin/env bash
# Disposable Debian test environment only. Never start a second server on a book.
set -Eeuo pipefail
export LC_ALL=C
[ "${PB626_XORG_AUDIT_ISOLATED:-}" = 1 ] && [ "$(id -u)" = 0 ] || {
    echo "Run only as root in the disposable audit container" >&2; exit 2;
}
repo=$(cd "$(dirname "$0")/../.." && pwd)
out=$(realpath -m "${1:?output directory}")
mkdir -p "$out"
work=$(mktemp -d)
pid= a= b=
cleanup() {
    for p in "$a" "$b" "$pid"; do
        if [ -n "$p" ]; then kill "$p" 2>/dev/null || :; wait "$p" 2>/dev/null || :; fi
    done
    a= b= pid=
}
trap 'cleanup; rm -rf "$work"' EXIT
export DISPLAY=:93
[ ! -e /tmp/.X93-lock ] && [ ! -e /tmp/.X11-unix/X93 ]
export XAUTHORITY="$work/auth"
touch "$XAUTHORITY"
chmod 600 "$XAUTHORITY"
xauth add "$DISPLAY" MIT-MAGIC-COOKIE-1 "$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')"
version=$(dpkg-query -W -f='${source:Version}' xserver-xorg-core)
dpkg-query -W xserver-xorg-core xserver-xorg-video-dummy xserver-xorg-input-evdev >"$out/packages.txt"
dpkg-buildflags --status >"$out/buildflags.txt" 2>&1
printf 'profile\tdepth\tvideoram_kib\trepeat\tidle_pss_kib\tloaded_pss_kib\tidle_anon_kib\tloaded_anon_kib\n' >"$out/memory.tsv"
printf 'profile\tbinary_bytes\ttext\tdata\tbss\n' >"$out/elf.tsv"
smaps() {
    awk '/^Pss:/{p=$2} /^Pss_Anon:/{a=$2} END{if(p=="")exit 1; print p,a}' "/proc/$pid/smaps_rollup"
}
elf_report() {
    local profile=$1 binary=$2
    size "$binary" | awk -v p="$profile" -v b="$(stat -c %s "$binary")" 'NR==2{printf "%s\t%s\t%s\t%s\t%s\n",p,b,$1,$2,$3}' >>"$out/elf.tsv"
    readelf -h -l -d "$binary" >"$out/$profile-elf.txt"
    ldd "$binary" >"$out/$profile-libraries.txt"
}
measure() {
    local profile=$1 binary=$2 modules=$3 depth=$4 ram=$5 rep=$6
    local dir="$out/$profile-$depth-$ram-$rep" ip ia lp la ready=no
    mkdir -p "$dir"
    sed "s/VideoRam 4096/VideoRam $ram/" "$repo/display/xorg-debian.conf" >"$dir/xorg.conf"
    "$binary" "$DISPLAY" -depth "$depth" -config "$dir/xorg.conf" \
        -modulepath "$modules" -logfile "$dir/Xorg.log" -auth "$XAUTHORITY" \
        -nolisten tcp -noreset -sharevts -novtswitch >"$dir/stdout" 2>&1 & pid=$!
    for _ in $(seq 1 50); do
        if xdpyinfo >"$dir/xdpyinfo" 2>/dev/null; then ready=yes; break; fi
        kill -0 "$pid" 2>/dev/null || break
        sleep .1
    done
    if [ "$ready" != yes ]; then tail -30 "$dir/Xorg.log" >&2 || :; return 1; fi
    grep -q 'dimensions:    760x1024' "$dir/xdpyinfo"
    grep -q "depth of root window:    $depth planes" "$dir/xdpyinfo"
    for ext in RENDER MIT-SHM DAMAGE XFIXES RANDR XInputExtension XKEYBOARD XTEST X-Resource; do
        grep -q "^    $ext$" "$dir/xdpyinfo"
    done
    sleep .5
    read -r ip ia < <(smaps)
    xterm -geometry 52x20+0+0 -title PB626-A -e sh -c 'printf "PocketBook benchmark\n"; seq 1 15; sleep 30' >"$dir/xterm-a.log" 2>&1 & a=$!
    xterm -geometry 52x20+330+450 -title PB626-B -e sh -c 'printf "PocketBook benchmark\n"; seq 1 15; sleep 30' >"$dir/xterm-b.log" 2>&1 & b=$!
    for _ in $(seq 1 50); do
        xwininfo -root -tree >"$dir/windows"
        if grep -q PB626-A "$dir/windows" && grep -q PB626-B "$dir/windows"; then break; fi
        sleep .1
    done
    grep -q PB626-A "$dir/windows"; grep -q PB626-B "$dir/windows"
    sleep .5
    read -r lp la < <(smaps)
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$profile" "$depth" "$ram" "$rep" "$ip" "$lp" "$ia" "$la" | tee -a "$out/memory.tsv"
    cleanup
}
stock=/usr/lib/xorg/Xorg
stockmodules=/usr/lib/xorg/modules
elf_report stock "$stock"
for rep in 1 2 3; do
    for depth in 16 24; do
        for ram in 4096 3200 3072; do
            measure stock "$stock" "$stockmodules" "$depth" "$ram" "$rep"
        done
    done
done
[ "${PB626_XORG_BUILD:-1}" = 1 ] || exit 0
cd "$work"
apt-get source "xorg-server=$version"
src=$(find "$work" -maxdepth 1 -type d -name 'xorg-server-*' -print -quit)
test -n "$src"
if [ ! -x "$src/configure" ]; then (cd "$src" && autoreconf -fi); fi
# Rebuild from exactly the installed Debian source; compare O2 vs Os with
# identical configure settings, then remove only the three proposed features.
# This is an independent autotools baseline, not a claim of bit-for-bit Debian packaging.
common=(--prefix=/usr --libdir=/usr/lib --with-module-dir=/usr/lib/xorg/modules
    --enable-xorg --disable-xvfb --disable-xnest --disable-xephyr
    --enable-dri2 --enable-dri3 --enable-composite --enable-mitshm --enable-xres
    --enable-systemd-logind)
for profile in o2 os os-nogl; do
    mkdir -p "$work/$profile" "$out/$profile"
    (
        cd "$work/$profile"
        opt=-Os; [ "$profile" != o2 ] || opt=-O2
        features=(--enable-glamor --enable-glx --enable-xvmc)
        if [ "$profile" = os-nogl ]; then features=(--disable-glamor --disable-glx --disable-xvmc); fi
        export CPPFLAGS="$(dpkg-buildflags --get CPPFLAGS)"
        export CFLAGS="$(dpkg-buildflags --get CFLAGS) $opt"
        export LDFLAGS="$(dpkg-buildflags --get LDFLAGS)"
        "$src/configure" "${common[@]}" "${features[@]}"
        make -j"${PB626_XORG_JOBS:-4}"
        make DESTDIR="$work/$profile/stage" install
    ) >"$out/$profile/build.log" 2>&1 || { tail -80 "$out/$profile/build.log" >&2; exit 1; }
    cp "$work/$profile/config.log" "$out/$profile/"
    stage="$work/$profile/stage"
    binary=$(find "$stage/usr" -type f -name Xorg -print -quit)
    test -n "$binary"
    strip "$binary"
    elf_report "$profile" "$binary"
    modules="$stage/usr/lib/xorg/modules,$stockmodules"
    # Board packages are not replaced: candidate uses its own server modules
    # with installed dummy/evdev drivers as ABI-compatible fallbacks.
    for rep in 1 2 3; do
        for depth in 16 24; do measure "$profile" "$binary" "$modules" "$depth" 4096 "$rep"; done
    done
done
cat "$out/elf.tsv"
cat "$out/memory.tsv"
