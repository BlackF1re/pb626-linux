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

Compare the RDP TLS fingerprint in `/run/pb626-rdp/fingerprint` using
a trusted local console before authenticating. Pattern or absent PIN
is not an RDP password. The managed PAM gateway validates through the
reader's lock verifier; system-password fallback and new PAM desktop
sessions are denied.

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
- RDP update presets 200/100/40 ms affect x11vnc, not the physical E Ink
  mode. The 64 MiB cgroup limit is provisional.

## Sessions and logs

Active SSH durations come from connection processes, RDP from verified
VNC attachments and socket ownership. The structured access log uses
the retained 8 MiB journal, up to 120 recognized events. It records
authentication, attach/detach, duration and reason, not input or secrets.

Service status and counts reuse the existing reconciliation loop.
Disconnect all does not clear the requested service or saved permission.
The optional lock policy pauses transport, not the local trust boundary.

## Acceptance

Earlier Windows mstsc login and active connection display succeeded
on #102 with an armhf hotfix. This does not qualify the current image.
Retest TLS, credential rejection, network loss, sleep/lock, actual
packet bans/persistence, idle timeout, client resize, memory and
reconnection. [Earlier implementation and physical observations](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/REMOTE-ACCESS.md).

## USB tethering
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

## USB input peripherals

Settings / USB / Input device (HID) disconnects the previous data session. The
device list appears only in HID mode. Choose Keyboard, Touchpad or Controller
to launch a native full-screen interface. Graphics tablet is explicitly not
implemented. Device settings contains the keyboard page button behavior,
touchpad sensitivity/acceleration/scroll/pinch and physical button behavior,
and controller button mappings (0 disabled, 1–16 HID button).

The existing system keyboard's layout and height preferences are reused.
Portrait keyboard is at the bottom, landscape uses the full area below the exit
header. The touchpad surface and controller are static during gestures. The
Home or Menu physical button exits on press; alternatively hold the muted back
control for 650 ms, starting inside it and remaining inside.

No keyboard data is accepted from scripts, no macro engine or autorun.

One fixed HID function is enumerated at a time, to stay within the MUSB
endpoint budget. Keyboard uses standard physical usages: the host layout must
match the reader layout; Unicode-only symbols without a physical mapping are
not transmitted. Touchpad sends relative mouse events, with two-finger scroll
and pinch represented by Ctrl+wheel (application support varies); not a Windows
Precision Touchpad.

Controller uses two digital axes and 16 generic buttons, not XInput/Xbox
emulation. It supports two simultaneous contacts, matching the ELAN driver's
hardware limit.

The existing privileged USB controller serializes gadget operations. An
on-demand session lease owns the function and authorizes the reader's temporary
HID character node. The UI is unprivileged; the root helper does not accept
commands through the lease pipe. EOF restores the idle HID selection, including
after GUI termination. Other USB modes require the session to be closed first.

Fresh images default to authenticated ACM (Console); the saved USB default
can be changed. Selecting HID does not automatically start its input UI. Recovery
gadget unchanged. On loss of focus, disconnect, or exit the UI stops, attempts
neutral reports and closes the lease. Physical power behavior stays
system-owned.

The build checks the actual pinned keyboard adapter, descriptor generator,
compiled settings schema and UI self-test. Physical MUSB enumeration,
two-touch gestures, button routing, hot-unplug, sleep/lock and host
compatibility still require on-device qualification.

The full-screen surface intentionally hides the regular desktop panels, avoiding accidental navigation and making room for the controller and keyboard. A muted back control and physical Home/Menu provide exit. The gesture classifier waits for both sequential contact updates before choosing scroll versus pinch.

The USB selector uses native radio controls and a compact conditional device list; only work areas too short for that layout use the general paginated form. Controller controls occupy the lower part of the portrait screen and the available landscape area. Real X11 layout checks run without opening any HID node or USB session, in both orientations, and check bounds, disjoint hit targets and the exit capture rule.

#### Optional touchpad trace diagnostics

From the reader's normal graphical session, explicitly launch
`/usr/libexec/pb626/hid-ui --record-pad /path/to/new-trace.txt` instead of
starting another HID UI. This uses the ordinary touchpad session lease and
preferences. Only touchpad contact coordinates, X timestamps, event source,
pacing ticks and physical button actions are recorded; no keyboard events, USB
payloads or other application data. The file is created with mode 0600 and is
never overwritten.

Recording ends after 20,000 records, on resize, or when the session exits.
Recording can perturb timing and should only be used for diagnosis; regular
operation does not open a trace file.

`hid-ui --replay-pad /path/to/trace.txt` reads that versioned text trace and
prints the generated HID reports in hexadecimal, with no X display, USB access,
privileges, preferences or actual mouse/keyboard action. It preserves the
recorded event and tick order, not wall-clock delays. It does not model USB
backpressure; the existing busy-endpoint self-test covers that separately.
Initial and final neutral reports from the USB session are not included.

Keep traces private unless deliberately sharing them for analysis.
