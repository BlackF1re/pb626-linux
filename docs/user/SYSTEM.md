# Native Debian system

Debian 13 trixie armhf minbase, systemd 257/udev/D-Bus, cgroup v2.
APT/dpkg own packages; pb626-runtime owns board helpers and renderer.
The native image installs Kaarne, pb626-settings and pb626-x11-clients.
See [desktop boundary](../developer/ARCHITECTURE.md). Native USB ACM requires login.
The graphical session runs as unprivileged reader; narrow doas helper
controls board state. No stock firmware binaries are distributed.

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
- RTC is UTC; see [RTC and sleep](../developer/SUSPEND.md). Persistent journal is bounded (8 MiB
  disk / 4 MiB runtime). Zram: 128 MiB logical, LZ4, priority 100;
  /tmp on eMMC. Use pb626-diagnostics --memory and pb626-diagnostics.

## Desktop and controls

Kaarne settings control brightness, DPI, panels, buttons, Wi-Fi, power, time,
hostname, gray profiles and waveforms. Brightness and LED preferences persist.
Select a governor from the available list. Desktop changes require restart.

Default visual is RGB565 depth 16; set PB626_XORG_DEPTH=24 in a systemd service
drop-in if needed. GTK/X11 high contrast is advisory; keep all 16 physical gray
levels. Kaarne supplies the on-screen keyboard; Matchbox is the window manager. See [renderer](../developer/EINK.md)
and [reliability](../developer/RELIABILITY.md).

Kaarne handles power-key gestures and sleep artwork. Enable XSecureLock for
authentication; a visual-only sleep cover provides no authentication. The PMIC emergency hold operates independently. See [suspend](../developer/SUSPEND.md).
Settings > Power configures low battery warning (10% default) and
critical shutdown (3% default). [Charge-only boot](POWER.md#charger-only-boot) is opt-in.

## Storage and experiments

Native root is ext4 p1; do not export mounted eMMC as USB mass storage. MTP
exposes the reader home and, when mounted at service startup, the memory card
as separate writable storages. A card inserted while MTP is active is mounted
according to the automount policy but is not exported until switching to Charge
and back to MTP; finish transfers first.

Treat MTP hosts as trusted: user configuration and credentials may be exposed.
KOReader ships as a patched Debian package; upstream upgrades may require updated
PB626 patches. Native MMC0 is limited to 12.5 MHz with 1.8 V/SDIO/MMC probing disabled.

Previous SD I/O stalled and independent SD recovery failed. Use backed-up disposable
cards until qualified. Settings supports mounting and ejecting detected MMC0 cards; formatting is unavailable.
See [hardware acceptance](../developer/QUALIFICATION.md) for experimental features.

## Idle memory qualification

Target: 40–50 MiB unavailable (MemTotal minus MemAvailable) after normal boot
with the graphical shell running. Capture `pb626-diagnostics --memory` via USB ACM
at 60 and 180 seconds, with Wi-Fi disabled and enabled.
Compare PSS, anonymous pages, unreclaimable slab, page tables, CMA, zram and services.
**Note:** PSS overlaps unavailable memory; subtracting it would double-count. This revision has no target measurement.
Keep CMA and scanout allocations until restart, suspend and pressure tests pass.

## SD shutdown and diagnosis

The SD service stops after desktop and MTP. Eject flushes the filesystem and
requires successful unmount; physical removal of a mounted card permits lazy detach.
Inspect a dirty FAT card while unmounted: `sudo /usr/sbin/pb626-device-ctl sd-check`.
The command checks external SD read-only; eMMC is excluded. Back up before manual repair. Compare kernel and
SD-unit logs for shutdown, reboot, eject and hot removal to identify the cause.
