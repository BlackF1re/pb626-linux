# Real-time clock (PCF8563)

The external I2C PCF8563 at 1-0051 is rtc0, not SoC resume scratch
registers. Megi's defconfig disabled RTC_INTF_SYSFS and RTC_INTF_PROC.
The character device already existed. The kernel now explicitly enables
RTC_CLASS, RTC_INTF_DEV, RTC_INTF_SYSFS, RTC_INTF_PROC, RTC_HCTOSYS and
RTC_SYSTOHC, with rtc0 for both clock directions. Keep the RTC in UTC.
Systemd-timesyncd is the normal network clock synchronization mechanism.
No periodic userspace RTC writer or raw I2C access is needed.

Read-only verification on hardware:

```sh
ls -l /dev/rtc*
cat /sys/class/rtc/rtc0/name /sys/class/rtc/rtc0/date /sys/class/rtc/rtc0/time /sys/class/rtc/rtc0/hctosys
cat /proc/driver/rtc
hwclock --show --utc --rtc /dev/rtc0
timedatectl status
```

After checking system time is correct, root may explicitly run
`hwclock --systohc --utc --rtc /dev/rtc0`. Do not set it from an
unsynchronized clock. The pinned DT has no PCF8563 IRQ or proven wake
wiring. The driver does not expose the alarm feature in that case.
Do not invent an interrupt or advertise RTC wake until wiring is
established. Deep resume uses AXP209 and the power key instead.
