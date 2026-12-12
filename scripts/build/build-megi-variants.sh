#!/usr/bin/env bash
# Build the RAM, recovery, native and charger board configurations.
set -euo pipefail
if (( $# < 3 || $# > 4 )); then
  echo 'usage: build-megi-variants.sh LINUX_TREE OUT_DIR REPOSITORY_ROOT [backup-only]' >&2
  exit 2
fi
linux=$(realpath "$1")
out=$(realpath -m "$2")
repo=$(realpath "$3")
mode=${4:-all}
case "$mode" in
  all) variants=(elan-display elan-emmc-backup elan-emmc-native elan-charge) ;;
  backup-only) variants=(elan-emmc-backup) ;;
  *) exit 2 ;;
esac
source "$repo/board/megi/mmc0.sh"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
# Megi Linux >=6.5 moves the board DTS under the allwinner directory.
src="$linux/arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts"
test -f "$src"
target=allwinner/sun5i-a13-pocketbook-touch-lux-3.dtb
original=$(mktemp)
cp "$src" "$original"
trap 'cp "$original" "$src"; rm -f "$original"' EXIT
mkdir -p "$out"
for variant in "${variants[@]}"; do
  cp "$original" "$src"
  cat "$repo/board/megi/common.fragment" >> "$src"
  case "$variant" in
    elan-display|elan-emmc-native|elan-charge)
      for fragment in elan elan-display; do
        cat "$repo/board/megi/$fragment.fragment" >> "$src"
      done
      if [[ $variant != elan-display ]]; then cat "$repo/board/megi/elan-emmc-native.fragment" >> "$src"; fi
      if [[ $variant == elan-emmc-native ]]; then cat "$repo/board/megi/elan-native-rail.fragment" >> "$src"; fi
      if [[ $variant == elan-charge ]]; then cat "$repo/board/megi/elan-charge.fragment" >> "$src"; fi
      ;;
    elan-emmc-backup)
      for fragment in elan elan-emmc-backup; do
        cat "$repo/board/megi/$fragment.fragment" >> "$src"
      done
      ;;
    *)
      exit 2
      ;;
  esac
  # Keep the built-in display driver disabled in recovery.
  if [[ "$variant" != elan-emmc-backup ]]; then
    printf '\n&{/soc/display-controller@1c0c000} { status = "okay"; };\n' >> "$src"
  else
    printf '\n&{/soc/display-controller@1c0c000} { status = "disabled"; };\n' >> "$src"
  fi
  make -C "$linux" -j2 "$target"
  cp "$linux/arch/arm/boot/dts/$target" "$out/pb626-$variant.dtb"
