# Hardware Lab (RAM only)

Use the **Hardware Lab** Action and download `pb626-hardware-lab-windows`.
The kit uses pinned Linux sources, recovery BusyBox and FEL tools with its own
kernel, voltage patch and caches. Both MMC controllers are disabled; the kit excludes native images, installers and restore tools.

## Single host interface (Windows PowerShell 5.1)

Extract the artifact, close PuTTY and run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\HardwareLab.ps1 -Action Qualify -Profile individual
```

Cold power off, enter FEL (Menu + USB), press Enter once. Never repeat SPL
in one power cycle. Optional `-Port COMx`. Profiles: `nominal` (factory
bands), `individual` (+75 mV), `distribution` (+150 mV, native default).
All 18 OPPs, 306 directed pairs, loaded requests and ondemand; see
[DVFS](https://github.com/BlackF1re/pb626-linux/blob/main/docs/research/DVFS.md) for method. Keep the complete qualification log.
On failure/timeout stop; cold power-cycle. No automated retry or voltage
change after failure. `-Action Validate` checks kit hashes without hardware.

## Calibration (existing lab sweep)

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\HardwareLab.ps1 -Action Calibrate
```

Calibration uses the portable Python host sweep. Keep a separate journal per kit
revision. After failure, cold FEL and H (observed hang), K (observed kernel fault),
R (transport retry) or Q (stop). **Note:** timeout alone cannot identify electrical
failure. Establish safe CPU voltage by testing; 700 mV is the regulator limit.
Preserve JSON, CSV and full log. `-MeasurePower` reports USB input telemetry.

## Build

The workflow builds the isolated kernel with `kernel.patch`, verifies ARM stress
under QEMU including injected corruption, derives the MMC-disabled DTB and
installs lab init/helpers. Manifest and Windows PowerShell validation cover the
shared calibration and qualification kit.
