#!/bin/sh
# Never run the host board controller. Substitute a deterministic unprivileged
# fixture and verify exact dispatch, including rejection of malformed fields.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cat >"$tmp/ctl" <<'EOF'
#!/bin/sh
set -eu
case "$1" in
    usb-mode-status) echo MTP;;
    battery-status) echo '15 5';;
    led-status) echo heartbeat;;
    desktop-status) printf 'PB626_EPD_GRAY_PROFILE=photo\nPB626_EPD_GAMMA=1.2\nPB626_EPD_MIXED=1\n';;
    *) printf '%s\n' "$@" >"$TEST_LOG";;
esac
EOF
chmod +x "$tmp/ctl"
TEST_LOG=$tmp/log; export TEST_LOG
sed "s|^ctl=.*|ctl=$tmp/ctl|" display/pb626-settings-provider >"$tmp/provider"
run(){ sh "$tmp/provider" "$@"; }
tab=$(printf '\t')
mkdir "$tmp/bin"
cat >"$tmp/bin/systemctl" <<'EOF'
#!/bin/sh
case "$*" in
    'is-enabled ssh.service') printf '%s\n' "${TEST_SSH_SERVICE:-disabled}";;
    'is-enabled ssh.socket') printf '%s\n' "${TEST_SSH_SOCKET:-disabled}";;
    *) exit 2;;
esac
EOF
chmod +x "$tmp/bin/systemctl"
PATH="$tmp/bin:$PATH"; export PATH
TEST_SSH_SOCKET=enabled run settings-read pb626.ssh | grep -Fxq "value${tab}enabled${tab}1"
TEST_SSH_SERVICE=enabled run settings-read pb626.ssh | grep -Fxq "value${tab}enabled${tab}1"
run settings-read pb626.ssh | grep -Fxq "value${tab}enabled${tab}0"
run settings-read pb626.usb | grep -Fxq "value${tab}mode${tab}MTP"
test "$(run settings-read pb626.battery)" = "$(printf 'value\twarning\t15\nvalue\tcritical\t5')"
test "$(run settings-read pb626.led)" = "$(printf 'value\tmode\theartbeat')"
run settings-read pb626.eink >"$tmp/eink"
grep -Fxq "$(printf 'value\tgray\tphoto')" "$tmp/eink"
grep -Fxq "$(printf 'value\tgamma\t1.2')" "$tmp/eink"
grep -Fxq "$(printf 'value\trender\tmixed')" "$tmp/eink"
run settings-write pb626.usb mode Console
test "$(cat "$TEST_LOG")" = "$(printf 'usb-mode\nConsole')"
run settings-write pb626.battery warning 15 critical 5
test "$(cat "$TEST_LOG")" = "$(printf 'battery-settings\n15\n5')"
run settings-write pb626.eink gray photo depth 16 fast du tone srgb gamma 1.2 render mixed
test "$(cat "$TEST_LOG")" = "$(printf 'desktop-display\nphoto\n16\ndu\nsrgb\n1.2\n0\n1')"
run settings-write pb626.wifi-mode adapter wlan0 mode monitor
test "$(cat "$TEST_LOG")" = "$(printf 'wifi-mode\nwlan0\nmonitor')"
run settings-write pb626.touch power 1
test "$(cat "$TEST_LOG")" = "$(printf 'touch-set\n1')"
run settings-invoke pb626.eink restart
test "$(cat "$TEST_LOG")" = restart-desktop
rm "$TEST_LOG"
if run settings-write pb626.usb mode invalid ||
   run settings-write pb626.battery critical 5 warning 15 ||
   run settings-invoke pb626.eink unexpected ||
   run settings-read pb626.restart ||
   run settings-invoke pb626.restart restart ||
   run settings-read pb626.wifi-mode wrong wlan0 ||
   run settings-read unknown ||
   run settings-write pb626.touch power unknown ||
   run settings-write pb626.eink gray photo depth 16 fast du tone srgb gamma 1.2 render unknown; then
    echo 'Malformed request was accepted' >&2; exit 1
fi
test ! -e "$TEST_LOG"
# The hidden restart action belongs to the E Ink preferences, never a root page.
grep -Fxq "$(printf 'restart-after\trestart')" display/pb626-settings.tsv
if grep -q "$(printf '^page\tpb626.restart\t')" display/pb626-settings.tsv; then exit 1; fi
test "$(grep -c '^autosave$' display/pb626-settings.tsv)" -eq 8
echo 'Native settings provider: OK'
