#!/bin/bash
# Actual Debian OpenSSH settings and encrypted export in disposable container.
set -euo pipefail
[[ -f /.dockerenv && $(id -u) == 0 ]] || exit 2
tmp=$(mktemp -d /root/pb626-policy-test.XXXXXX)
trap 'rm -rf "$tmp"; userdel -r reader >/dev/null 2>&1 || :' EXIT
install -d -m 0755 /run/lock /run/sshd
install -m 600 boot/native/sshd_config /etc/ssh/sshd_config
install -m 644 boot/native/pb626-ssh-policy.conf /etc/ssh/pb626-policy.conf
useradd -m -U -s /bin/bash reader
usermod -p "$(openssl passwd -6 "$(openssl rand -hex 32)")" reader
helper=display/pb626-ssh-policy
bash "$helper" read | grep -Fx $'password\t1'
ssh-keygen -q -t ed25519 -N '' -f "$tmp/import"
bash "$helper" key-set root add none "$(cat "$tmp/import.pub")"
bash "$helper" keys root | grep -E '^key[[:space:]][0-9a-f]{64}[[:space:]]SHA256:'
printf '%s\n' 'SyntheticTestPassphrase123' | bash "$helper" key-set reader generate none ''
private=$(find /home/reader/SSH-exports -maxdepth 1 -type f -name '*.key' -print -quit)
test -n "$private"
test "$(stat -c %a "$private")" = 600
test "$(stat -c %U "$private")" = reader
if ssh-keygen -y -P '' -f "$private" >/dev/null 2>&1; then exit 1;fi
ssh-keygen -y -P 'SyntheticTestPassphrase123' -f "$private" | awk '{print $1,$2}' >"$tmp/export.pub"
grep -Fq "$(cat "$tmp/export.pub")" /var/lib/pb626/ssh-keys/reader
bash "$helper" set 0 0 15
ssh-keygen -q -t ed25519 -N '' -f "$tmp/host"
sshd -T -h "$tmp/host" >"$tmp/effective"
grep -Fx 'passwordauthentication no' "$tmp/effective"
grep -Fx 'permitrootlogin no' "$tmp/effective"
grep -F 'channeltimeout global=15m' "$tmp/effective" || grep -F 'channeltimeout global=900' "$tmp/effective"
if bash "$helper" user-set reader 0; then exit 1;fi
id=$(bash "$helper" keys reader | awk -F '\t' '$1=="key"{print $2}')
if bash "$helper" key-set reader remove "$id" ''; then exit 1;fi
bash "$helper" set 1 1 off
bash "$helper" key-set reader remove "$id" ''
test ! -s /var/lib/pb626/ssh-keys/reader
rm -rf /var/lib/pb626/ssh-keys
echo 'SSH policy: effective sshd settings, key import, encrypted export, lockout prevention and removal: OK'
