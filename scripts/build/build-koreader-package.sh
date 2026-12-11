#!/usr/bin/env bash
# Repackage the pinned, checksum-verified upstream armhf release.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
out=$(realpath -m "${1:?output .deb}")
test ! -e "$out"
work=$(mktemp -d)
trap 'sudo rm -rf "$work"' EXIT
cd "$repo"
koreader_version=2026.07.1
koreader_deb="koreader_${koreader_version}-1_armhf.deb"
curl --fail --location --retry 3 --output "$work/$koreader_deb" \
    "https://github.com/koreader/koreader/releases/download/v$koreader_version/$koreader_deb"
(cd "$work" && printf '%s  %s\n' 4e9326f6c99c0df7fb0380645a0b96b8ec030095d021393f1c6983803211b6bc "$koreader_deb" | sha256sum --check)
# Repackage the verified release instead of diverting individual Lua files.
# A later ordinary KOReader upgrade replaces the whole package coherently.
koreader_tree="$work/koreader-package"
sudo dpkg-deb --raw-extract "$work/$koreader_deb" "$koreader_tree"
test "$(dpkg-deb -f "$work/$koreader_deb" Package)" = koreader
test "$(dpkg-deb -f "$work/$koreader_deb" Architecture)" = armhf
koreader_base_version=$(dpkg-deb -f "$work/$koreader_deb" Version)
test "$koreader_base_version" = "$koreader_version-1"
for fix in display/koreader-{sdl3-x11-timeout,sdl3-app-id,touch-menu}.patch; do
    sudo patch --batch --fuzz=0 --directory "$koreader_tree/usr/lib/koreader" --strip=1 < "$fix"
done
sudo sed -i "s/^Version: .*/Version: ${koreader_base_version}+pb6263/" "$koreader_tree/DEBIAN/control"
# Generate a checksum manifest from the actual package payload. The upstream
# package may not ship md5sums, so do not assume the manifest is present.
sudo bash scripts/build/debian-package-metadata.sh "$koreader_tree" all
sudo dpkg-deb --build "$koreader_tree" "$work/koreader-pb626.deb"
sudo install -m 644 "$work/koreader-pb626.deb" "$out"
sudo chown "$(id -u):$(id -g)" "$out"
