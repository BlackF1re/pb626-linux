#!/usr/bin/env python3
"""Check the installed policy wiring; physical SD I/O requires the reader."""
from pathlib import Path
import configparser
root = Path("boot/debian/rootfs/usr/lib")
units = root / "systemd/system"
sd = configparser.ConfigParser(interpolation=None, strict=False)
sd.read(units / "pb626-sd@.service")
assert {"pb626-desktop.service", "pb626-usb-mtp.service"} <= set(sd["Unit"]["Before"].split())
assert "media-sdcard.mount" in sd["Unit"]["After"].split()
assert sd["Service"]["ExecStart"].endswith("sd-automount /dev/%I")
assert sd["Service"]["ExecStop"].endswith("sd-autounmount /dev/%I")
ctl = Path("boot/debian/pb626-device-ctl").read_text()
check = ctl.split("\nsd-check)\n", 1)[1].split("\nsd-mount|", 1)[0]
assert 'findmnt -rn -S "$device"' in check
assert all(command in check for command in ("fsck.fat -n", "fsck.exfat -n", "e2fsck -f -n"))
assert 'device=$(sd_device)' in check and 'DOAS_USER' in check
eject = ctl.split("\n    sd-unmount)\n", 1)[1].split("\n    sd-mount)", 1)[0]
assert eject.count("sync -f /media/sdcard") == 2
assert eject.count("umount -l") == 1 and 'SD removed while mounted' in eject
rule = (root / "udev/rules.d/99-z-pb626-backlight.rules").read_text()
assert 'SUBSYSTEM=="backlight", KERNEL=="backlight"' in rule
assert 'ENV{SYSTEMD_WANTS}=="systemd-backlight@backlight:backlight.service", ENV{SYSTEMD_WANTS}=""' in rule
build = Path("scripts/build/build-debian-rootfs.sh").read_text()
assert "systemd-resolved.service systemd-timesyncd.service pb626-remote-boot.service" in build
assert "ctl disable ssh.socket pb626-battery.timer" in build
remote = configparser.ConfigParser(interpolation=None)
remote.read(units / "pb626-remote-boot.service")
assert remote["Service"]["ExecStart"] == "/usr/libexec/pb626/remote boot"
assert remote["Unit"]["ConditionPathExists"] == "/run/pb626-normal-boot"
assert remote["Install"]["WantedBy"] == "multi-user.target"
assert "for unit in iwd.service ssh.service nftables.service" in build
mtp = Path("boot/debian/pb626-usb-mtp").read_text()
assert mtp.index("flock -s -n 9") < mtp.index("mountpoint -q /media/sdcard") < mtp.index("exec 9>&-") < mtp.index("exec systemd-inhibit")
print("Storage, frontlight and socket activation policy wiring: OK")
