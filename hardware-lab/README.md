# Hardware Lab (RAM only)

Use the **Hardware Lab** Action, then download the separate
`pb626-hardware-lab-windows` artifact. It shares the pinned kernel source,
recovery BusyBox and FEL tools, not the production kernel binary or caches.
Both MMC controllers are disabled; no native image, installer or restore
tool is shipped. The voltage-adjustment patch is lab-only.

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

The existing portable Python sweep is an optional host research tool, not
installed on the reader or in the normal firmware. Separate journal for
each kit revision. After a failure, cold FEL and H (observed hang), K
(observed kernel fault), R (transport retry) or Q (stop). Do not label a
timeout as electrical failure without evidence. A 700 mV regulator limit
is not a safe CPU voltage. Preserve JSON, CSV and full log; optional
`-MeasurePower` is USB telemetry, not measured CPU power.

## Build

The workflow builds a separate kernel with `kernel.patch` and caches its
zImage and DTB independently. Pinned Linux source objects are reusable;
production kernel binaries are not. It verifies
the target ARM stress program under QEMU including injected corruption,
derives an MMC-disabled DTB from recovery, and replaces recovery init and
helpers with lab-only files. It checks the manifest and Windows PowerShell
parser/validation. Calibration and full qualification share this kit.
No lab artifacts feed Firmware. Physical tests still require the reader.
