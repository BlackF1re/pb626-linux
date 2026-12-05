# Reader interface review

The compiled page catalog is the source of truth. Generic visual and
navigation rules are in [Kaarne's design system](https://github.com/BlackF1re/kaarne/blob/main/docs/design-system.md).
The [editable Penpot document](https://github.com/BlackF1re/kaarne/blob/main/docs/kaarne.penpot)
is kept in the Kaarne repository; it is an earlier design baseline, not a
verified reproduction of the newly compiled reader-specific forms.

## Canonical navigation

- Quick settings: Wi-Fi, frontlight, full refresh, rotate, lock, power and
  Settings. Long press on Wi-Fi opens Wi-Fi settings; on frontlight opens
  Display; on power opens Power & Battery. Brightness remains on the shutter.
- Settings / Connection and device / Network: Wi-Fi, saved networks,
  adapter mode and SSH access. USB has its own entry (connection mode).
- Settings / Connection and device / Power & Battery: power saving,
  charging and battery status, low-battery protection, USB wake, shutdown
  schedule, power indicator and CPU governor.
- Settings / Connection and device / Display: brightness, full refresh,
  automatic frontlight, E Ink rendering and application DPI.
- Interface: personalization, lock, home screen, panels.
- Input: language, keyboard, touchscreen and physical button bindings.
- System: applications, diagnostics, clock, identity, storage, about and
  authorized system actions.

Charging mode uses direct short options where the labels fit. Limit is
shown only in limit mode. Solar coordinates and brightness are shown
only when automatic light is enabled; shutdown time only when scheduled
shutdown is enabled. Hidden values remain in the model and are serialized,
not reset. A combined Apply action and safety confirmation are retained
for transactional changes. Unqualified power-on is explicit, not a fake
switch. User preference edits stay in one native UI.

The density changes preserve 64px touch targets and avoid unnecessary
navigation/refreshes. Device-specific pages and capabilities remain
distribution source, not generic Kaarne plugins. Full physical E Ink,
touch calibration and readability testing are still required.

## Specialized desktop layout and assets

See [the firmware Kaarne guide](kaarne.md) for the installed build, fixed grid,
widget placement, status-bar behavior, icon policy and the exact upstream pin.
The ARM package build audits the actual compiled settings catalog in both
orientations, at normal and reduced work area and 120% text scale. This is a
geometry/interaction qualification, not a physical E Ink visual test.

USB now includes an opt-in HID input mode with conditional device actions and a separate device settings section. See [USB HID](USB-HID.md).

## Native Wi-Fi settings

Measured RSSI is sorted in descending order and filtered at the configured
threshold (the connected network remains visible). The gear opens the adapter
modal with monitoring, frequency, scan interval, threshold, MAC address book,
saved networks and the global SSH service switch. MAC search matches the name
and address. New open and PSK networks are provisioned before association;
known networks retain their credentials and unrelated profile settings.
New enterprise networks require an externally provisioned iwd profile.
Changing mode or saved network IP/MAC/SSH settings may reconnect iwd.

Per-network SSH permission is stored in the root-owned iwd profile. The
global SSH service remains a separate master switch. The dedicated nftables
input table defaults to dropping port 22 on non-loopback interfaces and grants
short (3-second) renewable leases only on an active, permitted Wi-Fi network.
It leaves forwarding and the tether table alone. A missing or forgotten
profile denies access; daemon failure expires the grant. This is an
event-driven/leased firewall, not an atomic SSID match in the kernel.
All changes are downstream in pb626-linux. Physical radio, touch and E Ink
testing is required before release.

## List separators

Native lists and dropdown results share `ku_list_divider`: one physical pixel,
16px inset per side, `KU_LINE` in the active theme (ink only in monochrome
when the line color equals paper). Draw only between adjacent visible
entries on the same page. Preserve hit targets and focus outlines;
standalone fields, buttons and tiles are not framed as lists. The document
picker and lock options use the same primitive. The X11 audit checks exact
pixels in light, dark and monochrome themes.

The reveal/conceal tags use the exact path data from Tabler Icons v3.34.1
`icons/outline/eye.svg` and `eye-off.svg` (MIT), with the symbolic theme stroke.
