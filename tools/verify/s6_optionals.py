#!/usr/bin/env python3
r"""The DumperTest58 (UE 5.8) TOptional rows, pipe only: three of the FIX PASS LOW live plan, and an optional in an optional.

    uv run python tools/verify/s6_optionals.py l82            [A2-TOPTIONAL-VALUESCAN]       value scan vs an intrusive UNSET FString
    uv run python tools/verify/s6_optionals.py l84            [A2-TOPTIONAL-STRUCT-DESCENT]  Find Refs / Address Finder vs a RESET struct
    uv run python tools/verify/s6_optionals.py l86 [--spawn N --edges K]   [A2-SENTINEL-OVERREAD]  FName scan vs page-edge optionals

    uv run python tools/verify/s6_optionals.py two            [REFS-OPTIONAL-IN-OPTIONAL-2026-12-23]  every search vs an optional in an optional

UI CLOSED when the DLL predates [PIPE-PER-PROCESS-2026-11-06] Stage B (the UI holds two of its three pipe slots; 6 since). Run the SAME phase on the red (staged) DLL and on HEAD's DLL;
the phase (`two` apart, which checks its own answers and exits 1 on a wrong one)
prints what it measured and a one-word reading, and exits 0 either way unless the FIXTURE is wrong
(a missing actor, an optional that is not the shape the row needs) -- the red/green verdict is the caller's,
from the two outputs side by side.

l82: the live DumperTest58Actor's Opt_Str_Unset is an INTRUSIVE TOptional<FString> (size 16, ArrayMax sentinel
0xFFFFFFFF at +12) that was never assigned, and so is the CDO's Opt_Str_Set. An FString Exact "" scan over all
objects (game_only=false) must then match OTHER empty strings (so an absence is not vacuous) but neither of those
two. The SET control scans "Opt58StringPresent" and must hit the live actor's Opt_Str_Set only.

l84: Opt_Struct_Set is a TRAILING-FLAG TOptional<FDumperTest58OptInner> {Obj, Objs, Tag} seeded with Obj = Objs[0] =
the actor itself; its bIsSet byte sits after the 32-byte inner. The phase records Find Refs to the actor and
find_by_address on Objs' data buffer, then RESETS the optional by writing its flag byte 01 -> 00 (mutate_guard:
captured, witnessed, restored in `finally`, re-read), repeats both lookups, and restores. A reset optional must
lose both Opt_Struct_Set hits while every other hit stays. No destructor runs on a flag-only write, so writing 01
back returns the exact original state. ⚠ Find Refs SUPPRESSES owner == target, and the seeded Obj / Objs[0] are the
actor itself, so Find Refs to the actor lists neither in any build; only the Address Finder half discriminates as
seeded. `--retarget` points Obj at the live DumperTest58Anchor (a valid object; restored) and repeats set / reset /
restore with Find Refs asked about the Anchor.

l86: UDumperTest58OptTail is a 64-byte UObject whose LAST 8 bytes are an intrusive TOptional<FName> set to
"Opt58TailName". `--spawn` calls ADumperTest58Actor::OptTail_Spawn(N, K), which keeps creating them until K end at
an unreadable page (measured in-game with VirtualQuery). The phase then RE-MEASURES every instance out of process
(the page after one can be committed later), scans FName Exact "Opt58TailName" over the class, and reports the
hits among the edge instances and among the rest. A gate without [A2-SENTINEL-OVERREAD] reads a flat 16 bytes, so an
edge instance's read faults and its SET optional is dropped; the gate with it reads 4.

two: Opt_Two_Both, Opt_Two_InnerReset and Opt_Two_OuterReset were filled alike and the last two let go at one level, so
their old bytes still say Anchor and 580xx: the phase first proves that, since an absence is evidence only then. Find Refs
to the Anchor, the Address Finder, a value search and a group search must name what Both holds and none of the rest. Each
flag of Both and of Opt_Places[1] is then written 01 -> 00 (mutate_guard: witnessed, restored, re-read): what it guards
must leave the refs, a Next Scan and a new search, and come back. Last, Opt_MovePlaces moves the array's buffer: a Next
Scan must keep the values, and drop one whose flag is cleared at the NEW place.
"""
import argparse
import ctypes
import os
import sys
import time
from ctypes import wintypes

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

