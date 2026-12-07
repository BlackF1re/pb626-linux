#!/usr/bin/env python3
"""Compare the same payload as a live tree and a tar, without device access."""
import importlib.util
import os
from pathlib import Path
import tarfile
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("inventory", Path(__file__).resolve().parents[1]/"scripts/rootfs-inventory.py")
inv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(inv)


class InventoryTests(unittest.TestCase):
    def test_archive_matches_tree(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)/"root"
            root.mkdir()
            (root/"etc").mkdir()
            (root/"etc"/"name with space").write_text("payload")
            (root/"etc"/"name with space").chmod(0o640)
            os.link(root/"etc"/"name with space", root/"hardlink")
            (root/"dangling").symlink_to("/missing")
            os.mkfifo(root/"pipe", 0o600)
            tar = Path(directory)/"root.tar.gz"
            with tarfile.open(tar, "w:gz") as out:
                out.add(root, arcname=".")
            live = list(inv.inventory(inv.tree_entries(root)))
            self.assertEqual(live, list(inv.inventory(inv.archive_entries(tar))))
            self.assertTrue(any('"dangling","l"' in x for x in live))
            self.assertTrue(any('"0640"' in x for x in live))

    def test_reject_ambiguous_inventory(self):
        row = inv.entry("a", "-", 0o644, 0, 0)
        with self.assertRaises(ValueError):
            list(inv.inventory([row, row]))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)/"bad.tar"
            for name in ("../escape", "/", "//", "/absolute", "a/../b"):
                with self.subTest(name=name):
                    with tarfile.open(path, "w") as out:
                        out.addfile(tarfile.TarInfo(name))
                    with self.assertRaises(ValueError):
                        list(inv.archive_entries(path))
            for alias in ("a//b", "a/./b", "././a/b"):
                with self.subTest(alias=alias):
                    with tarfile.open(path, "w") as out:
                        out.addfile(tarfile.TarInfo("a/b"))
                        out.addfile(tarfile.TarInfo(alias))
                    with self.assertRaisesRegex(ValueError, "Duplicate path"):
                        list(inv.inventory(inv.archive_entries(path)))

    def test_normalize_archive_paths(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)/"aliases.tar"
            with tarfile.open(path, "w") as out:
                for name in ("././", "./a//./b", "c/"):
                    member = tarfile.TarInfo(name)
                    member.type = tarfile.DIRTYPE
                    out.addfile(member)
            self.assertEqual([row[0] for row in inv.archive_entries(path)], [".", "a/b", "c"])


if __name__ == "__main__":
    unittest.main()
