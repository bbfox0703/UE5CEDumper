# Submodule pin reviews — minhook and zydis

`vendor/minhook` and `vendor/zydis` are compiled into every DLL we inject, and our git index pins them. A bump costs a
rebuild, the test suites, an AOT publish and a live hook check, so each vendor audit asks the same question: *do the
upstream commits since our pin change anything we ship?* Until 2026-11-06 every audit answered it again from scratch,
by reading the same commits.

This page is where the answer lives. For each submodule it records the last upstream commit reviewed, the decision, the
fact that decided it, how that fact was measured, and what would reopen the question. The reviewed SHAs are also in
[`tools/vendor_pin_reviews.json`](../tools/vendor_pin_reviews.json). `sync_tools.ps1` reads that file and prints, under
each submodule's behind-count, how many upstream commits are **newer than the last review**.

## How to run the next review

1. Run `.\sync_tools.ps1`. Find the line `N after the last review (<sha>, <date>: <verdict>)` under each submodule.
2. **0 means nothing is new since the review below.** The decision stands; do not re-read the older commits.
3. More than 0: read only `git -C vendor/<name> log <reviewed>..origin/master`.
   - For zydis, run the rig on the new tip:
     `uv run python tools/verify/zydis_bump_diff/zydis_bump_diff.py <x64 game or fixture exe>... --candidate origin/master`.
     Run it again with `--base <reviewed_upstream>` to see the new commits alone. That run exits 1 when no case in
     `denken_run.cpp`'s `RunControl` decodes differently across the new delta: add the bytes of one of its decode
     changes as a case. When the delta has no decode change Denken can see, there is no such case: say so in the
     entry, and rely on the pin run's controls to show that the rig still sees a difference.
   - For minhook, run the rig on the new tip and read the commits against the trampoline model (§ minhook):
     `uv run python tools/verify/minhook_bump_diff/minhook_bump_diff.py <x64 game or fixture exe>...`
4. Add a dated entry under the submodule below, newest first, and move the SHA in `tools/vendor_pin_reviews.json`.
   Do not edit an older entry: it is the record of what was true then.

---

## zydis

The pin is `a95bb71` (2026-07-27). Its header says version 5.0.0, but `git describe` says `v4.0.0-121` because upstream
never tagged a v5 (`sync_tools.ps1` prints the header version for this reason). Denken (native UFunction disassembly)
and, since 2026-11-06, Falsch (the MinHook trampoline pre-flight, `[MH-TRAMPOLINE-PREFLIGHT]`) are the DLL's Zydis
users. Falsch reads fields Denken does not: length, encoding, opcode map and opcode, relative operands, the raw
displacement, and absolute branch targets. A review must therefore check both; the rig's E2E and FALSCH lines do.

### 2026-12-22 — reviewed up to `4dccded0896c` (origin/master, 2026-12-15): **HOLD**

Vendor audit #14 ([audit-2026-12-22-vendor-delta14.md](audit-2026-12-22-vendor-delta14.md)). The 12 commits after
`4b31c34` change nothing Denken or Falsch gets. On the five binaries below (1,829,305 `.pdata` starts), E2E and FALSCH
are byte-identical both from the pin and from `4b31c34`, and the delta alone has 0 differing decodes, raw ones included.

