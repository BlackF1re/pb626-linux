#!/usr/bin/env python3
"""Guard the repository's Markdown conventions, links and a few source facts."""
import csv
from decimal import Decimal
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
REPO = "https://github.com/BlackF1re/pb626-linux/"
docs = [ROOT / p for p in subprocess.check_output(
    ["git", "ls-files", "-z", "*.md"], cwd=ROOT
).decode().split("\0") if p]
errors = []
longest = (0, "")
LINK = re.compile(r"\]\s*\(\s*(?:<([^>\n]+)>|([^)\s]+))(?:\s+[\"'][^\"'\n]*[\"'])?\s*\)")
HEADING = re.compile(r"^\s{0,3}#{1,6}\s+(.+?)\s*#*\s*$")


def visible_lines(text):
    """Keep line numbers; omit fenced code from link/paragraph checks."""
    fence = None
    for line in text.splitlines():
        mark = re.match(r"^\s{0,3}(\x60{3,}|~{3,})", line)
        if mark and (fence is None or mark[1][0] == fence[0] and len(mark[1]) >= len(fence)):
            fence = None if fence else mark[1]
            yield ""
        else:
            yield "" if fence else line


def slug(heading):
    # GitHub-style heading anchors for the headings used in this repository.
    heading = re.sub(r"[*\x60]", "", heading.lower())
    return re.sub(r"[^\w\s-]", "", heading).replace(" ", "-")


def anchors(text):
    result = set()
    for line in visible_lines(text):
        match = HEADING.match(line)
        if match:
            base = slug(match[1])
            candidate, count = base, 1
            while candidate in result:
                candidate = f"{base}-{count}"
                count += 1
            result.add(candidate)
        result.update(re.findall(r'\b(?:id|name)=["\']([^"\']+)["\']', line))
    return result


assert slug("Factory waveform: 14 temperatures × 6 modes") == "factory-waveform-14-temperatures--6-modes"
assert anchors("## Hello\n## Hello\n") == {"hello", "hello-1"}
assert LINK.search("[label\ncontinued](\nfoo.md#section\n)").group(2) == "foo.md#section"

contents = {path: path.read_text(encoding="utf-8") for path in docs}
ids = {path: anchors(text) for path, text in contents.items()}
for path, content in contents.items():
    rel = str(path.relative_to(ROOT))
    lines = list(visible_lines(content))
    prose = "\n".join(lines)
    for match in LINK.finditer(prose):
        target = match[1] or match[2]
        # Ignore external sites and immutable historical links. Current-main
        # GitHub links are checked against the candidate tree, not the network.
        if target.startswith(REPO + "blob/main/"):
            target = "/" + target.removeprefix(REPO + "blob/main/")
        elif target.startswith(REPO + "tree/main/"):
            target = "/" + target.removeprefix(REPO + "tree/main/")
        parsed = urlsplit(target)
        if parsed.scheme or parsed.netloc:
            continue
        raw = unquote(parsed.path)
        dest = (ROOT / raw.lstrip("/") if raw.startswith("/") else path.parent / raw).resolve() if raw else path
        n = prose.count("\n", 0, match.start()) + 1
        if not dest.is_relative_to(ROOT) or not dest.exists():
            errors.append(f"{rel}:{n}: missing link {target}")
        elif parsed.fragment and dest.suffix.lower() == ".md":
            if unquote(parsed.fragment) not in ids.get(dest, set()):
                errors.append(f"{rel}:{n}: missing section {target}")

    paragraph = []
    for n, line in enumerate(lines + [""], 1):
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

# The DVFS explanation is hand-authored; its full numerical table must
# agree with the retained evidence, not another hand-maintained copy.
dvfs = contents[ROOT / "docs/research/DVFS.md"]
rows = {}
for line in dvfs.splitlines():
    if re.match(r"^\| \d+ \|", line):
        row = [v.strip() for v in line.split("|")[1:-1]]
        rows[row[0]] = row[1:]
fields = ("stock_dts_mv", "factory_band_mv", "sha111_s", "sha112_s",
          "lowest_pass_mv", "failed_mv", "short_confirm_mv",
          "individual_mv", "distribution_mv")
with (ROOT / "hardware-lab/results/2026-12-10/dvfs-summary.csv").open(newline="") as fp:
    measured = list(csv.DictReader(fp))
assert len(rows) == len(measured) == 18
for row in measured:
    actual = rows[row["mhz"]]
    assert len(actual) == len(fields)
    for value, field in zip(actual, fields):
        expected = row[field]
        assert (value == "—" if not expected else Decimal(value) == Decimal(expected)), (row["mhz"], field, value, expected)

# Check explicit public diagnostic flags without performing diagnostics.
help_text = subprocess.check_output(
    ["sh", str(ROOT/"diagnostics/pb626-diagnostics"), "--help"], text=True)
for flag in ("--memory", "--power", "--probe", "--inspect", "--soak", "--qualify-suspend"):
    assert flag in help_text and flag in contents[ROOT/"diagnostics/README.md"], flag
# The release guide quotes the sunxi-tools pin; changing it must update the guide.
pin = (ROOT/"scripts/build/sunxi-tools-revision").read_text().strip()
assert pin in contents[ROOT/"docs/user/INSTALL.md"]

if errors:
    raise SystemExit("\n".join(errors))
print(f"PASS: {len(docs)} Markdown files, local links and anchors; longest prose block {longest[0]} words ({longest[1]})")
print("PASS: documented DVFS table, public diagnostic flags and FEL source pin")
