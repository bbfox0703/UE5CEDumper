#!/usr/bin/env python3
"""Would a vendor/minhook bump build a different, or a wrong, trampoline -- and does Falsch still agree? A differential rig.

    uv run python tools/verify/minhook_bump_diff/minhook_bump_diff.py <pe file>... [--base REV] [--candidate REV]
                                                                      [--out DIR] [--no-enum]

WHY IT EXISTS
  docs/vendor-pin-reviews.md section minhook. MinHook trusts its own length decoder (hde64): when that misreads an
  instruction, MH_CreateHook returns MH_OK with a trampoline that runs different code. Reading upstream's commits only
  argues about it; this runs the REAL CreateTrampolineFunction of both revisions on real function starts.

WHAT IT DOES
  Base = the gitlink this repo pins; candidate = origin/master unless given. Both are read with `git show` (the
  submodule's checkout is not touched) and compiled with renamed symbols into one harness, beside Zydis from
  vendor/zydis and the real dll/src/Falsch.cpp linked with the candidate's hde64. Records:
    pdata / pdata_chained   every .pdata start of each PE (a chained one can be an inline jump table, so data)
    entry / section         the holder's targets: the entry point and each executable section's start
    export / grausam        user32's and win32u's code exports, and the three Grausam hooks
    enum                    generated first instructions: 12 prefix sets x 23 opcode-map heads x 256 x 7 ModRM bytes.
                            Most are no real instruction. Their point is the Falsch columns
  Each trampoline is checked against Zydis: OK, CORRUPT (a wrong length or a changed meaning), or FAIL (MinHook refused).

SECOND_IP  trampolines whose IP map also names the second instruction of a rebuilt CALL or Jcc. Only thread moves read
  that map, so a right entry is counted here and left out of the comparison; a wrong one makes the trampoline CORRUPT.

THE FALSCH COLUMNS  falsch_<Falsch's verdict>_<the candidate's result>
  safe_corrupt      Falsch lets a wrong trampoline through: must be 0 everywhere
  refuses_ok        Falsch says MinHook refuses where it does not: a needless refusal and a wrong model
  safe_fail         MinHook refuses where Falsch says safe: expected only as "function ends" (no room to patch), which
                    Falsch does not model; any other is flagged
  unsafe_ok         conservative by design (a branch into the patch, a far RIP-relative reference)

EXIT  0  no candidate CORRUPT and no OK -> FAIL on a real function start (every kind but pdata_chained and enum), nothing
         flagged in the Falsch columns, and the selftest's controls do differ between the two revisions
      1  something needs reading (details.tsv)
      2  the rig itself failed

Everything is written under --out (default out/minhook_bump_diff/, gitignored).
"""
from __future__ import annotations

import argparse
import codecs
import bisect
import collections
import itertools
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import traceback

import pefile

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MH = ROOT / "vendor" / "minhook"
ZY = ROOT / "vendor" / "zydis"
ZC = ZY / "dependencies" / "zycore"
sys.path.insert(0, str(ROOT / "tools" / "verify"))
import build_dll  # noqa: E402

FILES = ["src/trampoline.c", "src/trampoline.h", "src/buffer.c", "src/buffer.h", "src/hde/hde64.c", "src/hde/hde64.h",
         "src/hde/table64.h", "src/hde/pstdint.h", "include/MinHook.h"]
RENAMED = ["hde64_disasm", "hde64_table", "CreateTrampolineFunction", "IsExecutableAddress", "InitializeBuffer",
           "UninitializeBuffer", "AllocateBuffer", "FreeBuffer"]
ZDEFS = ["/DZYDIS_STATIC_BUILD", "/DZYCORE_STATIC_BUILD", "/DZYDIS_DISABLE_ENCODER"]
REPO_DEFS = ["/DUNICODE", "/D_UNICODE", "/DWIN32_LEAN_AND_MEAN", "/DNOMINMAX", "/D_CRT_SECURE_NO_WARNINGS"]
GRAUSAM = {"GetForegroundWindow", "ClipCursor", "SetCursorPos"}
KINDS = ["pdata", "pdata_chained", "entry", "section", "export", "grausam", "enum"]
NOT_REAL = {"pdata_chained", "enum"}
K = {n: i for i, n in enumerate(KINDS)}
SCN_EXEC = 0x20000000
REC = struct.Struct("<IIB3x16s64s")


class RigError(Exception):
    pass


def run(cmd, env, cwd):
    exe = shutil.which(cmd[0], path=env.get("PATH") or env.get("Path"))
    if not exe:
        raise RigError("%s is not on the vcvars PATH" % cmd[0])
    r = subprocess.run([exe, *map(str, cmd[1:])], env=env, cwd=cwd, capture_output=True, text=True, errors="replace")
    if r.returncode != 0:
        raise RigError("rc=%d: %s\n%s" % (r.returncode, " ".join(map(str, cmd))[:300], (r.stdout + r.stderr)[-3000:]))
    return r.stdout + r.stderr


