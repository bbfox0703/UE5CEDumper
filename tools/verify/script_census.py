"""Decode every Blueprint function of a running game, and say how many were understood to their end.

    uv run python tools/verify/launch_dumpertest.py shipping
    uv run python tools/verify/inject.py --pid $(cat out/host.pid)
    UE5DUMP_PID=$(cat out/host.pid) uv run python tools/verify/script_census.py [--show NAME] [--seconds 60]

`walk_function_script` stops at a byte it does not know and counts the jumps that lead into the middle of a statement,
so a wrong operand length shows here: a script that goes out of step stops early or leaves odd jumps. A name that did
not resolve prints as an address, which is counted too. Exit code 1 when a script stopped or jumped wrong, or when
there was none to look at.

--show prints the scripts of the functions whose name contains NAME. --seconds ends the walk early; what was left is
said. --write OUT saves every script as text.
"""
from __future__ import annotations

import argparse
import collections
import pathlib
import re
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from pipe_client import PipeClient  # noqa: E402

FUNC_NATIVE = 0x400
# An address where a name belongs. A hexadecimal offset is four digits up to a large script's six.
NAMELESS = re.compile(r"0x[0-9A-F]{9,}|'\?'|(?<![^\s(,.])\?\(")   # a name of its own may end in "?"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--show", default="")
    ap.add_argument("--write", default="")
    ap.add_argument("--seconds", type=float, default=60)
    a = ap.parse_args()

    bad: list[str] = []
    nameless: list[str] = []
    ops: collections.Counter[str] = collections.Counter()
    methods: collections.Counter[str] = collections.Counter()
    scripts = statements = sized = graphs = entries = orphan = 0
    out = open(a.write, "w", encoding="utf-8") if a.write else None
    with PipeClient(timeout=120) as c:
        c.ensure_scanned()
        ptrs = c.request("get_pointers")
        print("DLL build", ptrs.get("build_number"), " UE", ptrs.get("ue_version"))
        funcs = c.request("list_all_functions", game_only=False, limit=1_000_000)["functions"]
        todo = sorted({(f["class_path"], f["func_name"], f["func_addr"]) for f in funcs if not int(f["function_flags"]) & FUNC_NATIVE})
        print(f"{len(funcs)} functions, {len(todo)} of them not native")
        end = time.monotonic() + a.seconds
        left = 0
        for n, (cls, name, addr) in enumerate(todo):
            if time.monotonic() > end:
                left = len(todo) - n
                break
            r = c.request("walk_function_script", func_addr=addr, limit=20000)
            methods[r["method"]] += 1
            if r["method"] != "bytecode":
                continue
            scripts += 1
            sized += r["script_bytes"]
            statements += r["total"]
            where = f"{cls}.{name}"
            if not r["complete"]:
                bad.append(f"{where}: {r.get('stop')}")
            elif r["odd_jumps"]:
                bad.append(f"{where}: {r['odd_jumps']} odd jumps")
            if r["entries"]:
                graphs += 1
                entries += len(r["entries"])
                # A graph's head, its last return and its end belong to no event.
                orphan += sum(1 for x in r["lines"][1:] if not x.get("events") and x["op"] not in ("Return", "EndOfScript"))
            text = [f"== {where}  {addr}  {r['script_bytes']} bytes"]
            starts = collections.defaultdict(list)
            for e in r["entries"]:
                starts[e["at"]].append(e["name"])
            for x in r["lines"]:
                ops[x["op"]] += 1
                for e in starts.get(x["at"], []):
                    text.append(f"-- {e}")
                text.append(f"  {x['at']:04X}  {x['text']}")
                if NAMELESS.search(x["text"]):
                    nameless.append(f"{where} {x['at']:04X}: {x['text'][:160]}")
            if out:
                out.write("\n".join(text) + "\n\n")
            if a.show and a.show.lower() in name.lower():
                print("\n".join(text))
    print("methods", dict(methods))
    print(f"{scripts} scripts, {sized} bytes, {statements} statements; {graphs} event graphs with {entries} events, {orphan} statements no event leads to")
    print("statement opcodes", dict(ops.most_common()))
    if left:
        print(f"!! {left} functions not looked at: out of time")
    print(f"{len(nameless)} statements name something that did not resolve")
    for s in nameless[:12]:
        print("   ", s)
    print(f"{len(bad)} scripts not understood")
    for s in bad[:30]:
        print("   ", s)
    return 1 if bad or not scripts else 0


if __name__ == "__main__":
    raise SystemExit(main())
