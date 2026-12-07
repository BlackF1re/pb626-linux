# Kaarne on PocketBook 626 Plus

One native desktop for Xorg/Matchbox. The [pinned upstream revision](../scripts/kaarne-revision),
[downstream patch](../patches/kaarne-pb626.patch) and [device sources](../display/kaarne)
are assembled by [prepare-kaarne.sh](../scripts/prepare-kaarne.sh).

## Navigation and design

- Home: app/folder grid, named pages, shortcuts and optional widgets (two horizontal cells).
- Shutter: tap the status bar; long press opens Settings. Configure visible controls and their order in Personalization.
- Navigation, status and application-tab panels: configure size, edge and visibility independently. The navigation bar uses equal touch targets and a content-edge active marker.
- Appearance: light/dark/monochrome, font, icon theme and text scale. Native controls use the built-in symbolic icon pack; app icons use their selected theme.
- Input: configurable physical keys, touch gestures, keyboard layout and HID peripherals.

[Settings and shutter behavior](interface-review.md) · [Backend ownership](settings-ownership.md) · [USB HID](USB-HID.md).

## Automatic on-screen keyboard

Native fields signal ownership; other text-entry widgets use AT-SPI focus/caret events and an explicit click recovery probe. Manual toggle is independent. Mousepad and LXTerminal are the default accessible editor and terminal; the latter runs mc, htop and ncdu with monochrome TERM. KOReader has its own keyboard. Other applications need accessible text widgets for automatic show.

## Validation

Host and installed ARM tests cover settings geometry, both orientations, constrained work areas, dock/overlay interactions, keyboard focus and gestures. See [hardware acceptance](HARDWARE-QUALIFICATION.md) for physical E Ink and touch.

The upstream [design system](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/design-system.md) and [Penpot baseline](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/kaarne.penpot) describe the earlier generic design; compiled code is authoritative.
