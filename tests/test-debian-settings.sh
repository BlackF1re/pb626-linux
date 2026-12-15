#!/bin/sh
# Mock sysfs on ordinary files. Never touch the host's devices.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/touch/1-0010"
printf "1\n" >"$tmp/touch/1-0010/touch_enabled"
mkdir -p "$tmp/state" "$tmp/backlight/panel" "$tmp/leds/led" "$tmp/leds/rtl8xxxu-usb1-1" "$tmp/cpufreq/policy0/ondemand"
printf 'ondemand powersave performance\n' >"$tmp/cpufreq/policy0/scaling_available_governors"
printf '120000\n' >"$tmp/cpufreq/policy0/cpuinfo_min_freq"
printf '1008000\n' >"$tmp/cpufreq/policy0/cpuinfo_max_freq"
printf '400000\n' >"$tmp/cpufreq/policy0/scaling_min_freq"
printf '816000\n' >"$tmp/cpufreq/policy0/scaling_max_freq"
printf 'performance\n' >"$tmp/cpufreq/policy0/scaling_governor"
printf '50000\n' >"$tmp/cpufreq/policy0/ondemand/sampling_rate_min"
touch "$tmp/cpufreq/policy0/ondemand/sampling_rate" "$tmp/cpufreq/policy0/ondemand/up_threshold" "$tmp/cpufreq/policy0/ondemand/sampling_down_factor"
printf "1\n" >"$tmp/leds/led/max_brightness"
printf "1\n" >"$tmp/leds/led/brightness"
printf "none\n" >"$tmp/leds/led/trigger"
# Simulate the second LED class device created by rtl8xxxu. It is not a
# board indicator and must remain untouched by every PB626 LED operation.
printf "1\n" >"$tmp/leds/rtl8xxxu-usb1-1/max_brightness"
printf "1\n" >"$tmp/leds/rtl8xxxu-usb1-1/brightness"
printf "none\n" >"$tmp/leds/rtl8xxxu-usb1-1/trigger"
printf '100\n' >"$tmp/backlight/panel/max_brightness"
printf '0\n' >"$tmp/backlight/panel/brightness"
printf '4\n' >"$tmp/backlight/panel/bl_power"
mkdir -p "$tmp/net/wlan-test/phy80211"
printf 'down\n' >"$tmp/net/wlan-test/operstate"
printf "managed\n" >"$tmp/wifi-mode"
export PB626_TEST_MODE="$tmp/wifi-mode"
mkdir -p "$tmp/bin" "$tmp/power_supply/battery" "$tmp/power_supply/usb" "$tmp/run/pb626-desktop" "$tmp/run/lock"
: >"$tmp/run/pb626-normal-boot"
cat >"$tmp/bin/systemctl" <<'MOCK'
#!/bin/sh
printf '%s\n' "$*" >>"$PB626_TEST_SYSTEMCTL_LOG"
case "$*" in
    '--no-block --check-inhibitors=yes poweroff') exit "${PB626_TEST_POWEROFF_RC:-0}" ;;
    'is-active --quiet pb626-usb-tether.service') exit "${PB626_TEST_TETHER_ACTIVE:-1}" ;;
    'is-enabled iwd.service')
        printf '%s\n' "${PB626_TEST_IWD_ENABLED:-enabled}"
        test "${PB626_TEST_IWD_ENABLED:-enabled}" = enabled
        exit $? ;;
    'is-active --quiet iwd.service') exit "${PB626_TEST_IWD_INACTIVE:-0}" ;;
    'enable --now iwd.service') test ! -e "$PB626_TEST_WIFI_GUARD" ;;
    'show -p ActiveState --value iwd.service') printf '%s\n' "${PB626_TEST_IWD_STATE:-active}" ;;
    'is-enabled --quiet ssh.service') exit "${PB626_TEST_SSH_SERVICE:-1}" ;;
    'is-active --quiet pb626-usb-mtp.service') exit "${PB626_TEST_MTP_ACTIVE:-1}" ;;
    'show -p ActiveState --value pb626-usb-mtp.service') printf '%s\n' "${PB626_TEST_MTP_STATE:-inactive}" ;;
    'show -p ActiveState --value pb626-usb-tether.service') printf '%s\n' "${PB626_TEST_TETHER_STATE:-inactive}" ;;
esac
exit 0
MOCK
chmod 755 "$tmp/bin/systemctl"
export PB626_TEST_SYSTEMCTL_LOG="$tmp/systemctl.log"
export PB626_TEST_WIFI_GUARD="$tmp/run/pb626-wifi-disabled"
: >"$PB626_TEST_SYSTEMCTL_LOG"
export PB626_TEST_PLATFORM="$tmp/platform-sysfs"
cat >"$tmp/bin/modprobe" <<'MOCK'
#!/bin/sh
set -eu
case "$1" in
    ehci_platform) device=1c14000.usb ;;
    ohci_platform) device=1c14400.usb ;;
    *) exit 1 ;;
esac
driver="$PB626_TEST_PLATFORM/drivers/${1%_platform}-platform"
mkdir -p "$driver/$device"
: >"$driver/bind"
MOCK
cat >"$tmp/bin/udevadm" <<'MOCK'
#!/bin/sh
test "$*" = 'settle --timeout=5'
MOCK
chmod 755 "$tmp/bin/modprobe" "$tmp/bin/udevadm"
cat >"$tmp/bin/update-locale" <<'MOCK'
#!/bin/sh
test "$#" -eq 3 && test "$1" = --locale-file || exit 1
test "${PB626_TEST_LOCALE_FAIL:-0}" = 0 || { : >"$2"; exit 1; }
printf '%s\n' "$3" >"$2"
MOCK
mkdir -p "$tmp/block" "$tmp/dev" "$tmp/1c0f000.mmc/card" "$tmp/1c11000.mmc/card"
printf 'SD\n' >"$tmp/1c0f000.mmc/card/type"
printf 'MMC\n' >"$tmp/1c11000.mmc/card/type"
mkdir "$tmp/block/mmcblk0" "$tmp/block/mmcblk0p1" "$tmp/block/mmcblk2"
ln -s "$tmp/1c0f000.mmc/card" "$tmp/block/mmcblk0/device"
ln -s "$tmp/1c11000.mmc/card" "$tmp/block/mmcblk2/device"
touch "$tmp/dev/mmcblk0" "$tmp/dev/mmcblk0p1" "$tmp/dev/mmcblk2p1"
export PB626_TEST_SD="$tmp"
cat >"$tmp/bin/mount" <<'MOCK'
#!/bin/sh
test "$*" = "-t vfat -o nosuid,nodev,noexec,noatime,uid=1000,gid=1000,umask=022 $PB626_TEST_SD/dev/mmcblk0p1 $PB626_TEST_SD/media/sdcard" || exit 1
printf '%s\n' "$5" >"$PB626_TEST_SD/mounted"
MOCK
cat >"$tmp/bin/umount" <<'MOCK'
#!/bin/sh
printf '%s\n' "$*" >>"$PB626_TEST_SD/unmount.log"
[ "${PB626_TEST_UMOUNT_FAIL:-0}" = 0 ] || exit 1
rm "$PB626_TEST_SD/mounted"
MOCK
cat >"$tmp/bin/sync" <<'MOCK'
#!/bin/sh
case "$1" in */state|*/state/.settings.*) exit 0;; esac
test "$*" = "-f $PB626_TEST_SD/media/sdcard" || exit 1
printf '%s\n' "$*" >>"$PB626_TEST_SD/sync.log"
[ "${PB626_TEST_SYNC_FAIL:-0}" = 0 ]
MOCK
cat >"$tmp/bin/fsck.fat" <<'MOCK'
#!/bin/sh
test "$*" = "-n $PB626_TEST_SD/dev/mmcblk0p1" || exit 1
printf '%s\n' "$*" >>"$PB626_TEST_SD/fsck.log"
MOCK
cat >"$tmp/bin/mountpoint" <<'MOCK'
#!/bin/sh
test -f "$PB626_TEST_SD/mounted"
MOCK
cat >"$tmp/bin/findmnt" <<'MOCK'
#!/bin/sh
test -f "$PB626_TEST_SD/mounted" && cat "$PB626_TEST_SD/mounted"
MOCK
cat >"$tmp/bin/blkid" <<'MOCK'
#!/bin/sh
case "$3" in
    TYPE) printf 'vfat\n' ;;
    VERSION) printf '%s\n' "${PB626_TEST_FAT_VERSION:-FAT32}" ;;
    *) exit 1 ;;
esac
MOCK
cat >"$tmp/bin/iw" <<'MOCK'
#!/bin/sh
[ "$1" = dev ] && [ "$2" = wlan-test ] || exit 1
case "$3" in
  info) printf 'type %s\n' "$(cat "$PB626_TEST_MODE")";;
  set) [ "$4" = type ] || exit 1
       [ "${PB626_TEST_FAIL_MODE:-}" != "$5" ] || exit 1
       printf '%s\n' "$5" >"$PB626_TEST_MODE";;
  *) exit 1;;
esac
MOCK
cat >"$tmp/bin/ip" <<'MOCK'
#!/bin/sh
test "$1" = link && test "$2" = set && test "$3" = dev && test "$4" = wlan-test
MOCK
cat >"$tmp/bin/rfkill" <<'MOCK'
#!/bin/sh
case "$*" in 'block wifi'|'unblock wifi') exit 0 ;; esac
exit 1
MOCK
# Check the real session event dispatcher without starting a graphical session
# or running any session-owned program as root.
cat >"$tmp/bin/runuser" <<'MOCK'
#!/bin/sh
set -eu
[ "$1" = -u ] && [ "$2" = reader ] && [ "$3" = -- ] && [ "$4" = env ] && [ "$5" = -i ] || exit 1
shift 5
[ "$1" = PATH=/usr/bin:/bin ] && [ "$2" = HOME=/home/reader ] && [ "$3" = USER=reader ] &&
[ "$4" = LOGNAME=reader ] && [ "$5" = DISPLAY=:0 ] &&
[ "$6" = XAUTHORITY=/run/pb626-desktop/Xauthority ] && [ "$7" = XDG_RUNTIME_DIR=/run/pb626-desktop/session ] || exit 1
shift 7
[ "$1" = "$PB626_TEST_SESSION_HANDLER" ]
shift
printf '%s\n' "$*" >>"$PB626_TEST_SESSION_LOG"
MOCK
export PB626_TEST_SESSION_HANDLER="$tmp/session-handler" PB626_TEST_SESSION_LOG="$tmp/session-events"
sed -e "s|export PATH=/sbin:/bin:/usr/sbin:/usr/bin|export PATH=$tmp/bin:/sbin:/bin:/usr/sbin:/usr/bin|" \
    -e "s|/etc/pb626/session-event|$tmp/session-handler|g" \
    display/pb626-session-event >"$tmp/session-event"
