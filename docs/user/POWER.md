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
Battery telemetry shows available measurements and an estimated charge time.
**Note:** estimated internal resistance is uncalibrated.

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
