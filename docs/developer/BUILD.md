# Build, Actions and artifacts

[Cache boundaries](#cache-boundaries) · [Artifacts](#artifacts-and-recovery) · [Linux RAM recovery](#linux-ram-only-recovery) · [Distribution](#distribution-and-retention)

| Entry point | Purpose |
|---|---|
| [Firmware](../../.github/workflows/megi-fel.yml) | Automatic for production inputs on any branch; manual or explicit request |
| [Hardware Lab](../../.github/workflows/hardware-lab.yml) | Independent kernel and MMC-disabled RAM kit; automatic for lab/shared inputs, manual or explicit request |
| [CI](../../.github/workflows/ci.yml) | Automatic for independent test/evidence inputs; also required by Firmware |
| [Recovery tests](../../.github/workflows/restore.yml) | Called by Firmware; manual independent validation |
| [Documentation](../../.github/workflows/documentation.yml) | Lightweight links, readability and source facts; no firmware compilation |
| [Bootloader](../../.github/workflows/source-bootloader.yml) | Standalone (unpaired) SPL build and differential emulation; Firmware calls the paired build |
| [Developer experiments](../../.github/workflows/experiments.yml) | Manual EPD/Xorg footprint, editable settings export, remote-access/RDP, payload comparison and kernel/ARM compiler audits |

FEL and Windows tools are reusable workflows. Compiler audits are opt-in experiments.
Explicit non-main payload-audit requests are supported.

Push build inputs to trigger the affected pipeline. To force a build
without changing inputs, change `.github/firmware-build-request` or
`.github/hardware-lab-build-request`, or use Run workflow on the desired ref.
Download `pb626-hardware-lab-windows` for hardware testing. Bootloader validation
requires the private reference secret in [the model documentation](../../BT0-uncaged/emulator/README.md).

## Cache boundaries

| Cache | Invalidated by |
|---|---|
| Pinned Linux Git objects | Kernel source pin |
| Production kernel / DTBs | Ordered kernel patch manifest, relevant build inputs and compiler; board changes invalidate DTBs without recompiling the kernel |
| Lab kernel / DTB | Lab patch and build inputs; common and backup board fragments affect the DTB only |
| Debian base / recovery payload | Relevant recipes, toolchain where applicable, weekly package refresh |
| Kernel compiler objects | Separate bounded ccache stores for production/lab; compiler content and source/header/flag hashes determine object reuse across patches |
| Native compiled binaries | Independent renderer, charger, Xorg and Matchbox caches; Debian base and relevant sources/recipes |
| Kaarne build | Debian base, pinned Kaarne revision, downstream desktop sources/patches and build recipe |
| KOReader package | Pinned release recipe, KOReader patches and package metadata recipe |
| Native image | Kernel/DTB and native packaging inputs |
| SPL, Linux FEL and Windows FEL tools | Their own source and toolchain fingerprints; SPL also depends on the paired resume address |

Final binary caches use exact keys; compiler-object caches allow fallback keys
with ccache validation. Cache-format changes require cold builds. Cached artifacts
are verified. Production and Lab share only pinned Linux Git objects, common
FEL tools and verified recovery payloads.

The final stage records the current commit; cached native content keeps its
content-build commit. Regression checks and packaging run on cache hits.
Native/service and desktop CI run concurrently; Windows assembly and validation
can overlap host regressions. Qualification requires every check. Use installers
only after successful workflow completion. Cache eviction and branch scope may
prevent reuse after merge.

Weekly Debian package refreshes may invalidate dependent ARM builds; final
assembly and small helper builds are not individually cached. A newer run
of the same pipeline/ref cancels the older one. Finished cache saves remain
available; cancelled jobs may have no new cache. Firmware, Lab, independent
CI and each experiment have distinct groups. Reusable host tools inherit
the caller's lifecycle and keep same-run artifacts independent.

## Automatic build inputs

| Change | Automatic action |
| --- | --- |
| Native desktop, board, production kernel, installer or shared build tools | Firmware |
| Lab source, shared kernel/FEL/recovery inputs | Hardware Lab (plus Firmware if shared) |
| Independent test, archived lab evidence or experiment script | CI, no firmware assembly |
| Ordinary Markdown or banner README | Documentation only |
| Banner images/assets | None |
| Windows installation, diagnostic or emergency restore guide | Firmware packaging |
| Hardware Lab guide | Hardware Lab packaging |

The four packaged guides affect packaging; Markdown stays outside compiled-component
cache keys. Files copied into rootfs or themes are build inputs regardless of extension.
Production build/qualification tests trigger Firmware; mixed changes can also trigger CI.
Experiments are opt-in. Push triggers cover repository branches; use manual runs for fork PRs.
GitHub path filters have a 300-file diff limit; use an explicit request or manual run for larger changes.

## Artifacts and recovery

The [Windows installer](../user/INSTALL.md) contains Debian 13 armhf, paired
kernel, DTB, modules, resume SPL, RAM recovery and host tools. Separate recovery
and Linux FEL artifacts provide emergency serial tools and a host uploader.

### Build graph

One Linux kernel is compiled and checked, including SUN5I_PM and the
SRAM object. Debian rootfs and independent RAM recovery use that same
production kernel. [Hardware Lab](../../hardware-lab/README.md) builds its own
kernel and MMC-disabled RAM kit, independently of this graph. The bootloader
build compares the cold and resume paths with the historical reference before
the installer is assembled.

The installer checks manifests, board/CID/layout, random 4 MiB TCP transfer,
WBF/VCOM and exact same-run SPL authorization.

| Artifact | Content |
| --- | --- |
| pb626-windows-installer | Complete paired installer and RAM recovery |
| pb626-native-debian13-armhf | Debian rootfs, raw kernel/DTB, module ABI, package list |
| pb626-kernel-stage | Kernel, modules, DTBs, UAPI, config, SRAM object |
| pb626-debian-base-stage | Build input: Debian target and build chroots |
| pb626-ui-package-review | Rendered UI fixtures and installed package review |
| pb626-debian-recovery | RAM-only Debian BusyBox recovery and host restore tools |
| pb626-emmc-tools | Independently tested emergency serial backup/restore tools |
| pb626-bootloader-stage | Source-built bootloader files and model inputs |
| pb626-spl-emulation-report | Mandatory differential model results |
| pb626-diagnostics | Standalone diagnostics |
| pb626-full-build-report | Exact checkout and required job results |
| pb626-fel-host-tools | Linux FEL uploader and verified entry tools |
| pb626-windows-host-tools | Portable Windows FEL and Python tools |
| pb626-hardware-lab-windows | Separate RAM-only hardware test kit (Hardware Lab workflow) |
| pb626-hardware-lab-kernel | Lab kernel and base DTB (intermediate) |

For installation, download only `pb626-windows-installer` from a successful
Firmware run. For hardware tests, download only `pb626-hardware-lab-windows`
from a successful Hardware Lab run. Other artifacts are build inputs, reports
or specialized recovery tools. Never mix stages from different runs.

### Build provenance

BUILD-COMMIT identifies the verified assembly; CONTENT-BUILD-COMMIT records
cached native content. Only successful complete runs are eligible.

### Linux RAM-only recovery

Extract same-run `pb626-debian-recovery` and `pb626-fel-host-tools` (or use
the verified local lab FEL inputs). On Linux use
the repository's [prepare-fel-inputs.py](../../scripts/fel/prepare-fel-inputs.py) to prepare checked inputs, then
from a cold Menu/FEL session (example paths):

    python3 scripts/fel/prepare-fel-inputs.py --host ./fel-host --output ./lab
    sudo env PB626_LAB_DIR="$PWD/lab" PB626_FEL_TOOL="$PWD/lab/sunxi-fel" \
        bash recovery/fel-boot.sh recovery elan-emmc-backup diagnostic

Adjust paths to the extracted artifacts. sunxi-fel must match the
host manifest unless `--trust-local-fel-sha256 SHA256` explicitly supplies
a separately trusted digest. Use a fresh output directory for normal use. Do not issue SPL twice per power cycle.
Use the Windows kit for installation. See [backup format](../../scripts/restore/README.md).

### Flash and restore semantics

Install writes the p1 filesystem, its raw kernel/DTB from LBA 80 and
the primary BT0 at LBA 16–63 last. It does not change the MBR/EBR,
BT1, other factory partitions or hardware boot areas. The same-run
RAM recovery authorizes exactly the bootloader hash bound to its
manifest. No arbitrary hash can be supplied by a peer.

Restore writes changed blocks from a verified full dump: user, boot0 and boot1.
EXT_CSD is recorded and checked read-only; RPMB is excluded. Keep working FEL recovery.

See [Windows flashing](../user/INSTALL.md) for preparation, verification,
backup and reconnect instructions, and [suspend](SUSPEND.md) for hardware
acceptance.

## Distribution and retention

Use a successful Firmware run on `main` for development candidates. The installer
and separate Hardware Lab kit remain for 30 days; native and kernel stages and
UI review for 7 days, Debian base for 1 day, lab kernel for 3 days. Reports and
specialized recovery/host artifacts retain their workflow policy. Intermediate
artifacts remain necessary for same-run jobs and comparisons.

Publish a GitHub Release after owner acceptance against [hardware criteria](QUALIFICATION.md).
Use a tag on that commit, the complete installer from its successful main run,
archive SHA-256 and notes with build/run and known limitations. Verify the draft
archive and provenance before publishing; exclude private inputs. Publish Hardware Lab separately.

## Windows transfer and host tools

Rootfs gzip uses independent 4 MiB members; map v3 indexes required
extents with SHA-256. Windows scans up to 32 adjacent chunks, sends only
changed members. Offline Validate checks every member; native install
reads only selected members. Linux retains the streaming path.

Host tools include pinned sunxi-tools source
(`0237931bb3d66de17c441a3c94d0e4b39e1308d1`, MMU patch), portable
Python and required DLLs. Zadig installs Microsoft's WinUSB driver;
[Zadig source](https://github.com/pbatard/libwdi/tree/v1.5.1).

The FEL launcher initializes DRAM once and verifies 64 KiB RAM chunks.
It configures only the matching adapter (169.254.62.2/30), removes the address
on exit and adds no default route, firewall exception or sharing.

Install writes rootfs, kernel/DTB and BT0 in that order. Each changed chunk
is synced, relocked and read back with SHA-256. RecoveryTest samples user/boot0/boot1
in read-only 4 MiB blocks.

Private session journals record operation, CID and input manifest; passwords and payloads are excluded.
