#!/bin/bash
# Exercise the production authority generator against a real X server.
# The stale FamilyLocal record models a hostname change without modifying
# the runner's hostname or weakening X11 authentication.
set -euo pipefail
umask 077
work=$(mktemp -d)
server=
cleanup() {
    if [ -n "$server" ]; then kill "$server" 2>/dev/null || :; wait "$server" 2>/dev/null || :; fi
    rm -rf "$work"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
# The production display number is :0. Run in the isolated headless CI job.
test ! -e /tmp/.X0-lock
test ! -e /tmp/.X11-unix/X0
# Source only the production function, not the hardware launcher.
sed -n '/^create_xauthority() {$/,/^}$/p' display/pb626-desktop >"$work/authority.sh"
. "$work/authority.sh"
export DISPLAY=:0 XAUTHORITY="$work/Xauthority"
create_xauthority
test "$(stat -c %a "$XAUTHORITY")" = 600
records=$(xauth -f "$XAUTHORITY" nlist)
test "$(printf '%s\n' "$records" | wc -l)" -eq 1
[[ "$records" == ffff\ * ]]
# Xorg uses this exact file; do not start with an unrelated test cookie.
Xvfb :0 -screen 0 100x100x16 -nolisten tcp -noreset -auth "$XAUTHORITY" >"$work/xvfb.log" 2>&1 &
server=$!
ready=0
for ((i=0;i<40;i++)); do
    kill -0 "$server"
    if xdpyinfo >/dev/null 2>&1; then ready=1; break; fi
    sleep .1
done
test "$ready" -eq 1
# A stale hostname entry contains the identical cookie, but Xlib won't
# select it for this host. This reproduces the reported failure.
cookie=$(xauth -f "$XAUTHORITY" list | awk 'NR==1 {print $3}')
test "${#cookie}" -eq 32
stale=pb626-stale-host
if [ "$(hostname)" = "$stale" ]; then stale=pb626-other-host; fi
: >"$work/stale"
xauth -q -f "$work/stale" add "$stale/unix:0" MIT-MAGIC-COOKIE-1 "$cookie"
if XAUTHORITY="$work/stale" xdpyinfo >/dev/null 2>&1; then
    echo 'Stale FamilyLocal record unexpectedly authenticated' >&2; exit 1
fi
# The production record is independent of host name.
xdpyinfo >/dev/null
: >"$work/empty"
if XAUTHORITY="$work/empty" xdpyinfo >/dev/null 2>&1; then
    echo 'Unauthenticated X11 access unexpectedly accepted' >&2; exit 1
fi
: >"$work/wrong"
wrong=00000000000000000000000000000000
if [ "$wrong" = "$cookie" ]; then wrong=11111111111111111111111111111111; fi
printf 'ffff 0000  0001 30 0012 4d49542d4d414749432d434f4f4b49452d31 0010 %s\n' "$wrong" |
    xauth -q -f "$work/wrong" nmerge -
if XAUTHORITY="$work/wrong" xdpyinfo >/dev/null 2>&1; then
    echo 'Invalid cookie unexpectedly accepted' >&2; exit 1
fi
# A new session must not preserve stale credentials.
create_xauthority
new_cookie=$(xauth -f "$XAUTHORITY" list | awk 'NR==1 {print $3}')
test "$new_cookie" != "$cookie"
test "$(xauth -f "$XAUTHORITY" nlist | wc -l)" -eq 1
echo 'X11 authority: hostname-independent cookie, stale host rejection, missing/wrong cookie rejection, fresh session credential OK'
