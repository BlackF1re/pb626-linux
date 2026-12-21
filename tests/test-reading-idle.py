#!/usr/bin/env python3
"""Exercise battery experiments without touching the host's power controls."""
import contextlib
import io
from pathlib import Path
import runpy
import tempfile
import unittest


class ReadingIdleTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        script = Path(__file__).resolve().parents[1] / "scripts/experiments/reading-idle.py"
        self.sweep = runpy.run_path(str(script))["ddr_sweep"]
        self.g = self.sweep.__globals__
        self.g.update(time=self, DEBUG=root, IDLE=root, BACKLIGHT=root, BAT=root,
                      USB=root / "online")
        self.power = root
        self.t = self.raw = 0
        self.profiles = []
        self.inject = None
        self.switches = []
        for i, name in enumerate(("A13-idle", "A13-DDR"), 1):
            state = root / f"state{i}"
            state.mkdir()
            self.switches.append(state / "disable")
            for key, value in dict(name=name, disable=1, usage=0, time=0).items():
                (state / key).write_text(str(value))
        self.light = root / "led/brightness"
        self.light.parent.mkdir()
        self.light.write_text("1")
        for key, value in dict(online=0, status="Discharging", runtime_status="suspended",
                               runtime_active_time=0, pb626_ddr_faults=0, pb626_ddr_trial=0,
                               pb626_ddr_profile=0, pb626_ddr_budget=0).items():
            (root / key).write_text(str(value))
        self.sleep(0)

    def monotonic(self):
        return self.t

    CLOCK_BOOTTIME = 1

    def clock_gettime(self, clock):
        return self.t

    def sleep(self, seconds):
        self.t += seconds
        debug = self.g["debug"]
        profile = debug("trial").read_text()
        if profile != debug("profile").read_text():
            self.profiles.append(profile)
            debug("profile").write_text(profile)
        for i, switch in enumerate(self.switches):
            if switch.read_text() == "1":
                continue
            self.raw += (2 - i) * seconds
            for key, delta in (("usage", seconds * 10), ("time", seconds * 900000)):
                path = switch.parent / key
                path.write_text(str(int(path.read_text()) + int(delta)))
            if i and self.inject:
                self.inject()
        (self.power / "runtime_suspended_time").write_text(str(int(self.t * 1000)))
        (self.power / "axp209_coulomb_raw").write_text(f"0 {int(self.raw)} 100")

    def check_cleanup(self):
        self.assertEqual([p.read_text() for p in self.switches], ["1", "1"])
        for key in ("budget", "trial"):
            self.assertEqual(self.g["debug"](key).read_text(), "0")

    def test_all_profiles(self):
        with contextlib.redirect_stdout(io.StringIO()) as output:
            self.sweep(self.power, 30)
        self.assertEqual(self.profiles, ["1", "2", "3"])
        self.assertEqual(output.getvalue().count("50.0%"), 3)
        self.assertEqual(output.getvalue().count("bound=21.85 mA"), 3)
        self.check_cleanup()

    def test_interruption(self):
        def interrupt():
            raise KeyboardInterrupt
        self.inject = interrupt
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(KeyboardInterrupt):
            self.sweep(self.power, 30)
        self.check_cleanup()

    def test_invalid_interval(self):
        for key in ("online", "pb626_ddr_faults", "led/brightness"):
            with self.subTest(key=key), contextlib.redirect_stdout(io.StringIO()):
                path = self.power / key
                old = path.read_text()
                self.inject = lambda: path.write_text("2")
                with self.assertRaises(RuntimeError):
                    self.sweep(self.power, 30)
                self.check_cleanup()
                path.write_text(old)
                self.g["debug"]("profile").write_text("0")

    def test_counter_wrap(self):
        start = (0, 0, (0, 2**32 - 2, 100), 0, 0)
        end = (10, 10, (0, 1, 100), 0, 10000)
        self.assertAlmostEqual(self.g["measure"](start, end, stationary=True)[0], 98.304)


if __name__ == "__main__":
    unittest.main()
