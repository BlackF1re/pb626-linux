# Native Debian system

Debian 13 trixie armhf minbase, systemd 257/udev/D-Bus, cgroup v2.
APT/dpkg own packages; pb626-runtime owns board helpers and renderer.
The stock image explicitly installs Kaarne, pb626-settings and pb626-x11-clients.
See [desktop boundary](DESKTOP-BOUNDARY.md). Native USB ACM requires login.
The graphical session runs as unprivileged reader; narrow doas helper
controls board state. No stock firmware binaries are distributed.

## Administration

- Use systemctl, journalctl, apt, dpkg, hostnamectl and timedatectl.
  APT Recommends/Suggests and automatic update timers are disabled;
  apply security updates manually. Do not bypass dpkg dependencies.
- Settings > Network enables iwd, with DHCP/routes and systemd-resolved.
  Use Kaarne Wi-Fi settings, iwctl, resolvectl status and journalctl -u iwd; do not run
  another network manager alongside iwd. [USB sharing](USB-TETHERING.md)
  is optional. OpenSSH starts automatically in normal boot (not charger
  mode), generating unique missing host keys before starting. Password
  and public-key login are allowed for root and any login-capable user
  from loopback, RFC1918 IPv4, IPv4 link-local, IPv6 ULA/link-local
  addresses. This is a source-address restriction, not a guarantee that
  the peer is on the directly attached LAN. The installed root password
  is owner-provisioned; reader is locked until the owner sets a password
  (`passwd reader`). New users can use SSH once created with a valid
  login shell and credentials; no username allowlist changes are needed.
  Use strong unique passwords, verify the host fingerprint, and do not
  forward TCP port 22 from the Internet. For key-only access, set
  `PasswordAuthentication no` in `/etc/ssh/sshd_config` and restart ssh.
  To disable SSH entirely: `systemctl disable --now ssh.socket ssh.service`.
  The SSH settings switch controls persistent enablement; the status row
  separately reports the service/socket runtime state.
- RTC is UTC; see [RTC](RTC.md). Persistent journal is bounded (8 MiB
  disk / 4 MiB runtime). Zram: 128 MiB logical, LZ4, priority 100;
  /tmp on eMMC. Use pb626-profile-memory and pb626-diagnostics.

## Desktop and controls

Kaarne owns brightness, DPI, panels, button actions, Wi-Fi, power, time,
hostname and system status. The fixed Kaarne settings pages edit gray
profiles, waveforms and board controls. Saved brightness and LED state survive
desktop restart. CPU governor is selected from the actual available
governors; do not add clocks or voltages. Desktop changes require restart.
Default visual is RGB565 depth 16; set PB626_XORG_DEPTH=24 in a systemd
service drop-in if needed. GTK/X11 high contrast is advisory; keep all
16 physical gray levels. Matchbox uses a single keyboard per X server.
See [renderer](EINK.md) and [reliability](RELIABILITY.md).

Kaarne owns the power-key gesture policy and sleep artwork. Authentication
is provided by XSecureLock when enabled; a visual-only sleep cover is not authentication. Long PMIC emergency hold is unchanged.
Manual and idle system sleep are gated; see [suspend](SUSPEND.md).
Settings > Power configures low battery warning (10% default) and
critical shutdown (3% default). [Charge-only boot](CHARGING.md) is opt-in.

## Storage and experiments

Native root is ext4 p1; do not export mounted eMMC as USB mass storage.
MTP intentionally exposes the reader home as one writable storage. Treat
connected MTP hosts as trusted; user configuration and credentials may be
accessible to the host. KOReader is installed as a patched package, not
as locally diverted Lua files. A later upstream upgrade replaces the
package coherently but may need PB626 patches for the new release.
MMC0 is enabled in the native DTB with a 12.5 MHz clock limit and
1.8 V/SDIO/MMC probing disabled. Previous I/O stalled and SD recovery
failed; use backed-up disposable cards until qualified. Settings can
mount/eject a detected MMC0 SD card, never formats it. SD I/O is not
proof of SD boot or recovery.
GPU/Lima, charger mode, sleep, mixed waveforms, shared DDX and DMA
reclamation require separate hardware acceptance.