printf '%s\n' '#!/bin/sh' 'exit 99' >"$tmp/session-handler"
chmod 755 "$tmp/session-event" "$tmp/session-handler"
chmod 755 "$tmp/bin/"*
# Compile the native helper against the disposable sysfs fixture only.
sed -e "s|/run/pb626-battery-health|$tmp/run/pb626-battery-health|g" \
    -e "s|/run/pb626-battery-sample|$tmp/run/pb626-battery-sample|g" \
    -e "s|/run/pb626-battery-partial|$tmp/run/pb626-battery-partial|g" \
    -e "s|/var/lib/pb626/|$tmp/state/|g" \
    -e "s|/sys/class/backlight/|$tmp/backlight/|g" \
    -e "s|/sys/class/power_supply/axp20x-battery/|$tmp/power_supply/battery/|g" \
    -e "s|/sys/class/power_supply/axp20x-usb/|$tmp/power_supply/usb/|g" \
    -e 's/O_WRONLY|O_CLOEXEC/O_WRONLY|O_CLOEXEC|O_TRUNC/' \
    -e 's/if(geteuid()!=0||argc<2)/if(argc<2)/' \
    -e '/return clock_gettime(clock, /i\    const char *fake = getenv("PB626_TEST_CLOCK"); if (fake) return strtoll(fake, NULL, 10) - (clock==CLOCK_MONOTONIC && getenv("PB626_TEST_SLEEP") ? strtoll(getenv("PB626_TEST_SLEEP"),NULL,10) : 0);' \
    boot/debian/pb626-power-policy.c >"$tmp/power-policy.c"
cc -std=c11 -Os -Wall -Wextra -Wpedantic -Werror -I display/kaarne "$tmp/power-policy.c" $(pkg-config --cflags --libs glib-2.0) -lm -o "$tmp/power-policy-native"
export PB626_TEST_POWER_POLICY="$tmp/power-policy-native" PB626_TEST_POWER_LOG="$tmp/power-policy.log"
cat >"$tmp/power-policy" <<'MOCK'
#!/bin/sh
printf '%s\n' "$*" >>"$PB626_TEST_POWER_LOG"
if [ "$1" = light-transition ] && [ "${PB626_TEST_LIGHT_FAILURE:-0}" = 1 ]; then
    exit 1
fi
exec "$PB626_TEST_POWER_POLICY" "$@"
MOCK
chmod 755 "$tmp/power-policy"
sed -e "s|/usr/libexec/pb626/power-policy|$tmp/power-policy|g" \
    -e "s|/usr/libexec/pb626/session-event|$tmp/session-event|g" \
    -e "s|/run/pb626-governor\.|$tmp/run/pb626-governor.|g" \
    -e "s|/run/pb626-solar-phase|$tmp/run/pb626-solar-phase|g" \
    -e "s|export PATH=/sbin:/bin:/usr/sbin:/usr/bin|export PATH=$tmp/bin:/sbin:/bin:/usr/sbin:/usr/bin|" \
    -e "s|/sys/class/power_supply|$tmp/power_supply|g" \
    -e "s|/sys/class/net|$tmp/net|g" \
    -e "s|/proc/uptime|$tmp/uptime|g" \
    -e "s|/run/pb626-battery-|$tmp/run/pb626-battery-|g" \
    -e "s|/run/pb626-desktop/ready|$tmp/run/pb626-desktop/ready|g" \
    -e "s|/var/lib/pb626|$tmp/state|g" \
    -e "s|/etc/locale.conf|$tmp/locale.conf|g" \
    -e "s|/etc/.locale.conf|$tmp/.locale.conf|g" \
    -e "s|/sys/bus/i2c/drivers/ektf2227|$tmp/touch|g" \
    -e "s|/sys/class/backlight|$tmp/backlight|g" \
    -e "s|/sys/class/leds|$tmp/leds|g" \
    -e "s|/sys/devices/system/cpu/cpufreq|$tmp/cpufreq|g" \
    -e "s|/run/pb626-light-dim|$tmp/light-dim|g" \
    -e "s|/run/pb626-normal-boot|$tmp/run/pb626-normal-boot|g" \
    -e "s|/run/pb626-wifi-disabled|$tmp/run/pb626-wifi-disabled|g" \
    -e "s|/proc/device-tree|$tmp/device-tree|g" \
    -e "s|/sys/bus/platform|$PB626_TEST_PLATFORM|g" \
    -e "s|/run/pb626-hid-mode|$tmp/run/pb626-hid-mode|g" \
    -e "s|/run/pb626-usb-locked|$tmp/run/pb626-usb-locked|g" \
    -e "s|/run/lock/pb626-usb-mode.lock|$tmp/run/lock/pb626-usb-mode.lock|g" \
    -e "s|/run/lock/pb626-sd.lock|$tmp/run/lock/pb626-sd.lock|g" \
    -e "s|/run/pb626-sd-needs-check|$tmp/run/pb626-sd-needs-check|g" \
    -e "s|/run/pb626-sleep-indicator|$tmp/indicator|g" \
    -e "s|/run/pb626-sleep|$tmp/run/pb626-sleep|g" \
    -e "s|/run/pb626-idle-resume|$tmp/run/pb626-idle-resume|g" \
    -e "s|/sys/power/mem_sleep|$tmp/mem_sleep|g" \
    -e "s|/sys/class/rtc/rtc0|$tmp/rtc|g" \
    -e "s|/sys/class/block|$tmp/block|g" \
    -e "s|/media/sdcard|$tmp/media/sdcard|g" \
    -e "s|/dev/mmcblk|$tmp/dev/mmcblk|g" \
    -e "s|/dev/%s|$tmp/dev/%s|g" \
    -e "s|-b \"/dev/\(\$name\)|-f \"$tmp/dev/\1|g" \
    boot/debian/pb626-device-ctl >"$tmp/admin"
chmod 700 "$tmp/admin"
admin() { sh "$tmp/admin" "$@"; }
cat >"$tmp/bin/lsblk" <<'MOCK'
#!/bin/sh
test "$*" = "-dn -o SIZE $PB626_TEST_SD/dev/mmcblk0p1" || exit 1
printf '%s\n' 29.5G
MOCK
chmod 755 "$tmp/bin/lsblk"
admin wifi-mode wlan-test monitor
test "$(cat "$PB626_TEST_MODE")" = monitor
admin wifi-mode wlan-test managed
test "$(cat "$PB626_TEST_MODE")" = managed
# Independent network and board operations must not contend on settings.lock.
flock -n "$tmp/state/settings.lock" sh "$tmp/admin" wifi-mode wlan-test managed
flock -n "$tmp/state/wifi.lock" sh "$tmp/admin" battery-settings 10 3
# A held USB lease prevents concurrent Wi-Fi mode transitions.
if flock -n "$tmp/run/lock/pb626-usb-mode.lock" sh "$tmp/admin" wifi-mode wlan-test monitor; then exit 1; fi
test "$(cat "$PB626_TEST_MODE")" = managed
if PB626_TEST_FAIL_MODE=monitor admin wifi-mode wlan-test monitor; then exit 1; fi
test "$(cat "$PB626_TEST_MODE")" = managed
if PB626_TEST_TETHER_ACTIVE=0 admin wifi-mode wlan-test monitor; then exit 1; fi
if admin wifi-mode ../wlan-test monitor || admin wifi-mode wlan-test nonsense; then exit 1; fi
: >"$PB626_TEST_SYSTEMCTL_LOG"
admin touch-toggle
test "$(cat "$tmp/touch/1-0010/touch_enabled")" = 0
admin touch-toggle
test "$(cat "$tmp/touch/1-0010/touch_enabled")" = 1
# Refuse malformed live state instead of toggling from a partial read.
printf '1\n0\n' >"$tmp/touch/1-0010/touch_enabled"
if admin touch-toggle; then exit 1; fi
test "$(wc -l <"$tmp/touch/1-0010/touch_enabled")" -eq 2
printf '1\n' >"$tmp/touch/1-0010/touch_enabled"
if admin touch-set 0; then exit 1; fi
if admin touch-set 2; then exit 1; fi
admin frontlight 95
admin light-up
test "$(admin light-status)" = "1 100"
admin light-level 5
admin light-down
test "$(admin light-status)" = "1 1"
rm -f "$tmp/state/frontlight"
printf "0\n" >"$tmp/backlight/panel/brightness"
printf "4\n" >"$tmp/backlight/panel/bl_power"
sed -e "s|^actions=.*|actions=$tmp/actions|" \
    -e 's|$(id -u)|0|' -e '/^export PATH=/d' \
    -e "s|/usr/sbin/pb626-device-ctl|sh $tmp/admin|" \
    boot/debian/button-actions/control >"$tmp/control"
mkdir "$tmp/actions"
chmod +x "$tmp/control"
cp boot/debian/button-actions/catalog.tsv "$tmp/actions/"
sed -e "s|/usr/bin/doas -n /usr/libexec/pb626/button-actions/control|sh $tmp/control|g" \
    -e "s|/usr/libexec/pb626/button-actions/catalog.tsv|$tmp/actions/catalog.tsv|g" \
    -e "s|/usr/libexec/pb626/button-actions/control|$tmp/control|g" \
    display/pb626-desktop-platform >"$tmp/platform"
platform() { sh "$tmp/platform" "$@"; }
platform discover >"$tmp/capabilities"
grep -Eq '^operations[[:space:]].*locale' "$tmp/capabilities"
if grep -q 'final-frame' "$tmp/capabilities"; then exit 1; fi
for invocation in 'final-frame' 'locale' 'button-action sys-../control' 'button-action sys-unknown'; do
    if platform $invocation; then exit 1; fi
done
: >"$PB626_TEST_SYSTEMCTL_LOG"
platform button-action sys-reboot
grep -Fxq -- '--no-block reboot' "$PB626_TEST_SYSTEMCTL_LOG"
# Exercise all catalog action mappings without touching the test sysfs or PID 1.
printf '#!/bin/sh\nprintf "%%s\\n" "$*"\n' >"$tmp/record-action"
sed "s|sh $tmp/admin|sh $tmp/record-action|g" "$tmp/control" >"$tmp/action-control"
while IFS='|' read -r action expected; do
    test "$(sh "$tmp/action-control" button-action "$action")" = "$expected"
    if sh "$tmp/action-control" button-action "$action" extra; then exit 1; fi
