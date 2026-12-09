#!/bin/bash
# Actual Fail2ban+nftables enforcement in an isolated network namespace.
set -euo pipefail
[[ $(id -u) == 0 && -f /.dockerenv ]] || exit 2
tmp=$(mktemp -d /tmp/pb626-ban.XXXXXX)
client(){ fail2ban-client -c "$tmp/conf" -s "$tmp/socket" -p "$tmp/pid" "$@"; }
server=
cleanup(){
    rc=$?;trap - EXIT
    if [[ $rc != 0 ]];then cat "$tmp/f2b.log" >&2 || :;nft list ruleset >&2 || :;fi
    client stop >/dev/null 2>&1 || :
    [[ -z "$server" ]] || kill "$server" 2>/dev/null || :
    rm -rf "$tmp";exit "$rc"
}
trap cleanup EXIT
ip link set lo up
cp -a /etc/fail2ban "$tmp/conf"
# Test the same filters and port-specific nft action. Poll a private
# synthetic file because the disposable container has no running journald.
cat >"$tmp/conf/fail2ban.local" <<EOF
[Definition]
logtarget = $tmp/f2b.log
dbfile = $tmp/bans.sqlite3
dbpurgeage = 315360000
EOF
cat >"$tmp/conf/jail.d/zz-ci.local" <<EOF
[DEFAULT]
backend = polling
findtime = 900
maxretry = 2
bantime = -1
ignoreip =
ignoreself = false
usedns = no
banaction = nftables-multiport
[sshd]
enabled = true
backend = polling
logpath = $tmp/ssh.log
port = 22
[pb626-rdp]
enabled = true
backend = polling
logpath = $tmp/rdp.log
port = 3389
EOF
touch "$tmp/ssh.log" "$tmp/rdp.log"
python3 - <<'PY' &
import socket,select
listeners=[]
for port in (22,3389):
    s=socket.socket();s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    s.bind(("127.0.0.1",port));s.listen();listeners.append(s)
while True:
    for s in select.select(listeners,[],[])[0]:
        c,_=s.accept();c.close()
PY
server=$!
wait_for(){ for ((i=0;i<80;i++));do "$@" && return 0;sleep .2;done;return 1; }
connect(){
    python3 - "$1" "$2" <<'PY'
import socket,sys
s=socket.socket();s.settimeout(.5);s.bind((sys.argv[1],0))
try:s.connect(("127.0.0.1",int(sys.argv[2])))
except OSError:sys.exit(1)
PY
}
wait_for connect 127.0.0.2 22
wait_for connect 127.0.0.2 3389
client -x start
wait_for client status sshd
wait_for client status pb626-rdp
for i in 1 2; do
    printf '%s test sshd-session[321]: Failed password for root from 127.0.0.2 port 5432%s ssh2\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$i" >>"$tmp/ssh.log"
    printf '%s test pb626-rdp-auth[322]: Rejected reader from 127.0.0.3\n' "$(date '+%Y-%m-%d %H:%M:%S')" >>"$tmp/rdp.log"
done
banned(){ client get "$1" banip | tr ' ' '\n' | grep -Fx "$2" >/dev/null; }
wait_for banned sshd 127.0.0.2
wait_for banned pb626-rdp 127.0.0.3
if connect 127.0.0.2 22 || connect 127.0.0.3 3389;then exit 1;fi
connect 127.0.0.2 3389
connect 127.0.0.3 22
connect 127.0.0.4 22
connect 127.0.0.4 3389
client stop
client -x start
wait_for banned sshd 127.0.0.2
wait_for banned pb626-rdp 127.0.0.3
if connect 127.0.0.2 22 || connect 127.0.0.3 3389;then exit 1;fi
client set sshd unbanip 127.0.0.2
wait_for connect 127.0.0.2 22
if connect 127.0.0.3 3389;then exit 1;fi
client set pb626-rdp unbanip 127.0.0.3
wait_for connect 127.0.0.3 3389
echo 'Real Fail2ban: independent nft packet drops, permanent bans restored on restart, single-IP unban: OK'
