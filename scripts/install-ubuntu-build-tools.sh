#!/usr/bin/env bash
set -euo pipefail

sources=$(mktemp -d)
trap 'rm -rf -- "$sources"' EXIT
chmod 755 "$sources"

# APT tries the next mirror when an index or package download fails.
cat > "$sources/mirrors.txt" <<'MIRRORS'
https://mirror.math.princeton.edu/pub/ubuntu/	priority:1
https://ubuntu.osuosl.org/ubuntu/	priority:2
https://mirrors.edge.kernel.org/ubuntu/	priority:3
https://archive.ubuntu.com/ubuntu/	priority:4
MIRRORS

cat > "$sources/ubuntu.sources" <<SOURCES
Types: deb
URIs: mirror+file:$sources/mirrors.txt
Suites: noble noble-updates noble-backports noble-security
Components: main restricted universe multiverse
Architectures: amd64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
SOURCES

apt=(sudo apt-get
    -o Dir::Etc::sourcelist="$sources/ubuntu.sources"
    -o Dir::Etc::sourceparts=-
    -o Acquire::Retries=1
    -o Acquire::https::Timeout=20)
"${apt[@]}" update --error-on=any
"${apt[@]}" install -y --no-install-recommends "$@"
