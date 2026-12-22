#!/usr/bin/env python3
"""Does a vector / rotator Value Search reach every struct type that is a plain triple? A live check.

    uv run python tools/verify/vector_struct_names_live.py [--pid PID]

[VND14-A1] (2026-12-22). The oracle is the game's own reflection: `search_properties` lists every directly declared
StructProperty with its struct name, and that walk does not use the scan's accepted-name list. Each such property of
an accepted struct type must then appear in a scan wide enough to match any finite value, provided an object that
owns the field exists.

Prints one line per struct type: properties declared, properties the scan reached. Exit 0 when every type the game
declares on a live class was reached, 1 when one was missed, 2 when the game has none of the types NetQuantize10 /
NetQuantize100 / Vector3d / Rotator3d (the run proves nothing then) or a reply was incomplete.
"""
import argparse
import collections
import sys

from pipe_client import PipeClient

TYPES = {
    "FVector": ["Vector", "Vector3f", "Vector3d", "Vector_NetQuantize", "Vector_NetQuantize10",
                "Vector_NetQuantize100", "Vector_NetQuantizeNormal"],
    "FRotator": ["Rotator", "Rotator3f", "Rotator3d"],
}
ADDED = {"Vector3d", "Vector_NetQuantize10", "Vector_NetQuantize100", "Rotator3d"}
CAP = 2_000_000


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pid", type=int)
    a = ap.parse_args()
    with PipeClient(pid=a.pid) as c:
        c.ensure_scanned()
        props = c.request("search_properties", query="", types=["StructProperty"], game_only=False, limit=50000)
        if props.get("truncated") or props.get("aborted"):
            print("INCOMPLETE: search_properties was cut short")
            return 2
        declared = collections.defaultdict(set)
        for r in props["results"]:
            declared[r.get("struct_type", "")].add((r["defining_class_name"], r["prop_name"]))
        if not any(declared[t] for t in ADDED):
            print("NOTHING TO CHECK: no class declares a field of", ", ".join(sorted(ADDED)))
            return 2
        missed = 0
        for data_type, names in TYPES.items():
            scan = c.request("begin_value_scan", data_type=data_type, scan_type="Between",
                             value="-1e30,-1e30,-1e30", value2="1e30,1e30,1e30", game_only=False,
                             max_results=CAP, page_size=CAP, deadline_ms=120000)
            if scan.get("deadline_hit") or scan["total"] >= CAP:
                print("INCOMPLETE: the scan was cut short")
                return 2
            hits = {(x["defining_class_name"], x["field_name"]) for x in scan["candidates"]}
            c.request("end_value_scan", session_id=scan["session_id"])
            print(f"{data_type}: {scan['total']} candidates in {scan['duration_ms']} ms")
            for name in names:
                want = declared[name]
                got = want & hits
                print(f"  {name:26s} declared {len(want):4d}   reached {len(got):4d}")
                if want and not got:
                    missed += 1
                if name in ADDED:
                    for k in sorted(want):
                        print(f"      {'found ' if k in hits else 'absent'} {k[0]}.{k[1]}")
        print("PASS" if not missed else f"MISSED: {missed} struct type(s) the scan never reached")
        return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
