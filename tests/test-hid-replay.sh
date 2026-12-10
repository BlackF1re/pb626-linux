#!/bin/sh
# Replay normalized X11 events without a display, USB or privilege.
set -eu
ui=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/trace" <<'EOF'
PB626_PAD_TRACE 1 760 1024 100 0 4 1 1
touch 1000 1 0 1000 17 100 200
touch 1032 1 1 1032 17 130 200
tick 1033
tick 1034
tick 1042
tick 1050
tick 1058
touch 1070 1 2 1070 17 130 200
touch 1100 1 0 1100 17 100 100
touch 1101 2 0 1101 17 100 160
touch 1140 1 1 1140 17 100 125
tick 1142
touch 1151 2 1 1150 17 100 185
tick 1153
touch 1160 2 2 1160 17 100 185
touch 1170 1 2 1170 17 100 125
EOF
cat >"$tmp/expected" <<'EOF'
01 00 07 00 00 00
01 00 08 00 00 00
01 00 07 00 00 00
01 00 08 00 00 00
01 00 00 00 fe 00
EOF
env DISPLAY= "$ui" --replay-pad "$tmp/trace" >"$tmp/actual"
cmp "$tmp/expected" "$tmp/actual"
printf '%s\n' 'tick 1' >>"$tmp/trace"
if env DISPLAY= "$ui" --replay-pad "$tmp/trace" >/dev/null; then
    echo 'Non-monotonic trace unexpectedly accepted' >&2;exit 1
fi
echo 'HID trace replay: OK'
