# PocketBook 626 Plus / Touch Lux 3 · Native Linux

Native Debian 13 armhf on the late ELAN eKTF2227 / Samsung 8WPD3R eMMC board:
Allwinner A13, 256 MiB RAM, 758×1024 E Ink. Linux 7.2, systemd,
Xorg/Matchbox, touch, frontlight, Wi-Fi and authenticated USB ACM.
Boots directly from internal eMMC. No factory OS or microSD required.

**Installation:** download `pb626-windows-installer` from a successful
[firmware build](https://github.com/BlackF1re/pb626-linux/actions/workflows/megi-fel.yml),
extract it and run PB626.cmd. Follow [Windows flashing](docs/WINDOWS-FLASH.md).
Back up the device and preserve its original waveform and VCOM.
Never mix artifacts from different runs. Menu/FEL recovery is essential;
independent SD or hardware recovery is not established.

**Status:** ordinary native boot, display and touch have been demonstrated
on the target board. The owner has confirmed s2idle and deep resume;
see [suspend](docs/SUSPEND.md) for remaining qualification. Charger-only
boot, USB tethering, SD and optional renderer/GPU changes require
physical acceptance. Keep
qualification markers absent until their tests pass. The new distribution
DVFS table has its own [qualification limits](docs/DVFS.md); earlier native
boot and resume results do not qualify reduced voltages.

## Repository layout

| Directory | Purpose |
| --- | --- |
| `board/megi`, `patches` | Production board descriptions and ordered kernel patches |
| `boot`, `display`, `diagnostics` | Native Debian integration, UI, power and diagnostics |
| `BT0-uncaged` | Source bootloader, FEL entry and emulation |
| `scripts` | Build recipes, installer, Windows tools and recovery |
| `hardware-lab` | Independent RAM-only hardware testing kernel, kit and measurement records |
| `tests`, `.github/workflows` | Software regression checks and build pipelines |
| `docs` | Design, installation, hardware evidence and qualification |

## Documentation

| Topic | Reference |
| --- | --- |
| Install, backup, restore | [Windows flashing](docs/WINDOWS-FLASH.md), [backup format](scripts/restore/README.md) |
| System administration | [Debian system](docs/NATIVE-SYSTEM.md), [RTC](docs/RTC.md), [USB tethering](docs/USB-TETHERING.md) |
| Boot and build | [Boot](docs/BOOT.md), [artifacts](docs/FLASH-KIT.md), [SPL](BT0-uncaged/README.md), [LED errors](docs/BOOTLOADER-ERRORS.md), [kernel policy](docs/KERNEL-POLICY.md) |
| Power and display | [Suspend](docs/SUSPEND.md), [charging](docs/CHARGING.md), [renderer](docs/EINK.md), [reliability](docs/RELIABILITY.md) |
| Hardware and testing | [Board](docs/HARDWARE-PROFILE.md), [qualification](docs/HARDWARE-QUALIFICATION.md), [DVFS](docs/DVFS.md), [hardware lab](hardware-lab/README.md), [diagnostics](diagnostics/README.md) |
| Cleanup and optimization | [Historical cleanup checkpoint](docs/CLEANUP-STATUS.md), [roadmap and checkpoints](docs/CLEANUP-PLAN.md) |
| Factory evidence | [Boot](docs/STOCK-BOOT-CHAIN.md), [suspend](docs/FACTORY-SUSPEND.md), [E Ink](docs/STOCK-EINK-UPDATE.md) |

See [Actions](docs/WORKFLOWS.md) for build entry points.
Full firmware builds use `.github/firmware-build-request` or the manual
Firmware workflow. [Hardware Lab](https://github.com/BlackF1re/pb626-linux/actions/workflows/hardware-lab.yml)
builds its own Linux kernel and a separate MMC-disabled RAM-only Windows
FEL kit, never an installer. Debian is the only maintained distribution. The former WSL
installer and discontinued userspace are available only in Git history.
[Pre-cleanup source and historical notes](https://github.com/BlackF1re/pb626-linux/tree/e50bc838723f81d0d8b2d3c815591d002292370f) remain in Git. CI validates build and software contracts, not electrical retention.

## License and credits

GPL-2.0-or-later unless marked otherwise; Linux changes follow Linux
GPL-2.0-only terms and bundled upstream components retain their licenses.
Thanks to [Ondřej Jirman (megi)](https://xnux.eu/), linux-sunxi, PocketBook
A13 sources, Debian and Matchbox. See [LICENSE](LICENSE).

The reader-specific desktop implementation and UX are described in [Kaarne on PocketBook](docs/kaarne.md).