def git_bytes(repo, *args):
    r = subprocess.run(["git", "-C", str(repo), *args], capture_output=True)
    if r.returncode != 0:
        raise RigError("git %s: %s" % (" ".join(args), r.stderr.decode(errors="replace").strip()[:300]))
    return r.stdout


def build(out, base, cand):
    env = build_dll.msvc_env()
    obj = out / "obj"
    shutil.rmtree(obj, ignore_errors=True)
    obj.mkdir(parents=True)
    objs, guarded, headers = [], {}, {}
    for tag, rev in (("old", base), ("new", cand)):
        src = out / tag
        for f in FILES:
            blob = git_bytes(MH, "show", "%s:%s" % (rev, f))
            (src / f).parent.mkdir(parents=True, exist_ok=True)
            (src / f).write_bytes(blob)
        text = (src / "src/trampoline.c").read_text(errors="replace")
        guarded[tag] = int("hs.opcode == 0x0F && (hs.opcode2 & 0xF0) == 0x80" in text)
        # A byte-order mark is not a declaration: one revision may carry it and the other not.
        headers[tag] = [(src / f).read_bytes().removeprefix(codecs.BOM_UTF8) for f in ("src/trampoline.h", "src/buffer.h")]
        for f in ("src/trampoline.c", "src/hde/hde64.c", "src/buffer.c"):
            o = obj / ("%s_%s.obj" % (pathlib.Path(f).stem, tag))
            run(["cl", "/nologo", "/c", "/O2", "/MT", "/W3", "/utf-8", *["/D%s=%s_%s" % (s, s, tag) for s in RENAMED],
                 "/I%s" % (src / "src"), "/Fo%s" % o, src / f], env, obj)
            objs.append(o)
    if headers["old"] != headers["new"]:
        raise RigError("trampoline.h / buffer.h differ between the revisions: harness.c includes one copy for both")
    zinc = ["/I%s" % p for p in (ZY / "include", ZY / "src", ZC / "include")]
    zsrc = [(p, "zydis_" + p.stem) for p in sorted((ZY / "src").glob("*.c")) if not p.name.startswith("Encoder")]
    zsrc += [(p, "zycore_" + p.stem) for p in sorted((ZC / "src").glob("*.c"))]
    zsrc += [(p, "zycoreapi_" + p.stem) for p in sorted((ZC / "src" / "API").glob("*.c"))]
    for p, name in zsrc:
        o = obj / (name + ".obj")
        run(["cl", "/nologo", "/c", "/O2", "/MT", "/W0", "/utf-8", *ZDEFS, *zinc, "/Fo%s" % o, p], env, obj)
        objs.append(o)
    newinc = "/I%s" % (out / "new" / "src")
    for cpp in (ROOT / "dll" / "src" / "Falsch.cpp", HERE / "falsch_shim.cpp"):
        o = obj / (cpp.stem + ".obj")
        run(["cl", "/nologo", "/c", "/O2", "/MT", "/std:c++latest", "/utf-8", "/W4", "/permissive-", "/EHa", "/wd4201",
             *REPO_DEFS, *ZDEFS, "/Dhde64_disasm=hde64_disasm_new", newinc, *zinc, "/I%s" % (ROOT / "dll" / "src"),
             "/Fo%s" % o, cpp], env, obj)
        objs.append(o)
    h = obj / "harness.obj"
    run(["cl", "/nologo", "/c", "/O2", "/MT", "/W3", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS", *ZDEFS, newinc, *zinc,
         "/DOLD_GUARDED=%d" % guarded["old"], "/DNEW_GUARDED=%d" % guarded["new"], "/Fo%s" % h, HERE / "harness.c"],
        env, obj)
    exe = out / "harness.exe"
    run(["link", "/nologo", "/OUT:%s" % exe, h, *objs], env, obj)
    return exe


