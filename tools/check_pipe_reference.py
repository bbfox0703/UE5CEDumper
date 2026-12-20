"""Gate -- docs/pipe-commands.md must describe every pipe command the DLL serves.

    uv run python tools/check_pipe_reference.py [--list] [--skeleton] [--selftest]

WHAT IT REFUSES. `docs/pipe-commands.md` ships in every release (build.ps1 copies it to
`dist\\Pipe-Commands.md`) as the reference an AI client reads before it talks to the
pipe. A reference that trails the DLL is worse than none: the reader trusts it. So the
document is held to the source on four counts:

  1. COMMAND SET. One `### \\`name\\`` section per `CMD_*` string in `dll/src/Renge.h`,
     no section for a command the DLL does not serve, none twice.
  2. REQUEST KEYS. Every top-level request key the command's branch in
     `dll/src/Fern.cpp` reads (`request.value/contains/find/at("k")`, `request["k"]`,
     and the keys of a helper it hands `request` to) is named in backticks in that
     command's section.
  3. RESPONSE KEYS. Every key the branch assigns on the payload it passes to
     `Renge::MakeResponse` (`data["k"] = ...`) is named in backticks in the section.
  4. PACKAGING. The stated command count matches the tree, and build.ps1 still copies
     the document into dist\\.

WHAT IT CANNOT SEE. Keys of nested objects, keys of a payload a helper builds and
returns whole, and meaning. It proves the reference NAMES what the code reads and
writes, not that the prose about them is right -- so a change to what a key means still
needs the document edited by hand, in the same commit.

The predicate is derived from the source each run: a command or key added tomorrow is
covered without editing this file, and there is no allowlist.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

REPO = pathlib.Path(__file__).resolve().parents[1]
RENGE = REPO / "dll/src/Renge.h"
FERN = REPO / "dll/src/Fern.cpp"
SRC_DIR = REPO / "dll/src"
DOC = REPO / "docs/pipe-commands.md"
BUILD = REPO / "build.ps1"
DIST_NAME = "Pipe-Commands.md"

CMD_DEF = re.compile(r'constexpr\s+const\s+char\*\s+(CMD_\w+)\s*=\s*"([a-z0-9_]+)"')
BRANCH = re.compile(r'^\s*if \(cmd == Renge::(CMD_\w+)\) \{', re.M)
SECTION = re.compile(r'^### `([a-z0-9_]+)`\s*$', re.M)
COUNT_CLAIM = re.compile(r'Commands served: \*\*(\d+)\*\*')


def request_key_patterns(var: str) -> list[re.Pattern]:
    v = re.escape(var)
    return [
        re.compile(r'\b%s\s*\.\s*(?:value|contains|find|at|count)\s*\(\s*"([A-Za-z0-9_]+)"' % v),
        re.compile(r'\b%s\s*\[\s*"([A-Za-z0-9_]+)"\s*\]' % v),
    ]


def keys_read(text: str, var: str) -> set[str]:
    out: set[str] = set()
    for p in request_key_patterns(var):
        out.update(p.findall(text))
    return out


def brace_body(src: str, start: int) -> str:
    """From `start`, the text through the matching close of the first `{`."""
    depth, k, started = 0, start, False
    while k < len(src):
        c = src[k]
        if c == '{':
            depth += 1
            started = True
        elif c == '}':
            depth -= 1
            if started and depth == 0:
                break
        k += 1
    return src[start:k + 1]


HELPER_DEF = re.compile(
    r'^[^\n;{}()]*?\b(\w+)\s*\(([^)]*?\bconst\s+(?:nlohmann::)?json\s*&\s*(\w+)[^)]*)\)\s*(?:noexcept\s*)?\{',
    re.M)


def helper_keys(sources: dict[str, str]) -> dict[str, set[str]]:
    """Functions that take a `const json&` and read keys off it: name -> keys."""
    out: dict[str, set[str]] = {}
    for text in sources.values():
        for m in HELPER_DEF.finditer(text):
            name, param = m.group(1), m.group(3)
            body = brace_body(text, m.end() - 1)
            ks = keys_read(body, param)
            if ks:
                out.setdefault(name, set()).update(ks)
    return out


def commands(renge: str) -> dict[str, str]:
    return {sym: name for sym, name in CMD_DEF.findall(renge)}


def branches(fern: str) -> dict[str, str]:
    """CMD symbol -> the branch text (its `if` through the matching close brace)."""
    out: dict[str, str] = {}
    for m in BRANCH.finditer(fern):
        out[m.group(1)] = brace_body(fern, m.start())
    return out


def analyse(renge: str, fern: str, helpers: dict[str, set[str]]):
    cmds = commands(renge)
    spans = branches(fern)
    table = {}
    for sym, name in cmds.items():
        span = spans.get(sym)
        if span is None:
            table[name] = None
            continue
        req = keys_read(span, "request")
        for h, ks in helpers.items():
            if re.search(r'\b%s\s*\(\s*request\b' % re.escape(h), span):
                req |= ks
        resp = set(re.findall(r'\bdata\s*\[\s*"([A-Za-z0-9_]+)"\s*\]\s*=(?!=)', span))
        table[name] = (sorted(req), sorted(resp))
    return table


def doc_sections(doc: str) -> dict[str, list[str]]:
    """name -> list of section texts (more than one = a duplicate)."""
    out: dict[str, list[str]] = {}
    heads = list(SECTION.finditer(doc))
    for i, m in enumerate(heads):
        end = len(doc)
        nxt = re.compile(r'^#{1,3} ', re.M).search(doc, m.end())
        if nxt:
            end = nxt.start()
        out.setdefault(m.group(1), []).append(doc[m.end():end])
    return out


def problems(table, doc: str, build: str) -> list[str]:
    out: list[str] = []
    secs = doc_sections(doc)
    for name, entry in sorted(table.items()):
        if entry is None:
            out.append(f"{name}: Renge.h defines it but no `if (cmd == Renge::CMD_...)` branch in Fern.cpp serves it")
            continue
        if name not in secs:
            out.append(f"{name}: no `### \\`{name}\\`` section")
            continue
        if len(secs[name]) > 1:
            out.append(f"{name}: {len(secs[name])} sections, expected one")
        body = secs[name][0]
        req, resp = entry
        for k in req:
            if f"`{k}`" not in body:
                out.append(f"{name}: request key `{k}` is read by the DLL but not named in its section")
        for k in resp:
            if f"`{k}`" not in body:
                out.append(f"{name}: response key `{k}` is set by the DLL but not named in its section")
    for name in sorted(set(secs) - set(table)):
        out.append(f"{name}: documented, but Renge.h defines no such command")
    m = COUNT_CLAIM.search(doc)
    if not m:
        out.append("the document no longer states 'Commands served: **N**'")
    elif int(m.group(1)) != len(table):
        out.append(f"the document says {m.group(1)} commands; Renge.h defines {len(table)}")
    if "docs\\pipe-commands.md" not in build or f'"{DIST_NAME}"' not in build:
        out.append(f"build.ps1 no longer copies docs\\pipe-commands.md to dist\\{DIST_NAME}")
    return out


def skeleton(name: str, entry) -> str:
    req, resp = entry
    lines = [f"### `{name}`", "", "<purpose>", "", "Request:"]
    lines += [f"- `{k}` (<type>, <required/optional, default>) -- <meaning>" for k in req] or ["- (no keys)"]
    lines += ["", "Response:"]
    lines += [f"- `{k}` (<type>) -- <meaning>" for k in resp] or ["- (no keys beyond the envelope)"]
    return "\n".join(lines) + "\n"


def load_sources() -> dict[str, str]:
    out = {}
    for p in sorted(SRC_DIR.iterdir()):
        if p.suffix in (".cpp", ".h"):
            out[p.name] = p.read_text(encoding="utf-8-sig", errors="replace")
    return out


def selftest(renge, fern, helpers, doc, build) -> int:
    table = analyse(renge, fern, helpers)
    ok_all = True

    def check(label, cond):
        nonlocal ok_all
        ok_all &= cond
        print(f"  {'ok' if cond else 'FAIL':6s} {label}")

    base = problems(table, doc, build)
    check("the real tree passes", not base)
    wcb = table.get("walk_class_batch")
    check("extraction sees walk_class_batch read `addrs`", bool(wcb) and "addrs" in wcb[0])
    fow = table.get("find_objects_with_outer")
    check("a helper's keys reach its caller (find_objects_with_outer: `limit`)",
          bool(fow) and "limit" in fow[0])
    gm = table.get("set_god_mode")
    check("extraction sees set_god_mode answer `state`", bool(gm) and "state" in gm[1])

    cut = re.sub(r'^### `set_god_mode`\s*$', '### `set_god_mode_gone`', doc, count=1, flags=re.M)
    p = problems(table, cut, build)
    check("a renamed section is caught both ways",
          any(s.startswith("set_god_mode: no") for s in p) and any("set_god_mode_gone" in s for s in p))

    secs = doc_sections(doc)
    if "walk_class_batch" in secs:
        body = secs["walk_class_batch"][0]
        stripped = doc.replace(body, body.replace("`addrs`", "addrs"), 1)
        p = problems(table, stripped, build)
        check("a key dropped from a section is caught", any("`addrs`" in s for s in p))
    else:
        check("a key dropped from a section is caught (no section to cut)", False)

    p = problems(table, doc, build.replace("docs\\pipe-commands.md", "docs\\gone.md"))
    check("a build.ps1 that stops copying it is caught", any("build.ps1" in s for s in p))

    p = problems(table, COUNT_CLAIM.sub("Commands served: **1**", doc), build)
    check("a stale count is caught", any("says 1 commands" in s for s in p))

    print(f"selftest: {'PASS' if ok_all else 'FAIL'}")
    return 0 if ok_all else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--list", action="store_true", help="print each command's extracted keys")
    ap.add_argument("--skeleton", action="store_true",
                    help="print a section skeleton for each command the document lacks")
    ap.add_argument("--selftest", action="store_true", help="run the negative controls")
    a = ap.parse_args()

    sources = load_sources()
    renge, fern = sources[RENGE.name], sources[FERN.name]
    helpers = helper_keys(sources)
    doc = DOC.read_text(encoding="utf-8") if DOC.exists() else ""
    build = BUILD.read_text(encoding="utf-8-sig", errors="replace")

    if a.selftest:
        return selftest(renge, fern, helpers, doc, build)

    table = analyse(renge, fern, helpers)
    if a.list:
        for name, entry in sorted(table.items()):
            if entry is None:
                print(f"{name}: NO BRANCH")
                continue
            print(f"{name}\n    request:  {', '.join(entry[0]) or '-'}\n    response: {', '.join(entry[1]) or '-'}")
    if a.skeleton:
        secs = doc_sections(doc)
        for name, entry in sorted(table.items()):
            if entry is not None and name not in secs:
                print(skeleton(name, entry))
        return 0

    if not DOC.exists():
        print(f"CHECK FAILED: {DOC.relative_to(REPO)} does not exist")
        return 1
    found = problems(table, doc, build)
    if found:
        print(f"CHECK FAILED: docs/pipe-commands.md disagrees with the DLL in {len(found)} place(s):")
        for s in found:
            print(f"   {s}")
        print("\nThe document ships in every release as the pipe reference an AI client reads. Edit the "
              "named section in the same commit as the code; '--skeleton' prints a section to fill in "
              "for a new command, '--list' every command's extracted keys.")
        return 1
    print(f"CHECK OK: docs/pipe-commands.md names all {len(table)} commands and every key the DLL reads "
          f"or answers at the top level.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
