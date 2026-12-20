#!/usr/bin/env python3
"""Compare panel parking delays on battery. Turn one page at each prompt."""
import argparse
import signal
import time
from pathlib import Path

BAT = Path("/sys/class/power_supply/axp20x-battery")
USB = Path("/sys/class/power_supply/axp20x-usb/online")
MASK = (1 << 32) - 1


def sample(power):
    if USB.read_text().strip() != "0" or (BAT / "status").read_text().strip() != "Discharging":
        raise RuntimeError("Battery discharge required")
    raw = tuple(map(int, (BAT / "axp209_coulomb_raw").read_text().split()))
    return (time.clock_gettime(time.CLOCK_BOOTTIME), time.monotonic(), raw,
            int((power / "runtime_active_time").read_text()),
            int((power / "runtime_suspended_time").read_text()))


def measure(a, b, stationary=False):
    seconds = b[0] - a[0]
    charge, start, hz = a[2]
    end_charge, end, rate = b[2]
    if (seconds <= 0 or abs(seconds - (b[1] - a[1])) > 0.1 or
            charge != end_charge or rate != hz or hz not in (25, 50, 100, 200)
            or not all(0 <= x <= MASK for x in (charge, start, end))):
        raise ValueError("Interrupted measurement")
    ma = ((end - start) & MASK) * 32768 / hz / seconds
    active, parked = b[3] - a[3], b[4] - a[4]
    if not 0 < ma <= 2000 or min(active, parked) < 0:
        raise ValueError(f"Invalid counters: {ma=} {active=} {parked=}")
    if not stationary and not (active and parked):
        raise ValueError("Missing panel cycle")
    return ma, active, parked


def cpu_trial(power, seconds):
    state = Path("/sys/devices/system/cpu/cpu0/cpuidle/state1")
    switch = state / "disable"
    if (state / "name").read_text().strip() != "A13-idle" or int(switch.read_text()) != 1:
        raise RuntimeError("Expected disabled A13-idle")
    try:
        for disabled in (1, 0, 1):
            sample(power)
            switch.write_text(str(disabled))
            if int(switch.read_text()) != disabled:
                raise RuntimeError("CPU state readback failed")
            time.sleep(2)
            usage = state / "usage"
            before = int(usage.read_text())
            first = sample(power)
            time.sleep(seconds)
            last = sample(power)
            entries = int(usage.read_text()) - before
            print(f"disabled={disabled} entries={entries} start={first} end={last}", flush=True)
            ma, active, parked = measure(first, last, stationary=True)
            if (entries != 0 if disabled else entries <= 0):
                raise RuntimeError("Unexpected A13-idle residency")
            print(f"disabled={disabled} {ma:.2f} mA panel_ms={active} parked_ms={parked}",
                  flush=True)
    finally:
        switch.write_text("1")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpu", action="store_true",
                        help="Exercise A13-idle on a stationary page, without changing panel delay")
    parser.add_argument("video", help="E Ink device name, e.g. video0")
    parser.add_argument("--seconds", type=int, default=60, choices=range(20, 601),
                        metavar="20..600")
    args = parser.parse_args()
    if not args.video.startswith("video") or not args.video[5:].isdigit():
        parser.error("Expected videoN")
    device = Path("/sys/class/video4linux") / args.video
    if "eink" not in (device / "device/driver").resolve(strict=True).name.lower():
        parser.error("Expected E Ink driver")
    power = device / "device/power"
    delay = power / "autosuspend_delay_ms"
    original = int(delay.read_text())
    if original not in (2000, 5000):
        parser.error("Unexpected existing delay")
    def stop(signum, frame):
        raise SystemExit(128 + signum)

    for sig in (signal.SIGHUP, signal.SIGTERM):
        signal.signal(sig, stop)
    sample(power)
    if args.cpu:
        cpu_trial(power, args.seconds)
        return
    try:
        for ms in (5000, 2000, 5000):
            if (power / "runtime_status").read_text().strip() != "suspended":
                raise RuntimeError("Panel must be parked before each interval")
            delay.write_text(str(ms))
            if int(delay.read_text()) != ms:
                raise RuntimeError("Delay readback failed")
            first = sample(power)
            print(f"{ms} ms: turn one page now", flush=True)
            time.sleep(args.seconds)
            ma, active, parked = measure(first, sample(power))
            print(f"{ma:.2f} mA, active {active} ms, parked {parked} ms", flush=True)
    finally:
        delay.write_text(str(original))


if __name__ == "__main__":
    main()