class Image:
    """The image as the loader maps it: raw bytes where the file has them, zeros past SizeOfRawData."""

    def __init__(self, path):
        self.data = pathlib.Path(path).read_bytes()
        pe = self.pe = pefile.PE(data=self.data, fast_load=True)
        oh = pe.OPTIONAL_HEADER
        self.size_of_image, self.entry, self.hdr = oh.SizeOfImage, oh.AddressOfEntryPoint, oh.SizeOfHeaders
        sa = oh.SectionAlignment or 0x1000
        self.secs = []
        for s in pe.sections:
            vs = s.Misc_VirtualSize or s.SizeOfRawData
            raw = min(s.SizeOfRawData, vs)
            ptr = s.PointerToRawData & ~0x1FF
            self.secs.append(dict(va=s.VirtualAddress, vs=vs, mem=(vs + sa - 1) // sa * sa, ptr=ptr,
                                  raw=max(0, min(raw, len(self.data) - ptr)),
                                  exec=bool(s.Characteristics & SCN_EXEC)))
        self.secs.sort(key=lambda d: d["va"])
        self.vas = [d["va"] for d in self.secs]

    def sec_of(self, rva):
        i = bisect.bisect_right(self.vas, rva) - 1
        return self.secs[i] if i >= 0 and rva < self.secs[i]["va"] + self.secs[i]["mem"] else None

    def in_file(self, rva):
        s = self.sec_of(rva) if rva >= self.hdr else None
        return bool(s and rva - s["va"] < s["raw"])

    def read(self, rva, n):
        s = self.sec_of(rva)
        if s and rva - s["va"] + n <= s["raw"]:
            o = s["ptr"] + rva - s["va"]
            return self.data[o:o + n]
        out = bytearray(n)
        for k in range(n):
            if self.in_file(rva + k):
                sk = self.sec_of(rva + k)
                out[k] = self.data[sk["ptr"] + rva + k - sk["va"]]
        return bytes(out)

    def exec_at(self, rva):
        s = self.sec_of(rva) if rva >= self.hdr else None
        return bool(s and s["exec"])

    def record(self, n, rva, kind):
        return REC.pack(n, K[kind], int(self.exec_at(rva - 5)), self.read(rva - 16, 16), self.read(rva, 64))


