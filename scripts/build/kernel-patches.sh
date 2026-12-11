#!/usr/bin/env bash
# The ordered manifest drives production, CI source selection and cache keys.
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"
manifest=scripts/build/kernel-patches.list
mapfile -t patches < "$manifest"
(("${#patches[@]}" > 0))
for patch in "${patches[@]}"; do
    [[ "$patch" =~ ^patches/(suspend/)?[a-z0-9-]+\.patch$ ]] && test -f "$patch" || exit 1
done
test "$(printf '%s\n' "${patches[@]}" | sort -u | wc -l)" -eq "${#patches[@]}"
case "${1:-}" in
    apply)
        [[ $# == 2 && "$2" = /* && -d "$2" ]]
        for patch in "${patches[@]}"; do
            git -C "$2" apply "$repo/$patch"
        done
        ;;
    paths)
        [[ $# == 1 ]]
        { sed -n 's|^--- a/||p' "${patches[@]}"; printf '%s\n' include/uapi/linux/sun5i-eink.h; } | LC_ALL=C sort -u
        ;;
    fingerprint)
        [[ $# == 1 ]]
        sha256sum scripts/build/kernel-revision "$manifest" "${patches[@]}" | sha256sum | cut -d' ' -f1
        ;;
    *) echo 'Usage: kernel-patches.sh apply ABSOLUTE_DIR|paths|fingerprint' >&2; exit 2 ;;
esac
