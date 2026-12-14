# Power and frontlight

Power & Battery contains Charging, Wake on external power and Power schedule.
Automatic frontlight is under Display.

## Charging

Select automatic charging, a charge limit or bypass in Charging. Bypass disables
charging; a weak USB source can still require battery power. The shutter Bypass
control switches between bypass and automatic charging while retaining the saved
limit and capacity.

The charge limit applies during normal operation. Shutdown restores automatic
charging; charging is inhibited during sleep in limit mode.
Battery telemetry shows current charge (SOC), estimated charge/runtime and
observed usable versus design capacity. The estimated health (SOH) includes
the evidence type, observation count and provisional/confirmed status.
Set battery capacity to 0 (auto) for adaptive operation.

The system learns during ordinary charging and discharging, including partial
cycles. A partial estimate needs settled readings at least 30 percentage points
apart; no forced deep discharge is needed. Before sufficient observations,
health may be unavailable or provisional. Confirmed SOH only decreases after
a further consistent series of lower measurements.

Bypass does not stop battery learning. A full-to-low observation can
continue across USB connection and disconnection if charging is inhibited
while connected and the hardware directional counters confirm no significant
recharge. Rested measurements in bypass can also support partial learning.
A weak USB source may still discharge the battery.

After battery replacement, open **Power & Battery → Battery calibration**
and confirm the reset. Charging preferences and manual capacity are retained;
set capacity to 0 to resume automatic learning. A reset does not discharge
or charge the battery. See [battery telemetry implementation](../developer/POWER.md#charging-and-telemetry).

Charge current is managed by the AXP209 controller, including adaptation to
available input power. The ELAN board selects a fixed 500 mA cell-current
ceiling instead of the original 300 mA. There are no user current profiles
or software current-search algorithms. This higher rate is not physically
qualified for the original battery; use a battery and board confirmed
suitable for it. Do not charge a damaged or swollen cell.

100% SOC does not mean charging has finished. AXP209 terminates charging
automatically when cell current tapers to its hardware threshold; the charger
screen shows FULL only after confirmed completion. USB input current can remain
nonzero because it also powers the reader. Charging & battery status shows
USB input current and signed battery current separately.

The device also saves a bounded measurement history during Debian operation.
For troubleshooting, copy `/var/lib/pb626/battery-history.csv` and its rotated
`.csv.1` file if present (root access required). These contain internal cell
measurements, not external USB-meter estimates. A calibration reset clears
the history. The isolated RAM charger does not write to storage.
Use `scripts/experiments/battery-history.py` on a computer with Python 3
to summarize the copied files, oldest first.

**Note:** the displayed AXP209 compensation resistance is uncalibrated.

A hatched battery fill indicates bypass, an optional bolt indicates external
power, and an outline with a dash indicates an unavailable sample.

## Frontlight and rotation

Set brightness in Display or the shutter. Automatic frontlight uses latitude
and longitude in decimal degrees, with the selected brightness enabled at
sunset and disabled at sunrise. Manual changes remain until the next solar
transition. The device remembers brightness when switched off.

The shutter rotation button cycles normal, left, inverted and right. Rotation
lasts for the session.

## Sleep and scheduled shutdown

Wake on external power controls wake from suspend. Set inactivity actions in
Power & Battery. Daily shutdown uses local time and respects active inhibitors.
Scheduled power-on is unavailable.

## Charger-only boot

Charger-only boot is an experimental opt-in mode. When enabled, external-power
startup displays the battery screen. Press Power to start the normal desktop;
disconnecting external power triggers shutdown. Normal reboot starts the desktop.

Enable after [hardware acceptance](../developer/QUALIFICATION.md) by creating
`/etc/pb626/charge-qualified` as root. Remove the file or boot with
`pb626.charge=off` to disable the mode.
See [implementation and hardware checks](../developer/POWER.md#charger-only-boot).
