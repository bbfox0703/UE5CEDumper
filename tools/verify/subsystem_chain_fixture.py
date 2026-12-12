r"""Live rig for `[FIXTURE-SUBSYSTEM-CHAIN]`: the subsystem-chain fixture, checked end to end on a packaged game.

    uv run python tools/verify/subsystem_chain_fixture.py --exe <packaged Shipping exe>            # 2 runs
    uv run python tools/verify/subsystem_chain_fixture.py --exe <exe> --runs 1 --dll <UE5Dumper.dll>
    uv run python tools/verify/subsystem_chain_fixture.py --pid <pid>       # already injected; one run
    uv run python tools/verify/subsystem_chain_fixture.py --self-test       # the pure parts, no game

WHAT IT PROVES, per run, for every object of tools/ue-sample/subsystem-chain-fixture:
  1. Locate (`find_path_from_gworld`, deep) finds it with status `ok` and the expected STEP SHAPE: the subsystem
     one collection step from the World (or after OwningGameInstance), each object hanging off it by raw pointers.
  2. The chain those steps describe, followed from the GWorld STATIC the way Cheat Engine follows a pointer record
     (read 8 bytes, add the next offset), lands on an object whose Marker / Current / Max are the fixture's
     constants. A wrong offset, a wrong element or a wrong value offset reads another int or another marker.
  3. With --runs 2 (the default with --exe), the game is closed and started again and each subsystem's element
     index must be the same: the exported chain bakes that index.

THE ONE PATH THAT DEPENDS ON THE DESIGN STEP. DeepLedger is reachable by a handle in 2 steps (the world subsystem's
OnPing binding) and by raw pointers in 4. Locate takes the shortest today, so --deep-expect defaults to `handle`;
`[LOCATE-PREFER-RAW-PATH]` is the change that makes it `raw`, and flips the default with it.

WHY THE CONSTANTS LIVE HERE AND IN THE FIXTURE HEADER. The fixture's C++ cannot import Python and this rig must
not read a machine path; `--self-test` pins this side, and a run against a package pins the other.

Paths are arguments: no game install, project or fixture location is assumed (a gate must not reach outside the
repo, and this rig is not a gate). The game is started and killed by this rig only when --exe is given.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import re
import struct
import subprocess
import sys
import time

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))

COLL = "(SubsystemCollection)"

# name of the target -> (class, instance name or None, the target whose object must be its Outer or None,
#                         (marker, current, max) or None)
# The numbers are SCF_* and the values the fixture's .cpp assigns. Targets are resolved in this order, so an
# Outer target comes first. The Outer pick exists because CreateDefaultSubobject also makes a template of the
# component under the holder's class default object, with the same name: find_instances lists both.
TARGETS = {
    "world_subsystem": ("SCFWorldSubsystem", None, None, None),
    "world_ledger": ("SCFLedger", "SCFWorldLedger", None, (0x5CF10001, 6, 72)),
    "holder": ("SCFHolder", None, None, None),
    "status": ("SCFStatusComponent", None, "holder", (0x5CF10004, 5, 50)),
    "deep_ledger": ("SCFLedger", "SCFDeepLedger", None, (0x5CF10002, 11, 99)),
    "gi_subsystem": ("SCFGameInstanceSubsystem", None, None, None),
    "gi_ledger": ("SCFLedger", "SCFGameInstanceLedger", None, (0x5CF10003, 2, 31)),
}

# Which object assigns which constants in the fixture's .cpp: (marker macro, the expression the values are
# assigned through). The self-test checks each triple inside its own block, so swapped values fail it.
CPP_BLOCKS = {
    "world_ledger": ("SCF_MARKER_WORLD_LEDGER", "Ledger->"),
    "status": ("SCF_MARKER_STATUS", ""),
    "deep_ledger": ("SCF_MARKER_DEEP_LEDGER", "Status->DeepLedger->"),
    "gi_ledger": ("SCF_MARKER_GI_LEDGER", "Ledger->"),
}

# Expected step shapes: "coll" is a collection step, "Name{h}" a step through a handle.
SHAPES = {
    "world_subsystem": ["coll"],
    "world_ledger": ["coll", "Ledger"],
    "holder": ["coll", "Holder"],
    "status": ["coll", "Holder", "Status"],
    "deep_ledger@handle": ["coll", "OnPing{h}"],
    "deep_ledger@raw": ["coll", "Holder", "Status", "DeepLedger"],
    "gi_subsystem": ["OwningGameInstance", "coll"],
    "gi_ledger": ["OwningGameInstance", "coll", "Ledger"],
}


# ---------------------------------------------------------------- pure parts (self-tested)

def shape_of(steps):
    out = []
    for s in steps:
        name = str(s.get("field_name", ""))
        tok = "coll" if name.startswith(COLL) else name
        if s.get("via_handle"):
            tok += "{h}"
        out.append(tok)
    return out


def expected_shape(target, deep_expect):
    return SHAPES[f"{target}@{deep_expect}"] if target == "deep_ledger" else SHAPES[target]


def chain_offsets(steps):
    """The Cheat Engine pointer offsets from the GWorld static to the step list's last object, or None when a step
    is a handle (a handle is not a pointer, so no CE pointer chain can cross it).

    A plain object step is one dereference at field_offset. A container step is two: the container's data pointer at
    field_offset, then the element's object pointer at index * stride + value offset. The trailing 0 makes the
    record's address the object itself, as the exported record does."""
    offs = []
    for s in steps:
        if s.get("via_handle"):
            return None
        fo = int(s["field_offset"])
        idx = int(s.get("element_index", -1))
        if idx >= 0:
            stride = int(s.get("elem_stride", 0))
            if stride <= 0:
                return None
            offs += [fo, idx * stride + int(s.get("elem_value_offset", 0))]
        else:
            offs.append(fo)
    return offs + [0]


