# Native boot and recovery

BROM → source-built Uncaged SPL (eMMC user area LBA 16–63, 24 KiB)
→ legacy uImage at LBA 80 → wrapper at 0x40008000
→ zImage 0x46000000, DTB 0x47000000 → Debian ext4 p1.
BT1 and factory FAT partitions remain on disk, not executed.
The native DTB enables MMC2 for eMMC and MMC0 for removable SD; it passes
`root=/dev/mmcblk2p1 rootfstype=ext4 rootwait ro init=/sbin/init`.
PID 1 is systemd; desktop, charging and USB login are separate services.
The E Ink worker overlaps INIT with Xorg and acknowledges its first frame.

SPL gives early Menu/FEL priority, checks the PMIC resume contract before
cold PMIC setup, then either restores retained DRAM or performs cold
initialization. See [resume ABI](../../BT0-uncaged/RESUME.md),
[LED codes](#spl-led-error-codes) and [SPL](../../BT0-uncaged/README.md).
Deep resume and RTC wake have passed individual physical trials on earlier revisions (see [qualification](QUALIFICATION.md)). This is not complete qualification of the current image.

## Why MBUS patch is retained

With permissive links, initial regulator acquisition correctly returned -EPROBE_DEFER at 0.102355 s; successful probe preceded PID 1 at 2.039911 s. At 2.07 s during an unmodified-command-line audit boot, debugfs devices_deferred reported:

    1c0c000.display-controller      platform: supplier 1c01000.dram-controller not ready

The MBUS link was dormant; TPS65185 and pinctrl links were available. The MBUS platform device has no bound driver. The DT interconnects/dma-mem pair is required by __of_get_dma_parent() for DMA address translation. CONFIG_SUNXI_MBUS=y provides a bus notifier, not a platform driver for this node; CONFIG_INTERCONNECT is disabled.

The local patch suppresses only automatic firmware device links for the A13 MBUS dma-mem entry when CONFIG_INTERCONNECT is disabled. It keeps the properties, DMA mapping, other links, regulator checks, global timeout and fw_devlink default intact. It does not write hardware registers. The new kernel release suffix prevents mixing modules with previous builds.


Hardware verified after the fix: native video0 at 0.821 s instead of
13.286 s, PID1 at 1.503 s, CRNG at 2.152 s. Physical scanout and cold
native boot succeeded. Keep the DMA properties; do not globally disable
firmware device links.

## Independent RAM recovery

Cold Menu + USB yields 1f3a:efe8. The patched FEL tool initializes DRAM
once and verifies 64 KiB chunks; entry at 0x41000000, kernel 0x42000000,
DTB 0x43200000, initramfs 0x45000000. RAM is 0x40000000–0x50000000.
Execute success alone does not prove Linux boot. Recovery uses the
Debian BusyBox initramfs, read-only unmounted eMMC, NCM/RNDIS + ACM.
Use [Windows flashing](../user/INSTALL.md); Linux FEL tooling is documented
in [artifacts](BUILD.md#artifacts-and-recovery). Never boot the native DTB via FEL.
No independent recovery if SPL itself cannot enter FEL is proven.

## SPL LED error codes

The active-low PE8 LED reports decimal numbers in International Morse,
not letters. Source: BT0-uncaged/led-morse.h and pb626-led.c.
Dot = 200 ms on, dash = 600 ms on, internal gap = 200 ms,
digit gap = 600 ms, repeat gap = 1400 ms. The two initial 100 ms
pulses followed by steady light are ordinary cold boot, not an error.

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

Codes 4 and 7 are reserved; code 1 is a defined class, not proof of
a currently reachable caller. Codes 12–13 may be truncated by the
watchdog; consult pb626-resume-status after reboot. A generic DRAM
helper timeout may emit 2 during resume. No light is not a diagnosis.
Record several cycles if possible. Use independent Menu/FEL recovery
and a verified backup before changing boot sectors.
See [resume contract](../../BT0-uncaged/RESUME.md).