done <<'ACTION_CASES'
sys-touch-power|touch-toggle
sys-reboot|reboot
sys-wifi-on|wifi-on
sys-wifi-off|wifi-off
sys-light-on|light-on
sys-light-off|light-off
sys-light-toggle|light-toggle
sys-poweroff|poweroff
sys-light-up|light-up
sys-light-down|light-down
sys-usb-charge|usb-mode Charge
sys-usb-console|usb-mode Console
sys-usb-mtp|usb-mode MTP
sys-usb-tether|usb-mode Tethering
ACTION_CASES
if platform button-action sys-reboot unexpected; then exit 1; fi
platform locale ru_RU.UTF-8
test "$(cat "$tmp/locale.conf")" = 'LANG=ru_RU.UTF-8'
if platform locale 'LANGUAGE=ru'; then exit 1; fi
if PB626_TEST_LOCALE_FAIL=1 platform locale en_US.UTF-8; then exit 1; fi
test "$(cat "$tmp/locale.conf")" = 'LANG=ru_RU.UTF-8'
platform locale C.UTF-8
test "$(cat "$tmp/locale.conf")" = 'LANG=C.UTF-8'
test "$(admin sd-status)" = "Available: $tmp/dev/mmcblk0p1"
dd if=/dev/zero of="$tmp/dev/mmcblk0p1" bs=512 count=1 status=none
test "$(admin storage-list)" = "[{\"path\":\"$tmp/dev/mmcblk0p1\",\"label\":\"SD\",\"size\":\"29.5G\",\"mountpoints\":[]}]"
if admin sd-mount "$tmp/dev/mmcblk2p1"; then exit 1; fi
test ! -e "$tmp/mounted"
# Persistent automount preference controls only future automatic insertions.
test "$(admin sd-automount-read)" = 1
admin sd-automount-set 0
test "$(admin sd-automount-read)" = 0
admin sd-automount "$tmp/dev/mmcblk0p1"
test ! -e "$tmp/mounted"
admin sd-automount-set 1
admin sd-automount "$tmp/dev/mmcblk0p1"
test -e "$tmp/mounted"
admin sd-unmount
test ! -e "$tmp/mounted"
rm -f "$tmp/unmount.log"
# Public storage aliases must use the same validated, locked transaction.
if admin storage-mount || admin storage-unmount ||
   admin storage-mount "$tmp/dev/mmcblk2p1" ||
   admin storage-mount "$tmp/dev/mmcblk0p1" extra; then exit 1; fi
admin storage-mount "$tmp/dev/mmcblk0p1"
test "$(admin sd-status)" = mounted
test "$(admin storage-list)" = "[{\"path\":\"$tmp/dev/mmcblk0p1\",\"label\":\"SD\",\"size\":\"29.5G\",\"mountpoints\":[\"$tmp/media/sdcard\"]}]"
if admin storage-unmount "$tmp/dev/mmcblk2p1"; then exit 1; fi
test -e "$tmp/mounted"
admin storage-unmount "$tmp/dev/mmcblk0p1"
test ! -e "$tmp/mounted"
for version in FAT16 FAT32; do
    case "$version" in FAT16) offset=37 ;; FAT32) offset=65 ;; esac
    printf '\003' | dd of="$tmp/dev/mmcblk0p1" bs=1 seek="$offset" conv=notrunc status=none
    PB626_TEST_FAT_VERSION=$version admin sd-mount "$tmp/dev/mmcblk0p1"
    test "$(admin storage-list)" = "[{\"path\":\"$tmp/dev/mmcblk0p1\",\"label\":\"SD\",\"size\":\"29.5G\",\"mountpoints\":[\"$tmp/media/sdcard\"],\"needs-check\":true}]"
    admin sd-unmount
    test ! -e "$tmp/run/pb626-sd-needs-check"
    printf '\002' | dd of="$tmp/dev/mmcblk0p1" bs=1 seek="$offset" conv=notrunc status=none
done
rm -f "$tmp/unmount.log"
admin sd-mount "$tmp/dev/mmcblk0p1"
test "$(admin sd-status)" = mounted
admin sd-autounmount "$tmp/dev/mmcblk2p1"
test "$(admin sd-status)" = mounted
if admin sd-check; then exit 1; fi
if PB626_TEST_SYNC_FAIL=1 admin sd-unmount; then exit 1; fi
test -e "$tmp/mounted"
test ! -e "$tmp/unmount.log"
if PB626_TEST_UMOUNT_FAIL=1 admin sd-unmount; then exit 1; fi
test -e "$tmp/mounted"
admin sd-unmount
test "$(tail -n 1 "$tmp/unmount.log")" = "$tmp/media/sdcard"
test ! -e "$tmp/mounted"
admin sd-check
test "$(cat "$tmp/fsck.log")" = "-n $tmp/dev/mmcblk0p1"
admin sd-mount "$tmp/dev/mmcblk0p1"
rmdir "$tmp/block/mmcblk0p1"
admin sd-autounmount "$tmp/dev/mmcblk0p1"
test "$(tail -n 1 "$tmp/unmount.log")" = "-l $tmp/media/sdcard"
test ! -e "$tmp/mounted"
rm "$tmp/block/mmcblk0/device"
if admin sd-mount 2>/dev/null; then exit 1; fi
PB626_TEST_MTP_STATE=active; export PB626_TEST_MTP_STATE
if admin usb-tether-on; then echo "Interrupted active MTP" >&2; exit 1; fi
if grep -Fxq -- 'start pb626-usb-tether.service' "$PB626_TEST_SYSTEMCTL_LOG"; then exit 1; fi
unset PB626_TEST_MTP_STATE
PB626_TEST_TETHER_STATE=activating; export PB626_TEST_TETHER_STATE
if admin usb-mtp-on; then echo "Interrupted tether transition" >&2; exit 1; fi
unset PB626_TEST_TETHER_STATE
admin usb-mtp-on
admin usb-mtp-off
grep -Fxq -- 'start pb626-usb-mtp.service' "$PB626_TEST_SYSTEMCTL_LOG"
grep -Fxq -- 'stop pb626-usb-mtp.service' "$PB626_TEST_SYSTEMCTL_LOG"
admin usb-tether-on
admin usb-tether-off
grep -Fxq -- 'start pb626-usb-tether.service' "$PB626_TEST_SYSTEMCTL_LOG"
grep -Fxq -- 'stop pb626-usb-tether.service' "$PB626_TEST_SYSTEMCTL_LOG"
if admin usb-tether-on extra; then exit 1; fi
# A held HID/USB lease must prevent every legacy transition.
(
    flock -n -x 8
    for op in usb-tether-on usb-tether-off usb-mtp-on usb-mtp-off; do
        if admin "$op"; then exit 1; fi
    done
) 8>"$tmp/run/lock/pb626-usb-mode.lock"
: >"$tmp/run/pb626-hid-mode"
if admin usb-tether-on || admin usb-mtp-on; then exit 1; fi
rm "$tmp/run/pb626-hid-mode"
rm "$tmp/run/pb626-normal-boot"
if admin usb-tether-on || admin usb-mtp-on; then exit 1; fi
: >"$tmp/run/pb626-normal-boot"
: >"$PB626_TEST_SYSTEMCTL_LOG"
test "$(admin light-status)" = '0 50'
admin restore-light
test "$(cat "$tmp/backlight/panel/brightness")" = 0
# Lock before any saved preference: snapshot actual hardware and restore it.
: >"$tmp/run/pb626-usb-locked"
printf '37\n' >"$tmp/backlight/panel/brightness"
printf '0\n' >"$tmp/backlight/panel/bl_power"
platform lock-light 0
test "$(admin light-status)" = '1 37'
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
platform light-undim
test "$(cat "$tmp/backlight/panel/brightness")" = 37
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
platform lock-light 70
test "$(cat "$tmp/backlight/panel/brightness")" = 37
platform light-undim
rm "$tmp/run/pb626-usb-locked"
admin frontlight 37
test "$(admin light-status)" = '1 37'
test "$(cat "$tmp/backlight/panel/brightness")" = 37
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
# The desktop's transient stage never overwrites the saved preference.
platform light-dim 50
test -e "$tmp/light-dim"
test "$(admin light-status)" = '1 37'
test "$(cat "$tmp/backlight/panel/brightness")" = 19
if PB626_TEST_LIGHT_FAILURE=1 platform light-undim; then exit 1; fi
test -e "$tmp/light-dim"
test "$(cat "$tmp/backlight/panel/brightness")" = 19
platform light-undim
test ! -e "$tmp/light-dim"
test "$(cat "$tmp/backlight/panel/brightness")" = 37
platform light-dim 100
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
platform light-undim
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
platform light-dim 25
admin light-level 37
test ! -e "$tmp/light-dim"
platform light-undim
test "$(cat "$tmp/backlight/panel/brightness")" = 37
admin light-off
test "$(admin light-status)" = '0 37'
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
: >"$PB626_TEST_POWER_LOG"
admin restore-board
# CPUFreq iteration must not replace the executable used by power policy.
printf '%s\n' 'light-transition 0 37' battery-update wake-restore schedule-restore >"$tmp/expected-power-log"
cmp "$tmp/expected-power-log" "$PB626_TEST_POWER_LOG"
test "$(cat "$tmp/cpufreq/policy0/scaling_min_freq")" = 120000
test "$(cat "$tmp/cpufreq/policy0/scaling_max_freq")" = 1008000
test "$(cat "$tmp/cpufreq/policy0/scaling_governor")" = ondemand
# The transient rollback snapshot is removed on success.
test -z "$(find "$tmp/run" -name 'pb626-governor.*' -print)"
test -z "$(find "$tmp/state" -name '.governor.*' -print)"
test "$(cat "$tmp/cpufreq/policy0/ondemand/sampling_rate")" = 50000
test "$(cat "$tmp/cpufreq/policy0/ondemand/up_threshold")" = 80
test "$(cat "$tmp/cpufreq/policy0/ondemand/sampling_down_factor")" = 2
# Fresh and legacy installs may have disabled iwd without an off preference.
test ! -e "$tmp/run/pb626-wifi-disabled"
PB626_TEST_IWD_ENABLED=disabled admin restore-board
test ! -e "$tmp/run/pb626-wifi-disabled"
PB626_TEST_IWD_ENABLED=disabled PB626_TEST_IWD_STATE=activating admin restore-board
test ! -e "$tmp/run/pb626-wifi-disabled"
PB626_TEST_IWD_ENABLED=disabled PB626_TEST_IWD_STATE=inactive admin restore-board
test -e "$tmp/run/pb626-wifi-disabled"
test ! -e "$tmp/state/wifi-off"
grep -Fxq -- '--no-block stop iwd.service' "$PB626_TEST_SYSTEMCTL_LOG"
rm "$tmp/run/pb626-wifi-disabled"
admin wifi-off
test "$(cat "$tmp/state/wifi-off")" = 1
rm "$tmp/run/pb626-wifi-disabled"
admin restore-board
test -e "$tmp/run/pb626-wifi-disabled"
if PB626_TEST_IWD_INACTIVE=1 admin wifi-on; then exit 1; fi
test -e "$tmp/run/pb626-wifi-disabled"
test -e "$tmp/state/wifi-off"
admin wifi-on
test ! -e "$tmp/run/pb626-wifi-disabled"
test ! -e "$tmp/state/wifi-off"
# Native boot starts with neither internal USB platform driver loaded.
usb="$PB626_TEST_PLATFORM/devices/1c14000.usb/usb1/1-1"
mkdir -p "$tmp/device-tree/chosen" "$usb/1-1:1.0/net/wlan-test/phy80211" \
    "$PB626_TEST_PLATFORM/devices/1c14400.usb"
