"""Call a UE5Dumper.dll C-ABI export inside the injected game, from Python.

    uv run python tools/verify/call_export.py UE5_Shutdown --process DumperTest

WHY THIS EXISTS. `UE5_Shutdown` has no pipe command and no mailbox op - it is reached only
from CE (the plugin's Disable, or a CE-Lua `callFunction`). Two register rows need it and
neither is runnable without it:

  * L10's teardown half - `UE5_Shutdown` must call `Grausam::SetForegroundLock(false)`
  * M5 - worker-join ordering inside `UE5_Shutdown`

⚠ AND CLOSING THE GAME DOES NOT CALL IT (the register, B8's block), so a window close
exercises neither row. The path itself is real and reachable - corpus logs contain
`UE5_Shutdown: Cleaning up...` - just not from a window close.

HOW. The RVA is resolved by loading our own DLL into THIS process with
`DONT_RESOLVE_DLL_REFERENCES` (so no DllMain, no side effects) and subtracting the local
base from `GetProcAddress`. The same RVA is then added to the module base found in the
TARGET process, and `CreateRemoteThread` is pointed at it - the same mechanism the injector
(UE5DumpUI.exe --inject-elevated, which inject.py starts) uses for `LoadLibraryW`, which is why
an export taking no arguments is safe here. Unlike inject.py, this rig starts the thread from
python.exe itself, which the AV can flag (working-lessons.md 3.8, item 6).

The elapsed time is reported because M5's acceptance is a DEADLINE ("no hang"), and a hang
is not a test result: the wait is bounded and a timeout is reported as such rather than
blocking forever.
"""
from __future__ import annotations

import argparse
import csv
import ctypes
import ctypes.wintypes as wt
import subprocess
import sys
import time

k32 = ctypes.WinDLL("kernel32", use_last_error=True) if sys.platform == "win32" else None

TH32CS_SNAPMODULE = 0x08
TH32CS_SNAPMODULE32 = 0x10
PROCESS_ALL = 0x1F0FFF
DONT_RESOLVE_DLL_REFERENCES = 0x0001


class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("th32ModuleID", wt.DWORD), ("th32ProcessID", wt.DWORD),
                ("GlblcntUsage", wt.DWORD), ("ProccntUsage", wt.DWORD),
                ("modBaseAddr", ctypes.POINTER(ctypes.c_byte)), ("modBaseSize", wt.DWORD),
                ("hModule", wt.HMODULE), ("szModule", wt.WCHAR * 256), ("szExePath", wt.WCHAR * 260)]


def pick_pid(listing: str, name: str) -> int | None:
    """The process `name` stands for in a `tasklist /FO CSV /NH` listing, or None.

    The exact image name wins. Failing that, `name` is the start of a packaged build's name (DumperTest for
    DumperTest-Win64-Shipping.exe), ended by a dash so DumperTest never takes DumperTest58's. Two of those is a
    question for the caller, not a pick: the thread would start in whichever came first.
    """
    want = name.lower().removesuffix(".exe")
    exact, packaged = [], []
    for row in csv.reader(listing.splitlines()):
        if len(row) < 2 or not row[1].isdigit():
            continue
        stem = row[0].lower().removesuffix(".exe")
        if stem == want:
            exact.append((row[0], int(row[1])))
        elif stem.startswith(want + "-"):
            packaged.append((row[0], int(row[1])))
    found = exact or packaged
    if len(found) > 1:
        raise SystemExit("call_export: %s is more than one process: %s. Name one exactly, or close the others."
                         % (name, ", ".join("%s (pid %d)" % f for f in found)))
    return found[0][1] if found else None


