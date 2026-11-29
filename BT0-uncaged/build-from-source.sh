#!/usr/bin/env bash
# Build the source bootloader and cold-path comparison images. No device access.
set -Eeuo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
out=$(realpath -m "${1:?output directory}")
test ! -e "$out"
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export CROSS_COMPILE=arm-linux-gnueabihf-
# This exact revision and board defconfig were used by the historical
# .github/workflows/uboot.yml at 4c985f71d4eb333feed023f9bb0d72e5b2dec58e.
rev=96c08df75f632622c57954940d6a1a6c20062e18
git init -q "$work/u-boot"
git -C "$work/u-boot" fetch -q --depth=1 https://codeberg.org/megi/u-boot.git "$rev"
git -C "$work/u-boot" checkout -q --detach FETCH_HEAD
test "$(git -C "$work/u-boot" rev-parse HEAD)" = "$rev"
cd "$work/u-boot"
# Reproduce the historical source fix, not a binary address patch.
sed -i '/rval &= ~SUNXI_MMC_CLK_DIVIDER_MASK;/{N;s/rval &= ~SUNXI_MMC_CLK_DIVIDER_MASK;\n[[:blank:]]*writel(rval, \&priv->reg->clkcr);/clrbits_le32(\&priv->reg->clkcr, SUNXI_MMC_CLK_DIVIDER_MASK);/;}' drivers/mmc/sunxi_mmc.c
grep -F 'clrbits_le32(&priv->reg->clkcr, SUNXI_MMC_CLK_DIVIDER_MASK);' drivers/mmc/sunxi_mmc.c
# Match the actual hardware-qualified BT0 (Thumb-2 0x3d54, literal 0x3e34).
# Apply at source level; both DM and legacy implementations must agree.
python3 - <<'PY'
from pathlib import Path
p=Path("drivers/mmc/sunxi_mmc.c")
s=p.read_text()
for old,new in (("cfg->b_max = CONFIG_SYS_MMC_MAX_BLK_COUNT;",
                 "cfg->b_max = 4096;"),
                ("cfg->f_max = 52000000;", "cfg->f_max = 25000000;")):
    if s.count(old) not in (1,2):
        raise SystemExit("Unknown MMC source context: " + old)
    s=s.replace(old,new)
p.write_text(s)
PY
cp drivers/mmc/sunxi_mmc.c "$out/sunxi-mmc.c"
cp common/spl/spl_mmc.c "$out/spl-mmc.c"

make pocketbook_touch_lux_3_defconfig
grep -Fx 'CONFIG_SPL=y' .config
cp .config "$out/fel.config"
make -j"$(nproc)" spl/u-boot-spl.bin
# sunxi-spl.bin contains the eGON header; u-boot-spl.bin does not.
make -j"$(nproc)" spl/sunxi-spl.bin
cp spl/sunxi-spl.bin "$out/pb626-fel-spl-source.bin"
"${CROSS_COMPILE}objdump" -d spl/u-boot-spl >"$out/fel-disassembly.txt"
"${CROSS_COMPILE}nm" -n spl/u-boot-spl >"$out/fel-symbols.txt"
# Preserve the source for actual DRAM resume review. The upstream
# revision may or may not already implement the Megi RTC contract.
git grep -n -i -E '53555350|SDR_DPCR|STANDBY_GP|super.standby|cpu_resume' -- arch/arm board/sunxi >"$out/resume-audit.txt" || :
cp arch/arm/mach-sunxi/dram_sun4i.c "$out/"
cp arch/arm/mach-sunxi/board.c "$out/sunxi-board.c"
cp configs/pocketbook_touch_lux_3_defconfig "$out/"
cat "$out/pocketbook_touch_lux_3_defconfig"
cat "$out/resume-audit.txt" | grep -Ei 'sunxi|sun5i|sun4i' | head -n 80 || :
git ls-remote --heads https://codeberg.org/megi/u-boot.git | grep -Ei 'sunxi|pocketbook|master|main|standby|suspend' | head -n 40 || :
# Native candidate: use the existing raw uImage position and the
# existing LRADC hook linked by symbols. Full flash remains gated.
python3 "$here/prepare-source-hook.py" "$PWD"
python3 "$here/prepare-source-led.py" "$PWD"
# Native eMMC-only candidate: keep FEL magic detection, but choose MMC2
# for cold native boot. Never apply this to the RAM FEL candidate above.
python3 - <<'PY'
from pathlib import Path
p=Path("arch/arm/mach-sunxi/board.c")
s=p.read_text()
old="return readb(SPL_ADDR + 0x28);"
assert s.count(old)==1
p.write_text(s.replace(old,"return SUNXI_BOOTED_FROM_MMC2;"))
PY
# Megi's pinned tree is U-Boot 2021.04 and does not ship scripts/config.
# Use the version's own Kconfig names and normalize with olddefconfig.
python3 - <<'PY'
from pathlib import Path
p=Path(".config")
cfg={
    "SPL_LEGACY_IMAGE_SUPPORT":"y",
    "SPL_LEGACY_IMAGE_CRC_CHECK":"y",
    "SYS_MMCSD_RAW_MODE_U_BOOT_USE_SECTOR":"y",
    "SYS_MMCSD_RAW_MODE_U_BOOT_SECTOR":"0x40",
    "SYS_MMCSD_RAW_MODE_U_BOOT_DATA_PART_OFFSET":"0x10",
    "SYS_MMCSD_RAW_MODE_U_BOOT_USE_PARTITION":"n",
    "SPL_LOAD_FIT":"n",
    "MMC_SUNXI_SLOT_EXTRA":"2",
}
lines=[line for line in p.read_text().splitlines()
       if not any(line.startswith("CONFIG_"+k+"=") or line=="# CONFIG_"+k+" is not set" for k in cfg)]
