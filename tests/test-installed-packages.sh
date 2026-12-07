#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/dpkg-query" <<'EOF'
#!/bin/sh
set -eu
case "$2" in
    '-f=${Status}')
        if [ "${FAIL:-}" = status ] && [ "$3" = kaarne ]; then printf 'deinstall ok config-files'; exit 0; fi
        if [ "${FAIL:-}" = query ] && [ "$3" = kaarne ]; then exit 7; fi
        printf 'install ok installed';;
    '-f=${Depends}')
        [ "${FAIL:-}" != depends-query ] || exit 7
        if [ "${FAIL:-}" = depends ]; then printf 'libc6, matchbox-panel'; else printf 'libc6'; fi;;
    *) exit 7;;
esac
EOF
cat >"$tmp/dpkg" <<'EOF'
#!/bin/sh
set -eu
case "$1" in
    --verify)
        printf '%s\n' "$2" >>"$TEST_LOG"
        if [ "$2" = pb626-runtime ]; then
            case "${FAIL:-}" in verify) exit 7;; mismatch) echo '??5?????? /usr/bin/pb626-epd';; esac
        fi;;
    --audit)
        case "${FAIL:-}" in audit) exit 7;; audit-text) echo 'partially installed';; esac;;
    *) exit 7;;
esac
EOF
chmod 755 "$tmp/dpkg" "$tmp/dpkg-query"
export TEST_LOG="$tmp/log" PATH="$tmp:$PATH"
sh tests/check-installed-packages.sh
printf '%s\n' pb626-runtime pb626-settings pb626-x11-clients kaarne koreader hicolor-icon-theme ncdu less file zip unzip >"$tmp/expected"
cmp "$tmp/expected" "$TEST_LOG"
for FAIL in status query verify mismatch depends-query depends audit audit-text; do
    export FAIL
    if sh tests/check-installed-packages.sh; then echo "Accepted $FAIL" >&2; exit 1; fi
done
echo 'Installed package verification rejects silent tool failures and mismatches: OK'
