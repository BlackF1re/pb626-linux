# Session-owned appearance

The scanout bridge no longer filters or draws a sleeping-book bitmap and does not take X11 input grabs. It requests a session transition through the unprivileged session-event adapter, then captures and acknowledges the actual X11 frame before suspend. Resume asks the session to show authentication; it does not unlock it.

The optional final-frame service consumes a bounded PGM from the configured desktop, then sends it to the persistent panel after scanout ownership is released. The board does not store a user-selected picture, run an image decoder as root, or select a default picture. Without a provider it retains the last panel frame.

For Kaarne, set PB626_DESKTOP=kaarne in the root-owned desktop configuration and install the paired Kaarne package. Other desktops can supply an administrator-installed /etc/pb626/session-event. Events: toggle, sleep, wake, idle, final-frame WIDTH HEIGHT. Commands run as reader. The handler must return success for sleep only after its lock and visual state is ready. No handler is required for hardware suspend. Kaarne's experimental touch authentication must be qualified before enabling it on the locked reader account.

An existing /var/lib/pb626/shutdown.pgm is not used by the new service; migrate it manually to the session's image picker if desired. No user image is deleted automatically.

Qualification: active application -> sleep -> physical frame ACK -> power rail suspend -> resume -> authentication remains locked -> valid unlock returns original application; same for idle lock and power key. Test external systemctl suspend and low-battery shutdown, no desktop provider, failed provider, rotation, abort and rollback.
