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
    grep -Fxq 'port=/run/pb626-rdp/vnc/desktop.sock' "$file"
    grep -Fxq 'username=reader' "$file"
    grep -Fxq 'password=ask' "$file"
    grep -Fxq 'pamusername=same' "$file"
    grep -Fxq 'pampassword=same' "$file"
    ! grep -Eq '^(port=5900|password=na|ip=127\.0\.0\.1)
    grep -Fxq 'drdynvc=true' "$file"
done
grep -Fxq 'name=ink-subdvice' "$tmp/first"
grep -Fxq 'name=reader-book' "$tmp/second"
diff -u <(grep -Ev '^(name|ls_title)=' "$tmp/first") <(grep -Ev '^(name|ls_title)=' "$tmp/second")
for invalid in '-bad' 'bad-' 'bad name' $'bad\n[evil]' 'bad=profile'; do
    if bash display/pb626-rdp-profile render 192.168.1.42 "$invalid" >"$tmp/bad"; then exit 1; fi
done
if bash display/pb626-rdp-profile render 999.1.1.1 good >"$tmp/bad"; then exit 1; fi
grep -Fq -- '-xrandr newfbsize' display/pb626-rdp
grep -Fxq 'KillMode=control-group' boot/debian/rootfs/usr/lib/systemd/system/pb626-rdp.service
grep -Fq -- '-inetd -once -nopw' display/pb626-rdp
if grep -Eq -- '(-unixpw|-rfbport 5900)' display/pb626-rdp; then exit 1; fi
grep -Fxq 'session requisite pam_deny.so' display/pb626-rdp-pam.conf
grep -Fxq 'ListenPort=/run/pb626-rdp/gateway/sesman.sock' display/pb626-rdp-sesman.ini
grep -Fxq 'BindReadOnlyPaths=/usr/libexec/pb626/rdp-pam.conf:/etc/pam.d/xrdp-sesman' boot/debian/rootfs/usr/lib/systemd/system/pb626-rdp.service
grep -Fxq 'BindReadOnlyPaths=/usr/libexec/pb626/rdp-sesman.ini:/etc/xrdp/sesman.ini' boot/debian/rootfs/usr/lib/systemd/system/pb626-rdp.service
echo 'RDP single profile, hostname label, TLS, PAM gateway, private transport and shared lifecycle contract: OK'

# Exercise the same subnet selector as the production preflight, without
# network changes or privileges. Reproduce the iwd DHCP route without src.
check_subnet() {
    local cidr=$1 expected=$2 routes=$3 actual
    actual=$(printf '%s\n' "$routes" | bash display/pb626-rdp --check-subnet "$cidr")
    test "$actual" = "$expected"
}
reject_subnet() {
    if printf '%s\n' "$2" | bash display/pb626-rdp --check-subnet "$1" >"$tmp/bad"; then
        echo "Unexpected subnet acceptance: $1 / $2" >&2
        exit 1
    fi
}
check_subnet 192.168.2.185/24 192.168.2.0/24 '192.168.2.0/24 dev wlan0 proto dhcp scope link metric 302'
check_subnet 192.168.2.185/24 192.168.2.0/24 '192.168.2.0/24 dev wlan0 proto kernel scope link src 192.168.2.185'
check_subnet 172.16.7.201/23 172.16.6.0/23 '172.16.6.0/23 dev wlan0 proto dhcp scope link'
check_subnet 192.168.2.185/25 192.168.2.128/25 $'192.168.2.0/24 dev wlan0 scope link\n192.168.2.128/25 dev wlan0 scope link'
check_subnet 192.168.2.185/32 192.168.2.185/32 '192.168.2.185 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 ''
reject_subnet 192.168.2.185/24 '192.168.0.0/16 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 via 192.168.2.1 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 dev wlan0 scope link src 192.168.2.123'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 dev wlan0 scope link linkdown'
reject_subnet 192.168.2.185/24 $'192.168.2.0/24 dev wlan0 scope link metric 1\n192.168.2.0/24 dev wlan0 scope link metric 2'
reject_subnet 192.168.2.185/0 '0.0.0.0/0 dev wlan0 scope link'
reject_subnet 192.168.2.999/24 '192.168.2.0/24 dev wlan0 scope link'
reject_subnet 192.168.2.185/33 '192.168.2.0/24 dev wlan0 scope link'
echo 'RDP DHCP/static on-link subnet selection and fail-closed route checks: OK'

