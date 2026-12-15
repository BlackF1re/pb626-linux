# Native Debian system

Debian 13 trixie with Kaarne. Native USB ACM requires login; the graphical
session runs as `reader`.

## Administration

- Use systemctl, journalctl, apt, dpkg, hostnamectl and timedatectl.
  APT Recommends/Suggests and automatic update timers are disabled;
  apply security updates manually. Do not bypass dpkg dependencies.
- Settings → Network enables iwd, DHCP and systemd-resolved.
  Use Kaarne Wi-Fi settings, `iwctl`, `resolvectl status` and
  `journalctl -u iwd`. Do not run a second network manager.
- Configure SSH and RDP in Settings → Network → Remote access.
  See [remote access](CONNECTIVITY.md) for authentication, saved WLAN
  grants, idle settings and logs. SSH uses socket activation in normal
  boot; missing host keys are generated on first connection.
- Root password is owner-provisioned; reader is locked until the owner
  sets its password (`passwd reader`). Use unique credentials, verify
  host fingerprints and do not forward SSH from the Internet.
  Use the managed settings for key-only access or stopping SSH.
  [USB sharing](CONNECTIVITY.md#usb-tethering) is optional.
- RTC is UTC; see [RTC and sleep](../developer/SUSPEND.md). Use `pb626-diagnostics --memory` or `pb626-diagnostics` to inspect the system.

## Desktop and controls

Kaarne settings control brightness, DPI, panels, buttons, Wi-Fi, power, time,
hostname, gray profiles and waveforms. Brightness and LED preferences persist.
Select a governor from the available list. Desktop changes require restart.

For applications requiring 24-bit color, set `PB626_XORG_DEPTH=24` in a
desktop service drop-in and restart the desktop.

Kaarne handles power-key gestures and sleep artwork. Enable XSecureLock for
authentication; a visual-only sleep cover provides no authentication. The PMIC emergency hold operates independently. See [suspend](../developer/SUSPEND.md).
In Power & Battery, you can enable the low battery warning (10% by default)
and critical shutdown (3% by default) independently. Either the displayed
estimate or the hardware gauge can trigger a warning. Shutdown requires
repeated critical hardware readings. Disabling software shutdown leaves
hardware cutoff active and can cause abrupt power loss.
[Charge-only boot](POWER.md#charger-only-boot) is opt-in.

## Storage and experiments

Native root is ext4 p1; do not export mounted eMMC as USB mass storage. MTP
exposes the reader home and, when mounted at service startup, the memory card
as separate writable storages. A card inserted while MTP is active is mounted
according to the automount policy but is not exported until switching to Charge
and back to MTP; finish transfers first.

Treat MTP hosts as trusted: user configuration and credentials may be exposed.
KOReader ships as a patched Debian package; upstream upgrades may require updated
PB626 patches.

Previous SD I/O stalled and independent SD recovery failed. Use backed-up disposable
cards until qualified. Settings supports mounting and ejecting detected MMC0 cards; formatting is unavailable.
See [hardware acceptance](../developer/QUALIFICATION.md) for experimental features.

## SD shutdown and diagnosis

Eject the card before removing it. Inspect a dirty FAT card while unmounted: `sudo /usr/sbin/pb626-device-ctl sd-check`.
The command checks external SD read-only; eMMC is excluded. Back up before manual repair.