# The fixture's classes carry its project name (DumperTest58Actor, DumperTest59Anchor, ...); main() sets it from
# --project, or from --process's name before "-Win64".
PROJECT = "DumperTest58"
ACTOR = PROJECT + "Actor"


def project_of(process):
    """`DumperTest59-Win64-Shipping` -> `DumperTest59`; a Development process name is the project itself."""
    return process.split("-", 1)[0]


def say(s=""):
    print(s, flush=True)


def actor_and_cdo(c):
    r = c.request("find_instances", class_name=ACTOR, exact_match=True, limit=100)
    c.check_complete(r)
    ins = r.get("instances") or []
    live = [i for i in ins if not i["name"].startswith("Default__")]
    cdo = [i for i in ins if i["name"].startswith("Default__")]
    if not live or not cdo:
        raise SystemExit("FIXTURE: want one live %s and its CDO, got %s" % (ACTOR, [i["name"] for i in ins]))
    return live[0], cdo[0]


def field(walk, name):
    return next((f for f in (walk.get("fields") or []) if f.get("name") == name), None)


def scan_all(c, data_type, value, game_only, want=None):
    """begin_value_scan + every candidate row (paged). Returns (begin reply, rows)."""
    r = c.request("begin_value_scan", data_type=data_type, scan_type="Exact", value=value,
                  game_only=game_only, max_results=1000000, deep=False)
    d = r.get("data", r)
    sid = d.get("session_id")
    rows, off = [], 0
    while sid:
        q = c.request("query_candidates", session_id=sid, offset=off, limit=5000,
                      **({"filter": want} if want else {}))
        qd = q.get("data", q)
        page = qd.get("candidates") or qd.get("results") or []
        rows += page
        off += len(page)
        if len(page) < 5000:
            break
    if sid:
        c.request("end_value_scan", session_id=sid)
    return d, rows


def l82(a):
    from pipe_client import PipeClient
    with PipeClient() as c:
        say("build %s" % c.assert_build())
        c.ensure_scanned()
        say("objects %s" % c.request("get_object_count").get("count"))
        live, cdo = actor_and_cdo(c)
        say("live %s @ %s   CDO @ %s" % (live["name"], live["addr"], cdo["addr"]))
        for who, addr in (("live", live["addr"]), ("CDO", cdo["addr"])):
            w = c.request("walk_instance", addr=addr, array_limit=0)
            for n in ("Opt_Str_Set", "Opt_Str_Unset"):
                f = field(w, n) or {}
                say("   %-4s %-14s type=%s size=%s value=%r hex=%s" % (who, n, f.get("type"), f.get("size"),
                                                                    f.get("value"), f.get("hex")))
        d, rows = scan_all(c, "FString", "", False)
        say("FString Exact \"\" (game_only=false): total=%s deadline_hit=%s complete=%s rows=%d"
            % (d.get("total") or d.get("count"), d.get("deadline_hit"), d.get("complete"), len(rows)))
        opt = [x for x in rows if "Opt_Str" in (x.get("field_name") or "")]
        for x in opt:
            say("   HIT %-18s on %s (%s) @ %s" % (x.get("field_name"), x.get("instance_name") or x.get("name"),
                                                 x.get("class_name"), x.get("instance_addr") or x.get("addr")))
        bad = [x for x in opt if (x.get("instance_addr") or "").lower() == live["addr"].lower()
               and x.get("field_name") == "Opt_Str_Unset"] + \
              [x for x in opt if (x.get("instance_addr") or "").lower() == cdo["addr"].lower()
               and x.get("field_name") == "Opt_Str_Set"]
        say("empty-string rows that are NOT Opt_Str_*: %d (the absence below is non-vacuous only if > 0)"
            % (len(rows) - len(opt)))
        say("READING l82 discriminator: %s" % ("UNSET OPTIONALS MATCHED \"\" (%d)" % len(bad) if bad
                                                 else "no unset optional matched \"\""))
        # The "" scan above is refused by design (an empty needle returns before scanning, and the UI refuses it at
        # First Scan), so the FString half cannot be driven. The FName half can: an UNSET intrusive TOptional<FName>
        # holds ComparisonIndex ~0u, which an UNGATED read resolves to "None" -- an ordinary, non-empty needle.
        d3, rows3 = scan_all(c, "FName", "None", False)
        opt3 = [x for x in rows3 if (x.get("field_name") or "").startswith("Opt_")]
        say("FName Exact \"None\" (game_only=false): %d row(s), %d on an Opt_* optional" % (len(rows3), len(opt3)))
        for x in opt3:
            say("   HIT %-16s on %s @ %s" % (x.get("field_name"), x.get("class_name"),
                                          x.get("instance_addr") or x.get("addr")))
        say("READING l82 FName discriminator: %s" % ("UNSET OPTIONALS MATCHED \"None\" (%d)" % len(opt3) if opt3
                                                     else "no unset optional matched \"None\""))
        d2, rows2 = scan_all(c, "FString", "Opt58StringPresent", True)
        say("SET control FString Exact \"Opt58StringPresent\" (game_only=true): %d row(s)" % len(rows2))
        for x in rows2:
            say("   %s.%s  type=%s  @ %s" % (x.get("class_name"), x.get("field_name"), x.get("field_type"),
                                           x.get("instance_addr") or x.get("addr")))
    return 0


