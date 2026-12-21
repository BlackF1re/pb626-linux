#!/usr/bin/env python3
"""Bounded on-battery A/B/A probe of the PB626 external MUSB device port.

Run via systemd-run, never from the ACM login itself. Copy reading-idle.py
alongside this script. Use --restore for independent recovery after a kill.
"""
import argparse
from pathlib import Path
import runpy
import signal
import subprocess
import time

idle = runpy.run_path(str(Path(__file__).with_name("reading-idle.py")))
DEVICE = "1c13000.usb"
BUS = Path("/sys/bus/platform")
PORT = BUS / "devices" / DEVICE
DRIVER = BUS / "drivers/musb-sunxi"
GADGET = Path("/sys/kernel/config/usb_gadget/pb626")
UDC = GADGET / "UDC"
PENDING = Path("/run/pb626-musb-probe")
DDR_PENDING = Path("/run/pb626-musb-ddr")
USB = idle["USB"]
POWER = Path("/sys/class/video4linux/video0/device/power")
FLAGS = ("usb-locked", "usb-charge-only", "hid-mode", "usb-sleep-udc")
SYMBOLS = Path("/proc/kallsyms")
TAINT = Path("/proc/sys/kernel/tainted")


def require_safe_driver():
    if int(TAINT.read_text()) & 128:
        raise RuntimeError("Kernel oops detected, reboot before touching MUSB")
    with SYMBOLS.open() as symbols:
        if not any(line.split()[2:3] == ["sunxi_musb_unregister_phy"] for line in symbols):
            raise RuntimeError("Missing MUSB PHY lifetime fix")


def allowed():
    cfg = GADGET / "configs/c.1"
    return (not any(Path("/run/pb626-" + flag).exists() for flag in FLAGS)
            and [p.name for p in cfg.iterdir() if p.is_symlink()] == ["acm.usb0"])


def controllers():
    return [p.name for p in Path("/sys/class/udc").glob("musb-hdrc.*")
            if PORT.resolve(strict=True) in p.resolve(strict=True).parents]


def bound():
    return (PORT / "driver").resolve() == DRIVER.resolve(strict=True)


def stop_ddr():
    try:
        (idle["IDLE"] / "state2/disable").write_text("1")
    finally:
        idle["debug"]("trial").write_text("0")
    DDR_PENDING.unlink()


def restore():
    if DDR_PENDING.exists():
        stop_ddr()
    if not PENDING.exists():
        return
    require_safe_driver()
    idle["idle_states"]()
    for _ in range(15):
        try:
            if not bound():
                (DRIVER / "bind").write_text(DEVICE + "\n")
            names = controllers()
            if bound() and len(names) == 1:
                if not allowed():
                    print("Port restored. Gadget policy changed, leaving binding alone.")
                    PENDING.unlink()
                    return
                if not UDC.read_text().strip():
                    UDC.write_text(names[0] + "\n")
                    if not allowed():
                        UDC.write_text("\n")
                        continue
                if UDC.read_text().strip() == names[0]:
                    PENDING.unlink()
                    print("UDC bound, host enumeration unverified", names[0], flush=True)
                    return
        except OSError as exc:
            print("Retrying restore", exc, flush=True)
        time.sleep(1)
    raise RuntimeError("USB recovery pending, rerun --restore or reboot")


def check():
    if not unplugged() or not allowed():
        raise RuntimeError("Cable or policy changed")


def unplugged():
    return all(p.read_text().strip() == "0" for p in (USB, USB.with_name("present")))


def console():
    if not (bound() and allowed() and controllers() == [UDC.read_text().strip()]
            and subprocess.check_output(["/usr/libexec/pb626-usb", "mode"]).strip() == b"Console"):
        raise RuntimeError("Expected project ACM console on the external device port")


def park():
    require_safe_driver()
    idle["idle_states"]()
    console()
    check()
    PENDING.touch(mode=0o600, exist_ok=False)
    UDC.write_text("\n")
    check()
    if UDC.read_text().strip() or not bound():
        raise RuntimeError("Failed to detach console")
    # sunxi_musb_exit drops PHY0 and OTG clock references via the drivers.
    # Never unbind the shared PHY provider or touch EHCI/OHCI or Wi-Fi rails.
    (DRIVER / "unbind").write_text(DEVICE + "\n")
    if (PORT / "driver").exists() or controllers():
        raise RuntimeError("MUSB still present")


def clocks():
    root = Path("/sys/kernel/debug/clk")
    return tuple(int((root / name / "clk_enable_count").read_text())
                 for name in ("ahb-otg", "usb-phy0", "ahb-ehci", "ahb-ohci"))


