#!/usr/bin/env python3
"""Assert that docs/open-items.md, the one index of open work, agrees with the two files that hold the detail.

WHY THIS EXISTS
  Open work is recorded where it was found, in docs/todo.md and docs/verification-register.md, thousands of lines each.
  Without an index that can be trusted, every session that asks "what is still open?" reads both again.

WHAT IT CHECKS
  1. Every heading that carries an open marker (see OPEN_MARKS) is covered: a key of the index occurs under it, in the
     heading or in its unit. A tag may be recorded in both files, so a row covers it in either. A finished section has
     its marker changed in the commit that finishes it.
  2. Every row of the census's Table A that announces no closure has its tag in the index.
  3. Every key of the index occurs in the file its row names, so a row cannot outlive the item it points at.
  4. No key is listed twice for the same file, and the tidy log has a dated entry.

  It reads markers and tags, not prose: an open item written into a paragraph with neither is still invisible to it.

Usage:
  uv run python tools/check_open_index.py              # repo root inferred from this file
  uv run python tools/check_open_index.py --selftest   # the rules, on made-up documents
Exit 0 = clean, 1 = the index and a file disagree.
"""
import pathlib
import re
import sys

INDEX = "docs/open-items.md"
FILES = {"todo": "docs/todo.md", "register": "docs/verification-register.md"}
OPEN_MARKS = ("⬜", "🟡", "🔲", "⏳")
CENSUS_TABLE = "### A. Open defects"
HEADING = re.compile(r"^(?:> ?)?(#{2,6}) ")
INDEX_ROW = re.compile(r"^\| (?P<key>.+?) \| (?P<kind>[^|]*) \| (?P<left>[^|]*) \| (?P<needs>[^|]*) \| (?P<file>todo|register) \|$")
LOG_ROW = re.compile(r"^\| (\d{4}-\d{2}-\d{2}) \|")
TAG = re.compile(r"`(\[[^\]`]+\])`")
CLOSED = re.compile(r"✅|⏸|\*\*Done\b|\bFIXED\b|\bREFUTED\b")


def index_rows(text):
    """[(line, key, file name)] of the index; the backticks around a key are not part of it."""
    out = []
    for n, line in enumerate(text.splitlines(), 1):
        m = INDEX_ROW.match(line)
        if m and not m["key"].startswith("---"):
            out.append((n, m["key"].strip().strip("`").strip(), m["file"]))
    return out


def open_headings(lines):
    """[(first line, last line, text)] of the headings with an open marker, 1-based. A quoted heading's unit also ends
    where its blockquote does."""
    heads, code = [], False
    for i, line in enumerate(lines, 1):
        if line.lstrip("> ").startswith("```"):
            code = not code
        m = None if code else HEADING.match(line)
        if m:
            heads.append((i, len(m[1]), line.startswith(">"), line))
    out = []
    for k, (start, level, quoted, text) in enumerate(heads):
        if not any(mark in text for mark in OPEN_MARKS):
            continue
        end = next((s - 1 for s, lv, q, _ in heads[k + 1:] if lv <= level and (quoted or not q)), len(lines))
        if quoted:
            end = next((i - 1 for i in range(start + 1, end + 1) if not lines[i - 1].startswith(">")), end)
        out.append((start, end, text))
    return out


def open_census_rows(lines):
    """[(line, tag)] of Table A's rows whose tag and status cells announce no closure."""
    start = next((i for i, line in enumerate(lines) if line.startswith(CENSUS_TABLE)), None)
    if start is None:
        return None
    out = []
    for i in range(start + 1, len(lines)):
        if lines[i].startswith("#"):
            break
        cells = lines[i].split(" | ")
        tag = TAG.search(cells[0]) if lines[i].startswith("|") else None
        if tag and not CLOSED.search(" | ".join(cells[:3])[:400]):
            out.append((i + 1, tag[1]))
    return out


