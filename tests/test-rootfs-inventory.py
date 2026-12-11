#!/usr/bin/env python3
"""Compare the same payload as a live tree and a tar, without device access."""
import gzip
import hashlib
import importlib.util
import io
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("inventory", Path(__file__).resolve().parents[1]/"scripts/build/rootfs-inventory.py")
inv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(inv)


class InventoryTests(unittest.TestCase):
    def test_tree_xattrs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            file = root/"file"
            file.touch()
            try:
                os.setxattr(file, "user.pb626-test", b"\x00\xff")
            except OSError as error:
                self.skipTest(f"xattrs unavailable on fixture filesystem: {error}")
            os.link(file, root/"hardlink")
            (root/"symlink").symlink_to("file")
            digest = hashlib.sha256(b"\x00\xff").hexdigest()
            rows = dict(inv.tree_xattrs(root))
            self.assertEqual(rows["file"], [["user.pb626-test", digest]])
            self.assertEqual(rows["hardlink"], rows["file"])
            self.assertNotIn("symlink", rows)
            os.setxattr(file, "user.pb626-test", b"other")
            self.assertNotEqual(dict(inv.tree_xattrs(root))["file"], rows["file"])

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
            hashed = {row[0]: row for row in inv.archive_entries(tar, True)}
            digest = hashlib.sha256(b"payload").hexdigest()
            self.assertEqual(hashed["etc/name with space"][6], digest)
            self.assertEqual(hashed["hardlink"][6], digest)
            self.assertIsNone(hashed["dangling"][6])
            self.assertEqual([row[:6] for _, row in sorted(hashed.items())],
                             sorted(inv.tree_entries(root), key=lambda row: row[0]))
            groups = Path(directory)/"groups.jsonl"
            streamed = subprocess.check_output(
                [sys.executable, inv.__file__, "--archive", "/dev/stdin",
                 "--hash-contents", "--hardlink-groups", str(groups)],
                input=tar.read_bytes())
            self.assertEqual(streamed.decode().splitlines(), list(inv.inventory(hashed.values())))
            self.assertEqual(groups.read_text(), '["etc/name with space","hardlink"]\n')

    def test_streamed_hardlink_targets(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)/"links.tar"
            with tarfile.open(path, "w") as out:
                for name, target in (("first", "./second"), ("second", "file")):
                    member = tarfile.TarInfo(name)
                    member.type = tarfile.LNKTYPE
                    member.linkname = target
                    out.addfile(member)
                member = tarfile.TarInfo("file")
                member.size = 3
                out.addfile(member, io.BytesIO(b"abc"))
                member = tarfile.TarInfo("device")
                member.type = tarfile.CHRTYPE
                member.devmajor, member.devminor = 10, 20
                out.addfile(member)
            groups = set()
            rows = {row[0]: row for row in inv.archive_entries(path, True, groups)}
            self.assertEqual(groups, {("file", "first", "second")})
            self.assertEqual(rows["first"][6], hashlib.sha256(b"abc").hexdigest())
            self.assertEqual(rows["second"][6], rows["file"][6])
            self.assertEqual(rows["device"][7], [10, 20])
            for target in ("missing", "link", "../outside"):
                with self.subTest(target=target):
                    with tarfile.open(path, "w") as out:
                        member = tarfile.TarInfo("link")
                        member.type = tarfile.LNKTYPE
                        member.linkname = target
                        out.addfile(member)
                    with self.assertRaises(ValueError):
                        list(inv.archive_entries(path, True))

    def test_compare_verified_artifact_payloads(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            for name, payload, mode, version in (("old", b"old", 0o644, "1"),
                                                  ("new", b"new", 0o600, "2")):
                root = base/name
                root.mkdir()
                archive = root/"pb626-native-rootfs.tar.gz"
                with tarfile.open(archive, "w:gz") as out:
                    member = tarfile.TarInfo("etc/config")
                    member.mode, member.size = mode, len(payload)
                    out.addfile(member, io.BytesIO(payload))
                    member = tarfile.TarInfo("removed" if name == "old" else "added")
                    out.addfile(member)
                (root/"DEBIAN-PACKAGES.txt").write_text(f"pkg\t{version}\n")
                if name == "new":
                    with gzip.open(root/"pb626-rootfs-payload.jsonl.gz", "wt") as stream:
                        for row in inv.inventory(inv.archive_entries(archive)):
                            stream.write(row+"\n")
            summary, *changes = inv.compare_artifacts(base/"old", base/"new")
            self.assertEqual(summary["counts"], {"added": 1, "removed": 1,
                                                 "metadata_changed": 1, "contents_changed": 1})
            self.assertFalse(summary["baseline_manifest_verified"])
            self.assertTrue(summary["candidate_manifest_verified"])
            self.assertEqual(summary["package_lines_added"], ["pkg\t2"])
            self.assertEqual(summary["package_lines_removed"], ["pkg\t1"])
            self.assertEqual(changes[1]["path"], "etc/config")
            self.assertEqual(changes[1]["changes"], ["metadata_changed", "contents_changed"])
            with gzip.open(base/"new/pb626-rootfs-payload.jsonl.gz", "wt") as stream:
                stream.write("[]\n")
            with self.assertRaisesRegex(ValueError, "Emitted metadata differs"):
                list(inv.compare_artifacts(base/"old", base/"new"))

    def test_compare_hardlink_topology_independent_of_carrier(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            for name, carrier in (("old", "a"), ("reverse", "b"), ("split", None)):
                root = base/name
                root.mkdir()
                with tarfile.open(root/"pb626-native-rootfs.tar.gz", "w:gz") as out:
                    for member_name in ("a", "b"):
                        member = tarfile.TarInfo(member_name)
                        if carrier is not None and member_name != carrier:
                            member.type = tarfile.LNKTYPE
                            member.linkname = carrier
                            out.addfile(member)
                        else:
                            member.size = 3
                            out.addfile(member, io.BytesIO(b"abc"))
                (root/"DEBIAN-PACKAGES.txt").write_text("pkg\t1\n")
            summary, *changes = inv.compare_artifacts(base/"old", base/"reverse")
            self.assertFalse(changes)
            self.assertFalse(summary["hardlink_groups_added"])
            self.assertFalse(summary["hardlink_groups_removed"])
            summary, *changes = inv.compare_artifacts(base/"old", base/"split")
            self.assertFalse(changes)  # bytes and conventional metadata match
            self.assertEqual(summary["hardlink_groups_removed"], [("a", "b")])
            self.assertFalse(summary["hardlink_groups_added"])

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
