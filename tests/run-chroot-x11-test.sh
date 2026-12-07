#!/bin/sh
# Build-only. Each foreign-architecture test gets private X11 abstract
# sockets, PID/procfs and PTYs. Never bind the host's live /dev/pts.
set -eu
[ "$#" -ge 2 ] || exit 2
root=$(realpath "$1"); shift
[ "$root" != / ] && [ -d "$root/dev" ] && [ -d "$root/proc" ] || exit 2
[ ! -L "$root/dev" ] && [ ! -L "$root/proc" ] || exit 2
exec unshare --mount --propagation private --net --pid --fork --kill-child \
    --mount-proc="$root/proc" -- sh -eu -c '
    root=$1; shift
    [ ! -L "$root/dev/pts" ] || exit 2
    mkdir -p "$root/dev/pts"
    mount -t devpts -o newinstance,ptmxmode=0666,mode=0620,gid=5 devpts "$root/dev/pts"
    # mmdebstrap may create either a legacy character node or a symlink.
    # Do not follow an absolute chroot symlink in the host namespace.
    if [ -L "$root/dev/ptmx" ]; then
        case "$(readlink "$root/dev/ptmx")" in
            /dev/pts/ptmx|pts/ptmx) ;;
            *) echo "Unexpected chroot /dev/ptmx symlink" >&2; exit 2 ;;
        esac
    elif [ -c "$root/dev/ptmx" ]; then
        mount --bind "$root/dev/pts/ptmx" "$root/dev/ptmx"
    elif [ ! -e "$root/dev/ptmx" ]; then
        ln -s pts/ptmx "$root/dev/ptmx"
    else
        echo "Unexpected chroot /dev/ptmx" >&2; exit 2
    fi
    # Inherited host runtime paths do not exist inside the chroot.
    unset XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS
    exec chroot "$root" /tmp/pb626-run-x11-test "$@"
' pb626-chroot-x11 "$root" "$@"
