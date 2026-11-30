# Desktop boundary (migration stage 1)
PB626 owns hardware, X11 scanout and device policy; a desktop owns its
session, panels, shortcuts and UI. Native Debian accepts
`PB626_SESSION_EXEC=/usr/bin/startxfce4` (or another installed absolute
executable under /usr/bin or /usr/local/bin) in /var/lib/pb626/desktop.conf.
It runs as reader without starting a second WM or panel. Do not enable
competing power managers until device sleep and idle policy is qualified.
The legacy Matchbox/Kaarne profiles remain for existing images.

`pb626-display-settings` is an on-demand X11 client, discovered via XDG.
It edits renderer preferences through the validated admin command.
Changes still require a session restart. No Kaarne or new daemon required.
The legacy control center links to it instead of duplicating renderer controls.

The stock rootfs now explicitly installs four independently owned packages:
- pb626-runtime: hardware, X11 scanout, services and generic session dispatcher.
- pb626-display-settings: renderer GUI and shared on-demand Tk controls.
- pb626-legacy-settings: transitional device settings and tools.
- pb626-matchbox: optional patched clients, session and themes.
The runtime has no Matchbox package dependencies. Select a replacement session
before removing the default profile. Patched Matchbox clients use a private PATH;
the upgrade postinst restores the former keyboard diversion. Fresh and upgrade
images require device qualification before release.

An explicitly selected session disables the Matchbox-specific keyboard focus
protocol and F12 grab. Default Home produces a standard Home event, not a
Matchbox keyboard toggle; old private keyboard/recent-apps bindings are ignored
in this mode. Configure standard key bindings for your DE.

Remaining migration: extract compatibility input code into its own module; migrate universal settings
into desktop UIs backed by standard interfaces; qualify sleep on hardware.
