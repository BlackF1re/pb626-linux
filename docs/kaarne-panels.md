# Universal panels (staged migration)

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

The first model includes navigation, keyboard, tab groups, settings, shutter, power, full refresh, spacer, and native widgets. Tray groups and individually registered external items use the compatibility layer below. Native tab groups use per-panel overflow and hold-to-close. General panels use a local cell cache and existing widget data sources. No extra resident process. This stage is not a claim of hardware compatibility or measured resource use. R18 rotation is still open.

## Compatibility layer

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

Configuration tests exercise native and external entries, separate status ordering, duplicate external records and visual reset. Dependency installation first uses the runner's existing indexes and falls back to bounded mirror attempts.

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

Example provider: `examples/panel-widget.py` (Python GI, optional on development systems; no new Python dependency in Kaarne).

On touchscreens, holding a native SNI indicator for 750 ms and releasing opens its context menu. In the tray browser, tapping the label of an SNI item with an exported menu opens the menu; the icon retains the ordinary action. Menu targets use stable protocol item IDs, not positions.

## Qualification candidate

CI #990 and Recovery #454 passed on `de04dfe`. Host tests included real independent session-bus connections: owner authentication, publish/update/duplicate suppression, unicast activation, automatic cleanup, and asynchronous DBusMenu submenu/leaf calls. Final touch-menu change `44052dc` requires fresh CI. Full production candidate includes universal X11 layout tests in portrait and landscape; actual PocketBook tests and memory measurements remain outstanding.

## Editable slot preview

The panel contents editor now renders a continuous panel preview with the real
tagged icons and widgets. Slot widths share the same allocation function as
live universal panels (fixed/flexible/weighted slots). Drag from one slot to
another to reorder the draft; taps still select a slot for size or removal.

The preview uses the available editor span rather than extending outside it;
external XEmbed windows are represented by a neutral symbol and are never
reparented into the editor. The status order editor also accepts slot drag.
Saved panel geometry and the desktop escape path remain bounded by the original
model.

## Native widgets and shutter layouts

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

This is a bounded first implementation: four reusable custom instances, two data fields each, one fixed native renderer and one navigation action. Arbitrary instance counts, custom names, multiple span sizes, user-provided data providers, and free-form nested layouts are not implemented. Home still uses the shared enabled widget set and independent page anchors. Hardware UX and resource costs remain to be measured.
