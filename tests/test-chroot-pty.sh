#!/bin/sh
# Native minimal chroot exercises the very same namespace launcher as ARM.
# A genuine PTY allocation is required for both devpts entry-point forms.
set -eu
[ "$(id -u)" = 0 ] || exit 2
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/dev/pts" "$root/proc" "$root/tmp"
for program in /bin/sh /usr/bin/script; do
    install -D -m 755 "$program" "$root$program"
    ldd "$program" | awk '$2=="=>" && $3 ~ /^\// {print $3} $1 ~ /^\// {print $1}' |
        while IFS= read -r lib; do install -D -m 755 "$lib" "$root$lib"; done
done
mknod -m 666 "$root/dev/null" c 1 3
cat >"$root/tmp/pb626-run-x11-test" <<'EOF'
#!/bin/sh
set -eu
test -r /proc/self/status
test -c /dev/pts/ptmx
test -z "${XDG_RUNTIME_DIR:-}"
test -z "${DBUS_SESSION_BUS_ADDRESS:-}"
SHELL=/bin/sh /usr/bin/script -qec 'test -t 0 && test -t 1 && printf "PTY OK\\n"' /dev/null </dev/null
EOF
chmod 755 "$root/tmp/pb626-run-x11-test"
for kind in node relative absolute missing; do
    rm -f "$root/dev/ptmx"
    case "$kind" in
        node) mknod -m 666 "$root/dev/ptmx" c 5 2 ;;
        relative) ln -s pts/ptmx "$root/dev/ptmx" ;;
        absolute) ln -s /dev/pts/ptmx "$root/dev/ptmx" ;;
    esac
    XDG_RUNTIME_DIR=/host-only DBUS_SESSION_BUS_ADDRESS=unix:path=/host-only \
        timeout 10 sh tests/run-chroot-x11-test.sh "$root" unused
    test ! -e "$root/dev/pts/ptmx"
    test ! -e "$root/proc/self"
done
echo 'Private chroot PTY allocation and teardown: OK'
