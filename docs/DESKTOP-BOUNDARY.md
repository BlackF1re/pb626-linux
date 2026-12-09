# Desktop and hardware boundary

The default reader image installs Kaarne, built from scripts/kaarne-revision.
Matchbox Desktop, Panel and the old PB626 taskbar are not built or installed.
The optional pb626-x11-clients package retains only the patched window manager
and keyboard; these are independent components used by the DE. The board
runtime does not require a particular DE. An administrator may provide
/etc/pb626/session and its paired /etc/pb626/session-event executable.

The active DE owns network selection, session launch and policy, application
DPI, sleep/lock appearance, shutdown artwork, inactivity stages, physical
button mappings, pointer fallback and keyboard focus. Its system-settings
UI requests authorized CPU, storage, clock and battery policy changes.
The OS owns authorization, drivers, critical battery protection, hardware
sleep barriers and physical E Ink scanout. The distribution builds a specialized Kaarne from a pinned revision and
its own fixed C settings source. Package administration is a headless, separately authorized native helper; no distribution-owned settings GUI remains. Raw physical key edges and the generic
display request contract use the existing X connection; no daemon added.

Legacy configuration files are retained for recovery/manual migration, but
are not consulted by the renderer for DE decisions. RTC continuation and
physical reader testing remain unqualified; do not infer wake support from
successful compilation. New image packaging and upgrade must be tested
separately from unit tests.

The validated device-control command is `pb626-device-ctl`. Authorization remains with the narrow doas rule and validated subcommands; it is not a general root shell.

The generic X session dispatcher and board-to-session event dispatcher contain no Kaarne or Matchbox selection. The stock image installs `/etc/pb626/session` and `/etc/pb626/session-event` as local policy, pointing to the independent Kaarne entry points. Replace both for another DE; no Kaarne fallback is imposed on that session. Without an event handler, no session-specific lock/wake artwork or power-key gestures are provided.

Use `scripts/kaarne-revision` to select the newest qualified release commit. The builder verifies its SHA and package identity/architecture, not a hard-coded release filename. This keeps image builds reproducible even as independent Kaarne releases change.

Obsolete Matchbox Desktop/Panel launcher metadata, the PB626 taskbar and its test, the panel patch and combined panel smoke test are removed. Only the window-manager theme and keyboard integration remain active, together with generic application launchers.

The checked-in PB626 window-manager theme is the shipped default. Alternate
decoration sizes and their host-only generator have been retired.

Firmware artifacts record `KAARNE-REVISION`; the SHA256 manifest covers the independent Kaarne package and the revision pin. Runtime package version 0.2 marks the split package layout. The legacy keyboard diversion is removed only if owned by pb626-runtime; its old symlink is removed only if it points to the exact former private executable.

The fresh reader image seeds user-owned Kaarne bindings: left/right keys, home tap/hold = desktop/applications windows, menu tap/hold/double = installed applications/full refresh/light switch, power tap/double = deep sleep/poweroff. Hold is 500 ms, double interval 350 ms; the ordinary Kaarne default remains unchanged. The image merges a 16-point DejaVu Sans Mono xterm resource. The optional connectivity provider uses the Debian HTTP connectivity endpoint on the associated interface, no redirects or credentials; Kaarne checks healthy connections every five minutes, retries failed probes after 5 and 10 seconds, and requires three consecutive failures before reporting limited connectivity. Portal responses are distinct; foreground cancellation is not a failed probe. It is an indication, not proof of Internet reachability. Disable external checks by creating `~/.config/kaarne/disable-connectivity-check` and restarting the session.

Touch power is an optional device capability (`KAARNE_TOUCH_POWER_STATE`, read-only state, and `touch-toggle` platform operation). The ELAN driver releases all contacts, drains IRQ, asserts reset and disables its regulator without removing the input device. Disabling touch is temporary: the driver restores touch on every system resume and fresh probe. Sleep, shutdown and reboot remain available regardless of touch state. Other input devices and physical keys are unaffected. The board helper accepts no arbitrary path or GPIO argument.

The packaged Matchbox adapter honors single-edge `_NET_WM_STRUT_PARTIAL` geometry and avoids its legacy incremental dock resizing for those clients. Kaarne reserves the statusbar's entire edge first, including both corners. Remaining navigation and application-tab docks yield to it, with horizontal reservations preceding vertical ones. Legacy docks without partial struts retain their original policy. The native client build checks actual dock rectangles with the patched WM on Xvfb.

## Touch gesture policy

The normal Kaarne keyboard process (not the HID keyboard) owns an XI2
passive touch grab on the ELAN device's attached master, matching the physical direct-touch source by XI2 Device Node and /dev/input/pb626_touch, not the Xorg identifier. The distributor integrates
fixed C sources after the pinned downstream patch stack. Mouse and physical
keys are not grabbed. Kaarne receives its native events with a timestamped
marker and handles horizontal page swipes using existing PREV/NEXT targets;
sliders, edit fields and non-paginated surfaces retain their behavior. Native
KOReader and secure/unknown controls are passed through. External app drag
scroll is translated to bounded wheel steps, while hold-and-drag is native
text selection for supported AT-SPI text roles and xterm. The popup never
steals focus. Cut requires a fresh verified editable selection; unknown or
password fields never get Cut. Clipboard data is held only after explicit
Copy/Cut, with a bounded UTF-8 selection. Settings > Input and language >
Touch gestures saves user-owned preferences, read at the next contact. The
standalone file picker shares the swipe rules. Exceptions are exact,
case-insensitive comma-separated WM_CLASS values.
No kinetic animation. On-device testing of XI2 ownership, selection,
rotation, lock, wheel behavior and application compatibility remains required.

The optional touch-off status icon follows actual controller state. Status indicators pack the visible glyph and label bounds; the battery bolt only consumes space while visible. Wi-Fi signal refresh is independent of HTTP reachability. The storage page invokes the existing validated mount/unmount provider directly.

The desktop creates one hostname-independent Xauthority record (FamilyWild,
empty address, display :0) with a fresh 128-bit MIT-MAGIC-COOKIE-1 at each
startup. Changing the device hostname does not require restarting the X
session or updating credentials in running clients. Xorg remains local-only
(`-nolisten tcp`); the credential is root-owned and readable only by the
reader group (0640, runtime directory 0750). No access-control bypass is
introduced. The host Xvfb test exercises a stale hostname record with the
same cookie, the valid record, missing/incorrect credentials and renewal.