def pid_of(name: str) -> int:
    # tasklist writes in the console's code page, which is not Python's: another program's name in the list must not
    # stop the search for this one.
    out = subprocess.run(["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace").stdout
    pid = pick_pid(out or "", name)
    if pid is None:
        raise SystemExit("call_export: no process named %s" % name)
    return pid


def selftest() -> int:
    def row(exe, pid):
        return '"%s","%d","Console","1","1,234,567 K"' % (exe, pid)
    listing = "\n".join([row("System", 4), row("DumperTest58-Win64-Shipping.exe", 58),
                         row("DumperTest-Win64-Shipping.exe", 7), row("\ufffd\ufffd.exe", 9), "INFO: a line, not a row"])

    def asks_which(text, name):
        try:
            pick_pid(text, name)
        except SystemExit as e:
            return "more than one" in str(e)
        return False
    checks = [
        ("a short name finds the packaged build", pick_pid(listing, "DumperTest") == 7),
        ("...whatever its case", pick_pid(listing, "dumpertest") == 7),
        ("the full name, with or without .exe", pick_pid(listing, "DumperTest-Win64-Shipping") == 7
         and pick_pid(listing, "DumperTest-Win64-Shipping.exe") == 7),
        ("the exact name wins over a longer one", pick_pid(listing + "\n" + row("DumperTest.exe", 5), "DumperTest") == 5),
        ("a name nothing has finds nothing", pick_pid(listing, "Dumper") is None and pick_pid("", "DumperTest") is None),
        ("two that fit are asked about, not picked from",
         asks_which(listing + "\n" + row("DumperTest-Win64-Test.exe", 8), "DumperTest")
         and asks_which(listing + "\n" + row("DumperTest-Win64-Shipping.exe", 8), "DumperTest-Win64-Shipping")),
    ]
    for what, ok in checks:
        print("%s %s" % ("PASS" if ok else "FAIL", what))
    bad = sum(not ok for _, ok in checks)
    print("call_export selftest: %d checks, %d failed" % (len(checks), bad))
    return 1 if bad else 0


def module_base(pid: int, modname: str) -> int:
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snap == -1:
        raise SystemExit("call_export: CreateToolhelp32Snapshot failed")
    me = MODULEENTRY32W(); me.dwSize = ctypes.sizeof(MODULEENTRY32W)
    ok = k32.Module32FirstW(snap, ctypes.byref(me))
    try:
        while ok:
            if me.szModule.lower() == modname.lower():
                return ctypes.cast(me.modBaseAddr, ctypes.c_void_p).value
            ok = k32.Module32NextW(snap, ctypes.byref(me))
    finally:
        k32.CloseHandle(snap)
    raise SystemExit("call_export: %s is not loaded in pid %d -- inject first" % (modname, pid))


def export_rva(dll_path: str, export: str) -> int:
    """RVA via a side-effect-free local load. DONT_RESOLVE_DLL_REFERENCES skips DllMain."""
    k32.LoadLibraryExW.restype = wt.HMODULE
    h = k32.LoadLibraryExW(dll_path, None, DONT_RESOLVE_DLL_REFERENCES)
    if not h:
        raise SystemExit("call_export: local LoadLibraryEx failed (%d)" % ctypes.get_last_error())
    k32.GetProcAddress.restype = ctypes.c_void_p
    k32.GetProcAddress.argtypes = [wt.HMODULE, ctypes.c_char_p]
    addr = k32.GetProcAddress(h, export.encode())
    if not addr:
        raise SystemExit("call_export: %s is not an export of %s" % (export, dll_path))
    return addr - h


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("export", nargs="?")
    ap.add_argument("--selftest", action="store_true", help="check how a process is picked by name; touches no process")
    ap.add_argument("--process", default="DumperTest")
    ap.add_argument("--dll", default="dist/UE5Dumper.dll")
    ap.add_argument("--module", default="UE5Dumper.dll")
    ap.add_argument("--timeout", type=float, default=20.0)
    # One integer for an export that takes one (UE5_SetFly(1), as a CE record calls it): the remote thread's
    # parameter lands in RCX, the first argument under the x64 convention. Without it the parameter is NULL (0).
    ap.add_argument("--arg", type=lambda s: int(s, 0), default=None)
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.export:
        ap.error("name an export, or use --selftest")

    pid = pid_of(a.process)
    base = module_base(pid, a.module)
    rva = export_rva(str(__import__("pathlib").Path(a.dll).resolve()), a.export)
    target = base + rva
    print("pid=%d  %s base=0x%X  %s rva=0x%X  -> 0x%X"
          % (pid, a.module, base, a.export, rva, target))

    h = k32.OpenProcess(PROCESS_ALL, False, pid)
    if not h:
        raise SystemExit("call_export: OpenProcess failed (%d)" % ctypes.get_last_error())
    k32.CreateRemoteThread.restype = wt.HANDLE
    k32.CreateRemoteThread.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_size_t,
                                       ctypes.c_void_p, ctypes.c_void_p, wt.DWORD,
                                       ctypes.POINTER(wt.DWORD)]
    t0 = time.time()
    param = None if a.arg is None else ctypes.c_void_p(a.arg)
    th = k32.CreateRemoteThread(h, None, 0, ctypes.c_void_p(target), param, 0, None)
    if not th:
        raise SystemExit("call_export: CreateRemoteThread failed (%d)" % ctypes.get_last_error())
    rc = k32.WaitForSingleObject(th, int(a.timeout * 1000))
    dt = time.time() - t0
    code = wt.DWORD(0)
    k32.GetExitCodeThread(th, ctypes.byref(code))
    k32.CloseHandle(th); k32.CloseHandle(h)

    if rc == 0x102:
        print("TIMEOUT after %.3fs -- the export did not return (this IS the hang)" % dt)
        return 2
    print("returned in %.3fs (thread exit code %d)" % (dt, code.value))
    return 0


if __name__ == "__main__":
    sys.exit(main())
