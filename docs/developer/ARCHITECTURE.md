# Desktop and hardware architecture

[Touch gestures](#touch-gesture-policy) · [Settings ownership](#settings-ownership-and-linux-interfaces) · [Widget API](#external-widget-api)

The image installs Kaarne from `scripts/build/kaarne-revision` and the patched
Matchbox window manager in pb626-x11-clients. Kaarne supplies its keyboard.
Administrators can replace the DE through /etc/pb626/session and its paired
/etc/pb626/session-event executable.

The active DE owns network selection, session launch and policy, application
DPI, sleep/lock appearance, shutdown artwork, inactivity stages, physical
button mappings, pointer fallback and keyboard focus. Its system-settings UI
requests authorized CPU, storage, clock and battery policy changes. The OS owns
authorization, drivers, critical battery protection, hardware sleep barriers
and physical E Ink scanout.

Package administration uses a separately authorized native helper. Physical key
edges and generic display requests use the X connection. Settings, widgets and
input integrations use the desktop event loop and on-demand helpers. Legacy configuration
files are retained for manual migration; renderer policy comes from the active DE.

`pb626-device-ctl` exposes validated subcommands through a narrow doas rule.
The generic X/session event dispatchers load /etc/pb626/session and
/etc/pb626/session-event, which point to Kaarne by default. Replace both for
another DE. Session-specific artwork and power-key gestures require an event handler.
Select qualified Kaarne releases via `scripts/build/kaarne-revision`; the builder verifies SHA, package identity and architecture.

The checked-in PB626 window-manager theme is the shipped default.

Firmware artifacts record `KAARNE-REVISION`; the SHA256 manifest covers the independent Kaarne package and the revision pin. Runtime package version 0.2 marks the split package layout. The legacy keyboard diversion is removed only if owned by pb626-runtime; its old symlink is removed only if it points to the exact former private executable.

Fresh images seed the user-owned [button bindings](../../display/reader-buttons.conf).
See [desktop controls](../user/DESKTOP.md#physical-keys).

The connectivity provider probes Debian's HTTP endpoint on the associated interface
without redirects or credentials. Healthy connections are checked every five minutes;
failures retry after 5 and 10 seconds. Three failures report limited connectivity.
Portal responses are separate and foreground cancellation is excluded.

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

Kaarne's standard keyboard process owns an XI2 passive touch grab on the ELAN
attached master. It matches the physical direct-touch source by XI2 Device Node
and /dev/input/pb626_touch. Mouse and physical keys remain ungrabbed.

Kaarne receives its native events with a timestamped marker and handles
horizontal page swipes using PREV/NEXT targets; sliders, edit fields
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

Touch-off indicators follow controller state. Status indicators pack visible glyph
and label bounds; the battery bolt consumes space only when visible. Wi-Fi signal
refresh is independent of HTTP checks. The storage page calls the mount/unmount provider.

The desktop creates one hostname-independent Xauthority record (FamilyWild,
empty address, display :0) with a fresh 128-bit MIT-MAGIC-COOKIE-1 at each
startup. Hostname changes require no X session restart. Xorg uses `-nolisten tcp`;
the credential is root-owned, reader-group readable (0640, runtime directory 0750).

## Settings ownership and Linux interfaces

The build replaces the pinned upstream [page list](../../display/kaarne/settings-pages.inc)
and [settings backend](../../display/kaarne/settings-backend.c) before compiling.
Thirteen PocketBook pages and standard Kaarne pages form a fixed C interface.
Review both files when updating the upstream pin.

The disposable Kaarne worker reads state and executes actions asynchronously,
returning values and dynamic choices for fixed fields. Board writes invoke
`/usr/bin/doas -n` with validated arguments to `/usr/libexec/pb626/button-actions/control`.
`pb626-package-admin` handles package-removal authorization.

Use a physical touch-power binding before disabling touch. USB/network disconnection,
SSH changes, touch power and package removal require confirmation. E Ink settings
save before the restart dialog; Cancel defers application. Wi-Fi adapter selection
reads state only. Saved profiles use iwd's known-network API; the root controller
validates edits and blocks changes during tethering.

### Standard Linux interfaces

- Frontlight and power LED use the kernel backlight and LED classes; LED
  status is read directly as the unprivileged reader, writes stay in the
  validated controller for persistence.
- CPU frequency uses cpufreq policy sysfs.
- Wi-Fi uses iwd D-Bus, rfkill, ip and iw (nl80211). iwd profile
  files are edited only for options not exposed as writable D-Bus properties.
- USB uses the kernel configfs gadget API and systemd units. Mode is queried
  without elevation when readable, otherwise through the doas rule.
- SD storage uses sysfs, lsblk, findmnt and mount/umount with a board-specific
  external-card allowlist and USB export coordination.
- SSH, time, hostname, locale, sleep and shutdown use standard Linux/systemd
  utilities; package inventory/removal uses Debian dpkg with separate authorization.
- Diagnostics use power_supply, RTC, thermal/hwmon, procfs, statvfs and systemd.
  The SoC temperature sensor is selected by exported type/name.
- The ELAN touch_enabled attribute controls regulator, IRQ and input state while
  retaining the evdev node through sleep. **Note:** runtime PM auto/on governs
  automatic PM only.
- Battery thresholds and E Ink waveform/mixed rendering are board-specific policies.

Use the validated controller for privileged writes, persistence, rollback,
service coordination and safety checks.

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

Example provider: [examples/panel-widget.py](../../examples/panel-widget.py) (optional Python GI development dependency).

## Desktop resource policy

The disposable icon helper resolves tags and desktop entries through the theme
inheritance chain. Its optional `$XDG_CACHE_HOME/kaarne/raster-v1` cache (default
`~/.cache/kaarne/raster-v1`) has 128 slots (304 KiB of 48×48 gray/alpha data).
Source, representation and decoder/package changes invalidate entries; corruption
is a cache miss. Unsupported inputs, files >256 KiB and SVGs with potential external
references bypass the cache.
Delete the cache or set `KAARNE_DISABLE_RASTER_CACHE=1` to compare fresh decoding.

The shell has a bounded RAM icon cache and retains up to two inactive Xft font
scales, released on preference changes or canvas close. Resource widgets and USB
status refresh only when visible; battery safety runs independently.
Tab title/icon changes repaint the visible tab if its extent is unchanged; extent changes rebuild the layout.

HID integrates GLib readiness with X11 and USB/focus/exit deadlines. Kaarne uses
one session bus event loop for SNI; XEmbed clients keep their windows, SNI pixmaps
render as 32px grayscale/alpha. SNI forwards Activate, SecondaryActivate and ContextMenu.
DBusMenu uses asynchronous AboutToShow/GetLayout and Event, one level per request.
Panel previews share the live slot allocator; menus use stable protocol item IDs.

KOReader `+pb6263` sets `SDL_APP_ID=KOReader`, preserves XI2 and uses finite waits.
The ARM X11 regression checks WM_CLASS and pointer contact/release. The HID UI
uses native radio controls, conditional device lists and pagination in short work
areas; X11 tests check geometry, disjoint targets and exit capture. Widget data
supports fixed native fields and allowlisted actions; no executable commands.
Measure PSS, CPU wakeups, raster latency, E Ink cadence and HID behavior on the reader.

## Native system layout

Debian 13 trixie armhf minbase, systemd 257/udev/D-Bus, cgroup v2.
APT/dpkg own packages; pb626-runtime owns board helpers and renderer.
The native image installs Kaarne, pb626-settings and pb626-x11-clients.
Native USB ACM requires login.
The graphical session runs as unprivileged reader; narrow doas helper
controls board state. No stock firmware binaries are distributed.

## Desktop display configuration

Default visual is RGB565 depth 16; set PB626_XORG_DEPTH=24 in a systemd service
drop-in if needed. GTK/X11 high contrast is advisory; keep all 16 physical gray
levels. Kaarne supplies the on-screen keyboard; Matchbox is the window manager. See [renderer](EINK.md)
and [reliability](RELIABILITY.md).

## Desktop integration sources

One native desktop for Xorg/Matchbox. The [pinned upstream revision](../../scripts/build/kaarne-revision),
[downstream patch](../../patches/kaarne-pb626.patch) and [device sources](../../display/kaarne)
are assembled by [prepare-kaarne.sh](../../scripts/build/prepare-kaarne.sh).

## On-screen keyboard

Native fields signal ownership; other text-entry widgets use AT-SPI focus/caret events and an explicit click recovery probe. Manual toggle is independent. Mousepad and LXTerminal are the default accessible editor and terminal; the latter runs mc, htop and ncdu with monochrome TERM. KOReader has its own keyboard. Other applications need accessible text widgets for automatic show.

## Desktop validation and design

See [hardware acceptance](QUALIFICATION.md) and the upstream [design system](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/design-system.md) and [Penpot baseline](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/kaarne.penpot).

### KOReader X11 touch routing

KOReader handles its own touch input; core-pointer fallback is excluded. Physical taps, swipes and menu activation
worked with test copy `9791a97ad6dc7b034cff1d1e3bf86d660332fad4`; simultaneous
touches await testing. [Firmware run 48509818659](https://github.com/BlackF1re/pb626-linux/actions/runs/48509818659).

## Panel and shutter implementation

Native lists use inset one-pixel separators and usually 64px touch targets.
Pages adapt to portrait/landscape and available work area. Shutter tiles redraw
on state or geometry changes; layout, exposure and theme changes trigger full redraw.

Panel reservations preserve at least 240 pixels of desktop space per axis;
excess reservations are hidden. The status bar is forced visible without a
complete navigation cluster. Malformed records fall back to the old layout.

The first explicit panel save migrates navigation and tabs to the universal renderer.
Navigation and tab configuration is imported as two draft panels.

XEmbed and StatusNotifier entries share a catalog with persistent identities.
Unassigned entries appear in the status tray; explicit pins take precedence.

External XEmbed windows retain their parent windows during panel preview.

Legacy global widget positions are inherited until edited. Selected icon packs
resolve semantic UI tags and app icons with KaarneUI symbolic assets as fallback.

## Battery fuel gauge

The portable `display/kaarne/pb626-fuel-gauge.h` defines counter wrap,
exact charge integration (1/45 uAh), bounded rested-reference correction,
cross-boot plausibility and health observation arithmetic. The sample format
accepts legacy ten-field checkpoints and publishes two additional fields
for exact charge and quiet-observation duration.

`pb626-power-policy` owns the normal-boot sample and persistent checkpoint;
the desktop and charger target consume the rounded estimate. The isolated
RAM charger uses the same arithmetic with a volatile anchor and DT capacity;
it does not enable eMMC, modify BT0 or allocate PMIC scratch registers.
The independent raw-gauge shutdown guard and hardware protection are preserved.

Health observations use qualified full-to-low intervals or non-overlapping
partial windows between settled PMIC reference readings. Partial windows
checkpoint with SOC on orderly shutdown; the saved pair is consumed once
and rejected on discontinuity, invalid clock or mismatched counter/rate.

Two consistent direct observations or three partial observations establish
automatic capacity. Partial estimates are conservative and not a calibrated
cell OCV curve. Confirmed usable capacity only decreases after a new consistent
series; provisional estimates may change either way. An explicit, confirmed
settings action resets learned state after battery replacement.
See [power and telemetry implementation](POWER.md#charging-and-telemetry).
