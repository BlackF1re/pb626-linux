# Native Debian system

Debian 13 trixie armhf minbase, systemd 257/udev/D-Bus, cgroup v2.
APT/dpkg own packages; pb626-runtime owns board helpers, renderer,
settings and patched Matchbox clients. Native USB ACM requires login.
The graphical session runs as unprivileged reader; narrow doas helper
controls board state. No stock firmware binaries are distributed.

## Administration

- Use systemctl, journalctl, apt, dpkg, hostnamectl and timedatectl.
  APT Recommends/Suggests and automatic update timers are disabled;
  apply security updates manually. Do not bypass dpkg dependencies.
- Settings > Network enables iwd, with DHCP/routes and systemd-resolved.
  Use iwctl, iwgtk, resolvectl status and journalctl -u iwd; do not run
  another network manager alongside iwd. [USB sharing](USB-TETHERING.md)
  is optional. SSH is disabled by default; provision host and reader
  authorized keys before enabling ssh.service.
- RTC is UTC; see [RTC](RTC.md). Persistent journal is bounded (8 MiB
  disk / 4 MiB runtime). Zram: 128 MiB logical, LZ4, priority 100;
  /tmp on eMMC. Use pb626-profile-memory and pb626-diagnostics.

## Desktop and controls

Settings covers display (brightness/on-off, DPI, panel/titlebar, gray
profile and waveforms), short/long button actions, Wi-Fi, power, time,
hostname and system status. Saved brightness and LED state survive
desktop restart. CPU governor is selected from the actual available
governors; do not add clocks or voltages. Desktop changes require restart.
Default visual is RGB565 depth 16; set PB626_XORG_DEPTH=24 in a systemd
service drop-in if needed. GTK/X11 high contrast is advisory; keep all
16 physical gray levels. Matchbox uses a single keyboard per X server.
See [renderer](EINK.md) and [reliability](RELIABILITY.md).

Default short power-key press is a convenience lock, not authentication.
It preserves the last acknowledged image and uses the factory-style
sleep artwork when available. Long PMIC emergency hold is unchanged.
Manual and idle system sleep are gated; see [suspend](SUSPEND.md).
Settings > Power configures low battery warning (10% default) and
critical shutdown (3% default). [Charge-only boot](CHARGING.md) is opt-in.

## Storage and experiments

Native root is ext4 p1; do not export mounted eMMC as USB mass storage.
MMC0 is disabled in the normal DTB. Experimental SD DTBs limit clock to
12.5 MHz, disable 1.8 V/SDIO/MMC probing; previous I/O stalled and SD
recovery failed. Test only backed-up disposable cards; Settings can
mount/eject a detected MMC0 SD card, never formats it. The normal
Windows kit does not select experimental native SD automatically.
GPU/Lima, charger mode, sleep, mixed waveforms, shared DDX and DMA
reclamation require separate hardware acceptance.
