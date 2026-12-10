#!/bin/sh
# Isolated network namespace: never alter the runner's host firewall.
set -eu
"$1" --ssh-guard
nft list table inet pb626_ssh | grep -F 'tcp dport 22 drop'
nft list table inet pb626_ssh | grep -F 'tcp dport 3389 drop'
nft add element inet pb626_ssh allowed_rdp '{ "rdptest" }'
nft list set inet pb626_ssh allowed_rdp | grep -F rdptest
nft list table inet pb626_ssh | grep -F 'timeout 3s'
nft add element inet pb626_ssh allowed '{ "testwifi" }'
nft list set inet pb626_ssh allowed | grep -F testwifi
sleep 4
if nft list set inet pb626_ssh allowed | grep -F testwifi; then exit 1; fi
if nft list set inet pb626_ssh allowed_rdp | grep -F rdptest; then exit 1; fi
nft add element inet pb626_ssh allowed '{ "testwifi" }'
"$1" --ssh-guard
if nft list set inet pb626_ssh allowed | grep -F testwifi; then exit 1; fi
nft delete table inet pb626_ssh
echo 'SSH ingress guard: default deny, bounded lease, closed restart OK'
