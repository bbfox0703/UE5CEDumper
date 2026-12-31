"""Live check: actors one copy of the dumper hid reappear after a second copy takes over while the game thread is stuck.

[SEETHRU-HANDOFF-LEFTOVER] A copy that hands over cannot show its hidden actors again when the game thread does not run,
so the later copy takes the record over and restores them. This rig stages that: See-through on in the copy that is
loaded, the game's main thread frozen (suspend.py, that one thread), a second copy of the same DLL injected under another
name, the thread resumed.

    uv run python tools/verify/seethru_handoff_live.py --name DumperTest-Win64-Shipping --second <copy of UE5Dumper.dll>

The game runs with dist/UE5Dumper.dll injected and scanned, and something stands between the camera and the pawn. The
witness is each actor's own bHidden bit. The two copies are the same build, so `UE5_HandOverHiddenActors` exists in
both. Exit 0 only when all pass. The frozen thread is resumed on every way out.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import inject  # noqa: E402
import suspend  # noqa: E402
from holds_live import Checks  # noqa: E402
from pipe_client import PipeClient  # noqa: E402
from seethrough_arm_a import bhidden  # noqa: E402
from stall_release_live import main_thread  # noqa: E402


def connect(pid: int) -> PipeClient:
    c = PipeClient(pid=pid, timeout=60)
    c.connect()
    return c


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--name", required=True, help="the game's process name (as suspend.py takes it)")
    ap.add_argument("--second", required=True, help="a copy of the DLL under another file name")
    a = ap.parse_args()

    ck = Checks()
    pid = suspend.pids(a.name)[0][0]
    first = connect(pid)
    first.ensure_scanned()
    print(f"game pid {pid}, DLL build {first.request('get_pointers').get('build_number')}")
    first.request("seethrough_set", enable=True, count=3)
    time.sleep(1.5)
    actors = first.request("seethrough_get_state").get("hidden_actors") or []
    ck.check(bool(actors) and all(bhidden(first, x) for x in actors), f"the first copy hid {len(actors)} actor(s)", actors)
    if not actors:
        return 1

    tid = main_thread(pid)
    try:
        suspend.act_tid(a.name, tid, resume=False)
        time.sleep(0.5)
        inject.inject(pid, a.second, inject.default_exe())
        # The first copy's pipe ends with the hand-off, after the later copy's own scan; until then a new connection
        # reaches the first copy. Not closed before: this client's leaving would end See-through first.
        for _ in range(120):
            time.sleep(0.25)
            try:
                first.request("get_pointers")
            except Exception:  # noqa: BLE001 -- the wait's end
                break
        first.close()
        later = None
        for _ in range(60):
            time.sleep(0.5)
            try:
                later = connect(pid)
                if later.request("get_pointers"):
                    break
            except Exception:  # noqa: BLE001 -- the pipe is between two owners
                later = None
        ck.check(later is not None, "the later copy answers on the pipe")
        if later is None:
            return 1
        ck.check(all(bhidden(later, x) for x in actors), "still hidden: the game thread has not run")
        print("  later copy's See-through:", later.request("seethrough_get_state"))
    finally:
        suspend.act_tid(a.name, tid, resume=True)
    t0 = time.monotonic()
    left = actors
    while left and time.monotonic() - t0 < 20:
        time.sleep(0.25)
        left = [x for x in actors if bhidden(later, x)]
    ck.check(not left, f"resumed: every one shows again after {time.monotonic() - t0:.1f} s", left)
    s = later.request("seethrough_get_state")
    ck.check(not s.get("active") and not s.get("hidden_count"), "the later copy's record is empty", s)
    later.close()
    print(f"\n{ck.passed} ok, {len(ck.failures)} failed")
    return 1 if ck.failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
