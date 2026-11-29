# Repository lifecycle
Debian 13 armhf is the only active distribution. The following obsolete Alpine-only build entry points are retired:

- `scripts/build-alpine-rootfs.sh`
- `scripts/build-native-rootfs.sh`
- `scripts/build-desktop-base.sh`
- `scripts/build-megi-desktop.sh`
- `scripts/assemble-megi-ram.sh`

The exact last pre-cleanup source is
[7fdd4922](https://github.com/BlackF1re/pb626-linux/tree/7fdd492252cc460e8d6fd70b40472bac547670e6).
No history was rewritten. Active firmware workflows, Windows and Linux recovery,
install/restore scripts, hardware evidence, SPL reference and native shared
components remain. Historical diagnostics and guides that may assist recovery
are deliberately retained. CI rejects live references to the retired entry points.