| Commit | What it changes | Does Denken / Falsch see it? |
|---|---|---|
| `2dd72c3` (#664) | APX-only EVEX forms and extended registers are refused when APX mode is off | No: a decoder starts with APX mode on, and neither user turns a mode off |
| `3ab029f` (#666) | The decoder's output structs are zeroed with fixed 16-byte stores; moves zycore to `958804c` | No: the same zeroes, faster |
| `18b267c` | SENDUIPI's register operand is 64-bit | No: not an instruction game code contains; 0 occurrences |
| `19c8a38` (#679) | Two range checks refuse negative enum values | No: we pass no such value |
| `1927694`, `919fe68`, `a38b4dc`, `3d77832`, `21c71ef`, `9a32789` | The formatter | Not compiled into the DLL |
| `9ea7df7`, `4dccded` | The fuzzer, test names | Not compiled into the DLL |

| Binary | `.pdata` starts | E2E sha256 | FALSCH sha256 |
|---|---|---|---|
| DumperTest Shipping (5.4) | 402,272 | `343c30a2ebf6` | `31bbe8624d1c` |
| DumperTest58 Shipping | 508,160 | `4790526fcb22` | `f01a13c573b5` |
| DumperTest59 Shipping | 559,251 | `f716befe1c76` | `3f913908dce4` |
| UE427_3rdPerson Shipping | 235,376 | `69749610deac` | `edd6cd009d63` |
| Nekopara | 124,246 | `3608de2eccb8` | `2bf086f12dc8` |

Both runs exit 1, and both reasons were read:

- **From the pin:** two CODE rows in DumperTest58 go from refused to decoded (`vminmaxsh`, `vpdpwusd`). Their bytes are
  jump tables, lists of addresses near the row's own, that happen to spell new instructions. E2E does not move.
- **The delta alone:** no control case differs, because this delta has no decode change Denken can see. The pin run's
  controls differ in 3 of 6.

**zycore moves with zydis for the first time** (`75a36c4` to `958804c`, 9 commits): platform macros, a force-inline
macro and hex formatting. A future bump must take both. The rig now compiles each revision against the zycore it pins.

A bump would add about 74 KB of decoder tables to every injected DLL and fix nothing we produce. Reopen triggers:
unchanged, plus commits after `4dccded`.

### 2026-11-19 (second entry) — the rig prints the write sites; still `4b31c345c9ad`: **HOLD**

`VND10-A4`. `denken_run` now prints each access's `[DENKEN-WRITE-SITES]` fields (`v<writeSitesViaThis>`,
`t<writeSitesTruncated>`, then the write sites as RVAs), so the E2E line is all of Denken's result again. **The E2E
hashes changed format with it:** compare the next review with the ones below, not with an older run. From the pin to
`4b31c34`, on the same four binaries (1,269,946 `.pdata` starts): E2E and FALSCH byte-identical, 0 Denken-visible CODE
rows, 3 of 6 control cases differing, exit 0.

| Binary | `.pdata` starts | E2E sha256 (new format) | FALSCH sha256 |
|---|---|---|---|
| DumperTest Shipping (5.4) | 402,232 | `bbd7baa5ff3a` | `9c80da82e611` |
| DumperTest58 Shipping | 508,094 | `d76c86de28ce` | `a3f6c46006f2` |
| UE427_3rdPerson Shipping | 235,374 | `fcd52151d020` | `1948924b2b6b` |
| Nekopara | 124,246 | `3608de2eccb8` | `eb4212e88a06` |

A control case for `7254d2c` (`66 F3 0F AE 20`, a 66-prefixed PTWRITE) decodes at `fcc63c6` and is refused at
`4b31c34`, so the delta-only run (`--base fcc63c6`) now exits 0 as well, with the same hashes and 1 of 6 controls
differing.

The rig's own faults are fixed too, and its exit code now means what its docstring says:

- A relative `--out` was resolved inside `vendor/zydis`, so the run died.
- A toolchain it could not load, or a crash of its own, exited 1 ("needs reading"); both exit 2.
- A candidate harness that fails where the base's completed on the same input is a finding (1), not a rig failure (2).
- `denken_run` takes Denken's result apart with structured bindings, so a field added to `Denken.h` stops it compiling
  instead of going unprinted, which is how the write sites went missing.

Reopen triggers: unchanged from the entry below.

### 2026-11-19 — reviewed up to `4b31c345c9ad` (origin/master, 2026-11-14): **HOLD**

Vendor audit #10 ([audit-2026-11-19-vendor-delta10.md](audit-2026-11-19-vendor-delta10.md), `ZYD10-*`). The 10 commits
after `fcc63c6` change nothing Denken or Falsch gets: the rig, from the pin to `4b31c34`, on DumperTest Shipping (5.4),
DumperTest58 Shipping, UE427_3rdPerson Shipping and Nekopara (1,269,946 `.pdata` starts) gives byte-identical E2E and
FALSCH output, 0 Denken-visible CODE rows, 0 OK→FAIL and 0 length changes, and exits 0.

| Commit | What it changes | Does Denken / Falsch see it? |
|---|---|---|
| `e3c4994` (#662) | Multi-byte NOPs report one operand (action NONE); the encoder emits `0F 1F /0` | No: the dropped operand was a read register |
| `a71cb7f` (#663) | Address-only and hint memory operands (prefetch, hint-NOP, cldemote, invlpg) report action NONE | No: Denken reads only the write bit (0 at both); Falsch reads `mem.type`, never actions |
| `7254d2c` (#669) | PTWRITE with a 66H prefix is rejected (DECODING_ERROR) | The delta's only visible decode change: #UD on hardware, 0 occurrences |
| `b2c1ddb` (#668) | Decoder-table accessors inlined; the tables get external linkage | No: no symbol clash in our link |
| `2b58885`, `f366677`, `257283c`, `676ca0f`, `f55ea30`, `4b31c34` | Tests, the formatter's APX hooks, a build fix with AVX-512 / KNC off, the amalgamation | Not compiled into the DLL |

A delta-only run (`--base fcc63c6`) exits 1 only because none of the five control cases covers this delta; `7254d2c`'s
bytes (`66 F3 0F AE 20`) would make one. The rig does not print `[DENKEN-WRITE-SITES]`' fields (`VND10-A4`): when it
does, its E2E hashes change format, so the next entry records the new ones. Reopen triggers: those of 2026-11-06, plus
commits after `4b31c34`.

### 2026-11-06 — reviewed up to `fcc63c635889` (origin/master, 2026-11-03): **HOLD**

**The deciding fact:** the real `dll/src/Denken.cpp` produces **byte-identical output** linked against `a95bb71` and
against `fcc63c6`. This was measured from every `.pdata` function start of three real UE x64 binaries: 867,714 starts
and 44,456,042 decoded instructions, compared by SHA-256. A positive control proves the rig sees a difference when one
exists.

Several of the 13 commits do fix wrong decoder output. Denken reads none of the fields they change. A bump would add
about 45 KB of decoder tables to every injected DLL and fix nothing Denken produces.

| Commit | What it changes | Does Denken see it? |
|---|---|---|
| `ff4f87e` | Sets `ZYDIS_ATTRIB_IS_PRIVILEGED` for every encoding (a fix) | No: Denken never reads `attributes` |
| `daaa71d` | Widens the internal ISA-set field. Register-form MOVSS (`F3 0F 10/11`) destination becomes read-write (a fix). Inserts EVEX element-size / disp8*N table rows | No: Denken tests only `actions & MASK_WRITE`, which is set in both. 0 displacement or size changes across 1.85M scaled-disp8 EVEX decodes |
| `0f44566` | 3DNow element types, and two mnemonic names (`pfsqrt`→`pfrsqrt`, `pfcpit1`→`pfrcpit1`) (a fix) | No: Denken compares only `ZYDIS_MNEMONIC_MOV`; operand sizes are unchanged |
| `efadec2`, `8a961be`, `b4ebc9a` | WBNOINVD, IBHF and PREFETCHRST become **default-on** decoder modes | Only `0F 18 /4` (reserved NOP → `prefetchrst2`) changes an operand size Denken records, and it occurs only at non-instruction offsets in the measured binaries |
| `3bca602` | Accepts VEX opcode maps 5 and 7. Rewrites the VEX decoder-tree index, which re-routes every VEX decode | Maps 1-3: 0 changes, checked exhaustively (VEX2 16.7M, VEX3 67.1M, XOP 12.6M decodes). Maps 5/7: bytes that failed now decode (new ISA only) |
| `289ddf3`, `304b090`, `3de879c`, `8ca5588`, `47ce083`, `fcc63c6` | New ISA: AVX10.2, AVX10_V2_AUX, VEX CMPccXADD, ACE + BSR0, AMX, USER_MSR / MSR_IMM | Only as FAIL→OK at non-instruction offsets. Shipped game code does not contain them |

Other facts, all checked:

- The nested zycore gitlink is `75a36c45` at both revisions.
- `ZYDIS_VERSION` and the CMakeLists diff are unchanged.
- Enum values shift mid-enum (`BSR0` before `FLAGS`, `USER_MSR` after `UNCOND_BR`). That is harmless: Denken uses only
  names and is compiled with the library, and `Denken.h` exposes no Zydis type.
- APX already decodes at the pin (APX mode is on by default there), so APX is not part of this delta.

**How it was verified.** Three readers, each followed by an adversarial verifier. The rig is
[`tools/verify/zydis_bump_diff/`](../tools/verify/zydis_bump_diff/zydis_bump_diff.py), committed so the next review
can rerun it.

- **End to end:** `denken_run` linked the real `Denken.cpp` against each revision. Output SHA-256 was identical on all
  three binaries:
  - the DumperTest58 Shipping fixture (UE 5.8, 508,094 starts);
  - UE427_3rdPerson Shipping (UE 4.27, 235,374 starts);
  - Nekopara.exe (a commercial UE game, 124,246 starts; read as a file, never run).
- **Positive control:** ahead of `mov [rcx+0x10],eax ; ret`, a VEX-map-7 `rdmsr` and a MOVRS stop Denken at the pin
  (0 instructions) and decode at the candidate (3 instructions, `@0x10` recorded).
- **Per instruction, real code:** a linear sweep of every `.pdata` range, 45.7M decodes, found 0 differences in any
  field Denken reads. The 13,390 raw differences are 13,379 MOVSS action changes, plus 11 bytes that fail at both
  revisions with a different status.
- **Per instruction, every byte offset:** 207M offsets of every executable section. Results: 0 OK→FAIL and 0 length
  changes. 440 Denken-visible differences, all at offsets that are not instruction starts: 430 new-ISA FAIL→OK and 10
  NOP→`prefetchrst2`.
- **Synthesized encodings (verifier):** about 470M decodes across the legacy, REX2, VEX2, VEX3, EVEX (X3 set
  included), XOP and 3DNow spaces. Results: 0 OK→FAIL, 0 length changes, and no Denken-visible change on any
  pre-existing ISA except the `0F 18 /4` row.
- **Compile and test:** `Denken.cpp` compiles against the candidate's headers with the repo's flags and 0 warnings.
  `dll_helpers_test` (Denken cases included), linked against a `/DNDEBUG` candidate build, passes 3754 / 0.
- **Falsch, the second Zydis user (added the same day, `[MH-TRAMPOLINE-PREFLIGHT]`):** the rig's FALSCH line runs
  the real `Falsch.cpp` with the vendored hde64 over every `.pdata` start of the same three binaries. Verdict, offset
  and copied count are byte-identical at `a95bb71` and `fcc63c6`. `Falsch.cpp` compiles against both with 0 warnings.
  - The Unsafe share is 0.01%: 61 of 508,094 starts on DumperTest58, 67 of 235,374 on UE 4.27, 28 of 124,246 on
    Nekopara.
  - Almost all are a branch in the bytes read that lands on +1..+4. One is a real loop: DT58 `0x12C4D60`'s
    `jz -9` returns to +4, which would crash once the hook is live.
  - Two are RVA tables behind chained `.pdata` entries.

**Not verified:**

- The repo's own CMake/ninja DLL build against the candidate; the gitlink was never moved. The DLL size delta is
  estimated from the decoder library (+72,942 bytes) and a linked Denken exe (+45,056 bytes).
- `dll_core_test` against the candidate.
- A clang-cl-built game.
- A binary known to carry AVX-512/AVX10 dispatch paths.
- A live game's actual exec-thunk addresses. The sweep used every `.pdata` start, which is a superset of them.

**What would reopen it:**

- `sync_tools.ps1` shows commits after `fcc63c6`.
- A target game's native code uses AVX10.2, MOVRS, VEX CMPccXADD or MSR_IMM. Denken stops silently at the first
  instruction Zydis cannot decode, so such a game would show up only as short results, not as an error. Making Denken
  flag a decode-failure stop the way it flags `budgetHit` would make that visible.

**A bump, when it happens:**

- Keep zycore at zydis's own gitlink. `sync_tools.ps1` records the time a recursive update moved it to zycore master.
- Run `build.ps1 -Target DLL` and `-Target Test`, then this rig, then `-Mode Publish`.

---

## minhook

The pin is `1e2fe86` (v1.3.4 + 20, since 2026-12-01; `d94c64d` before). Only `hde64.c`, `trampoline.c`, `hook.c` and `buffer.c` are compiled.
`dll/src/Lager.h` transcribes `buffer.c`'s block search (gate `check_lager_vendor_sync`).

The hook targets are:

- `UObject::ProcessEvent` (Stark), from a vtable slot.
- `user32!GetForegroundWindow`, `ClipCursor` and `SetCursorPos` (Grausam).
- The never-enabled holder on the game image's entry point, or an executable section start (Stark +
  Lager, [MH-PRERESERVE-PROXY]).

### 2026-12-31 — reviewed up to `e1a9a8dc1cb7` (origin/master, 2026-12-24): **HOLD**

Vendor audit #15 ([audit-2026-12-31-vendor-delta15.md](audit-2026-12-31-vendor-delta15.md), which has the reasoning in
full). Two commits, both about moving suspended threads when a hook is switched off:

| Commit | What it changes |
|---|---|
| `3fc9809` | `MH_DisableHook` froze the threads with the *enable* action, so none was moved out of the trampoline |
| `e1a9a8d` | The old/new address map also names the second instruction of a rebuilt CALL or Jcc (x64) |

**Measured** with the rig, pin against tip, seven Shipping fixtures (4.23 to 5.9): 1,586,048 `.pdata` functions, 7 entry
points, 8 section starts, 2,757 user32 / win32u exports and Grausam's three. All byte-identical, no new refusal, no
Falsch disagreement; 33,771 functions get the extra map entry.

**HOLD**, because we switch a hook off in one place only (Stark, when ProcessEvent's address moves) and keep its
trampoline, so a thread left in it runs valid code.

**What reopens it:** a new upstream commit; a change of ours that removes a hook soon after it was live; a crash dump
with a thread in freed trampoline memory. A bump would move `GOLDEN_TRAMPOLINE` (`trampoline.c` changed) and needs the
rebuild, the suites, an AOT publish and `falsch_live.py`.

### 2026-12-22 — reviewed up to `6c159f4e551e` (origin/master): **HOLD**

Three commits, first read in vendor audit #13. They remove the UTF-8 BOM from the source files, set `.editorconfig` to
match, and spell one comment in `buffer.c` in ASCII. No code changes, so there is nothing to take. The entry exists so
that `sync_tools.ps1` stops counting them as unread.

### 2026-12-01 (second entry) — **BUMPED** `d94c64d` → `1e2fe868bfae`, build 3782 `[MH-BUMP-2026-12-01]`

The maintainer's decision, on the entry below: no trigger had fired, but the objection to a bump was gone.

**Measured** with `tools/verify/minhook_bump_diff/` (the 2026-11-06 harness, now committed and run on arguments): the real
`CreateTrampolineFunction` of both revisions, Zydis as ground truth, and the real `Falsch.cpp` linked with the candidate's
hde64. 15 binaries (7 Shipping fixtures 4.23 to 5.9, 8 games):

| Starts | Total | Identical | Pin refused, tip builds it right | Pin built, tip refuses | Different | Corrupt, pin / tip |
|---|---|---|---|---|---|---|
| `.pdata` functions | 4,015,709 | 4,013,806 | 1,903 | 0 | 0 | 0 / 0 |
| entry points | 15 | 15 | 0 | 0 | 0 | 0 / 0 |
| executable section starts | 21 | 8 | 12 | 0 | 0 | 0 / 0 (one refused by both) |
| user32 / win32u exports, Grausam's three | 2,760 | 2,760 | 0 | 0 | 0 | 0 / 0 |
| chained `.pdata` (some are jump tables) | 2,124,054 | 2,106,164 | 585 | 6 | 5 | 12 / 8 |

- Over 494,592 generated first instructions (12 prefix sets, 23 opcode-map heads, 7 ModRM bytes) Falsch passed **no** wrong
  trampoline and refused none that MinHook builds and it calls MinHook's own refusal.
- The first run flagged 1,504 generated rows. All were EIP-relative (`67`, ModRM 05) and the checker's fault: it compared
  them as raw bytes. The re-pointed displacement gives the same 32-bit address.
- The full run flagged 4 chained rows: Falsch said safe where MinHook refuses, because the jump back does not fit the
  slot. Harmless, and older than the bump; Falsch counts it now.

**Changed with it:** Falsch's Jcc test wants `opcode == 0x0F`, and a relative instruction no case handles is
`MinHookRefuses` (`HdeView::relative`); `GOLDEN_TRAMPOLINE` moved and the gate hashes `F_RELATIVE` too; the read-span
derivation is 19 + 15 (the 64 bytes stay); `stark_dispatch_test`'s hde64 refusal is a LOCK NOP, because the new decoder
takes a REX after a REX, as the CPU does.

**Live, build 3782** (`falsch_live.py`, plus 20 queued invokes): DumperTest (5.4), DumperTest51, DumperTest56, DumperTest58,
DumperTest59 Shipping and DumperTest59 Development. The holder takes the entry point, ProcessEvent installs through the
pre-flight and FIRE answers, the foreground lock goes on and off, no refusal logged.

**What reopens it:** a new upstream commit (run the rig), or a log with a Falsch refusal or `MH_ERROR_UNSUPPORTED_FUNCTION`
on a real target. The triggers in the older entries were for this bump and are spent.

**Not verified:** run-time bytes (a protector's, an overlay's earlier patch); a proxy load; a commercial game.

### 2026-12-01 — reviewed up to `1e2fe868bfae` (origin/master, 2026-11-30): **HOLD**

Vendor audit #11 ([audit-2026-12-01-vendor-delta11.md](audit-2026-12-01-vendor-delta11.md), `VND11-02`). Three commits
after `8af6b4a`, read in full:

| Commit | What it changes |
|---|---|
| `b428932` | Fixes `[MH-UPSTREAM-JCC-OPCODE2]` with the test this page asked for (`hs.opcode == 0x0F &&`), and `[MH-UPSTREAM-XBEGIN]` by refusing any relative instruction no case handles |
| `3d0877f`, `1e2fe86` | CMake's minimum version, and its merge. We do not use MinHook's CMakeLists |

**HOLD**, because none of the triggers below has fired: the newest tag is still v1.3.4, and no log shows a refusal of a
real target. The argument *against* a bump is gone, though: both classes the new decoder copied wrongly are refused or
right upstream now, so the tip is better than the pin on every encoding we know of, with or without Falsch. Not
re-measured: the 2026-11-06 harness was not run on the new tip; the verdict on `b428932` is from its source.

A bump now also moves `check_lager_vendor_sync`'s `GOLDEN_TRAMPOLINE` (`trampoline.c` changed), and Falsch's
classification (`Falsch.cpp`, the Jcc line) must take the same `opcode == 0x0F` condition, or Falsch goes on refusing
instructions upstream now copies right.

### 2026-11-06 — reviewed up to `8af6b4acae5a` (origin/master, 2026-09-08): **HOLD until the trampoline pre-flight ships**

Upstream's three commits are `72fca12` and `8af6b4a` (a rewrite of the HDE instruction-length decoder) and `7586d1a`
(an `IsExecutableAddress` VirtualQuery check). **No upstream release tag contains them**; the newest is v1.3.4.

**The deciding fact:** on every target we hook, the pinned and upstream trampolines are byte-identical, and Zydis
validates both. A plain bump changes nothing we ship, but it is **not** a strict improvement. Upstream rewrote the
decoder without updating `trampoline.c`, which still treats any `hs.opcode2` of `0x80-0x8F` as a conditional jump.
At `8af6b4a` the new decoder puts the VEX / EVEX / XOP / REX2-map-1 opcode in `opcode2`. So `vpmaskmovd/q`, AVX-512
`vexpand*` / `vcompress*` / `vpermb/w`, XOP `vpmacs*` and similar instructions are rewritten as a Jcc, and the
instruction is dropped from the trampoline. `xbegin` is copied with its rel32 unrelocated. The pin refuses all of these
safely (`MH_ERROR_UNSUPPORTED_FUNCTION`). Measured on real code: Avowed RVA `0x83EAFEC`, `C4 E2 5D 8C 01`, which is in
the middle of a function, not at any hook target.

The measured trade, through MinHook's real `CreateTrampolineFunction` with both decoders and Zydis as ground truth:

| | Pin `d94c64d` | Upstream `8af6b4a` |
|---|---|---|
| Our targets: 10 ProcessEvent prologues, 18 logged holder targets plus 23 entry points, Grausam's 3, all 2,760 user32/win32u exports | OK | Identical bytes, OK |
| 3,683,352 real function starts (6 DumperTest fixtures 4.23→5.8, 8 shipped games) | 1,656 refusals | 0 refusals |
| Of those refusals, caused by the instruction just **past** the 5-byte patch | 952 | — |
| Silently wrong trampoline, legacy forms (popcnt, `67`-addressing, `66`+REX.W imm, psadbw / maskmov, vmread / vmwrite) | 1,713 encodings | 0 |
| popcnt in mid-function code (103.9M instructions) | 281 corrupt | 0 |
| Silently wrong trampoline, VEX / EVEX / XOP / REX2 `0x80-0x8F`, `xbegin` | 0 (refused) | 62 encodings + `xbegin` |
| `67 8B 05 disp32` | Writes 1 byte below `trampoline.c`'s `instBuf[16]` (stack out-of-bounds) | OK |

`7586d1a` cannot be taken alone. It sits between the two decoder commits, and `72fca12` already carries the whole
62-encoding class. VirtualQuery fails only at or above `0x7FFFFFFF0000`, where the pin's `IsExecutableAddress` reads
a stale stack struct. The holder and user32 targets are validated before MinHook sees them; ProcessEvent was not.

**What was decided (2026-11-06, maintainer):** first add our own guard on the pin, then bump
(`[MH-TRAMPOLINE-PREFLIGHT]`, `dll/src/Falsch.h`). The guard refuses any
hook whose bytes MinHook would copy wrongly, whichever decoder is linked:

1. Read every ProcessEvent and Grausam target the way the holder already is: VirtualQuery plus a SEH probe of the
   span MinHook decodes. MinHook reads with no SEH, inside its spin lock. This also gives `7586d1a`'s protection on
   the pin.
2. Decode the bytes MinHook will copy with Zydis, which is already linked. Refuse when `hde64` measures a different
   length, when MinHook's branch classification names a different encoding than Zydis decoded, or when a copied
   instruction carries a relative operand `trampoline.c` does not rewrite.

The bump then becomes a strict improvement: fewer refusals, and the new decoder's mis-relocation class turned into
a refusal.

**Upstream's two `trampoline.c` gaps are handled here, not reported (maintainer, 2026-11-06):**
`[MH-UPSTREAM-JCC-OPCODE2]` and `[MH-UPSTREAM-XBEGIN]` (§ "Upstream bugs recorded here"). On the pin neither can
happen. After a bump Falsch refuses both, and the hook is not created. Patching the vendored `trampoline.c` instead
would mean a fork, and `xbegin` needs a relocation MinHook does not have. Neither shape occurs at any of the 3.68M
function entries measured, so refusing costs nothing in practice.

**The pre-flight as built** (`[MH-TRAMPOLINE-PREFLIGHT]`). An adversarial review ran the real `Falsch.cpp` beside
MinHook's real `CreateTrampolineFunction` with both decoders, over 5.57M function starts and a 59,040-shape
enumeration. It found 0 false positives on real code, and one class the first version passed: a jump inside the
patch that MinHook copies byte for byte while an instruction before it grew, or that lands mid-instruction. That
class appeared 862 times in the enumeration and 0 times in real functions. It is fixed, together with:

- a RIP-relative read of the patched bytes;
- hde64's displacement value, now compared with Zydis's;
- a later branch into +1..+4 within the bytes read.

Execute-only pages are now taken: x86-64 reads them, and the SEH copy proves it per target.

**What the bump must also update:**

- `Lager.h`'s `kHolderReadSpan` derivation: the new decoder reads at most 15 bytes per instruction, so the reach is
  19 + 15. The 64-byte span itself stays sufficient.
- The read-span assertions in `InvokeScriptTests`.
- A live ProcessEvent and Grausam check.
- Nothing in `check_lager_vendor_sync`: its hash is `35ddbd82…b751` at both `d94c64d` and `8af6b4a`, because
  `7586d1a` touches only `IsExecutableAddress`, which it does not hash.

**How it was verified:**

- Two readers and one differential harness, each with an adversarial verifier.
- The harness linked `trampoline.c` with the decoder of each of `d94c64d`, `72fca12` and `8af6b4a` (symbol-renamed
  into one exe). Negative controls confirmed the builds decode differently.
- Corpus:
  - every `.pdata` start of 6 fixtures and 8 games;
  - entry points and executable section starts;
  - the user32 and win32u exports;
  - the ProcessEvent RVAs from the logs.
- 103.9M mid-function instructions were swept for the risky classes.
- The harness is scratch on the verification PC (`out/vendorpin/`). It is to be committed with the bump if one
  happens.

**Not verified:**

- Run-time bytes. Every byte was read from a file, so code a protector decrypts at run time (Extinction), and user32
  bytes an overlay may already have patched, were not covered.
- `hook.c`'s thread-IP fix-ups.
- The `IsExecutableAddress` change on a VirtualQuery that actually fails.
- 174 of the 270 logged holds come from `dll_core_test`, which loads `build\dll\VERSION.dll`. Real titles and fixtures
  account for 96.

**Decided after the pre-flight shipped (maintainer, 2026-11-06, build 3693): no bump now; bump on a trigger.**
On our targets the two decoders build identical trampolines, and with Falsch both are safe, so the bump would only
reduce refusals on targets we do not have yet. The triggers:

  - a log shows `MH_ERROR_UNSUPPORTED_FUNCTION` (MinHook's own decoder refused a target);
  - Falsch refuses a real target with "hde64 measures the instruction at +N as X bytes, Zydis as Y": the pinned
    decoder's mis-measurement, which the upstream rewrite fixes;
  - upstream tags a release containing `72fca12..8af6b4a`.

**What would reopen it, amending audit #7's triggers:**

- Upstream tags a release containing `72fca12..8af6b4a`.
- A log shows `MH_ERROR_UNSUPPORTED_FUNCTION`.
- Falsch refuses a real target because hde64 and Zydis measure an instruction differently.
- A new hook target has VEX / EVEX / 0F38 / 0F3A / tzcnt / lzcnt / popcnt in **any instruction MinHook decodes**. That
  includes the first instruction at offset ≥ 5, not just the first 5 bytes, because `trampoline.c` decodes that
  instruction before deciding it only needs a jump back to it.

### Upstream bugs recorded here, not reported upstream

The maintainer chose (2026-11-06) not to file these: maintainers often turn away AI-filed reports, whose quality
varies. They are kept here so that the next review knows they exist, and checks whether upstream has fixed them, before
it bumps.

**`[MH-UPSTREAM-JCC-OPCODE2]` — a VEX / EVEX / XOP / REX2 opcode 0x80-0x8F is rebuilt as a conditional jump.**

- **Where:** `src/trampoline.c` lines 216-218 at `8af6b4a`, the test `|| (hs.opcode2 & 0xF0) == 0x80`, which is not
  limited to `hs.opcode == 0x0F`. Line 243 then takes the condition from `hs.opcode` (`C4` → 4, `62` → 2).
  `trampoline.c` last changed in `07c7c41` (2025-11-02), which is already in our pin.
- **Introduced by:** `72fca12` (2026-09-07, "Update and fix Hacker Disassembler Engine"). From that commit, hde64
  decodes VEX / EVEX / XOP and leaves the map's opcode in `hs.opcode2` (`hde64.c:110` at `72fca12`, `:121` at
  `8af6b4a`; REX2 map 1 at `:198`). Before it, hde64 rejected those encodings, so the test never saw them.
- **Observed at:** `8af6b4a` (2026-09-08), upstream's tip on 2026-11-06.
- **Effect:** MinHook returns MH_OK and the trampoline drops the instruction; both paths of the rebuilt JCC_ABS go on to
  the next one. An XOP form with an immediate becomes a jump to an unrelated address. Measured:
  - `C4 E2 79 8C 00` (`vpmaskmovd xmm0,xmm0,[rax]`): trampoline `75 0E FF25 → target+5`;
  - `8F E8 78 85 C1 30` (XOP `vpmacssww`): `7E 0E FF25 → target+0x36`;
  - 62 Zydis-valid encodings in all, and one real site, Avowed RVA `0x83EAFEC` (`C4 E2 5D 8C 01`, mid-function).
- **The fix upstream would need:** `|| (hs.opcode == 0x0F && (hs.opcode2 & 0xF0) == 0x80)`.

**`[MH-UPSTREAM-XBEGIN]` — `xbegin` is copied with its rel32 unrelocated.**

- **Where:** `src/hde/hde64.c` lines 424-426 at `8af6b4a` flag `C7 /7` as `F_RELATIVE`. `trampoline.c` never reads
  `F_RELATIVE` and has no `C7` case, so the instruction is copied byte for byte and its abort target points into the
  trampoline.
- **Introduced by:** `8af6b4a` (2026-09-08). At `72fca12` and at our pin, hde64 rejects `C7 F8` and MinHook refuses.
- **Observed at:** `8af6b4a`.
- **Effect:** measured on `C7 F8 10 00 00 00`: trampoline `C7F810000000 FF25 → target+6`. No real site in the
  corpus.
- **The fix upstream would need:** a `C7 /7` case in `CreateTrampolineFunction` that rebuilds the abort target. MinHook
  has no such relocation today.

**Both are fixed upstream at `b428932`** (2026-11-24), and the pin holds it since 2026-12-01.

**How we are protected, and how we would notice a change.**

- On the pin, a VEX / EVEX / XOP opcode 8x is copied right, and `xbegin` and `jkzd` are MinHook's own refusal.
  `Test_Falsch_ReviewVectors` covers all three, on hde64's recorded answers and on the linked decoder.
- An upstream change to `trampoline.c` moves `check_lager_vendor_sync`'s `GOLDEN_TRAMPOLINE` and fails the gates.
  `sync_tools.ps1` also shows commits after the reviewed `8af6b4a`. Either one is the cue to re-read these two rows.
