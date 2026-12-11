#!/usr/bin/env bash
# Build the pinned, patched ARM desktop in the disposable Debian build root.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
build=$(realpath "${1:?Debian build chroot}")
cd "$repo"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
in_build() { sudo chroot "$build" "$@"; }
kaarne_rev=$(cat scripts/build/kaarne-revision)
[[ "$kaarne_rev" =~ ^[0-9a-f]{40}$ ]]
git init -q "$work/kaarne"
git -C "$work/kaarne" fetch -q --depth 1 https://github.com/BlackF1re/kaarne.git "$kaarne_rev"
git -C "$work/kaarne" checkout -q --detach FETCH_HEAD
test "$(git -C "$work/kaarne" rev-parse HEAD)" = "$kaarne_rev"
sudo install -d "$build/tmp/kaarne"
git -C "$work/kaarne" archive HEAD | sudo tar -xf - -C "$build/tmp/kaarne"
sudo sh "$repo/scripts/build/prepare-kaarne.sh" "$build/tmp/kaarne"
in_build /bin/bash -euc 'cd /tmp/kaarne; make -j2 all test-binaries build/test-idle-shell; build/kaarne --features | grep -Fxq monolithic-settings-v1; build/settings-backend --pb626-self-test; build/pb626-hid-ui --self-test; strip --strip-unneeded build/pb626-hid-ui; build/test-buttons; build/test-settings-provider; build/test-battery; build/test-input; build/test-visual; sh scripts/package.sh armhf strip'
debs=("$build/tmp/kaarne/dist/"kaarne_*_armhf.deb)
test "${#debs[@]}" -eq 1
test "$(dpkg-deb -f "${debs[0]}" Package)" = kaarne
test "$(dpkg-deb -f "${debs[0]}" Architecture)" = armhf
