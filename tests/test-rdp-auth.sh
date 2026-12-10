#!/bin/bash
set -euo pipefail
binary=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" XDG_CONFIG_HOME="$tmp/.config"
mkdir -p "$XDG_CONFIG_HOME/kaarne"
lock="$XDG_CONFIG_HOME/kaarne/lock.conf"
if "$binary" --rdp-check; then exit 1; fi
cat >"$tmp/hash.c" <<'C'
#define _GNU_SOURCE
#include <crypt.h>
#include <stdio.h>
int main(void){
    char random[16]={0},salt[CRYPT_GENSALT_OUTPUT_SIZE];
    if(!crypt_gensalt_rn("$y$",0,random,sizeof random,salt,sizeof salt))return 1;
    char *hash=crypt("P:12345678",salt);
    if(!hash)return 1;
    puts(hash);return 0;
}
C
cc -Wall -Wextra -Werror "$tmp/hash.c" -lcrypt -o "$tmp/hash"
hash=$("$tmp/hash")
umask 077
printf '3 0 3 3 0 0 1 1 %s 1 1 8\n' "$hash" >"$lock"
"$binary" --rdp-check
printf 'reader\n12345678\n' | "$binary" --rdp-auth
for input in 'reader\n1234567\n' 'reader\n12345679\n' 'root\n12345678\n' 'reader\n123456780\n'; do
    if printf '%b' "$input" | "$binary" --rdp-auth; then exit 1; fi
done
printf '3 0 3 3 0 0 1 1 %s 0 1 8\n' "$hash" >"$lock"
if "$binary" --rdp-check; then exit 1; fi
if printf 'reader\n12345678\n' | "$binary" --rdp-auth; then exit 1; fi
printf '3 1 3 3 0 0 1 1 %s 1 1 8\n' "$hash" >"$lock"
if "$binary" --rdp-check; then exit 1; fi
echo 'Remote authentication: current full PIN, wrong PIN, wrong user, disabled and pattern fail closed'