printf 'pocketbook,touch-lux-3\000' >"$tmp/device-tree/compatible"
: >"$tmp/device-tree/chosen/pb626,emmc-root"
printf '1\n' >"$tmp/state/wifi-off"
admin restore-board
test -e "$tmp/run/pb626-wifi-disabled"
test ! -e "$PB626_TEST_PLATFORM/drivers"
rm "$tmp/state/wifi-off" "$tmp/run/pb626-wifi-disabled"
PB626_TEST_IWD_ENABLED=disabled PB626_TEST_IWD_STATE=inactive admin restore-board
test -e "$tmp/run/pb626-wifi-disabled"
test ! -e "$PB626_TEST_PLATFORM/drivers"
rm "$tmp/run/pb626-wifi-disabled"
printf '0bda\n' >"$usb/idVendor"
printf '8179\n' >"$usb/idProduct"
admin restore-board
test -d "$PB626_TEST_PLATFORM/drivers/ehci-platform/1c14000.usb"
test -d "$PB626_TEST_PLATFORM/drivers/ohci-platform/1c14400.usb"
test ! -e "$tmp/run/pb626-wifi-disabled"
rm "$tmp/device-tree/chosen/pb626,emmc-root"
# Also exercise the requested stock-like 20 ms interval when the driver allows it.
printf '10000\n' >"$tmp/cpufreq/policy0/ondemand/sampling_rate_min"
admin governor ondemand
test "$(cat "$tmp/cpufreq/policy0/ondemand/sampling_rate")" = 20000
test "$(cat "$tmp/cpufreq/policy0/ondemand/sampling_down_factor")" = 5
test "$(admin light-status)" = '0 37'
admin light-level 64
test "$(admin light-status)" = '0 64'
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
admin light-level 37
admin light-on
test "$(admin light-status)" = '1 37'
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
admin frontlight 1
test "$(cat "$tmp/backlight/panel/brightness")" = 1
admin frontlight 100
test "$(cat "$tmp/backlight/panel/brightness")" = 100
admin frontlight 0
test "$(admin light-status)" = '0 100'
printf '1 72\n' >"$tmp/state/frontlight"
admin restore-light
test "$(admin light-status)" = '1 72'
test "$(cat "$tmp/backlight/panel/brightness")" = 72
test "$(admin led-status)" = off
admin led off
test "$(admin led-status)" = off
printf "1\n" >"$tmp/leds/led/brightness"
admin restore-board
test "$(admin led-status)" = off
admin led on
test "$(admin led-status)" = on
printf '1\n2\n' >"$tmp/leds/led/brightness"
test "$(admin led-status)" = unavailable
printf '1\n' >"$tmp/leds/led/brightness"
printf '0\n' >"$tmp/leds/led/max_brightness"
printf 'heartbeat\n' >"$tmp/leds/led/trigger"
if admin led on; then exit 1; fi
test "$(cat "$tmp/leds/led/trigger")" = heartbeat
printf '1\n' >"$tmp/leds/led/max_brightness"
admin led on
rm "$tmp/state/led"
mkdir "$tmp/state/led"
result=0
admin led off || result=$?
test "$result" -eq 1
test "$(admin led-status)" = on
test "$(cat "$tmp/leds/led/trigger")" = none
printf 'none [heartbeat] default-on\n' >"$tmp/leds/led/trigger"
result=0
admin led off || result=$?
test "$result" -eq 1
test "$(cat "$tmp/leds/led/trigger")" = heartbeat
test -z "$(ls -A "$tmp/state/led")"
rmdir "$tmp/state/led"
printf 'none [heartbeat] default-on\n' >"$tmp/leds/led/trigger"
mv "$tmp/leds/led/brightness" "$tmp/leds/led/brightness.fixture"
mkdir "$tmp/leds/led/brightness"
result=0
admin led on || result=$?
test "$result" -eq 1
test "$(cat "$tmp/leds/led/trigger")" = heartbeat
test ! -e "$tmp/state/led"
rmdir "$tmp/leds/led/brightness"
mv "$tmp/leds/led/brightness.fixture" "$tmp/leds/led/brightness"
admin led on
test "$(cat "$tmp/leds/rtl8xxxu-usb1-1/brightness")" = 1
test "$(cat "$tmp/leds/rtl8xxxu-usb1-1/trigger")" = none
# If the PE8 node is absent, do not fall back to the Wi-Fi driver's LED.
mv "$tmp/leds/led" "$tmp/leds/led-missing"
test "$(admin led-status)" = unavailable
if admin led on; then echo "Wi-Fi LED was incorrectly selected as the power LED" >&2; exit 1; fi
mv "$tmp/leds/led-missing" "$tmp/leds/led"
test "$(cat "$tmp/leds/rtl8xxxu-usb1-1/brightness")" = 1
test "$(cat "$tmp/leds/rtl8xxxu-usb1-1/trigger")" = none
printf 'PB626_EPD_QUEUE=6\nPB626_EPD_PACKED=1\nPB626_EPD_CAPTURE_ROWS=64\n' >"$tmp/state/desktop.conf"
: >"$PB626_TEST_SYSTEMCTL_LOG"
admin ssh-access 1
grep -Fxq 'enable --now ssh.socket' "$PB626_TEST_SYSTEMCTL_LOG"
PB626_TEST_SSH_SERVICE=0 admin ssh-access 1
grep -Fxq 'start ssh.service' "$PB626_TEST_SYSTEMCTL_LOG"
admin ssh-access 0
grep -Fxq 'disable --now ssh.socket ssh.service' "$PB626_TEST_SYSTEMCTL_LOG"
admin desktop-display photo 16 du srgb 1.0 0 0
for setting in PB626_EPD_QUEUE=6 PB626_EPD_PACKED=1 PB626_EPD_CAPTURE_ROWS=64; do
    admin desktop-status | grep -Fxq "$setting"
done
admin desktop-status | grep -qx PB626_EPD_GRAY_PROFILE=photo
admin desktop-status | grep -qx PB626_EPD_FAST_MODE=du
admin desktop-display photo 24 auto cie-lstar 1.2 0 0
admin desktop-status | grep -qx PB626_EPD_GAMMA=1.2
admin desktop-status | grep -qx PB626_EPD_TONE=cie-lstar
admin desktop-status | grep -qx PB626_XORG_DEPTH=24
admin desktop-display photo 24 auto srgb 1.0 0 1
if admin desktop-display photo 24 auto srgb 1.0 1 1; then exit 1; fi
if admin desktop-display photo 24 auto srgb 9.0 0 0; then exit 1; fi
if admin desktop-display invalid 24 auto srgb 1.0 0 0; then exit 1; fi
if admin desktop-display photo 32 auto srgb 1.0 0 0; then exit 1; fi
admin desktop-status | grep -qx PB626_EPD_MIXED=1
for legacy in 'desktop-settings pages keyboard escape mono 16 0 auto' 'desktop-buttons arrows home menu' 'desktop-idle 0' 'desktop-taskbar 1 56' 'desktop-appearance 56 48' 'desktop-dpi 144' 'desktop-hold 750' 'button-bindings-status' 'button-bindings-reset'; do
    if admin $legacy; then echo "Removed policy accepted: $legacy" >&2; exit 1; fi
done
for args in 'frontlight -1' 'frontlight 101' 'frontlight 01' \
    'frontlight 1+2' 'light-on extra' 'light-level 0' 'governor bad' 'power-key bad' 'led bad' 'hostname -bad' 'ntp bad' \
    'desktop-settings pages keyboard menu mono 16 0 bad' 'desktop-settings bad keyboard menu ui 16 0' \
    'desktop-settings pages keyboard menu ui 16 -1' 'suspend extra' \
    'manual-time --help 12:00:00' 'manual-time 2026-02-30 12:00:00' \
    'manual-time 2026-02-01 25:00:00' 'timezone --help'; do
    if admin $args; then echo "Invalid command accepted: $args" >&2; exit 1; fi
done
admin led heartbeat
admin light-on
if admin sleep-indicator locked; then exit 1; fi
admin sleep-indicator sleep
test "$(cat "$tmp/leds/led/trigger")" = none
test "$(cat "$tmp/leds/led/brightness")" = 0
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
test "$(admin light-status)" = '1 72'
admin sleep-indicator awake
test "$(cat "$tmp/leds/led/trigger")" = heartbeat
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
test ! -e "$tmp/indicator"
# Settings changed during the serialized sleep transaction update preferences,
# not the physical light/indicator. Repeated identical saves retain the inode.
admin sleep-indicator sleep
admin frontlight 42
test "$(admin light-status)" = '1 42'
inode=$(stat -c %i "$tmp/state/frontlight")
admin light-level 42
test "$(stat -c %i "$tmp/state/frontlight")" = "$inode"
admin led on
test "$(cat "$tmp/state/led")" = on
admin restore-light
platform light-dim 50
platform light-undim
test "$(cat "$tmp/backlight/panel/bl_power")" = 4
test "$(cat "$tmp/leds/led/brightness")" = 0
test "$(cat "$tmp/leds/led/trigger")" = none
admin sleep-indicator awake
test "$(cat "$tmp/backlight/panel/brightness")" = 42
test "$(cat "$tmp/backlight/panel/bl_power")" = 0
test "$(cat "$tmp/leds/led/brightness")" = 1
admin frontlight 72
admin led heartbeat
# A failed frontlight restoration must not skip restoring the LED.
admin sleep-indicator sleep
rm "$tmp/backlight/panel/brightness"
mkdir "$tmp/backlight/panel/brightness"
if admin sleep-indicator awake; then exit 1; fi
test "$(cat "$tmp/leds/led/trigger")" = heartbeat
test -e "$tmp/indicator"
rmdir "$tmp/backlight/panel/brightness"
printf '72\n' >"$tmp/backlight/panel/brightness"
admin sleep-indicator awake
test ! -e "$tmp/indicator"
if admin power-key suspend; then exit 1; fi
admin desktop-display balanced 24 du srgb 1.0 0 0
if admin button-bindings Page_Up none F1 Page_Down none F2 keyboard recent-apps none Escape refresh light-toggle; then exit 1; fi
printf '10 3\n' >"$tmp/state/battery"
test "$(admin battery-status)" = '10 3 1 1'
admin battery-settings 15 4
test "$(admin battery-status)" = '15 4 1 1'
admin battery-settings 15 4 0 0
test "$(admin battery-status)" = '15 4 0 0'
admin battery-settings 15 4 1 1
for args in 'battery-settings 4 3' 'battery-settings 5 5' 'battery-settings 31 3' 'battery-settings 10 1' 'battery-settings 15 4 0' 'battery-settings 15 4 1 2'; do
    if admin $args; then echo "Invalid battery policy: $args" >&2; exit 1; fi
