#!/usr/bin/env python3
"""Stable rootfs inventory; optional archive content hashes, never extract."""
import argparse
import hashlib
import json
import os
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


def archive_path(path):
    parts = path.split("/")
    if not path or path.startswith("/") or ".." in parts:
        raise ValueError(f"Invalid archive member: {path!r}")
    return "/".join(part for part in parts if part not in ("", ".")) or "."


def archive_entries(archive, hash_contents=False):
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
        yield row + [digests[path], None]


def inventory(entries):
    rows = sorted(entries, key=lambda row: row[0])
    for i, row in enumerate(rows):
        if i and row[0] == rows[i-1][0]:
            raise ValueError(f"Duplicate path: {row[0]!r}")
        yield json.dumps(row, ensure_ascii=True, separators=(",", ":"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--tree")
    group.add_argument("--archive")
    parser.add_argument("--hash-contents", action="store_true",
                        help="archive only: append file SHA256 and device numbers")
    args = parser.parse_args()
    if args.hash_contents and args.tree:
        parser.error("--hash-contents requires --archive")
    entries = tree_entries(args.tree) if args.tree else archive_entries(args.archive, args.hash_contents)
    for row in inventory(entries):
        print(row)


if __name__ == "__main__":
    main()
