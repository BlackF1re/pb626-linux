#!/usr/bin/env python3
"""Exercise MUSB probe recovery without touching hardware."""
from pathlib import Path
import runpy
import tempfile
import unittest


class UsbDeviceIdle(unittest.TestCase):
    def setUp(self):
        script = Path(__file__).resolve().parents[1] / "scripts/experiments/usb-device-idle.py"
        self.g = runpy.run_path(str(script))["park"].__globals__
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.connected = True
        self.names = ["musb-hdrc.5.auto"]
        self.policy = True
        self.g.update(SYMBOLS=root / "symbols", TAINT=root / "taint", DDR_PENDING=root / "ddr")
        self.g["SYMBOLS"].write_text("00000000 t sunxi_musb_unregister_phy\n")
        self.g["TAINT"].write_text("0")
        (root / "state2").mkdir()
        self.g["idle"].update(IDLE=root, idle_states=lambda: [None, root / "state2"],
                              debug=lambda name: root / name)
        self.g.update(PORT=root / "port", DRIVER=root, UDC=root / "UDC", USB=root / "online",
                      PENDING=root / "pending", allowed=lambda: self.policy,
                      controllers=lambda: self.names, bound=lambda: self.connected,
                      console=lambda: None, time=self)
        self.g["UDC"].write_text("musb-hdrc.2.auto\n")
        self.g["USB"].write_text("0")
        self.present = root / "present"
        self.present.write_text("0")

    def sleep(self, seconds):
        self.connected = True

    def test_unsafe_kernel(self):
        self.g["SYMBOLS"].write_text("00000000 t sunxi_musb_remove\n")
        with self.assertRaisesRegex(RuntimeError, "lifetime"):
            self.g["park"]()
        self.assertFalse(self.g["PENDING"].exists())

    def test_oops_blocks_rebind(self):
        self.g["TAINT"].write_text("128")
        self.g["PENDING"].touch()
        self.connected = False
        with self.assertRaisesRegex(RuntimeError, "oops"):
            self.g["restore"]()
        self.assertFalse((self.g["DRIVER"] / "bind").exists())

    def test_ddr_cleanup(self):
        root = self.g["DRIVER"]
        def qualify(*args):
            (root / "profile").write_text("3")
            (root / "faults").write_text("0")
            (root / "state2/time").write_text("0")
        def measure(*args):
            self.assertEqual((root / "state2/disable").read_text(), "0")
            raise RuntimeError("Cable")
        self.g["idle"]["qualify"] = qualify
        self.g.update(clocks=lambda: (0,)*4, measure=measure)
        with self.assertRaisesRegex(RuntimeError, "Cable"):
            self.g["interval"](60, {}, (0,)*4, 3)
        self.assertEqual((root / "state2/disable").read_text(), "1")
        self.assertEqual((root / "trial").read_text(), "0")
        self.assertFalse(self.g["DDR_PENDING"].exists())

    def test_cable_refused(self):
        self.present.write_text("1")
        with self.assertRaises(RuntimeError):
            self.g["park"]()
        self.assertFalse(self.g["PENDING"].exists())
        self.assertFalse((self.g["DRIVER"] / "unbind").exists())

    def test_comparison(self):
        compare = self.g["comparison"]
        a = (100, 0.05, 1.37)
        b = (90, 0.05, 1.37)
        self.assertIn("+10.00 mA", compare(a, b, a))
        for mid, end in [((99, 0.05, 1.37), a), ((90, 0.08, 1.37), a),
                         (b, (91, 0.05, 1.37))]:
            self.assertIn("Inconclusive", compare(a, mid, end))

    def test_rebind_new_udc(self):
        self.names = []
        self.g["park"]()
        self.assertEqual((self.g["DRIVER"] / "unbind").read_text(), "1c13000.usb\n")
        self.connected = False
        self.names = ["musb-hdrc.7.auto"]
        self.g["restore"]()
        self.assertEqual((self.g["DRIVER"] / "bind").read_text(), "1c13000.usb\n")
        self.assertEqual(self.g["UDC"].read_text(), "musb-hdrc.7.auto\n")
        self.assertFalse(self.g["PENDING"].exists())

    def test_lock_during_experiment(self):
        self.names = []
        self.g["park"]()
        self.names = ["musb-hdrc.4.auto"]
        self.policy = False
        self.g["restore"]()
        self.assertEqual(self.g["UDC"].read_text().strip(), "")
        self.assertFalse(self.g["PENDING"].exists())

    def test_unbind_failed(self):
        with self.assertRaises(RuntimeError):
            self.g["park"]()
        self.g["restore"]()
        self.assertEqual(self.g["UDC"].read_text(), "musb-hdrc.5.auto\n")


if __name__ == "__main__":
    unittest.main()
