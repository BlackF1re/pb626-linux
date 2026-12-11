#!/usr/bin/env bash
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"
out="$PWD/hardware-lab-kit"
test ! -e "$out"
mkdir -p "$out"/{host,recovery,fel-inputs}
work=$(mktemp -d)
trap 'sudo rm -rf "$work"' EXIT
# Same-run lab kernel, common FEL tools and signed BusyBox from recovery.
test "$(cat lab-kernel-stage/BUILD-COMMIT)" = "$(git rev-parse HEAD)"
(cd lab-kernel-stage && sha256sum -c SHA256SUMS)
(cd fel-host && sha256sum -c SHA256SUMS)
(cd windows-host && sha256sum -c SHA256SUMS)
test "$(cat fel-host/BUILD-COMMIT)" = "$(git rev-parse HEAD)"
bash scripts/build/build-debian-recovery.sh lab-kernel-stage "$work/stock" "$PWD/recovery-payload"
test "$(cat "$work/stock/recovery/BUILD-COMMIT")" = "$(git rev-parse HEAD)"
root="$work/root"
mkdir "$root"
gzip -dc "$work/stock/recovery/pb626-megi-initramfs.cpio.gz" | (cd "$root" && sudo cpio -id --quiet)
sudo rm -f "$root/usr/libexec/"*
sudo install -m 755 hardware-lab/init "$root/init"
sudo install -m 755 hardware-lab/trial.sh "$root/usr/libexec/pb626-uv-trial.sh"
sudo install -m 755 hardware-lab/qualify.sh "$root/usr/libexec/pb626-qualify.sh"
sudo install -d "$root/usr/share/pb626-hardware-lab"
sudo install -m 644 hardware-lab/profiles/*.txt "$root/usr/share/pb626-hardware-lab/"
# Make the health check explicit even with BusyBox standalone ash disabled.
sudo qemu-arm "$root/bin/busybox" --list | grep -Fxq dmesg
sudo ln -sf busybox "$root/bin/dmesg"
printf 'pb626-hardware-lab-v1\n' | sudo tee "$root/etc/pb626-image-id" >/dev/null
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -fno-tree-vectorize -mfpu=neon -mfloat-abi=hard -static hardware-lab/stress.c -o "$work/stress"
qemu-arm -cpu cortex-a8 "$work/stress" --selftest
if qemu-arm -cpu cortex-a8 "$work/stress" --corrupt; then echo 'corruption undetected'; exit 1; else test "$?" = 11; fi
sudo install -m 755 "$work/stress" "$root/usr/libexec/pb626-uv-stress"
git rev-parse HEAD | sudo tee "$root/etc/pb626-uv-build" >/dev/null
sudo qemu-arm "$root/bin/busybox" sh -n "$root/init"
sudo qemu-arm "$root/bin/busybox" sh -n "$root/usr/libexec/pb626-uv-trial.sh"
sudo qemu-arm "$root/bin/busybox" sh -n "$root/usr/libexec/pb626-qualify.sh"
test "$(sudo find "$root/usr/libexec" -maxdepth 1 -type f -printf '%f\n' | LC_ALL=C sort | xargs)" = "pb626-qualify.sh pb626-uv-stress pb626-uv-trial.sh"
ram="$out/recovery/pb626-megi-initramfs.cpio.gz"
(cd "$root" && sudo find . -print0 | sudo cpio --null -o --format=newc --quiet) | gzip -n -9 > "$ram"
test "$(stat -c %s "$ram")" -lt 4194304
cp "$work/stock/recovery/"{BUILD-COMMIT,pb626-megi-zImage,DEBIAN-BUSYBOX-COPYRIGHT} "$out/recovery/"
dtb="$out/recovery/pb626-uv.dtb"
cp "$work/stock/recovery/pb626-elan-emmc-backup.dtb" "$dtb"
read -r -a opps <<< "$(tac hardware-lab/profiles/nominal.txt | xargs)"
test "${#opps[@]}" -eq 36
fdtput -t u "$dtb" /cpus/cpu@0 operating-points "${opps[@]}"
fdtput -t s "$dtb" /chosen pb626,emmc-backup uv-lab-v2
fdtput -t s "$dtb" /soc/mmc@1c11000 status disabled
fdtput -t s "$dtb" /soc/mmc@1c0f000 status disabled
rail=/soc/i2c@1c2ac00/pmic@34/regulators/dcdc2
test "$(fdtget -t s "$dtb" "$rail" regulator-name)" = vdd-cpu
test "$(fdtget -t x "$dtb" /cpus/cpu@0 cpu-supply)" = "$(fdtget -t x "$dtb" "$rail" phandle)"
fdtput -t u "$dtb" "$rail" regulator-min-microvolt 700000
fdtput -t x "$dtb" /chosen linux,initrd-end "$(printf '%x' "$((0x45000000+$(stat -c %s "$ram")))")"
cp -a windows-host/. "$out/host/"
cp fel-host/direct-entry.bin "$out/host/"
python3 scripts/fel/prepare-fel-inputs.py --host fel-host --output "$work/fel"
cp "$work/fel/pb626-spl.bin" "$out/fel-inputs/"
cp scripts/windows/windows-fel.py hardware-lab/pb626-uv-lab.py hardware-lab/HardwareLab.ps1 "$out/"
cp hardware-lab/serial-recovery.py "$out/"
cp hardware-lab/README.md "$out/README.md"
cp -a hardware-lab/profiles "$out/"
# No native DTB, installation/restore program or production rootfs in this kit.
test "$(find "$out/recovery" -maxdepth 1 -type f -name '*.dtb' -printf '%f\n')" = pb626-uv.dtb
cp LICENSE "$out/"
printf 'pyserial==3.5 --hash=sha256:c4451db6ba391ca6ca299fb3ec7bae67a5c55dde170964c7a14ceefec02f2cf0\n' > "$work/requirements"
python3 -m pip download --no-deps --only-binary=:all: --require-hashes -r "$work/requirements" -d "$work"
python3 -m zipfile -e "$work/pyserial-3.5-py2.py3-none-any.whl" "$out"
(cd "$out" && find . -type f ! -path ./SHA256SUMS -printf '%P\0' | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS && sha256sum -c SHA256SUMS)
PYTHONDONTWRITEBYTECODE=1 python3 "$out/pb626-uv-lab.py" validate --kit "$out"
