# todo.md's opening passages, retired on 2026-12-29

Lifted out of [`../todo.md`](../todo.md) on 2026-12-29, when the maintainer asked for the documents to be tidied. They
were about 240 lines a reader had to pass before the first open item, and most of what they said had stopped being true.
Each passage below is the live file's text **unedited**; the line before it says why it left and what replaced it.

⚠ Relative links inside a moved passage are not repaired (the convention in [`README.md`](README.md)): `](archive/x.md)`
is `](x.md)` from here, and `](x.md)` is `](../x.md)`.

-----

## The current-programme line, as of 2026-12-12

Its programme had ended: every part of `[HANDLE-HOP-2026-12-12]` is done, rejected or parked. The live line says so in a
few words; this is the history it carried.

> ▶ **Current programme:** `[HANDLE-HOP-2026-12-12]` (the maintainer, 2026-12-12): make a CE chain that crosses a
> handle hop survive a game restart, in this order, each verified on the game before the next: S
> `[LW-SUBSYSTEM-COLLECTION]` (verified 2026-12-12), then its fixture regression `[FIXTURE-SUBSYSTEM-CHAIN]` (the maintainer, 2026-12-12: so the next check needs no commercial game; done 2026-12-12), then B `[LOCATE-PREFER-RAW-PATH]` (done 2026-12-12, build 3793), then C `[CE-WEAKPTR-SYMBOL-LUA]`, which is PARKED (the maintainer, 2026-12-12: to be looked at later, and leaning against it if a table cannot resolve a handle on its own, without the DLL); its two prerequisites `[CE-SYMBOL-DONOTSAVE]` and `[BOOKMARK-RERESOLVE-HANDLE-ELEMENT]` are done in build 3794. D (a resolve
> through the DLL's mailbox) is rejected: it makes a DLL-free table depend on the DLL. The re-root of
> `[CEXML-HANDLE-HOP]` stays the fallback under all three. · Before it, none was chosen. `[LIVEPASS-2026-11-20]` (the maintainer, 2026-11-20: run the live checks
> this PC can run -- `[OPEN-CENSUS-2026-10-28]` Table B, the pending rows of verification-register.md and
> `[FIXPASS-2026-09-10]`'s live-check backlog) ran its course the same day, gameplay rows included once the maintainer
> cleared loading saves; one commit per row. What it could not run -- the MCP checks, the Cheat Engine and AOBMaker
> rows, the hosts this PC lacks -- is listed in its section below the census. · Before it,
> `[RESCAN-DECOY-REINIT]` was done in build 3775 and its follow-ups in build 3776 (released as v3776, 2026-11-20): when
> GObjects was found but reads no objects and init's recoveries missed, Extra Scan searches the game's .data for the
> object array, keeps the largest candidate whose first objects are densely named, and measures the offsets, GEngine
> and the UE version again over it; the Pointers panel offers it in that case (DLL 3775 or later); its check on a real
> title is a verification-register.md row. Its follow-ups: `[INIT-RECOVERY-SCANADDR]` and `[MCP-READY-DURING-APPLY]`
> fixed, `[STAGING-STALE-RECIPES]` done, `[RESCAN-STATIC-LAYOUT]` closed after measuring (no change needed), and
> `[RESCAN-INIT-THIRD-RECOVERY]` not to be done for now (the maintainer). · `[PIPE-PER-PROCESS-2026-11-06]` is done:
> Stages A-C (builds 3695-3698) and Stage D, the MCP server (builds 3701-3719, with `[MCP-WRITE-GRANTS-2026-11-14]`
> Phases 1, 1b and 2; Phase 3 is not to be built for now); its verification-register.md item 13 stays open (the
> maintainer: no machine with another CPU shape), and so do the LOW review leads Stage D left for the DLL side
> (census Table A). · Idle, with open work: `[OPEN-CENSUS-2026-10-28]` (every open item: defects, live checks owed,
> ideas, open by decision) · `[I18N-READINESS-2026-11-04]` (P2 comes before any option list moves) ·
> `[VENDOR-AUDIT10-2026-11-19]` (`VND10-A3` waits for the maintainer's call; `VND10-A1`'s first run on the game is a
> register row) · On hold:
> `[AOBM-CEXML-PUSH]` and `[AOBM-CT-PUSH]`. Change this line in the commit that starts or ends a programme.

## The 2026-08-24 reconciliation table

Its line numbers belong to the file as it was before the verification register was split out of it (2026-09-03), so most
of the headings it lists are now in the register or in this folder. The rule it introduced stays in the live file.

> ## ⛔ BEFORE YOU PLAN OFF ANY HEADING IN THIS FILE — READ THIS 2026-08-24 RECONCILIATION
>
> ⚠⚠ **A heading in this file is NOT evidence.** Closures are recorded under their own
> `✅ … [TAG-2026-08-NN]` block, often thousands of lines from the row they close, and the original
> `⬜`/`🟡` heading is **not** updated as a matter of course. On 2026-08-24 that misdirected five
> planning attempts in one session — the worst being a heading that read *"Step 2 is still open, on
> a NEW blocker"* over a step closed the next day, twice. See working-lessons **§1.ab**.
>
> A 7-agent sweep re-read all **40** open-marked sections against the whole file. **24 headings
> assert something the file itself records as closed.** They are listed below with the closure tag
> to grep. ⚠ **The markers were deliberately NOT flipped**: an agent sweep is ~half wrong before
> refutation, and mis-marking an OPEN row as closed is the dangerous direction. What IS
> machine-checked is that **every cited tag exists** — 21 of 24 carry a tag and all of them resolve
> in `docs/todo.md` or the archive; **0 missing**. The remaining 3 cite no tag and are unverified.
>
> ⭐ **The rule this replaces guesswork with:** before planning a row, `grep` its finding ids across
> the WHOLE file. And **when you close a step, edit its heading in the same commit** — that is the
> only thing that stops this table regrowing.
>
> | heading line | what it asserts | closure tag(s) to grep |
> |---|---|---|
> | 1757 | **AA12/AA13 step 3** the legitimately-empty case / ⬜ still needs **Cheat Engin | `AA12-STEP3-EMPTY-2026-08-23`, `AA2-STEP4-CHURN-2026-08-23` |
> | 1880 | ⬜ What is left — a package build, which is the maintainer's step | `AD4-CONTESTED-2026-08-23`, `C1-SPAWNER-EXISTS-2026-08-24`, `MG2-CONTAINER-2026-08-23`, `V1A-REALLOC-2026-08-23`, `V8-DLLHALF-2026-08-23` |
> | 3452 | 8 / `AC17` / **C** / **Needs a real mount point.** Mount a fixed volume into a | `VOLUMEROOT-2026-08-19`, `ZHTW-SWEEP-2026-08-22 *(archive)*` |
> | 3483 | survives real `.CT` traffic without throwing — is tested by two *distinct* com | `MB3-THROW-2026-08-23` |
> | 3998 | ⛔ V8 BLOCKED 2026-08-20 `[V8-ROWMAP-2026-08-20]` — the RowMap probe fails on D | `V8-DLLHALF-2026-08-23`, `V8-PAINTED-2026-08-23`, `Y11-OPAQUEDROP-2026-08-22` |
> | 4029 | ⬜ FIXED 2026-08-19, NEEDS A LIVE CHECK — audit L10 (T1e Views/app root): AF7 / | `AE4-TIMING-2026-08-24`, `GRIDRECYCLE-2026-08-21`, `L10-HEADLESS-2026-08-20`, `L10-OWNER-2026-08-21` |
> | 5136 | 🟡 L3 steps 2 + 3 — step 3's CONDITION HAS NEVER FIRED; step 2 is CE-only `[L3- | `L3-STEP2-CE-2026-08-21 *(archive)*`, `V11-SYM-2026-08-20` |
> | 6058 | 🟡 G11 steps 3–4 ANSWERED 2026-08-22 `[G11-TIERS-2026-08-22]` — Tier 2 has neve | `G11-AVOWED-2026-08-23`, `G11-STVOYAGER-2026-08-23` |
> | 6135 | 🟡 第 3 步 CE batch — opened 2026-08-22 `[STEP3-BATCH-2026-08-22]`, three rows re | `CTDISC-SLOTS-2026-08-22` |
> | 6531 | 🟡 ALL BUT TWO STEPS DONE 2026-08-20 `[PEHOOK-2026-08-17]` — a validation failu | `PEHOOK3C-STAGE-2026-08-23` |
> | 7487 | ⬜ NEW 2026-08-17 — G12 / G3: the offset family, and the apply_rescan gate | `DSA-2026-08-16`, `G12-PIPE-2026-08-17`, `G12S2-STAGE-2026-08-23`, `G3-STAGE-2026-08-23`, `G3-VOID-2026-08-20` |
> | 7689 | 🟡 GROUP 5 opened 2026-08-18 `[CE-2026-08-18]` — plugin bridge live, freeze rec | ⚠ **none cited — unverified** |
> | 8486 | 🟡 4-of-5 CLOSED 2026-08-19 — A6: Force now holds the class AND its subclasses | `A6-CDO-2026-08-22`, `A6-DERIV-2026-08-19`, `A6-DERIVE-2026-08-22`, `A6-SPAWN-DQ7R-2026-08-23` |
> | 8569 | 🟡 A5 + AE9 CLOSED, V6 corrected to a HALF-pass 2026-08-19 — the fourteen-MED b | `AF1-ENUMCOUNT-2026-08-23`, `AF2-CLASSCAP-2026-08-23`, `G1-AMBER-2026-08-24`, `U7-CJKCUT-2026-08-24`, `V6U8-FNAMEPAIR-2026-08-22` |
> | 9079 | 🟡 STEPS 1-4, 7, 8, 9 DONE — `[FREEZESCOPE-2026-08-18]` — Freeze must hold the  | `FZ6-CAP-2026-08-24` |
> | 10286 | 🟡 PARTIAL 2026-08-10 — GObjects layout fix (build 2782), DragonSword Awakening | `DSLAYOUT-BASEANCHOR-2026-08-23`, `DSLAYOUT-GREP-2026-08-24` |
> | 11304 | ① Log-derivable — still open: B29 (log half) / B18 / B19 / B10 / B8 (🟡 deferre | `B19-LOCKED-2026-08-22`, `B8-DEFERRED-2026-08-23`, `ELLIOT-B4-2026-08-18`, `LIVE-2026-08-23`, `NONASCIILS-2026-08-24` |
> | 12546 | ⬜ Shipped + unit-tests-pass but unproven on real games — the long tail: Dump E | ⚠ **none cited — unverified** |
> | 13968 | 1 / 把 `DetectVersion: PE resource failed, falling back to memory string scan`  | `UE3-GALGUN-2026-08-23` |
> | 14372 | 🟡 …and the LWC half's blocker is now MEASURED rather than assumed `[U3U17-LWC- | `U3U17-LWC-ELLIOT-OUT-2026-08-23` |
> | 14444 | 🟡 U3 / U17 —— struct 預覽的 LWC 寬度與 GAS 樣本（GAS 半 **CLOSED 2026-08-23**；LWC 半只差容器樣 | `U3U17-GAS-2026-08-23`, `U3U17-LWC-2026-08-24` |
> | 14453 | 🟡 G1 / X3 / U7 / AF2 — step 3 CLOSED 2026-08-23 `[AF2-CLASSCAP-2026-08-23]`; s | `G1-AMBER-2026-08-24`, `U7-CJKCUT-2026-08-24` |
> | 14545 | 🟡 G1 / X3 / U7 / AF2 —— 三個要碰到特定遊戲才看得到的顯示（步驟 3 **CLOSED 2026-08-23**；步驟 2 第二個宿主 | ⚠ **none cited — unverified** |
> | 15296 | ⬜ G12（heuristic 分支）—— 走 fallback 時 offset 仍正確 | `G12-PIPE-2026-08-17`, `G12S2-STAGE-2026-08-23` |
>
> ℹ️ Line numbers are as of 2026-08-24 and drift on every edit — match on the TEXT, not the number.
> The sweep also produced **27 blocked** items, each with a *measured* reason (no sample on this
> machine, premise unsatisfiable, structurally impossible), and **10 runnable**. Those live in the
> sections themselves; this table is only about headings that lie.

## "If the ask is carry on fixing bugs", with the OPEN FIXES INDEX

State as of 2026-08-19 to 2026-08-23. The census replaced the index on 2026-10-28; its two live rows are there
(`[CADENCEBAND-2026-08-22]` in Table A, `[SCANIDENTITY-2026-08-19]` in Table D, whose full text is only here).

> ## ▶ If the ask is "carry on fixing bugs", do NOT start here
>
> The bug queue is **not** in this file. It lives in
> [audit-2026-08-13-early-code-findings.md](audit-2026-08-13-early-code-findings.md) →
> **§3b "▶ THE NEXT FIX SESSION STARTS HERE"**, which carries an ordered, already-vetted list of
> the next six fix groups (① – ⑥) with file:line and the reason each group is one job. Start at ①;
> no re-derivation is needed to begin.
>
> **What IS in this file, and is not in that one:**
> - [verification-register.md](verification-register.md) — **14 open batches** needing a running game (moved out 2026-09-03;
>   this is a DERIVED count and it has drifted to a stale 43, 36, 40 and 30 in turn; re-derive,
>   never hand-adjust:
>   `awk '/^## Pending live-game verification/,0' docs/verification-register.md | awk '/^## /&&!/^## Pending live-game/{exit}1' | grep '^### ' | grep -c ⬜`).
>   **Offer these
>   whenever the maintainer has a game up.** The newest (2026-08-19) is the audit L9 (T1c
>   VMs/Core/DTOs) AE13/AE20/AE30 batch — fourteen of its seventeen findings need nothing live, two
>   of them because they were **already fixed** by an earlier batch and were closed by reading the
>   code. AE13's row is **DLL-gated**. Before it, the audit L8 (U5 VMs +
>   scoring) Z8/Z12/Z13 batch — ten of its thirteen findings need nothing live; **two of the three
>   that do are DLL-gated**, so a stale injected DLL makes them look like no-ops rather than
>   failures, and the third is the batch's one deliberate scoring change. Before it, the audit L7
>   (T1d UI Services) AC3/AC6/AC10/AC11/AC12 batch — five of its ten findings need nothing live, and the
>   rows that remain each need a thing no test has: a real CE, a real Steam `libraryfolders.vdf`, a
>   game killed mid-write, and a real game's Binaries folder. Before it, the audit L4 (D4b
>   Mimic/Sein/Flamme) MB1/MB2/SE1/FL1/FL2 batch — its three pure rules are unit-pinned with five
>   negative controls, so the live rows are the parts no test target can reach (nothing compiles
>   `Mimic.cpp` / `Sein.cpp` / `Flamme.cpp`): the CE re-FIRE routing WARN, Keep-Foreground on a
>   scan-failed game, a log category that cannot open, and the hint-cache staging sweep. **SE2 is
>   deliberately absent** — its trigger is not reproducible on demand. Before it the audit L3 (T1b)
>   AD10/AD12/AD13/AD15/AD16/AD18 batch, unusually **cheap and low-yield on purpose**:
>   almost all of L3 is machine-enforced offline (a compile-time `static_assert` plus
>   `extract_patterns.py --check` now pin every AOB entry's resolve geometry), so the four live rows
>   are a UE 4.27 log grep and a four-proxy launch regression check. Before it the audit L5 (S1 Lua)
>   AA26/AA31/AA32/AA37 confirmation batch — most of L5 is rig-covered offline
>   (`scripts/tests/{dissect,freeze_helper,invoke_helper}_test.lua`, all green), and only four have a
>   real-DLL/CE face the rig stubs: **AA37** `createFromPath('/Script/CoreUObject.Vector')` builds a
>   clean 3-field dissect with NO UObject header (needs the DLL's real meta-class name); **AA26** a
>   packed bitfield bool renders as a single bit in CE's Structure Dissect; **AA31** the Debug Camera
>   sample unticks a real CE record when the toggle errors; **AA32** a repeated string-param invoke
>   does not crash (the reclaim-on-next-invoke retention assumption). Before it the audit L1 (D1/D2/D3
>   DLL engine) U11/G6/G7/A7/A8/A9 batch; before it the audit L2 (T1a Radar)
>   AB12/AB13/AB14/AB16/AB17 end-to-end batch, then the CLASSTOTAL / PIPEBUSY honesty fixes and
>   the SLOTSYM / STALEDLL(b) generator + `.CT` fixes; the five before them are
>   2026-08-17's, and NONE has been
>   seen on a real target; two of those older ones need less than a full session:
>   **AA4–AA7 step 2 needs no DLL at all** (enable the dissect auto-callback with the DLL absent and
>   confirm CE still dissects an ordinary address), and **all six AE4–AE7 steps need no game** —
>   just the Proxy Deploy panel.
> - Everything below that is ordinary feature/infra work, unrelated to the audit.
>
> State as of 2026-08-19: **4 audit findings open of 297 · 0 HIGH · 0 MED · 3 LOW · 1 INFO**
> (audit **L12** closed the whole INFO tier bar one: 25 of 26 rows, leaving **AB23** open by choice —
> its `GroupSlotMatch::ownerClass` interning lives in `Aura.cpp`/`Fern.cpp`, which **no test target
> compiles**, so it is in-game-only work; the memory *accounting* it exposed is fixed. The three LOWs
> — AB9, A10, AA39 — remain open on purpose, see their rows.)
> (⚠ this line read **98 / 72 LOW** before audit L8 while the CI-gated headline in the audit doc's
> §3b read **88 / 62** — it had drifted by 10 and is now set from the gate's own output rather
> than by subtracting a delta. Only §3b is CI-enforced; **re-derive, never hand-tally**.)
> (audit L8 (U5 VMs + scoring) closed Z4-Z16 — **Z14 as "the comment was wrong"** with no score change,
> **Z16 as already-fixed** by `dcafa5fe` (confirmed by grep, not assumed), and **Z13 as the one
> deliberate score movement**, stated in full on its row; Z11's prescribed fix was **refuted** — the
> `resolved` field it names carries no information and the two zero cases are separated by `Code`;
> Z10's preferred half — adding a Max control — is **deferred, not closed**, see the index below)
> (audit L4 (D4b) closed MB1/MB2/SE1/SE2/FL1/FL2 — MB1 fixed with **no mailbox-contract move**, by
> removing a read of an OUTPUT field rather than promoting it to an input; MB2's second half and
> SE1's stated `written = 0` cause were both re-derived and **refuted**, see their rows;
> audit L5 (S1 Lua) closed AA11/AA21/AA22/AA23/AA24/AA26/AA27/AA28/AA29/AA30/AA31/AA32/AA33/AA34/AA37
> — all rig-covered offline; audit L1 closed U9/U10/U11/G4/G5/G6/G7/A7/A8/A9; A10 left open — needs
> the U5 by-value restructuring; audit L3 (T1b) closed AD7–AD22, i.e. the whole DLL-contract-header
> and Himmel block, leaving **AA39** open on purpose — see its row for why the prescribed fix is a
> measured no-op). Nothing is blocked on a maintainer decision. Re-derive with
> `uv run python tools/check_audit_register.py --list` — never hand-tally.
>
> ### ▶ OPEN FIXES INDEX — 5 items, and they are NOT in the count above
> ⭐ **Since 2026-10-28 the complete list of open work is `[OPEN-CENSUS-2026-10-28]`**, the first section below
> this preamble. This index is kept as history; its two live rows are in the census too.
> **Read the split before quoting a number.** Of the **twelve** field-found defects this index
> carried on 2026-08-18, **eleven are fixed** and exactly one survives: `[STALEDLL]`(a), which is a
> maintainer-only file deletion. The one other row, `[SCANIDENTITY]`, was surfaced by the audit
> programme itself on 2026-08-19 and deliberately deferred — it is not a regression and states its
> own reason for waiting. So "12 → 1" is the honest headline for the original queue, and **5** is
> the honest row count of this table.
> ⭐ **`[STALEDLL]`(a) CLOSED 2026-08-22** — the maintainer deleted the stale DLL, and it was
> verified gone by a recursive sweep of both `Cheat Engine` install folders (0 `UE5Dumper*.dll`
> under either). That also **unblocks the `.CT DLL discovery` verification row**, which could
> only have produced a false negative while the stale file was present. The third, `[CADENCEBAND]`, was field-found on 2026-08-22
> and **downgraded to low the same day**: its only witness is our own 15 FPS test harness, and the
> one realistic scenario for a real game was tested and refuted. It stays listed because the
> arithmetic is real below 25 FPS, not because anything is known to be broken in the field.
> The fourth, `[FORCESTATUSCLIP]`, was found later the same day while running M1–M5 step 4.
> ⭐ **None of the five is a straightforward code fix**: one is a maintainer-only file deletion,
> one is an open product question, one is a design call, one is cosmetic with the same fact
> already reaching the user by a second, unclipped route, and the fifth (`[TREERECLICK]`, found
> 2026-08-22 while running AE2/AE3) is a **UI design call about ListBox semantics** whose obvious
> target — the ClassStruct dedupe — is measurably already correct. A fix session looking for work should
> read `## Pending live-game verification` instead.
>
> ⚠ **Four rows left on 2026-08-21, and not all in the same direction** — worth noticing, because a
> queue that only shrinks by fixes hides the other outcomes. `[RELAUNCHPIPE]` was **real** and is
> fixed + live-verified. `[VOLUMEROOT]` was **real**, fixed, and — against its own row's prediction —
> fully **verified**, no mount point required. `[PROPSEARCHCAP]` was a **deferred feature**, now
> built and live-verified on DumperTest. `[PROXYDEPS]` was **refuted**: there was no defect, and the
> tooling that reported one has been corrected so it cannot say it again. All four write-ups follow.
>
> ⭐ **THREE of the four sat deferred on a stated blocker that turned out to be false** — "only a
> real mount point can verify it" (a cross-volume junction does), "the deps listing shows a
> breakage" (it shows empty translation units), and "cannot be visually verified in an unattended
> session" (computer-use drove the whole thing, including a hand-corrupted settings file).
> **Re-test a deferral's premise before accepting it**, exactly as you would re-derive a finding's
> premise before fixing it. A deferral reason ages worse than the finding it defers.
> ⚠ `check_audit_register.py` reads **only** audit #5's table, so these are counted nowhere and are
> invisible to the gate. They carry **no severity tier** — the audits assigned those, these were
> found in the field. **Grep the tag** (stable; line numbers drift). Audits #3 and #4 are fully
> closed — #4's ten unmarked rows are its *refuted, do-not-re-raise* table, not open work.
>
> | tag | one-line defect |
> |---|---|
> | `[SCANIDENTITY-2026-08-19]` | Value-scan candidates are re-read across refines by raw address with no re-validation of the owning object's identity (audit #5 AB7, now ✅ as docs-only). The refused `SerialNumber` witness is wrong for a passive observer and §4.3's "witness input bytes" does not apply (the value is expected to change). The only real check is re-reading the UObject class pointer to catch a slot recycled by a *different* class — a behaviour-changing feature with an open product question (AA2: class-wide targeting can be by design) and no unit-test seam. Deferred; needs a maintainer decision + live game with mid-scan object churn. |
> | `[CADENCEBAND-2026-08-22]` | 🟡 **downgraded to low the same day — possibly not worth fixing.** The Live Funcs "periodic timer" classifier excludes per-frame callbacks with a hard `meanPeriodMs > 40.0`, i.e. **it assumes ≥25 FPS**: 0 of 6 flagged at 60 FPS, 4 of 6 at 15 FPS. ⚠ **The only witness is our own harness** — `launch_dumpertest.py` caps DumperTest at 15 FPS by house rule; no real game has been seen hitting it, and the one realistic scenario (profiling a backgrounded game) was **tested and refuted** — DumperTest holds a full 60 FPS while minimised. If ever fixed: not a bigger constant, the band must be relative to the observed frame period, and the *minimum* period is the wrong estimator (8.33 ms at 60 FPS, from a twice-per-frame callback) — the mode is right. |
> ⭐ **`[FORCESTATUSCLIP]` FIXED 2026-08-22** by `0276c05d`, and its row is **deleted** — that
> commit marked the write-up ✅ but left this index row saying OPEN, so the two halves of the
> register disagreed for a few hours. ⚠ The row's own prescription (`TextTrimming` on the
> `TextBlock`) would **not** have worked: a horizontal `StackPanel` gives each child its
> DESIRED width, so nothing constrains it and trimming is inert. The toolbar is a `DockPanel`
> now, with the status line as the fill child.
> ⭐ **`[Y11-OPAQUEDROP]` FIXED 2026-08-23** (build 3319) and its row is **deleted**. The dialog
> validated top-level params and then called `WriteStructParam`, which forwards each sub-field
> straight to `WriteParam` — whose opaque-type guard returns **silently**. So an opaque
> sub-field's typed value was dropped while FIRE still said `ProcessEvent OK`. The guard now
> lives beside the write it protects (`ParamBufferBuilder.TryValidateStructSubFields`) and the
> dialog refuses, naming the member: `ERROR: NewBrush.ImageSize: … cannot be built from a
> textbox …`. ⚠ It also closed a SECOND hole nobody had reported: an out-of-range **integer**
> sub-field silently masked to width — the W6/Y2/Y9/Y15/AE1 family surviving in the one place
> its fix had not been applied.
> ⭐ **`[TREERECLICK]` FIXED 2026-08-23** (build 3322) and its row is **deleted**. The cause was
> plain `ListBox` semantics — Avalonia writes `SelectedItem` only when it CHANGES, so clicking the
> already-highlighted node raised nothing and no walk reached the pipe. The fix is
> `MainWindowViewModel.ShowClassInClassStructAsync`, which **clears the tree highlight before**
> loading; all five cross-tab handoffs route through it. That fixes both halves at once: the tree
> stops claiming P is selected while the panel shows X, and the next click on P becomes a real
> change, so it loads. ⛔ Deliberately NOT a pointer handler on the tree — see the section.
>
> *`[AXAMLGATE-2026-08-19]` was **fixed 2026-08-19** by `a1bdd205` and its row is **deleted** — the
> gate is green again (`uv run python tools/check_axaml_strings.py` → exit 0, 1316 keys defined / 1316
> referenced). Note the correction in that commit: the row above called this pre-existing and a false
> positive, and it was **neither**. The keys did not exist before 2026-08-19 (`git show
> 25af33fd:…/en.axaml | grep -c ValuePrompt` = 0), and the checker was correctly reporting that a
> `StaticResource` key had become invisible to static inspection — the exact property it defends. The
> fix was to make the four call sites select a static key, not to teach the checker the
> interpolation.*
>
> *`[CONTAINERCAP-2026-08-18]` was **fixed 2026-08-19** (client-only badge + status line) and moved to
> `## Pending live-game verification`.*
>
> *`[CLASSTOTAL-2026-08-18]` and `[PIPEBUSY-2026-08-18]` were **fixed 2026-08-19** and moved to
> `## Pending live-game verification`.*
>
> *`[SLOTSYM-2026-08-18]` was **fixed 2026-08-19** and moved to `## Pending live-game verification`.*
>
> *`[AUTOREFRESH-2026-08-19]` was reported from the field and **fixed the same day**; it went straight
> into `## Pending live-game verification`. It never sat in this index. Its sibling finding — that
> Property Search's Preview is a per-search snapshot and the A5 step wrongly implied it self-updates —
> was a **doc defect, not a code defect**, and is corrected in the A5 step itself.*
>
> *`[PROXYLOAD-2026-08-17]` was **part-fixed 2026-08-19** (offline screening + a real load signal —
> both offline halves) and moved to `## Pending live-game verification`.*
>
> *The seventh row — the untagged "SDK header does not compile" — was **fixed 2026-08-19** and has
> moved into the register below as `[SDKHDR-2026-08-18]`, where it is now grep-able like the rest.*
