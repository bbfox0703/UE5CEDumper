r"""Audit 4's DLL-side fixes on a running fixture: B22, B24, B46 and B11, in one session.

    uv run python tools/verify/audit4_dll_rows.py            # DumperTest Shipping, launched and killed here
    uv run python tools/verify/audit4_dll_rows.py --log      # B11 alone
    uv run python tools/verify/audit4_dll_rows.py --write-fails # a hold whose write fails, alone

B24  the automatic hook budget (8) survives more than 8 forced attempts that failed.
     Staged before the injection: ProcessEvent's first bytes become `jrcxz +7F` (never taken: rcx is `this`) and a jump
     to a copy of what they replaced. The game runs as before, and MinHook refuses to copy a jrcxz. Then forced
     attempts, the bytes put back, and an ordinary invoke, which takes the automatic path.
B22  a knob is not engaged on a base of 0, and a time hold on 0 restores the engine's 1.0.
B46  write_mem refuses a pattern that is not hex, and writes nothing.
B11  a log that cannot be opened again after its 8 MB rotation does not end the game; its lines go to init.
     Staged with a deny entry on this fixture's own log folder ("no new files"), removed on the way out.
[MOVE-TIME-WRITEFAIL-LEAVES-ACTIVE]  a movement or time hold whose first write fails answers -10 and stays on, and the
     worker writes it once it can. Staged by the DLL's own import of VirtualProtect answering "no" for that command.
"""
import ctypes
import getpass
import os
import pathlib
import re
import struct
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from host_python import host_python  # noqa: E402
from pipe_client import PipeClient  # noqa: E402

LOGS = pathlib.Path(os.environ["LOCALAPPDATA"]) / "UE5CEDumper" / "Logs" / "DumperTest-Win64-Shipping"
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.OpenProcess.restype = ctypes.c_void_p
k32.VirtualAllocEx.restype = ctypes.c_void_p
k32.VirtualAllocEx.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint32, ctypes.c_uint32]
for f in ("ReadProcessMemory", "WriteProcessMemory"):
    getattr(k32, f).argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
k32.VirtualProtectEx.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint32, ctypes.c_void_p]
ntdll = ctypes.WinDLL("ntdll")
ntdll.NtSuspendProcess.argtypes = ntdll.NtResumeProcess.argtypes = [ctypes.c_void_p]
FAILS = []


def check(row, ok, what):
    print("  %s %-5s %s" % ("PASS" if ok else "FAIL", row, what), flush=True)
    if not ok:
        FAILS.append(row)


def log(cat="*"):
    return "".join(p.read_text(encoding="utf-8", errors="replace") for p in LOGS.glob(cat + "-0.log"))


def run(*a):
    r = subprocess.run([host_python(), *map(str, a)], capture_output=True, text=True, errors="replace")
    if r.returncode:
        raise SystemExit("%s\n%s%s" % (a, r.stdout, r.stderr))
    return r.stdout


def launch():
    run(HERE / "launch_dumpertest.py", "shipping")
    return int((HERE.parent.parent / "out" / "host.pid").read_text())


def base_of(pid):
    m = re.search(r"0x([0-9A-Fa-f]+)\S*\s.*DumperTest-Win64-Shipping\.exe|DumperTest-Win64-Shipping\.exe.*?0x([0-9A-Fa-f]+)",
                  run(HERE / "inject.py", "--pid", pid, "--modules"))
    return int(m.group(1) or m.group(2), 16) if m else module_base(pid)


def module_base(pid):
    psapi = ctypes.WinDLL("psapi")
    psapi.EnumProcessModules.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    h = k32.OpenProcess(0x1F0FFF, False, pid)
    mods, need = (ctypes.c_void_p * 1)(), ctypes.c_uint32()
    if not psapi.EnumProcessModules(h, mods, 8, ctypes.byref(need)):
        raise SystemExit("EnumProcessModules failed")
    return mods[0]          # the exe is always the first


def rd(h, a, n):
    b = ctypes.create_string_buffer(n)
    if not k32.ReadProcessMemory(h, a, b, n, None):
        raise SystemExit("read %X failed" % a)
    return b.raw


def wr(h, a, data):
    old = ctypes.c_uint32()
    k32.VirtualProtectEx(h, a, len(data), 0x40, ctypes.byref(old))
    ok = k32.WriteProcessMemory(h, a, data, len(data), None)
    k32.VirtualProtectEx(h, a, len(data), old.value, ctypes.byref(old))
    if not ok:
        raise SystemExit("write %X failed" % a)


