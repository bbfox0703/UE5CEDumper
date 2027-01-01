"""Live check [TELEPORT-NOT-THERE-2027-01-01]: an attached pawn that no setter can move is refused, with nothing written.

    uv run python tools/verify/launch_dumpertest.py shipping
    uv run python tools/verify/inject.py --pid $(cat out/host.pid)
    UE5DUMP_PID=$(cat out/host.pid) uv run python tools/verify/teleport_attached_refused.py

On DumperTest, with l78_parentrel_arm.py's attachment (KeepWorld, onto a StaticMeshActor):
  1. free pawn: a jump of 120 uu answers code 0, tier 1, and the pawn is there; then it is put back (the control);
  2. attached, game running: the same, since a world-space setter moves it;
  3. attached, game thread suspended: every setter times out. Code -5, tier 0, and the root's RelativeLocation keeps its
     bytes. Writing the world position there would throw the pawn by the parent's own position.
The game thread is resumed, the pawn detached and the timeout restored whatever happens.
"""
from __future__ import annotations

import os
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from pipe_client import PipeClient  # noqa: E402

failures: list[str] = []


def check(ok: bool, what: str, detail: object = "") -> None:
    print(f"  {'ok  ' if ok else 'FAIL'}  {what}  {detail}")
    if not ok:
        failures.append(what)


def arm(*verb: str) -> bool:
    r = subprocess.run([sys.executable, str(HERE / "l78_parentrel_arm.py"), *verb], capture_output=True, text=True,
                       encoding="utf-8", errors="replace", env=dict(os.environ))
    if r.returncode:
        print(f"  arm {verb}: exit {r.returncode}\n{r.stdout[-600:]}{r.stderr[-600:]}")
    return r.returncode == 0


def main() -> int:
    with PipeClient(timeout=60) as c:
        print("DLL build", c.request("get_pointers").get("build_number"))

        def pose():
            return c.request("teleport_get_pose")

        def jump(x, y, z):
            # A jump's own failure answers ok:true with a code; only a malformed request is ok:false.
            return c.request("teleport_recall_marker", x=x, y=y, z=z, keep_undo=True)

        def there(p, x, y):
            return abs(p["x"] - x) < 5 and abs(p["y"] - y) < 5

        def round_trip(what):
            p = pose()
            r = jump(p["x"] + 120, p["y"], p["z"] + 5)
            q = pose()
            check((r["code"], r["tier"]) == (0, 1) and there(q, p["x"] + 120, p["y"]), what,
                  f"code {r['code']} tier {r['tier']}, x {p['x']:.1f} -> {q['x']:.1f}")
            jump(p["x"], p["y"], p["z"])

        round_trip("free pawn: moved, tier 1")
        attached = degraded = False
        try:
            # The arm keeps its picks in a file: an earlier game's addresses are replaced here.
            attached = arm("find") and arm("attach")
            check(attached, "attached")
            if not attached:
                return 1
            round_trip("attached, game running: moved, tier 1")
            pawn = c.request("teleport_get_pose")
            root = None
            import json
            state = json.loads((HERE.parents[1] / "out" / "l78_state.json").read_text(encoding="utf-8"))
            for f in c.request("walk_instance", addr=state["pawn"])["fields"]:
                if f["name"] == "RootComponent":
                    root = f["ptr"]
            rel = next(f for f in c.request("walk_instance", addr=root)["fields"] if f["name"] == "RelativeLocation")
            at = hex(int(root, 16) + rel["offset"])
            before = c.request("read_mem", addr=at, size=rel["size"])["bytes"]
            degraded = arm("degrade")
            check(degraded, "game thread suspended")
            r = jump(pawn["x"] + 120, pawn["y"], pawn["z"])
            after = c.request("read_mem", addr=at, size=rel["size"])["bytes"]
            check((r["code"], r["tier"]) == (-5, 0), "attached, no setter ran: refused", f"code {r['code']} tier {r['tier']}")
            check(before == after, "RelativeLocation keeps its bytes", before)
        finally:
            if degraded:
                arm("heal")
            if attached:
                arm("detach")
            arm("restore")
        round_trip("free again: moved, tier 1")
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