def pdata_starts(img):
    d = img.pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]
    blob = img.read(d.VirtualAddress, d.Size) if d.VirtualAddress and d.Size else b""
    seen = {}
    for b, e, u in struct.iter_unpack("<III", blob[: len(blob) // 12 * 12]):
        if b:
            chained = bool(u & 1) or bool(img.read(u, 1)[0] >> 3 & 4)
            seen.setdefault(b, "pdata_chained" if chained else "pdata")
    return seen.items()


def holder_targets(img):
    if img.entry and img.entry < img.size_of_image:
        yield img.entry, "entry"
    for s in img.secs:
        if s["exec"]:
            yield s["va"], "section"


def enum_records():
    """Generated first instructions, each followed by a ModRM byte, a tail that serves as SIB / displacement /
    immediate, NOPs and a RET."""
    prefixes = [b"", b"\x66", b"\x67", b"\xf2", b"\xf3", b"\x2e", b"\xf0", b"\x48", b"\x40", b"\x66\x48", b"\xf3\x48",
                b"\x67\x48"]
    heads = [b"", b"\x0f", b"\x0f\x38", b"\x0f\x3a", b"\xc5\xf8", b"\xc5\xf9", b"\xc4\xe1\x78", b"\xc4\xe2\x78",
             b"\xc4\xe2\x79", b"\xc4\xe3\x79", b"\xc4\xe1\xfb", b"\x62\xf1\x7c\x48", b"\x62\xf2\x7d\x48",
             b"\x62\xf3\x7d\x48", b"\x62\xf5\x7c\x48", b"\x62\xf6\x7d\x48", b"\x62\xf1\xfe\x48", b"\x8f\xe8\x78",
             b"\x8f\xe9\x78", b"\x8f\xea\x78", b"\xd5\x00", b"\xd5\x80", b"\xd5\x08"]
    tail = b"\x24\x10\x00\x00\x00\x10\x00\x00\x00"
    pre = b"\xcc" * 16
    n = 0
    for p, h, op, m in itertools.product(prefixes, heads, range(256), (0x00, 0x05, 0x44, 0x84, 0xC1, 0xC8, 0xF8)):
        code = p + h + bytes((op, m)) + tail
        yield REC.pack(n, K["enum"], 1, pre, (code + b"\x90" * 63)[:63] + b"\xc3")
        n += 1


def run_records(exe, out, label, records, agg, rows):
    binp, detp, sump = out / (label + ".bin"), out / (label + ".tsv"), out / (label + ".sum")
    with binp.open("wb") as f:
        f.writelines(records)
    r = subprocess.run([str(exe), "run", str(binp), str(detp), str(sump)], capture_output=True, text=True)
    if r.returncode != 0:
        raise RigError("harness run %s rc=%#x %s" % (label, r.returncode & 0xFFFFFFFF, r.stderr[-300:]))
    binp.unlink()
    for line in sump.read_text().splitlines():
        kv = dict(x.split("=") for x in line.split())
        kind = KINDS[int(kv.pop("kind"))]
        for k, v in kv.items():
            agg[kind][k] += int(v)
    for line in detp.read_text(errors="replace").splitlines():
        if line.startswith("FALSCH\t"):
            rows.append("%s\t%s" % (label, line))
        else:
            c = line.split("\t")
            if len(c) > 5 and c[0].isdigit() and KINDS[int(c[1])] not in NOT_REAL and \
                    (c[5].startswith("CORRUPT") or c[2] == "old_ok_new_fail"):
                rows.append("%s\t%s" % (label, line))
    detp.unlink()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("pe", nargs="*", help="x64 PE files (a game's Shipping exe, a DumperTest fixture)")
    ap.add_argument("--base", help="base revision (default: the gitlink this repo pins)")
    ap.add_argument("--candidate", default="origin/master")
    ap.add_argument("--out", default=str(ROOT / "out" / "minhook_bump_diff"))
    ap.add_argument("--no-enum", action="store_true", help="skip the generated instructions")
    a = ap.parse_args()
    out = pathlib.Path(a.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    base = a.base or git_bytes(ROOT, "ls-tree", "HEAD", "vendor/minhook").split()[2].decode()
    base, cand = (git_bytes(MH, "rev-parse", r).strip().decode() for r in (base, a.candidate))
    print("base      %s\ncandidate %s" % (base, cand))
    if base == cand:
        raise RigError("base and candidate are the same revision")
    exe = build(out, base, cand)
    st = subprocess.run([str(exe), "selftest"], capture_output=True, text=True)
    (out / "selftest.txt").write_text(st.stdout)
    print(st.stdout.strip().splitlines()[-1])

    agg, rows = collections.defaultdict(collections.Counter), []
    for p in a.pe:
        img = Image(p)
        items = [(r, k) for r, k in pdata_starts(img) if img.in_file(r)]
        items += [(r, k) for r, k in holder_targets(img) if img.in_file(r)]
        run_records(exe, out, pathlib.Path(p).stem, (img.record(i, r, k) for i, (r, k) in enumerate(items)), agg, rows)
        print("  %-44s %9d starts" % (pathlib.Path(p).name, len(items)), flush=True)
    for dll in ("user32.dll", "win32u.dll"):
        img = Image(pathlib.Path(os.environ["SystemRoot"]) / "System32" / dll)
        img.pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
        items = [(e.address, "grausam" if dll == "user32.dll" and e.name and e.name.decode() in GRAUSAM else "export")
                 for e in img.pe.DIRECTORY_ENTRY_EXPORT.symbols if not e.forwarder and img.exec_at(e.address)
                 and img.in_file(e.address)]
        run_records(exe, out, dll.split(".")[0], (img.record(i, r, k) for i, (r, k) in enumerate(items)), agg, rows)
    if not a.no_enum:
        run_records(exe, out, "enum", enum_records(), agg, rows)

    cols = ["total", "both_ok_identical", "both_ok_different", "old_fail_new_ok", "old_ok_new_fail", "both_fail"]
    print("\n%-14s" % "kind" + "".join("%19s" % c for c in cols))
    for kind in KINDS:
        if agg[kind]["total"]:
            print("%-14s" % kind + "".join("%19d" % agg[kind][c] for c in cols))
    print("\n%-14s%12s%12s" % ("kind", "old CORRUPT", "new CORRUPT") + "   falsch: " +
          " ".join(("old/new_second_ip", "safe_ok", "safe_corrupt", "safe_fail", "refuses_ok", "refuses_fail", "unsafe_ok", "unsafe_corrupt",
                    "unsafe_fail", "flagged")))
    bad = 0
    for kind in KINDS:
        c = agg[kind]
        if not c["total"]:
            continue
        oldc, newc = (c[v + "_CORRUPT_LEN"] + c[v + "_CORRUPT_SEM"] for v in ("old", "new"))
        print("%-14s%12d%12d   %d/%d " % (kind, oldc, newc, c["old_second_ip"], c["new_second_ip"]) + " ".join(str(c["falsch_" + x]) for x in (
            "safe_ok", "safe_corrupt", "safe_fail", "refuses_ok", "refuses_fail", "unsafe_ok", "unsafe_corrupt",
            "unsafe_fail", "flagged")))
        bad += c["falsch_flagged"] + c["falsch_safe_corrupt"]
        if kind not in NOT_REAL:
            bad += newc + c["old_ok_new_fail"]
    (out / "details.tsv").write_text("\n".join(rows), encoding="utf-8")
    print("\n%d row(s) in %s" % (len(rows), out / "details.tsv"))
    if st.returncode != 0:
        print("the selftest's controls do not tell the revisions apart")
        bad += 1
    print("RESULT: %s" % ("CLEAN" if not bad else "READ details.tsv"))
    return 1 if bad else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except RigError as e:
        print("RIG FAILED: %s" % e)
        sys.exit(2)
    except Exception:
        traceback.print_exc()
        sys.exit(2)
