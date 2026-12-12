#!/bin/sh
# Test actual font settings with isolated HOME/XDG directories.
set -eu
helper=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" XDG_CONFIG_HOME="$tmp/config" XDG_DATA_HOME="$tmp/data" XDG_CACHE_HOME="$tmp/cache"
"$helper" settings-read kaarne.font >"$tmp/fonts"
grep -F 'DejaVu Sans' "$tmp/fonts"
"$helper" settings-write kaarne.font path '' operation select family 'DejaVu Sans'
pref="$XDG_CONFIG_HOME/kaarne/ui-font"
alias="$XDG_CONFIG_HOME/fontconfig/conf.d/99-kaarne-ui.conf"
test "$(head -n1 "$pref")" = 'DejaVu Sans'
if command -v fc-match >/dev/null; then
    test "$(fc-match -f '%{family}\n' sans-serif | head -n1)" = 'DejaVu Sans'
fi
if "$helper" settings-write kaarne.font path '' operation select family 'No Such Font 123';then exit 1;fi

expect_rollback() {
    result=0
    "$helper" settings-write kaarne.font "$@" || result=$?
    test "$result" -eq 1
    cmp "$tmp/saved-alias" "$alias"
    test -d "$pref"
}
font=$(sed -n '2p' "$pref")
cp "$alias" "$tmp/saved-alias"
mv "$pref" "$tmp/saved-pref"
mkdir "$pref"
expect_rollback path '' operation select family 'DejaVu Serif'
expect_rollback path '' operation reset family none
expect_rollback path "$font" operation import family none
test -z "$(find "$XDG_DATA_HOME/fonts/kaarne-ui" -type f -print)"
rmdir "$pref"
mv "$tmp/saved-pref" "$pref"
"$helper" settings-write kaarne.font path "$font" operation import family none
imported=$(sed -n '2p' "$pref")
cmp "$font" "$imported"
mv "$pref" "$tmp/saved-pref"
mkdir "$pref"
expect_rollback path "$font" operation import family none
cmp "$font" "$imported"
rmdir "$pref"
mv "$tmp/saved-pref" "$pref"
"$helper" settings-write kaarne.font path '' operation reset family none
test ! -e "$pref"
test ! -e "$alias"
mkdir "$pref"
result=0
"$helper" settings-write kaarne.font path '' operation select family 'DejaVu Sans' || result=$?
test "$result" -eq 1
test ! -e "$alias"
test -z "$(find "${alias%/*}" -name '.kaarne-font-*' -print)"
echo 'Font selection, import, reset and rollback: OK'
