#!/usr/bin/env python3
"""Mutation-test one dll/src file against its C++ test: which edits to it does no check notice?

Every mutant is compiled into ONE program and chosen when it starts, so a round costs one build and then only runs:

    a clause of an if / while / for condition     forced true, forced false
    a comparison in such a clause (< <= > >=)     its boundary moved by one
    a call or an assignment that is a statement   left out

A first pass records which mutants each test block reaches, so a mutant is tried only against the blocks that can see
it, and one that no block reaches is reported as such: that code is not tested at all.

    uv run python tools/verify/mutate_cpp.py Fern.cpp fern_pipe_test
    uv run python tools/verify/mutate_cpp.py Fern.cpp fern_pipe_test --lines 2575-3200 --workers 8
    uv run python tools/verify/mutate_cpp.py Aura.cpp dll_core_test --again round.log   # what an earlier round left

The test may #include the file, compile it, or take it from a library. When its main() runs one block for a name given
as its first argument and lists them as `{ "name", Function }`, the blocks are run apart; otherwise it is one block.

A survivor is a question, not a verdict: the edit may change nothing a caller can see. Reads the tree, writes only under
out/mutate/, needs the target configured by build.ps1. The tree may be edited meanwhile: the round works on a copy.
"""
from __future__ import annotations

import argparse
import concurrent.futures as cf
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build_dll as bd  # noqa: E402

HEADER = r"""#pragma once
#include <cstdio>
#include <cstdlib>
#include <share.h>
#include <thread>
namespace mut {
#pragma warning(push)
#pragma warning(disable : 4996)
inline const int   g_sel  = std::getenv("UE5_MUTANT") ? std::atoi(std::getenv("UE5_MUTANT")) : -1;
inline const char* g_hits = std::getenv("UE5_MUTANT_HITS");
inline char g_seen[%d];
inline void Hit(int id) {
    if (!g_hits || g_seen[id]) return;
    g_seen[id] = 1;
    FILE* f = nullptr;   // one writer at a time: an append is a seek and a write, and two threads' would overlap
    for (int n = 0; n < 10000 && (f = _fsopen(g_hits, "ab", _SH_DENYWR)) == nullptr; ++n) std::this_thread::yield();
    if (f) { std::fwrite(&id, sizeof id, 1, f); std::fclose(f); }
}
#pragma warning(pop)
inline bool C(int id, bool v) { Hit(id); return g_sel == id ? true : g_sel == id + 1 ? false : v; }
inline bool B(int id) { Hit(id); return g_sel == id; }
inline bool S(int id) { Hit(id); return g_sel != id; }
}
"""

NOT_A_STATEMENT = re.compile(
    r"^(return|break|continue|using|throw|case|default|delete|goto|else|do|static_assert|extern|typedef|public|private|"
    r"protected|if|for|while|switch|catch|new|sizeof|LOG_\w*|LAND_\w*|Sein::\w*)\b")


def blank(text: str) -> str:
    """Comments and literals to filler of the same length, so the structure can be read from positions."""
    out, i, n = list(text), 0, len(text)
    while i < n:
        if text.startswith("//", i):
            while i < n and text[i] != "\n":
                out[i] = " "
                i += 1
        elif text.startswith("/*", i):
            j = text.find("*/", i) + 2
            for k in range(i, j):
                if text[k] != "\n":
                    out[k] = " "
            i = j
        elif text.startswith('R"', i) and re.match(r'R"\w*\(', text[i:i + 20]):
            tag = re.match(r'R"(\w*)\(', text[i:i + 20]).group(1)
            j = text.find(")" + tag + '"', i) + len(tag) + 2
            for k in range(i, j):
                if text[k] != "\n":
                    out[k] = "_"
            i = j
        elif text[i] == '"' or (text[i] == "'" and re.search(r"(?:^|\W)(?:L|u8?|U)?$", text[max(0, i - 3):i])):
            q, j = text[i], i + 1
            while text[j] != q:
                j += 2 if text[j] == "\\" else 1
            for k in range(i, j + 1):
                out[k] = "_"
            i = j + 1
        else:
            i += 1
    return "".join(out)


def closing(b: str, at: int) -> int:
    """The bracket that closes the one at `at`."""
    pairs, depth = {"(": ")", "[": "]", "{": "}"}, []
    for j in range(at, len(b)):
        if b[j] in pairs:
            depth.append(pairs[b[j]])
        elif depth and b[j] == depth[-1]:
            depth.pop()
            if not depth:
                return j
    raise ValueError("unbalanced")