def refs_and_container(c, target, data_addr):
    r = c.request("find_refs_to_uobject", addr=target, max_results=64)
    refs = r.get("references") or []
    scan = r.get("scan") or {}
    fb = c.request("find_by_address", addr=data_addr, scan_containers=True, container_depth=5,
                   container_elem_cap=256)
    cm = fb.get("container_matches") or fb.get("containers") or []
    return refs, scan, cm, fb.get("container_scan") or {}


def show_refs(tag, refs, scan, cm, cs):
    say("   [%s] Find Refs: %d hit(s), scanned %s/%s deadline_hit=%s" % (tag, len(refs), scan.get("objects_scanned"),
                                                                    scan.get("objects_total"), scan.get("deadline_hit")))
    for x in refs:
        say("      %-26s owner=%s (%s) elem=%s" % (x.get("field_name"), x.get("owner_name"), x.get("owner_addr"),
                                                  x.get("element_index")))
    say("   [%s] Address Finder containers: %d match(es), deep_scan=%s deadline_hit=%s" %
        (tag, len(cm), cs.get("deep_scan"), cs.get("deadline_hit")))
    for x in cm:
        say("      %-26s owner=%s (%s) elem=%s" % (x.get("field_name"), x.get("owner_name"), x.get("owner_addr"),
                                                  x.get("element_index")))


