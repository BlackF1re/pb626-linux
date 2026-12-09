#!/bin/bash
# Disposable Debian integration container, real OpenSSH without PAM/logind.
set -euo pipefail
[[ -f /.dockerenv && $(id -u) == 0 ]] || exit 2
tmp=$(mktemp -d /root/pb626-ssh-test.XXXXXX)
server= a= b=
cleanup(){
    rc=$?;trap - EXIT
    for pid in "$a" "$b" "$server"; do
        [[ -z "$pid" ]] || kill "$pid" 2>/dev/null || :
    done
    if [[ $rc != 0 ]]; then
        cat "$tmp/sshd.log" >&2 || :
        ss -Htnp state established '( sport = :22 )' >&2 || :
        ps -eo pid,comm,args | grep '[s]shd' >&2 || :
    fi
    rm -rf "$tmp"
    exit "$rc"
}
trap cleanup EXIT
install -d -m 0755 /run/sshd /run/lock /usr/libexec/pb626 /var/lib/pb626
touch /run/pb626-normal-boot
gcc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror display/pb626-ssh-disconnect.c -o /usr/libexec/pb626/ssh-disconnect
# Root account is test-only; set an unusable random password hash so
# OpenSSH's non-PAM account check allows the ephemeral public key.
usermod -p "$(openssl passwd -6 "$(openssl rand -hex 32)")" root
ssh-keygen -q -t ed25519 -N '' -f "$tmp/host"
ssh-keygen -q -t ed25519 -N '' -f "$tmp/client"
cat >"$tmp/sshd.conf" <<EOF
Port 22
ListenAddress 127.0.0.1
HostKey $tmp/host
AuthorizedKeysFile $tmp/client.pub
PermitRootLogin yes
PasswordAuthentication no
KbdInteractiveAuthentication no
UsePAM no
PidFile $tmp/sshd.pid
EOF
/usr/sbin/sshd -D -e -f "$tmp/sshd.conf" >"$tmp/sshd.log" 2>&1 &
server=$!
wait_for(){
    for ((i=0;i<100;i++)); do "$@" && return 0; sleep .1; done
    echo "Timed out: $*" >&2;return 1
}
list(){ bash display/pb626-remote sessions ssh; }
count(){ [[ $(list | wc -l) = "$1" ]]; }
listening(){ ss -Hltn 'sport = :22' | grep -q '127.0.0.1:22'; }
wait_for listening
count 0
opts=(-F /dev/null -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -i "$tmp/client" root@127.0.0.1)
ssh "${opts[@]}" 'sleep 120' >"$tmp/a.log" 2>&1 & a=$!
wait_for count 1
ssh "${opts[@]}" 'sleep 120' >"$tmp/b.log" 2>&1 & b=$!
wait_for count 2
list >"$tmp/list"
awk -F '\t' 'NF!=3||$1!~/^p[0-9]+t[0-9]+$/||$2!="root"{exit 1} END{if(NR!=2)exit 1}' "$tmp/list"
id=$(head -n1 "$tmp/list" | cut -f1)
bash display/pb626-remote disconnect ssh "$id"
wait_for count 1
if bash display/pb626-remote disconnect ssh "$id"; then exit 1; fi
kill -0 "$server"
id=$(list | cut -f1)
bash display/pb626-remote disconnect ssh "$id"
wait_for count 0
kill -0 "$server"
echo 'Real OpenSSH: two transports without PAM, individual disconnect, stale token rejected, listener preserved: OK'
