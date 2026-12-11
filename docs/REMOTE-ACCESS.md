# Remote access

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
