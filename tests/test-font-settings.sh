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
test "$(head -n1 "$XDG_CONFIG_HOME/kaarne/ui-font")" = 'DejaVu Sans'
test "$(fc-match -f '%{family}\n' sans-serif | head -n1)" = 'DejaVu Sans'
if "$helper" settings-write kaarne.font path '' operation select family 'No Such Font 123';then exit 1;fi
"$helper" settings-write kaarne.font path '' operation reset family none
test ! -e "$XDG_CONFIG_HOME/kaarne/ui-font"
test ! -e "$XDG_CONFIG_HOME/fontconfig/conf.d/99-kaarne-ui.conf"
echo 'Installed font selection, generic application font and reset: OK'
