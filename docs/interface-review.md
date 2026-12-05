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

## Wi-Fi redesign work in progress

The Wi-Fi heading provides the common settings gear and explicit scan action.
The MAC address book is under Wi-Fi settings, not system settings. Saved
profiles copy the selected literal MAC. The searchable native dropdown
matches the address and the optional name; an absent book entry never
changes an existing profile. The existing iwd default remains a stable
per-network address under the shipped network randomization policy.
The address book is unprivileged, with validation and atomic persistence.
The new-connection transaction, per-network SSH policy, modal dialogs,
adapter scan/filter preferences and complete list separators still need
implementation and qualification before this redesign is merged.
