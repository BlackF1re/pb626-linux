#!/usr/bin/env python3
"""Check tracked Markdown links and prose blocks; ignore code and tables."""
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
docs = subprocess.check_output(
    ["git", "ls-files", "-z", "*.md"], cwd=ROOT
).decode().split("\0")
errors = []
longest = (0, "")
for rel in filter(None, docs):
    path = ROOT / rel
    content = path.read_text(encoding="utf-8")
    paragraph = []
    fenced = False
    for n, line in enumerate(content.splitlines() + [""], 1):
        if re.match(r"^\s*(```|~~~)", line):
            fenced = not fenced
            continue
        if fenced:
            continue
        for target in re.findall(r"\]\(([^)\s]+)\)", line):
            if target.startswith("#"):
                continue
            parsed = urlsplit(target)
            if parsed.scheme or parsed.netloc:
                continue
            dest = path.parent / unquote(parsed.path)
            if parsed.path and not dest.exists():
                errors.append(f"{rel}:{n}: missing link {target}")
        # Lists are structured blocks; count each item separately, not the
        # whole list. Code and tables are exempt from prose length.
        marker = re.match(r"^\s*(?:[-*+] |\d+\. )", line)
        boundary = not line.strip() or marker or re.match(r"^\s*(?:#|\||<)", line) or line.startswith("    ")
        if boundary:
            if paragraph:
                count = len(" ".join(paragraph).split())
                if count > longest[0]:
                    longest = (count, rel)
                if count > 100:
                    errors.append(f"{rel}:{n}: prose block has {count} words")
                paragraph.clear()
            if marker:
                paragraph.append(line[marker.end():])
        else:
            paragraph.append(line)
if errors:
    raise SystemExit("\n".join(errors))
print(f"PASS: {len(list(filter(None, docs)))} Markdown files; longest prose block {longest[0]} words ({longest[1]})")