done
# Stock-style unattended sleep policy, on synthetic sysfs only.
mkdir -p "$tmp/net/lo" "$tmp/net/wlan0" "$tmp/net/usb0"
printf 'unknown\n' >"$tmp/net/lo/operstate"
printf 'down\n' >"$tmp/net/wlan0/operstate"
printf 'down\n' >"$tmp/net/usb0/operstate"
printf 'Battery\n' >"$tmp/power_supply/battery/type"
printf '1\n' >"$tmp/power_supply/battery/present"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '60\n' >"$tmp/power_supply/battery/capacity"
printf 'USB\n' >"$tmp/power_supply/usb/type"
printf '0\n' >"$tmp/power_supply/usb/online"
printf '100.00 0.00\n' >"$tmp/uptime"
: >"$PB626_TEST_SYSTEMCTL_LOG"
admin suspend-idle
grep -Fxq -- '--no-block --check-inhibitors=yes suspend' "$PB626_TEST_SYSTEMCTL_LOG"
test "$(cat "$tmp/run/pb626-sleep-request")" = 's2idle 0 sleep-idle 100'
admin system-sleep-prepare
admin system-sleep-finish
: >"$PB626_TEST_SYSTEMCTL_LOG"
printf '1\n' >"$tmp/power_supply/usb/online"
admin suspend-idle
platform poweroff-idle
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
# A partial or contradictory scalar must not permit unattended suspend.
for invalid in '0' '0\n1\n' '0 \n' 'unknown\n'; do
    printf '%b' "$invalid" >"$tmp/power_supply/usb/online"
    admin suspend-idle
    platform poweroff-idle
    test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
done
printf '0\n' >"$tmp/power_supply/usb/online"
for link in up dormant unknown testing; do
    printf '%s\n' "$link" >"$tmp/net/wlan0/operstate"
    admin suspend-idle
    platform poweroff-idle
    test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
done
# Reject incomplete, whitespace-modified and contradictory link samples.
for invalid in 'down' 'down \n' ' down\n' 'down\nup\n' 'down\n\n'; do
    printf '%b' "$invalid" >"$tmp/net/wlan0/operstate"
    admin suspend-idle
    test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
done
printf 'down\n' >"$tmp/net/wlan0/operstate"
printf 'up\n' >"$tmp/net/usb0/operstate"
admin suspend-idle
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
# A malformed preference cannot disable the unattended link gate.
for invalid in '0' '0\n\n' '0\n1\n' '0 \n'; do
    printf '%b' "$invalid" >"$tmp/state/idle-network"
    admin suspend-idle
    test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
done
admin idle-network 0
admin suspend-idle
grep -Fxq -- '--no-block --check-inhibitors=yes suspend' "$PB626_TEST_SYSTEMCTL_LOG"
admin system-sleep-prepare
admin system-sleep-finish
admin idle-network 1
: >"$PB626_TEST_SYSTEMCTL_LOG"
printf 'down\n' >"$tmp/net/usb0/operstate"
platform poweroff-idle
grep -Fxq -- '--no-block --check-inhibitors=yes poweroff' "$PB626_TEST_SYSTEMCTL_LOG"
export PB626_TEST_POWEROFF_RC=1
if platform poweroff-idle; then exit 1; fi
unset PB626_TEST_POWEROFF_RC
printf 'up\n' >"$tmp/net/usb0/operstate"
: >"$PB626_TEST_SYSTEMCTL_LOG"
# Explicit suspend does not inherit the conservative automatic link gate.
admin suspend
grep -Fxq -- '--no-block --check-inhibitors=yes suspend' "$PB626_TEST_SYSTEMCTL_LOG"
test "$(cat "$tmp/run/pb626-sleep-request")" = 's2idle 0 sleep-now 100'
admin system-sleep-prepare
admin system-sleep-finish
: >"$PB626_TEST_SYSTEMCTL_LOG"
printf 'down\n' >"$tmp/net/usb0/operstate"
rm "$tmp/net/wlan0/operstate"
admin suspend-idle
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
printf 'down\n' >"$tmp/net/wlan0/operstate"
# Sleep transition owns sleep -> settings; a busy settings lock must not
# consume the request or claim an active transition.
admin sleep-now s2idle 0
if flock -n "$tmp/state/settings.lock" sh "$tmp/admin" system-sleep-prepare; then exit 1; fi
test "$(cat "$tmp/run/pb626-sleep-request")" = 's2idle 0 sleep-now 100'
test ! -e "$tmp/run/pb626-sleep-active"
admin system-sleep-prepare
admin system-sleep-finish
# A preference operation does not acquire the sleep lock. A second sleep
# request, on the other hand, must be rejected while that lock is held.
flock -n "$tmp/run/pb626-sleep.lock" sh "$tmp/admin" light-level 42
if flock -n "$tmp/run/pb626-sleep.lock" sh "$tmp/admin" sleep-now s2idle 0; then exit 1; fi
test ! -e "$tmp/run/pb626-sleep-request"
: >"$PB626_TEST_SYSTEMCTL_LOG"
# Timed idle sleep: verify the actual RTC transaction and the conservative
# wake attribution, including already armed/unreadable alarms and bad samples.
rtc="$tmp/rtc"
mkdir -p "$rtc/device/power" "$rtc/device/wakeup/wakeup0"
printf 'enabled\n' >"$rtc/device/power/wakeup"
for outcome in confirmed early late no-event service-failure usb; do
    : >"$rtc/wakealarm"
    printf '1001\n' >"$rtc/since_epoch"
    printf '7\n' >"$rtc/device/wakeup/wakeup0/event_count"
    admin sleep-idle deep 3
    admin system-sleep-prepare
    test "$(cat "$rtc/wakealarm")" = 1200
    test "$(cat "$tmp/run/pb626-sleep-alarm")" = '1200 3 7'
    test "$(cat "$tmp/mem_sleep")" = deep
    printf '1201\n' >"$rtc/since_epoch"
    printf '8\n' >"$rtc/device/wakeup/wakeup0/event_count"
    result=success
    case "$outcome" in
        early) printf '1199\n' >"$rtc/since_epoch";;
        late) printf '1216\n' >"$rtc/since_epoch";;
        no-event) printf '7\n' >"$rtc/device/wakeup/wakeup0/event_count";;
        service-failure) result=exit-code;;
        usb) printf '1\n' >"$tmp/power_supply/usb/online";;
    esac
    SERVICE_RESULT="$result" admin system-sleep-finish
    test "$(cat "$rtc/wakealarm")" = 0
    test ! -e "$tmp/run/pb626-sleep-alarm"
    test ! -e "$tmp/run/pb626-sleep-active"
    if [ "$outcome" = confirmed ]; then
        test "$(cat "$tmp/run/pb626-idle-resume")" = 3
        rm "$tmp/run/pb626-idle-resume"
    else
        test ! -e "$tmp/run/pb626-idle-resume"
    fi
    printf '0\n' >"$tmp/power_supply/usb/online"
done
for invalid in occupied unreadable bad-count bad-epoch disabled; do
    : >"$rtc/wakealarm"
    printf '1001\n' >"$rtc/since_epoch"
    printf '7\n' >"$rtc/device/wakeup/wakeup0/event_count"
    printf 'enabled\n' >"$rtc/device/power/wakeup"
    case "$invalid" in
        occupied) printf '1800\n' >"$rtc/wakealarm";;
        unreadable) rm "$rtc/wakealarm"; mkdir "$rtc/wakealarm";;
        bad-count) printf '7\n8\n' >"$rtc/device/wakeup/wakeup0/event_count";;
        bad-epoch) printf 'invalid\n' >"$rtc/since_epoch";;
        disabled) printf 'disabled\n' >"$rtc/device/power/wakeup";;
    esac
    admin sleep-idle deep 3
    if admin system-sleep-prepare; then echo "Accepted RTC $invalid" >&2; exit 1; fi
    admin system-sleep-finish
    test ! -e "$tmp/run/pb626-sleep-alarm"
    test ! -e "$tmp/run/pb626-idle-resume"
    case "$invalid" in
        occupied) test "$(cat "$rtc/wakealarm")" = 1800;;
        unreadable) rmdir "$rtc/wakealarm";;
        *) test ! -s "$rtc/wakealarm";;
    esac
done
: >"$PB626_TEST_SYSTEMCTL_LOG"
# Explicit sleep allows USB; unattended sleep enforces the live VBUS gate.
if admin power-gestures s2idle light 500; then exit 1; fi
if admin power-gestures-status; then exit 1; fi
if admin power-key suspend; then exit 1; fi
if admin power-key-status; then exit 1; fi
: >"$PB626_TEST_SESSION_LOG"
admin session-event power-tap 1
admin session-event power-tap 2
admin session-event sleep
admin session-event wake
admin session-event wake --wait-frame
admin session-event wake-presented
printf '%s\n' 'power-tap 1' 'power-tap 2' sleep wake 'wake --wait-frame' wake-presented >"$tmp/expected-events"
cmp "$tmp/expected-events" "$PB626_TEST_SESSION_LOG"
for invalid in 'power-tap 3' 'power-tap 1 extra' 'sleep extra' 'wake --other' 'wake-presented extra' 'unknown' ''; do
    rc=0; admin session-event $invalid || rc=$?
    test "$rc" = 2
