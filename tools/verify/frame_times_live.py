"""Frame times of the running game, written by nothing in the game: one double is read from outside, very often.

    uv run python tools/verify/frame_times_live.py --seconds 60 --out out/frames.csv
    uv run python tools/verify/frame_times_live.py --seconds 75 -- uv run python tools/verify/livefuncs_snap_live.py ...

UWorld::RealTimeSeconds grows by the frame's own length once a frame, so the steps of that double ARE the frame times,
and a sample that misses a step still adds up. GameplayStatics::GetRealTimeSeconds says what the double holds; it is found
in the world's memory by that value, twice. With a command after `--`, its output lines are stamped and the frame times are
told apart by them, so a hitch can be put beside what the command did. A hitch is a frame over twice the median and 8 ms more.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import pathlib
import statistics
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from pipe_client import PipeClient  # noqa: E402

WORLD_BYTES = 0x1000


def find_clock(c):
    """The address and the width ('d' or 'f') of the world's RealTimeSeconds."""
    world = int(c.request("walk_world").get("world_addr") or c.request("walk_world")["world"]["addr"], 16)

    def told():
        r = c.request("invoke_function", class_name="GameplayStatics", func_name="GetRealTimeSeconds",
                      params_hex=struct.pack("<Q", world).hex())
        if r.get("result") != 0:
            raise SystemExit("GetRealTimeSeconds did not run: %s" % r.get("error"))
        raw = bytes.fromhex(r["result_hex"])[8:]
        return struct.unpack("<d", raw[:8])[0] if len(raw) >= 8 else struct.unpack("<f", raw[:4])[0]

    left = None
    for _ in range(3):
        want = told()
        body = bytes.fromhex(c.request("read_mem", addr="0x%X" % world, size=WORLD_BYTES)["bytes"])
        now = {(o, k) for k, n in (("d", 8), ("f", 4)) for o in range(0, len(body) - 7, n)
               if 0 <= struct.unpack_from("<" + k, body, o)[0] - want < 0.5}
        left = now if left is None else left & now
        time.sleep(0.7)
    if not left:
        raise SystemExit("no field of the world holds its real time")
    off, kind = sorted(left, key=lambda x: (x[1] != "d", x[0]))[-1] if all(k == "f" for _, k in left) else \
        max(x for x in left if x[1] == "d")
    print("world 0x%X: the clock is the %s at +0x%X (%d fields fit)" % (world, kind, off, len(left)))
    return world + off, kind


def record(pid, addr, kind, stop, out):
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.OpenProcess.restype = wt.HANDLE
    k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
    h = k32.OpenProcess(0x0010, False, pid)
    v = (ctypes.c_double if kind == "d" else ctypes.c_float)()
    last = None
    while not stop.is_set():
        if not k32.ReadProcessMemory(h, addr, ctypes.byref(v), ctypes.sizeof(v), None):
            print("the clock stopped reading: the world is gone")
            break
        if v.value != last:
            if last is not None:
                out.append((time.time(), (v.value - last) * 1000.0))
            last = v.value
        time.sleep(0.0005)
    k32.CloseHandle(h)


def report(name, rows):
    if len(rows) < 20:
        return
    ms = sorted(r[1] for r in rows)
    mid = statistics.median(ms)
    hitch = [r for r in rows if r[1] > 2 * mid and r[1] > mid + 8]
    print("%-34s %6d frames  median %6.2f  p99 %6.2f  p99.9 %6.2f  worst %7.2f ms  hitches %d"
          % (name[:34], len(ms), mid, ms[int(len(ms) * .99)], ms[int(len(ms) * .999)], ms[-1], len(hitch)))
    for t, d in hitch[:12]:
        print("      %8.3f s  %6.1f ms" % (t - rows[0][0], d))
    if len(hitch) > 1:
        print("      gaps between hitches:", " ".join("%.2f" % (b[0] - a[0]) for a, b in zip(hitch, hitch[1:]))[:160])


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--seconds", type=float, default=60)
    ap.add_argument("--out")
    ap.add_argument("command", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cmd = a.command[1:] if a.command[:1] == ["--"] else a.command
    pid = int(os.environ["UE5DUMP_PID"])
    with PipeClient(pid=pid) as c:
        c.assert_build()
        c.ensure_scanned()
        addr, kind = find_clock(c)
    rows, marks, stop = [], [], threading.Event()
    t = threading.Thread(target=record, args=(pid, addr, kind, stop, rows), daemon=True)
    t.start()
    begin, code = time.time(), 0
    if cmd:
        p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                             errors="replace", env=dict(os.environ, PYTHONUNBUFFERED="1", PYTHONIOENCODING="utf-8"))
        for line in p.stdout:
            marks.append((time.time(), line.rstrip()))
            print("  [%6.2f] %s" % (time.time() - begin, line.rstrip()[:170]))
        code = p.wait()
    else:
        time.sleep(a.seconds)
    stop.set()
    t.join(2)
    report("all", rows)
    cuts = [m for i, m in enumerate(marks) if i == 0 or m[0] - marks[i - 1][0] > 2]
    for (s, name), (e, _) in zip(cuts, cuts[1:] + [(time.time(), "")]):
        report("after " + name.strip()[:26], [r for r in rows if s <= r[0] < e])
    if a.out:
        pathlib.Path(a.out).write_text("".join("%.4f,%.3f\n" % (x - begin, d) for x, d in rows), encoding="utf-8")
    return code


if __name__ == "__main__":
    sys.exit(main())
