#!/usr/bin/env bash
# Common, hash-verified source preparation for Linux, Windows and the SPL kit.
set -Eeuo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
[[ $# == 2 ]] || { echo 'Usage: prepare-sunxi-tools.sh archive|checkout DEST' >&2; exit 2; }
mode=$1
dest=$(realpath -m "$2")
test ! -e "$dest"
rev=$(cat "$repo/scripts/build/sunxi-tools-revision")
[[ "$rev" =~ ^[0-9a-f]{40}$ ]]
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
case "$mode" in
    archive) source_git="$work/git" ;;
    checkout) source_git="$dest" ;;
    *) exit 2 ;;
esac
git init -q "$source_git"
git -C "$source_git" fetch -q --depth 1 https://github.com/linux-sunxi/sunxi-tools.git "$rev"
test "$(git -C "$source_git" rev-parse FETCH_HEAD)" = "$rev"
if [[ "$mode" == archive ]]; then
    mkdir "$dest"
    git -C "$source_git" archive FETCH_HEAD | tar -x -C "$dest"
else
    git -C "$source_git" -c core.autocrlf=false checkout -q --detach FETCH_HEAD
fi
# Read the committed LF patch, independent of Windows checkout conversion.
git -C "$repo" show HEAD:patches/sunxi-fel-keep-mmu-off.patch >"$work/fel.patch"
git -C "$dest" apply "$work/fel.patch"
(cd "$dest" && printf '%s\n' \
    '7b097c7148faf1032cf78d31ee25832d08556a61f89cd23dd234b0aa2508274e  fel.c' \
    '76195e9312a81b5461785982300803a7d8b22fa5feb6a023b56df3a054baf61a  fel_lib.c' | sha256sum -c -)