done
cmp "$tmp/expected-events" "$PB626_TEST_SESSION_LOG"
rm "$tmp/session-handler"
admin session-event sleep
admin session-event wake --wait-frame
admin session-event wake-presented
if admin session-event power-tap 1; then exit 1; fi
cmp "$tmp/expected-events" "$PB626_TEST_SESSION_LOG"
# Removed policy commands must not silently save unused preferences.
if admin idle-policy 35 2 0 8 12 20 2 4 8 12 20; then exit 1; fi
if admin idle-policy-status; then exit 1; fi
if admin idle-light 50; then exit 1; fi
printf '100.00 0.00\n' >"$tmp/uptime"
if platform suspend invalid; then exit 1; fi
if platform suspend deep extra; then exit 1; fi
platform suspend deep
grep -Fxq -- '--no-block --check-inhibitors=yes suspend' "$PB626_TEST_SYSTEMCTL_LOG"
admin system-sleep-prepare
test "$(cat "$tmp/mem_sleep")" = deep
admin system-sleep-finish
platform suspend-idle deep
printf '1\n' >"$tmp/power_supply/usb/present"
if admin system-sleep-prepare; then exit 1; fi
admin system-sleep-finish
platform suspend
admin system-sleep-prepare
test "$(cat "$tmp/mem_sleep")" = s2idle
admin system-sleep-finish
platform suspend deep
admin system-sleep-prepare
test "$(cat "$tmp/mem_sleep")" = deep
admin system-sleep-finish
: >"$PB626_TEST_SYSTEMCTL_LOG"
sh "$tmp/platform" suspend-idle deep >"$tmp/suspend-idle.log" 2>&1
test ! -s "$tmp/suspend-idle.log"
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
test ! -e "$tmp/run/pb626-sleep-request"
printf '0\n' >"$tmp/power_supply/usb/present"
platform suspend s2idle
admin system-sleep-prepare
test "$(cat "$tmp/mem_sleep")" = s2idle
admin system-sleep-finish
platform suspend-idle deep
admin system-sleep-prepare
test "$(cat "$tmp/mem_sleep")" = deep
admin system-sleep-finish
# A desktop-requested automatic shutdown retains the board's safety gate.
# A policy veto is a successful no-op, not a command failure.
: >"$PB626_TEST_SYSTEMCTL_LOG"
printf '1\n' >"$tmp/power_supply/usb/online"
platform poweroff-idle
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
printf '0\n' >"$tmp/power_supply/usb/online"
printf 'up\n' >"$tmp/net/wlan0/operstate"
platform poweroff-idle
test ! -s "$PB626_TEST_SYSTEMCTL_LOG"
printf 'down\n' >"$tmp/net/wlan0/operstate"
if platform poweroff-idle extra; then exit 1; fi
platform poweroff-idle
grep -Fxq -- '--no-block --check-inhibitors=yes poweroff' "$PB626_TEST_SYSTEMCTL_LOG"
: >"$PB626_TEST_SYSTEMCTL_LOG"
# Exercise the actual critical-battery transaction without the host's
# power supplies or PID 1. Require repeated discharge before shutdown.
printf 'Battery\n' >"$tmp/power_supply/battery/type"
printf '1\n' >"$tmp/power_supply/battery/present"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '4\n' >"$tmp/power_supply/battery/capacity"
printf 'USB\n' >"$tmp/power_supply/usb/type"
printf '0\n' >"$tmp/power_supply/usb/online"
printf '100.00 0.00\n' >"$tmp/uptime"
printf 'ready\n' >"$tmp/run/pb626-desktop/ready"
# Each switch works independently. Disarming cancels pending confirmation.
admin battery-settings 15 4 0 1
admin battery-check
test -e "$tmp/run/pb626-battery-critical"
test ! -e "$tmp/run/pb626-battery-warning"
admin battery-settings 15 4 0 0
test ! -e "$tmp/run/pb626-battery-critical"
grep -Fxq -- '--no-block stop pb626-battery-confirm.timer' "$PB626_TEST_SYSTEMCTL_LOG"
printf '0\n' >"$tmp/power_supply/battery/capacity"
printf '115.00 0.00\n' >"$tmp/uptime"
: >"$PB626_TEST_SYSTEMCTL_LOG"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
test ! -e "$tmp/run/pb626-battery-warning"
if grep -Eq 'poweroff|battery-confirm|battery-warning' "$PB626_TEST_SYSTEMCTL_LOG"; then exit 1; fi
admin battery-settings 15 4 1 0
admin battery-check
test -e "$tmp/run/pb626-battery-warning"
test ! -e "$tmp/run/pb626-battery-critical"
admin battery-settings 15 4 0 0
admin battery-settings 15 4 1 1
printf '4\n' >"$tmp/power_supply/battery/capacity"
printf '100.00 0.00\n' >"$tmp/uptime"
: >"$PB626_TEST_SYSTEMCTL_LOG"
admin battery-check
grep -Fxq -- '--no-block start pb626-battery-warning.service' "$PB626_TEST_SYSTEMCTL_LOG"
grep -Fxq -- '--no-block start pb626-battery-confirm.timer' "$PB626_TEST_SYSTEMCTL_LOG"
if grep -Fxq -- '--no-block poweroff' "$PB626_TEST_SYSTEMCTL_LOG"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
printf '105.00 0.00\n' >"$tmp/uptime"
admin battery-check
if grep -Fxq -- '--no-block poweroff' "$PB626_TEST_SYSTEMCTL_LOG"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
printf '1\n' >"$tmp/power_supply/usb/online"
printf '112.00 0.00\n' >"$tmp/uptime"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
if grep -Fxq -- '--no-block poweroff' "$PB626_TEST_SYSTEMCTL_LOG"; then
    echo "Unexpected forbidden match in $0" >&2
    exit 1
fi
# A connected source with significant drain must still trigger protection.
printf '%s\n' -5000 >"$tmp/power_supply/battery/current_now"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
printf '%s\n' -30000 >"$tmp/power_supply/battery/current_now"
admin battery-check
test -e "$tmp/run/pb626-battery-critical"
printf '124.00 0.00\n' >"$tmp/uptime"
admin battery-check
grep -Fxq -- '--no-block poweroff' "$PB626_TEST_SYSTEMCTL_LOG"
printf '0\n' >"$tmp/power_supply/battery/current_now"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
: >"$PB626_TEST_SYSTEMCTL_LOG"
printf '112.00 0.00\n' >"$tmp/uptime"
# Missing battery presence also fails closed.
printf '0\n' >"$tmp/power_supply/battery/present"
printf '0\n' >"$tmp/power_supply/usb/online"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
printf '1\n' >"$tmp/power_supply/battery/present"
# Malformed critical-capacity and charger samples must not be interpreted
# as valid discharge or cause an unconfirmed poweroff.
printf '4\n99\n' >"$tmp/power_supply/battery/capacity"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
printf '4\n' >"$tmp/power_supply/battery/capacity"
printf '0\n1\n' >"$tmp/power_supply/usb/online"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
# Missing charger telemetry also fails closed.
rm "$tmp/power_supply/usb/online"
admin battery-check
test ! -e "$tmp/run/pb626-battery-critical"
printf '0\n' >"$tmp/power_supply/usb/online"
admin battery-check
printf '124.00 0.00\n' >"$tmp/uptime"
admin battery-check
grep -Fxq -- '--no-block poweroff' "$PB626_TEST_SYSTEMCTL_LOG"

# Publish usable telemetry and preserve its anchor at orderly shutdown.
printf '99\n' >"$tmp/power_supply/battery/capacity"
printf '1500000\n' >"$tmp/power_supply/battery/charge_full_design"
printf '10000 100\n' >"$tmp/power_supply/battery/axp209_coulomb"
printf '%s\n' -100000 >"$tmp/power_supply/battery/current_now"
admin battery-check
test "$(stat -c %a "$tmp/run/pb626-battery-sample")" = 644
test "$(cut -d' ' -f3-6 "$tmp/run/pb626-battery-sample")" = '10000 100 1500000 99000'
"$tmp/power-policy" charge-reset
test "$(cut -d' ' -f3-6 "$tmp/state/battery-sample")" = '10000 100 1500000 99000'
cp "$tmp/run/pb626-battery-sample" "$tmp/valid-sample"
printf 'bad counter\n' >"$tmp/power_supply/battery/axp209_coulomb"
if "$tmp/power-policy" battery-tick; then exit 1; fi
cmp "$tmp/valid-sample" "$tmp/run/pb626-battery-sample"
printf '10000 100\n' >"$tmp/power_supply/battery/axp209_coulomb"
"$tmp/power-policy" battery-tick
printf '0\n' >"$tmp/power_supply/battery/present"
"$tmp/power-policy" battery-tick
test ! -e "$tmp/run/pb626-battery-sample"
test ! -e "$tmp/state/battery-sample"

# Full-to-low observations: integrate actual counter samples against a
# deterministic virtual clock, independent of the CI runner's boot age.
printf '1\n' >"$tmp/power_supply/battery/present"
printf 'auto 80 0\n' >"$tmp/state/charge-policy"
printf 'auto\n' >"$tmp/power_supply/battery/charge_behaviour"
export PB626_TEST_CLOCK=100000
advance_clock() {
    PB626_TEST_CLOCK=$((PB626_TEST_CLOCK+$1))
    export PB626_TEST_CLOCK
}
health_counts() {
    # Independent directional counters share a single net snapshot.
    printf '%s %s 100\n' "$1" "$2" >"$tmp/power_supply/battery/axp209_coulomb_raw"
    printf '%s 100\n' "$(( ( $1 - $2 ) & 4294967295 ))" >"$tmp/power_supply/battery/axp209_coulomb"
}
health_full() {
    printf 'auto 80 0\n' >"$tmp/state/charge-policy"
    printf 'auto\n' >"$tmp/power_supply/battery/charge_behaviour"
    printf '100\n' >"$tmp/power_supply/battery/capacity"
    printf 'Full\n' >"$tmp/power_supply/battery/status"
    printf '0\n' >"$tmp/power_supply/battery/current_now"
    printf '1\n' >"$tmp/power_supply/usb/online"
    health_counts 30000 10000
    "$tmp/power-policy" battery-tick
    test "$(cut -d' ' -f1-4 "$tmp/run/pb626-battery-health-cycle")" = '0 0 5 0'
}
health_discharge() {
    printf 'Discharging\n' >"$tmp/power_supply/battery/status"
    printf '%s\n' -100000 >"$tmp/power_supply/battery/current_now"
    printf '0\n' >"$tmp/power_supply/usb/online"
    printf '45\n' >"$tmp/power_supply/battery/capacity"
    printf '3800000\n' >"$tmp/power_supply/battery/voltage_now"
    health_counts 30000 15000
    advance_clock "${3:-18000}"
    "$tmp/power-policy" battery-tick
    test "$(cut -d' ' -f1-4 "$tmp/run/pb626-battery-health-cycle")" = '20480000 0 5 0'
    if [ "${2:-}" = bypass ]; then
        "$tmp/power-policy" charge-set bypass 80 0
        printf '1\n' >"$tmp/power_supply/usb/online"
        printf 'Not charging\n' >"$tmp/power_supply/battery/status"
        printf '0\n' >"$tmp/power_supply/battery/current_now"
        advance_clock 1800
        "$tmp/power-policy" battery-tick
        test "$(cut -d' ' -f1-4 "$tmp/run/pb626-battery-health-cycle")" = '20480000 0 5 0'
        # Weak USB source: real cell discharge must still be accumulated.
        printf 'Discharging\n' >"$tmp/power_supply/battery/status"
        printf '%s\n' -100000 >"$tmp/power_supply/battery/current_now"
        health_counts 30000 15100
        advance_clock 600
        "$tmp/power-policy" battery-tick
        test "$(cut -d' ' -f1-4 "$tmp/run/pb626-battery-health-cycle")" = '20889600 0 5 0'
        printf '0\n' >"$tmp/power_supply/usb/online"
        advance_clock 60
        "$tmp/power-policy" battery-tick
        test "$(cut -d' ' -f1-4 "$tmp/run/pb626-battery-health-cycle")" = '20889600 0 5 0'
    fi
    printf '6\n' >"$tmp/power_supply/battery/capacity"
    printf '3500000\n' >"$tmp/power_supply/battery/voltage_now"
    health_counts 30000 "$((30000 - $1))"
    advance_clock 18000
    "$tmp/power-policy" battery-tick
    test "$(cut -d' ' -f2 "$tmp/run/pb626-battery-health-cycle")" = 1
    advance_clock 60
    "$tmp/power-policy" battery-tick
    test ! -e "$tmp/run/pb626-battery-health-cycle"
}
health_full
# Actual AXP209 termination sequence with auto still enabled.
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '%s\n' -1000 >"$tmp/power_supply/battery/current_now"
advance_clock 70
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-health-cycle"
health_discharge 10112 bypass
test "$(cat "$tmp/state/battery-health")" = '1500000 957476 1 2 957476 1 0 0'
health_full
health_discharge 9672
test "$(cat "$tmp/state/battery-health")" = '1500000 978779 2 2 0 0 0 0'
test "$(wc -l <"$tmp/state/battery-observations")" -eq 2
test "$(cat "$tmp/run/pb626-battery-health")" = '1500000 978779 2 2 0'
"$tmp/power-policy" battery-tick
test "$(cut -d' ' -f5 "$tmp/run/pb626-battery-sample")" = 978779