def stage(pid, pe, stolen):
    """ProcessEvent's first `stolen` bytes run from a cave; its entry opens with an untaken jrcxz."""
    h = k32.OpenProcess(0x1F0FFF, False, pid)
    base = module_base(pid)
    cave = next(c for c in (k32.VirtualAllocEx(h, base - i * 0x10000, 0x1000, 0x3000, 0x40) for i in range(16, 4000)) if c)
    orig = rd(h, pe, stolen)
    wr(h, cave, orig + b"\xE9" + struct.pack("<i", pe + stolen - (cave + stolen + 5)))
    patch = b"\xE3\x7F\xE9" + struct.pack("<i", cave - (pe + 7)) + b"\x90" * (stolen - 7)
    ntdll.NtSuspendProcess(h)
    wr(h, pe, patch)
    ntdll.NtResumeProcess(h)
    return h, orig


def probe():
    """Where this build's ProcessEvent is, as an offset in the exe, and how many of its bytes make whole instructions."""
    pid = launch()
    try:
        run(HERE / "inject.py", "--pid", pid)
        with PipeClient(pid=pid, timeout=60) as c:
            c.ensure_scanned()
            c.request("pe_profile_start")
            time.sleep(2)
            c.request("pe_profile_stop")
        pe = int(re.findall(r"hook installed at 0x([0-9A-F]+)", log())[-1], 16)
        return pe - module_base(pid)
    finally:
        kill(pid)


def kill(pid):
    subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True)
    time.sleep(1)


def log_only():
    pid = launch()
    try:
        run(HERE / "inject.py", "--pid", pid)
        with PipeClient(pid=pid, timeout=60) as c:
            rotation(c, pid)
    finally:
        subprocess.run(["icacls", str(LOGS), "/remove:d", getpass.getuser()], capture_output=True)
        kill(pid)
    print("ALL PASS" if not FAILS else "FAILED: %s" % FAILS)
    return bool(FAILS)


def write_fails():
    """Windows refuses the DLL one protection change: its own import of VirtualProtect answers 0 for one command."""
    import pefile
    dll = HERE.parent.parent / "build/bin/UE5Dumper.dll"
    pe = pefile.PE(str(dll), fast_load=True)
    pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
    slot = next(i.address - pe.OPTIONAL_HEADER.ImageBase for e in pe.DIRECTORY_ENTRY_IMPORT for i in e.imports
                if i.name == b"VirtualProtect")
    pid = launch()
    try:
        run(HERE / "inject.py", "--pid", pid)
        h = k32.OpenProcess(0x1F0FFF, False, pid)
        iat = dll_base(h) + slot
        real = rd(h, iat, 8)
        no = k32.VirtualAllocEx(h, None, 0x1000, 0x3000, 0x40)
        wr(h, no, bytes.fromhex("31C0C3"))        # xor eax, eax; ret
        f4 = lambda at: struct.unpack("<f", rd(h, at, 4))[0]
        with PipeClient(pid=pid, timeout=30) as c:
            c.ensure_scanned()
            for name, on, off, key in (
                    ("movement", ("set_movement_multiplier", dict(knob="walk_speed", multiplier=2.0)),
                     ("reset_movement", dict(knob="walk_speed")), None),
                    ("time", ("set_time_dilation", dict(target="pawn", value=2.0)),
                     ("reset_time_dilation", dict(target="pawn")), "dilation")):
                r = c.request(on[0], **on[1])
                info = r[key] if key else r
                at = int(info["owner_addr"], 16) + info["field_offset"]
                check("-10", r["code"] == 0, "%s, the control: code %s, the game holds %.2f" % (name, r["code"], f4(at)))
                c.request(off[0], **off[1])
                base = f4(at)
                wr(h, iat, struct.pack("<Q", no))
                try:
                    r = c.request(on[0], **on[1])
                    time.sleep(1)
                    stuck = f4(at)
                finally:
                    wr(h, iat, real)
                info = r[key] if key else r
                check("-10", r["code"] == -10 and info["active"] and stuck == base,
                      "%s, refused: code %s, active %s, the game's %.2f stands a second" % (name, r["code"], info["active"], stuck))
                time.sleep(1)
                check("-10", abs(f4(at) - 2 * base) < 1e-3, "%s, a second after: %.2f" % (name, f4(at)))
                c.request(off[0], **off[1])
                check("-10", abs(f4(at) - base) < 1e-3, "%s, reset: %.2f" % (name, f4(at)))
        check("-10", alive(pid), "the game goes on")
    finally:
        kill(pid)
    print("ALL PASS" if not FAILS else "FAILED: %s" % FAILS)
    return bool(FAILS)


