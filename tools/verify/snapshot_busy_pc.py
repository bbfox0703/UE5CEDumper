"""[W4-DEEPWALK-750MS] Is a snapshot of a very large container the same on a busy PC as on an idle one?

    uv run python tools/verify/snapshot_busy_pc.py --pid <DumperTest, injected>

A snapshot reads one object's containers until a count (50,000 elements) or a time (750 ms) stops it. The count gives the
same elements each time; the time does not. The fixture builds a container just under and one far over the count, and each
is captured on the idle PC, then with the game held to ONE logical processor that a busy process of a higher priority takes
most of. So the game is starved and the rest of the PC is not. The hold is given back at the end.

PASS: the capture took more than twice as long, and its elements are the idle ones, or it says it was cut (`arrays_cut`).
"""
import argparse
import ctypes
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from host_python import host_python  # noqa: E402
from pipe_client import PipeClient  # noqa: E402

K = ctypes.WinDLL("kernel32", use_last_error=True)
K.OpenProcess.restype = ctypes.c_void_p
HIGH = 0x80   # HIGH_PRIORITY_CLASS: at an equal priority the game's worker keeps its turn, and nothing gets slower
RIVAL = """
import sys, time
share = int(sys.argv[1])
while True:
    end = time.perf_counter() + share / 1000
    while time.perf_counter() < end: pass
    time.sleep((100 - share) / 1000)
"""


def affinity(pid, mask=None):
    """The processors `pid` may use; sets them when `mask` is given."""
    h = ctypes.c_void_p(K.OpenProcess(0x1F0FFF if mask else 0x400, False, pid))
    a, b = ctypes.c_size_t(), ctypes.c_size_t()
    if mask:
        assert K.SetProcessAffinityMask(h, ctypes.c_size_t(mask)), ctypes.get_last_error()
    K.GetProcessAffinityMask(h, ctypes.byref(a), ctypes.byref(b))
    K.CloseHandle(h)
    return a.value


def capture(c, addr, index):
    r = c.request("snapshot_chunk", offset=index, limit=1, array_cap=400, game_only=False, data_type="NumericNoByte")
    o = [x for x in r["objects"] if int(x["addr"], 16) == int(addr, 16)][0]
    deep = [a for a in o.get("arrays", []) if a["field"].startswith("Deep_Buckets")]
    n = sum(len(a["elements"]) for a in deep)
    digest = hashlib.sha1(json.dumps(deep, sort_keys=True).encode()).hexdigest()[:12]
    return n, digest, bool(o.get("arrays_cut")), r["walk_ms"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    ap.add_argument("--busy", type=int, nargs="+", default=[80, 90, 97], help="percent of the game's one processor taken")
    ap.add_argument("--repeat", type=int, default=2)
    a = ap.parse_args()
    bad = 0
    with PipeClient(pid=a.pid, timeout=60) as c:
        c.ensure_scanned()
        actor = next(x for x in c.request("find_instances", class_name="DumperTestActor")["instances"]
                     if not x["name"].startswith("Default__"))
        addr, index = actor["addr"], actor["index"]
        for name, dims, want_cut in (("under the count", (4, 50, 200), False), ("over the count", (4, 80, 250), True)):
            c.request("invoke_function", func_name="A9_BuildDeepContainers", instance_addr=addr,
                      parms_size=12, params_hex=struct.pack("<iii", *dims).hex())
            time.sleep(1)
            idle = [capture(c, addr, index) for _ in range(a.repeat)]
            print("%s %s, idle: %s ms, %s elements, cut %s" % (
                name, dims, [x[3] for x in idle], idle[0][0], idle[0][2]), flush=True)
            for share in a.busy:
                was, rival = affinity(a.pid), None
                try:
                    rival = subprocess.Popen([host_python(), "-c", RIVAL, str(share)], creationflags=HIGH)
                    affinity(rival.pid, 4)
                    affinity(a.pid, 4)
                    time.sleep(1)
                    busy = [capture(c, addr, index) for _ in range(a.repeat)]
                finally:
                    affinity(a.pid, was)
                    if rival:
                        rival.kill()
                slow = min(x[3] for x in busy) > 2 * max(x[3] for x in idle)
                differs = [x for x in busy if x[:2] != idle[0][:2]]
                told = all(x[2] for x in differs)
                ok = slow and told and idle[0][2] == want_cut and len({x[:3] for x in idle}) == 1 and idle[0][0] > 1000
                bad += not ok
                print("  %s %d%% of the processor taken: %s ms%s; %d of %d captures differ from the idle one%s" % (
                    "PASS" if ok else "FAIL", share, [x[3] for x in busy], "" if slow else " (NOT slower: proves nothing)",
                    len(differs), len(busy), ", each says it was cut: %s" % told if differs else ""), flush=True)
    print("ALL PASS" if not bad else "%d FAILED" % bad)
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