def l84_cold(a):
    """--cold: every lookup BEFORE any walk_instance. A walk calibrates DynOff::FARRAYPROP_INNER (0x70 -> 0x78 on 5.3+,
    `Correcting FARRAYPROP_INNER` in walk-0.log), and collectors without [A2-TOPTIONAL-STRUCT-DESCENT] read an
    optional's value property at that global and cache the class for the process. Cold, that read sits at 0x70, where
    FOptionalProperty keeps its ValueProperty, so such a build DESCENDS -- ungated -- and a reset optional is still
    reported: the row's own face. Offsets are the cooked constants measured by the warm run (Opt_Struct_Set at +0x300, flag at +0x320)."""
    import mutate_guard as MG
    from pipe_client import PipeClient
    walk_log = os.path.join(os.environ["LOCALAPPDATA"], "UE5CEDumper", "Logs", a.process, "walk-0.log")
    with PipeClient() as c:
        say("build %s" % c.assert_build())
        c.ensure_scanned()
        live, _ = actor_and_cdo(c)
        A, O = int(live["addr"], 16), a.offset
        obj0 = int.from_bytes(MG.read_bytes(c, A + O, 8), "little")
        hdr = MG.read_bytes(c, A + O + 8, 16)
        D, num = int.from_bytes(hdr[0:8], "little"), int.from_bytes(hdr[8:12], "little")
        flag = A + O + 32
        say("COLD live %s @ 0x%X: Obj=0x%X Objs data=0x%X num=%d flag=%s" % (live["name"], A, obj0, D, num,
                                                                        MG.read_bytes(c, flag, 1).hex()))
        if obj0 != A or num != 1 or MG.read_bytes(c, flag, 1) != b"\x01":
            raise SystemExit("FIXTURE: +0x%X is not the seeded Opt_Struct_Set" % O)
        r = c.request("find_instances", class_name=PROJECT + "Anchor", exact_match=True, limit=10)
        anc = next((i for i in (r.get("instances") or []) if not i["name"].startswith("Default__")), None)
        X = int(anc["addr"], 16)
        with MG.Mutation(c, "L84 Opt_Struct_Set.Obj", A + O, 8) as mo:
            if not mo.apply(X.to_bytes(8, "little")):
                raise SystemExit("FAIL: the Obj write was not witnessed")
            show_refs("COLD SET", *refs_and_container(c, anc["addr"], "0x%X" % D))
            with MG.Mutation(c, "L84 Opt_Struct_Set bIsSet", flag, 1) as m:
                if not m.apply(b"\x00"):
                    raise SystemExit("FAIL: the flag write was not witnessed")
                show_refs("COLD RESET", *refs_and_container(c, anc["addr"], "0x%X" % D))
            show_refs("COLD RESTORED", *refs_and_container(c, anc["addr"], "0x%X" % D))
    def stamped(path, needle):
        try:
            return [l[1:24] for l in open(path, encoding="utf-8", errors="replace") if needle in l]
        except OSError:
            return []
    corr = stamped(walk_log, "Correcting FARRAYPROP_INNER")
    scan = stamped(walk_log.replace("walk-0.log", "offsets-0.log"), "FindReferencesToUObject: scanning")
    say("walk-0.log 'Correcting FARRAYPROP_INNER': %s; offsets-0.log first 'FindReferencesToUObject: scanning': %s"
        % (corr[:3] or "none", scan[:1] or "none"))
    say("COLD ORDER %s" % ("OK: no calibration before the first Find Refs" if not corr or (scan and corr[0] > scan[0])
                           else "BROKEN: FARRAYPROP_INNER was calibrated first"))
    return 0


