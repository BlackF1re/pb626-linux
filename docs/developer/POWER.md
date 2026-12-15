# Power, charging and frontlight implementation

User controls: [Power and frontlight](../user/POWER.md).

## Charging and telemetry

Charging uses the pinned AXP209 driver's standard charge_behaviour sysfs
attribute. The PMIC selects USB/battery in hardware. USB current limits and
voltage protection are unchanged. Charge limit uses power_supply uevents and a
fallback battery timer with 3-point hysteresis.

Shutdown restores automatic charging for the RAM charger.

AXP209 terminates the CC/CV cycle in hardware when cell current falls below
10% or 15% of the configured charge current, and can recharge after cell
voltage drops by about 100 mV (datasheet §9.3). SOC saturation does not inhibit
the charger.

The PB626 AXP209 driver validates the immutable board ceiling from the
monitored-battery DT node. The shipped ELAN DT selects 500 mA at the
owner's request; this higher rate is not physically qualified. Missing or
invalid data falls back to the original 300 mA. Sysfs cannot exceed the
board ceiling. The driver sets and verifies the current at probe in
native and RAM boot.

USB input current and signed battery current are separate measurements.
FULL does not change charger limits.

AXP209 automatically adapts charging to available input power and handles
CC/CV and termination; no periodic software current regulator is required.
300 mA is its minimum programmable constant charge current. Precharge and
termination currents scale in hardware with the configured CC value; voltage,
temperature thresholds and safety timers are unchanged. With 500 mA CC,
precharge is 50 mA and termination is 50 or 75 mA, according to the
unchanged hardware termination setting.

Battery SOH does not establish a safe faster rate. PB626 cell-temperature
sensing and the 500 mA rate are not qualified. Do not use SoC or PMIC die
temperature as a cell-temperature substitute. The probe reports the current
settings, USB input limit and battery temperature if exported.

### State of charge

The gauge starts from a valid checkpoint or raw PMIC SOC and integrates net
cell charge in 1/45 microamp-hour units. Capacity updates preserve fractional
SOC. A full anchor requires raw 100%, external power, enabled charging, PMIC
Full status and battery current below 10 mA in magnitude. A charge limit
uses estimated SOC with three-point hysteresis and supplies no anchor.

Bulk charging follows the counters. Three consistent full-to-full intervals
with sufficient throughput can establish charge efficiency (95-100%).
Until efficiency or health is confirmed, the gauge allows bounded correction
during taper. Discharge correction requires persistent disagreement and is
limited by elapsed time and measured discharge.

A rested reference requires continuous awake samples, low current, terminal
voltage within 25 mV of open-circuit voltage (OCV), stable raw SOC and OCV,
and stationary counters. One wake sample is insufficient. Without a learned
curve, correction after 30 minutes uses raw SOC on battery. In bypass it
requires repeated visits to the same voltage after measurable discharge
and recharge, with raw SOC close to the displayed estimate. Rest corrections
are limited to one percentage point per ten minutes.

Clean same-boot full-to-low discharges associate rested OCV with measured
charge removed. The persistent `battery-cell` curve requires agreement across
discharges in each 25 mV band. A disagreement over five percentage points
between the curve and raw SOC blocks that rested correction and invalidates
the partial window.

### Capacity and health

Automatic capacity starts at design capacity. A nonzero manual setting
overrides the capacity used for SOC. Charging & battery status displays
usable and design capacity, SOH, evidence type, count and confirmation state.
Learning uses measured charge and independent PMIC readings. Displayed SOC
and the configured charge limit never serve as capacity references.

- Direct observations run from confirmed full to two qualifying low readings.
  Verified charge inhibition preserves the window across USB changes. Actual
  discharge still counts. Invalid directional counters, charging or cumulative
  recharge above 300 microamp-hours invalidate the window.
- Long partial intervals require at least 30 percentage points and 100 mV
  of matching OCV change. Net counters alone can support these and SOC.
- With directional counters, shorter discharges can contribute from two
  points at rest or four with load. Short charges require at least four
  points. Weight grows with squared span up to 20 points. Loaded readings,
  charging and repeated coverage carry less weight. A discharge reserved
  for a direct observation cannot also count as an independent partial vote.

Both window types can resume once after orderly shutdown if the checkpoint,
time and counter changes agree. Rest drift is tracked separately from cell
throughput. When cell temperature is available, learning requires 10-40 C.

Two consistent direct observations or three consistent partial estimates
confirm capacity. Early estimates can adjust in either direction. Once
stable, a second consistent lower batch reduces working capacity temporarily.
A third is required to record wear. After detected removal, two corroborating
deep discharges can establish a replacement cell. To reset explicitly, use
Power & Battery > Battery calibration or
`sudo /usr/sbin/pb626-device-ctl battery-health-reset`.
Manual capacity and charging preferences are retained.

ETA requires available measurements and excludes CV taper. The displayed
resistance is the uncalibrated AXP209 compensation coefficient.

## Battery measurement history

The AXP209 driver exposes separate unsigned 32-bit charge and discharge
counters plus ADC frequency in `axp209_coulomb_raw`. The existing net counter
ABI remains unchanged. Raw counts convert to uAh with
`delta_count * 32768000 / (3600 * adc_hz)`; unwrap modulo 2^32 and reject
implausible deltas, counter resets and rate changes.

