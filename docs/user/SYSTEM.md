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

Kaarne owns brightness, DPI, panels, button actions, Wi-Fi, power, time,
hostname and system status. The fixed Kaarne settings pages edit gray profiles,
waveforms and board controls. Saved brightness and LED state survive desktop
restart. CPU governor is selected from the actual available governors; do not
add clocks or voltages. Desktop changes require restart.

Default visual is RGB565 depth 16; set PB626_XORG_DEPTH=24 in a systemd service
drop-in if needed. GTK/X11 high contrast is advisory; keep all 16 physical gray
levels. Kaarne supplies the on-screen keyboard; Matchbox is the window manager. See [renderer](../developer/EINK.md)
and [reliability](../developer/RELIABILITY.md).

Kaarne owns the power-key gesture policy and sleep artwork. Authentication
is provided by XSecureLock when enabled; a visual-only sleep cover is not authentication. Long PMIC emergency hold is unchanged.
Sleep requests obey board and logind safeguards; see [suspend](../developer/SUSPEND.md).
Settings > Power configures low battery warning (10% default) and
critical shutdown (3% default). [Charge-only boot](POWER.md#charger-only-boot) is opt-in.

## Storage and experiments

Native root is ext4 p1; do not export mounted eMMC as USB mass storage. MTP
exposes the reader home and, when mounted at service startup, the memory card
as separate writable storages. A card inserted while MTP is active is mounted
according to the automount policy but is not exported until switching to Charge
and back to MTP; finish transfers first.

Treat connected MTP hosts as trusted; user configuration and credentials may be
accessible to the host. KOReader is installed as a patched package, not as
locally diverted Lua files. A later upstream upgrade replaces the package
coherently but may need PB626 patches for the new release. MMC0 is enabled in
the native DTB with a 12.5 MHz clock limit and 1.8 V/SDIO/MMC probing disabled.

Previous I/O stalled and SD recovery failed; use backed-up disposable cards
until qualified. Settings can mount/eject a detected MMC0 SD card, never
formats it. SD I/O is not proof of SD boot or recovery. GPU/Lima, charger mode,
sleep, mixed waveforms, shared DDX and DMA reclamation require separate
hardware acceptance.

## Idle memory qualification

The target is 40–50 MiB unavailable (MemTotal minus MemAvailable) after a fresh
normal boot, with the graphical shell running. Record the full
`pb626-diagnostics --memory` report via USB ACM, not SSH or a graphical
terminal, after 60 and 180 seconds, first with Wi-Fi disabled and then enabled.

Compare total observed PSS, anonymous pages, unreclaimable slab, page tables,
CMA, zram and active services; do not subtract PSS from unavailable memory as
if these accounted for disjoint categories. No target measurement has been made
for this revision. Do not shrink CMA or scanout allocations without repeated
restart, suspend and pressure tests.

## SD shutdown and diagnosis

The SD service orders shutdown after the desktop and MTP have stopped. Normal
eject flushes the filesystem and requires a successful real unmount; lazy
detach is only for physical removal of a still-mounted card, which cannot be a
clean unmount. A previously dirty FAT card must be inspected while unmounted:
run `sudo /usr/sbin/pb626-device-ctl sd-check` (or run as root).

This invokes the filesystem-specific checker with no writes; it never repairs,
formats or checks the eMMC. Back up the card before any manual repair. Compare
kernel and SD-unit logs across a normal shutdown, reboot, explicit eject and
hot removal; a dirty flag alone does not identify which previous
shutdown/removal caused it.
