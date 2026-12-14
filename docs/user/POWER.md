# Power and frontlight

Power & Battery contains Charging, Wake on external power and Power schedule.
Automatic frontlight is under Display.

Charging uses the pinned AXP209 driver's standard charge_behaviour sysfs
attribute. Bypass inhibits the charger; the PMIC's power path selects
USB/battery in hardware. USB current limits and voltage protection are
unchanged. A weak source can still require battery supplementation. Charge
limit uses power_supply uevents and fallback battery timer, with a
3-point hysteresis.

During sleep, limit mode inhibits charging to avoid overshoot. Shutdown restores
automatic charging for the RAM charger. **Note:** the charge limit applies only
during normal boot. Preferences take effect when saved.

Battery SOC is estimated from the AXP209 net coulomb counter, anchored to its
hardware gauge and confirmed full charge. Charge is accumulated exactly in
1/45 microamp-hour units, with rounding only at publication. A capacity
calibration change preserves fractional SOC until the next full anchor.

The panel, normal-boot charge limit,
warning, shutdown threshold and charge-only systemd target use the same rounded
estimate. The hardware gauge remains an independent conservative shutdown guard and
warns at its critical threshold;
a confirmed low-battery shutdown logs raw and estimated SOC, voltage and current.
PMIC hardware voltage/current protection remains unchanged.

Automatic capacity starts at the reported design capacity. Charging & battery
status shows usable/design capacity and SOH, evidence type, observation count
and provisional/confirmed status. A user-entered capacity overrides automatic
SOC capacity; set it to zero for adaptive operation.

A direct observation starts at confirmed full and ends at two low-gauge,
low-voltage, light-load samples within the same boot. Two consistent direct
observations establish capacity. No forced deep discharge is performed.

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

USB wake uses power/wakeup on axp20x-usb and the VBUS_PLUGIN wake IRQ.
This controls suspend/resume only.

Frontlight transitions use standard backlight sysfs and an on-demand C helper,
normally 0–220 ms. Zero brightness is gated off and remembered brightness is
retained. Manual changes win until the next solar transition. Enter latitude
and longitude in decimal degrees; sunset enables the chosen level, sunrise
disables it.

The normal-boot battery timer evaluates solar elevation at
minute-scale resolution, without waking the suspended device or overriding idle
dim. Emergency shutdown paths retain immediate power gating.

Daily shutdown uses a local-time, nonpersistent systemd OnCalendar timer and
respects logind inhibitors. RTC power-on alarms are disabled pending qualification.

Screen rotation uses RandR on the dummy output; the E Ink bridge
performs physical scanout rotation without a second shadow framebuffer.
The unprivileged action changes the root dimensions and absolute input CTMs
under one X server grab and rolls both back on failure. The shade button
cycles normal, left, inverted, right; rotation is session-local.

The Bypass control switches between bypass and automatic charging while retaining
the configured limit and capacity. Limit-mode inhibition has its own state.
Bypass uses a hatched battery fill; external
power has an optional bolt. Unavailable charge samples show an outline and dash.
The charge-policy helper publishes root-owned read-only state; the shell reads that state.

Power-supply events share a non-retriggering three-second timer. The fallback
and critical-battery confirmation timers run independently. Battery checks have
no start-rate lockout. FULL requires 100% raw and estimated SOC, online USB,
enabled charging and near-zero current. Inhibition suppresses stale Full/Charging
states while preserving the coulomb-based estimate.

Normal-boot battery timers start after board restoration via multi-user.target.
Stale estimated samples show unknown SOC and are excluded from estimated
shutdown decisions; the independent raw guard remains active. USB wake
is restored independently of gadget binding; failed early restoration is retried and reports the sysfs path.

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

Enable only after physical acceptance using `/etc/pb626/charge-qualified`.
Remove it or use kernel parameter `pb626.charge=off` to disable.
Normal reboot sets a one-use normal-next-boot marker. Charger-only boot uses a
systemd target; kernel discovery may load drivers. Charger limits, BT0, FEL and recovery DTB are unchanged.

### Display and operation

The 758×1024 binary battery uses 9× Kaarne body/terminal proportions. Unknown
SOC shows --%. Integer SOC changes trigger updates via power_supply and a 15 s fallback.
The isolated early RAM charger uses the same coulomb estimator and DT design
capacity, with a fresh hardware-gauge anchor at each cold boot because eMMC is
disabled. Its transient estimate is not a persistent health observation.
Normal Debian restores a valid checkpoint using elapsed RTC time to bound the
counter delta; without a usable clock the conservative 3% cross-boot limit applies.

First and every tenth changed percentage: full quality; otherwise
GL16. Partial render failure retries full quality. The poweroff service
renders the configured PGM or white; render failure must not delay
critical shutdown. Reconnect cancels pending unplug shutdown.

### Verify

```sh
sudo /usr/libexec/pb626-charge probe
```

Record latched source, live presence, SOC and PEK availability. Test cold button,
USB and wall-adapter boot, cable-present key boot, unplug/reconnect, brownout,
plugged reboot, Menu/FEL, key takeover and charging current. Check whether input
insertion powers on the PMIC: Linux has no control while the board is fully off.
