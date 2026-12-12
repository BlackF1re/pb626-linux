# Connectivity and USB

[SSH and RDP](#connections-and-authentication) · [USB tethering](#usb-tethering) · [USB input peripherals](#usb-input-peripherals)

Settings → Network → Remote access. SSH and RDP have independent
persistent auto-start/until-sleep settings, boot-local requests and saved
WLAN permissions. SSH defaults to auto-start on, RDP off; until-sleep
defaults off/on respectively.

## Connections and authentication

| Service | Contract |
| --- | --- |
| SSH | OpenSSH; managed keys, optional password/root login and allowed-user policy; private address restrictions |
| RDP | TLS-only, one IPv4 on-link WLAN, shares :0, no extra desktop; user reader, screen PIN or optional separate yescrypt password |
| Both | Short fail-closed nftables leases, optional disconnect-on-lock, independent manual stop/disconnect |

Compare the RDP TLS fingerprint in `/run/pb626-rdp/fingerprint` on a trusted
local console before authenticating. RDP requires a numeric screen PIN or a
separate password. The managed PAM gateway uses the reader's lock verifier.
System-password fallback and new PAM desktop sessions are disabled.

Quick-access shutter entries optionally grant only the currently associated
WLAN, including open WLAN for RDP. Grants clear on stop, sleep or association
change. Normal auto-start retains saved-network restrictions.

## Security and resource settings

- SSH keys: managed Ed25519 public keys are separate from existing authorized_keys.
  Exported private keys require a passphrase; copy from Internal storage /
  SSH-exports, verify, then delete the export on the reader.
- Optional independent Fail2ban jails: 15-minute failure window, 1–20
  failures, 15-minute to permanent bans; port-specific nftables actions.
  RDP denies login if an enabled jail is unavailable. Otherwise the legacy
  five-attempt fallback applies. No Fail2ban daemon by default.
- SSH timeout tracks channel inactivity. RDP input-idle is off or
  15/30/60 minutes; view-only sessions also expire if enabled.
- RDP update presets 200/100/40 ms control x11vnc cadence; the E Ink mode
  is configured separately. The provisional cgroup limit is 64 MiB.

## Sessions and logs

SSH duration uses connection processes; RDP uses verified VNC attachments and
socket ownership. The 8 MiB journal exposes up to 120 authentication, attach/detach,
duration and reason events; input and secrets are excluded.
Disconnect all preserves service requests and saved permissions. Lock policy
pauses transport while retaining local authentication.

## Acceptance

Windows mstsc login and connection display worked on #102 with an armhf hotfix.
See [hardware acceptance](../developer/QUALIFICATION.md) and [earlier observations](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/REMOTE-ACCESS.md).

## USB tethering
Connect the reader to Wi-Fi first. In Settings > Network choose
Start USB sharing, or as root run systemctl start pb626-usb-tether.
The gadget changes from ACM-only to RNDIS + ACM (brief disconnect).
The host should obtain IPv4 via DHCP, gateway/DNS 192.168.77.1.

Linux RNDIS hosts normally need no setup. Windows may require the built-in
RNDIS driver and re-enumeration. [Windows 11 test results](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md#usb-tether-d72b1ce).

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

Insufficient composite endpoints trigger rollback to ACM. See [network and USB
acceptance](../developer/QUALIFICATION.md).

## USB input peripherals

Settings / USB / Input device (HID) disconnects the previous data session.
Choose Keyboard, Touchpad or Controller for a full-screen interface. Device settings
covers keyboard page buttons, touchpad sensitivity/acceleration/scroll/pinch and physical buttons,
and controller button mappings (0 disabled, 1–16 HID button). Graphics tablet is unsupported.

The system keyboard's layout and height preferences are reused.
Portrait keyboard is at the bottom, landscape uses the full area below the exit
header. The touchpad surface and controller are static during gestures. The
Home or Menu physical button exits on press; alternatively hold the muted back
control for 650 ms, starting inside it and remaining inside.

HID supports manual input only. One function is enumerated at a time within the
MUSB endpoint budget. Keyboard sends physical usages; match host and reader
layouts. Unicode-only symbols without physical mappings are omitted. Touchpad sends relative mouse events, two-finger scrolling and Ctrl+wheel pinch (application
support varies). Controller provides two digital axes, 16 generic buttons and
up to two simultaneous contacts. Windows Precision Touchpad and XInput are unsupported.

The privileged USB controller serializes gadget operations. An
on-demand session lease owns the function and authorizes the reader's temporary
HID character node. The UI is unprivileged; the root helper does not accept
commands through the lease pipe. EOF restores the idle HID selection, including
after GUI termination. Other USB modes require the session to be closed first.

Fresh images default to authenticated ACM (Console). Change the saved default
in Settings. Launch the input UI manually after selecting HID. Loss of focus,
disconnect or exit stops input, attempts neutral reports and closes the lease.
Full-screen mode hides panels. The gesture classifier waits for both sequential contact updates before selecting scroll or pinch.

#### Optional touchpad trace diagnostics

From the graphical session run `/usr/libexec/pb626/hid-ui --record-pad /path/to/new-trace.txt`.
The trace uses the touchpad lease and preferences. It records contact coordinates,
X timestamps, event source, pacing ticks and physical button actions only. Files
are created with mode 0600 and never overwritten. Recording stops at 20,000 records,
resize or exit; timing may be affected.

`hid-ui --replay-pad /path/to/trace.txt` prints hexadecimal HID reports offline
without X, USB or privileges. Replay preserves event/tick order; wall-clock delays,
USB backpressure and initial/final neutral session reports are excluded.

Keep traces private unless deliberately sharing them for analysis.
