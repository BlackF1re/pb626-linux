#!/usr/bin/env python3
"""Compare panel parking or CPU idle states on battery."""
import argparse
import signal
import subprocess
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


DEBUG = Path("/sys/kernel/debug")
IDLE = Path("/sys/devices/system/cpu/cpu0/cpuidle")
BACKLIGHT = Path("/sys/class/backlight")


def debug(name):
    return DEBUG / ("pb626_ddr_" + name)


def idle_states():
    states = [IDLE / "state1", IDLE / "state2"]
    if [(s / "name").read_text().strip() for s in states] != ["A13-idle", "A13-DDR"]:
        raise RuntimeError("Unexpected cpuidle driver")
    if any(int((s / "disable").read_text()) != 1 for s in states):
        raise RuntimeError("Start with both experimental states disabled")

    return states


def lighting():
    return {p.parent.name: int(p.read_text()) for p in BACKLIGHT.glob("*/brightness")}


def ddr_trial(power, seconds, profile, expected_light=None, *, compare_bus=False):
    states = idle_states()
    panels = []
    if compare_bus and (profile != 4 or expected_light is None):
        raise ValueError("Bus comparison requires the supervised profile 4 sweep")

    def check():
        if expected_light is not None and lighting() != expected_light:
            raise RuntimeError("Brightness changed during comparison")
        if int(debug("profile").read_text()) != profile or int(debug("faults").read_text()):
            raise RuntimeError("DDR profile not qualified or idle fault detected")

    if not compare_bus:
        check()
    budget = debug("budget")
    currents = []
    steps = []
    try:
        for target in ((3, 4, 3) if compare_bus else (0, profile, 0)):
            if compare_bus:
                profile = target
                qualify(power, profile, expected_light)
            n = int(bool(target))
            state = states[n]
            check()
            sample(power)
            if n:
                budget.write_text(str(1000 * (seconds + 3)))
            (state / "disable").write_text("0")
            time.sleep(2)
            check()
            start = [int((state / k).read_text()) for k in ("usage", "time")]
            first = sample(power)
            deadline = time.monotonic() + seconds
            while True:
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    break
                time.sleep(min(5, remaining))
                check()
                if USB.read_text().strip() != "0":
                    raise RuntimeError("USB reconnected")
            last = sample(power)
            end = [int((state / k).read_text()) for k in ("usage", "time")]
            (state / "disable").write_text("1")
            check()
            ma, active, parked = measure(first, last, stationary=True)
            entries = end[0] - start[0]
            residency = (end[1] - start[1]) / 1e6
            print(f"state{n+1} {profile=} {ma:.2f} mA {entries=} idle={residency:.3f}s "
                  f"panel_ms={active} parked_ms={parked} raw={first[2]}->{last[2]}", flush=True)
            if entries <= 0 or residency <= 0 or parked <= 0:
                raise RuntimeError("Missing idle or panel residency")
            if n and not int(budget.read_text()):
                raise RuntimeError("DDR trial budget exhausted")
            currents.append(ma)
            panels.append(active)
            if compare_bus:
                budget.write_text("0")
                checkpoint(profile, "after-interval")
            steps.append(32768 / first[2][2] / (last[0] - first[0]))
    finally:
        try:
            (states[1] / "disable").write_text("1")
            (states[0] / "disable").write_text("1")
        finally:
            budget.write_text("0")
    baseline = (currents[0] + currents[2]) / 2
    quantization = steps[1] + (steps[0] + steps[2]) / 2
    comparison = "Profile 4 vs 3" if compare_bus else f"Profile {profile} vs A13-idle"
    # Preserve raw intervals across UI updates. Do not infer a saving when
    # panel duty differs by over one percentage point or counts overlap.
    if max(panels) - min(panels) > seconds * 10:
        print(f"{comparison} inconclusive: unmatched panel activity {panels} ms", flush=True)
        return
    if abs(baseline - currents[1]) <= quantization:
        print(f"{comparison} inconclusive: delta={baseline - currents[1]:+.2f} mA "
              f"within counter quantization bound={quantization:.2f} mA", flush=True)
        return
    print(f"{comparison}: {baseline - currents[1]:.2f} mA saved, "
          f"{100 * (1 - currents[1] / baseline):.1f}%, "
          f"baseline drift={currents[2] - currents[0]:+.2f} mA, "
          f"counter quantization bound={quantization:.2f} mA", flush=True)


def require_idle_trial():
    if not debug("idle_entries").exists():
        raise RuntimeError("Old DDR trial uses system suspend. Refusing automatic qualification")


def checkpoint(profile, stage):
    import syslog
    msg = f"pb626-ddr profile={profile} stage={stage} entries={debug('idle_entries').read_text().strip()}"
    print(msg, flush=True)
    syslog.syslog(syslog.LOG_NOTICE, msg)
    subprocess.run(["journalctl", "--sync"], check=True, timeout=15)


