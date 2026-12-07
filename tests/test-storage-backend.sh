#!/bin/sh
# Run the actual settings backend with isolated device discovery and actions.
set -eu
backend=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export PB626_STORAGE_TEST="$tmp"
export PATH="$tmp:$PATH"
cat >"$tmp/provider" <<'EOF'
#!/bin/sh
case "$1" in
    list) echo '[{"path":"/dev/mmcblk0p1"},{"path":"/dev/mmcblk1"},{"path":"/dev/mmcblk2"}]' ;;
    mount|unmount) printf '%s\n' "$*" >>"$PB626_STORAGE_TEST/actions" ;;
    *) exit 1 ;;
esac
EOF
cat >"$tmp/lsblk" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >>"$PB626_STORAGE_TEST/calls"
case "$*" in
    '-drn -o NAME,SIZE,FSTYPE,MOUNTPOINT /dev/mmcblk0p1') printf '%s\n' 'mmcblk0p1 1G ext4 /media/My\x20card' ;;
    '-drn -o NAME,SIZE,FSTYPE,MOUNTPOINT /dev/mmcblk1') printf '%s\n' 'mmcblk1 2G  ' ;;
    '-drn -o NAME,SIZE,FSTYPE,MOUNTPOINT /dev/mmcblk2') exit 1 ;;
    '-rpn -o NAME,TYPE,RM,HOTPLUG,SIZE,FSTYPE,MOUNTPOINT')
        printf '%s\n' '/dev/sda disk 0 0 4G ext4 /' '/dev/sdb1 part 1 1 1G ext4 /media/card' '/dev/sdc disk 1 0 2G  ' ;;
    *) exit 1 ;;
esac
EOF
chmod +x "$tmp/provider" "$tmp/lsblk"
export KAARNE_STORAGE_COMMAND="$tmp/provider"
"$backend" settings-read kaarne.storage >"$tmp/out"
grep -Fx "$(printf 'option\tdevice\t/dev/mmcblk0p1\tmmcblk0p1 1G ext4 /media/My card')" "$tmp/out"
grep -Fx "$(printf 'storage-meta\tdevice\t/dev/mmcblk0p1\t1')" "$tmp/out"
grep -Fx "$(printf 'storage-meta\tdevice\t/dev/mmcblk1\t0')" "$tmp/out"
grep -Fx "$(printf 'disabled\tdevice\t/dev/mmcblk2')" "$tmp/out"
test "$(wc -l <"$tmp/calls")" -eq 3
grep -Fx "$(printf 'value\tdevice\tnone')" "$tmp/out"
if grep -q "$(printf '^value\toperation\t')" "$tmp/out"; then exit 1; fi
"$backend" settings-write kaarne.storage device /dev/mmcblk0p1 operation unmount
"$backend" settings-write kaarne.storage device /dev/mmcblk1 operation mount
printf '%s\n' 'unmount /dev/mmcblk0p1' 'mount /dev/mmcblk1' >"$tmp/expected"
cmp "$tmp/expected" "$tmp/actions"
if "$backend" settings-write kaarne.storage device /dev/../sda operation mount; then exit 1; fi
if "$backend" settings-write kaarne.storage device /dev/ operation mount; then exit 1; fi
if "$backend" settings-write kaarne.storage device /dev/mmcblk0p1 operation erase; then exit 1; fi
test "$(wc -l <"$tmp/actions")" -eq 2
unset KAARNE_STORAGE_COMMAND
: >"$tmp/calls"
"$backend" settings-read kaarne.storage >"$tmp/out"
grep -Fx "$(printf 'disabled\tdevice\t/dev/sda')" "$tmp/out"
grep -Fx "$(printf 'storage-meta\tdevice\t/dev/sdb1\t1')" "$tmp/out"
grep -Fx "$(printf 'storage-meta\tdevice\t/dev/sdc\t0')" "$tmp/out"
test "$(wc -l <"$tmp/calls")" -eq 1
echo "Storage backend snapshots: OK"
