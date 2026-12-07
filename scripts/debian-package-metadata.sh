#!/usr/bin/env bash
# Produce Debian metadata from the package tree, never from the installed root.
set -Eeuo pipefail
dir=${1:?package directory required}
scope=${2:?usr or all}
test "$#" -eq 2
cd "$dir"
test -d DEBIAN
case "$scope" in
    usr)
        # Project packages treat all regular etc files as conffiles.
        if [ -d etc ]; then
            find etc -type f -printf '/%p\n' | LC_ALL=C sort > DEBIAN/conffiles
        fi
        find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 -r md5sum > DEBIAN/md5sums
        ;;
    all)
        # Repacked upstream packages retain their existing conffiles policy.
        find . -path ./DEBIAN -prune -o -type f -printf '%P\0' |
            LC_ALL=C sort -z | xargs -0 -r md5sum > DEBIAN/md5sums
        ;;
    *) exit 2 ;;
esac
test -s DEBIAN/md5sums
