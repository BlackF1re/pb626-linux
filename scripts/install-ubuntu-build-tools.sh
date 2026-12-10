#!/usr/bin/env bash
set -euo pipefail

options=(-o Acquire::Retries=0 -o Acquire::http::Timeout=15 -o Acquire::https::Timeout=15 -o Acquire::Languages=none)
# GitHub runner images normally have populated indexes. Try those first.
if timeout --kill-after=15s 150s sudo apt-get "${options[@]}" install -y --no-install-recommends "$@"; then
    exit 0
fi
sources=$(mktemp -d)
trap 'rm -rf -- "$sources"' EXIT
chmod 755 "$sources"
# An unresponsive mirror must not consume the entire job timeout. Prefer
# the OSU endpoint that responded in the previous run, with official fallback.
for mirror in https://ubuntu.osuosl.org/ubuntu/ https://archive.ubuntu.com/ubuntu/ https://mirrors.edge.kernel.org/ubuntu/; do
    cat > "$sources/ubuntu.sources" <<SOURCES
Types: deb
URIs: $mirror
Suites: noble noble-updates noble-backports noble-security
Components: main restricted universe multiverse
Architectures: amd64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
SOURCES
    apt=(sudo apt-get "${options[@]}" -o Dir::Etc::sourcelist="$sources/ubuntu.sources" -o Dir::Etc::sourceparts=-)
    if timeout --kill-after=15s 150s "${apt[@]}" update --error-on=any &&
       timeout --kill-after=15s 180s "${apt[@]}" install -y --no-install-recommends "$@"; then
        exit 0
    fi
done
echo "Unable to install Ubuntu build dependencies: $*" >&2
exit 1
