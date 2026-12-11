#!/usr/bin/env bash
# The laboratory patch and outputs are deliberately separate from Firmware.
set -Eeuo pipefail
cd "$(dirname "$0")/.."
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
prepare() {
    bash scripts/build/build-megi-kernel.sh prepare
    git -C linux apply "$PWD/hardware-lab/kernel.patch"
    git -C linux diff --check
    bash scripts/build/configure-megi-kernel.sh
    for key in CPU_FREQ_GOV_USERSPACE CPU_FREQ_GOV_ONDEMAND CPU_FREQ_STAT; do
        grep -qx "CONFIG_$key=y" linux/.config
    done
}
compile() {
    make -C linux -j"$(nproc)" CC="${PB626_KERNEL_CC:-arm-linux-gnueabihf-gcc}" KCFLAGS=-Wno-error zImage
    mkdir -p lab-kernel-cache
    cp linux/arch/arm/boot/zImage lab-kernel-cache/pb626-megi-zImage
    (cd lab-kernel-cache && sha256sum pb626-megi-zImage > SHA256SUMS)
}
dtb() (
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    bash scripts/build/build-megi-variants.sh linux "$work" "$PWD" backup-only
    mkdir -p lab-dtb-cache
    cp "$work/pb626-elan-emmc-backup.dtb" lab-dtb-cache/
    (cd lab-dtb-cache && sha256sum pb626-elan-emmc-backup.dtb > SHA256SUMS)
)
case "${1:-all}" in
    prepare) prepare ;;
    compile) compile ;;
    dtb) dtb ;;
    all) prepare; compile; dtb ;;
    *) echo 'Usage: hardware-lab/build-kernel.sh [prepare|compile|dtb|all]' >&2; exit 2 ;;
esac
