#!/bin/bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash display/pb626-rdp-profile render 192.168.1.42 ink-subdvice >"$tmp/first"
bash display/pb626-rdp-profile render 192.168.1.42 reader-book >"$tmp/second"
for file in "$tmp/first" "$tmp/second"; do
    test "$(grep -c '^\[' "$file")" -eq 4
    test "$(grep -c '^name=' "$file")" -eq 1
    grep -Fxq '[pb626-session]' "$file"
    grep -Fxq 'autorun=pb626-session' "$file"
    grep -Fxq 'security_layer=tls' "$file"
    grep -Fxq 'port=tcp://192.168.1.42:3389' "$file"
    grep -Fxq 'ip=127.0.0.1' "$file"
    grep -Fxq 'port=5900' "$file"
    grep -Fxq 'drdynvc=true' "$file"
done
grep -Fxq 'name=ink-subdvice' "$tmp/first"
grep -Fxq 'name=reader-book' "$tmp/second"
diff -u <(grep -v '^name=' "$tmp/first") <(grep -v '^name=' "$tmp/second")
for invalid in '-bad' 'bad-' 'bad name' $'bad\n[evil]' 'bad=profile'; do
    if bash display/pb626-rdp-profile render 192.168.1.42 "$invalid" >"$tmp/bad"; then exit 1; fi
done
if bash display/pb626-rdp-profile render 999.1.1.1 good >"$tmp/bad"; then exit 1; fi
grep -Fq -- '-xrandr newfbsize' display/pb626-rdp
grep -Fxq 'KillMode=control-group' boot/debian/rootfs/usr/lib/systemd/system/pb626-rdp.service
echo 'RDP single profile, hostname label, TLS, private transport and shared lifecycle contract: OK'
