"""Live check: what an AI session holds is released when it leaves, although the game thread is stuck.

[MCP-WRITE-GRANTS-2026-11-14] The register's "Other holds' releases under a stall". A background client (holds_live.py's
child: "background": true on every request) takes every hold a game can take, the game's main thread is frozen
(suspend.py, that one thread), and the client exits. Each release is a memory write or a user32 hook, so none of them
may wait for the game thread; See-through's actors are the exception, which only the game thread can show again.

    uv run python tools/verify/stall_release_live.py --name DumperTest-Win64-Shipping [--force Class::Field]

Each hold's value is read from the game's memory before it is held, while it is held, and after the client left with
the thread still frozen, so the DLL's own "active: false" is not the only witness. Exit 0 only when all pass. The
frozen thread is resumed on every way out.
"""

from __future__ import annotations

import argparse
import pathlib
import struct
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import suspend  # noqa: E402
from holds_live import Checks, Child, holds_by_name  # noqa: E402
from pipe_client import PipeClient  # noqa: E402


def field(c: PipeClient, addr: str, name: str) -> str | None:
    for f in c.request("walk_instance", addr=addr).get("fields") or []:
        if f.get("name") == name:
            return str(f.get("value"))
    return None


def number(c: PipeClient, state: dict) -> float:
    """The live value of a resolved float knob, from memory and not from the reply."""
    at = int(state["owner_addr"], 16) + state["field_offset"]
    return struct.unpack("<f", bytes.fromhex(c.request("read_mem", addr=hex(at), size=4)["bytes"]))[0]


def main_thread(pid: int) -> int:
    timed = [(t[0], tid) for tid in suspend.thread_ids(pid) if (t := suspend.thread_times(tid))]
    return min(timed)[1]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--name", required=True, help="the game's process name (as suspend.py takes it)")
    ap.add_argument("--force", default="DumperTestActor::F32", help="a numeric field to force")
    a = ap.parse_args()

    ck = Checks()
    pid = suspend.pids(a.name)[0][0]
    ui = PipeClient(pid=pid, timeout=60)
    ui.connect()
    ui.ensure_scanned()
    print(f"game pid {pid}, DLL build {ui.request('get_pointers').get('build_number')}")

    cls, fld = a.force.split("::")
    pawn = ui.request("teleport_get_pose").get("pawn_addr") or ui.request("get_time_state")["dilation"]["pawn"]["owner_addr"]
    found = [i for i in ui.request("find_instances", class_name=cls, exact_match=True).get("instances") or []
             if not i["name"].startswith("Default__")]
    inst = found[0]["addr"] if found else None
    ck.check(bool(inst), f"a live {cls} is there to force", found)

    def read() -> dict:
        t, m = ui.request("get_time_state")["dilation"], ui.request("get_movement_params")
        m = m.get("params", m)
        out = {"god: bCanBeDamaged": field(ui, pawn, "bCanBeDamaged"),
               "time:global": number(ui, t["global"]), "time:pawn": number(ui, t["pawn"]),
               "foreground_lock": ui.request("get_foreground_lock").get("state")}
        for knob in ("walk_speed", "gravity", "jump"):
            out[f"movement:{knob}"] = number(ui, m[knob])
        if inst:
            out[f"force:{fld}"] = field(ui, inst, fld)
        out["fly: MovementMode"] = ui.request("fly_get_state").get("current_mode")
        return out

    before = read()
    ck.check(not any(h["active"] for h in holds_by_name(ui).values()), "nothing is held to begin with")
    ai = Child(pid)
    tid = main_thread(pid)
    took = {
        "god_mode": ai.request("set_god_mode", enable=True),
        "foreground_lock": ai.request("set_foreground_lock", enable=True),
        "movement:walk_speed": ai.request("set_movement_multiplier", knob="walk_speed", multiplier=2.0),
        "movement:gravity": ai.request("set_movement_multiplier", knob="gravity", multiplier=0.5),
        "movement:jump": ai.request("set_movement_multiplier", knob="jump", multiplier=2.0),
        "time:global": ai.request("set_time_dilation", target="global", value=0.5),
        "time:pawn": ai.request("set_time_dilation", target="pawn", value=0.25),
        "force": ai.request("force_field", class_name=cls, field_name=fld, kind="numeric", value=4321.0),
        "fly": ai.request("fly_set", enable=True),
        "see-through": ai.request("seethrough_set", enable=True, count=3),
    }
    time.sleep(1.5)
    held = holds_by_name(ui)
    active = sorted(k for k, h in held.items() if h["active"])
    ck.check(len(active) >= 9 and all(held[k]["holder"].get("background") for k in active),
             f"the AI session holds {len(active)}: {', '.join(active)}", took)
    during = read()
    for k, v in before.items():
        ck.check(during[k] != v, f"{k}: {v} -> {during[k]} while held", "unchanged")
    ck.check(ui.request("seethrough_get_state").get("active"), "See-through is on")

    try:
        suspend.act_tid(a.name, tid, resume=False)
        time.sleep(1.0)
        fires = [ui.request("get_diagnostics").get("game_thread", {}).get("hook_fire_count") for _ in (0, 1)
                 if time.sleep(0.5) is None]
        ck.check(fires[0] == fires[1], f"the game thread is stuck (hook fires {fires[0]} == {fires[1]})", fires)
        t0 = time.monotonic()
        ai.leave()
        left = None
        while time.monotonic() - t0 < 20:
            left = [k for k, h in holds_by_name(ui).items() if h["active"]]
            if not left:
                break
            time.sleep(0.1)
        ck.check(not left, f"every hold is over {time.monotonic() - t0:.1f} s after it left, the thread still stuck", left)
        after = read()
        for k, v in before.items():
            same = after[k] == v if not isinstance(v, float) else abs(after[k] - v) < 1e-4
            ck.check(same, f"{k}: back to {v}", after[k])
        s = ui.request("seethrough_get_state")
        ck.check(not s.get("active"), f"See-through is off (hidden_count {s.get('hidden_count')})", s)
    finally:
        suspend.act_tid(a.name, tid, resume=True)
    time.sleep(1.5)
    s = ui.request("seethrough_get_state")
    ck.check(not s.get("hidden_count"), "resumed: no actor is left hidden", s)
    end = read()
    ck.check(all(end[k] == v or (isinstance(v, float) and abs(end[k] - v) < 1e-4) for k, v in before.items()),
             "resumed: every value stays as it was", {k: (before[k], end[k]) for k in before if before[k] != end[k]})
    ui.close()
    print(f"\n{ck.passed} ok, {len(ck.failures)} failed")
    return 1 if ck.failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
