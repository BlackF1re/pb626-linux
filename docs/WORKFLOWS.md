# Actions

| Entry point | Purpose |
|---|---|
| [Firmware](../.github/workflows/megi-fel.yml) | Production installer; automatic for production changes on main, manual on a selected ref |
| [Firmware (branch request)](../.github/workflows/request-firmware.yml) | Automatic development-branch build when the request file changes |
| [Hardware Lab](../.github/workflows/hardware-lab.yml) | Independent kernel, MMC-disabled RAM image and Windows FEL kit; manual or development-branch request |
| [CI](../.github/workflows/ci.yml) / [Recovery tests](../.github/workflows/restore.yml) | Regression checks; also required by Firmware |
| [Bootloader](../.github/workflows/source-bootloader.yml) | Standalone (unpaired) SPL build and differential emulation; Firmware calls the paired build |
| [Developer experiments](../.github/workflows/experiments.yml) | Manual EPD/Xorg footprint, editable settings export, remote-access/RDP, payload comparison and kernel/ARM compiler audits |

FEL tools and Windows tools are reusable workflows, not manual entry
points. The compiler audits are opt-in experiments and never feed release
artifacts. The explicit non-main payload-audit request remains supported.

For a development-branch build, change `.github/firmware-build-request`
or `.github/hardware-lab-build-request`, or manually run Firmware or
Hardware Lab once their workflow definitions exist on the default branch.
Download `pb626-hardware-lab-windows` for hardware testing; it is not a
production installer. Bootloader validation requires the private reference
secret described in [the model documentation](../BT0-uncaged/emulator/README.md).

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
assembly and small helper builds are not individually cached. An already
running Firmware branch request is allowed to finish before the next request
runs, so verified caches can be saved.

Documentation-only changes outside build-input directories do not rebuild
firmware unless they change the Windows guide included in the installer.
Documentation changes trigger PR CI, including the documentation checks.
For the full artifact inventory see
[Flash kit](FLASH-KIT.md).