The locked battery sampler records internal telemetry in
`/var/lib/pb626/battery-history.csv` with one 512 KiB rotated file.
Rows include boot ID, wall time (zero if invalid), boot/awake time, raw and
estimated SOC, capacity, cell current/voltage, OCV, PMIC resistance, charger
state, USB current/voltage, raw counters and SOH evidence. Missing unsigned
measurements use -1 (raw ADC rate zero). SOC, health learning and history
share the same counter snapshot.

History is diagnostic only; it cannot change charging or protection policy.
The existing sampler writes at minute boundaries, on observed power/flow
changes and orderly checkpoints. Missing telemetry and sleep leave gaps.
The storage-isolated RAM charger cannot append records, but a later Debian
boot can read its surviving hardware counters. Do not infer continuous
CV duration or gross charge across unverified counter discontinuities.

The host-side `scripts/experiments/battery-history.py` reports observed
cell charge/discharge, covered hours and rejected intervals from the CSV
files (oldest first). It uses separate hardware counters, handles wraps,
and skips unknown rates, missing rows, detected battery absence and
cross-boot intervals rather than assigning unverified charge.

Battery calibration reset removes both history files as well as learned state.
No additional daemon, raw register writes or forced battery cycling is needed.

## USB wake

USB wake uses power/wakeup on axp20x-usb and the VBUS_PLUGIN wake IRQ.

## Frontlight and shutdown scheduling

Frontlight transitions use standard backlight sysfs and an on-demand C helper,
normally 0–220 ms. Zero brightness is gated off. The battery timer evaluates
solar elevation at minute-scale resolution while awake, respecting idle dim.
Emergency shutdown paths retain immediate power gating.

Daily shutdown uses a nonpersistent systemd OnCalendar timer.

## Rotation

Screen rotation uses RandR on the dummy output; the E Ink bridge
performs physical scanout rotation without a second shadow framebuffer.
The unprivileged action changes the root dimensions and absolute input CTMs
under one X server grab and rolls both back on failure.

## Battery state and policy timers

The charge-policy helper publishes root-owned read-only state, including distinct
states for bypass and limit-mode inhibition.

Power-supply events share a non-retriggering three-second timer. The fallback
and critical-battery confirmation timers run independently. Battery checks have
no start-rate lockout. Inhibition suppresses stale Full/Charging states.

Normal-boot battery timers start after board restoration via multi-user.target.
Stale estimates display as unknown. Warning and shutdown are independently
enabled. Either raw or estimated SOC can warn. Shutdown requires repeated
critical raw readings and a final charger check. USB wake is
restored independently of gadget binding; failed early restoration is retried
and reports the sysfs path.

## Charger-only boot

### Policy

The AXP209 register 00H bit 0 reports ACIN/VBUS startup; bits 7/5
report live presence ([datasheet §10.1](https://dl.linux-sunxi.org/AXP/AXP209_Datasheet_v1.0en.pdf)).
The patch captures the startup bit before MFD children probe, exposing
read-only `pb626_boot_source` and `pb626_external_present`.
**Note:** the startup bit identifies external power; it does not identify the power key.

| Condition | Behavior |
| --- | --- |
| Default, read failure or unqualified | Normal multi-user boot |
| Qualified external startup | `pb626-charge.target`; no desktop/iwd/USB gadget |
| New PEK press | Normal target in the same boot |
| Absent ACIN and VBUS, two samples ≥1 s apart | Final recheck, then normal poweroff |
| PMIC/PEK/render setup failure | Normal boot |

The qualification marker and override are documented in the [user guide](../user/POWER.md#charger-only-boot).
Normal reboot sets a one-use normal-next-boot marker. Kernel discovery may load
drivers. Charger limits, BT0, FEL and recovery DTB are unchanged.

### Display and operation

The 758×1024 binary battery uses 9× Kaarne body/terminal proportions. Unknown
SOC shows --%. A numeric 100% remains distinct from FULL. Both charger
screens require raw and estimated 100%, external power, enabled charging,
hardware Full status and battery current within 10 mA of zero. A transition
between 100% and FULL redraws even when SOC has not changed.

The RAM charger polls at 2 s while charging and 15 s when full with working
uevents; keys and power events remain active. The systemd charger uses a
15 s fallback. No automatic suspend or poweroff on FULL is enabled pending
hardware qualification. The probe reports separate input and cell currents,
voltages, charger state and configured current.

The isolated early RAM charger uses the same coulomb estimator and DT design
capacity, with a fresh hardware-gauge anchor at each cold boot because eMMC is
disabled. Its transient estimate is not a persistent health observation.
Normal Debian restores a valid checkpoint using elapsed RTC time to bound the
counter delta; without a usable clock the conservative 3% cross-boot limit applies.

First and every tenth changed percentage: full quality; otherwise
GL16. Partial render failure retries full quality. The poweroff service
renders the configured PGM or white; render failure must not delay
critical shutdown. Reconnect cancels pending unplug shutdown.

### Hardware checks

```sh
sudo /usr/libexec/pb626-charge probe
```

Record latched source, live presence, SOC and PEK availability. Test cold button,
USB and wall-adapter boot, cable-present key boot, unplug/reconnect, brownout,
plugged reboot, Menu/FEL, key takeover and charging current. Check whether input
insertion powers on the PMIC: Linux has no control while the board is fully off.
