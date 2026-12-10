# Actions

| Entry point | Purpose |
|---|---|
| Firmware | Production installer, automatically on main; manual on other refs |
| Firmware request | Explicit branch build request; optional isolated compiler audit |
| Hardware Lab | Separate MMC-disabled RAM kernel/initramfs and Windows kit; manual, or branch request |
| CI / Recovery tests | Fast checks and reusable gates called by Firmware |
| Bootloader | Independent SPL build/emulation; also used by Firmware |
| Developer experiments | Manual EPD/Xorg footprint, settings export, remote-access/RDP, payload comparison |

FEL tools and Windows tools are reusable jobs, not independent manual
entry points. Six formerly separate experiment workflows are consolidated in Developer
experiments; obsolete experiment-branch triggers are retired (their old
refs retain their own workflow definitions). The explicit non-main
payload-audit request trigger and every job/artifact remain. The obsolete one-off
1375 mV CPU trial was superseded by Hardware Lab; compiler-audit-only
requests no longer build a full firmware. No unrelated feature branch is
merged. Production and hardware-lab kernel caches and output artifacts
are separate; only common host tools and verified recovery BusyBox
payload are reused.

To explicitly build on a development branch, update
`.github/firmware-build-request` or `.github/hardware-lab-build-request`
respectively. Ordinary documentation-only changes do not rebuild firmware.
