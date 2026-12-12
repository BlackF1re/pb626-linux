# Native boot and recovery

BROM → source-built Uncaged SPL (eMMC user area LBA 16–63, 24 KiB)
→ legacy uImage at LBA 80 → wrapper at 0x40008000
→ zImage 0x46000000, DTB 0x47000000 → Debian ext4 p1.
BT1 and factory FAT partitions are bypassed and preserved on disk.
The native DTB enables MMC2 for eMMC and MMC0 for removable SD; it passes
`root=/dev/mmcblk2p1 rootfstype=ext4 rootwait ro init=/sbin/init`.
PID 1 is systemd; desktop, charging and USB login are separate services.
The E Ink worker overlaps INIT with Xorg and acknowledges its first frame.

SPL gives early Menu/FEL priority, checks the PMIC resume contract before
cold PMIC setup, then either restores retained DRAM or performs cold
initialization. See [resume ABI](../../BT0-uncaged/RESUME.md),
[LED codes](#spl-led-error-codes) and [SPL](../../BT0-uncaged/README.md).
Earlier images passed deep-resume and RTC-wake trials; see [qualification](QUALIFICATION.md).

## Why MBUS patch is retained

With permissive links, initial regulator acquisition correctly returned -EPROBE_DEFER at 0.102355 s; successful probe preceded PID 1 at 2.039911 s. At 2.07 s during an unmodified-command-line audit boot, debugfs devices_deferred reported:

    1c0c000.display-controller      platform: supplier 1c01000.dram-controller not ready

The MBUS link was dormant; TPS65185 and pinctrl links were available. The MBUS device has no bound driver. __of_get_dma_parent() requires the interconnects/dma-mem properties for DMA translation. CONFIG_SUNXI_MBUS=y supplies a bus notifier; CONFIG_INTERCONNECT is disabled.

The patch suppresses automatic firmware links only for A13 MBUS dma-mem with CONFIG_INTERCONNECT disabled. DMA mapping, regulator checks, other links, global timeout and fw_devlink default are preserved. A distinct kernel release suffix separates module ABIs.


Hardware after fix: native video0 at 0.821 s (previously 13.286 s),
PID1 at 1.503 s, CRNG at 2.152 s. Physical scanout and cold
native boot succeeded. Keep the DMA properties; do not globally disable
firmware device links.

## Independent RAM recovery

Cold Menu + USB yields 1f3a:efe8. The patched FEL tool initializes DRAM
once and verifies 64 KiB chunks; entry at 0x41000000, kernel 0x42000000,
DTB 0x43200000, initramfs 0x45000000. RAM is 0x40000000–0x50000000.
Recovery uses Debian BusyBox initramfs, read-only unmounted eMMC and NCM/RNDIS + ACM.
Use [Windows flashing](../user/INSTALL.md) or [Linux FEL tooling](BUILD.md#artifacts-and-recovery).
**Warning:** use the recovery DTB for FEL. Independent recovery requires working FEL entry.

## SPL LED error codes

The active-low PE8 LED reports decimal digits in International Morse.
Source: BT0-uncaged/led-morse.h and pb626-led.c.
Dot = 200 ms on, dash = 600 ms on, internal gap = 200 ms,
digit gap = 600 ms, repeat gap = 1400 ms. Ordinary cold boot starts with two
100 ms pulses followed by steady light.

| Code | Morse (digits separated by space) | Error class |
| --- | --- | --- |
| 1 | .---- | MBUS initialization |
| 2 | ..--- | DRAM initialization timeout |
| 3 | ...-- | DRAM initialization failed (also invalid-code fallback) |
| 4 | ....- | SPL initialization, reserved |
| 5 | ..... | MMC device discovery |
| 6 | -.... | MMC initialization |
| 7 | --... | MMC partition, reserved |
| 8 | ---.. | Raw kernel image header read |
| 9 | ----. | Image header validation / CRC |
| 10 | .---- ----- | Image payload read |
| 11 | .---- .---- | Image payload CRC |
| 12 | .---- ..--- | Retained DRAM restoration |
| 13 | .---- ...-- | Invalid CPU resume state / unexpected return |

Codes 4 and 7 are reserved; code 1 has no confirmed reachable caller.
The watchdog may truncate codes 12–13; consult pb626-resume-status after reboot.
A generic DRAM helper timeout may emit 2 during resume. Record several cycles
if possible. An unlit LED is inconclusive. Use independent Menu/FEL recovery
and a verified backup before changing boot sectors.
See [resume contract](../../BT0-uncaged/RESUME.md).