done
if [[ "$mode" == all ]]; then enable_megi_sd "$out/pb626-elan-emmc-native.dtb"; fi
for variant in "${variants[@]}"; do
  dtb="$out/pb626-$variant.dtb"
  test "$(fdtget -t s "$dtb" '/memory@40000000' device_type)" = memory
  test "$(fdtget -t x "$dtb" '/memory@40000000' reg)" = "40000000 10000000"
  test "$(fdtget -t x "$dtb" /reserved-memory/default-pool size)" = 2000000
  test "$(fdtget -t x "$dtb" /reserved-memory/default-pool alloc-ranges)" = "40000000 10000000"
  fdtget "$dtb" /reserved-memory/default-pool linux,cma-default >/dev/null
  fdtget "$dtb" /reserved-memory/default-pool reusable >/dev/null
  test "$(fdtget -t s "$dtb" /display-engine status)" = disabled
  test "$(fdtget -t s "$dtb" /soc/video-codec@1c0e000 status)" = disabled
  gpadc=/soc/rtp@1c25000
  test "$(fdtget -t s "$dtb" "$gpadc" compatible)" = allwinner,sun5i-a13-ts
  test "$(fdtget -t s -d okay "$dtb" "$gpadc" status)" = okay
  test "$(fdtget -t u "$dtb" "$gpadc" '#thermal-sensor-cells')" = 0
  gpadc_phandle=$(fdtget -t x "$dtb" "$gpadc" phandle)
  test "$(fdtget -t x "$dtb" /thermal-zones/cpu-thermal thermal-sensors)" = "$gpadc_phandle"
  host_status=okay
  usb_status=okay
  gpu_status=okay
  touch_status=okay
  emmc_status=disabled
  case "${dtb##*/}" in
    pb626-elan-emmc-backup.dtb)
      emmc_status=okay
      sd_status=disabled
      host_status=disabled
      gpu_status=disabled
      touch_status=disabled
      fdtget "$dtb" /chosen pb626,emmc-backup >/dev/null
      ;;
    pb626-elan-display.dtb) sd_status=disabled ;;
    pb626-elan-emmc-native.dtb)
      emmc_status=okay; sd_status=okay; fdtget "$dtb" /chosen pb626,emmc-root >/dev/null
      adc_phandle=$(fdtget -t x "$dtb" /soc/i2c@1c2ac00/pmic@34/adc phandle)
      test "$(fdtget -t s "$dtb" /pmic-system-voltage compatible)" = iio-hwmon
      test "$(fdtget -t x "$dtb" /pmic-system-voltage io-channels)" = "$adc_phandle 7"
      test "$(fdtget -t u "$dtb" /cpus/cpu@0 operating-points)" = "1008000 1375000 960000 1325000 912000 1325000 864000 1275000 816000 1250000 768000 1225000 744000 1200000 720000 1200000 696000 1200000 672000 1175000 648000 1150000 624000 1150000 600000 1125000 576000 1100000 528000 1075000 480000 1050000 432000 1000000 408000 1000000"
      ;;
    pb626-elan-charge.dtb)
      host_status=disabled
      usb_status=disabled
      gpu_status=disabled
      sd_status=disabled
      fdtget "$dtb" /chosen pb626,early-charge >/dev/null
      fdtget "$dtb" /chosen pb626,display-bringup >/dev/null
      if fdtget "$dtb" /chosen stdout-path >/dev/null 2>&1 ||
         fdtget "$dtb" /chosen pb626,emmc-root >/dev/null 2>&1; then
        exit 1
      fi
      test "$(fdtget -t s "$dtb" /chosen bootargs)" = "loglevel=0"
      test "$(fdtget -t u "$dtb" /cpus/cpu@0 operating-points)" = "432000 1200000"
      test "$(fdtget -t s "$dtb" /soc/phy@1c13400 status)" = disabled
      test "$(fdtget -t s "$dtb" /soc/i2c@1c2b000/rtc@51 status)" = disabled
      test "$(fdtget -t s "$dtb" /leds/led default-state)" = off
      ;;
    *) exit 2 ;;
  esac
  # Native accepts lower setpoints; recovery and charger retain stock limits.
  cpu_rail=/soc/i2c@1c2ac00/pmic@34/regulators/dcdc2
  rail_min=1000000
  if [[ ${dtb##*/} == pb626-elan-emmc-native.dtb ]]; then rail_min=900000; fi
  test "$(fdtget -t s "$dtb" "$cpu_rail" regulator-name)" = vdd-cpu
  test "$(fdtget -t x "$dtb" /cpus/cpu@0 cpu-supply)" = "$(fdtget -t x "$dtb" "$cpu_rail" phandle)"
  test "$(fdtget -t u "$dtb" "$cpu_rail" regulator-min-microvolt)" = "$rail_min"
  test "$(fdtget -t u "$dtb" "$cpu_rail" regulator-max-microvolt)" = 1400000
  # Keep the independently bootable display and backup DTBs at the original OPPs.
  case "${dtb##*/}" in
    pb626-elan-display.dtb|pb626-elan-emmc-backup.dtb)
      test "$(fdtget -t u "$dtb" /cpus/cpu@0 operating-points)" = "1008000 1400000 912000 1350000 864000 1300000 624000 1200000 576000 1200000 432000 1200000" ;;
  esac
  test "$(fdtget -t s "$dtb" '/soc/mmc@1c11000' status)" = "$emmc_status"
  test "$(fdtget -t s "$dtb" '/soc/mmc@1c0f000' status)" = "$sd_status"
  test "$(fdtget -t s "$dtb" '/soc/display-controller@1c0c000' compatible)" = 'custom,pocketbook-touch-lux-3-tcon0-ed060xd4-display'
  display_status=disabled
  case "${dtb##*/}" in pb626-elan-display.dtb|pb626-elan-emmc-native.dtb|pb626-elan-charge.dtb) display_status=okay;; esac
  test "$(fdtget -t s "$dtb" /soc/display-controller@1c0c000 status)" = "$display_status"
  # Essential Megi board devices: firmware pinout does not equal driver success.
  test "$(fdtget -t s "$dtb" '/soc/usb@1c13000' dr_mode)" = peripheral
  test "$(fdtget -t s "$dtb" '/soc/usb@1c13000' status)" = "$usb_status"
  test "$(fdtget -t s "$dtb" '/soc/usb@1c14000' status)" = "$host_status"
  test "$(fdtget -t s "$dtb" '/soc/usb@1c14400' status)" = "$host_status"
  # Missing status is equivalent to okay in the upstream Mali node.
  test "$(fdtget -t s -d okay "$dtb" /soc/gpu@1c40000 status)" = "$gpu_status"
  test "$(fdtget -t s "$dtb" /soc/i2c@1c2b400 status)" = "$touch_status"
  test "$(fdtget -t s -d okay "$dtb" /soc/i2c@1c2b400/touchscreen@15 status)" = "$touch_status"
  test "$(fdtget -t s "$dtb" /soc/i2c@1c2b400/touchscreen@15 compatible)" = elan,ektf2227
  test "$(fdtget -t s "$dtb" '/soc/spi@1c17000' status)" = disabled
  test "$(fdtget -t s "$dtb" '/soc/spi@1c17000/flash@0' compatible)" = 'macronix,mx25u4033 jedec,spi-nor'
  test "$(fdtget -t s "$dtb" '/soc/i2c@1c2ac00/pmic@34' compatible)" = x-powers,axp209
  test "$(fdtget -t s "$dtb" '/soc/i2c@1c2b000/rtc@51' compatible)" = nxp,pcf8563
  test "$(fdtget -t s "$dtb" '/soc/i2c@1c2b000/pmic@68' compatible)" = ti,tps65185
  test "$(fdtget -t s "$dtb" '/backlight' compatible)" = pwm-backlight
  test "$(fdtget -t x "$dtb" '/backlight' default-brightness-level)" = 0
  if [[ $dtb == *elan-emmc-native.dtb ]]; then
    test "$(fdtget -t u "$dtb" /backlight num-interpolated-steps)" = 10
    rtc=/soc/i2c@1c2b000/rtc@51
    pmic=/soc/i2c@1c2ac00/pmic@34
    test "$(fdtget -t u "$dtb" "$rtc" interrupts)" = "$(fdtget -t u "$dtb" "$pmic" interrupts)"
    fdtget "$dtb" "$rtc" wakeup-source >/dev/null
    fdtget "$dtb" "$pmic" pocketbook,rtc-gpio2-wakeup >/dev/null
  fi
  fdtget -t x "$dtb" '/backlight' brightness-levels > /dev/null
  test "$(fdtget -t s "$dtb" '/leds' compatible)" = gpio-leds
done
# Backup-only is used by Hardware Lab, which checks its final modified DTB separately.
[[ "$mode" == all ]] || exit 0
phy=/soc/phy@1c13400
display="$out/pb626-elan-display.dtb"
test "$(fdtget -t s "$display" '/soc/i2c@1c2b400/touchscreen@15' compatible)" = 'elan,ektf2227'
if fdtget -t x "$display" "$phy" usb0_vbus_det-gpios >/dev/null 2>&1; then
  echo 'elan-display must use the USB peripheral VBUS fallback' >&2
  exit 1
fi
test "$(fdtget -t s "$display" /soc/pwm@1c20e00 status)" = okay
read -r pwm channel period flags <<< "$(fdtget -t x "$display" /backlight pwms)"
test "$pwm" = "$(fdtget -t x "$display" /soc/pwm@1c20e00 phandle)"
test "$channel $period $flags" = '0 186a0 0'
test "$(fdtget -t s "$display" /backlight pinctrl-names)" = 'default pwm-on'
off_pins=/soc/pinctrl@1c20800/pb626-backlight-off-pins
test "$(fdtget -t x "$display" /backlight pinctrl-0)" = "$(fdtget -t x "$display" "$off_pins" phandle)"
test "$(fdtget -t s "$display" "$off_pins" pins)" = PB2
test "$(fdtget -t s "$display" "$off_pins" function)" = gpio_in
test "$(fdtget -t x "$display" /backlight pinctrl-1)" = "$(fdtget -t x "$display" /soc/pinctrl@1c20800/pwm0-pin phandle)"
test "$(fdtget -t u "$display" /backlight post-pwm-on-delay-ms)" = 1
test "$(fdtget -t u "$display" /backlight pwm-off-delay-ms)" = 1
read -r gpio bank pin flags <<< "$(fdtget -t x "$display" /backlight enable-gpios)"
test "$gpio" = "$(fdtget -t x "$display" /soc/pinctrl@1c20800 phandle)"
test "$bank $pin $flags" = '1 4 0'
test "$(fdtget -t i "$display" /soc/display-controller@1c0c000 vcom-microvolt)" = 2440000
fdtget -t x "$display" /chosen pb626,display-bringup >/dev/null
