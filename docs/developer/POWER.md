# Power, charging and frontlight implementation

User controls: [Power and frontlight](../user/POWER.md).

## Charging and telemetry

Charging uses the pinned AXP209 driver's standard charge_behaviour sysfs
attribute. The PMIC selects USB/battery in hardware. USB current limits and
voltage protection are unchanged. Charge limit uses power_supply uevents and a
fallback battery timer with 3-point hysteresis.

Shutdown restores automatic charging for the RAM charger.

Charging telemetry uses charge_full, charge_full_design, energy_full_design or
user-entered capacity. ETA requires available measurements and excludes CV taper.
Resistance uses internal_resistance when available; the fallback estimates OCV/current.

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
Stale samples show unknown SOC and are excluded from shutdown decisions. USB wake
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

The qualification marker and override are documented in the [user guide](../user/POWER.md#charger-only-boot).
Normal reboot sets a one-use normal-next-boot marker. Kernel discovery may load
drivers. Charger limits, BT0, FEL and recovery DTB are unchanged.

### Display and operation

The 758×1024 binary battery uses 9× Kaarne body/terminal proportions. Unknown
SOC shows --%. Integer SOC changes trigger updates via power_supply and a 15 s fallback.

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
