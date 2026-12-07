#!/usr/bin/env python3
"""Stable rootfs path/metadata inventory. Never open file contents or extract archives."""
import argparse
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
                children = sorted(files, key=lambda item: item.name)
            for child in children:
                yield from visit(child.path, child.name if name == "." else name+"/"+child.name)
    return visit(root, ".")


def archive_entries(archive):
    kinds = {
        tarfile.REGTYPE: "-", tarfile.AREGTYPE: "-", tarfile.LNKTYPE: "-",
        tarfile.DIRTYPE: "d", tarfile.SYMTYPE: "l", tarfile.FIFOTYPE: "p",
        tarfile.CHRTYPE: "c", tarfile.BLKTYPE: "b",
    }
    # Stream old rootfs archives without unpacking them or trusting member paths.
    with tarfile.open(archive, "r|*") as tar:
        for member in tar:
            path = member.name
            while path.startswith("./"):
                path = path[2:]
            path = path.rstrip("/") or "."
            if path.startswith("/") or ".." in path.split("/"):
                raise ValueError(f"Invalid archive member: {path!r}")
            kind = kinds.get(member.type)
            if kind is None:
                raise ValueError(f"Unsupported archive member: {path!r}")
            yield entry(path, kind, member.mode, member.uid, member.gid,
                        member.linkname if kind == "l" else "")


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
    args = parser.parse_args()
    entries = tree_entries(args.tree) if args.tree else archive_entries(args.archive)
    for row in inventory(entries):
        print(row)


if __name__ == "__main__":
    main()
