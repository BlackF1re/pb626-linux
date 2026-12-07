# Kaarne on PocketBook 626 Plus

This repository is authoritative for the reader's specialized desktop.
It is built from the revision stored in
[scripts/kaarne-revision](../scripts/kaarne-revision), with the PB626
final downstream patch applied by the shared preparation script.
The reader-specific fixed pages and worker are maintained under
[display/kaarne](../display/kaarne), with the [consolidated downstream patch](../patches/kaarne-pb626.patch)
and direct device-source overlays applied by [prepare-kaarne.sh](../scripts/prepare-kaarne.sh).
There is one compiled desktop, not a second shell, external UI module
or resident customization service.

## Navigation and design

The reader's canonical menu and all hardware settings are documented in
[interface review](interface-review.md) and [settings ownership](settings-ownership.md).
The historical generic [design system](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/design-system.md)
remains upstream. Its [Penpot baseline](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/kaarne.penpot)
is an earlier editable design, not a synchronized drawing of all PB626
settings. The reader's compiled source and real layout checks take
precedence. Do not duplicate the 48 MB baseline as if it were an updated
reader design.

- The desktop has one application/folder grid; no editing or settings
  buttons below it. Open the shutter or Menu for settings, and Home screen
  / Edit layout to rearrange icons.
- Widgets are off by default. Each occupies two adjacent horizontal cells
  of the selected grid, with no fixed sidebar or separate widget strip.
  Disable all widgets returns every reserved cell to icons. Reduced work
  areas can fit fewer widgets; the widget settings page reports this and
  preserves the chosen mask. At least one icon cell remains available.
- The shutter contains Wi-Fi, frontlight, refresh, rotation, lock, power,
  Settings and brightness as available; long presses retain their
  canonical settings shortcuts.
- The built-in Tabler symbolic pack supplies semantic shell icons; no old
  vector fallback flashes while they load. App icons retain their theme
  selection. Native navigation arrows, focus indicators, and live
  battery/Wi-Fi graphics remain appropriate structural primitives.
- The frontlight uses the original Tabler bulb and bulb-off outlines
  (same pinned source as the icon pack). Both are in the built-in pack;
  the status bar shows the lit bulb only, with no empty slot when off.
- About starts with the actual installed upstream GitHub banner, converted
  by the existing on-demand desktop worker to bounded 4-bit grayscale.
  The following rows report Kaarne, OS, kernel and session. The banner
  buffer is released outside the About screen.

## Validation

The Kaarne layout fixture checks normal and conservatively reduced
work areas, both display orientations, 100/120% text scale, every grid
and widget mask, and compiled settings forms with synthetic field values.
The firmware also builds and installs the actual ARM package, checks
the shipped banner and pack, and runs the compiled-form audit and real
Matchbox dock/keyboard tests in an isolated Xvfb environment.
Hardware-specific action safety is independently tested by the board
controller. These checks do not certify visual quality, touch behavior,
or power behavior on the physical e-paper panel.

The [USB HID peripherals](USB-HID.md) mode uses the same UI controls and keyboard layout, with individual reader-specific settings.

Wi-Fi page discovery/reads and active scans have separate deadlines. The open page retries discovery even if the first read fails or periodic scans are disabled. Full refresh uses the existing E Ink X11 protocol when its bridge owns the selection. Status indicators pack visible content, retaining the separate input-power bolt, bypass fill and local E Ink gauge cleanup.

## Automatic on-screen keyboard

Automatic show uses accessibility focus/caret notifications, coalesced
with explicit pointer releases and checked against the current X11 focus.
Manual toggle and native Kaarne owner/preview messages remain independent.
No additional keyboard daemon or polling service is required.

The host X11 fixtures verify GTK fields, keyboard-only focus changes,
explicit dismissal, restart recovery and the terminal fallback. A separate
real-application probe (CI 47892263166) found neither the tested NEdit
(Motif) nor Dillo (FLTK 1.3) registered an AT-SPI application; automatic
show was unavailable, while manual toggle worked in both. Dillo is not in
the default package set. X11 top-level focus alone cannot identify an
editable widget in these toolkits; a reliable solution needs a toolkit or
application signal (or a separately verified, narrowly scoped fallback).
Do not show the keyboard for every click on a matching window class.
