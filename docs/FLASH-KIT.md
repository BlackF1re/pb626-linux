# PB626 firmware and recovery artifacts

The [Windows installer](WINDOWS-FLASH.md) is the normal supported installation
path. It contains Debian 13 armhf, the paired Linux kernel, DTB, modules,
resume bootloader, RAM recovery and host tools. The separate RAM recovery
artifact contains the emergency serial backup/restore tools; the Linux FEL
uploader is a separate host-tools artifact. Neither is a second installer.

## Build graph

One Linux kernel is compiled and checked, including SUN5I_PM and the
actual SRAM object. Debian rootfs and independent RAM recovery use that
same production kernel. [Hardware Lab](../hardware-lab/README.md) builds
its own kernel and MMC-disabled RAM kit, independently of this graph.
The bootloader build compares the cold and resume paths
with the historical reference before the installer is assembled. The
installer checks all manifests and exact same-run authorization. Assembly
and Windows validation can overlap independent host tests. The installer
artifact is a candidate until the final Qualification gate succeeds.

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
| pb626-hardware-lab-kernel | Lab kernel and base DTB; intermediate input, not a standalone kit |

For installation, download only `pb626-windows-installer` from a successful
Firmware run. For hardware tests, download only `pb626-hardware-lab-windows`
from a successful Hardware Lab run. Other artifacts are build inputs, reports
or specialized recovery tools. Never mix stages from different runs.

## Build caching

The immutable pinned Linux Git objects have a separate cache. A kernel
patch change invalidates compiled content but does not require downloading
the same source history again when this cache is present. The E Ink
renderer CI fetches only the exact source blobs touched by patches and
the UAPI header, and the source needed for the PLL regression.
Compiler/toolchain, resolved config and patch inputs remain part of the
kernel cache key; board fragments affect only the DTB cache. The historical
DTB migration comparison is preserved in commit `bbc9540` (Firmware job);
current board contracts are checked by `scripts/build-megi-variants.sh`.

Debian minbase, native binaries, rootfs, recovery payload and host tools
retain their separate input-keyed caches. BUILD-COMMIT identifies the
current verified assembly; CONTENT-BUILD-COMMIT records cached native
content provenance. The final gate requires all selected jobs to pass.
CI does not establish physical wake or retention. See [Actions](WORKFLOWS.md)
for current entry points and cache boundaries.

## Linux RAM-only recovery

Extract same-run `pb626-debian-recovery` and `pb626-fel-host-tools` (or use
the verified local lab FEL inputs). On Linux use
the repository's `prepare-fel-inputs.py` to prepare checked inputs, then
from a cold Menu/FEL session (example paths):

    python3 scripts/prepare-fel-inputs.py --host ./fel-host --output ./lab
    sudo env PB626_LAB_DIR="$PWD/lab" PB626_FEL_TOOL="$PWD/lab/sunxi-fel" \
        bash recovery/fel-boot.sh recovery elan-emmc-backup diagnostic

Adjust paths to the extracted artifacts. Do not issue SPL twice per power cycle.
This is a RAM boot, not a Linux installation procedure. The normal Windows
kit has its own recovery launcher. See [backup format](../scripts/restore/README.md).

## Flash and restore semantics

Install writes the p1 filesystem, its raw kernel/DTB from LBA 80 and
the primary BT0 at LBA 16–63 last. It does not change the MBR/EBR,
BT1, other factory partitions or hardware boot areas. The same-run
RAM recovery authorizes exactly the bootloader hash bound to its
manifest. No arbitrary hash can be supplied by a peer.

Restore writes changed blocks from a verified full dump, including
user, boot0 and boot1. EXT_CSD is recorded and checked, not blindly
programmed. RPMB is not a raw restorable region. A backup is not a
substitute for a working physical recovery route.

See [Windows flashing](WINDOWS-FLASH.md) for preparation, verification,
backup and reconnect instructions, and [suspend](SUSPEND.md) for hardware
acceptance.
