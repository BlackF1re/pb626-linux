# Desktop and controls

[Navigation](#navigation-and-design) · [Keyboard](#automatic-on-screen-keyboard) · [Settings](#settings-and-shutter) · [Keys](#physical-keys) · [Panels and widgets](#panels-and-widgets)

Kaarne provides the desktop, settings and on-screen keyboard.

## Navigation and design

- Home: app/folder grid, named pages, shortcuts and optional widgets (two horizontal cells). The enabled widget set is shared; positions are page-specific. Edit cancel restores the grid and a failed save leaves the editor open.
- Shutter: tap the status bar; long press opens Settings. Configure visible controls and their order in Personalization.
- Navigation, status and application-tab panels: configure size, edge and visibility independently. The navigation bar uses equal touch targets and a content-edge active marker.
- Appearance: light/dark/monochrome, font, icon theme and text scale. Selected icon packs supply interface and application icons.
- Input: configurable physical keys, touch gestures, keyboard layout and HID peripherals.

[Settings and shutter behavior](#settings-and-shutter) · [USB HID](CONNECTIVITY.md#usb-input-peripherals).

## Automatic on-screen keyboard

The keyboard opens automatically in native fields and accessible text widgets.
Use the manual keyboard toggle in other applications. KOReader has its own keyboard.
Mousepad and LXTerminal are the default editor and terminal.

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

- Immediate preferences save on change; transactional forms use Apply. Destructive actions retain confirmation.
- E Ink: DU targets black/white; A2 is fast binary-to-binary; DU4 targets four gray levels. CIE L* is perceptual lightness. See [waveform limits](../developer/EINK.md#factory-waveform-14-temperatures--6-modes).

### Wi-Fi

Networks are sorted by measured RSSI; the active network remains visible. Open/PSK networks are supported directly, enterprise networks need an iwd profile. IP, MAC and SSH policy are per network; a separate global SSH switch and short fail-closed firewall lease control access.

## Physical keys

| Key | Tap | Hold | Double tap |
| --- | --- | --- | --- |
| Left/right | Left/right | — | — |
| Home | Home | Recent apps | — |
| Menu | Applications | Full refresh | Frontlight toggle |
| Power | Sleep action | — | Power off |

Defaults: 500 ms hold, 350 ms double tap. Change them in Input → Physical keys.
The long PMIC emergency hold is independent of these settings.

## Panels and widgets

Status uses a dedicated full-edge dock. Other panels share an ordered native
model: up to six instances, each with a name, edge, thickness, visibility, tap
action, close-on-hold time and up to 24 distinct items.

Settings → Panels contains a Status bar entry and the panel list. Add or open a
panel to edit properties and contents. Insert, remove and reorder items in the
linear sequence, then save the draft atomically.

Available items: navigation, keyboard, tab groups, settings, shutter, power,
full refresh, spacers, native widgets and tray entries. Tab groups provide
per-panel overflow and hold-to-close.

### Compatibility layer

Unassigned tray entries appear in the status tray; pin them to a panel to choose their location.
Pin entries individually to configure their order. Foreign panel plugins are unsupported.
SNI menus support disabled items, separators, toggles and submenu navigation.

Panel weights 1–4 or automatic determine relative length. Status pins take
precedence. The status bar editor orders indicators, tray group and spacer;
Reset restores the original placement.
Limits: 24 live tray entries, 8 saved external identities per panel, 6 panels,
24 items per panel. Hold an SNI indicator for 750 ms and release for its context
menu. In the tray browser the label opens the menu; the icon activates the item.

### Editable slot preview

The editor previews the panel using its icons, widgets and slot weights.
Drag slots to reorder; tap to select for resizing or removal. External tray
windows appear as neutral icons in the preview. The status order editor also supports dragging.

### Native widgets and shutter layouts

The top/bottom and left/right shutter profiles independently store enabled
items, order, columns and rows. The editor shows enabled tiles (frontlight is a
fixed row). Open Catalog to select and show/hide any item, including widgets
and the frontlight row. In Layout mode select an enabled tile and tap another
to exchange positions. Custom widgets have data previews. Save applies both
profiles. Back cancels.

Older configuration is inherited with separate default grid geometry for each
profile. Excess items paginate. Frontlight is a shared row with an 80 px power
control and slider. Auto-hide after switches defaults off; slider and page
navigation keep the shutter open.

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

Load displays the one-minute load average; unavailable readings show a dash.
Each of four custom instances supports two data fields, a native renderer and
one navigation action.