def follow(read8, base, offsets):
    """CE's pointer arithmetic: from the base address, read 8 bytes and add the next offset, once per offset."""
    a = base
    for off in offsets:
        a = read8(a) + off
    return a


def self_test():
    bad = 0

    def check(name, got, want):
        nonlocal bad
        ok = got == want
        bad += not ok
        print(("  ok   " if ok else "  FAIL ") + name + ("" if ok else f": got {got!r}, want {want!r}"))

    coll = {"field_name": "(SubsystemCollection).Value", "field_offset": 0x9F0, "element_index": 38,
            "elem_stride": 24, "elem_value_offset": 8}
    bart = {"field_name": "Bartender", "field_offset": 0xB8, "element_index": -1}
    stat = {"field_name": "DrinkerStatus", "field_offset": 0x340, "element_index": -1}
    # The chain the UI exported for the commercial game this fixture copies, and Cheat Engine resolved.
    check("chain through a collection", chain_offsets([coll, bart, stat]), [0x9F0, 0x398, 0xB8, 0x340, 0])
    check("a plain step", chain_offsets([bart]), [0xB8, 0])
    check("an array element (no value offset)",
          chain_offsets([{"field_name": "A", "field_offset": 0x10, "element_index": 2, "elem_stride": 8}]),
          [0x10, 0x10, 0])
    check("a handle step has no chain", chain_offsets([coll, dict(bart, via_handle=True)]), None)
    check("an element with no stride has no chain",
          chain_offsets([{"field_name": "A", "field_offset": 0x10, "element_index": 2}]), None)
    check("shape tokens", shape_of([coll, dict(bart, via_handle=True), stat]), ["coll", "Bartender{h}", "DrinkerStatus"])
    check("deep ledger, handle", expected_shape("deep_ledger", "handle"), ["coll", "OnPing{h}"])
    check("deep ledger, raw", expected_shape("deep_ledger", "raw"), ["coll", "Holder", "Status", "DeepLedger"])

    mem = {0x1000: 0x2000, 0x2000 + 0x9F0: 0x3000, 0x3000 + 0x398: 0x4000, 0x4000 + 0xB8: 0x5000,
           0x5000 + 0x340: 0x6000}
    check("follow", follow(mem.__getitem__, 0x1000, [0x9F0, 0x398, 0xB8, 0x340, 0]), 0x6000)
    # The fixture's constants, each tied to its own object.
    hdr = (REPO / "tools/ue-sample/subsystem-chain-fixture/SubsystemChainFixture.h").read_text(encoding="utf-8")
    cpp = (REPO / "tools/ue-sample/subsystem-chain-fixture/SubsystemChainFixture.cpp").read_text(encoding="utf-8")
    for target, (macro, via) in CPP_BLOCKS.items():
        marker, cur, mx = TARGETS[target][3]
        check(f"header {macro} = 0x{marker:X}",
              re.search(rf"#define\s+{macro}\s+0x{marker:X}\b", hdr) is not None, True)
        check(f"cpp {target}: {via}Marker/Current/Max = {macro}/{cur}/{mx}",
              re.search(rf"{re.escape(via)}Marker = {macro};\s*{re.escape(via)}Current = {cur};"
                        rf"\s*{re.escape(via)}Max = {mx};", cpp) is not None, True)
    check("a swapped value would fail the pin",
          re.search(r"Ledger->Marker = SCF_MARKER_WORLD_LEDGER;\s*Ledger->Current = 11;", cpp) is None, True)
    print(f"\nself-test: {'PASS' if not bad else f'{bad} FAILED'}")
    return 1 if bad else 0


