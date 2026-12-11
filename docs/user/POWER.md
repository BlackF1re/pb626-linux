# Power and frontlight

The PB626-specific Kaarne build adds Charging, Wake on external power and
Power schedule under Power & Battery, and Automatic frontlight under Display.
No external UI modules or resident power daemon are installed.

Charging uses the pinned AXP209 driver's standard charge_behaviour sysfs
attribute. Bypass inhibits the charger; the PMIC's existing power path selects
USB/battery in hardware. USB current limits and voltage protection are
unchanged. A weak source can still require battery supplementation. Charge
limit uses the existing power_supply uevents and fallback battery timer, with a
3-point hysteresis.

While sleeping, limit mode inhibits charging until resume to avoid an
unmonitored overshoot. Normal shutdown restores auto charging, so the separate
RAM charger still works. The limit is a normal-boot policy, not an off-state
charging limit. Default policy is unchanged until the user saves a preference.

Charging telemetry uses charge_full, charge_full_design, energy_full_design
or a user-entered nominal capacity. Missing measurements yield unavailable,
not a fabricated ETA. Resistance is the standard internal_resistance attribute
when supplied, otherwise a rough OCV/current estimate, not a calibrated ESR
measurement. Charge ETA from present current ignores the CV taper.

USB wake uses power/wakeup on axp20x-usb. The kernel's VBUS_PLUGIN wake IRQ
controls suspend/resume; no change to PMIC power-on or the early charger.
Both s2idle and deep behavior need physical qualification.

Frontlight transitions use standard backlight sysfs and an on-demand C helper,
normally 0–220 ms. Zero brightness is gated off and remembered brightness is
retained. Manual changes win until the next solar transition. Enter latitude
and longitude in decimal degrees; sunset enables the chosen level, sunrise
disables it.

The existing normal-boot battery timer evaluates solar elevation at
minute-scale resolution, without waking the suspended device or overriding idle
dim. Emergency shutdown paths retain immediate power gating.

Daily shutdown uses a systemd OnCalendar timer (local time, not persistent
catch-up), respecting logind inhibitors. RTC alarm from a fully powered-off
board is not qualified; the UI does not pretend that WakeSystem or resume
can power on a switched-off PMIC. No power-on alarm is armed.

Screen rotation uses RandR on the dummy output; the existing E Ink bridge
performs physical scanout rotation without a second shadow framebuffer.
The unprivileged action changes the root dimensions and absolute input CTMs
under one X server grab and rolls both back on failure. The shade button
cycles normal, left, inverted, right; rotation is session-local. Actual
panel and touch alignment require device testing.

The quick settings Bypass control toggles the saved charge policy between
bypass and automatic charging (the configured limit and nominal capacity are
retained). Limit-mode inhibition is not bypass. The status bar uses a hatched
battery fill in bypass mode and a separate optional bolt for external power. An
unavailable charge sample is shown as an outline with a dash.

A root-owned read-only runtime state is published by the existing charge-policy
helper; the shell does not write PMIC attributes or infer bypass from battery
status.

Power-supply change events start a non-retriggering three-second event timer;
frequent notifications share one battery-check invocation. The minute-scale
fallback and the separate critical-battery confirmation remain independent.
The check has no systemd start-rate lockout. In the status bar, FULL requires
100% raw and estimated SOC, online USB, enabled charging and near-zero battery
current. Charge inhibition suppresses stale Full/Charging states without
changing the coulomb-based SOC estimate.

Normal-boot battery timers deliberately do not pull boot selection into timers.target.
The fallback starts from multi-user.target after board restoration. A stale or
unavailable sample keeps the battery outline visible with an unknown marker, never
reuses stale SOC for shutdown decisions. USB wake policy is separate from USB gadget
binding; early restoration is retried and failures identify the actual sysfs path.

## Charger-only boot

### Policy

The AXP209 register 00H bit 0 reports ACIN/VBUS startup; bits 7/5
report live presence ([datasheet §10.1](https://dl.linux-sunxi.org/AXP/AXP209_Datasheet_v1.0en.pdf)).
The patch captures the startup bit before MFD children probe, exposing
read-only `pb626_boot_source` and `pb626_external_present`.
A nonexternal startup is not necessarily a power-key press.

| Condition | Behavior |
| --- | --- |
| Default, read failure or unqualified | Normal multi-user boot |
| Qualified external startup | `pb626-charge.target`; no desktop/iwd/USB gadget |
| New PEK press | Normal target in the same boot |
| Absent ACIN and VBUS, two samples ≥1 s apart | Final recheck, then normal poweroff |
| PMIC/PEK/render setup failure | Normal boot |

Enable only after physical acceptance using `/etc/pb626/charge-qualified`.
Remove it or use kernel parameter `pb626.charge=off` to disable.
Normal reboot uses a one-use normal-next-boot marker.
This is a systemd target, not suspend-to-RAM; kernel discovery may load
drivers. No change to charger current/voltage, BT0, FEL or recovery DTB.

### Display and operation

The binary 758×1024 battery uses the same 9× Kaarne body/terminal
proportions. Unknown SOC shows --%, not 100%. Update on integer SOC
change via power_supply notifications plus 15 s fallback.

First and every tenth changed percentage: full quality; otherwise
GL16. Partial render failure retries full quality. The poweroff service
renders the configured PGM or white; render failure must not delay
critical shutdown. Reconnect cancels pending unplug shutdown.

### Verify

```sh
sudo /usr/libexec/pb626-charge probe
```

Record latched source, live presence, SOC and PEK availability.
The host and ARM transition tests check overrides, 0–100/unknown
SOC, debounce, PMIC errors and fresh/repeated PEK events.

Physical tests: cold button/USB/wall-adapter boot, cable-present key
boot, unplug/reconnect, brownout, reboot while plugged, Menu/FEL,
key takeover and actual charging/current. Verify whether the PMIC
powers on from input insertion at all; Linux cannot change behavior
while fully off. Do not qualify from register documentation alone.
