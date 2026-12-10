#!/bin/sh
# One actual soak iteration with isolated fake device/proc files and no
# access to host journald or persistent filesystem sync.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/bin" "$tmp/proc/sys/kernel/random" "$tmp/proc/pressure" "$tmp/sys" "$tmp/run"
printf 'fake-boot\n' >"$tmp/proc/sys/kernel/random/boot_id"
printf '100.0 0.0\n' >"$tmp/proc/uptime"
printf 'MemAvailable: 123 kB\n' >"$tmp/proc/meminfo"
printf '1: 10 musb\n' >"$tmp/proc/interrupts"
cat >"$tmp/bin/id" <<'EOF'
#!/bin/sh
echo 0
EOF
cat >"$tmp/bin/systemctl" <<'EOF'
#!/bin/sh
case "$3" in RuntimeWatchdogUSec) exit 7;; esac
exit 0
EOF
cat >"$tmp/bin/journalctl" <<'EOF'
#!/bin/sh
exit 124
EOF
cat >"$tmp/bin/sync" <<'EOF'
#!/bin/sh
echo 'sync' >>"$TEST_SYNC"
EOF
cat >"$tmp/bin/ps" <<'EOF'
#!/bin/sh
printf ' PID STAT WCHAN COMM\n 100 S poll pb626-test\n'
EOF
chmod 755 "$tmp/bin/"*
sed -e "s|dir=/var/lib/pb626/diagnostics|dir=$tmp/log|" \
    -e "s@/\(proc\|sys\|run\)/@$tmp/\1/@g" diagnostics/pb626-soak >"$tmp/soak"
TEST_SYNC="$tmp/sync" PATH="$tmp/bin:$PATH" sh "$tmp/soak" 1
log=$(find "$tmp/log" -name 'soak-*.log')
grep -Fx 'boot_id=fake-boot' "$log"
grep -Fx 'stage=watchdog end status=7' "$log"
grep -Fx 'stage=services end status=0' "$log"
grep -Fx 'stage=devices end status=0' "$log"
grep -Fx 'stage=memory end status=0' "$log"
grep -Fx 'stage=interrupts end status=0' "$log"
grep -Fx 'stage=tasks end status=0' "$log"
grep -Fx 'stage=journal-sync end status=124' "$log"
grep -Fx 'sample_complete=0' "$log"
grep -Fx 'completed' "$log"
test "$(wc -l <"$tmp/sync")" -eq 3
echo 'Soak stage attribution and continuation after probe failure: OK'
