#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Explicit, temporary operator test; not an application launcher or doas rule.
set -eu
[ "$(id -u)" = 0 ] || { echo "Run from the authenticated root USB console." >&2; exit 1; }
[ "$#" = 0 ] || { echo "No arguments accepted; enter the URL in the browser." >&2; exit 2; }
[ "$(dpkg --print-architecture)" = armhf ] || { echo "Expected native armhf." >&2; exit 1; }
[ -x /usr/bin/kaarne-web ] || { echo "Install the reviewed ARMhf package first." >&2; exit 1; }
[ -r /sys/fs/cgroup/cgroup.controllers ] || { echo "cgroup v2 required." >&2; exit 1; }
[ -r /run/pb626-desktop/Xauthority ] && [ -d /run/pb626-desktop/session ] || { echo "Start the normal desktop first." >&2; exit 1; }
if pgrep -u reader -x kaarne-web >/dev/null; then
    echo "Close the existing browser first (including any unscoped instance)." >&2
    exit 1
fi
# Use the real desktop's D-Bus session, not a second isolated bus.
# No shell evaluation or root execution of any environment value from reader.
pids=$(pgrep -u reader -x kaarne || :)
set -- $pids
[ "$#" = 1 ] || { echo "Expected exactly one active reader Kaarne process." >&2; exit 1; }
bus=$(tr '\000' '\n' < "/proc/$1/environ" | sed -n 's/^DBUS_SESSION_BUS_ADDRESS=//p' | head -n 1)
case "$bus" in unix:*) ;; *) echo "Desktop session bus unavailable." >&2; exit 1;; esac
lang=$(sed -n 's/^LANG=//p' /etc/locale.conf | head -n 1)
case "$lang" in C.UTF-8|en_US.UTF-8|ru_RU.UTF-8) ;; *) lang=C.UTF-8;; esac
# Fixed provisional bounds, not a qualified product policy. The separate
# scope also contains WebKit's subprocesses; keep the EPD scope separate.
# Drop privileges before the application or its environment is executed.
exec systemd-run --scope --quiet --collect --expand-environment=no \
    --unit=pb626-browser --slice=system.slice \
    --property=MemoryAccounting=yes --property=CPUAccounting=yes \
    --property=MemoryHigh=120M --property=MemoryMax=150M \
    --property=MemorySwapMax=32M --property=CPUWeight=50 \
    --property=OOMPolicy=kill \
    /usr/bin/setpriv --reuid=reader --regid=reader --init-groups \
    /usr/bin/env -i HOME=/home/reader USER=reader LOGNAME=reader \
    PATH=/usr/bin:/bin LANG="$lang" DISPLAY=:0 \
    XAUTHORITY=/run/pb626-desktop/Xauthority \
    XDG_RUNTIME_DIR=/run/pb626-desktop/session DBUS_SESSION_BUS_ADDRESS="$bus" \
    GDK_BACKEND=x11 MALLOC_ARENA_MAX=2 KAARNE_WEB_MEMORY_PROFILE=compact \
    /usr/bin/kaarne-web