def l84(a):
    import mutate_guard as MG
    from pipe_client import PipeClient
    if a.cold:
        return l84_cold(a)
    with PipeClient() as c:
        say("build %s" % c.assert_build())
        c.ensure_scanned()
        live, _ = actor_and_cdo(c)
        A = int(live["addr"], 16)
        w = c.request("walk_instance", addr=live["addr"], array_limit=4)
        fs, fu = field(w, "Opt_Struct_Set"), field(w, "Opt_Struct_Unset")
        if not fs or not fu:
            raise SystemExit("FIXTURE: Opt_Struct_Set / Opt_Struct_Unset not walked")
        off = lambda f: int(f["offset"], 16) if isinstance(f["offset"], str) else int(f["offset"])
        O, S, OU = off(fs), int(fs.get("size") or 0), off(fu)
        say("live %s @ 0x%X: Opt_Struct_Set +0x%X size %d, Opt_Struct_Unset +0x%X" % (live["name"], A, O, S, OU))
        if S != 40:
            raise SystemExit("FIXTURE: Opt_Struct_Set size %d, want 40 (32-byte inner + flag, aligned 8)" % S)
        flag, flag_u = A + O + 32, A + OU + 32
        fb0, fu0 = MG.read_bytes(c, flag, 1), MG.read_bytes(c, flag_u, 1)
        hdr = MG.read_bytes(c, A + O + 8, 16)
        D = int.from_bytes(hdr[0:8], "little")
        num = int.from_bytes(hdr[8:12], "little")
        d0 = int.from_bytes(MG.read_bytes(c, D, 8), "little") if D else 0
        say("flag bytes: Set=%s Unset=%s   Objs data=0x%X num=%d, Objs[0]=0x%X (== actor: %s)"
            % (fb0.hex(), fu0.hex(), D, num, d0, d0 == A))
        if fb0 != b"\x01" or fu0 != b"\x00" or num != 1 or d0 != A:
            raise SystemExit("FIXTURE: not the seeded shape the row needs")
        base_val = MG.read_bytes(c, A + O, 32)
        show_refs("SET", *refs_and_container(c, live["addr"], "0x%X" % D))
        with MG.Mutation(c, "L84 Opt_Struct_Set bIsSet", flag, 1,
                         expect_unchanged={"inner 32 bytes": (A + O, 32)}) as m:
            if not m.apply(b"\x00"):
                raise SystemExit("FAIL: the flag write was not witnessed -- nothing below would mean anything")
            m.assert_others_unchanged()
            say("RESET: flag -> %s; inner bytes identical: %s" % (MG.read_bytes(c, flag, 1).hex(),
                                                                MG.read_bytes(c, A + O, 32) == base_val))
            show_refs("RESET", *refs_and_container(c, live["addr"], "0x%X" % D))
        say("RESTORE: flag -> %s" % MG.read_bytes(c, flag, 1).hex())
        show_refs("RESTORED", *refs_and_container(c, live["addr"], "0x%X" % D))
        if a.retarget:
            # Find Refs suppresses owner == target, and the seeded Obj / Objs[0] ARE the actor, so Find Refs to the
            # actor can never list them in either build. Point Obj at another LIVE object -- the level's
            # DumperTest58Anchor, a valid UObject, so a GC pass in between only marks it referenced -- and ask Find
            # Refs about THAT object across set / reset / restore. Obj is restored in `finally`.
            r = c.request("find_instances", class_name=PROJECT + "Anchor", exact_match=True, limit=10)
            anc = next((i for i in (r.get("instances") or []) if not i["name"].startswith("Default__")), None)
            if not anc:
                raise SystemExit("FIXTURE: no live %sAnchor to retarget Obj at" % PROJECT)
            X = int(anc["addr"], 16)
            say("RETARGET: Opt_Struct_Set.Obj (A+0x%X) -> %s @ 0x%X" % (O, anc["name"], X))
            with MG.Mutation(c, "L84 Opt_Struct_Set.Obj", A + O, 8,
                             expect_unchanged={"Objs header + Tag": (A + O + 8, 24)}) as mo:
                if not mo.apply(X.to_bytes(8, "little")):
                    raise SystemExit("FAIL: the Obj write was not witnessed")
                mo.assert_others_unchanged()
                show_refs("RETARGET SET", *refs_and_container(c, anc["addr"], "0x%X" % D))
                with MG.Mutation(c, "L84 Opt_Struct_Set bIsSet", flag, 1) as m:
                    if not m.apply(b"\x00"):
                        raise SystemExit("FAIL: the flag write was not witnessed")
                    show_refs("RETARGET RESET", *refs_and_container(c, anc["addr"], "0x%X" % D))
                show_refs("RETARGET RESTORED", *refs_and_container(c, anc["addr"], "0x%X" % D))
            say("Obj restored -> 0x%X" % int.from_bytes(MG.read_bytes(c, A + O, 8), "little"))
    return 0


PAGE = 0x1000
MEM_COMMIT, PAGE_NOACCESS, PAGE_GUARD = 0x1000, 0x01, 0x100


class MBI(ctypes.Structure):
    _fields_ = [("BaseAddress", ctypes.c_void_p), ("AllocationBase", ctypes.c_void_p),
                ("AllocationProtect", wintypes.DWORD), ("PartitionId", wintypes.WORD),
                ("RegionSize", ctypes.c_size_t), ("State", wintypes.DWORD), ("Protect", wintypes.DWORD),
                ("Type", wintypes.DWORD)]


