# Desktop and controls

[Navigation](#navigation-and-design) · [Keyboard](#automatic-on-screen-keyboard) · [Settings](#settings-and-shutter) · [Keys](#physical-keys) · [Panels and widgets](#panels-and-widgets)

One native desktop for Xorg/Matchbox. The [pinned upstream revision](../../scripts/build/kaarne-revision),
[downstream patch](../../patches/kaarne-pb626.patch) and [device sources](../../display/kaarne)
are assembled by [prepare-kaarne.sh](../../scripts/build/prepare-kaarne.sh).

## Navigation and design

- Home: app/folder grid, named pages, shortcuts and optional widgets (two horizontal cells). The enabled widget set is shared, but positions are page-specific; legacy global positions are inherited until edited. Edit cancel restores the grid and a failed save leaves the editor open.
- Shutter: tap the status bar; long press opens Settings. Configure visible controls and their order in Personalization.
- Navigation, status and application-tab panels: configure size, edge and visibility independently. The navigation bar uses equal touch targets and a content-edge active marker.
- Appearance: light/dark/monochrome, font, icon theme and text scale. Explicitly selected icon packs supply semantic UI tags as well as app icons; the standard KaarneUI symbolic assets remain the default and fallback.
- Input: configurable physical keys, touch gestures, keyboard layout and HID peripherals.

[Settings and shutter behavior](#settings-and-shutter) · [Backend ownership](../developer/ARCHITECTURE.md#settings-ownership-and-linux-interfaces) · [USB HID](CONNECTIVITY.md#usb-input-peripherals).

## Resource policy

The disposable desktop helper resolves each tag or desktop entry against the
current icon pack and inheritance chain. Theme indices are shared within a
helper batch. The optional user cache at `$XDG_CACHE_HOME/kaarne/raster-v1`
(default `~/.cache/kaarne/raster-v1`) stores the same existing 48×48 packed
gray/alpha bytes, not a lower-quality image. It has 128 slots (304 KiB of
record data, excluding filesystem overhead).

Source-content, representation and decoder/package version changes invalidate
records; corruption is a miss. Files larger than 256 KiB, unsupported types and
SVG with potential external references bypass this cache. No icon assets are
embedded in the shell, no resident image-codec process is added. Delete the
derived cache or set `KAARNE_DISABLE_RASTER_CACHE=1` to compare fresh decoding.
The shell's existing bounded RAM icon cache remains in use.

The Xft canvas keeps up to two inactive font scales, released when changing
font preferences or closing the canvas. This trades bounded additional font
resources for fewer reopen operations. Resource widgets and USB-status
refreshes are scheduled only when their view is visible; the independent
battery safety policy is unchanged.

Title/icon property notifications repaint one visible application tab when its
extent is unchanged, otherwise the existing full layout rebuild is used. HID
keyboard integrates GLib readiness with the X11 wait while keeping USB/focus
and exit deadlines.

These are source-level optimizations. Compare PSS, CPU wakeups, raster
cache hit/miss latency, physical E Ink update cadence and HID behavior on the
reader; no device-level savings are claimed until measured.

## Automatic on-screen keyboard

Native fields signal ownership; other text-entry widgets use AT-SPI focus/caret events and an explicit click recovery probe. Manual toggle is independent. Mousepad and LXTerminal are the default accessible editor and terminal; the latter runs mc, htop and ncdu with monochrome TERM. KOReader has its own keyboard. Other applications need accessible text widgets for automatic show.

## Validation

Host and installed ARM tests cover settings geometry, both orientations, constrained work areas, dock/overlay interactions, keyboard focus and gestures. See [hardware acceptance](../developer/QUALIFICATION.md) for physical E Ink and touch.

The upstream [design system](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/design-system.md) and [Penpot baseline](https://github.com/BlackF1re/kaarne/blob/9fc9b8c207d4aecb089ac6aa50c19d210e7d76cb/docs/kaarne.penpot) describe the earlier generic design; compiled code is authoritative.

[Panels, widgets and shutter layouts](#panels-and-widgets).

## KOReader X11 touch routing

The pinned ARM package `+pb6263` sets `SDL_APP_ID` to `KOReader`, allowing
Kaarne to recognize its X11 window class and leave application touch handling
intact. The finite-wait patch is retained; XInput2 is not disabled. The owner
reports successful physical page taps, swipes and menu activation with the
temporary test copy corresponding to commit
`9791a97ad6dc7b034cff1d1e3bf86d660332fad4`. Simultaneous physical touches were
not tested.

The original firmware and installer qualification passed in [run
48509818659](https://github.com/BlackF1re/pb626-linux/actions/runs/48509818659).
The ARM X11 regression checks WM_CLASS and pointer contact/release; it does not
simulate physical ELAN multitouch. The separate core-pointer fallback is not
included in this firmware.

## Settings and shutter

| Section | Contents |
| --- | --- |
| Network | Wi-Fi, saved networks, MAC, adapter, SSH |
| Power & Battery | Sleep, charging, battery protection, USB wake, shutdown schedule, LED, CPU |
| Display | Frontlight, E Ink profiles, refresh, DPI |
| USB | Charge, ACM, MTP, tether, HID |
| Interface | Theme, font, home, widgets, panels, lock |
| Input | Language, keyboard, gestures, physical keys |
| System | Apps, storage, clock, identity, diagnostics, about, actions |

### Shutter

Tap controls to toggle or open their destination. Hold Wi-Fi/Network for network settings, frontlight/refresh for Display, Power/Bypass/Caffeine for power settings, Home for desktop settings, Applications for catalog settings, Windows for tabs, Keyboard for keyboard settings.
Brightness remains on the shutter when space permits. Outside taps close it without reaching the underlying application.

### Interaction and rendering

- Native lists use inset one-pixel separators and usually 64px touch targets. Pages adapt to portrait/landscape and available work area.
- Navigation uses equal touch targets, centered symbols and a high-contrast active marker.
- Shutter tiles redraw on changed state or geometry; full redraw is reserved for new layout, exposure or theme.
- Immediate preferences save on change; transactional forms use Apply. Destructive actions retain confirmation.
- E Ink: DU targets black/white; A2 is fast binary-to-binary; DU4 targets four gray levels. CIE L* is perceptual lightness. See [waveform limits](../developer/EINK.md#factory-waveform-14-temperatures--6-modes).

### Wi-Fi

Networks are sorted by measured RSSI; the active network remains visible. Open/PSK networks are supported directly, enterprise networks need an iwd profile. IP, MAC and SSH policy are per network; a separate global SSH switch and short fail-closed firewall lease control access.

See [hardware acceptance](../developer/QUALIFICATION.md) for physical checks.

## Physical keys

| Key | Tap | Hold | Double tap |
| --- | --- | --- | --- |
| Left/right | Left/right | — | — |
| Home | Home | Recent apps | — |
| Menu | Applications | Full refresh | Frontlight toggle |
| Power | Sleep action | — | Power off |

Defaults: 500 ms hold, 350 ms double tap. Change them in Input → Physical keys.
Source: [reader button bindings](../../display/reader-buttons.conf). The long PMIC
emergency hold is independent of these settings.

## Panels and widgets

Status remains a dedicated full-edge dock. Other panels share an ordered native
model: up to six instances, each with a name, edge, thickness, visibility, tap
action, close-on-hold time and up to 24 distinct items. Existing navigation and
tab configuration is imported as two draft panels.

Until the first explicit save the previous rendering and configuration remain
active; after save all non-status panels use the universal renderer. Old fields
remain in the file for compatibility, not as a second live layout.

Settings → Panels: separate Status bar entry, vector plus, list of panels; open
an instance to edit its properties and its contents. The constructor is a
one-dimensional sequence (vertical or horizontal) with catalog,
select-and-insert, remove and Back to the draft. Save writes the model
atomically. The original navigation/tab render paths remain only for unmigrated
configurations.

At least 240 pixels of desktop space in each axis are preserved by hiding
excess reservations; the status bar is forced visible when there is no complete
navigation cluster. Configuration is bounded and malformed records fall back to
the old layout.

The model includes navigation, keyboard, tab groups, settings, shutter, power, full refresh, spacer, and native widgets. Tray groups and individually registered external items use the compatibility layer below. Native tab groups use per-panel overflow and hold-to-close. General panels use a local cell cache and existing widget data sources. No extra resident process. Physical rotation and resource use remain acceptance checks.

### Compatibility layer

XEmbed and StatusNotifier registrations share a bounded registry, persistent
provider identities and a dynamic catalog. The status bar is the automatic home
for unassigned entries; explicit panel placements win. XEmbed clients keep
their own windows, while SNI pixmaps are converted to 32px grayscale/alpha and
rendered natively. The SNI watcher uses the session bus and the existing event
loop, without a resident helper.

Activate, SecondaryActivate and ContextMenu are forwarded. Native DBusMenu uses
asynchronous AboutToShow/GetLayout and Event, one level per request, rendered
by Kaarne with disabled items, separators, toggles and submenu navigation.
Foreign desktop panel plugin ABIs and individual ordering inside the automatic
tray group are not implemented. Individual entries can instead be pinned
anywhere in the dedicated status order, independently of the automatic group.

Panel element weights 1–4 or automatic determine relative length. Explicit
status pins take precedence over automatic and universal placement. The
separate status bar now has its own order editor for native indicators, the
tray group and a flexible spacer. Legacy placement is retained until the first
reorder; the reset button restores it.

Limits: 24 live tray entries, 8 saved external identities per panel, 6 panels,
24 items per panel. Hardware and CI validation are required before release.

Configuration tests cover native/external entries, status ordering, duplicate records and reset.

On touchscreens, holding a native SNI indicator for 750 ms and releasing opens its context menu. In the tray browser, tapping the label of an SNI item with an exported menu opens the menu; the icon retains the ordinary action. Menu targets use stable protocol item IDs, not positions.

### Editable slot preview

The panel contents editor now renders a continuous panel preview with the real
tagged icons and widgets. Slot widths share the same allocation function as
live universal panels (fixed/flexible/weighted slots). Drag from one slot to
another to reorder the draft; taps still select a slot for size or removal.

The preview uses the available editor span rather than extending outside it;
external XEmbed windows are represented by a neutral symbol and are never
reparented into the editor. The status order editor also accepts slot drag.
Saved panel geometry and the desktop escape path remain bounded by the original
model.

### Native widgets and shutter layouts

The top/bottom and left/right shutter profiles independently store enabled
items, order, columns and rows. The editor shows enabled tiles (frontlight is a
fixed row). Open Catalog to select and show/hide any item, including widgets
and the frontlight row. In Layout mode select an enabled tile and tap another
to exchange positions. Custom widgets have data previews. Save applies both
profiles. Back cancels.

Older configuration is inherited by both profiles, with their own default grid
geometry. Actual dimensions clamp to the usable screen; excess items paginate.

Frontlight is one shared row: an 80 px power control and slider. Auto-hide after accepted switches defaults off; the slider and page navigation do not auto-hide. A separate frontlight tile is not drawn.

The shared widget catalog has ten built-in sources: RAM, storage, battery,
clock, brightness, windows, date, uptime, load average and Wi-Fi signal. Home
tiles occupy 2×1 cells; shutter widgets are compact one-cell cards. The same
four configurable instances are available on both surfaces, with independent
placement/visibility.

On the home Widgets page use the settings icon next to a custom widget: choose
a primary source, optional secondary source, gauge preference and an
allowlisted navigation destination or no action. Then enable it in the home
widget list and/or the shutter editor. Definitions are shared across surfaces
and persisted in desktop.conf.

A load value is the one-minute load average, not CPU percentage; unavailable
readings show a dash. No scripts, expressions or arbitrary commands execute
from widget data. No widget-specific process is launched. Resource sampling
runs only while a relevant surface is visible; changed shutter widget values
invalidate only their own cells.

Limits: four reusable custom instances, two data fields each, one fixed native renderer and one navigation action. Arbitrary instance counts, custom names, multiple span sizes, user-provided data providers, and free-form nested layouts are not implemented. Home still uses the shared enabled widget set and independent page anchors. Hardware UX and resource costs remain to be measured.