# ---------------------------------------------------------------- live parts

class Live:
    def __init__(self, pid, timeout=240.0, connect_s=180):
        from pipe_client import PipeClient
        # The DLL opens its pipe only after its own init, which on a cold game outlasts PipeClient's default wait.
        self.c = PipeClient(pid=pid, timeout=timeout).connect(retries=connect_s, delay=1.0)

    def req(self, cmd, **kw):
        r = self.c.request(cmd, **kw)
        return r.get("data") or r

    def read(self, addr, size):
        r = self.req("read_mem", addr=hex(addr), size=size)
        b = bytes.fromhex(r.get("bytes", ""))
        if len(b) != size:
            raise RuntimeError(f"read_mem 0x{addr:X} returned {len(b)} of {size} bytes")
        return b

    def read8(self, addr):
        return struct.unpack("<Q", self.read(addr, 8))[0]

    def read4(self, addr):
        return struct.unpack("<i", self.read(addr, 4))[0]

    def wait_scanned(self, deadline_s=180):
        # A published GWorld is the start of init's tail, not its end: wait for the scan to settle.
        p = self.c.ensure_scanned(timeout=deadline_s)
        p = p.get("data") or p
        if not int(p.get("gworld", "0x0"), 16):
            raise RuntimeError(f"the scan settled with no GWorld: {p}")
        return p

    def instances(self, cls):
        r = self.req("find_instances", class_name=cls, exact_match=True, limit=20)
        return [i for i in r.get("instances", []) if not str(i.get("name", "")).startswith("Default__")]

    def field_offsets(self, addr, names):
        # FNames compare without case, and the pool keeps the casing first registered: UE 5.8 lists this
        # fixture's `Max` as `max` because the engine registered that spelling first.
        w = self.req("walk_instance", addr=addr, array_limit=0)
        got = {str(f.get("name", "")).lower(): f.get("offset") for f in w.get("fields", [])}
        return {n: got.get(n.lower()) for n in names}


def run_once(live, deep_expect, wait_holder_s=60):
    """One pass over every target. Returns (failures, {target: element index of its collection step})."""
    fails = []
    ptr = live.wait_scanned()
    gworld = int(ptr["gworld"], 16)
    print(f"  DLL build {ptr.get('build_number')}, {ptr.get('object_count')} objects, GWorld static 0x{gworld:X}")

    t0 = time.monotonic()
    while not live.instances("SCFHolder"):
        if time.monotonic() - t0 > wait_holder_s:
            fails.append("no SCFHolder instance: the fixture is not in this package, or the world never began play")
            return fails, {}
        time.sleep(2)

    indices, addrs = {}, {}
    for target, (cls, inst_name, outer_target, vals) in TARGETS.items():
        inst = live.instances(cls)
        if inst_name:
            inst = [i for i in inst if i.get("name") == inst_name]
        if outer_target:
            want_outer = addrs.get(outer_target)
            if want_outer is None:
                fails.append(f"{target}: its Outer target {outer_target} was not resolved")
                continue
            inst = [i for i in inst if str(i.get("outer", "")).lower() == want_outer.lower()]
        if len(inst) != 1:
            fails.append(f"{target}: expected one live {cls}{' ' + inst_name if inst_name else ''}"
                         f"{' under ' + outer_target if outer_target else ''}, found {len(inst)}")
            continue
        addr = inst[0]["addr"]
        addrs[target] = addr
        r = live.req("find_path_from_gworld", target=addr, max_depth=10, deep=True, container_depth=2)
        steps = r.get("path", r.get("steps", [])) or []
        shape = shape_of(steps)
        want = expected_shape(target, deep_expect)
        line = f"  {target:16} {cls} {addr}: status={r.get('status')} {' > '.join(shape)}"
        if r.get("status") != "ok" or shape != want:
            fails.append(f"{target}: status {r.get('status')}, shape {shape}, want status ok and {want}")
            print(line + "   ** FAIL")
            continue
        for s in steps:
            if str(s.get("field_name", "")).startswith(COLL):
                indices[target] = int(s["element_index"])

        offs = chain_offsets(steps)
        if offs is None:
            if any(tok.endswith("{h}") for tok in want):
                print(line + "   (handle path: no CE chain)")
            else:
                fails.append(f"{target}: no CE chain can be built from steps {steps}")
                print(line + "   no chain  ** FAIL")
            continue
        leaf = follow(live.read8, gworld, offs)
        chain_txt = "[" + ", ".join(f"0x{o:X}" for o in offs) + "]"
        if f"0x{leaf:X}".lower() != str(addr).lower():
            fails.append(f"{target}: chain {chain_txt} from GWorld lands on 0x{leaf:X}, not {addr}")
            print(line + f"   chain {chain_txt} -> 0x{leaf:X}  ** FAIL")
            continue
        if vals:
            fo = live.field_offsets(addr, ("Marker", "Current", "Max"))
            if None in fo.values():
                fails.append(f"{target}: the walk lists no {[k for k, v in fo.items() if v is None]}")
                continue
            got = tuple(live.read4(leaf + fo[k]) for k in ("Marker", "Current", "Max"))
            ok = got == vals
            if not ok:
                fails.append(f"{target}: read (marker, current, max) = ({got[0]:#x}, {got[1]}, {got[2]}), "
                             f"want ({vals[0]:#x}, {vals[1]}, {vals[2]})")
            print(line + f"   chain {chain_txt} -> marker {got[0]:#x} {got[1]}/{got[2]}" + ("" if ok else "  ** FAIL"))
        else:
            print(line + f"   chain {chain_txt} -> 0x{leaf:X}")
    return fails, indices