for k,v in cfg.items():
    lines.append("# CONFIG_"+k+" is not set" if v=="n" else "CONFIG_"+k+"="+v)
p.write_text("\n".join(lines)+"\n")
PY
make olddefconfig
grep -Fx 'CONFIG_SYS_MMCSD_RAW_MODE_U_BOOT_SECTOR=0x40' .config
grep -Fx 'CONFIG_SYS_MMCSD_RAW_MODE_U_BOOT_DATA_PART_OFFSET=0x10' .config
grep -Fx 'CONFIG_SPL_LEGACY_IMAGE_SUPPORT=y' .config
grep -Fx 'CONFIG_MMC_SUNXI_SLOT_EXTRA=2' .config
if grep -Fxq 'CONFIG_SPL_OS_BOOT=y' .config; then
    echo 'The native charger handoff requires the raw SPL image jump.' >&2
    exit 1
fi
cp .config "$out/native.config"
make -j"$(nproc)" spl/u-boot-spl.bin spl/sunxi-spl.bin
cp spl/sunxi-spl.bin "$out/BT0-uncaged-cold.bin"
cp spl/u-boot-spl "$out/spl.elf"
"${CROSS_COMPILE}nm" spl/u-boot-spl | grep -E 'pb626_menu_hook|save_boot_params' >"$out/native-symbols.txt"
grep -q pb626_menu_hook "$out/native-symbols.txt"
"${CROSS_COMPILE}objdump" -d spl/u-boot-spl >"$out/native-disassembly.txt"
"${CROSS_COMPILE}nm" -n spl/u-boot-spl >"$out/native-all-symbols.txt"
for symbol in pb626_led_boot_start pb626_led_boot_tick pb626_led_error; do grep -Eq " [Tt] $symbol$" "$out/native-all-symbols.txt"; done
# Validate eGON length/checksum. Both candidates must fit the exact 24 KiB slot.
python3 - "$out" <<'PY'
import pathlib,struct,sys
for p in pathlib.Path(sys.argv[1]).glob("*.bin"):
    b=bytearray(p.read_bytes())
    assert b[4:12]==b"eGON.BT0",p
    n=struct.unpack_from("<I",b,16)[0]
    assert n == len(b) == 24576,p
    want=struct.unpack_from("<I",b,12)[0]
    struct.pack_into("<I",b,12,0x5f0a6c39)
    assert sum(struct.unpack("<%dI"%(n//4),b[:n]))&0xffffffff==want,p
    print(p.name,n,"bytes")
PY
git diff >"$out/uboot-source-changes.patch"
printf '%s\n' "$rev" >"$out/UBOOT-REV"
# Build the other two formerly external FEL inputs from source.
cd "$repo"
"${CROSS_COMPILE}as" -march=armv7-a "$here/fel-entry.S" -o "$work/entry.o"
"${CROSS_COMPILE}ld" -Ttext=0x41000000 -e _start "$work/entry.o" -o "$work/entry.elf"
"${CROSS_COMPILE}objcopy" -O binary -j .text "$work/entry.elf" "$out/direct-entry-source.bin"
(cd "$out" && echo "1a0044b4533ce91bb1f19f5fef9f1356242d3855cadd4087cc1c6a6ac22a21dd  direct-entry-source.bin" | sha256sum -c -)
git init -q "$work/sunxi-tools"
toolsrev=0237931bb3d66de17c441a3c94d0e4b39e1308d1
git -C "$work/sunxi-tools" fetch -q --depth=1 https://github.com/linux-sunxi/sunxi-tools.git "$toolsrev"
git -C "$work/sunxi-tools" checkout -q --detach FETCH_HEAD
git -C "$work/sunxi-tools" apply --check "$repo/patches/sunxi-fel-keep-mmu-off.patch"
git -C "$work/sunxi-tools" apply "$repo/patches/sunxi-fel-keep-mmu-off.patch"
(cd "$work/sunxi-tools" && printf '%s\n' '7b097c7148faf1032cf78d31ee25832d08556a61f89cd23dd234b0aa2508274e  fel.c' '76195e9312a81b5461785982300803a7d8b22fa5feb6a023b56df3a054baf61a  fel_lib.c' | sha256sum -c -)
make -C "$work/sunxi-tools" sunxi-fel
cp "$work/sunxi-tools/sunxi-fel" "$out/"
printf '%s\n' "$toolsrev" >"$out/SUNXI-TOOLS-REV"
(cd "$out" && find . -maxdepth 1 -type f ! -name SHA256SUMS -printf '%f\0' | sort -z | xargs -0 sha256sum >SHA256SUMS)
# Build the resume-capable native SPL after the cold-path comparison binary.
cd "$work/u-boot"
mkdir -p "$out/resume"
printf '%s\n' "${PB626_CPU_RESUME_PHYS:-0x0}" >"$out/resume/cpu-resume-phys.txt"
python3 "$here/prepare-source-resume.py" "$PWD"
make -j"$(nproc)" spl/u-boot-spl.bin spl/sunxi-spl.bin
cp spl/sunxi-spl.bin "$out/resume/BT0-uncaged-resume.bin"
cp spl/u-boot-spl "$out/resume/spl.elf"
python3 - "$out/resume/BT0-uncaged-resume.bin" <<'PY'
import pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
b=bytearray(p.read_bytes())
assert b[4:12]==b"eGON.BT0" and len(b)==24576
n,want=struct.unpack_from("<II",b,12)[::-1]
assert n==24576
struct.pack_into("<I",b,12,0x5f0a6c39)
assert sum(struct.unpack("<%dI"%(n//4),b))&0xffffffff==want
print("Verified resume SPL eGON checksum and native slot size:",n)
PY
git diff >"$out/resume/uboot-source-changes.patch"
"${CROSS_COMPILE}nm" spl/u-boot-spl | grep -E 'pb626_menu_hook|save_boot_params|pb626_try_resume|dramc_init' >"$out/resume/symbols.txt"
"${CROSS_COMPILE}objdump" -d spl/u-boot-spl >"$out/resume/disassembly.txt"
"${CROSS_COMPILE}nm" -n spl/u-boot-spl >"$out/resume/all-symbols.txt"
for symbol in pb626_led_boot_start pb626_led_boot_tick pb626_led_error; do grep -Eq " [Tt] $symbol$" "$out/resume/all-symbols.txt"; done
cp .config "$out/resume/native.config"
(cd "$out/resume" && sha256sum *.bin *.elf *.patch *.txt *.config >SHA256SUMS)
echo 'Bootloader images built; hardware acceptance remains separate.'
