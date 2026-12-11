#!/usr/bin/env python3
"""Stable rootfs inventory; optional archive content hashes, never extract."""
import argparse
from collections import Counter
import gzip
import hashlib
import json
import os
from pathlib import Path
import stat
import tarfile


def entry(path, kind, mode, uid, gid, target=""):
    return [path, kind, f"{stat.S_IMODE(mode):04o}", uid, gid, target]


def tree_entries(root):
    def visit(path, name):
        st = os.lstat(path)
        kind = stat.filemode(st.st_mode)[0]
        yield entry(name, kind, st.st_mode, st.st_uid, st.st_gid,
                    os.readlink(path) if kind == "l" else "")
        if kind == "d":
            with os.scandir(path) as files:
                children = list(files)
            for child in children:
                yield from visit(child.path, child.name if name == "." else name+"/"+child.name)
    return visit(root, ".")


def tree_xattrs(root):
    """Nonempty inode xattrs, including ACLs and capabilities, no symlink follow.

    A failure to list or read an attribute is an audit failure, not absence.
    Hash binary values (the ACL and capability encodings are binary).
    """
    for row in tree_entries(root):
        name = row[0]
        path = os.path.join(root, name)
        attrs = sorted(os.listxattr(path, follow_symlinks=False))
        if attrs:
            yield [name, [[attr, hashlib.sha256(os.getxattr(
                path, attr, follow_symlinks=False)).hexdigest()] for attr in attrs]]


def archive_path(path):
    parts = path.split("/")
    if not path or path.startswith("/") or ".." in parts:
        raise ValueError(f"Invalid archive member: {path!r}")
    return "/".join(part for part in parts if part not in ("", ".")) or "."


def archive_entries(archive, hash_contents=False, hardlink_groups=None):
    kinds = {
        tarfile.REGTYPE: "-", tarfile.AREGTYPE: "-", tarfile.LNKTYPE: "-",
        tarfile.DIRTYPE: "d", tarfile.SYMTYPE: "l", tarfile.FIFOTYPE: "p",
        tarfile.CHRTYPE: "c", tarfile.BLKTYPE: "b",
    }
    # Stream archives without unpacking them or trusting member paths.
    # In content mode defer hardlinks until their regular targets are known.
    digests, links, pending = {}, {}, []
    with tarfile.open(archive, "r|*") as tar:
        for member in tar:
            path = archive_path(member.name)
            kind = kinds.get(member.type)
            if kind is None:
                raise ValueError(f"Unsupported archive member: {path!r}")
            row = entry(path, kind, member.mode, member.uid, member.gid,
                        member.linkname if kind == "l" else "")
            if not hash_contents:
                yield row
                continue
            if member.islnk():
                links[path] = archive_path(member.linkname)
                pending.append(row)
                continue
            digest = None
            if member.isreg():
                with tar.extractfile(member) as content:
                    digest = hashlib.file_digest(content, "sha256").hexdigest()
                digests[path] = digest
            device = [member.devmajor, member.devminor] if kind in ("c", "b") else None
            yield row + [digest, device]
    # The regular member chosen by tar as the data carrier depends on
    # traversal order. Compare equivalence classes, not link direction.
    roots, groups = {}, {}
    for row in pending:
        path = row[0]
        target = path
        seen = set()
        while target not in digests and target in links:
            if target in seen:
                raise ValueError(f"Cyclic hardlink: {path!r}")
            seen.add(target)
            target = links[target]
        if target not in digests:
            raise ValueError(f"Missing regular hardlink target: {path!r}")
        digests[path] = digests[target]
        if hardlink_groups is not None:
            root = roots[path] = roots.get(target, target)
            groups.setdefault(root, {root}).add(path)
        yield row + [digests[path], None]
    if hardlink_groups is not None:
        hardlink_groups.update(tuple(sorted(group)) for group in groups.values())


