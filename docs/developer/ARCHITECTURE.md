# Desktop and hardware architecture

[Touch gestures](#touch-gesture-policy) · [Settings ownership](#settings-ownership-and-linux-interfaces) · [Widget API](#external-widget-api)

The default reader image installs Kaarne, built from scripts/build/kaarne-revision.
Matchbox Desktop, Panel and the old PB626 taskbar are not built or installed.
The pb626-x11-clients package supplies the patched window manager and
other X11 clients; Kaarne supplies its own keyboard. The board
runtime does not require a particular DE. An administrator may provide
/etc/pb626/session and its paired /etc/pb626/session-event executable.

The active DE owns network selection, session launch and policy, application
DPI, sleep/lock appearance, shutdown artwork, inactivity stages, physical
button mappings, pointer fallback and keyboard focus. Its system-settings UI
requests authorized CPU, storage, clock and battery policy changes. The OS owns
authorization, drivers, critical battery protection, hardware sleep barriers
and physical E Ink scanout.

The distribution builds a specialized Kaarne from a pinned revision and its own
fixed C settings source. Package administration is a headless, separately
authorized native helper; no distribution-owned settings GUI remains. Raw
physical key edges and the generic display request contract use the existing X
connection; no daemon added.

Legacy configuration files are retained for recovery/manual migration, but
are not consulted by the renderer for DE decisions. RTC continuation and physical testing of new revisions remain separate gates; do not infer wake support from
successful compilation. New image packaging and upgrade must be tested
separately from unit tests.

The validated device-control command is `pb626-device-ctl`. Authorization remains with the narrow doas rule and validated subcommands; it is not a general root shell.

The generic X session dispatcher and board-to-session event dispatcher contain no Kaarne or Matchbox selection. The native image installs `/etc/pb626/session` and `/etc/pb626/session-event` as local policy, pointing to the independent Kaarne entry points. Replace both for another DE; no Kaarne fallback is imposed on that session. Without an event handler, no session-specific lock/wake artwork or power-key gestures are provided.

Use `scripts/build/kaarne-revision` to select the newest qualified release commit. The builder verifies its SHA and package identity/architecture, not a hard-coded release filename. This keeps image builds reproducible even as independent Kaarne releases change.

The checked-in PB626 window-manager theme is the shipped default.

Firmware artifacts record `KAARNE-REVISION`; the SHA256 manifest covers the independent Kaarne package and the revision pin. Runtime package version 0.2 marks the split package layout. The legacy keyboard diversion is removed only if owned by pb626-runtime; its old symlink is removed only if it points to the exact former private executable.

Fresh images seed the user-owned [button bindings](../../display/reader-buttons.conf).
See [desktop controls](../user/DESKTOP.md#physical-keys).

The optional connectivity provider uses the Debian HTTP connectivity endpoint
on the associated interface, no redirects or credentials; Kaarne checks healthy
connections every five minutes, retries failed probes after 5 and 10 seconds,
and requires three consecutive failures before reporting limited connectivity.
Portal responses are distinct; foreground cancellation is not a failed probe.
It is an indication, not proof of Internet reachability.

Disable external checks by creating
`~/.config/kaarne/disable-connectivity-check` and restarting the session.

Touch power is an optional device capability (`KAARNE_TOUCH_POWER_STATE`,
read-only state, and `touch-toggle` platform operation). The ELAN driver
releases all contacts, drains IRQ, asserts reset and disables its regulator
without removing the input device. Disabling touch is temporary: the driver
restores touch on every system resume and fresh probe. Sleep, shutdown and
reboot remain available regardless of touch state.

Other input devices and physical keys are unaffected. The board helper accepts
no arbitrary path or GPIO argument.

The packaged Matchbox adapter honors single-edge `_NET_WM_STRUT_PARTIAL` geometry and avoids its legacy incremental dock resizing for those clients. Kaarne reserves the statusbar's entire edge first, including both corners. Remaining navigation and application-tab docks yield to it, with horizontal reservations preceding vertical ones. Legacy docks without partial struts retain their original policy. The native client build checks actual dock rectangles with the patched WM on Xvfb.

## Touch gesture policy

The normal Kaarne keyboard process (not the HID keyboard) owns an XI2 passive
touch grab on the ELAN device's attached master, matching the physical
direct-touch source by XI2 Device Node and /dev/input/pb626_touch, not the Xorg
identifier. The distributor integrates fixed C sources after the pinned
downstream patch stack. Mouse and physical keys are not grabbed.

Kaarne receives its native events with a timestamped marker and handles
horizontal page swipes using existing PREV/NEXT targets; sliders, edit fields
and non-paginated surfaces retain their behavior. Native KOReader and
secure/unknown controls are passed through. External app drag scroll is
translated to bounded wheel steps, while hold-and-drag is native text selection
for supported AT-SPI text roles and xterm. The popup never steals focus.

Cut requires a fresh verified editable selection; unknown or password fields
never get Cut. Clipboard data is held only after explicit Copy/Cut, with a
bounded UTF-8 selection. Settings > Input and language > Touch gestures saves
user-owned preferences, read at the next contact. The standalone file picker
shares the swipe rules. Exceptions are exact, case-insensitive comma-separated
WM_CLASS values. No kinetic animation.

On-device testing of XI2 ownership, selection, rotation, lock, wheel behavior
and application compatibility remains required.

The optional touch-off status icon follows actual controller state. Status indicators pack the visible glyph and label bounds; the battery bolt only consumes space while visible. Wi-Fi signal refresh is independent of HTTP reachability. The storage page invokes the existing validated mount/unmount provider directly.

The desktop creates one hostname-independent Xauthority record (FamilyWild,
empty address, display :0) with a fresh 128-bit MIT-MAGIC-COOKIE-1 at each
startup. Changing the device hostname does not require restarting the X session
or updating credentials in running clients. Xorg remains local-only (`-nolisten
tcp`); the credential is root-owned and readable only by the reader group
(0640, runtime directory 0750). No access-control bypass is introduced.

The host Xvfb test exercises a stale hostname record with the same cookie, the
valid record, missing/incorrect credentials and renewal.

## Settings ownership and Linux interfaces

The reader image builds a specialized Kaarne from the revision in
`scripts/build/kaarne-revision`. The distribution owns the complete adapted [source
page list](../../display/kaarne/settings-pages.inc) and [settings
backend](../../display/kaarne/settings-backend.c). The build replaces those two
upstream source files before compiling. There are no installed page manifests,
extension descriptors, settings providers or module hooks. All thirteen
PocketBook pages and ordinary Kaarne pages are fixed C code in one interface.

When updating the pinned revision, review the two adapted files against
upstream.

The existing disposable Kaarne worker reads state and executes actions
without blocking the shell. Its responses contain only values or dynamic
choices for fixed fields. Board writes exec `/usr/bin/doas -n` directly
against the validated `/usr/libexec/pb626/button-actions/control` controller;
no arbitrary commands are allowed. Package removal is separately
authorized by `pb626-package-admin`, not by the UI. The package inventory
helper does not describe UI pages.

Critical battery protection, driver behavior and sleep barriers remain OS
policy, independent of Kaarne. Use a physical touch-power binding before
switching the touch controller off. USB/network disconnection, SSH changes,
touchscreen power changes and package removal retain explicit confirmation. E
Ink settings are saved before the restart dialog; Cancel retains them for the
next desktop start. Wi-Fi adapter selection reads state only.

Saved Wi-Fi profiles use iwd's known-network API; the root controller validates
edits and prevents changes while tethering.

Tests cover the fixed page list, state readback and exact privileged argv
construction without invoking root. Physical device behavior still needs
hardware qualification. No additional resident service or GUI is installed.

### Standard Linux interfaces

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

For the user-facing behavior of this specialized build see [Kaarne on PocketBook](../user/DESKTOP.md).

The session event interface accepts `power-tap 1|2`, `sleep`,
`wake [--wait-frame]`, and `wake-presented`. Handlers run as reader;
a successful sleep handler means the frame/lock state is ready.
Resume requests authentication, never unlocks.

## External widget API

Bus name, object interface: `org.kaarne.PanelWidgets1`, object path
`/org/kaarne/PanelWidgets1`. Publish(service, id, title, value, detail,
percent, actionable) has D-Bus signature `sssssib`; Remove(service,id) has
signature `ss`. Own a stable well-known session bus service name and use a
stable ASCII ID. The host validates ownership, accepts UTF-8 strings up to 95
bytes, percent -1 (no gauge) or 0–100.

The unicast Activated(id) signal is emitted on a user tap when actionable. The
provider is removed on loss of its name or connection. No polling, executable
commands, shell scripts or foreign graphics are accepted by the host. Widgets
appear in the live catalog and only appear in a panel after explicit placement
(or in the tray browser).

They share the 24-live-entry registry and per-panel pin limits. Existing XEmbed
and SNI clients need no changes.

Example provider: [examples/panel-widget.py](../../examples/panel-widget.py) (Python GI, optional on development systems; no new Python dependency in Kaarne).

Host tests cover independent session-bus ownership, publish/update, activation,
cleanup and asynchronous DBusMenu. See [qualification](QUALIFICATION.md)
for physical layout and memory checks.
