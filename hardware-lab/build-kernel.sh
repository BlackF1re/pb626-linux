#!/usr/bin/env bash
# This patch is deliberately absent from the production kernel manifest.
set -Eeuo pipefail
cd "$(dirname "$0")/.."
bash scripts/build-megi-kernel.sh prepare
git -C linux apply "$PWD/hardware-lab/kernel.patch"
git -C linux diff --check
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
bash scripts/configure-megi-kernel.sh
# Lab uses the production config, explicitly checking the test governors.
for key in CPU_FREQ_GOV_USERSPACE CPU_FREQ_GOV_ONDEMAND CPU_FREQ_STAT; do
    grep -qx "CONFIG_$key=y" linux/.config
done
make -C linux -j"$(nproc)" KCFLAGS=-Wno-error zImage
mkdir -p lab-kernel-cache
cp linux/arch/arm/boot/zImage lab-kernel-cache/pb626-megi-zImage
# Build the same board DTBs; only the backup DTB enters the lab kernel stage.
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
bash scripts/build-megi-variants.sh linux "$work" "$PWD"
cp "$work/pb626-elan-emmc-backup.dtb" lab-kernel-cache/
(cd lab-kernel-cache && sha256sum pb626-megi-zImage pb626-elan-emmc-backup.dtb > SHA256SUMS)
