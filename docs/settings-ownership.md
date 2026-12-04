# Settings ownership

The reader image builds a specialized Kaarne from the revision in
`scripts/kaarne-revision`. The distribution owns the complete adapted
[source page list](../display/kaarne/settings-pages.inc) and
[settings backend](../display/kaarne/settings-backend.c). The build replaces
those two upstream source files before compiling. There are no installed
page manifests, extension descriptors, settings providers or module hooks.
All thirteen PocketBook pages and ordinary Kaarne pages are fixed C code in
one interface. When updating the pinned revision, review the two adapted
files against upstream.

The existing disposable Kaarne worker reads state and executes actions
without blocking the shell. Its responses contain only values or dynamic
choices for fixed fields. Board writes exec `/usr/bin/doas -n` directly
against the validated `/usr/libexec/pb626/button-actions/control` controller;
no arbitrary commands are allowed. Package removal is separately
authorized by `pb626-package-admin`, not by the UI. The package inventory
helper does not describe UI pages.

Critical battery protection, driver behavior and sleep barriers remain
OS policy, independent of Kaarne. Use a physical touch-power binding before
switching the touch controller off. USB/network disconnection, SSH changes,
touchscreen power changes and package removal retain explicit confirmation.
E Ink settings are saved before the restart dialog; Cancel retains them
for the next desktop start. Wi-Fi adapter selection reads state only.
Saved Wi-Fi profiles use iwd's known-network API; the root controller
validates edits and prevents changes while tethering.

Tests cover the fixed page list, state readback and exact privileged argv
construction without invoking root. Physical device behavior still needs
hardware qualification. No additional resident service or GUI is installed.

## Standard Linux interfaces

- Frontlight and power LED use the kernel backlight and LED classes; LED
  status is read directly as the unprivileged reader, writes stay in the
  validated controller for persistence.
- CPU frequency uses cpufreq policy sysfs, not guessed clock registers.
- Wi-Fi uses iwd D-Bus, rfkill, ip and iw (nl80211). Existing iwd profile
  files are edited only for options not exposed as writable D-Bus properties.
- USB uses the kernel configfs gadget API and systemd units. Mode is queried
  without elevation when readable, otherwise through the existing doas rule.
- SD storage uses sysfs, lsblk, findmnt and mount/umount with a board-specific
  external-card allowlist and USB export coordination.
- SSH, time, hostname, locale, sleep and shutdown use standard Linux/systemd
  utilities; package inventory/removal uses Debian dpkg with separate authorization.
- Diagnostics use power_supply, RTC, thermal/hwmon, procfs, statvfs and systemd.
  The SoC temperature sensor is selected by its exported type/name, not by index.
- Touch power is deliberately driver-specific: Linux runtime PM's auto/on
  setting permits/forbids automatic power management, not forced persistent
  disable. The ELAN driver uses the kernel regulator, IRQ and input subsystems
  behind its touch_enabled attribute, retaining the evdev node through sleep.
- Battery shutdown thresholds and E Ink waveform/mixed rendering are actual
  board policies or driver-specific features, not generic Linux settings.

The standard hardware interfaces do not imply unrestricted root access.
Keep the validated controller for writes that require privilege, persistence,
rollback, service coordination or board-specific safety checks.

For the user-facing behavior of this specialized build see [Kaarne on PocketBook](kaarne.md).
