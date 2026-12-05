#!/bin/sh
# Build/test only. xvfb-run owns Xauthority and server teardown. Wait for a
# successful authenticated X request before launching any client; -noreset
# prevents a server reset when a short-lived probe drops the last connection.
# The caller runs each test in its own network namespace: abstract UNIX sockets
# are otherwise shared between foreign-architecture chroots and the host.
set -eu
[ "$#" -gt 0 ] || exit 2
log=$(mktemp)
trap 'rm -f "$log"' EXIT
case ${PB626_TEST_SCREEN:-760x1024} in 760x1024|1024x760) screen=${PB626_TEST_SCREEN:-760x1024};; *) exit 2;; esac
case ${PB626_TEST_DEPTH:-16} in 16|24) depth=${PB626_TEST_DEPTH:-16};; *) exit 2;; esac
if xvfb-run -a -e "$log" -s "-screen 0 ${screen}x${depth} -nolisten tcp -noreset" \
    /bin/sh -ec '
        n=0
        until timeout 3 xset q >/dev/null 2>&1; do
            n=$((n+1))
            if [ "$n" -ge 20 ]; then
                echo "Xvfb never accepted authenticated X11 requests: DISPLAY=${DISPLAY:-unset}" >&2
                exit 1
            fi
            sleep 0.2
        done
        echo "Authenticated X11 server ready: $DISPLAY" >&2
        exec "$@"
    ' x11-test "$@"; then
    exit 0
else
    rc=$?
    echo "X11 test failed ($rc): $*" >&2
    cat "$log" >&2
    exit "$rc"
fi
