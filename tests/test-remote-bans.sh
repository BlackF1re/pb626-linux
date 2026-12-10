#!/bin/bash
set -euo pipefail
[[ -f /.dockerenv && $(id -u) == 0 ]] || exit 2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -a boot/debian/rootfs/etc/fail2ban/. /etc/fail2ban/
fail2ban-client -t
# Both production filters must recognize the corresponding authentication
# failures, not a successful login or a message with a spoofed suffix.
printf '%s\n' \
 '2026-12-09 12:00:00 pb626 pb626-rdp-auth[123]: Rejected reader from 192.0.2.10' \
 '2026-12-09 12:00:01 pb626 pb626-rdp-auth[124]: Accepted reader from 192.0.2.11' \
 '2026-12-09 12:00:02 pb626 pb626-rdp-auth[125]: Rejected reader from 192.0.2.12 extra' >"$tmp/rdp.log"
fail2ban-regex "$tmp/rdp.log" /etc/fail2ban/filter.d/pb626-rdp.conf >"$tmp/rdp.result"
cat "$tmp/rdp.result"
grep -Eq '1 matched' "$tmp/rdp.result"
printf '%s\n' \
 '2026-12-09 12:00:00 pb626 sshd-session[123]: Failed password for root from 192.0.2.10 port 54321 ssh2' \
 '2026-12-09 12:00:01 pb626 sshd-session[124]: Accepted password for root from 192.0.2.11 port 54322 ssh2' >"$tmp/ssh.log"
fail2ban-regex "$tmp/ssh.log" sshd >"$tmp/ssh.result"
cat "$tmp/ssh.result"
grep -Eq '1 matched' "$tmp/ssh.result"
echo 'Debian Fail2ban: configuration and both authentication filters validated'