def launch(exe, extra):
    exe = pathlib.Path(exe)
    # The package root's <Project>.exe is a bootstrap that starts the real game and may exit: injecting into it
    # misses the game, and killing it leaves the game running into the next run.
    if exe.parent.name.lower() != "win64" or exe.parent.parent.name.lower() != "binaries":
        raise SystemExit(f"--exe must be the game exe under Binaries\\Win64, not {exe}")
    p = subprocess.Popen([str(exe), "-windowed", "-ResX=1280", "-ResY=720", *extra], cwd=str(exe.parent))
    return p


def inject(pid, dll):
    cmd = [sys.executable, str(HERE / "inject.py"), "--pid", str(pid)]
    if dll:
        cmd += ["--dll", str(dll)]
    r = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    print("  " + (r.stdout.strip().splitlines() or ["(no output)"])[-1])
    if r.returncode != 0:
        raise RuntimeError(f"inject.py exit {r.returncode}: {r.stderr.strip()[-400:]}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--exe", help="packaged game exe to start, inject and kill (once per run)")
    g.add_argument("--pid", type=int, help="a running game the DLL is already in; one run, the game is left running")
    g.add_argument("--self-test", action="store_true")
    ap.add_argument("--runs", type=int, default=2, help="with --exe: game starts (default 2, to check the index)")
    ap.add_argument("--dll", help="with --exe: the DLL to inject (default: inject.py's, dist/UE5Dumper.dll)")
    ap.add_argument("--boot-wait", type=float, default=20.0, help="with --exe: seconds before injecting")
    ap.add_argument("--deep-expect", choices=("handle", "raw"), default="handle",
                    help="the step shape expected for DeepLedger (see the module docstring)")
    ap.add_argument("--game-arg", action="append", default=[], help="extra command-line argument for the game")
    a = ap.parse_args()

    if a.self_test:
        return self_test()

    all_fails, all_idx = [], []
    if a.pid:
        print(f"run 1/1: pid {a.pid}")
        try:
            f, idx = run_once(Live(a.pid), a.deep_expect)
            all_fails += f
            all_idx.append(idx)
        except Exception as e:  # noqa: BLE001 -- reported as a FAIL line, as in the --exe loop
            all_fails.append(f"run 1: {e}")
    else:
        for n in range(1, a.runs + 1):
            p = launch(a.exe, a.game_arg)
            print(f"run {n}/{a.runs}: started pid {p.pid}")
            try:
                time.sleep(a.boot_wait)
                if p.poll() is not None:
                    raise RuntimeError(f"the game exited with {p.returncode} before injection")
                inject(p.pid, a.dll)
                f, idx = run_once(Live(p.pid), a.deep_expect)
                all_fails += [f"run {n}: {x}" for x in f]
                all_idx.append(idx)
            except Exception as e:  # noqa: BLE001 -- every failure is reported, and the game is always killed
                all_fails.append(f"run {n}: {e}")
            finally:
                subprocess.run(["taskkill", "/PID", str(p.pid), "/T", "/F"], capture_output=True)
                try:
                    p.wait(timeout=30)
                except subprocess.TimeoutExpired:
                    all_fails.append(f"run {n}: pid {p.pid} did not exit after taskkill")

    print("\nelement indices per run:", json.dumps(all_idx))
    if len(all_idx) > 1:
        for k in sorted(set().union(*all_idx)):
            vals = [d.get(k) for d in all_idx]
            if len(set(vals)) != 1:
                all_fails.append(f"{k}: the collection element index moved across runs: {vals}")
    for x in all_fails:
        print("FAIL:", x)
    print("RESULT:", "PASS" if not all_fails else f"FAIL ({len(all_fails)})")
    return 0 if not all_fails else 1


if __name__ == "__main__":
    sys.exit(main())