def smoke(profile):
    """Checkpoint each isolated phase while the DDR idle state is disabled."""
    require_idle_trial()
    state = idle_states()[1]
    if int(debug("profile").read_text()) or int(debug("faults").read_text()):
        raise RuntimeError("Expected an unqualified, fault-free state")
    light = lighting()
    try:
        checkpoint(profile, "before-bounded")
        debug("trial").write_text(str(profile))
        checkpoint(profile, "after-bounded")
        for count in (1, 10, 50):
            if int(debug("profile").read_text()) != profile:
                raise RuntimeError("Qualification failed")
            checkpoint(profile, f"before-{count}")
            before = int(debug("idle_entries").read_text())
            debug("budget").write_text(str(count))
            (state / "disable").write_text("0")
            try:
                for _ in range(150):
                    time.sleep(0.1)
                    if int(debug("faults").read_text()) or not int(debug("budget").read_text()):
                        break
            finally:
                (state / "disable").write_text("1")
            after = int(debug("idle_entries").read_text())
            if (after - before != count or int(debug("faults").read_text())
                    or lighting() != light):
                raise RuntimeError(f"Failed {count} entries, observed {after - before}")
            checkpoint(profile, f"after-{count}")
    finally:
        debug("trial").write_text("0")


def qualify(power, profile, light):
    sample(power)
    if lighting() != light:
        raise RuntimeError("Brightness changed before qualification")
    checkpoint(profile, "before-bounded")
    debug("trial").write_text(str(profile))
    checkpoint(profile, "after-bounded")
    for _ in range(30):
        time.sleep(1)
        sample(power)
        if (power / "runtime_status").read_text().strip() == "suspended":
            return
    raise RuntimeError("Display did not park after qualification")


def ddr_sweep(power, seconds, compare_bus=False):
    require_idle_trial()
    idle_states()
    if int(debug("profile").read_text()) or int(debug("faults").read_text()):
        raise RuntimeError("Expected unqualified, fault-free DDR state")
    light = lighting()
    if not light:
        raise RuntimeError("No brightness control found")
    print(f"Stationary page, {light=} {seconds=} per interval", flush=True)
    try:
        if compare_bus:
            require_profile(4)
            # First qualify only after the battery/brightness checks.
            return ddr_trial(power, seconds, 4, light, compare_bus=True)
        for profile in (1, 2, 3):
            qualify(power, profile, light)
            ddr_trial(power, seconds, profile, light)
            checkpoint(profile, "after-comparison")
    finally:
        debug("trial").write_text("0")


def require_profile(profile):
    require_idle_trial()
    if profile == 4 and (not debug("max_profile").exists() or
                         int(debug("max_profile").read_text()) < 4):
        raise RuntimeError("Kernel does not advertise DDR profile 4")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--smoke", type=int, choices=(1, 2, 3, 4),
                       help="Run one profile in bounded batches with journal checkpoints")
    group.add_argument("--ddr-all", action="store_true",
                       help="Qualify each DDR profile through idle and run three A/B/A tests")
    group.add_argument("--bus", action="store_true",
                       help="Compare profiles 3/4/3 on battery after smoke testing profile 4")
    group.add_argument("--ddr", type=int, choices=(1, 2, 3, 4),
                       help="Compare A13-idle with an already qualified DDR profile")
    group.add_argument("--cpu", action="store_true",
                        help="Exercise A13-idle on a stationary page, without changing panel delay")
    parser.add_argument("--wait-usb", type=int, default=0, metavar="SECONDS",
                        help="Wait for battery discharge before --ddr-all or --bus")
    parser.add_argument("video", help="E Ink device name, e.g. video0")
    parser.add_argument("--seconds", type=int, default=60, choices=range(20, 601),
                        metavar="20..600")
    args = parser.parse_args()
    if args.bus or args.smoke == 4 or args.ddr == 4:
        require_profile(4)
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
    if args.wait_usb:
        if not (args.ddr_all or args.bus) or not 1 <= args.wait_usb <= 1800:
            parser.error("--wait-usb requires --ddr-all or --bus and 1..1800 seconds")
        deadline = time.monotonic() + args.wait_usb
        while (USB.read_text().strip() != "0" or
               (BAT / "status").read_text().strip() != "Discharging"):
            if time.monotonic() >= deadline:
                raise RuntimeError("Timed out waiting for USB disconnect")
            time.sleep(1)
        time.sleep(10)
    if args.smoke:
        smoke(args.smoke)
        return
    sample(power)
    if args.ddr_all or args.bus:
        ddr_sweep(power, args.seconds, args.bus)
        return
    if args.ddr:
        ddr_trial(power, args.seconds, args.ddr)
        return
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
