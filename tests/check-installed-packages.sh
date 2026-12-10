#!/bin/sh
# Build-only installed Debian package verification. A quiet failure from a
# package tool is not a successful check with empty output.
set -eu
for package in pb626-runtime pb626-settings pb626-x11-clients kaarne koreader hicolor-icon-theme ncdu less file zip unzip xrdp x11vnc openssl xclip; do
    status=$(dpkg-query -W -f='${Status}' "$package") || exit 1
    [ "$status" = 'install ok installed' ] || { echo "Not installed: $package ($status)" >&2; exit 1; }
    verify=$(dpkg --verify "$package") || { echo "Cannot verify $package" >&2; exit 1; }
    [ -z "$verify" ] || { printf '%s: %s\n' "$package" "$verify" >&2; exit 1; }
done
depends=$(dpkg-query -W -f='${Depends}' pb626-runtime) || exit 1
if printf '%s\n' "$depends" | grep -Eq 'matchbox|iwgtk|xidle|(^|, )tk(, |,|$)'; then
    echo 'Unexpected desktop dependency in pb626-runtime' >&2
    exit 1
fi
audit=$(dpkg --audit) || exit 1
[ -z "$audit" ] || { printf '%s\n' "$audit" >&2; exit 1; }

# Vendor session managers and optional full-desktop RDP stacks are not needed.
for package in xorgxrdp tigervnc-standalone-server pulseaudio-module-xrdp pipewire-module-xrdp; do
    status=$(dpkg-query -W -f='${Status}' "$package" 2>/dev/null || :)
    [ "$status" != 'install ok installed' ] || { echo "Unneeded remote desktop package: $package" >&2; exit 1; }
done
dpkg --compare-versions "$(dpkg-query -W -f='${Version}' xrdp)" ge 0.10.7
