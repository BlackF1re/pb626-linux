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
| RDP | TLS, shared desktop on the associated IPv4 WLAN; user reader, screen PIN or separate password |
| Both | Optional disconnect-on-lock, manual stop/disconnect |

Compare the RDP TLS fingerprint in `/run/pb626-rdp/fingerprint` on a trusted
local console before authenticating. RDP requires a numeric screen PIN or a
separate password.

Quick-access shutter entries optionally grant only the currently associated
WLAN, including open WLAN for RDP. Grants clear on stop, sleep or association
change. Normal auto-start retains saved-network restrictions.

## Security and resource settings

- SSH keys: managed Ed25519 public keys are separate from existing authorized_keys.
  Exported private keys require a passphrase; copy from Internal storage /
  SSH-exports, verify, then delete the export on the reader.
- Optional independent Fail2ban jails: 15-minute failure window, 1–20
  failures, 15-minute to permanent bans. RDP denies login if an enabled jail
  is unavailable; the disabled jail uses a five-attempt fallback.
- SSH timeout tracks channel inactivity. RDP input-idle is off or
  15/30/60 minutes; view-only sessions also expire if enabled.
- RDP offers update presets of 200/100/40 ms. Configure the E Ink mode separately.

## Sessions and logs

Review active connections and access history in Remote access.
Disconnect all preserves service requests and saved permissions. Lock policy
pauses transport while retaining local authentication.

## USB tethering
Connect the reader to Wi-Fi first. In Settings > Network choose
Start USB sharing, or as root run systemctl start pb626-usb-tether.
The gadget changes from ACM-only to RNDIS + ACM (brief disconnect).
The host should obtain IPv4 via DHCP, gateway/DNS 192.168.77.1.

Linux RNDIS hosts normally need no setup. Windows may require the built-in
RNDIS driver and re-enumeration.

No IPv6 sharing, no automatic boot start. Do not expose the USB
port to untrusted machines while sharing. Only DHCP and DNS are
allowed into the device from the USB peer; ACM still requires login.

If Wi-Fi changes interface, stop and start sharing. Sharing inhibits ordinary
suspend. Switching modes interrupts serial connections; use the touchscreen or
`systemctl --no-block` for start/stop over ACM. Stopping Wi-Fi or USB stops sharing.

```sh
systemctl status pb626-usb-tether
journalctl -u pb626-usb-tether -b
ip -4 address show dev pb626usb0
systemctl --no-block stop pb626-usb-tether
```

If startup fails, check the service log; the service attempts to restore ACM.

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

HID supports manual input and one function at a time. Keyboard sends physical usages; match host and reader
layouts. Unicode-only symbols without physical mappings are omitted. Touchpad sends relative mouse events, two-finger scrolling and Ctrl+wheel pinch (application
support varies). Controller provides two digital axes, 16 generic buttons and
up to two simultaneous contacts. Windows Precision Touchpad and XInput are unsupported.

Fresh images default to authenticated ACM (Console). Change the saved default
in Settings. Launch the input UI manually after selecting HID. Loss of focus,
disconnect or exit stops input.
Full-screen mode hides panels.

For gesture troubleshooting, see [touchpad trace diagnostics](../developer/CONNECTIVITY.md#touchpad-trace-diagnostics).
