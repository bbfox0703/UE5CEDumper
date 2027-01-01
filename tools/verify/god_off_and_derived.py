"""Live check [GODMODE-OFF-STRIPS-GAME-PROTECTION] [INVOKE-PICKER-DERIVED] on a running game, with the real pawn.

    uv run python tools/verify/launch_dumpertest.py shipping
    uv run python tools/verify/inject.py --pid $(cat out/host.pid)
    UE5DUMP_PID=$(cat out/host.pid) uv run python tools/verify/god_off_and_derived.py

God Mode: OFF gives back a pawn that could be damaged; a pawn the "game" protects (here: this script clears the bit
before the ON) stays protected after an OFF, which answers 1; one more OFF, with nothing held, makes it damageable. The
byte the flag sits in is compared whole, so a neighbour's bit that moved would show.

find_instances: by derivation, `Actor` gives the player's pawn and no template; the name test gives neither.
The pawn's byte is put back and God Mode is off at the end, whatever happens.
"""
from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from pipe_client import PipeClient  # noqa: E402

failures: list[str] = []


def check(ok: bool, what: str, detail: object = "") -> None:
    print(f"  {'ok  ' if ok else 'FAIL'}  {what}  {detail}")
    if not ok:
        failures.append(what)


def main() -> int:
    with PipeClient(timeout=60) as c:
        c.ensure_scanned()
        ptrs = c.request("get_pointers")
        print("DLL build", ptrs.get("build_number"))

        def read(addr: int, size: int) -> bytes:
            return bytes.fromhex(c.request("read_mem", addr=hex(addr), size=size)["bytes"])

        t = c.request("get_trainer_offsets")
        at = int.from_bytes(read(int(ptrs["gworld"], 16), 8), "little")
        for hop in t["chain"]:
            at += hop["offset"]
            if hop["deref"]:
                at = int.from_bytes(read(at, 8), "little")
        pawn = at
        bit = next(b for b in t["god_bits"] if b["name"] == "bCanBeDamaged")
        flag, mask = pawn + bit["byte_offset"], bit["mask"]
        first = read(flag, 1)[0]
        print(f"  pawn 0x{pawn:X}  flag 0x{flag:X} mask 0x{mask:02X} byte 0x{first:02X}  god_bits {[b['name'] for b in t['god_bits']]}")

        def god(on: bool) -> int:
            return c.request("set_god_mode", enable=on)["state"]

        def put(value: int) -> None:
            c.request("write_mem", addr=hex(flag), bytes=f"{value:02X}")

        try:
            free, kept = first | mask, first & ~mask & 0xFF
            put(free)
            check(god(True) == 1 and read(flag, 1)[0] == kept, "ON protects a pawn that could be damaged")
            check(god(False) == 0 and read(flag, 1)[0] == free, "OFF gives it back")
            put(kept)
            check(god(True) == 1, "ON over a pawn the game protects")
            s = god(False)
            check(s == 1 and read(flag, 1)[0] == kept, "OFF leaves that protection, and says so", f"state {s}")
            s = god(False)
            check(s == 0 and read(flag, 1)[0] == free, "one more OFF, with nothing held, ends it", f"state {s}")
        finally:
            god(False)
            put(first)

        derived = c.request("find_instances", class_name="Actor", derived=True, limit=50000)
        named = c.request("find_instances", class_name="Actor", limit=50000)
        addrs = {int(i["addr"], 16) for i in derived["instances"]}
        check(derived.get("derived") is True and pawn in addrs, "by derivation, Actor has the pawn", f"{derived['total']} objects")
        check(not any(i["name"].startswith("Default__") for i in derived["instances"]), "...and no class default")
        check("derived" not in named and pawn not in {int(i["addr"], 16) for i in named["instances"]},
              "the name test has not", f"{named['total']} objects")
        few = c.request("find_instances", class_name="Actor", derived=True, limit=2)
        check(few["total"] == 2 and few["truncated"], "a cut list says so")
    print("FAILED: " + "; ".join(failures) if failures else "all passed")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