# Charge limit follows the estimated SOC, not a voltage-induced raw rebound.
# The previous measured discharge has left the estimated SOC below 80%.
printf '99\n' >"$tmp/power_supply/battery/capacity"
printf 'Charging\n' >"$tmp/power_supply/battery/status"
printf '100000\n' >"$tmp/power_supply/battery/current_now"
printf '1\n' >"$tmp/power_supply/usb/online"
advance_clock 60
"$tmp/power-policy" battery-tick
test "$("$tmp/power-policy" battery-percent)" -lt 80
"$tmp/power-policy" charge-set limit 80 0
test "$(cat "$tmp/power_supply/battery/charge_behaviour")" = auto

# A transient absence is not a replacement and cannot increase health.
printf '0\n' >"$tmp/power_supply/battery/present"
"$tmp/power-policy" battery-tick
test "$(cat "$tmp/state/battery-health")" = '1500000 978779 2 2 0 0 0 0'
printf '1\n' >"$tmp/power_supply/battery/present"

# A reset must clear both persistent and live state under the board lock.
DOAS_USER=reader admin battery-health-reset
test ! -e "$tmp/state/battery-observations"
test ! -e "$tmp/state/battery-health"
test ! -e "$tmp/run/pb626-battery-health"
test ! -e "$tmp/run/pb626-battery-sample"
test ! -e "$tmp/state/battery-partial"
test ! -e "$tmp/run/pb626-battery-partial"

# Reject active charging, hidden recharge, missing directional telemetry,
# and implausible counter resets even while bypass is selected.
health_full
"$tmp/power-policy" charge-set bypass 80 0
printf 'Not charging\n' >"$tmp/power_supply/battery/status"
health_counts 30010 10020
advance_clock 60
"$tmp/power-policy" battery-tick
test ! -e "$tmp/run/pb626-battery-health-cycle" # 10 counts charge > 300 uAh
health_full
printf 'Charging\n' >"$tmp/power_supply/battery/status"
advance_clock 60
"$tmp/power-policy" battery-tick
test ! -e "$tmp/run/pb626-battery-health-cycle"
health_full
"$tmp/power-policy" charge-set bypass 80 0
printf 'Not charging\n' >"$tmp/power_supply/battery/status"
rm "$tmp/power_supply/battery/axp209_coulomb_raw"
advance_clock 60
"$tmp/power-policy" battery-tick
test ! -e "$tmp/run/pb626-battery-health-cycle"
health_full
"$tmp/power-policy" charge-set bypass 80 0
printf 'Not charging\n' >"$tmp/power_supply/battery/status"
health_counts 1 2
advance_clock 60
"$tmp/power-policy" battery-tick
test ! -e "$tmp/run/pb626-battery-health-cycle"
rm "$tmp/power_supply/battery/axp209_coulomb_raw"
admin battery-health-reset

# Replay the book's Full, termination, loaded low and recovery samples.
health_full
health_counts 15909 14012
advance_clock 60
"$tmp/power-policy" battery-tick
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '%s\n' -1000 >"$tmp/power_supply/battery/current_now"
advance_clock 70
"$tmp/power-policy" battery-tick
printf '0\n' >"$tmp/power_supply/usb/online"
printf '2\n' >"$tmp/power_supply/battery/capacity"
printf '3383600\n' >"$tmp/power_supply/battery/voltage_now"
printf '3448500\n' >"$tmp/power_supply/battery/voltage_ocv"
printf '%s\n' -324000 >"$tmp/power_supply/battery/current_now"
health_counts 15909 28093
advance_clock 38651
"$tmp/power-policy" battery-tick
test ! -e "$tmp/state/battery-health"
printf '3\n' >"$tmp/power_supply/battery/capacity"
printf '3447400\n' >"$tmp/power_supply/battery/voltage_now"
printf '3477100\n' >"$tmp/power_supply/battery/voltage_ocv"
printf '%s\n' -147500 >"$tmp/power_supply/battery/current_now"
health_counts 15909 28138
before_low=$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")
advance_clock 81
"$tmp/power-policy" battery-tick
after_low=$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")
test "$after_low" -lt "$before_low"
test "$after_low" -ge "$((before_low-1100))"
test "$(cut -d' ' -f2-4 "$tmp/state/battery-health")" = '1325546 1 2'
test "$("$tmp/power-policy" battery-percent)" = 14
admin battery-health-reset

# A matching shutdown checkpoint can be consumed only once.
health_full
"$tmp/power-policy" charge-reset
test -s "$tmp/state/battery-health-cycle"
rm "$tmp/run/pb626-battery-sample" "$tmp/run/pb626-battery-health-cycle"
printf '0\n' >"$tmp/power_supply/usb/online"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
advance_clock 60
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-health-cycle"
test ! -e "$tmp/state/battery-health-cycle"
rm "$tmp/power_supply/battery/axp209_coulomb_raw" "$tmp/power_supply/battery/axp209_coulomb"
advance_clock 60
if "$tmp/power-policy" battery-tick; then exit 1; fi
test ! -e "$tmp/run/pb626-battery-health-cycle"
admin battery-health-reset

# Unplug near the end of charging, without ever reporting Full.
printf 'auto 80 0\n' >"$tmp/state/charge-policy"
printf '100\n' >"$tmp/power_supply/battery/capacity"
printf 'Charging\n' >"$tmp/power_supply/battery/status"
printf '87500\n' >"$tmp/power_supply/battery/current_now"
printf '4211900\n' >"$tmp/power_supply/battery/voltage_now"
printf '4194300\n' >"$tmp/power_supply/battery/voltage_ocv"
printf '1\n' >"$tmp/power_supply/usb/online"
health_counts 30329 28145
advance_clock 60
"$tmp/power-policy" battery-tick
printf '0\n' >"$tmp/power_supply/usb/online"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '%s\n' -120000 >"$tmp/power_supply/battery/current_now"
printf '4166800\n' >"$tmp/power_supply/battery/voltage_now"
health_counts 30347 28145
advance_clock 69
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-partial"
test ! -e "$tmp/run/pb626-battery-health-cycle"
printf '3\n' >"$tmp/power_supply/battery/capacity"
printf '3447400\n' >"$tmp/power_supply/battery/voltage_now"
printf '3477100\n' >"$tmp/power_supply/battery/voltage_ocv"
health_counts 30347 42271
advance_clock 38000
"$tmp/power-policy" battery-tick
test ! -e "$tmp/state/battery-health"
advance_clock 60
"$tmp/power-policy" battery-tick
test "$(cut -d' ' -f2-4 "$tmp/state/battery-health")" = '1325546 1 1'
rm "$tmp/power_supply/battery/axp209_coulomb_raw"
admin battery-health-reset

# Learn from actual partial charging/discharging intervals, with independent
# rested raw/OCV endpoints. No full-charge flag or low endpoint is supplied.
printf 'limit 80 0\n' >"$tmp/state/charge-policy"
printf 'auto\n' >"$tmp/power_supply/battery/charge_behaviour"
partial_rest() {
    printf '%s\n' "$1" >"$tmp/power_supply/battery/capacity"
    printf '%s\n' "$2" >"$tmp/power_supply/battery/voltage_now"
    printf '%s\n' "$2" >"$tmp/power_supply/battery/voltage_ocv"
    printf '0\n' >"$tmp/power_supply/battery/current_now"
    printf 'Not charging\n' >"$tmp/power_supply/battery/status"
    printf '1\n' >"$tmp/power_supply/usb/online"
    printf '%s 100\n' "$3" >"$tmp/power_supply/battery/axp209_coulomb"
    advance_clock 60
    "$tmp/power-policy" battery-tick
    i=0
    while [ "$i" -lt 32 ]; do
        advance_clock 60
        "$tmp/power-policy" battery-tick
        i=$((i+1))
    done
}
partial_move() {
    printf '%s\n' "$1" >"$tmp/power_supply/battery/current_now"
    printf '%s\n' "$2" >"$tmp/power_supply/battery/status"
    printf '%s\n' "$3" >"$tmp/power_supply/usb/online"
    printf '%s 100\n' "$4" >"$tmp/power_supply/battery/axp209_coulomb"
    advance_clock 18000
    "$tmp/power-policy" battery-tick
}
# A continuous 13-hour discharge is still direct evidence.
health_full
health_discharge 10112 normal 28800
test "$(cat "$tmp/state/battery-health")" = '1500000 957476 1 2 957476 1 0 0'
admin battery-health-reset

# A relaxed bypass can drift without any measured throughput. Reject a
# transient dip for SOC, then correct a persistent loss without learning wear.
printf '1500000 1300000 6 2 0 0 0 0\n' >"$tmp/state/battery-health"
health_full
"$tmp/power-policy" charge-set bypass 80 0
partial_rest 100 4190000 20000
test -s "$tmp/run/pb626-battery-sample.rest"
test -s "$tmp/run/pb626-battery-health-cycle"
test -s "$tmp/run/pb626-battery-partial"
rest_tick() {
    printf '%s\n' "$1" >"$tmp/power_supply/battery/capacity"
    printf '%s\n' "$2" >"$tmp/power_supply/battery/voltage_now"
    printf '%s\n' "$2" >"$tmp/power_supply/battery/voltage_ocv"
    advance_clock 60
    "$tmp/power-policy" battery-tick
}
rest_tick 92 4190000
rest_tick 100 4100000
test -s "$tmp/run/pb626-battery-health-cycle"
rest_tick 92 4100000
test -s "$tmp/run/pb626-battery-health-cycle"
test -s "$tmp/run/pb626-battery-partial"
rest_tick 100 4190000
test "$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")" = 100000
rest_tick 92 4100000
rest_tick 92 4100000
test "$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")" = 100000
rest_tick 92 4100000
test "$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")" = 99900
test "$(cat "$tmp/state/battery-health")" = '1500000 1300000 6 2 0 0 0 0'
test ! -e "$tmp/state/battery-observations"
admin battery-health-reset
test ! -e "$tmp/run/pb626-battery-sample.rest"

# Checkpoints preserve the measured idle drift across a reboot.
health_full
"$tmp/power-policy" charge-set bypass 80 0
printf 'Not charging\n' >"$tmp/power_supply/battery/status"
printf '98\n' >"$tmp/power_supply/battery/capacity"
advance_clock 4000
"$tmp/power-policy" battery-tick
"$tmp/power-policy" charge-reset
test "$(cut -d' ' -f11 "$tmp/state/battery-health-cycle")" = -2
rm "$tmp/run/pb626-battery-sample" "$tmp/run/pb626-battery-health-cycle"
PB626_TEST_CLOCK=10
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-health-cycle"
advance_clock 3300
"$tmp/power-policy" battery-tick
test "$(cut -d' ' -f11 "$tmp/run/pb626-battery-health-cycle")" = -2
test ! -e "$tmp/state/battery-health"
admin battery-health-reset

