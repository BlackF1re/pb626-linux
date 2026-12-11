#!/usr/bin/env bash
set -Eeuo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp"/{DEBIAN,etc,usr/bin,usr/share/doc}
printf 'exec\n' >"$tmp/usr/bin/a"
printf 'doc\n' >"$tmp/usr/share/doc/a b"
printf 'policy\n' >"$tmp/etc/local.conf"
printf 'control\n' >"$tmp/DEBIAN/control"
ln -s a "$tmp/usr/bin/link"
ln -s /dev/null "$tmp/etc/masked"
bash scripts/build/debian-package-metadata.sh "$tmp" usr
printf '/etc/local.conf\n' | diff -u - "$tmp/DEBIAN/conffiles"
(cd "$tmp" && md5sum usr/bin/a 'usr/share/doc/a b') | diff -u - "$tmp/DEBIAN/md5sums"
(cd "$tmp" && md5sum -c DEBIAN/md5sums)
bash scripts/build/debian-package-metadata.sh "$tmp" all
printf '/etc/local.conf\n' | diff -u - "$tmp/DEBIAN/conffiles"
(cd "$tmp" && md5sum etc/local.conf usr/bin/a 'usr/share/doc/a b') | diff -u - "$tmp/DEBIAN/md5sums"
(cd "$tmp" && md5sum -c DEBIAN/md5sums)
if bash scripts/build/debian-package-metadata.sh "$tmp" invalid; then exit 1; fi
echo 'Debian payload metadata: OK'