# Real iproute2 regression, opt-in from CI in a fresh private network namespace.
if [[ ${1:-} == --netns ]]; then
    ip link set lo up
    ip -4 addr add 192.0.2.185/24 dev lo noprefixroute
    ip -4 route add 192.0.2.0/24 dev lo proto dhcp scope link metric 302
    test "$(bash display/pb626-rdp --check-interface lo 192.0.2.185/24)" = 192.0.2.0/24
    ip -4 route del 192.0.2.0/24 dev lo
    if bash display/pb626-rdp --check-interface lo 192.0.2.185/24; then exit 1; fi
    echo 'RDP actual iproute2 DHCP route selection in private namespace: OK'
fi
 "$file"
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

# Exercise the same subnet selector as the production preflight, without
# network changes or privileges. Reproduce the iwd DHCP route without src.
check_subnet() {
    local cidr=$1 expected=$2 routes=$3 actual
    actual=$(printf '%s\n' "$routes" | bash display/pb626-rdp --check-subnet "$cidr")
    test "$actual" = "$expected"
}
reject_subnet() {
    if printf '%s\n' "$2" | bash display/pb626-rdp --check-subnet "$1" >"$tmp/bad"; then
        echo "Unexpected subnet acceptance: $1 / $2" >&2
        exit 1
    fi
}
check_subnet 192.168.2.185/24 192.168.2.0/24 '192.168.2.0/24 dev wlan0 proto dhcp scope link metric 302'
check_subnet 192.168.2.185/24 192.168.2.0/24 '192.168.2.0/24 dev wlan0 proto kernel scope link src 192.168.2.185'
check_subnet 172.16.7.201/23 172.16.6.0/23 '172.16.6.0/23 dev wlan0 proto dhcp scope link'
check_subnet 192.168.2.185/25 192.168.2.128/25 $'192.168.2.0/24 dev wlan0 scope link\n192.168.2.128/25 dev wlan0 scope link'
check_subnet 192.168.2.185/32 192.168.2.185/32 '192.168.2.185 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 ''
reject_subnet 192.168.2.185/24 '192.168.0.0/16 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 via 192.168.2.1 dev wlan0 scope link'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 dev wlan0 scope link src 192.168.2.123'
reject_subnet 192.168.2.185/24 '192.168.2.0/24 dev wlan0 scope link linkdown'
reject_subnet 192.168.2.185/24 $'192.168.2.0/24 dev wlan0 scope link metric 1\n192.168.2.0/24 dev wlan0 scope link metric 2'
reject_subnet 192.168.2.185/0 '0.0.0.0/0 dev wlan0 scope link'
reject_subnet 192.168.2.999/24 '192.168.2.0/24 dev wlan0 scope link'
reject_subnet 192.168.2.185/33 '192.168.2.0/24 dev wlan0 scope link'
echo 'RDP DHCP/static on-link subnet selection and fail-closed route checks: OK'

# Real iproute2 regression, opt-in from CI in a fresh private network namespace.
if [[ ${1:-} == --netns ]]; then
    ip link set lo up
    ip -4 addr add 192.0.2.185/24 dev lo noprefixroute
    ip -4 route add 192.0.2.0/24 dev lo proto dhcp scope link metric 302
    test "$(bash display/pb626-rdp --check-interface lo 192.0.2.185/24)" = 192.0.2.0/24
    ip -4 route del 192.0.2.0/24 dev lo
    if bash display/pb626-rdp --check-interface lo 192.0.2.185/24; then exit 1; fi
    echo 'RDP actual iproute2 DHCP route selection in private namespace: OK'
fi
