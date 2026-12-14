# Network access and USB implementation

User instructions: [Connectivity and USB](../user/CONNECTIVITY.md).

## Remote access

| Service | Contract |
| --- | --- |
| SSH | OpenSSH; private address restrictions |
| RDP | TLS-only, one IPv4 on-link WLAN, shares :0; optional separate yescrypt password |
| Both | Short fail-closed nftables leases |

The managed PAM gateway uses the reader's lock verifier.
System-password fallback and new PAM desktop sessions are disabled.

Fail2ban is optional; RDP denies login if an enabled jail is unavailable.
With the jail disabled the five-attempt fallback applies. No Fail2ban daemon runs by default.

RDP update presets 200/100/40 ms control x11vnc cadence. The provisional
cgroup limit is 64 MiB.

## Session accounting

SSH duration uses connection processes; RDP uses verified VNC attachments and
socket ownership. The 8 MiB journal exposes up to 120 authentication, attach/detach,
duration and reason events; input and secrets are excluded.

## Remote access evidence

Windows mstsc login and connection display worked on #102 with an armhf hotfix.
See [hardware acceptance](QUALIFICATION.md) and [earlier observations](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/REMOTE-ACCESS.md).

## USB tethering

[Windows 11 test results](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md#usb-tether-d72b1ce).

A dedicated nftables table limits forwarding/NAT to the Wi-Fi
interface selected at start. Existing admin firewall policies can block traffic.
The service uses DNS from systemd-resolved, a private dnsmasq-base
process, and per-interface forwarding (no global ip_forward change).

The service holds a sleep inhibitor. Stopping restores forwarding and ACM-only
descriptors; stopping iwd or USB stops sharing. ExecStopPost attempts rollback
on startup failure.

Insufficient composite endpoints trigger rollback to ACM. See [network and USB acceptance](QUALIFICATION.md).

## HID session ownership

The privileged USB controller serializes gadget operations. An
on-demand session lease owns the function and authorizes the reader's temporary
HID character node. The UI is unprivileged; the root helper does not accept
commands through the lease pipe. EOF restores the idle HID selection, including
after GUI termination. Other USB modes require the session to be closed first. Loss of focus, disconnect or exit attempts neutral reports and closes the lease.

The gesture classifier waits for both sequential contact updates before selecting
scroll or pinch. The MUSB endpoint budget permits one fixed HID function at a time.

## Touchpad trace diagnostics

From the graphical session run `/usr/libexec/pb626/hid-ui --record-pad /path/to/new-trace.txt`.
The trace uses the touchpad lease and preferences. It records contact coordinates,
X timestamps, event source, pacing ticks and physical button actions only. Files
are created with mode 0600 and never overwritten. Recording stops at 20,000 records,
resize or exit; timing may be affected.

`hid-ui --replay-pad /path/to/trace.txt` prints hexadecimal HID reports offline
without X, USB or privileges. Replay preserves event/tick order; wall-clock delays,
USB backpressure and initial/final neutral session reports are excluded.

Keep traces private unless deliberately sharing them for analysis.