def split_top(b: str, lo: int, hi: int, ops: tuple[str, ...]) -> list[tuple[int, int]]:
    parts, start, j = [], lo, lo
    while j < hi:
        if b[j] in "([{":
            j = closing(b, j) + 1
            continue
        op = next((o for o in ops if b.startswith(o, j)), None)
        if op:
            parts.append((start, j))
            start = j = j + len(op)
            continue
        j += 1
    parts.append((start, hi))
    return parts


def clauses(b: str, lo: int, hi: int) -> list[tuple[int, int]]:
    while lo < hi and b[lo].isspace():
        lo += 1
    while hi > lo and b[hi - 1].isspace():
        hi -= 1
    parts = split_top(b, lo, hi, ("&&", "||"))
    if len(parts) > 1:
        return [c for p in parts for c in clauses(b, *p)]
    if b[lo] == "(" and closing(b, lo) == hi - 1:
        return clauses(b, lo + 1, hi - 1)
    return [(lo, hi)]


class Sites:
    """The places to change, and the changed text."""

    def __init__(self, text: str, lines: list[tuple[int, int]]) -> None:
        self.text, self.b = text, blank(text)
        self.edits: list[tuple[int, int, str]] = []       # insertions: position, order, text
        self.mutants: dict[int, tuple[int, str]] = {}     # id -> line, what
        self.next, self.lines = 0, lines
        self.skip = self._skipped_lines()

    def _skipped_lines(self) -> set[int]:
        skip, inside = set(), False
        for n, line in enumerate(self.b.split("\n"), 1):
            if inside or line.lstrip().startswith("#"):
                skip.add(n)
                inside = line.rstrip().endswith("\\")
        return skip

    def line(self, pos: int) -> int:
        return self.text.count("\n", 0, pos) + 1

    def wanted(self, pos: int, without: set[int]) -> bool:
        n = self.line(pos)
        return any(lo <= n <= hi for lo, hi in self.lines) and n not in self.skip and n not in without

    def spans(self, lo: int, hi: int, without: set[int]) -> bool:
        return any(n in without for n in range(self.line(lo), self.line(hi) + 1))

    def constant_lines(self) -> set[int]:
        out: set[int] = set()
        for m in re.finditer(r"\b(?:constexpr|consteval)\b[^;{}=]*\)[^;{}=]*\{", self.b):
            out |= set(range(self.line(m.start()), self.line(closing(self.b, m.end() - 1)) + 1))
        return out

    def show(self, lo: int, hi: int) -> str:
        return " ".join(self.text[lo:hi].split())[:110]

    def build(self, without: set[int]) -> str:
        self.edits, self.mutants, self.next = [], {}, 0
        for m in re.finditer(r"\b(if|while|for)\s*\(", self.b):
            lo, hi = m.end(), closing(self.b, m.end() - 1)
            if not self.wanted(m.start(), without) or self.spans(m.start(), hi, without):
                continue
            if m.group(1) == "for":
                parts = split_top(self.b, lo, hi, (";",))
                if len(parts) != 3 or not self.b[parts[1][0]:parts[1][1]].strip():
                    continue
                lo, hi = parts[1]
            elif ";" in self.b[lo:hi] or re.match(r"\s*(const\s+)?[\w:<>]+[\s*&]+\w+\s*=[^=]", self.b[lo:hi]):
                continue
            for c in clauses(self.b, lo, hi):
                self.clause(*c, m.group(1))
        for m in re.finditer(r"(?m)^[ \t]*(?=[A-Za-z_])", self.b):
            self.statement(m.end(), without)
        out, last = [], 0
        for pos, _, ins in sorted(self.edits):
            out += [self.text[last:pos], ins]
            last = pos
        return "".join(out) + self.text[last:]

    def clause(self, lo: int, hi: int, kind: str) -> None:
        src = self.b[lo:hi]
        if src.strip() in ("true", "false") or "\n#" in src:
            return
        n, what, first = self.line(lo), self.show(lo, hi), self.next
        self.next += 2
        if kind == "if":
            self.mutants[first] = (n, "true   " + what)
        self.mutants[first + 1] = (n, "false  " + what)
        head, tail = f"mut::C({first}, (", ") ? true : false)"
        parts = [m for m in re.finditer(r" (<=|>=|<|>) ", src) if self._top(src, m.start())]
        if kind == "if" and len(parts) == 1 and "?" not in src:
            op, other = parts[0].group(1), {"<": "<=", "<=": "<", ">": ">=", ">=": ">"}[parts[0].group(1)]
            moved = self.text[lo:lo + parts[0].start()] + f" {other} " + self.text[lo + parts[0].end():hi]
            if "\n" not in moved and "//" not in moved:
                self.mutants[self.next] = (n, f"{op}->{other}  " + what)
                head += f"mut::B({self.next}) ? ({moved}) : ("
                tail = ")" + tail
                self.next += 1
        self.edits += [(lo, 1, head), (hi, 0, tail)]

    @staticmethod
    def _top(src: str, at: int) -> bool:
        return all(src[:at].count(a) == src[:at].count(z) for a, z in ("()", "[]", "{}"))

    def statement(self, at: int, without: set[int]) -> None:
        head = self.b[at:at + 400]
        if NOT_A_STATEMENT.match(head) or not self.wanted(at, without):
            return
        before = self.b[:at].rstrip()
        if not before or before[-1] not in ";{})" and not before.endswith("else"):
            return
        m = re.match(r"(std::ignore = )?[A-Za-z_]\w*(?:::\w+|\.\w+|->\w+|\[[^\]\n]*\])*\s*(\(|[|&+\-*/]?=(?!=)|\+\+|--)", head)
        if not m or m.group(1):
            return
        j = at
        while self.b[j] != ";":
            if self.b[j] in "([{":
                j = closing(self.b, j)
            elif self.b[j] in ")]}":
                return
            j += 1
        if self.spans(at, j, without):
            return
        # A definition has a body, not a `;`; a declaration of a function ends in one, but only at file scope.
        if m.group(2) == "(" and re.search(r"\b(const|noexcept|override)\s*$", self.b[at:j]):
            return
        self.mutants[self.next] = (self.line(at), "drop   " + self.show(at, j))
        self.edits += [(at, 1, f"(mut::S({self.next}) ? (void)("), (j, 0, ") : (void)0)")]
        self.next += 1