def dll_base(h):
    """Where the injected DLL sits: EnumProcessModules has every module's base, and its name is asked for each."""
    psapi = ctypes.WinDLL("psapi")
    psapi.EnumProcessModules.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    psapi.GetModuleBaseNameW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_uint32]
    mods, need, name = (ctypes.c_void_p * 1024)(), ctypes.c_uint32(), ctypes.create_unicode_buffer(260)
    psapi.EnumProcessModules(h, mods, ctypes.sizeof(mods), ctypes.byref(need))
    for m in mods[:need.value // 8]:
        psapi.GetModuleBaseNameW(h, m, name, 260)
        if name.value.lower() == "ue5dumper.dll":
            return m
    raise SystemExit("UE5Dumper.dll is not loaded")


def main():
    if sys.argv[1:] == ["--write-fails"]:
        return write_fails()
    if sys.argv[1:] == ["--log"]:
        return log_only()
    rva = int(sys.argv[1], 16) if len(sys.argv) > 1 else probe()
    print("ProcessEvent at exe+0x%X" % rva)
    pid = launch()
    deny = False
    try:
        pe = module_base(pid) + rva
        h = k32.OpenProcess(0x1F0FFF, False, pid)
        head = rd(h, pe, 32)
        print("  its first bytes: " + head.hex(" "))
        n = whole(head)
        h, orig = stage(pid, pe, n)
        time.sleep(2)
        check("B24", alive(pid), "the game runs over the staged entry (%d bytes moved)" % n)
        run(HERE / "inject.py", "--pid", pid)
        with PipeClient(pid=pid, timeout=60) as c:
            c.ensure_scanned()
            hook(c, h, pe, orig)
            zero_base(c)
            hexes(c)
            deny = True
            rotation(c, pid)
    finally:
        if deny:
            subprocess.run(["icacls", str(LOGS), "/remove:d", getpass.getuser()], capture_output=True)
        kill(pid)
    print("ALL PASS" if not FAILS else "FAILED: %s" % FAILS)
    return bool(FAILS)


def whole(head):
    """The length of the leading whole instructions, 7 bytes or more. Known encodings only; anything else stops."""
    i = 0
    while i < 7:
        b, rex = head[i], 0
        if 0x40 <= b <= 0x4F:
            rex, i, b = 1, i + 1, head[i + 1]
        if 0x50 <= b <= 0x57:
            i += 1
        elif b == 0x81 and head[i + 1] == 0xEC:
            i += 6
        elif b == 0x83 and head[i + 1] == 0xEC:
            i += 3
        elif b == 0x8D and head[i + 1] & 0xC7 == 0x44 and rex:      # lea r,[rsp+d8]
            i += 4
        elif b == 0x89 and head[i + 1] & 0xC7 == 0x44:              # mov [rsp+d8],r
            i += 4
        elif b == 0x8B and head[i + 1] >= 0xC0:
            i += 2
        else:
            raise SystemExit("ProcessEvent's entry is not one this rig can move: " + head.hex(" "))
    return i


def alive(pid):
    return str(pid) in subprocess.run(["tasklist", "/FI", "PID eq %d" % pid], capture_output=True, text=True,
                                     errors="replace").stdout


def hook(c, h, pe, orig):
    first = len(re.findall(r"hook install failed \((?!forced)", log()))
    for _ in range(10):
        c.request("pe_profile_start")
        c.request("pe_profile_stop")
    text = log()
    forced = len(re.findall(r"hook install failed \(forced", text))
    print("  failures: %d automatic, %d forced; the first: %s" % (first, forced, next(iter(re.findall(r"hook install failed.*", text)), "-")))
    check("B24", forced >= 9, "%d forced attempts failed, more than the budget of 8" % forced)
    ntdll.NtSuspendProcess(h)
    wr(h, pe, orig)
    ntdll.NtResumeProcess(h)
    time.sleep(5.5)                                                # the automatic path's cooldown
    r = c.request("invoke_function", class_name="KismetSystemLibrary", func_name="GetGameTimeInSeconds")
    time.sleep(2)
    got = re.findall(r"hook RECOVERED on.*|ProcessEvent hook installed.*|validation OK.*", log())
    check("B24", any("RECOVERED on attempt" in g for g in got), "an ordinary invoke installed it: %s" % got)
    print("  invoke: %s" % {k: r.get(k) for k in ("ok", "result", "error")})


def f32(c, addr, v=None, size=4):
    if v is not None:
        r = c.request("write_mem", addr=addr, bytes=struct.pack("<f" if size == 4 else "<d", v).hex())
        assert r.get("ok"), r
    return struct.unpack("<f" if size == 4 else "<d", bytes.fromhex(c.request("read_mem", addr=addr, size=size)["bytes"]))[0]


def zero_base(c):
    r = c.request("set_movement_multiplier", knob="walk_speed", multiplier=2.0)
    if "owner_addr" not in r:
        raise SystemExit(r)
    at = "0x%X" % (int(r["owner_addr"], 16) + r["field_offset"])
    base = r["base"]
    c.request("reset_movement", knob="walk_speed")
    check("B22", abs(f32(c, at) - base) < 1e-3 and base > 0, "control: %s engages on %.1f and is put back" % (r["field_name"], base))
    f32(c, at, 0.0)
    r = c.request("set_movement_multiplier", knob="walk_speed", multiplier=3.0)
    f32(c, at, base)
    time.sleep(1.2)
    check("B22", r["code"] < 0 and not r["active"] and abs(f32(c, at) - base) < 1e-3,
          "on 0: code %s, active %s; the game's own %.1f stands (%.1f)" % (r["code"], r["active"], base, f32(c, at)))
    check("B22", "not a usable base" in log(), "the log says why")
    c.request("reset_movement", knob="walk_speed")
    d = c.request("set_time_dilation", target="pawn", value=2.0)["dilation"]
    at = "0x%X" % (int(d["owner_addr"], 16) + d["field_offset"])
    c.request("reset_time_dilation", target="pawn")
    f32(c, at, 0.0)
    r = c.request("set_time_dilation", target="pawn", value=2.0)
    held = f32(c, at)
    c.request("reset_time_dilation", target="pawn")
    check("B22", held == 2.0 and f32(c, at) == 1.0, "a pawn time hold taken on 0 holds %.1f and restores %.1f" % (held, f32(c, at)))
    global SCRATCH
    SCRATCH = at


def hexes(c):
    before = c.request("read_mem", addr=SCRATCH, size=8)["bytes"]
    for bad in ("DE AD BE EF", "DEADBEE", "0xDEADBEEF", "zz"):
        r = c.request("write_mem", addr=SCRATCH, bytes=bad)
        check("B46", not r.get("ok") and "Invalid bytes" in str(r.get("error")), "%r -> %s" % (bad, r.get("error")))
    check("B46", c.request("read_mem", addr=SCRATCH, size=8)["bytes"] == before, "nothing was written")
    ok = c.request("write_mem", addr=SCRATCH, bytes=before)
    check("B46", ok.get("ok") is True, "control: a well-formed write is taken")


def rotation(c, pid):
    subprocess.run(["icacls", str(LOGS), "/deny", getpass.getuser() + ":(WD)"], capture_output=True, check=True)
    try:
        (LOGS / "zz").write_text("")
        raise SystemExit("the folder still takes new files")
    except PermissionError:
        pass
    pipe, t, big = LOGS / "pipe-0.log", time.time(), "x" * 4000
    while time.time() - t < 90 and pipe.exists():
        for _ in range(50):         # two commands in turn: the log folds a run of one into a count
            c.request("read_mem", addr=big, size=4)
            c.request("write_mem", addr=big, bytes=big)
    note = re.findall(r"category '\w+' could not be reopened.*", log("init"))
    check("B11", bool(note) and not pipe.exists(), "%s (after %.0f s)" % (note, time.time() - t))
    c.request("get_protect_state")
    r = c.request("get_object_count")
    check("B11", r.get("ok") and alive(pid), "the game lives and answers: %s" % r.get("count"))
    check("B11", "get_object_count" in log("init"), "later pipe lines are in the init log")


if __name__ == "__main__":
    sys.exit(main())
