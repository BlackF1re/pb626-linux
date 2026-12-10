# Actions

| Entry point | Purpose |
|---|---|
| [Firmware](../.github/workflows/megi-fel.yml) | Production installer; automatic for production changes on main, manual on any ref |
| [Firmware (branch request)](../.github/workflows/request-firmware.yml) | Automatic development-branch build when the request file changes |
| [Hardware Lab](../.github/workflows/hardware-lab.yml) | Independent kernel, MMC-disabled RAM image and Windows FEL kit; manual or development-branch request |
| [CI](../.github/workflows/ci.yml) / [Recovery tests](../.github/workflows/restore.yml) | Regression checks; also required by Firmware |
| [Bootloader](../.github/workflows/source-bootloader.yml) | Independent SPL build and emulation; also required by Firmware |
| [Developer experiments](../.github/workflows/experiments.yml) | Manual EPD/Xorg footprint, editable settings export, remote-access/RDP, payload comparison and kernel/ARM compiler audits |

FEL tools and Windows tools are reusable workflows, not manual entry
points. The compiler audits are opt-in experiments and never feed release
artifacts. The explicit non-main payload-audit request remains supported.

For a development-branch build, change `.github/firmware-build-request`
or `.github/hardware-lab-build-request`, or manually run Firmware or
Hardware Lab. Download `pb626-hardware-lab-windows` for hardware testing;
it is not a production installer.

## Cache boundaries

| Cache | Invalidated by |
|---|---|
| Pinned Linux Git objects | Kernel source pin |
| Production kernel / DTBs | Ordered kernel patch manifest, relevant build inputs and compiler; board changes invalidate DTBs without recompiling the kernel |
| Lab kernel / DTB | Separate lab patch and build inputs; board changes invalidate the lab DTB, not its kernel |
| Debian base / recovery payload | Relevant recipes, toolchain where applicable, weekly package refresh |
| Native compiled binaries | Debian base, relevant C sources, build recipe and kernel UAPI |
| Kaarne build | Debian base, pinned Kaarne revision, downstream desktop sources/patches and build recipe |
| KOReader package | Pinned release recipe, KOReader patches and package metadata recipe |
| Native image | Kernel/DTB and native packaging inputs; unrelated recovery, FEL, audit and lab scripts do not invalidate it |
| SPL, Linux FEL and Windows FEL tools | Their own source and toolchain fingerprints; SPL also depends on the paired resume address |

Cached artifacts are verified before use. Only immutable pinned Linux
Git objects, common FEL tools and the verified recovery payload are shared
between production and Hardware Lab. Kernel binaries and kits are never
shared. The final stage is stamped with the current commit; native image
content retains its original content-build commit on a cache hit.
Regression checks and final packaging still run; cache reuse is not a
substitute for qualification. GitHub caches can be evicted and branch
scope limits cross-branch reuse.

Documentation-only changes do not rebuild firmware unless they change the
Windows guide included in the installer. DVFS documentation changes run CI.
