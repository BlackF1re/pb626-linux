# Settings ownership

The reader image now compiles [a small PB626 C module](../display/pb626-kaarne-platform.c)
into the unprivileged Kaarne shell. Touchscreen power and LED mode use the
existing native controls, direct sysfs/X11 reads, and asynchronous
`doas -n /usr/libexec/pb626/button-actions/control operation ...` calls.
No new privilege, daemon or provider subprocess is needed for these two pages.
The existing provider entries are retained as a fallback for generic Kaarne
builds and until the physical-reader migration is qualified; the compiled
pages replace those entries by ID in the specialized build. Other pages
continue to use the provider below. Do not remove the physical touch-power
binding or the root controller's validation.

Kaarne renders every settings page. This distribution supplies [the manifest](../display/pb626-settings.tsv), installed as /usr/share/pb626/kaarne-settings.tsv, and [the unprivileged provider](../display/pb626-settings-provider), registered by `/usr/share/kaarne/providers.d/pb626.conf`. Only privileged operations go through `/usr/libexec/pb626/desktop-platform`. The protocol and example are documented in [Kaarne's provider guide](https://github.com/BlackF1re/kaarne/blob/main/docs/settings-provider.md).

Edit the TSV to change menus, icons, labels and controls. Add matching read/write/invoke cases to the provider. For a new privileged operation, add an explicit operation to boot/debian/button-actions/catalog.tsv and the validated root controller; never pass arbitrary commands. Package removal is separately authorized by pb626-package-admin, not by the UI. The provider never opens a window.

Build/test scripts may use Python on the host, but installed settings and resume diagnostics do not. Package management removes only the selected application package (dpkg checks dependencies).

The MuPDF document chooser uses the native `kaarne-file-picker` executable. Tk and Tcl are not required by the reader image. Use a physical touch-power binding before switching the touch controller off.

Saved Wi-Fi profiles use iwd's known-network API. The `wifi-profile` operation resolves an existing profile through D-Bus, validates IPv4/DNS/MAC and edits the root-owned profile without exposing credentials. The service is restarted after editing; tethering blocks the operation. `wifi-mode` is a board-specific switch between station and monitor modes, with readback and rollback on error. The configured default MAC is stable per network. No packet capture is performed by the provider.

Profile context changes read five non-secret values (method, address, gateway, DNS and MAC) through `wifi-profile-read`; unsupported or non-representable profiles cannot be edited in the form. Deleting a profile and changing autoconnect remain available through the daemon API.

The board preferences use Kaarne's opt-in autosave: short choices are touch controls on the current form, and accepted changes are persisted immediately. Wi-Fi adapter selection only reads that adapter's state; switching its mode is confirmed separately. Package removal, USB/network disconnection and touchscreen power changes retain explicit confirmation. E Ink settings are saved before the desktop restart dialog appears; Cancel retains them for the next desktop start. Restart closes graphical applications; the root settings list no longer contains a separate restart entry.