# Ten daily reading sessions with 23 hours of actual suspend between them.
# Five points of unmetered drift must not be mistaken for battery wear.
health_full
printf '0\n' >"$tmp/power_supply/usb/online"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
printf '%s\n' -116500 >"$tmp/power_supply/battery/current_now"
printf '3800000\n' >"$tmp/power_supply/battery/voltage_now"
printf '3850000\n' >"$tmp/power_supply/battery/voltage_ocv"
export PB626_TEST_SLEEP=0
day=1
level=100
while [ "$day" -le 10 ]; do
    level=$((level-9))
    printf '%s\n' "$level" >"$tmp/power_supply/battery/capacity"
    health_counts 30000 "$((10000+day*1280))"
    advance_clock 3600
    "$tmp/power-policy" charge-suspend
    if [ "$day" -le 5 ]; then level=$((level-1)); fi
    printf '%s\n' "$level" >"$tmp/power_supply/battery/capacity"
    PB626_TEST_SLEEP=$((PB626_TEST_SLEEP+82800))
    advance_clock 82800
    "$tmp/power-policy" battery-tick
    test -s "$tmp/run/pb626-battery-health-cycle"
    day=$((day+1))
done
printf '3450000\n' >"$tmp/power_supply/battery/voltage_now"
printf '3480000\n' >"$tmp/power_supply/battery/voltage_ocv"
advance_clock 60
"$tmp/power-policy" battery-tick
advance_clock 60
"$tmp/power-policy" battery-tick
test "$(cut -d' ' -f2-4 "$tmp/state/battery-health")" = '1294538 1 2'
admin battery-health-reset
unset PB626_TEST_SLEEP

# A quiet week at a stable level must not erase a partial anchor.
printf 'limit 80 0\n' >"$tmp/state/charge-policy"
printf 'auto\n' >"$tmp/power_supply/battery/charge_behaviour"
health_counts 30000 10000
partial_rest 80 4050000 20000
advance_clock 604800
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-partial"
health_counts 30000 14944
partial_move -100000 Discharging 0 15056
partial_rest 30 3750000 15056
test "$(cut -d' ' -f2-4 "$tmp/state/battery-health")" = '900027 1 1'
admin battery-health-reset

# A rested intermediate endpoint is a fallback, not a second vote
# for the same full discharge. No charging occurs in USB bypass.
for cycle in 1 2; do
    printf '4190000\n' >"$tmp/power_supply/battery/voltage_now"
    printf '4190000\n' >"$tmp/power_supply/battery/voltage_ocv"
    health_full
    health_counts 30000 15712
    partial_move -100000 Discharging 0 14288
    "$tmp/power-policy" charge-set bypass 80 0
    partial_rest 60 3900000 14288
    test -s "$tmp/run/pb626-battery-health-cycle"
    test "$(cut -d' ' -f17 "$tmp/run/pb626-battery-partial")" = 1299797
    if [ "$cycle" = 1 ]; then test ! -e "$tmp/state/battery-observations"; fi
    health_counts 30000 23568
    printf '5\n' >"$tmp/power_supply/battery/capacity"
    printf '3450000\n' >"$tmp/power_supply/battery/voltage_now"
    printf '3480000\n' >"$tmp/power_supply/battery/voltage_ocv"
    partial_move -100000 Discharging 0 6432
    advance_clock 60
    "$tmp/power-policy" battery-tick
    test "$(cut -d' ' -f3-4 "$tmp/state/battery-health")" = "$cycle 2"
    test "$(wc -l <"$tmp/state/battery-observations")" -eq "$cycle"
    # 3900 mV is bin 24. Thirty identical minutes yield one point.
    test "$(cut -d' ' -f77 "$tmp/state/battery-cell")" = 3900000
    test "$(cut -d' ' -f79 "$tmp/state/battery-cell")" = "$cycle"
done
# With a confirmed curve, a quiet bypass approaches the measured point
# gradually even when there is no change in either hardware counter.
printf '4190000\n' >"$tmp/power_supply/battery/voltage_now"
printf '4190000\n' >"$tmp/power_supply/battery/voltage_ocv"
health_full
health_counts 30000 16000
partial_move -100000 Discharging 0 14000
"$tmp/power-policy" charge-set bypass 80 0
before=$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")
partial_rest 60 3900000 14000
after=$(cut -d' ' -f6 "$tmp/run/pb626-battery-sample")
test "$after" -gt "$before"
test "$after" -le "$((before+3300))"
test "$(wc -l <"$tmp/state/battery-observations")" -eq 2
admin battery-health-reset
test ! -e "$tmp/state/battery-cell"
test ! -e "$tmp/run/pb626-battery-sample.trace"
test ! -e "$tmp/run/pb626-battery-sample.settle"
printf 'limit 80 0\n' >"$tmp/state/charge-policy"
printf 'auto\n' >"$tmp/power_supply/battery/charge_behaviour"

# Short discharges are held until measured recharge. A single 80->60
# interval and repeated resting samples must never be several votes.
short_in=30000
short_out=10000
for leg in 1 2 3; do
    health_counts "$short_in" "$short_out"
    partial_rest 80 4050000 20000
    short_out=$((short_out+2856))
    health_counts "$short_in" "$short_out"
    partial_move -100000 Discharging 0 17144
    partial_rest 60 3900000 17144
    test ! -e "$tmp/state/battery-observations"
    short_in=$((short_in+2856))
    health_counts "$short_in" "$short_out"
    partial_move 100000 Charging 1 20000
    if [ "$leg" -lt 3 ]; then
        test "$(cut -d' ' -f6 "$tmp/run/pb626-battery-health")" = "$leg"
        test ! -e "$tmp/state/battery-observations"
    fi
done
test "$(cat "$tmp/state/battery-health")" = '1500000 1300000 1 1 0 0 1300000 1 v2 0 0 0 0 0 0 16384 0 0 0 0'
test "$(wc -l <"$tmp/state/battery-observations")" -eq 1
admin battery-health-reset

# A plausible net discharge hides substantial charging in the same interval.
health_counts 30000 10000
partial_rest 80 4050000 20000
health_counts 33000 17944
partial_move -100000 Discharging 0 15056
partial_rest 30 3750000 15056
test ! -e "$tmp/state/battery-health"
rm "$tmp/power_supply/battery/axp209_coulomb_raw"
admin battery-health-reset
partial_rest 80 4050000 20000
test -s "$tmp/run/pb626-battery-partial"
# Checkpoint the anchor and recover it after an orderly boot.
"$tmp/power-policy" charge-reset
test -s "$tmp/state/battery-partial"
# Upgrade a version 4 checkpoint from the previous firmware.
cut -d' ' -f1-15 "$tmp/state/battery-partial" | sed 's/^5 /4 /' >"$tmp/old-partial"
cp "$tmp/old-partial" "$tmp/state/battery-partial"
rm "$tmp/run/pb626-battery-sample" "$tmp/run/pb626-battery-partial"
PB626_TEST_CLOCK=10
"$tmp/power-policy" battery-tick
test -s "$tmp/run/pb626-battery-partial"
test ! -e "$tmp/state/battery-partial"
partial_move -100000 Discharging 0 15056
partial_rest 30 3750000 15056
test "$(cut -d' ' -f3,4 "$tmp/state/battery-health")" = '1 1'
partial_move 100000 Charging 1 20000
partial_rest 80 4050000 20000
test "$(cut -d' ' -f3,4 "$tmp/state/battery-health")" = '2 1'
partial_move -100000 Discharging 0 15056
partial_rest 30 3750000 15056
test "$(cut -d' ' -f3,4 "$tmp/state/battery-health")" = '3 1'
learned=$(cut -d' ' -f2 "$tmp/state/battery-health")
test "$learned" -ge 899000 && test "$learned" -le 901000
advance_clock 60
"$tmp/power-policy" battery-tick
test "$(cut -d' ' -f5 "$tmp/run/pb626-battery-sample")" = "$learned"
# Repeated readings at the same endpoint do not create another observation.
test "$(cut -d' ' -f3 "$tmp/state/battery-health")" = 3
admin battery-health-reset
test ! -e "$tmp/state/battery-health"
test ! -e "$tmp/run/pb626-battery-partial"
unset PB626_TEST_CLOCK

python3 scripts/experiments/battery-history.py --self-test

# Verify separate raw counters, measured cell/USB current and bounded history.
printf 'auto 80 0\n' >"$tmp/state/charge-policy"
printf '80\n' >"$tmp/power_supply/battery/capacity"
printf 'Charging\n' >"$tmp/power_supply/battery/status"
printf '100000\n' >"$tmp/power_supply/battery/current_now"
printf '4100000\n' >"$tmp/power_supply/battery/voltage_now"
printf '4000000\n' >"$tmp/power_supply/battery/voltage_ocv"
printf '5000000\n' >"$tmp/power_supply/usb/voltage_now"
printf '230000\n' >"$tmp/power_supply/usb/current_now"
printf '20000 100\n' >"$tmp/power_supply/battery/axp209_coulomb"
printf '30000 10000 100\n' >"$tmp/power_supply/battery/axp209_coulomb_raw"
printf '1\n' >"$tmp/power_supply/usb/online"
export PB626_TEST_CLOCK=100000
"$tmp/power-policy" battery-tick
test -s "$tmp/state/battery-history.csv"
python3 - "$tmp/state/battery-history.csv" <<'PY'
import csv,sys
with open(sys.argv[1]) as f:
    row=list(csv.DictReader(f))[-1]
assert row["charge_count"]=="30000" and row["discharge_count"]=="10000"
assert row["current_uA"]=="100000" and row["usb_current_uA"]=="230000"
assert row["voltage_uV"]=="4100000" and row["status"]=="charging"
PY
size=$(wc -c <"$tmp/state/battery-history.csv")
advance_clock 10
"$tmp/power-policy" battery-tick
test "$(wc -c <"$tmp/state/battery-history.csv")" = "$size"
truncate -s 524288 "$tmp/state/battery-history.csv"
advance_clock 60
"$tmp/power-policy" battery-tick
test -s "$tmp/state/battery-history.csv.1"
test "$(wc -c <"$tmp/state/battery-history.csv")" -lt 2048
printf '0\n' >"$tmp/power_supply/battery/current_now"
printf 'Not charging\n' >"$tmp/power_supply/battery/status"
advance_clock 10
"$tmp/power-policy" battery-tick
size=$(wc -c <"$tmp/state/battery-history.csv")
advance_clock 60
"$tmp/power-policy" battery-tick
test "$(wc -c <"$tmp/state/battery-history.csv")" = "$size"
printf 'Discharging\n' >"$tmp/power_supply/battery/status"
advance_clock 10
"$tmp/power-policy" battery-tick
test "$(tail -1 "$tmp/state/battery-history.csv" | cut -d, -f15)" = discharging
printf '0\n' >"$tmp/power_supply/battery/present"
"$tmp/power-policy" battery-tick
test "$(tail -1 "$tmp/state/battery-history.csv" | cut -d, -f15)" = absent
printf '1\n' >"$tmp/power_supply/battery/present"
python3 scripts/experiments/battery-history.py "$tmp/state/battery-history.csv" >"$tmp/history-summary.json"
test -s "$tmp/history-summary.json"
admin battery-health-reset
test ! -e "$tmp/state/battery-history.csv"
test ! -e "$tmp/state/battery-history.csv.1"
unset PB626_TEST_CLOCK

# Session appearance is no longer part of the privileged board interface.
if admin shutdown-image-status; then exit 1; fi
if admin shutdown-image-save; then exit 1; fi
echo "Debian frontlight persistence, native settings and battery policy passed"