def inventory(entries):
    rows = sorted(entries, key=lambda row: row[0])
    for i, row in enumerate(rows):
        if i and row[0] == rows[i-1][0]:
            raise ValueError(f"Duplicate path: {row[0]!r}")
        yield json.dumps(row, ensure_ascii=True, separators=(",", ":"))


def artifact_inventory(directory):
    directory = Path(directory)
    rows = {}
    hardlink_groups = set()
    for row in archive_entries(directory/"pb626-native-rootfs.tar.gz", True, hardlink_groups):
        if row[0] in rows:
            raise ValueError(f"Duplicate path: {row[0]!r}")
        rows[row[0]] = row
    manifest = directory/"pb626-rootfs-payload.jsonl.gz"
    if manifest.exists():
        with gzip.open(manifest, "rt", encoding="utf-8") as stream:
            emitted = [json.loads(line) for line in stream]
        if emitted != [rows[path][:6] for path in sorted(rows)]:
            raise ValueError(f"Emitted metadata differs from archive: {directory}")
    packages = Counter((directory/"DEBIAN-PACKAGES.txt").read_text().splitlines())
    return rows, packages, manifest.exists(), hardlink_groups


def compare_artifacts(baseline, candidate):
    old, old_packages, old_manifest, old_links = artifact_inventory(baseline)
    new, new_packages, new_manifest, new_links = artifact_inventory(candidate)
    changes = []
    counts = {"added": 0, "removed": 0, "metadata_changed": 0, "contents_changed": 0}
    for path in sorted(old.keys() | new.keys()):
        before, after = old.get(path), new.get(path)
        if before == after:
            continue
        if before is None:
            kinds = ["added"]
        elif after is None:
            kinds = ["removed"]
        else:
            kinds = []
            if before[:6] != after[:6] or before[7] != after[7]:
                kinds.append("metadata_changed")
            if before[6] != after[6]:
                kinds.append("contents_changed")
        for kind in kinds:
            counts[kind] += 1
        changes.append({"path": path, "changes": kinds, "before": before, "after": after})
    yield {"baseline_paths": len(old), "candidate_paths": len(new),
           "baseline_manifest_verified": old_manifest, "candidate_manifest_verified": new_manifest,
           "counts": counts,
           "hardlink_groups_removed": sorted(old_links-new_links),
           "hardlink_groups_added": sorted(new_links-old_links),
           "package_lines_removed": sorted((old_packages-new_packages).elements()),
           "package_lines_added": sorted((new_packages-old_packages).elements())}
    yield from changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--tree")
    group.add_argument("--tree-xattrs", help="compare actual mounted filesystem ACLs and xattrs")
    group.add_argument("--archive")
    group.add_argument("--compare", nargs=2, metavar=("BASELINE", "CANDIDATE"),
                       help="compare two verified native artifact directories")
    parser.add_argument("--hash-contents", action="store_true",
                        help="archive only: append file SHA256 and device numbers")
    parser.add_argument("--hardlink-groups", metavar="FILE",
                        help="archive with --hash-contents: write canonical hardlink groups")
    args = parser.parse_args()
    if args.hardlink_groups and not (args.archive and args.hash_contents):
        parser.error("--hardlink-groups requires --archive and --hash-contents")
    if args.hash_contents and not args.archive:
        parser.error("--hash-contents requires --archive")
    if args.compare:
        for row in compare_artifacts(*args.compare):
            print(json.dumps(row, ensure_ascii=True, separators=(",", ":")))
        return
    groups = set() if args.hardlink_groups else None
    if args.tree_xattrs:
        entries = tree_xattrs(args.tree_xattrs)
    else:
        entries = (tree_entries(args.tree) if args.tree else
                   archive_entries(args.archive, args.hash_contents, groups))
    for row in inventory(entries):
        print(row)
    if groups is not None:
        with open(args.hardlink_groups, "w", encoding="utf-8") as stream:
            for group in sorted(groups):
                print(json.dumps(group, ensure_ascii=True, separators=(",", ":")), file=stream)


if __name__ == "__main__":
    main()
