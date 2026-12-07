# Session-owned appearance

The scanout bridge no longer filters or draws a sleeping-book bitmap and does not take X11 input grabs. It requests a session transition through the unprivileged session-event adapter, then captures and acknowledges the actual X11 frame before suspend. Resume asks the session to show authentication; it does not unlock it.

The poweroff final-frame service runs after scanout ownership is released. The current board controller turns off the frontlight and indicator LED and requests a panel reset. The former desktop-supplied final-frame picture path is not active in this revision; this is a behavior description, not a change in shutdown policy.

The image installs Kaarne as the administrator-selected /etc/pb626/session and /etc/pb626/session-event. Other desktops can provide their own compatible session and event scripts. Events accepted by the board adapter: `power-tap 1|2`, `sleep`, `wake` (optionally `--wait-frame`), and `wake-presented`. Commands run as reader. The final-frame service is board-owned, not a desktop event. The handler must return success for sleep only after its lock and visual state is ready. No handler is required for hardware suspend. Kaarne's experimental touch authentication must be qualified before enabling it on the locked reader account.

An existing /var/lib/pb626/shutdown.pgm is not used by the current service. No user image is deleted automatically.

The history is explicit:
- [bc2c2f5 (2026-11-30)](https://github.com/BlackF1re/pb626-linux/commit/bc2c2f5c63b7dd6c043a34b36aacb0f4e042bac4) removed the board-owned image picker and introduced the optional unprivileged session PGM provider.
- [5ef973b (2026-12-01)](https://github.com/BlackF1re/pb626-linux/commit/5ef973b0f97a72b0a1b910e7ae91b180fb653c4a) deliberately removed the provider call, fixed-size PGM validation and full-picture renderer command from `final-frame`; it substituted `pb626-epd ... reset`, shortened the poweroff unit timeout from 90 to 15 seconds and removed the event from the adapter. The commit title identifies the policy as panel initialization for boot and poweroff cleaning.

This predates the cleanup baseline. The commit does not establish optical performance or the original author's reasons beyond that policy. Restoring custom artwork would be a separate feature decision and would require testing the final shutdown image and timing on hardware.

Qualification: active application -> sleep -> physical frame ACK -> power rail suspend -> resume -> authentication remains locked -> valid unlock returns original application; same for idle lock and power key. Test external systemctl suspend and low-battery shutdown, no desktop provider, failed provider, rotation, abort and rollback.
