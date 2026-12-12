# Stock E Ink update modes and selection

**Device:** PocketBook 626 Plus (U626), stock firmware 5.20.1157.  
**Evidence base:** static analysis of the supplied stock-system dump, including `boot/default.wbf`, `rootfs/lib/modules/epdc.ko`, `ebrmain/cramfs.img`, and the applications and libraries extracted from it.

Native renderer: [EINK.md](../developer/EINK.md).

## 1. Waveform data

The factory E Ink driver is `rootfs/lib/modules/epdc.ko` (Linux 3.0.8). It is loaded by `rootfs/etc/init.d/rcS` using:

```sh
insmod /lib/modules/epdc.ko
```

The driver defaults to `/boot/default.wbf` and exposes waveform_name,
waveform_info, waveform_status and waveform_override interfaces.

- `boot/default.wbf` and `boot/waveform.wbf` are byte-for-byte identical.
- SHA-256 of both files: `bc3e0338e3b537dfb69470727cae0bbba3e10aa62f82cc1a47fd7737447cc05f`.
- The WBF contains the factory waveform table for the ED060XD4 panel: 14 temperature intervals and six modes — INIT, DU, GC16, GL16, A2, and DU4.

See [EINK.md](../developer/EINK.md#factory-waveform-14-temperatures--6-modes) for the decoded transition capabilities and scan counts at different temperatures.

### Other waveform files (`rootfs/system/*.bin`)

| File | Size |
|---|---:|
| `a2.bin` | 262,476 bytes |
| `du.bin` | 32,988 bytes |
| `gc16.bin` | 262,364 bytes |
| `local.bin` | 262,364 bytes |
| `short_gc16.bin` | 131,292 bytes |
| `short_du.bin` | 16,604 bytes |

Normal EPDC use of these files remains unverified; the driver defaults to the WBF in `/boot`.

## 2. PocketBook launcher

`monitor.app` is the main process started during boot; the user-facing launcher is implemented separately in `bookshelf.app`. The latter contains `pocketbook::desktop::UpdateController`, which maps an internal update request type to an InkView API call.

| Launcher request type | InkView call | WBF mode |
|---:|---|---|
| 1 | `PartialUpdateBW` | DU |
| 2 | `PartialUpdate` | GC16 |
| 3 | `FullUpdate` | GC16 |
| 4 | `DynamicUpdateA2` | A2 (with a fallback path) |
| 5 | `PartialUpdateBlack` | GC16 |

The launcher call sites inspected in the binary contain requests of types **2 and 3**:

- Normal redraws of launcher elements, application icons, and the panel request partial GC16 updates.
- Scrolling launcher items also requests partial GC16 updates.
- Some transitions between states or views request a full GC16 update.

GC16 dominates the inspected launcher call sites. DU and A2 also appear in its dispatcher.

## 3. Other applications

Static inspection of application binaries found the following references to InkView update APIs:

| Application | Update calls found | Corresponding modes |
|---|---|---|
| `settings.app` | `PartialUpdateBW`, `PartialUpdate` | DU, GC16 |
| `eink-reader.app` | `DynamicUpdateBW` | DU |
| `picviewer.app` | `DynamicUpdateA2`, `ExitUpdateA2`, `PartialUpdate`, `FullUpdate` | A2, GC16 |
| `scribble.app` | `PartialUpdateBW`, `PartialUpdate` | DU, GC16 |

The boot animation `hourglass.bin` uses waveform=1 (DU) and waveform=4 (A2).

## 4. Qt applications

Qt uses PocketBook's own platform backend, `libqpocketbook2.so`. Its `EinkScreen` class routes update types from `doRedraw()` and `doManualRedraw()` to InkView APIs.

Backend paths:

| Backend request | InkView call | Mode |
|---|---|---|
| Full update | `FullUpdate` | GC16 |
| Partial update | `PartialUpdate` | GC16 |
| BW partial / dynamic BW | `PartialUpdateBW` / `DynamicUpdateBW` | DU |
| HQ partial / soft HQ | HQ-related InkView variants | GL16, with a GC16 path |
| DU4 partial | `PartialUpdateDU4` | DU4 |
| Dynamic A2 | `DynamicUpdateA2` | A2 |

The backend exposes `ExitUpdateA2` and update-completion waits.

## 5. Interpretation and limitations

InkView request types and WBF mode indices are independent; both launcher
PartialUpdate and FullUpdate map to GC16. HQ/Shadow are transition filters;
see [filter analysis](../developer/EINK.md#optional-experiments).
Mode eligibility follows the [temperature-specific transition table](../developer/EINK.md#factory-waveform-14-temperatures--6-modes).
Runtime tracing is required to quantify mode selection and frequency.
