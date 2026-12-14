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

Battery SOC is estimated from the AXP209 net coulomb counter, anchored to its
hardware gauge and confirmed full charge. Charge is accumulated exactly in
1/45 microamp-hour units, with rounding only at publication. A capacity
calibration change preserves fractional SOC until the next full anchor.

The panel, charge limit, warning, shutdown threshold and charge-only systemd
target use the same rounded estimate. The raw PMIC gauge remains an independent
conservative shutdown guard and warns at its critical threshold. Confirmed
low-battery shutdown logs both SOC estimates, voltage and current. PMIC hardware
voltage/current protection remains unchanged.

Automatic capacity starts at the reported design capacity. Charging & battery
status shows usable/design capacity and SOH, evidence type, observation count
and provisional/confirmed status. A user-entered capacity overrides automatic
SOC capacity; set it to zero for adaptive operation.

A direct observation starts at confirmed full and ends at two low-gauge,
low-voltage, light-load samples within the same boot. Two consistent direct
observations establish capacity. No forced deep discharge is performed.

USB in bypass (or another verified charging-inhibited state) can preserve
a direct window, including actual cell discharge on a weak supply. Separate
hardware charge/discharge counters must remain valid; actual charging,
unverified inhibition while USB is present, counter discontinuity or more
than 300 microamp-hours of cumulative recharge invalidate the observation.
SOC and partial learning can still use the legacy net counter if directional
telemetry is unavailable. Direct windows remain same-boot only.

Partial observations use independent-of-userspace-SOC settled PMIC readings
with at least 30 percentage points and 100 mV of same-direction OCV change.
Net measured charge must dominate total throughput. A five-point span margin
makes the capacity estimate conservative. Three consistent partial windows
establish capacity. PMIC references are not a validated cell-specific OCV curve;
partial estimates are less reliable than direct measurements.

Partial windows survive orderly shutdown with a matching counter checkpoint,
valid elapsed time and plausible counter changes. Interrupted or inconsistent
windows are discarded. Confirmed capacity decreases only after a further
consistent series of lower observations; a provisional estimate can change
either way. Reset learned SOC, SOH and pending windows after replacing the
battery in Power & Battery → Battery calibration, or run
`sudo /usr/sbin/pb626-device-ctl battery-health-reset`.
Manual capacity and charging preferences are retained.

ETA requires available measurements and excludes CV taper. The displayed
resistance is the uncalibrated AXP209 compensation coefficient.

A quiet battery with current within 10 mA and terminal voltage within 25 mV
of reported OCV can slowly correct SOC towards the PMIC estimate after
30 minutes of continuous observation (at most one percentage point per ten
minutes). This includes a stationary external supply with no active charging.
Charging, load, suspend or an observation gap over 150 seconds interrupt
correction. A qualified quiet wake after long unplugged suspend can provide
a partial reference. The raw shutdown guard remains independent.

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
measurements use -1 (raw ADC rate zero). Counter snapshots are independently
read and may differ from the SOC snapshot by a small sampling delay.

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
no start-rate lockout. FULL requires 100% raw and estimated SOC, online USB,
enabled charging and near-zero current. Inhibition suppresses stale Full/Charging
states while preserving the coulomb-based estimate.

Normal-boot battery timers start after board restoration via multi-user.target.
Stale estimated samples show unknown SOC and are excluded from estimated
shutdown decisions; the independent raw guard remains active. USB wake is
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
