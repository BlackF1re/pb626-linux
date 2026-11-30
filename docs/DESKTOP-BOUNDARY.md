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

Remaining migration: split Matchbox packages from hardware runtime; remove
Matchbox-specific input actions from renderer; migrate universal settings
into desktop UIs backed by standard interfaces; qualify sleep on hardware.
