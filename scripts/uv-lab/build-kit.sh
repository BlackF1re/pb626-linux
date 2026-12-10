#!/usr/bin/env bash
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"
out="$PWD/uv-kit"
test ! -e "$out"
mkdir -p "$out"/{host,recovery,fel-inputs}
work=$(mktemp -d)
trap 'sudo rm -rf "$work"' EXIT
# Same-run kernel, tools and signed BusyBox from the existing recovery builder.
(cd fel-host && sha256sum -c SHA256SUMS)
(cd windows-host && sha256sum -c SHA256SUMS)
test "$(cat fel-host/BUILD-COMMIT)" = "$(git rev-parse HEAD)"
bash scripts/build-debian-recovery.sh kernel-stage "$work/stock"
test "$(cat "$work/stock/recovery/BUILD-COMMIT")" = "$(git rev-parse HEAD)"
root="$work/root"
mkdir "$root"
gzip -dc "$work/stock/recovery/pb626-megi-initramfs.cpio.gz" | (cd "$root" && sudo cpio -id --quiet)
sudo rm -f "$root/usr/libexec/"*
sudo install -m 755 scripts/uv-lab/init "$root/init"
sudo install -m 755 scripts/restore/pb626-uv-trial.sh "$root/usr/libexec/"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -fno-tree-vectorize -mfpu=neon -mfloat-abi=hard -static scripts/uv-lab/stress.c -o "$work/stress"
qemu-arm -cpu cortex-a8 "$work/stress" --selftest
if qemu-arm -cpu cortex-a8 "$work/stress" --corrupt; then echo 'corruption undetected'; exit 1; else test "$?" = 11; fi
sudo install -m 755 "$work/stress" "$root/usr/libexec/pb626-uv-stress"
git rev-parse HEAD | sudo tee "$root/etc/pb626-uv-build" >/dev/null
sudo qemu-arm "$root/bin/busybox" sh -n "$root/init"
sudo qemu-arm "$root/bin/busybox" sh -n "$root/usr/libexec/pb626-uv-trial.sh"
ram="$out/recovery/pb626-megi-initramfs.cpio.gz"
(cd "$root" && sudo find . -print0 | sudo cpio --null -o --format=newc --quiet) | gzip -n -9 > "$ram"
test "$(stat -c %s "$ram")" -lt 4194304
cp "$work/stock/recovery/"{BUILD-COMMIT,pb626-megi-zImage,DEBIAN-BUSYBOX-COPYRIGHT} "$out/recovery/"
dtb="$out/recovery/pb626-uv.dtb"
cp "$work/stock/recovery/pb626-elan-emmc-backup.dtb" "$dtb"
read -r -a opps <<< "$(fdtget -t u kernel-stage/pb626-elan-emmc-native.dtb /cpus/cpu@0 operating-points)"
test "${#opps[@]}" -eq 36
fdtput -t u "$dtb" /cpus/cpu@0 operating-points "${opps[@]}"
fdtput -t s "$dtb" /chosen pb626,emmc-backup uv-lab-v2
fdtput -t s "$dtb" /soc/mmc@1c11000 status disabled
fdtput -t s "$dtb" /soc/mmc@1c0f000 status disabled
rail=$(python3 scripts/uv-lab/dtb.py "$dtb")
fdtput -t u "$dtb" "$rail" regulator-min-microvolt 700000
fdtput -t x "$dtb" /chosen linux,initrd-end "$(printf '%x' "$((0x45000000+$(stat -c %s "$ram")))")"
cp -a windows-host/. "$out/host/"
cp fel-host/direct-entry.bin "$out/host/"
python3 scripts/prepare-fel-inputs.py --host fel-host --output "$work/fel"
cp "$work/fel/pb626-spl.bin" "$out/fel-inputs/"
cp scripts/windows/{windows-fel.py,pb626-uv-lab.py} "$out/"
cp scripts/installer/serial-recovery.py "$out/"
cp scripts/uv-lab/README.md "$out/README.md"
cp LICENSE "$out/"
printf 'pyserial==3.5 --hash=sha256:c4451db6ba391ca6ca299fb3ec7bae67a5c55dde170964c7a14ceefec02f2cf0\n' > "$work/requirements"
python3 -m pip download --no-deps --only-binary=:all: --require-hashes -r "$work/requirements" -d "$work"
python3 -m zipfile -e "$work/pyserial-3.5-py2.py3-none-any.whl" "$out"
(cd "$out" && find . -type f ! -path ./SHA256SUMS -printf '%P\0' | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS && sha256sum -c SHA256SUMS)
PYTHONDONTWRITEBYTECODE=1 python3 "$out/pb626-uv-lab.py" validate --kit "$out"