class Round:
    def __init__(self, a: argparse.Namespace) -> None:
        self.src, self.target = a.source, a.target
        self.dir = ROOT / "out" / "mutate" / pathlib.Path(a.source).stem
        shutil.rmtree(self.dir, ignore_errors=True)
        self.dir.mkdir(parents=True)
        shutil.copytree(ROOT / "dll/src", self.dir / "src")
        shutil.copytree(ROOT / "dll/tests", self.dir / "tests")
        # A file of the repository the test reads as data, by its place beside the test.
        for rel in re.findall(r'"\.\./\.\./([\w./-]+)"', (ROOT / "dll/tests" / (a.target + ".cpp")).read_text(encoding="utf-8-sig")):
            if (ROOT / rel).is_file():
                (self.dir.parent / rel).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ROOT / rel, self.dir.parent / rel)
        self.env, self.build = bd.msvc_env(), ROOT / "build"
        # The round compiles one file and links what the tree built: an object older than its source is another program.
        made = subprocess.run([bd._ninja(self.env), "-C", str(self.build), a.target], capture_output=True, env=self.env)
        if made.returncode:
            raise SystemExit(f"{a.target} does not build: " + made.stdout.decode("utf-8", "replace")[-1500:])
        # The DLLs built for tests are looked for beside the program.
        for dll in (self.build / "dll").glob("*.dll"):
            if not dll.name.startswith("UE5Dumper"):
                shutil.copy2(dll, self.dir / dll.name)
        # ...and so are the folders laid out for them.
        for d in (self.build / "dll").iterdir():
            if d.is_dir() and d.name not in ("CMakeFiles", "generated", "proxy") and not (d / "CMakeFiles").exists():
                shutil.copytree(d, self.dir / d.name, dirs_exist_ok=True)
        out = subprocess.run([bd._ninja(self.env), "-C", str(self.build), "-t", "commands", a.target],
                             capture_output=True, env=self.env).stdout.decode("utf-8", "replace").splitlines()
        self.link = out[-1]
        self.compile = self._compile_command(out)
        self.exe = self.dir / (a.target + ".exe")
        text = (ROOT / "dll/src" / a.source).read_bytes().decode("utf-8-sig").replace("\r\n", "\n")
        ranges = [tuple(int(x or d) for x, d in zip((r + "-").split("-")[:2], (1, 10**9)))
                  for r in a.lines.split(",")] if a.lines else [(1, 10**9)]
        self.sites = Sites(text, ranges)

    def _compile_command(self, out: list[str]) -> str:
        def of(name: str) -> str | None:
            hits = [c for c in out if "/Fo" in c and re.search(r"[\\/]%s\s*$" % re.escape(name), c.strip())]
            return hits[-1] if hits else None
        test = (ROOT / "dll/tests" / (self.target + ".cpp")).read_text(encoding="utf-8-sig")
        self.included = re.search(r'#include\s+"[^"]*\b%s"' % re.escape(self.src), test) is not None
        cmd = of(self.target + ".cpp") if self.included else of(self.src)
        if not cmd:
            raise SystemExit(f"{self.target} neither includes nor compiles {self.src}")
        return cmd

    def build_all(self) -> None:
        """One program with every mutant; a place that does not compile when changed is left as it is, and said."""
        without: set[int] = set()
        for _ in range(12):
            text = self.sites.build(without)
            (self.dir / "src" / self.src).write_text(text, encoding="utf-8-sig", newline="\n")
            (self.dir / "mutants.h").write_text(HEADER % (self.sites.next + 2), encoding="ascii")
            bad = self._compile()
            if not bad:
                break
            # An error where nothing was changed is a constant that a changed constexpr function no longer is.
            without |= self.sites.constant_lines() if bad <= without else bad
        else:
            raise SystemExit("still does not compile")
        if without:
            print(f"left alone, changed they do not compile: lines {sorted(without)}")
        self._link()

    def _compile(self) -> set[int]:
        cmd = self.compile.strip()
        src = re.search(r"(\S+)\s*$", cmd).group(1)
        own = self.dir / ("tests/" + self.target + ".cpp" if self.included else "src/" + self.src)
        cmd = cmd[:cmd.rindex(src)] + str(own)
        cmd = re.sub(r"/Fo\S+", lambda _: "/Fo" + str(self.dir / "m.obj"), cmd)
        cmd = re.sub(r"/Fd\S+", lambda _: "/Fd" + str(self.dir / "m.pdb"), cmd).replace("/showIncludes", "")
        cmd = re.sub(r"(?i)([-/]I\s*)\S*?dll[\\/]src(?=\s)", lambda m: m.group(1) + str(self.dir / "src"), cmd)
        cmd = cmd.replace(str(own), f"/FI{self.dir / 'mutants.h'} /bigobj {own}")
        r = subprocess.run(cmd, cwd=self.build, env=self.env, capture_output=True)
        if r.returncode == 0:
            return set()
        log = r.stdout.decode("utf-8", "replace")
        bad = {int(n) for n in re.findall(r"%s\((\d+)[,\d]*\)\s*: (?:fatal )?error" % re.escape(self.src), log)}
        if not bad:
            raise SystemExit("\n".join(x for x in log.splitlines() if "error" in x)[:3000])
        return bad

    def _link(self) -> None:
        line = self.link.replace("&& cd .", "")
        m = re.search(r"(\S*link\.exe|\"[^\"]*link\.exe\")\s+(/nologo.*?)(?:\s*&&|\"?\s*$)", line, re.I)
        args, obj = m.group(2), str(self.dir / "m.obj")
        name = (self.target if self.included else self.src[:-4]) + ".cpp.obj"
        own = [o for o in re.findall(r"\S+\.obj", args) if re.split(r"[\\/]", o)[-1] == name]
        # From a library, the mutated object comes first and the library's own is never taken.
        args = args.replace(own[0], obj) if own else re.sub(r"(\S+\.obj)", lambda x: obj + " " + x.group(1), args, count=1)
        for flag, ext in (("out", ".exe"), ("implib", ".lib"), ("pdb", ".pdb")):
            args = re.sub(r"/%s:\S+" % flag, lambda _: f"/{flag}:{self.exe.with_suffix(ext)}", args)
        r = subprocess.run(m.group(1) + " " + args, cwd=self.build, env=self.env, capture_output=True)
        if r.returncode:
            raise SystemExit("link: " + r.stdout.decode("utf-8", "replace")[-2000:])

    def run(self, block: str, mutant: int = -1, limit: float = 300, hits: pathlib.Path | None = None) -> tuple[str, float]:
        """"" when every check passed, else what noticed."""
        env = dict(self.env, UE5_MUTANT=str(mutant))
        if hits:
            env["UE5_MUTANT_HITS"] = str(hits)
        cwd = self.dir / f"run{mutant}_{block or 'all'}"
        cwd.mkdir(exist_ok=True)
        t0, seen = time.time(), ""
        try:
            with open(cwd / "log", "wb") as log:
                p = subprocess.Popen([str(self.exe)] + ([block] if block else []), stdout=log, stderr=subprocess.DEVNULL,
                                     stdin=subprocess.DEVNULL, env=env, cwd=cwd)
                while p.poll() is None and not seen:
                    time.sleep(0.05)
                    if time.time() - t0 > limit:
                        seen = "hang"
                    elif mutant >= 0:
                        seen = self._failed(cwd / "log")
                if p.poll() is None:
                    p.kill()
                p.wait()
            seen = seen or self._failed(cwd / "log") or (f"exit {p.returncode}" if p.returncode else "")
        finally:
            shutil.rmtree(cwd, ignore_errors=True)
        return seen, time.time() - t0

    @staticmethod
    def _failed(log: pathlib.Path) -> str:
        m = re.search(rb"(?m)^\s+FAIL\s.*$", log.read_bytes())
        return m.group(0).decode("utf-8", "replace").strip()[:90] if m else ""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    ap.add_argument("source", help="a file of dll/src")
    ap.add_argument("target", help="its test executable's CMake target")
    ap.add_argument("--lines", default="", help="only mutants on these lines, e.g. 100-250 or 100-250,900-920")
    ap.add_argument("--workers", type=int, default=max(2, (os.cpu_count() or 4) // 3))
    ap.add_argument("--blocks", default="", help="only these test blocks, comma separated")
    ap.add_argument("--again", default="", help="only the mutants this output of an earlier round, of the same source, "
                    "lists as not noticed: after new checks, or by another test")
    a = ap.parse_args()
    left = {(int(m.group(1)), m.group(2)) for m in re.finditer(r"(?m)^(?:SURVIVED|UNREACHED)\s+(\d+) (.*?)\r?$",
            pathlib.Path(a.again).read_text(encoding="utf-8", errors="replace"))} if a.again else None
    r = Round(a)
    t0 = time.time()
    r.build_all()
    mutants = r.sites.mutants
    print(f"{len(mutants)} mutants in one program, built in {time.time() - t0:.0f}s", flush=True)
    only = [i for i in mutants if left is None or mutants[i] in left]
    if left is not None:
        print(f"{len(only)} of the {len(left)} an earlier round left are tried", flush=True)

    test = (ROOT / "dll/tests" / (a.target + ".cpp")).read_text(encoding="utf-8-sig")
    named = re.findall(r'\{\s*"([a-z0-9_]+)",\s*[A-Z]\w*\s*\}', test) if "argv[1]" in test else []
    blocks = [b for b in a.blocks.split(",") if b] or named or [""]

    def first(b: str) -> tuple[str, str, float, set[int]]:
        hits = r.dir / f"hits_{b or 'all'}"
        seen, took = r.run(b, hits=hits)
        raw = hits.read_bytes() if hits.exists() else b""
        return b, seen, took, {int.from_bytes(raw[i:i + 4], "little") for i in range(0, len(raw), 4)}

    with cf.ThreadPoolExecutor(a.workers) as ex:
        base = list(ex.map(first, blocks))
    broken = [(b, s) for b, s, _, _ in base if s]
    if broken:
        print("the unchanged program fails here:", broken)
        return 2
    # A clause's two mutants share the id of the first.
    reach = {i: [(t, b) for b, _, t, h in base if i in h or (i - 1 in h and mutants[i][1].startswith("false"))] for i in mutants}

    caught: dict[str, list[int]] = {}   # block -> lines whose mutants it noticed

    def one(i: int) -> tuple[int, str]:
        # The block that noticed something near this line goes first, then the quick ones.
        near = lambda b: min((abs(n - mutants[i][0]) for n in caught.get(b, [])), default=10**9)
        for took, b in sorted(reach[i], key=lambda x: (near(x[1]) > 40, near(x[1]) if near(x[1]) <= 40 else 0, x[0])):
            seen, _ = r.run(b, i, limit=took * 5 + 20)
            if seen:
                caught.setdefault(b, []).append(mutants[i][0])
                return i, seen
        return i, "SURVIVED" if reach[i] else "UNREACHED"

    out: dict[int, str] = {}
    with cf.ThreadPoolExecutor(a.workers) as ex:
        for job in cf.as_completed([ex.submit(one, i) for i in only]):
            i, what = job.result()
            out[i] = what
            if len(out) % 250 == 0:
                print(f"  {len(out)} done, {time.time() - t0:.0f}s", flush=True)
    for kind in ("UNREACHED", "SURVIVED"):
        for i, what in sorted(out.items()):
            if what == kind:
                print(f"{kind:9} {mutants[i][0]:5} {mutants[i][1]}")
    count = {k: sum(v == k for v in out.values()) for k in ("SURVIVED", "UNREACHED")}
    print(f"{len(out)} mutants: {len(out) - sum(count.values())} noticed, {count['SURVIVED']} survived, "
          f"{count['UNREACHED']} on code no check reaches; {time.time() - t0:.0f}s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
