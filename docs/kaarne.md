# Kaarne on PocketBook 626 Plus

One native desktop for Xorg/Matchbox. The [pinned upstream revision](../scripts/kaarne-revision),
[downstream patch](../patches/kaarne-pb626.patch) and [device sources](../display/kaarne)
are assembled by [prepare-kaarne.sh](../scripts/prepare-kaarne.sh).

## Navigation and design

- Home: app/folder grid, named pages, shortcuts and optional widgets (two horizontal cells). The enabled widget set is shared, but positions are page-specific; legacy global positions are inherited until edited. Edit cancel restores the grid and a failed save leaves the editor open.
- Shutter: tap the status bar; long press opens Settings. Configure visible controls and their order in Personalization.
- Navigation, status and application-tab panels: configure size, edge and visibility independently. The navigation bar uses equal touch targets and a content-edge active marker.
- Appearance: light/dark/monochrome, font, icon theme and text scale. Explicitly selected icon packs supply semantic UI tags as well as app icons; the standard KaarneUI symbolic assets remain the default and fallback.
- Input: configurable physical keys, touch gestures, keyboard layout and HID peripherals.

[Settings and shutter behavior](interface-review.md) · [Backend ownership](settings-ownership.md) · [USB HID](USB-HID.md).

## Resource policy

The disposable desktop helper resolves each tag or desktop entry against the
current icon pack and inheritance chain. Theme indices are shared within a
helper batch. The optional user cache at `$XDG_CACHE_HOME/kaarne/raster-v1`
(default `~/.cache/kaarne/raster-v1`) stores the same existing 48×48
packed gray/alpha bytes, not a lower-quality image. It has 128 slots
(304 KiB of record data, excluding filesystem overhead). Source-content,
representation and decoder/package version changes invalidate records;
corruption is a miss. Files larger than 256 KiB, unsupported types and SVG
with potential external references bypass this cache. No icon assets are
embedded in the shell, no resident image-codec process is added. Delete the
derived cache or set `KAARNE_DISABLE_RASTER_CACHE=1` to compare fresh decoding.
The shell's existing bounded RAM icon cache remains in use.

The Xft canvas keeps up to two inactive font scales, released when changing
font preferences or closing the canvas. This trades bounded additional font
resources for fewer reopen operations. Resource widgets and USB-status
refreshes are scheduled only when their view is visible; the independent
battery safety policy is unchanged. Title/icon property notifications repaint
one visible application tab when its extent is unchanged, otherwise the
existing full layout rebuild is used. HID keyboard integrates GLib readiness
with the X11 wait while keeping USB/focus and exit deadlines.

These are source-level optimizations. Compare PSS, CPU wakeups, raster
cache hit/miss latency, physical E Ink update cadence and HID behavior on the
reader; no device-level savings are claimed until measured.

## Automatic on-screen keyboard

Native fields signal ownership; other text-entry widgets use AT-SPI focus/caret events and an explicit click recovery probe. Manual toggle is independent. Mousepad and LXTerminal are the default accessible editor and terminal; the latter runs mc, htop and ncdu with monochrome TERM. KOReader has its own keyboard. Other applications need accessible text widgets for automatic show.

## Validation

Host and installed ARM tests cover settings geometry, both orientations, constrained work areas, dock/overlay interactions, keyboard focus and gestures. See [hardware acceptance](HARDWARE-QUALIFICATION.md) for physical E Ink and touch.

The upstream [design system](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/design-system.md) and [Penpot baseline](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/kaarne.penpot) describe the earlier generic design; compiled code is authoritative.

[Native widgets and independent shutter layouts](kaarne-widgets.md).
