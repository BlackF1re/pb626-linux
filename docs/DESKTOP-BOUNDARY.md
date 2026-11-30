# Desktop and device responsibility

The distribution supplies standard Linux interfaces and authorization,
board-specific hardware adaptation, safety guards, and physical scanout.
The active DE owns all user-session inactivity policy, sleep and lock
appearance, and shutdown image selection. The renderer has no user
inactivity scheduler, no visual sleep filter and no input grabs for lock.
It captures the session frame, acknowledges physical scanout and handles
the hardware sleep barrier. Without a session provider the current frame
is retained; no board-generated substitute image is selected.

The independent pb626-display-settings application configures only E Ink
profiles, waveforms, depth, tone and gamma. pb626-device-settings retains
physical button configuration, board maintenance and battery safety settings. The legacy control centre no longer offers
inactivity or power-off appearance, even for Matchbox. Old preference
files are preserved but are no longer used by the renderer.

Kaarne uses standard sysfs, Linux tools and opt-in generic adapters for
authorized actions (sleep mode, USB sharing, transient frontlight,
automatic shutdown). No new resident daemon is required. The existing
system-level battery safeguard and suspend inhibitors stay in the OS.
RTC alarm wake is not supported; awake-time idle stages cannot replace
RTC-dependent escalation. The new session lock and suspend path still
requires physical testing. Kaarne owns network selection through its on-demand iwd client.

CPU governor, hostname, clock/NTP/timezone and removable storage now belong to the Kaarne on-demand settings application. The PB626 UI no longer offers those settings or Wi-Fi selection; the system adapter authorizes only the requested existing administrative operations. Storage uses a JSON list of the board's validated removable card and narrowly scoped mount/unmount operations. The board never accepts a generic arbitrary mount request. Other desktops may use standard Linux tools or implement these adapters. Kaarne's iwd chooser owns scan/connect/disconnect and credentials. Hidden/enterprise provisioning remains outside the current UI.

The obsolete desktop-idle and idle-policy writer/reader commands were removed, as was the renderer's idle-light alias. Stored legacy files are preserved for manual migration. The OS-side idle-network safeguard is a separate authorization constraint, not a scheduler. The combined legacy desktop-settings command accepts only a zero placeholder for its old idle argument; it does not overwrite saved old idle values. Unmount verifies the selected removable device under the same privileged state lock.

The legacy control-centre executable and launcher are removed. Only the E Ink and board settings entry points invoke a private shared Tcl implementation. Application DPI is owned by Kaarne, while battery threshold editing is exposed through the optional DE provider; battery warning and critical shutdown enforcement remain in the OS. Matchbox-specific legacy resource settings are not applied to Kaarne. Obsolete iwgtk and xidle are no longer required by the build.

Kaarne's own session starts and supervises its shell, WM and keyboard. The board session supplies an optional WM executable adapter and hardware capability environment, then launches kaarne-session. Matchbox fallback still uses the existing board session's Matchbox launcher; it is a separate alternative session, not a second running DE. Full packaging separation of the alternative session and input policy migration remain open.

The power button's action and double-tap interval now belong to the active DE. The bridge only validates completed physical taps and forwards a bounded power-tap event through the existing session hook. Kaarne supplies its own settings and uses the selected sleep mode. Legacy power-key files remain untouched and obsolete writer commands are rejected. An alternative DE must supply its own session-event handler for power taps; no board-side action fallback remains. Navigation button gestures and keyboard focus policy still need migration.

The builder now emits pb626-runtime (hardware and X11 integration), pb626-settings (optional Tcl/Tk board GUI), and pb626-matchbox (optional patched WM, keyboard and legacy panel). Runtime no longer depends on a specific DE or Tk. The standard reader image still installs both add-ons explicitly for compatibility; a slimmer image profile remains to be implemented. The X11/hardware package is not yet split further. The old keyboard diversion is removed on upgrade, and the optional patched clients are selected through the private PATH only. The obsolete iwgtk launcher is removed. For an alternate desktop install a compatible session and select it explicitly before removing Matchbox.

Navigation input is transported as normalized raw key edges via the generic X11 _LINUX_DESKTOP_BUTTON contract. Gesture mapping, keyboard focus and pointer fallback belong to the active DE. The renderer only honors explicit physical refresh and cursor overlay requests. It does not inject keys or read user action bindings. The existing power tap path is separate; both paths still require reader qualification.
