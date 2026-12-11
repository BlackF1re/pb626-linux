# PocketBook 626 Plus / Touch Lux 3 — Native Linux

Native Debian 13 armhf on the late ELAN/eMMC board: Allwinner A13,
256 MiB RAM, 758×1024 E Ink, Linux 7.2, systemd and Kaarne/Xorg.
Other board revisions are not qualified.

## Install

Download **pb626-windows-installer** from a successful
[Firmware run](https://github.com/BlackF1re/pb626-linux/actions/workflows/megi-fel.yml).
Extract the complete kit and run `PB626.cmd`.

- Follow [installation and recovery](docs/WINDOWS-FLASH.md).
- Keep a verified same-CID backup, factory WBF/VCOM and working cold Menu/FEL.
- Never mix build artifacts. External SD recovery is not established.

## Documentation

| Topic | Guide |
| --- | --- |
| Use and administer | [Native system](docs/NATIVE-SYSTEM.md), [desktop](docs/kaarne.md), [diagnostics](diagnostics/README.md) |
| Network and USB | [Remote access](docs/REMOTE-ACCESS.md), [tethering](docs/USB-TETHERING.md), [HID](docs/USB-HID.md) |
| Build and recovery | [Actions](docs/WORKFLOWS.md), [performance](docs/PERFORMANCE.md), [artifacts](docs/FLASH-KIT.md), [boot](docs/BOOT.md), [SPL](BT0-uncaged/README.md) |
| Design | [Kernel](docs/KERNEL-POLICY.md), [desktop boundary](docs/DESKTOP-BOUNDARY.md), [E Ink](docs/EINK.md), [reliability](docs/RELIABILITY.md) |
| Power | [Sleep and RTC](docs/SUSPEND.md), [charge-only boot](docs/CHARGING.md), [power settings](docs/power-features.md) |
| Hardware | [Board](docs/HARDWARE-PROFILE.md), [acceptance](docs/HARDWARE-QUALIFICATION.md), [DVFS measurements](docs/DVFS.md), [Hardware Lab](hardware-lab/README.md) |
| Factory evidence | [Boot chain](docs/STOCK-BOOT-CHAIN.md), [suspend](docs/FACTORY-SUSPEND.md), [waveforms](docs/STOCK-EINK-UPDATE.md) |

Native boot, display, touch, s2idle and deep resume succeeded on earlier
revisions of the target board. The native +150 mV DVFS table has not been
physically qualified across devices or for battery/deep sleep. See the
acceptance guide; CI is not physical qualification.

## Source layout

| Directory | Responsibility |
| --- | --- |
| `board/megi`, `patches` | Board DT and kernel patches |
| `boot`, `display`, `diagnostics` | Native runtime and desktop integration |
| `BT0-uncaged` | Bootloader and model |
| `scripts` | Build recipes, installation and recovery |
| `hardware-lab` | Separate MMC-disabled RAM research kit and raw measurements |
| `tests`, `.github/workflows` | Regression tests and pipelines |

GPL-2.0-or-later unless marked otherwise; upstream licenses apply.
Thanks to Ondřej Jirman (megi), linux-sunxi, PocketBook A13 sources,
Debian and Matchbox. [License](LICENSE).
