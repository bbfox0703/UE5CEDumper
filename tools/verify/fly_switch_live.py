"""Live check for [FLY-NOCLIP-SWITCH-2026-12-30], [FLY-MODE-NONE-2026-12-30] and [SEETHRU-FREED-ACTOR-2026-12-30].

    uv run python tools/verify/fly_switch_live.py [--pid N]

Needs a DumperTest (its third-person map) with build 3849 or later injected, and no other client that flies. It makes a
second pawn with the game's own functions (UnPossess, then the game mode's RestartPlayer), so nothing but the running game
answers. It destroys the first pawn and one wall at the end, so the game must be closed afterwards.

  N1 Noclip on pawn A, switch to pawn B: B passes through walls and A collides again, with Fly still on
  N2 back to A: A passes, B collides
  N3 Fly off: both collide
  N4 Noclip on A, A destroyed, B possessed: B passes; off, and B collides, with no failed call
  M1 Fly turned on while the movement mode is None, turned off: the pawn walks (or falls)
  M2 the game asks for Falling while Fly holds the mode: Fly off gives a mode the pawn moves in
  S1 See-through hides a wall, the wall is destroyed: the record is empty, and an OFF ends clean

Exit code 0 only when every check passes.
"""
from __future__ import annotations

import argparse
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from pipe_client import PipeClient  # noqa: E402

MODE_NONE, MODE_WALKING, MODE_FALLING, MODE_FLYING = 0, 1, 3, 5
bad = 0


def check(what, ok, detail=""):
    global bad
    bad += not ok
    print(f"  {'ok  ' if ok else 'FAIL'}  {what}" + (f"   [{detail}]" if detail != "" else ""))
    return ok


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--pid", type=int)
    a = ap.parse_args()
    c = PipeClient(pid=a.pid, timeout=60)
    c.connect()
    print("build", c.request("get_pointers").get("build_number"))
    c.ensure_scanned()

    def live(cls):
        rows = c.request("find_instances", class_name=cls, exact_match=True, limit=50).get("instances", [])
        return [r["addr"] for r in rows if not r["name"].startswith("Default__")]

    def call(obj, fn, params=""):
        r = c.request("invoke_function", instance_addr=obj, func_name=fn, params_hex=params)
        if not r.get("ok") or r.get("result") != 0:
            raise SystemExit(f"{fn} on {obj}: {r.get('error')}")
        return bytes.fromhex(r.get("result_hex", ""))

    def ptr(addr):
        return int(addr, 16).to_bytes(8, "little").hex()

    def collides(pawn):
        return call(pawn, "GetActorEnableCollision")[-1] != 0

    def until(what, seconds=5.0):
        end = time.time() + seconds
        while time.time() < end:
            if what():
                return True
            time.sleep(0.1)
        return bool(what())

    def fly(**kw):
        return c.request("fly_set", **kw)

    def mode():
        return c.request("fly_get_state").get("current_mode")

    pc = live("PlayerController")[0]
    pawn_cls = "BP_ThirdPersonCharacter_C"
    first = live(pawn_cls)[0]
    game_mode = next(iter(live("BP_ThirdPersonGameMode_C") or live("DumperTestGameMode")))
    call(pc, "UnPossess")
    call(game_mode, "RestartPlayer", ptr(pc))
    pawns = live(pawn_cls)
    second = next((p for p in pawns if p != first), None)
    if not check("setup: a second pawn", second is not None, f"{len(pawns)} pawns"):
        return 1
    call(pc, "Possess", ptr(first))
    check("setup: both collide", collides(first) and collides(second))

    print("Noclip across a switch")
    fly(noclip=True, enable=True)
    check("setup: the first passes through walls", until(lambda: not collides(first)))
    call(pc, "Possess", ptr(second))
    check("N1 the second passes, the first collides again, Fly is on",
          until(lambda: not collides(second) and collides(first)) and c.request("fly_get_state")["active"],
          f"first {collides(first)} second {collides(second)}")
    call(pc, "Possess", ptr(first))
    check("N2 and the other way round", until(lambda: not collides(first) and collides(second)),
          f"first {collides(first)} second {collides(second)}")
    fly(enable=False)
    check("N3 off: both collide", until(lambda: collides(first) and collides(second)))

    print("The mode an OFF gives back")
    fly(noclip=False)
    cmc = c.request("fly_get_state")["cmc_addr"]
    call(cmc, "DisableMovement")
    check("setup: no movement", mode() == MODE_NONE, mode())
    fly(enable=True)
    check("setup: Fly on", until(lambda: mode() == MODE_FLYING))
    fly(enable=False)
    check("M1 turned on in a cutscene, turned off: the pawn can move", mode() in (MODE_WALKING, MODE_FALLING), mode())
    fly(enable=True)
    call(cmc, "SetMovementMode", f"{MODE_FALLING:02x}00")
    time.sleep(0.5)
    check("setup: Fly holds the mode", mode() == MODE_FLYING, mode())
    fly(enable=False)
    check("M2 the game asked for another one meanwhile", mode() in (MODE_WALKING, MODE_FALLING), mode())

    print("A pawn that is gone")
    fly(noclip=True, enable=True)
    check("setup: the first passes through walls", until(lambda: not collides(first)))
    call(pc, "Possess", ptr(second))
    call(first, "K2_DestroyActor")
    check("N4 the second passes", until(lambda: not collides(second)))
    fly(enable=False)
    check("N4 off: it collides", until(lambda: collides(second)))
    fly(noclip=False)

    print("A hidden wall that is gone")
    c.request("seethrough_set", enable=True, count=3)

    def hidden():
        return c.request("seethrough_get_state").get("hidden_actors", [])
    if check("setup: See-through hides something", until(lambda: bool(hidden()), 8), c.request("seethrough_get_state")):
        wall = hidden()[0]
        call(wall, "K2_DestroyActor")
        check("S1 the destroyed one leaves the record", until(lambda: wall not in hidden()), hidden())
    c.request("seethrough_set", enable=False)
    st = c.request("seethrough_get_state")
    check("S1 off: nothing left hidden", st["hidden_count"] == 0 and not st["restore_pending"], st)
    c.close()
    print("RESULT:", "PASS" if not bad else f"FAIL ({bad})")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