def edge_of(h, k, field_addr):
    """True when a 16-byte read from field_addr would cross into a page that is not readable."""
    nxt = (field_addr // PAGE + 1) * PAGE
    if field_addr + 16 <= nxt:
        return False
    m = MBI()
    if not k.VirtualQueryEx(h, ctypes.c_void_p(nxt), ctypes.byref(m), ctypes.sizeof(m)):
        return True
    return m.State != MEM_COMMIT or bool(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) or m.Protect == 0


def l86(a):
    import mailbox_poke as MP
    from pipe_client import PipeClient
    from ad4_contested import invoke
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenProcess.restype = wintypes.HANDLE
    k.VirtualQueryEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.POINTER(MBI), ctypes.c_size_t]
    k.VirtualQueryEx.restype = ctypes.c_size_t
    pid = MP.pid_of(a.process)
    with PipeClient() as c:
        say("build %s" % c.assert_build())
        c.ensure_scanned()
        live, _ = actor_and_cdo(c)
        if a.spawn:
            fns = {f["name"]: f for f in c.request("walk_functions", addr=live["class_addr"])["functions"]}
            ps = fns["OptTail_Spawn"]["parms_size"]
            hexs = a.spawn.to_bytes(4, "little").hex() + a.edges.to_bytes(4, "little").hex() + "00" * (ps - 8)
            t = time.time()
            invoke(c, live["addr"], "OptTail_Spawn", parms_size=ps, params_hex=hexs)
            say("OptTail_Spawn(%d, %d) in %.1fs" % (a.spawn, a.edges, time.time() - t))
            c.request("trigger_scan")
            time.sleep(3)
            c.ensure_scanned()
        w = c.request("walk_instance", addr=live["addr"], array_limit=0)
        for n in ("OptTail_Total", "OptTail_Edges", "OptTail_ObjectSize", "OptTail_FieldOffset"):
            say("   %s = %s" % (n, (field(w, n) or {}).get("value")))
        size = int((field(w, "OptTail_ObjectSize") or {}).get("value") or 0)
        foff = int((field(w, "OptTail_FieldOffset") or {}).get("value") or 0)
        if not size or foff + 8 != size:
            raise SystemExit("FIXTURE: OptTail layout size %d offset %d -- the optional is not the last 8 bytes"
                             % (size, foff))
        r = c.request("find_instances", class_name=PROJECT + "OptTail", exact_match=True, limit=500000)
        ins = [i for i in (r.get("instances") or []) if not i["name"].startswith("Default__")]
        say("live U%sOptTail instances: %d" % (PROJECT, len(ins)))
        h = k.OpenProcess(0x0400, False, pid)
        try:
            edge = {i["addr"].lower() for i in ins if edge_of(h, k, int(i["addr"], 16) + foff)}
        finally:
            k.CloseHandle(h)
        say("re-measured now: %d instance(s) whose Opt_Tail +16 crosses into an unreadable page" % len(edge))
        d, rows = scan_all(c, "FName", "Opt58TailName", False)
        hits = {(x.get("instance_addr") or x.get("addr") or "").lower() for x in rows
                if x.get("field_name") == "Opt_Tail"}
        others = {i["addr"].lower() for i in ins} - edge
        say("FName Exact \"Opt58TailName\": %d row(s), complete=%s deadline_hit=%s" %
            (len(rows), d.get("complete"), d.get("deadline_hit")))
        say("   edge instances hit: %d of %d" % (len(edge & hits), len(edge)))
        say("   other instances hit: %d of %d" % (len(others & hits), len(others)))
        say("READING l86: %s" % ("EDGE INSTANCES DROPPED (%d)" % len(edge - hits) if edge - hits
                                 else ("every edge instance is a hit" if edge else "NO EDGE INSTANCES -- not discriminating")))
    return 0


