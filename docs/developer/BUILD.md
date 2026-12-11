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

FEL tools and Windows tools are reusable workflows, not manual entry
points. The compiler audits are opt-in experiments and never feed release
artifacts. The explicit non-main payload-audit request remains supported.

Push actual build inputs to trigger the affected pipeline. To force a build
without changing inputs, change `.github/firmware-build-request` or
`.github/hardware-lab-build-request`, or use Run workflow on the desired ref.
Download `pb626-hardware-lab-windows` for hardware testing; it is not a
production installer. Bootloader validation requires the private reference
secret described in [the model documentation](../../BT0-uncaged/emulator/README.md).

## Cache boundaries

| Cache | Invalidated by |
|---|---|
| Pinned Linux Git objects | Kernel source pin |
| Production kernel / DTBs | Ordered kernel patch manifest, relevant build inputs and compiler; board changes invalidate DTBs without recompiling the kernel |
| Lab kernel / DTB | Separate lab patch and build inputs; only common and backup board fragments affect the lab DTB, not its kernel |
| Debian base / recovery payload | Relevant recipes, toolchain where applicable, weekly package refresh |
| Kernel compiler objects | Separate bounded ccache stores for production/lab; compiler content and source/header/flag hashes determine object reuse across patches |
| Native compiled binaries | Independent renderer, charger, Xorg and Matchbox caches; Debian base and relevant sources/recipes |
| Kaarne build | Debian base, pinned Kaarne revision, downstream desktop sources/patches and build recipe |
| KOReader package | Pinned release recipe, KOReader patches and package metadata recipe |
| Native image | Kernel/DTB and native packaging inputs; unrelated recovery, FEL, audit and lab scripts do not invalidate it |
| SPL, Linux FEL and Windows FEL tools | Their own source and toolchain fingerprints; SPL also depends on the paired resume address |

Final binary caches use exact keys; only compiler-object caches allow fallback
keys (ccache independently validates each compilation). The first compile after
a cache-format change is cold. Cached artifacts are verified before use. Only
immutable pinned Linux Git objects, common FEL tools and the verified recovery
payload are shared between production and Hardware Lab. Kernel binaries and
kits are never shared.

The final stage is stamped with the current commit; native image content
retains its original content-build commit on a cache hit. Regression checks and
final packaging still run; cache reuse is not a substitute for qualification.
Independent native/service and desktop CI jobs run concurrently. Windows
assembly and validation can overlap host regressions, but the final
Qualification job still requires every check.

An uploaded installer is a candidate until the workflow concludes successfully;
never use an artifact from an incomplete or failed run. GitHub caches can be
evicted and branch scope limits cross-branch reuse. A warm cache on an
integration branch does not guarantee a hit on main after merge.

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

The four packaged guides are real artifact inputs; ordinary documentation
is not. Neither kind of Markdown enters compiled-component cache keys. Files placed
inside the copied rootfs tree or theme payload remain real build inputs,
regardless of their extension.
Tests used directly during production build/qualification trigger Firmware;
its embedded CI validates the complete candidate. Mixed changes can trigger
both independent CI and Firmware. Expensive research experiments remain
opt-in.

Push triggers cover repository branches, not fork PRs; use manual
runs for a reviewed ref when needed. GitHub path filters have a 300-file
diff limit; use an explicit request or Run workflow for a very large change.

## Artifacts and recovery

The [Windows installer](../user/INSTALL.md) is the normal supported installation
path. It contains Debian 13 armhf, the paired Linux kernel, DTB, modules,
resume bootloader, RAM recovery and host tools. The separate RAM recovery
artifact contains the emergency serial backup/restore tools; the Linux FEL
uploader is a separate host-tools artifact. Neither is a second installer.

### Build graph

One Linux kernel is compiled and checked, including SUN5I_PM and the actual
SRAM object. Debian rootfs and independent RAM recovery use that same
production kernel. [Hardware Lab](../../hardware-lab/README.md) builds its own
kernel and MMC-disabled RAM kit, independently of this graph. The bootloader
build compares the cold and resume paths with the historical reference before
the installer is assembled.

The installer checks all manifests and exact same-run authorization. Assembly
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

### Build provenance

BUILD-COMMIT
identifies the verified assembly; CONTENT-BUILD-COMMIT records
cached native content. Only successful complete runs are eligible.

### Linux RAM-only recovery

Extract same-run `pb626-debian-recovery` and `pb626-fel-host-tools` (or use
the verified local lab FEL inputs). On Linux use
the repository's [prepare-fel-inputs.py](../../scripts/fel/prepare-fel-inputs.py) to prepare checked inputs, then
from a cold Menu/FEL session (example paths):

    python3 scripts/fel/prepare-fel-inputs.py --host ./fel-host --output ./lab
    sudo env PB626_LAB_DIR="$PWD/lab" PB626_FEL_TOOL="$PWD/lab/sunxi-fel" \
        bash recovery/fel-boot.sh recovery elan-emmc-backup diagnostic

Adjust paths to the extracted artifacts. Existing sunxi-fel must match the
host manifest unless `--trust-local-fel-sha256 SHA256` explicitly supplies
a separately trusted digest. Use a fresh output directory for normal use. Do not issue SPL twice per power cycle.
This is a RAM boot, not a Linux installation procedure. The normal Windows
kit has its own recovery launcher. See [backup format](../../scripts/restore/README.md).

### Flash and restore semantics

Install writes the p1 filesystem, its raw kernel/DTB from LBA 80 and
the primary BT0 at LBA 16–63 last. It does not change the MBR/EBR,
BT1, other factory partitions or hardware boot areas. The same-run
RAM recovery authorizes exactly the bootloader hash bound to its
manifest. No arbitrary hash can be supplied by a peer.

Restore writes changed blocks from a verified full dump, including
user, boot0 and boot1. EXT_CSD is recorded and checked, not blindly
programmed. RPMB is not a raw restorable region. A backup is not a
substitute for a working physical recovery route.

See [Windows flashing](../user/INSTALL.md) for preparation, verification,
backup and reconnect instructions, and [suspend](SUSPEND.md) for hardware
acceptance.

## Distribution and retention

Use a successful Firmware run on `main` for development candidates. The installer
and separate Hardware Lab kit remain for 30 days; native and kernel stages and
UI review for 7 days, Debian base for 1 day, lab kernel for 3 days. Reports and
specialized recovery/host artifacts retain their workflow policy. Intermediate
artifacts remain necessary for same-run jobs and comparisons.

Publish a GitHub Release only after the owner accepts the exact native build
against [hardware acceptance](QUALIFICATION.md). CI alone is insufficient.
Use a tag on that commit, the complete installer archive from its successful
main run, archive SHA-256 and short notes with build/run and known limitations.
Prepare as draft; verify the archive and provenance before publishing. Do not
mix intermediate stages or include private factory inputs. Hardware Lab is a
separate research download, not a native firmware release.
