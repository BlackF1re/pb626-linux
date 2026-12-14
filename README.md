<p align="center">
  <img src="docs/assets/banner.webp" alt="pb626-linux — Turn your e-reader into a Linux Pocket PC. Powered by Debian and Kaarne UI." width="100%">
</p>

# PocketBook 626 Plus / Touch Lux 3 — Native Linux

Native Debian 13 armhf, Linux 7.2, Kaarne/Xorg on the late ELAN/eMMC
Allwinner A13 board (256 MiB RAM, 758×1024 E Ink).
Other revisions are not qualified.

## Get started

[Releases](https://github.com/BlackF1re/pb626-linux/releases) are reserved for
explicitly accepted builds; use the development candidates below if none are available.

1. Check [supported hardware](docs/research/HARDWARE.md).
2. Get **pb626-windows-installer** from a successful
   [Firmware run on main](https://github.com/BlackF1re/pb626-linux/actions/workflows/megi-fel.yml?query=branch%3Amain).
3. Follow [installation and recovery](docs/user/INSTALL.md); extract the
   whole kit and run `PB626.cmd`.

Keep a verified same-CID backup, factory WBF/VCOM and independent cold
Menu/FEL. Never mix build artifacts. External SD recovery is not established.

**Status:** earlier physical trials passed native boot, display, touch,
s2idle, deep resume and RTC wake. The reduced-voltage native image awaits
battery, deep-resume and population tests. See [acceptance](docs/developer/QUALIFICATION.md).

## Documentation

| User | Developer | Research |
| --- | --- | --- |
| [Install/recover](docs/user/INSTALL.md) | [Build and artifacts](docs/developer/BUILD.md) | [Hardware](docs/research/HARDWARE.md) |
| [System](docs/user/SYSTEM.md) | [Architecture](docs/developer/ARCHITECTURE.md) | [DVFS](docs/research/DVFS.md) |
| [Desktop](docs/user/DESKTOP.md) | [Boot and LED codes](docs/developer/BOOT.md) | [Factory boot](docs/research/FACTORY-BOOT.md) |
| [Connectivity](docs/user/CONNECTIVITY.md) | [Kernel](docs/developer/KERNEL.md) | [Factory suspend](docs/research/FACTORY-SUSPEND.md) |
| [Power](docs/user/POWER.md) | [E Ink](docs/developer/EINK.md) | [Factory E Ink](docs/research/FACTORY-EINK.md) |
| [Diagnostics](diagnostics/README.md) | [Suspend](docs/developer/SUSPEND.md) | [Performance](docs/research/PERFORMANCE.md) |
| | [Reliability](docs/developer/RELIABILITY.md) · [Acceptance](docs/developer/QUALIFICATION.md) | [Hardware Lab](hardware-lab/README.md) |
| | [Power implementation](docs/developer/POWER.md) · [Network and USB implementation](docs/developer/CONNECTIVITY.md) | |

## Source layout

| Path | Responsibility |
| --- | --- |
| `board/megi`, `patches` | Board DT and kernel patches |
| `boot`, `display`, `diagnostics` | Runtime and desktop integration |
| `BT0-uncaged` | Bootloader and model |
| `scripts/build` | Internal build recipes and source pins |
| `scripts/fel`, `scripts/windows` | Host entry points and RAM recovery |
| `scripts/installer`, `scripts/restore` | Installation protocol and independent emergency recovery |
| `scripts/experiments` | Optional developer experiments |
| `hardware-lab` | Independent MMC-disabled RAM research kit and raw measurements |
| `tests`, `.github/workflows` | Regression tests and pipelines |

GPL-2.0-or-later unless marked otherwise; upstream licenses apply.
Thanks to Ondřej Jirman (megi), linux-sunxi, PocketBook A13 sources,
Debian and Matchbox. [License](LICENSE).
