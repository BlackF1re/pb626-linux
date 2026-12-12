# PocketBook 626 Plus: observed hardware profile

Evidence: read-only [hardware inventory](../../diagnostics/probe-device.sh) and
KOReader SSH inspection of the owner's stock unit. Identifiers and logs are private.

## Confirmed from the stock kernel

| Component | Observation |
| --- | --- |
| SoC | sun5i / Allwinner A13, ARMv7, CPU revision a13b |
| Kernel | 3.0.8-hg+default-c4548f764a28, built 2019-03-22 |
| Available RAM | 223036 KiB MemTotal; 51196 KiB swap (zram0) |
| Internal flash | /dev/mmcblk0, 7634944 KiB (7.28 GiB) |
| MMC hardware boot areas | /dev/mmcblk0boot0 and boot1, each 4096 KiB |
| Display | fb0, 758 x 1024 pixels, 8 bits per pixel |
| Touch input | elan-touchscreen (event2), I2C 2-0015 elan-ktf2k |
| Network | eth0, wireless via rtl8188eu |
| PMIC | axp20_mfd at I2C 0-0034 |
| RTC | pcf8563 at I2C 1-0051 |
| E Ink power supply | tps65185 at I2C 1-0068 |
| SPI | spi2.0 present |
| Power | battery and USB supply nodes reported |

Read-only SSH inspection of `/sys/block/mmcblk0/device/type` reported `MMC`, chip 8WPD3R. Physical PCB revision is unverified.

Stock U626.5.20.1157 exposes KOReader SSH user `reader` (UID/GID 101) with SUID sudo 1.7.4p6. The [Synacktiv command-path weakness](https://www.synacktiv.com/en/publications/e-ink-maiden-bring-your-reader-to-the-reverser.html) was unconfirmed (calibrate denied). FEL requires no stock root. Both eMMC hardware boot nodes report software write protection (`force_ro=1`).

Observed filesystem mounts:
- `/dev/mmcblk0p2` at `/boot` (VFAT, read-only).
- `/dev/mmcblk0p8` at `/ebrmain` (ext2, read-only).
- `/dev/mmcblk0p9` at `/mnt/secure` (ext2, read-write).

The stock display uses the vendor framebuffer. Keep secure-partition contents private.


## Board wiring and revisions

The vendor kernel 3.0.8 uses one FEX for several revisions (ctp_name=ft5x_ts,
I2C2 0x24). p7/etc/init.d/rcS selects the driver by hwconfig.app device_touchpanel.

| Stock touch type | Factory module | FEL board variant | New kernel status |
| --- | --- | --- | --- |
| 8: ELAN eKTF2227, I2C2 0x15 (observed late eMMC board) | ektf2k_elan.ko | elan-emmc-native | Native port uses patched eKTF2227 protocol; hardware touch verified |
| 18: FocalTech FT5X / XC3 | ft5x_xc3.ko | not supported by current build | not qualified |
| 19: Cypress TMA4 / XD4, 0x24 | cyttsp4.ko | not supported by current build | not qualified |
| unknown | none | not a separate build | not qualified |

Common hardware from Megi DTS and the factory FEX:

| Device | Interface / GPIO | Linux support target |
| --- | --- | --- |
| Allwinner A13, 256 MiB | sun5i | CPU, DMA, CCU, regulators |
| External microSD | MMC0 PF0–PF5, PG0 card detect, PE4 active-low power | enabled in native DTB only, SD-only at 12.5 MHz; not qualified |
| Internal eMMC (late), internal SD (early) | MMC2 PC6–PC11 | enabled read-only in RAM recovery; native root on MMC2 |
| ED060XD4-family 1024x758 E Ink | DEBE/TCON0 and PD GPIOs | Megi sun5i-eink V4L2 /dev/video0 |
| Panel power | TPS65185 I2C1 0x68, PD18 wake, PD19 VCOM, PE7 power, PE6 good | TPS65185 regulator |
| Panel waveform storage | SPI2 MX25U4033 in inherited Megi DT; physical NOR on this unit unconfirmed; vendor /boot/*.wbf | factory default.wbf supplied offline; SPI2 disabled in standard DTBs, diagnostic modules only |
| Touch input | I2C2 PB17/PB18, IRQ PG11, reset PB3, enable PE5 | patched ELAN eKTF2227 |
| Frontlight | PB2 PWM0, PB4 enable | pwm-backlight |
| Keys | GPIO PG9/PG10, LRADC Home/Menu | gpio-keys, sun4i-lradc-keys |
| Power LED | PE8 | gpio-leds |
| Main PMIC | AXP209 I2C0 0x34 | axp20x, battery and charging |
| RTC | PCF8563 I2C1 0x51 | rtc-pcf8563 |
| Wi-Fi | RTL8188EUS, internal USB host (VID 0bda PID 8179 on early board) | EHCI/OHCI, rtl8xxxu; firmware loading observed |
| USB gadget | OTG MUSB, serial CDC ACM | RAM rescue NCM/RNDIS + ACM; native ACM / experimental RNDIS |

ELAN VCOM: factory /boot/vcom of this specific unit is -2440 mV.
The Megi TPS65185 driver takes a positive magnitude, so only the ELAN
variant overrides its voltage to 2440000 microvolts. Other revisions MUST
use their own measured panel values. Incorrect panel voltage or waveforms
can damage the display. Never embed factory waveform files, host SSH keys,
MMC IDs or user settings in the public repository.


See [factory boot chain](FACTORY-BOOT.md) for stock boot details.

## Current hardware validation

- Late ELAN/eMMC: autonomous native Linux boot and USB ACM console verified.
- ED060XD4: monochrome, grayscale and partial updates verified with the
  original waveform and 2440000 uV VCOM magnitude. Manual refresh and touch
  verified on the previously installed renderer; current builds still require on-device acceptance.
- Frontlight: off and two brightness levels verified. PB4 enable is active
  high; keep PB2 disconnected from PWM while off. Stock PG1 VBUS sensing
  works under vendor Linux; modern MUSB enumerated after removing it from the peripheral-only DTB. Physical PG1 wiring remains unverified.
- Wi-Fi: RTL8188EU VID:PID 0bda:8179; rtl8xxxu loaded uncompressed
  rtl8188eufw.bin revision 28.0 and created wlan0. Full networking and
  suspend/resume acceptance is incomplete.
- AXP209 battery/USB voltage/current and capacity exported; charger-only
  boot awaits qualification. Earlier s2idle/deep and RTC wake passed.
- External microSD I/O stalled and independent SD recovery failed. Native MMC0
  runs at up to 12.5 MHz; recovery and Hardware Lab disable it.
- GPU/Lima is disabled in the desktop pending qualification.

Sources: https://linux-sunxi.org/PocketBook_Touch_Lux_3 ,
https://github.com/pocketbook/Platform_A13 ,
Megi board DTS pinned in the build workflow.