def problems(index_text, docs):
    """What is wrong, as printable lines. `docs` maps "todo" / "register" to that file's text."""
    bad = []
    rows = index_rows(index_text)
    if not rows:
        return [f"{INDEX}: no row was read; has the table's shape changed?"]
    if not any(LOG_ROW.match(line) for line in index_text.splitlines()):
        bad.append(f"{INDEX}: the tidy log has no dated entry")
    seen = {}
    for n, key, name in rows:
        if (key, name) in seen:
            bad.append(f"{INDEX}:{n}: '{key}' is already listed on line {seen[key, name]}")
        seen.setdefault((key, name), n)
        if key not in docs[name]:
            bad.append(f"{INDEX}:{n}: '{key}' does not occur in {FILES[name]}: the item moved or closed, so drop or fix the row")
    keys = [k for _, k, _ in rows]
    for name, text in docs.items():
        lines = text.splitlines()
        for start, end, head in open_headings(lines):
            unit = "\n".join(lines[start - 1:end])
            if not any(k in unit for k in keys):
                bad.append(f"{FILES[name]}:{start}: marked open, and no row of the index points here: {head[:110]}")
    census = open_census_rows(docs["todo"].splitlines())
    if census is None:
        bad.append(f"{FILES['todo']}: the heading '{CENSUS_TABLE}' is gone; update this script with it")
    known = {k.strip("[]") for k in keys}
    for n, tag in census or []:
        if tag.strip("[]") not in known:
            bad.append(f"{FILES['todo']}:{n}: the census row {tag} is open and has no row in the index")
    return bad


def selftest():
    index = "| 2026-01-02 | x |\n| `[A]` | defect | broken | nothing | todo |\n| `[B]` | live-check | look | a game | register |\n"
    todo = "### A. Open defects\n| `[A]` | LOW | broken | here |\n| `[Z]` | LOW | ✅ **FIXED** | here |\n### ⬜ Open thing\nsee `[A]`\n"
    reg = "## R\n### 🟡 Half done `[B]`\ntext\n### ✅ Done\n"
    cases = [
        ("a matching set is clean", index, todo, reg, 0),
        ("an open heading with no row", index, todo + "### ⬜ New `[N]`\n", reg, 1),
        ("a quoted open heading with no row", index, todo, reg + "> ### ⬜ quoted\n> text\n\n`[B]`\n", 1),
        ("an open census row with no index row", index, todo.replace("| `[Z]`", "| `[Y]` | LOW | broken | here |\n| `[Z]`"), reg, 1),
        ("a row whose item is gone", index + "| `[C]` | idea | want | nothing | todo |\n", todo, reg, 1),
        ("a row listed twice", index + "| `[A]` | defect | again | nothing | todo |\n", todo, reg, 1),
        ("no tidy log", index.split("\n", 1)[1], todo, reg, 1),
        ("no census heading", index, todo.replace("### A. Open defects", "### Open"), reg, 1),
        ("an empty index", "nothing\n", todo, reg, 1),
        ("a heading whose tag the other file's row carries", index, todo + "### ⬜ Same thing `[B]`\n", reg, 0),
        ("a marker inside a code block is text", index, todo + "```\n### ⬜ sample\n```\n", reg, 0),
    ]
    failed = 0
    for name, i, t, r, want in cases:
        got = problems(i, {"todo": t, "register": r})
        if len(got) != want:
            failed += 1
            print(f"SELFTEST FAILED: {name}: {len(got)} problem(s), expected {want}: {got}")
    print(f"check_open_index selftest: {len(cases) - failed} of {len(cases)} passed")
    return 1 if failed else 0


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if "--selftest" in sys.argv:
        return selftest()
    if selftest():
        return 1
    root = pathlib.Path(__file__).resolve().parent.parent
    read = lambda p: (root / p).read_text(encoding="utf-8")
    index = read(INDEX)
    bad = problems(index, {name: read(p) for name, p in FILES.items()})
    for line in bad:
        print("  " + line)
    if bad:
        print(f"CHECK FAILED: {len(bad)} disagreement(s) between {INDEX} and the files it indexes")
        return 1
    print(f"CHECK OK: {len(index_rows(index))} open item(s) indexed; every open heading and census row is covered")
    return 0


if __name__ == "__main__":
    sys.exit(main())