def two(a):
    import mutate_guard as MG
    from ad4_contested import invoke
    from pipe_client import PipeClient
    bad = []

    def ok(what, got, want):
        good = got == want
        say("%s %s%s" % ("ok  " if good else "FAIL", what, "" if good else "\n       got  %r\n       want %r" % (got, want)))
        if not good:
            bad.append(what)

    BOTH_REFS = ["Opt_Two_Both.In.Obj", "Opt_Two_Both.In.Objs", "Opt_Two_Both.Near"]
    BOTH = {"Opt_Two_Both.Tag": 58010, "Opt_Two_Both.In.Tag": 58011}
    ONE = {"Opt_Places[1].Out.Tag": 58040, "Opt_Places[1].Out.In.Tag": 58041}
    REST = {"Opt_Two_InnerReset.Tag": 58020, "Opt_Places[2].Out.Tag": 58050}
    ALL = {**BOTH, **ONE, **REST}
    # FDumperTest58OptOuter as UE 5.8 lays it out: In 0 (32 bytes, flag, to 40), Near 40 (8, flag, to 56), Tag 56, 64 in
    # all; its own flag follows. FDumperTest58OptInner: Obj 0, Objs 8, Tag 24. Every byte named below is checked first.
    IN_FLAG, NEAR_FLAG, TAG, OUT_FLAG = 32, 48, 56, 64

    with PipeClient() as c:
        say("build %s" % c.assert_build())
        c.ensure_scanned()
        live, _ = actor_and_cdo(c)
        A = int(live["addr"], 16)
        r = c.request("find_instances", class_name=PROJECT + "Anchor", exact_match=True, limit=10)
        anc = next(i for i in r["instances"] if not i["name"].startswith("Default__"))
        X = int(anc["addr"], 16)
        w = c.request("walk_instance", addr=live["addr"], array_limit=4)

        def at(name):
            f = field(w, name)
            if not f:
                raise SystemExit("FIXTURE: %s not on the actor -- repackage DumperTest58" % name)
            return A + (int(f["offset"], 16) if isinstance(f["offset"], str) else int(f["offset"]))

        num = lambda addr, n: int.from_bytes(MG.read_bytes(c, addr, n), "little")

        def state(base):
            return [num(base, 8) == X, num(base + 40, 8) == X, num(base + 24, 4), num(base + TAG, 4),
                    num(base + IN_FLAG, 1), num(base + NEAR_FLAG, 1), num(base + OUT_FLAG, 1)]

        both = at("Opt_Two_Both")
        ok("Both holds the anchor, and all is set", state(both), [True, True, 58011, 58010, 1, 1, 1])
        ok("InnerReset still has the bytes, with In and Near not set", state(at("Opt_Two_InnerReset")),
           [True, True, 58021, 58020, 0, 0, 1])
        ok("OuterReset still has the bytes, with the whole not set", state(at("Opt_Two_OuterReset"))[:4]
           + state(at("Opt_Two_OuterReset"))[6:], [True, True, 58031, 58030, 0])
        ok("Unset is not set", num(at("Opt_Two_Unset") + OUT_FLAG, 1), 0)
        if bad:
            raise SystemExit("FIXTURE: not the shape the phase needs; nothing below would mean anything")

        def refs():
            r = c.request("find_refs_to_uobject", addr=anc["addr"], max_results=64)
            return sorted(x["field_name"] for x in r["references"] if x["field_name"].startswith(("Opt_Two", "Opt_Places")))

        def holders(data):
            r = c.request("find_by_address", addr="0x%X" % data, scan_containers=True)
            return [x["field_name"] for x in r.get("container_matches") or []]

        def begin(low=58000, high=58099):
            r = c.request("begin_value_scan", data_type="Int32", scan_type="Between", value=str(low), value2=str(high),
                          deep=True, game_only=True, page_size=0, max_results=1000000)
            return r["session_id"]

        def rows(sid):
            q = c.request("query_candidates", session_id=sid, offset=0, limit=1000, filter="Opt_")
            return {x["field_name"]: x for x in q["candidates"] if x["field_name"].startswith(("Opt_Two", "Opt_Places"))}

        def values(sid):
            return {k: int(x["value"]) for k, x in rows(sid).items()}

        def again(sid):
            c.request("refine_value_scan", session_id=sid, scan_type="Unchanged", page_size=0)
            return values(sid)

        def fresh():
            sid = begin()
            v = values(sid)
            c.request("end_value_scan", session_id=sid)
            return v

        def group(one, other):
            r = c.request("begin_group_scan", values=[{"value": str(one)}, {"value": str(other)}], deep=True)
            c.request("end_group_scan", session_id=r["session_id"])
            return sorted({s["field_name"] for x in r["candidates"] for s in x["slots"]})

        def less(all_of, *gone):
            return {k: v for k, v in all_of.items() if not k.startswith(gone)}

        ok("Find Refs names what Both holds, and nothing of the others", refs(), BOTH_REFS)
        ok("the Address Finder names Both's list", holders(num(both + 8, 8)), ["Opt_Two_Both.In.Objs"])
        ok("a value search finds what is set", fresh(), ALL)
        ok("a group search pairs Both's two numbers", group(58010, 58011), sorted(BOTH))
        ok("...and those of the element", group(58040, 58041), sorted(ONE))
        ok("...and not InnerReset's", group(58020, 58021), [])
        ok("...nor OuterReset's", group(58030, 58031), [])

        sid = begin()
        where = {k: int(x["addr"], 16) for k, x in rows(sid).items()}
        c.request("end_value_scan", session_id=sid)
        place = where["Opt_Places[1].Out.Tag"] - TAG
        for name, flag, gone, left in (
                ("Both's inner flag", both + IN_FLAG, ("Opt_Two_Both.In.",), BOTH_REFS[2:]),
                ("Both's pointer flag", both + NEAR_FLAG, (), BOTH_REFS[:2]),
                ("Both's outer flag", both + OUT_FLAG, ("Opt_Two_Both.",), []),
                ("the element's inner flag", place + IN_FLAG, ("Opt_Places[1].Out.In.",), BOTH_REFS),
                ("the element's outer flag", place + OUT_FLAG, ("Opt_Places[1].Out.",), BOTH_REFS)):
            ok(name + " says set", num(flag, 1), 1)
            sid = begin()
            with MG.Mutation(c, name, flag, 1) as m:
                if not m.apply(b"\x00"):
                    raise SystemExit("FAIL: the flag write was not witnessed")
                want = less(ALL, *gone) if gone else ALL
                ok("without %s: Find Refs" % name, refs(), left)
                ok("without %s: Next Scan" % name, again(sid), want)
                ok("without %s: a new search" % name, fresh(), want)
            c.request("end_value_scan", session_id=sid)
        ok("all flags back: Find Refs", refs(), BOTH_REFS)
        ok("all flags back: a value search", fresh(), ALL)

        sid = begin()
        fns = {f["name"]: f for f in c.request("walk_functions", addr=live["class_addr"])["functions"]}
        ps = fns["Opt_MovePlaces"]["parms_size"]
        data = num(at("Opt_Places"), 8)
        invoke(c, live["addr"], "Opt_MovePlaces", parms_size=ps, params_hex="00" * ps)
        moved = num(at("Opt_Places"), 8)
        ok("the array's buffer moved", moved != data and moved != 0, True)
        ok("after the move: Next Scan keeps the values", again(sid), ALL)
        flag = moved + (place - data) + IN_FLAG
        ok("the element's inner flag is set at its new place", num(flag, 1), 1)
        with MG.Mutation(c, "the element's inner flag, moved", flag, 1) as m:
            if not m.apply(b"\x00"):
                raise SystemExit("FAIL: the flag write was not witnessed")
            ok("...and cleared there: Next Scan drops the one it guards", again(sid), less(ALL, "Opt_Places[1].Out.In."))
        c.request("end_value_scan", session_id=sid)
    say("READING two: %s" % ("FAILED (%d): %s" % (len(bad), "; ".join(bad)) if bad else "every answer is right"))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("phase", choices=("l82", "l84", "l86", "two"))
    ap.add_argument("--process", default="DumperTest58-Win64-Shipping")
    ap.add_argument("--spawn", type=int, default=0, help="l86: OptTail_Spawn MaxObjects (0 = spawn nothing)")
    ap.add_argument("--edges", type=int, default=8, help="l86: OptTail_Spawn WantEdges")
    ap.add_argument("--cold", action="store_true",
                    help="l84: run every lookup before any walk_instance (FARRAYPROP_INNER uncalibrated); retargets Obj")
    ap.add_argument("--offset", type=lambda s: int(s, 0), default=0x300,
                    help="l84 --cold: Opt_Struct_Set's cooked offset (measured 0x300 on DumperTest58 Shipping)")
    ap.add_argument("--retarget", action="store_true",
                    help="l84: also point Opt_Struct_Set.Obj at the live DumperTest58Anchor (restored) so Find Refs, "
                         "which suppresses owner == target, can list it")
    ap.add_argument("--project", default=None,
                    help="the fixture's project name, which prefixes its classes (default: --process before '-')")
    a = ap.parse_args()
    global PROJECT, ACTOR
    PROJECT = a.project or project_of(a.process)
    ACTOR = PROJECT + "Actor"
    return {"l82": l82, "l84": l84, "l86": l86, "two": two}[a.phase](a)


if __name__ == "__main__":
    sys.exit(main())
