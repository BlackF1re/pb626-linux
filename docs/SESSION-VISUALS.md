# Session-owned appearance

The desktop owns lock and sleep visuals. Before suspend, the bridge waits for the actual X11 frame ACK; resume requests authentication, never unlocks.

The configured session and event handlers live in `/etc/pb626/session` and `/etc/pb626/session-event`. Events: `power-tap 1|2`, `sleep`, `wake [--wait-frame]`, `wake-presented`. Handlers run as reader. A sleep handler succeeds only when its visual/lock state is ready.

Shutdown turns off frontlight and LED and resets the panel. The old custom shutdown image provider is inactive; an existing `/var/lib/pb626/shutdown.pgm` is preserved.

Test sleep/lock/wake/unlock, idle and power key, rotation, aborted sleep, external suspend and low-battery shutdown. See [hardware acceptance](HARDWARE-QUALIFICATION.md).

[Original shutdown-image history and design decisions](https://github.com/BlackF1re/pb626-linux/blob/0354746775b1511322db9984da16f86ea6bd4473/docs/SESSION-VISUALS.md).