def measure(seconds, light, expected):
    check()
    time.sleep(3)
    if clocks() != expected:
        raise RuntimeError(f"Unexpected OTG, PHY, EHCI, OHCI references {clocks()}")
    a = idle["sample"](POWER)
    for _ in range(seconds):
        time.sleep(1)
        check()
    b = idle["sample"](POWER)
    if clocks() != expected or idle["lighting"]() != light:
        raise RuntimeError("Clock or lighting change")
    ma, active, parked = idle["measure"](a, b, stationary=True)
    print(f"{expected=} {ma=:.2f} {active=} {parked=} raw={a[2]}->{b[2]}", flush=True)
    return ma, active / (active + parked), 32768 / a[2][2] / (b[0] - a[0])


def interval(seconds, light, expected, profile):
    if not profile:
        return measure(seconds, light, expected)
    check()
    if clocks() != expected:
        raise RuntimeError("Unexpected clocks before DDR qualification")
    state = idle["idle_states"]()[1]
    debug = idle["debug"]
    DDR_PENDING.touch(mode=0o600, exist_ok=False)
    try:
        idle["qualify"](POWER, profile, light)
        check()
        if int(debug("profile").read_text()) != profile or int(debug("faults").read_text()):
            raise RuntimeError("DDR qualification failed")
        debug("budget").write_text(str(1000 * (seconds + 10)))
        start = int((state / "time").read_text())
        (state / "disable").write_text("0")
        result = measure(seconds, light, expected)
        residency = (int((state / "time").read_text()) - start) / 1e6
        print(f"{profile=} DDR idle {residency:.2f}s including settling", flush=True)
        if (residency < seconds * 0.75 or not int(debug("budget").read_text())
                or int(debug("faults").read_text()) or int(debug("profile").read_text()) != profile):
            raise RuntimeError("Invalid DDR interval")
        return result
    finally:
        stop_ddr()


def comparison(a, b, c):
    delta = (a[0] + c[0]) / 2 - b[0]
    drift = c[0] - a[0]
    bound = (a[2] + c[2]) / 2 + b[2]
    duty = [x[1] for x in (a, b, c)]
    matched = max(duty) - min(duty) <= 0.01
    resolved = abs(delta) > bound + abs(drift) / 2
    label = "USB on minus off" if matched and resolved else "Inconclusive USB comparison"
    return (f"{label} {delta:+.2f} mA, counter bound {bound:.2f} mA, "
            f"baseline drift {drift:+.2f} mA, panel matched={matched}")


def preflight():
    require_safe_driver()
    if (b"pocketbook,touch-lux-3" not in Path("/proc/device-tree/compatible").read_bytes().split(b"\0")
            or (PORT / "of_node/dr_mode").read_bytes().rstrip(b"\0") != b"peripheral"
            or PENDING.exists() or DDR_PENDING.exists()):
        raise RuntimeError("Wrong board, port mode or outstanding recovery")
    console()
    idle["idle_states"]()
    print("External MUSB", controllers(), "OTG/PHY/EHCI/OHCI", clocks(), "unplugged", unplugged())
    if clocks() != (1, 1, 0, 0):
        raise RuntimeError("Expected device only, Wi-Fi host off")


def run(seconds, profile=None):
    preflight()
    if profile:
        idle["require_profile"](profile)
        if any(int(idle["debug"](k).read_text()) for k in ("profile", "faults")):
            raise RuntimeError("Expected clean DDR state")
    print("Waiting for unplug", flush=True)
    for _ in range(1800):
        if unplugged():
            break
        time.sleep(1)
    else:
        raise TimeoutError
    time.sleep(10)
    light = idle["lighting"]()
    on = (1, 1, 0, 0)
    a = interval(seconds, light, on, profile)
    try:
        park()
        b = interval(seconds, light, (0, 0, 0, 0), profile)
    finally:
        restore()
    console()
    c = interval(seconds, light, on, profile)
    print(comparison(a, b, c), flush=True)


def stop(signum, frame):
    raise SystemExit(128 + signum)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--restore", action="store_true")
    action.add_argument("--preflight", action="store_true")
    action.add_argument("--seconds", type=int, choices=range(60, 301), metavar="60..300")
    parser.add_argument("--profile", type=int, choices=(3, 4), help="Use DDR idle in all three windows")
    args = parser.parse_args()
    if args.preflight:
        preflight()
    elif args.restore:
        restore()
    else:
        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGHUP, stop)
        run(args.seconds, args.profile)
