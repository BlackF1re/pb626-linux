#!/bin/bash
# Run only in the dedicated disposable Debian CI container. This test
# installs test-only PAM/lock settings in fixed production paths, with
# synthetic credentials. Never run this on the reader or a normal host.
set -euo pipefail
[[ -f /.dockerenv && $(id -u) == 0 && $# == 2 ]] || exit 2
binary=$(realpath "$1"); supervisor=$(realpath "$2")
tmp=$(mktemp -d)
declare -a pids=()
cleanup(){
    rc=$?
    trap - EXIT
    for pid in "${pids[@]}"; do kill -- "-$pid" 2>/dev/null || :; done
    if [[ $rc != 0 ]]; then
        cat /run/pb626-rdp/vnc/desktop.sock.session >&2 || :
        ss -Htnp state established '( sport = :3389 )' >&2 || :
        pid=$(awk '{print $1}' /run/pb626-rdp/vnc/desktop.sock.session 2>/dev/null || :)
        [[ -z "$pid" ]] || readlink "/proc/$pid/exe" >&2 || :
        for log in "$tmp"/*.log; do echo "--- $(basename "$log")"; tail -n 90 "$log"; done
    fi
    rm -rf "$tmp"
    exit "$rc"
}
trap cleanup EXIT
start(){
    local log=$1;shift
    setsid "$@" >"$tmp/$log.log" 2>&1 &
    pids+=("$!")
    last=$!
}
wait_for(){
    for ((i=0;i<100;i++)); do "$@" && return 0; sleep .2; done
    echo "Timed out: $*" >&2; return 1
}
state=/run/pb626-rdp
[[ ! -e "$state" ]]
useradd -m -U -s /bin/bash reader
install -d -m 0755 "$state" /usr/libexec/kaarne /usr/libexec/pb626
install -d -o root -g root -m 0700 "$state/auth"
install -d -o root -g xrdp -m 0750 "$state/gateway"
install -d -o reader -g xrdp -m 2750 "$state/vnc"
install -d -o root -g xrdp -m 0755 /run/xrdp
install -d -o root -g xrdp -m 0750 /var/lib/pb626-rdp
install -m 755 "$binary" /usr/libexec/kaarne/auth_kaarne
install -m 755 display/pb626-rdp-auth /usr/libexec/pb626/rdp-auth
install -m 644 display/pb626-rdp-pam.conf /etc/pam.d/xrdp-sesman
install -m 644 display/pb626-rdp-sesman.ini /etc/xrdp/sesman.ini
install -d -o reader -g reader -m 0700 /home/reader/.config/kaarne
# Same real Kaarne yescrypt fixture format as test-rdp-auth.sh.
cat >"$tmp/hash.c" <<'C'
#define _GNU_SOURCE
#include <crypt.h>
#include <stdio.h>
int main(void){
    char random[16]={0},salt[CRYPT_GENSALT_OUTPUT_SIZE];
    if(!crypt_gensalt_rn("$y$",0,random,sizeof random,salt,sizeof salt))return 1;
    char *hash=crypt("P:12345678",salt);
    if(!hash)return 1;
    puts(hash);return 0;
}
C
cc -Wall -Wextra -Werror "$tmp/hash.c" -lcrypt -o "$tmp/hash"
printf '3 0 3 3 0 0 1 1 %s 1 1 8\n' "$("$tmp/hash")" >/home/reader/.config/kaarne/lock.conf
chown reader:reader /home/reader/.config/kaarne/lock.conf
chmod 600 /home/reader/.config/kaarne/lock.conf
# Exercise the real PAM conversation, not a mock. Session creation must
# be denied even after successful authentication.
printf '12345678\n' | pamtester xrdp-sesman reader authenticate acct_mgmt
if printf '12345678\n' | pamtester xrdp-sesman reader authenticate acct_mgmt open_session; then
    echo 'Unexpected PAM desktop session' >&2; exit 1
fi
test "$(cat "$state/auth/failures")" = 0
install -d -m 1777 /tmp/.X11-unix
auth=/home/reader/.Xauthority
runuser -u reader -- touch "$auth"
runuser -u reader -- chmod 600 "$auth"
runuser -u reader -- xauth -f "$auth" add :87 MIT-MAGIC-COOKIE-1 "$(openssl rand -hex 16)"
start desktop runuser -u reader -- Xvfb :87 -screen 0 760x1024x16 -auth "$auth" -nolisten tcp
wait_for runuser -u reader -- env DISPLAY=:87 XAUTHORITY="$auth" xset q
start vnc runuser -u reader -- env DISPLAY=:87 XAUTHORITY="$auth" "$supervisor" "$state/vnc/desktop.sock" \
    /usr/bin/x11vnc -norc -display :87 -auth "$auth" -inetd -once -nopw -safer \
    -rfbversion 3.3 -xrandr newfbsize -noshm -noxrecord -nosel -noclipboard
wait_for test -S "$state/vnc/desktop.sock"
runuser -u xrdp -- test -w "$state/vnc/desktop.sock"
# Fresh self-signed test certificate; no production keys.
openssl req -x509 -newkey rsa:2048 -sha256 -nodes -days 1 -subj '/CN=rdp-ci' \
    -keyout /var/lib/pb626-rdp/key.pem -out /var/lib/pb626-rdp/cert.pem >"$tmp/cert.log" 2>&1
chown root:xrdp /var/lib/pb626-rdp/key.pem /var/lib/pb626-rdp/cert.pem
chmod 640 /var/lib/pb626-rdp/key.pem
chmod 644 /var/lib/pb626-rdp/cert.pem
bash display/pb626-rdp-profile render 127.0.0.1 rdp-ci >"$state/xrdp.ini"
chown root:xrdp "$state/xrdp.ini";chmod 640 "$state/xrdp.ini"
start sesman /usr/sbin/xrdp-sesman --nodaemon --config /etc/xrdp/sesman.ini
wait_for test -S "$state/gateway/sesman.sock"
runuser -u xrdp -- test -w "$state/gateway/sesman.sock"
# No arbitrary local UID can access either private socket.
for sock in "$state/vnc/desktop.sock" "$state/gateway/sesman.sock"; do
    runuser -u nobody -- python3 -c '
import socket,sys
s=socket.socket(socket.AF_UNIX)
try:s.connect(sys.argv[1])
except PermissionError:sys.exit(0)
else:sys.exit(1)
' "$sock"
done
start xrdp runuser -u xrdp -- /usr/sbin/xrdp --nodaemon --config "$state/xrdp.ini"
listen(){ ss -ltnH 'sport = :3389' | grep -Fq '127.0.0.1:3389'; }
wait_for listen
start client-display Xvfb :88 -screen 0 1024x1200x24 -nolisten tcp -ac
wait_for env DISPLAY=:88 xset q
# The test client sends synthetic credentials via standard RDP login.
client(){
    local label=$1 pin=$2
    start "$label" env DISPLAY=:88 xfreerdp3 /v:127.0.0.1 /u:reader "/p:$pin" \
        /sec:tls /cert:ignore /size:760x1024 /bpp:16 /log-level:WARN
}
counter(){ [[ $(cat "$state/auth/failures" 2>/dev/null || :) = "$1" ]]; }
attached(){ grep -Fq 'RDP VNC: private gateway transport attached' "$tmp/vnc.log"; }
client wrong 12345679
wrong=$last
wait_for counter 1
sleep .5
if attached; then echo 'Wrong PIN reached VNC' >&2;exit 1;fi
kill -- "-$wrong" 2>/dev/null || :
client correct 12345678
correct=$last
wait_for counter 0
wait_for attached
# Actual authenticated TCP peer must be resolved from the private VNC attachment.
rdp_inventory=$(sed -n '/^rdp_sessions(){/,/^}/p' display/pb626-remote)
wait_for bash -c "$rdp_inventory; rdp_sessions | grep -E 'rdp[[:space:]]reader[[:space:]]127\\.0\\.0\\.1:[0-9]+'"
wait_for grep -Fq 'Client Protocol Version 3.3' "$tmp/vnc.log"
read -r peer_pid started <"$state/vnc/desktop.sock.session"
bash display/pb626-rdp-audit open "$peer_pid" "$started"
grep -Eq "^$peer_pid $started 127\\.0\\.0\\.1:[0-9]+$" "$state/audit-session"
[[ -z $(ss -ltnH 'sport = :5900') ]]
kill -- "-$correct" 2>/dev/null || :
bash display/pb626-rdp-audit close "$peer_pid" "$started" client
test ! -e "$state/audit-session"
# Count failures across distinct PAM conversations and reject even a
# correct PIN once the root-owned counter has blocked the service.
for i in 1 2 3 4 5; do
    if printf '12345679\n' | pamtester xrdp-sesman reader authenticate; then exit 1;fi
    counter "$i"
done
test -f "$state/auth/blocked"
if printf '12345678\n' | pamtester xrdp-sesman reader authenticate; then exit 1;fi
test "$(grep -Fc 'RDP VNC: private gateway transport attached' "$tmp/vnc.log")" = 1
echo 'XRDP TLS gateway: real wrong PIN denied, correct PIN reaches private RFB, session creation denied, five-attempt block, no VNC TCP listener: OK'
# Independent credential mode uses the same production PAM stack.
install -d -m 0700 /var/lib/pb626/remote-policy
gcc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror display/pb626-rdp-password.c -lcrypt -o /usr/libexec/pb626/rdp-password
printf '%s\n' 'SyntheticRdpPassword123' | /usr/libexec/pb626/rdp-password set
test "$(stat -c %a /var/lib/pb626/remote-policy/rdp-password)" = 600
grep -q '^\$y\$' /var/lib/pb626/remote-policy/rdp-password
if grep -q 'SyntheticRdpPassword123' /var/lib/pb626/remote-policy/rdp-password;then exit 1;fi
rm -f "$state/auth/blocked" "$state/auth/failures"
printf '%s\n' 'SyntheticRdpPassword123' | pamtester xrdp-sesman reader authenticate acct_mgmt
if printf '12345678\n' | pamtester xrdp-sesman reader authenticate;then exit 1;fi
/usr/libexec/pb626/rdp-password clear
printf '12345678\n' | pamtester xrdp-sesman reader authenticate acct_mgmt
echo 'RDP separate yescrypt password and screen-PIN fallback: OK'
