# USB tethering (experimental native Debian feature)
Connect the reader to Wi-Fi first. In Settings > Network choose
Start USB sharing, or as root run systemctl start pb626-usb-tether.
The gadget changes from ACM-only to RNDIS + ACM (brief disconnect).
The host should obtain IPv4 via DHCP, gateway/DNS 192.168.77.1.

Linux RNDIS hosts normally need no extra setup. Windows may require
the built-in RNDIS driver and a fresh enumeration. Windows 11 DHCP, DNS, HTTPS and ACM worked on earlier physical images
([evidence](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md#usb-tether-d72b1ce)). Retest current firmware, Linux hosts and unplug/Wi-Fi loss.

No IPv6 sharing, no automatic boot start. Do not expose the USB
port to untrusted machines while sharing. Only DHCP and DNS are
allowed into the device from the USB peer; ACM still requires login.

A dedicated nftables table limits forwarding/NAT to the Wi-Fi
interface selected at start. If Wi-Fi changes interface, stop and start
sharing. Existing admin firewall policies can still block traffic.
The service uses DNS from systemd-resolved, a private dnsmasq-base
process, and per-interface forwarding (no global ip_forward change).

The sleep inhibitor protects ordinary suspend requests while sharing.
Stopping the service restores forwarding and ACM-only descriptors.
Stopping iwd or USB stops sharing. If startup fails, ExecStopPost
attempts rollback. Use the touchscreen to switch modes; an active
serial connection will be interrupted, so run start/stop with
systemctl --no-block when using ACM.

```sh
systemctl status pb626-usb-tether
journalctl -u pb626-usb-tether -b
ip -4 address show dev pb626usb0
nft list table inet pb626_tether
systemctl --no-block stop pb626-usb-tether
```

Hardware acceptance: DHCP, DNS, IPv4 browsing, ACM authentication,
stop/rollback, unplug/replug, Wi-Fi loss, Windows and Linux host
enumeration, and verified Menu/FEL recovery. If composite endpoints
are insufficient, startup fails and restores ACM; no mass storage is
exported. The independent RAM recovery gadget is unchanged.
