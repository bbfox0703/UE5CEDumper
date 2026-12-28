# Archived todo units — closed 2026-12-29 (build 3831)

Units lifted **byte-identical** out of [`../todo.md`](../todo.md) on 2026-12-29, when the maintainer asked for the
documents to be tidied. `todo.md` went from **1,457,887 bytes / 11,957 lines** to **988,582 bytes / 8,692 lines**
(pointer blocks included); this file holds the **3,397 moved lines (488,922 bytes)** of **228 units**: 116 sections and
bullets, and 112 table rows.

⛔ **Kept byte-identical on purpose — do not repair anything in here**, including the relative links, which were
written relative to `docs/` and are therefore wrong from this folder. [`README.md`](README.md) says how to read them.

**How these were selected.** The rule of the earlier passes (`todo-closed-2026-10-28-build-3661.md` states it in full),
unit by unit and, in the tables, row by row: the unit announces its own closure; nothing in it says its own work is
still owed; an open item it mentions has its own live row; it is not a pointer stub, a standing warning, policy text or
a decision written nowhere else. The census rows followed the maintainer's rule of 2026-11-20, that a done item leaves
the census; a fixed row whose live check no list named stayed. Six proposers, one per region, and three adversarial
verifiers (workflow `wf_1a413b7b-d78`); the verifiers sent back nine units of this file, and two more were kept after a
last scan for words that say work is left: `[A1-VERDICT-STALEMB]` and `[A4-ASSESS-2026-09-09]`'s first fix-pass table.
`tools/docs_archive/move_units.py` asserted the interleave before writing, and `verify_split.py` rebuilt both files from
git's original afterwards.

**What moved**, by section of `todo.md`:

| from `todo.md` | moved |
|---|---|
| the open-work census `[OPEN-CENSUS-2026-10-28]` | 59 Table A rows and the `[MCP-WRITE-GRANTS-2026-11-14]` bullet |
| `[PIPE-PER-PROCESS-2026-11-06]` | Stages A, B and C |
| `[UI-MCP-AUTOMATION-2026-11-06]`, `[FFRS-2026-10-09]`, `[EXTPR-539-540-2026-10-02]`, `[PATH-SHAPE-2026-09-25]` | the whole sections |
| `[UE410-2026-10-08]` | 11 of its items |
| `[AOBMAKER-EVAL-2026-09-29]` | 8 rows |
| `[COMMENT-INTEGRITY-2026-09-26]`'s rows, `[PROXY-DEPLOY-UX-2026-09-25]`, `[REVIEW7-2026-09-24]`, vendor audits #9 and #7 | 8 rows |
| vendor audit #8 `[VENDOR-UE584-2026-10-26]` | 54 live-check and fix write-ups, 2 rows |
| THE BLANK SWEEP `[BLANK-0601-PLAN-2026-09-10]` | 8 sections, the W1, W3 and W5 fix lists among them |
| THE SECOND BLANK `[BLANK-AUG-PLAN-2026-09-10]` | 11 sections and 35 `[FIXPASS-2026-09-10]` table rows |
| `[D4B-UE4-2026-09-09]`, `[D4B-PADSURVEY-2026-09-09]`, `[D4B-DELEGATEPAD-2026-09-09]` | the whole sections |
| "Next up" and the feature follow-up sections | 21 shipped items |
| the 2026-08-17 rewrite of the 繁中 checklist | the section |

-----


| tag | sev | what goes wrong | recorded at (grep) |
|---|---|---|---|
| 🆕 `[SHUTDOWN-HOLDS-LEFT-WRITTEN]` | INFO | ✅ **FIXED 2026-12-22**, build 3812, with the row below. `UE5_Shutdown` joined the hold workers without restoring what they wrote, so the next enable took the forced value as its base (a 2x speed became 4x). Decided: a shutdown restores. | `Frieren.cpp` ShutdownBody |
| 🆕 `[REENABLE-HOLDS-NO-WORKER-2026-12-22]` | MEDIUM | ✅ **FIXED 2026-12-22**, build 3812 (red `c4bcb683`, `8cc450a8`, `ac2da8ab`; green `4e4b2f59`, `16dabb61`, `122e10ce`; last tests `eacbd940`). Reproduced on build 3810: after `UE5_Shutdown` + `UE5_AutoStart`, and after `UE5_StopPipeServer` + `UE5_StartPipeServer`, five holds stayed listed with their values forced and nothing re-asserting them; after the second pair even a new hold was not re-asserted. Decided: both teardowns put back what the holds wrote and drop them, and a restart starts with none. Reviews `wf_2d10e3f4-a43` (12 items) and `wf_3b9052cd-1fa` (5) fixed; `wf_48439a30-b9b` found nothing that stood. Not put back, and logged: anything while a scan still moves the offsets after 1 s, and a Noclip pawn's collision while the game thread is stalled -- that pawn is left hovering, and the next Fly OFF lands it. Checked by test only: those cases, and a later copy landing a pawn an earlier copy left. | `Routine.h` RestoreContext / MayRestoreAtShutdown; each module's `Shutdown`; `Frieren.cpp` ReleaseWorkerHolds |
| `[REFUSED-FORCE-TAKES-OWNER-2026-12-22]` | LOW | ✅ Fixed 2026-12-23 in build 3819. Wider than filed: a refused change of any of seven kinds of hold made its sender the owner, so the hold went when that client left. Fern keeps the holder on a refusal, and refuses a 32-bit number that does not fit or is a fraction instead of cutting it. Tests: `fern_pipe_test` OWN.10-12, HOLD.13-15, NUM.01-06. | `Fern.cpp` HoldRecorder |
| 🆕 `[LINIE-SEQ-LAST]` | LOW | ✅ **FIXED 2026-11-18** (red `df709f48`, green `c3d28755`; then review `wf_d3c2ec9a-d52`: red `7eab5e8c`, green: the commit that marks this row). Both writers go through one `WriteTraceRecord` (the number last), so the lap test through TraceReturn pins TraceEnter too (a mutant storing the number first fails it); the taken flags OR-ed after a copy or a stack walk go through `MarkTraceRecord` (number withdrawn, bit set, number put back), since a copier that laps the ring from inside SnapWrite had put kTraceSnapTaken on a lap record. NARROWED, not closed: two writers overlapping on one slot can still mix, so the four-thread check counts such records (at most 2). dll_core_test 1647/0 over 8 runs. Review `wf_72c53295-04c` F4 (2026-11-18): `Linie::TraceEnter` / `TraceReturn` stored a record's sequence number FIRST and its payload after, so a writer the ring lapped between those stores finished its payload over the newer record, and `CopyTrace` (which checks only the number) kept that slot -- the newer number with the late writer's function, object and thread. `SnapWrite` / `StackWrite` already store a sentinel first and the number last. Reproduced without threads in dll_core_test: TraceReturn reads the trace clock mid-write, and a test clock that laps an 8-slot ring there leaves a tid-1 record among the lap's tid-2 ones. The `[LINIE-THREADS-FLAKE]` rewrite had assumed every lapped slot is dropped, which held only when the late writer's number landed last. **Fix:** number last, after a compiler barrier, as the parameter rings do. | `dll/src/Linie.cpp` |
| 🆕 `[UI-TEXT-AUDIT-2026-11-18]` | LOW, read from source | ✅ **UT-36 to UT-88 FIXED 2026-11-19** (build 3746): five review rounds of the fixes below (`wf_31921b9d-4a0`, `wf_017295c2-e45`, `wf_c7f1ac00-7e7`, `wf_6b61eb19-451`, `wf_b9bce568-10b`) confirmed 53 more places (18, 14, 9, 10, 7 per round, mostly the same defect one site further out); all fixed, one commit each, text and behaviour red then green. ✅ **FIXED 2026-11-18** (build 3745). 35 places where the UI's text and the program disagreed at build 3743, found while the Wiki was brought up to date (each page checked against the code), all closed: 28 tooltip, message and behaviour rows each red, then green; 5 comment and doc rows in a commit each; the two design questions kept as they are by the maintainer's decision (UT-06 the experimental switch's look; UT-21 Inject connects to a copy already loaded, its comments corrected). Read from source and not run on a game. The register has each row's commits: [audit-2026-11-18-ui-text.md](audit-2026-11-18-ui-text.md). | `ui/UE5DumpUI` |
| 🆕 `[SCAN-LINKER-LOG-2026-11-19]` | INFO, diagnostics | ✅ **DONE 2026-11-19** (build 3770; red `ba56192f`, green `3d8abaad`, log `ab430e68`). `FindAll` logs the main module's linker verdict (`Macht::ClassifyLinker`: Rich header, linker version, VC_FEATURE / POGO debug entries) and the Wine version when `ntdll` exports `wine_get_version`; the GObjects / GNames / GWorld "all patterns failed" warnings name an lld build. `linker_survey.py` judges by the same rules. ✅ Live on DumperTest Shipping (msvc, 14.38, 4 debug entries); the lld and Wine lines are verification-register rows. | `dll/src` |
| 🆕 `[FLY-REPORTS-WISH]` | LOW | ✅ **FIXED 2026-11-02** (red `4fd34553`; green: the commit that marks this row). Dunste's GetStatus reads the pawn's bActorEnableCollision (Solitar::GetActorBool, the GodMode shape) and the fly reply carries it as `collision` (1 on / 0 off / -1 not read); the Fly card says "noclip" only when it reads off, "noclip asked, collision still on" when it reads on, and its readout names the collision. Not changed: the CE mailbox's fly state (a contract change), and `noclip` keeps meaning the request. **Review round 2 (MED), fixed** (red `e52aa9ed`; green: the commit after it): `fly_set` answers before the worker's next tick applies noclip, so its `collision` is always the one from before. Measured on 3672, DumperTest Development: the reply said 1, the pawn read 0 103 ms later. Every Fly ON with noclip therefore said "collision still on". The card now re-reads `fly_get_state` (100 ms steps, about a second at most) until the reading agrees with the request (`FlyText.CollisionAgrees`), after an enable and after a mid-flight noclip toggle. **Checked live on 3672** (the DLL half, `tools/verify/census_pass2_pipe_checks.py`): Shipping and Development both read 1, then 0 with Fly + noclip on, then 1 again. **Checked live on 3673** (the UI half, DumperTest Shipping): Fly ON with noclip settles to "✈ Fly ON (noclip)" and a readout of "collision off"; Fly OFF reads "Ready (MovementMode = 1, collision on)". ~~Original:~~ The Fly card can say "noclip" when collision never went off: the DLL publishes the request, not the result. | "FILED, not forgotten — the Fly report publishes the WISH" |
| 🆕 `[SOLIDE-RELATED-STOPS]` | LOW | ✅ **FIXED 2026-11-02** (red `27c3ce7c`; green: the commit that marks this row). `FindStealthMeter` takes the Related Objects walk's stats, find_stealth_meter carries them as `stops` (one encoder with get_related_objects, `RelatedStopsJson`), and Detect Stealth Meter ends its status, found or not, with "Not every object the player owns was searched, so a meter may have been missed: ..." when the walk stopped short. **Checked live on 3673** (DumperTest Shipping), the found path only: StealthDetection = 0.88 and no clause, since the walk did not stop short there; the clause itself is covered by unit tests alone. ~~Original:~~ Detect Stealth Meter looks at only the player's first 128 owned objects; one beyond that is never found, and nothing says so. | follow-up of `[W4-RELATED-STOPS]`: "Solide's `FindStealthMeter` still ignores" |
| 🆕 `[VENDOR-AUDIT14-2026-12-22]` | LOW | ✅ **closed** (`VND14-A1` fixed in build 3808, checked live on DumperTest58 Shipping). Vendor audit #14 ([audit-2026-12-22-vendor-delta14.md](audit-2026-12-22-vendor-delta14.md)): nothing upstream breaks us; zydis `4dccded` and minhook `6c159f4` stay on HOLD. The one item: a Value Search of type FVector / FRotator skipped `Vector3d`, `Vector_NetQuantize10`, `Vector_NetQuantize100`, `Rotator3d`, `NiagaraPosition` and `DoubleVector`. | the audit |
| 🆕 `[VENDOR-AUDIT13-2026-12-11]` | FIX-med, FIX-low, INFO | ✅ **closed** (Part A in build 3784, Part B in build 3785; `B8` / `B9` recorded only). Vendor audit #13 ([audit-2026-12-11-vendor-delta13.md](audit-2026-12-11-vendor-delta13.md)): UE 5.9.0-release measured on DumperTest59 (Shipping + Development + CE): no new AOB, no code. The EOS overlay picker row ✅ done (build 3783). `VND13-A1` ✅ done (build 3784): ProcessEvent's version-table fallback accepted any readable slot -- on The Outer Worlds 2 it would hook OverrideConfigSection, on Borderlands 4 an ICF-folded `ret` stub that passes the fire-count validator, so invokes report success and do nothing; now `Stark::CheckedVersionTableSlot` refuses a stub and guesses no neighbour. `VND13-A2` ✅ done (build 3784): Silent Hill f's struct head without `FStructBaseChain` (ChildProperties 0x40) is tested, and the two `Grimoire.h` comments say stock. Possible hardening, not a defect: judge the table slot on every candidate vtable (audit #13). Both predicted from RE-UE4SS configs; A1's premise was then measured live on The Outer Worlds 2: the pattern pass finds +0x278, and +0x268 is a `ret 0` stub. Part B (2026-12-11): the flagged configs read against the DLL, controls all correct -- every game works except Kingdom Hearts 3. `VND13-B1` ✅ done: a shifted UObjectBase (KH3) is now refused as such (log, `is_uobject_head_shifted`, a red Pointers banner, no Extra Scan) instead of 'GObjects not found'. `VND13-B2` ✅ done: the no-Guid/Vector fallback reads ElementSize/Flags back instead of deriving them blind. `VND13-B3` ✅ done: that give-up now re-derives Script and measures UField::Next. `VND13-B4` ✅ done: the FProperty UField::Next probe prefers the chain through the class's own functions. `VND13-B5` ✅ done: the three shapes run end to end. `VND13-B6` ✅ done: the three comments. `VND13-B7` ✅ done: the diff tool's version guess keeps to the property model and scores a moved class once. `B8` (latent) and `B9` are recorded only. All of Part B shipped in build 3785. | `dll/src/Frieren.cpp` `dll/src/Grimoire.h` `dll/tests` |
| 🆕 `[VENDOR-AUDIT11-2026-12-01]` | FIX-low, HOLD | ✅ **All closed 2026-12-01.** Vendor audit #11 ([audit-2026-12-01-vendor-delta11.md](audit-2026-12-01-vendor-delta11.md)): UE 5.9.0-preview-2 measured on DumperTest59 (`[UE59-FIXTURE-2026-12-01]`): no new AOB, offsets as on 5.8; `VND11-01` the 5.9 ProcessEvent slot ✅ done (build 3781); `VND11-02` minhook bumped to `1e2fe86` ✅ done (build 3782, `[MH-BUMP-2026-12-01]`). | `dll/src/Grimoire.h` `tools/` |
| 🆕 `[RESCAN-DECOY-REINIT]` | FIX-low | ✅ **DONE 2026-11-20 (build 3775)**, red / green throughout (`e2107194` .. `6eb08999`). Extra Scan on a GObjects that is published but reads no objects, with GNames up (`Genau::PlanRescan`): the sweep never offers the published pointer and collects up to 64 candidates; apply_rescan, under its fence, keeps the largest array whose head resolves names **densely** (`QualifiesAsObjectArray`: 2+ names, at most two non-null head slots read per name) and re-runs the session in UE5_Init's order (`Genau::ReplaceGObjectsAndReprobe`): verdict and FunctionFlags vote reset, Aura on the winner, the pre-ladder version (`g_cachedPreLadderUEVersion`), UFunction::Func / validated layout probes reset, the offsets probe, GEngine, the UEnum names reset (with a generation guarding `s_enumCache`), the ladder, one more epoch retire and the walk-fed latches; then init's GWorld check (now `FrierenInit::CheckAndRecoverGWorld`, also after a fill) and the hint cache. Guards: rescan / set_ue_version_override / UE5_GetVersion's write take the init lock; ProcessEvent detection waits out `Aura::PoolInFlux`; the re-assert workers skip a tick during an init or apply; God Mode's targets are keyed by the family epoch. UI: the offer (DLL 3775+), the section kept with its result, the outcome line. Reviews: design critique `wf_fcf69b22-181` (46 points, folded in), code review `wf_afba7170-b10` (13 LOW, all fixed). 12 mutations caught. **Live on DumperTest Shipping, staged** (`staging/rescan-decoy-reinit.json`, `rescan_decoy_live.py`): the first run kept a sparse heap structure (524,312 "objects", 8 names in 1,009 slots) -- the density rule came from it -- and the re-run replaced the decoy with the real FUObjectArray, 24,530 objects, offsets validated (verification-register.md). | `dll/src/Genau.cpp` `Fern.cpp` `Frieren.cpp` |
| 🆕 `[VENDOR-AUDIT9-2026-11-05]` | FIX ×3, FIX-low, PREPARE, DOC | ✅ **All closed: `[VND9-05]` done 2026-11-19** (build 3772, as audit #10's `VND10-A2` corrected it). `[VND9-04]` ✅ fixed (build 3688), its FString half checked live. ✅ `[VND9-01]` and `[VND9-03]` fixed and checked live (build 3687); `[VND9-02]` fixed (3687, CE check owed); `[VND9-DOC]` ✅. Three pre-existing gaps exposed by the new upstream commits: a live soft pointer drops its sub-path; Pipe FIRE shows a returned string as raw bytes; `ue5_dissect.lua` misses the UE 5.5+ narrow string types. None decodes wrong today. VND9-05 waits for a 5.9 preview. | [audit-2026-11-05-vendor-delta9.md](audit-2026-11-05-vendor-delta9.md) |
| 🆕 `[VND584-03-FLOOR-HIGH-HEAP]` | LOW, read from source + measured in the ASan build | ✅ **FIXED 2026-11-17** (the maintainer asked for it the same day; red `4392014f`, green `22eb1ade`; three review rounds, every finding fixed -- `wf_8fb9838c-132`: red `fce59989` / green `99a814b8`, red `b3abe83b` / green `e4134937`, `5803f12d`, `7c6d898c`; `wf_26ab4e6e-ff7`: `ac951291`, `59fcbfce`; `wf_16792939-c49`: `69ba5b52`; build 3724). `Aura::CountIsHalfAChunkTablePointer`: relaxed A/C and B refuse a count when the 8 bytes under it read as a chunk table -- a heap pointer whose first entry is a heap pointer to a readable chunk -- and the row's own Objects slot does not, so no array a row described before is refused by it; after A/C's refusal the last-resort layout reads Objects at +0x10, where the table is. dll_core_test places a table above 16 TB (VirtualAlloc at 0x1F007FF00000) in every build, and the ASan run no longer SKIPs (1594 checks, 0 failures, at green). Relaxed D's different gap is `[RELAXED-D-PREALLOC-HALF]`. Live: the Outer Worlds 2 ✅ 2026-11-17 on 3724 (relaxed A/C, 122,404 objects, nothing refused); a chunk-counts-first title is not in the corpus (verification-register.md, "The relaxed-row floor above 16 TB (build 3724)"). ~~Decided (maintainer, 2026-11-17): left as it is until a real game reproduces it.~~ ~~Original:~~ The VND584-03 fix (a Mistfall-shaped UE 5.7 FUObjectArray, chunk counts before Objects) rests on `kRelaxedMinObjects = 0x1000` in `Aura.cpp`'s relaxed fallback: relaxed A/C reads Max at +0x10 and Num at +0x14, which on that layout are the low and high dwords of the Objects pointer, and the floor rejects the high dword only while it is below 0x1000, i.e. while the chunk table sits below 16 TB. Measured 2026-11-15: in the AddressSanitizer build the fixture's table sat at high dword 0x1222, and dll_core_test's VND584-03 floor check read 4,642 objects instead of 16,384 (the check now SKIPs, naming this tag, where its premise fails). Real UE 5.x pointers sit that high too (this repo's notes show objects at 0x7FEA44710000, high dword 0x7FEA). Fix: refuse a relaxed row whose Num equals the high dword of the 8 bytes it straddles, or whose +0x10..+0x17 read as one plausible heap pointer; red test first. ⚠ **Re-read 2026-11-17 before implementing: neither test discriminates as written.** On layout A/C, Num@+0x14 IS the high dword of the qword at +0x10 by construction, so the first is true on every A/C row, real or not; and a real A/C's Max/Num pair read as one qword (Num << 32 | Max, e.g. 0x00012345_00020000) sits inside user space, so a range-only heap-pointer test would refuse real arrays. A discriminator must look further -- e.g. follow the qword as a chunk table and require its first entry to read as an FUObjectItem array, as Tier 1's chunk checks do -- and be re-run against the corpus before it ships with a fixture table placed above 16 TB (a VirtualAlloc'd page at a high address). | `[CPP-HARDENING-2026-11-14]` item 3 phase 2 |
| ✅ `[FTEXT-NEIGHBOR-GARBAGE]` | LOW, measured live | **✅ Fixed in build 3825 `[FTEXT-DISPLAYED-2026-12-23]`:** the scan ends at the next object's vtable, and a buffer that starts with a module pointer is no text (`ubel_walk_test` word.text.neighbour). As filed: Found 2026-11-20 by `[LIVEPASS-2026-11-20]` on Star Trek Voyager (UE 506, DLL 3776): of 1,616 FText values walked over the pipe, **10 read pointer bytes as text** -- `WBP_Button_DifficultyMode_C.Headline_Text` = `✨翶`, `STVQsAmusementDefinition.Description` = `苠চǅ`, … (the chars are a heap or vtable pointer read as UTF-16). Dump of one (`ftext_probe`, a scratch script): its ITextData is only 0x60 bytes -- a second object with the SAME vtable starts at +0x60 -- and `ReadFTextString`'s fixed inline window `+0x08..+0x90` read on into that neighbour, where `+0x80` is `{ptr, num=8, max=8}` and its buffer is a vtable pointer. Neither pass finds the field's own string, so the right answer was empty. `[TEXTEMPTY-FIX-2026-09-06]`'s length check (`chars*4 + 8 >= Num-1`, deliberately the weak form) lets a 3-char decode of an 8-unit header through. **Fix options:** stop the inline window at the next object (a second copy of the vtable at an 8-aligned offset is a strong end marker), or reject a decode whose units are mostly private-use / unassigned. Red test: a 0x60-byte ITextData followed by a neighbour whose header points at a pointer reads `""`. | `dll/src/Ubel.cpp` `ReadFTextString` |
| ✅ `[AOB-FIRST-BATCH-2026-12-23]` | perf, reach (same source) | **Done 2026-12-24, build 3825.** GNames on Everspace 2 5.6.1 hung on one pattern in the last batch; `GNAM_ES53_1` no longer names a register, and four rows moved. 67 programs swept, no answer changed. |
| ✅ `[PASS2-ONE-WALK-2026-12-23]` | perf (same source) | **Done 2026-12-24, build 3825.** The other modules are read once for a batch of patterns, not once for each. With the row above, a first scan of Everspace 2 went from 15.7 s to 1.7 s. |
| ✅ `[GUESS-ZERO-RUN-2026-12-23]` | LOW-MED (same source) | **Done 2026-12-24, red then green, build 3825.** Guess? cut a double of 1.0 after zeros in half and showed 1.875. Against the PDB: 241 such rows before, none after, no true float lost. |
| ✅ `[DENKEN-BRANCHES-2026-12-23]` | MED (same source) | **Done 2026-12-24, build 3825.** Native function analysis stopped at the first jump. Of 2,797 native functions, those with a field through `this`: 253 before, 635 after; none lost one. |
| ✅ `[UE4-NAME-LAST-CHUNK-2026-12-23]` | LOW (same source) | **Done 2026-12-24, build 3825.** An off-by-one in the UE4 name table bound. A 2M-name build has 128 chunks, not the 256 the bound assumes; the word there is a count, and a read through it fails. |
| 🆕 `[CEPTR-OBJECTS-2026-11-19]` | MED, read from source and CE's own resolver | ✅ **FIXED 2026-11-19** (red `3d57a4be`; green: the commit that marks this row; ships in the next build). `get_ce_pointer_info` now sends `objects_offset` and builds its chain through `Aura::BuildCeChunkedChain`; `docs/pipe-protocol.md` shows the new shape. Live CE check owed: verification-register.md `[CEPTR-OBJECTS-2026-11-19]`. ~~Original:~~ `get_ce_pointer_info` -- which the MCP tool `read_ce_pointer` forwards as is -- hands Cheat Engine a chain with one dereference too many on every chunked direct-layout array. CE reads `[base]` before it adds the first offset, so N offsets are N reads (CE's `MemoryRecordUnit.pas` `TMemoryRecord.GetRealAddress`; [ce-plugin-api-reference.md](ce-plugin-api-reference.md) `GetAddressFromPointer`). The chain is base = GObjects, offsets `[field, item, chunk*8, 0]`: four reads where the array has three (the chunk table, the chunk, the UObject*). It also never uses the latched row's Objects offset (`s_layout.objectsOffset`: 0x10 UE4-/UE5-Extended, UE5.7-Mistfall and Back4Blood; 0x18 MindsEye, Multiversus and PBZ-Base; 0x28 MindsEye-Extended; 0x08 PBZ), so pushing it as the outermost hop in place of the 0 would still read `[GObjects]` first. **Fix:** base = GObjects + the Objects offset (a new `Aura::GetObjectsOffset`), offsets `[field, item, chunk*8]`, assembled by the pure `Aura::BuildCeChunkedChain`. Tests: `dll_helpers_test` `Test_Aura_CeChunkedChain_ResolvesAsCheatEngineReadsIt` (seven rows and item shapes, CE's algorithm over fake memory with a decoy table in every other qword); `dll_core_test` VND10-A1-01's `CEPTR-OBJECTS` checks (Aura latches each PBZ and stock row on a fake array, then the chain must reach `Aura::GetByIndex`). | `Fern.cpp` `get_ce_pointer_info`, `Aura.h` `BuildCeChunkedChain` |
| ✅ `[WATCH-UNREADABLE-SILENT]` | LOW, read from source | **✅ Fixed 2026-12-23, build 3816:** a watch on a malformed or unreadable address is refused (fern_pipe_test, the watches block). As filed: `CMD_WATCH` answers ok without trying a read, and the thread `Fern::StartWatch` starts publishes only when `Macht::ReadBytesSafe` succeeds, so a watch on an unreadable address (the 0 a malformed `addr` parses to included) polls every interval until unwatch, disconnect or Stop, sends neither an event nor an error, and holds one of the 32 / 64 watch slots. Only rigs use `watch` today. **Fix:** refuse a watch whose first read fails, or send an event marked unreadable. | the Stage C review notes (a machine-local scratch file, deleted once these were filed, 2026-11-20); `Fern::StartWatch`, `Fern::FlushWatchEvents` |
| ✅ `[FERN-COMMENT-DRIFT-PIPECLIENTS]` | LOW (comments only) | **✅ Fixed 2026-12-23**, both. As filed: In `Fern::DispatchCommand` the "pipe_clients: who holds this pipe's connections" banner comment sits above `CMD_GET_HOLDS`, not above `CMD_PIPE_CLIENTS`; and `Fern::Stop`'s "No handler thread is running now" is not true after a drain timeout (harmless: the resets take the locks the stragglers do). **Fix:** move the first, qualify the second. | noticed while triaging the Stage C review notes, 2026-11-20 |
| ✅ `[FERN-REVIEW-REST-2026-12-23]` | LOW-MED | **Done 2026-12-23, red then green (`fern_pipe_test` 994 checks; four C# test classes); in build 3819.** What was left of the review of Fern.cpp's game-reading commands: `walk_world` with a `limit` below 1 counted no actor, and missed a component listed behind 64 other pointers; `search_properties` previewed a Map or Set by its slots, gave no nested field to a `deep` search by type alone, and no `super_name` when the defining class was not the one walked; `walk_datatable_rows` read a two-byte enum as entry 0; one badly typed item failed a whole `walk_instance_batch`; `search_objects`, `find_object`, `walk_world` and `find_path_from_gworld` answered as finished when a shutdown cut them; a snapshot did not say that an object's containers were not read to the end (`arrays_cut`). The UI and the MCP tool text now read `cap_hit`, `candidates_dropped`, `aborted`, `arrays_cut` and `owner_deadline`. | `Fern.cpp`, `Aura.cpp`, `Ubel.cpp`, `DumpService.cs` |
| ✅ `[WALK-UNREAD-SAID-EMPTY-2026-12-23]` | LOW-MED (found by Ubel.cpp's first C++ test of the walk) | **Done 2026-12-23, red then green (`ubel_walk_test`); in build 3819.** The Live Walker showed an answer for memory it had not read: an unreadable object pointer as null, a soft reference as "(none)", a lazy one as a GUID of zeros, a string or text as "(empty)", a sparse delegate as unbound, and an array, map or set whose header was unreadable or implausible as one with 0 elements. Each now says "(... — unreadable at +0xNN, not read)" or "(... — implausible header, not read)", and an element that did not read is `???`. Two more from the same rows: a struct array's members past 1,024 bytes were missing with nothing said, and a UE4 enum array gave no names for the CE drop-down. | `Ubel.cpp` `WalkInstance`, `Macht.h` `ReadTSparseArray` |
| ✅ `[ROW-STRUCT-AS-FLOATS-2026-12-23]` | LOW-MED (found by the same test's tables, previews and whole objects) | **Done 2026-12-23, red then green (`ubel_walk_test`); in build 3819.** (1) A struct in a DataTable row, and the preview of a struct in a property search, were read as a run of floats though the property names its struct: a UE 5 `FVector` of 1.5, -20, 3.25 showed as six numbers, none of them right. Both now read the struct's own members. (2) A table row longer than 4 KB was blank past its first 256 bytes, a row that could not be read was blank with nothing said, and a field with a garbage negative size failed the whole table. (3) A property search showed "null", "(empty)", "(none)" or 0 for a value it could not read; the preview is now empty. (4) A Blueprint struct, an Animation Blueprint class or a DynamicClass opened in the Live Walker listed no field, where a native struct and other Blueprint classes list what they declare. | `Ubel.cpp` `WalkDataTableRows`, `ResolvePropertyPreviews`, `WalkInstance` |
| ✅ `[UPROP-CONTAINER-BLIND-2026-12-23]` | MED-HIGH (found by writing the container-layout cases of `ubel_walk_test`) | **Done 2026-12-23, red then green (`ubel_walk_test`); in build 3819.** On a game before UE 4.25 the four functions that say how a container's elements are laid out answered "unknown" for every one, so each search that steps through a container skipped it without a word: a value inside a `TArray`, `TSet` or `TMap` was never found (Value Search, group scan), Address Lookup could not place an address inside one, and Find References missed objects held in a `TMap`, a `TSet` or an array of weak, soft or lazy pointers. The Live Walker showed the same containers correctly, by its own reading. They now read either property model, and the searches answer the same on both. |
| ✅ `[NAME-NUMBER-DROPPED-2026-12-23]` | MED (found by writing the function cases of `ubel_walk_test`) | **Done 2026-12-23, red then green (`ubel_walk_test`, `dll_core_test`, `dll_helpers_test`); in build 3819.** The engine stores a name such as `Tier_1` as the text `Tier` with a number beside it, and some readers took the text alone. (1) Enumerators: `ETier::Tier_1` and `ETier::Tier_2` both read `ETier::Tier` in the walker, the Cheat Engine drop-down lists, list_enums and the USMAP export. (2) A sparse delegate whose name ends in a number showed no bindings, the function bound to one was named without its number (`CustomEvent_0` as `CustomEvent`), and Find References named the delegate without it. (3) A C++ class with a number was listed without it by search, Instance Finder and Address Lookup, so the name the Live Walker shows did not find its instances. (4) On a build whose names are 4 bytes (`UE_FNAME_OUTLINE_NUMBER`), what follows a name was read as its number. | `Neu.h` `ReadEntryNumber`, `Ubel.cpp` `ParseEnumTable` / `ReadFName`, `Aura.cpp` |
| ✅ `[STOP-HANGS-IN-CANCEL-2026-12-23]` | MED (found by `fern_pipe_test`'s STOP.11, once, under load) | **Done 2026-12-23; in build 3819.** A stop of the pipe server (Cheat Engine's Disable, `UE5_Shutdown`) could hang until some client connected. It cancelled the accept thread's wait with `CancelSynchronousIo`; when that lands while `ConnectNamedPipe` is being issued, the cancel itself waits in the kernel for an I/O that never ends, so asking again every 100 ms, which was there for a cancel that comes too early, never got its turn. The connections' reads were cancelled the same way, with the connection lock held. The pipe is now overlapped, and each thread cancels its own I/O, once it is pending, when a stop event is raised. **Measured under the same load (24 copies at once):** before, 5 of 360 runs hung, one stop in about 2,900; after, none of 96 runs, about 128,000 stops. The hang is a race, so no test is red on the old code every time: STOP.12 and STOP.13 move the stop across the moment, and passed on it once. A stop is also up to 0.2 s quicker. | `Routine.h` `StoppableIo`, `Fern.cpp` `Stop` / `AcceptLoop` / `ReadLine` / `WriteLine` |
| ✅ `[BUILD-CMD-RUNS-CWD-2026-12-23]` | MED (asked by the maintainer, confirmed) | **Done 2026-12-23, red then green (`BuildWrapperTests`, which runs a copy of the file); no build change.** `build.cmd` called from another folder with any argument ran the `build.ps1` of THAT folder, with the execution policy bypassed, and logged there: a plain `shift` moves `%0` along with the arguments, so `%~dp0` became the caller's folder. Without an argument it was right. `shift /1` leaves `%0` alone. `bootstrap.cmd` and `count_cloc.bat` do not shift. |
| ✅ `[TAG-KEPT-ON-WIDE-VARIANT-2026-12-23]` | LOW-MED (found by the layouts block of `genau_scan_test`) | **Done 2026-12-23, red then green; in build 3819.** A game that says it is 5.3 or later but keeps the 16-byte `FFieldVariant` of 4.25-5.2 (the DQ HD-2D forks) was left marked as having 5.3's tagged owner, unless its property names could not be read either; and a re-run kept the mark of the run before it. Reading was right, the pointers it strips having no such bit; but the version ladder takes the mark as proof of 5.3, so a user's override to 5.0 in the same session came out as 5.3. A `FField::Next` measured at +0x20 now clears it, and each run starts without it. |
| ✅ `[GIVEUP-UPROPERTY-MEMBERS-2026-12-23]` | LOW (same block) | **Done 2026-12-23, red then green; in build 3819.** Where neither `Guid` nor `Vector` is found, the run ships the version's own numbers and says so. Those numbers were wrong for: UE 4.11-4.17 (`Offset_Internal`), a stats, case-preserving or enlarged build before 4.25 (every member of `UProperty`, though `UField::Next`, which tells them, had been measured), a case-preserving 4.25-5.2 (where the kinds' own members begin), and 5.8 (`FFieldClass::Name` was never looked for at its new place, so no class was read at all). `DynOff::UPropertyLayoutFor`. |
| ✅ `[SPARSE-COUNT-IS-THE-LIMIT-2026-12-23]` | LOW-MED (found by the sparse rows of `ubel_walk_test`) | **Done 2026-12-23, red then green; in build 3819.** A sparse delegate with more listeners than the Array Limit was shown with the limit as its count ("2 sparse bindings" of 5) and no mark that the list goes on; the plain multicast delegate had it right. It now has the list's own count, so the "..." and the UI's "N of M" badge appear. A listener whose memory did not read was "(unbound)", which says it was read and points nowhere; it is "???" now, as elsewhere. |
| ✅ `[NAME-IN-A-POINTER-HALF-2026-12-23]` | MED but rare (found by a `genau_scan_test` run that failed now and then) | **Done 2026-12-23, red then green; in build 3819.** `FField::Name` is found by looking for the number of the first field's name (`A` or `B` of `Guid`, `X` or `Y` of `Vector`) in 4-byte steps. The upper half of a pointer is as small a number, so a game whose heap happened to lie at such an address had the name measured four bytes early, inside `Next`, and the offsets found from it wrong as well. Halves of readable pointers are now passed over. |
| ✅ `[STATIC-ARRAY-NO-OBJECTS-2026-12-23]` | LOW (the same runs) | **Done 2026-12-23, red then green; in build 3819.** The last resort for `GObjects`, an array kept in the image itself, took any table of things whose number at +0x18 has a clean name; the nodes of an ordinary container have such numbers. What it counts must now also have a class that leads to `Class`. |
| ✅ `[SCAN-NO-FIELD-CLASS-SKIPPED-2026-12-23]` | MED (found while reading Value Search for `aura_search_test`) | **Done 2026-12-23, red then green (`aura_search_test`); in build 3819.** A First Scan skipped every object whose class has no field of the searched type directly in it, before the Deep and the Native-C passes ran. So a value kept only deeper in a container (a `TMap` or `TSet` of structs, an array in an array) was not found with Deep on, and one no property names was not found with Native-C on, unless the class happened to have another field of that type. A snapshot with native members on likewise left out a class that declares no property at all. The count in the status line is now of the classes searched, and says so. |
| ✅ `[SCAN-BOOL-BIT-IN-ELEMENT-2026-12-23]` | MED (the same reading) | **Done 2026-12-23, red then green (`aura_search_test`); in build 3819.** A bool that shares its byte with others (`uint8 bA:1`) was compared as the whole byte when it is a member of a struct in an array, a set or a map: a search for true found every flag of a byte that has any bit set, and a search for false missed a flag that is off next to one that is on. A flag directly in an object, and Next Scan, already read the one bit. |
| ✅ `[RELATED-NEAREST-FIRST-2026-12-23]` | LOW (found reading the Related list for `aura_search_test`) | **Done 2026-12-23, red then green; in build 3819.** The Related list followed the last object found first, so one that is two steps away by one road and three by another could be filed at three, and what it holds was then past the limit and left out. It now takes the nearest first, as its description said. |
| ✅ `[MAP-SIDE-IN-DRILL-2026-12-23]` | LOW (found reading the deep container matches for `aura_search_test`) | **Done 2026-12-23 (`DeepContainerChainTests`: 10 of the new cases fail on the old drill, all pass now); in build 3819.** An address inside a `TMap` was reported without saying whether it is in the key or the value of the pair. Live Walker's walk to it compared the place in the pair with the rows of the value, so for a struct value it selected the wrong field or none, and for a place in a key it opened the value. A path from Value Search written `Stock.Value[2].Count` was not followed at all. The match now carries `map_value_side`, the path shows `.Key`, and a place in a key stops at the pair's row. |
| ✅ `[INHERIT-COUNT-GAME-ONLY-2026-12-23]` | LOW (found reading Property Search for `aura_search_test`) | **Done 2026-12-23, red then green; in build 3819.** With "Game classes only" on, the number of classes that inherit a field an engine class declares was one short, since the engine class itself is not visited. A field one game class inherits read "0", and the Freeze window then did not say that the freeze reaches a subclass. |
| ✅ `[VECTOR-IN-STRUCT-NOT-SCANNED-2026-12-23]` | design (seen by `aura_search_test`; the maintainer chose to search them) | **Done 2026-12-23, red then green (`aura_search_test` values.vector.held and the vector rows); in build 3821.** A First Scan for a Vector or a Rotator looked at a class's own vectors, and at containers and optionals of vectors, and not at a vector inside a struct (`ReplicatedMovement.Location`, `Transform.Translation`), in an array of structs, or further in. It now looks wherever a search for a number does. The Deep walk takes a struct of an accepted name as one value (`WalkLeafLimits::wholeStructs`). One inside a struct optional is looked at since build 3822 (`[OPTIONAL-STRUCT-VALUES-NOT-SCANNED-2026-12-23]`). |
| ✅ `[FIXED-ARRAY-PAST-FIRST-2026-12-23]` | design (maintainer approved 2026-12-23) | **Done 2026-12-23, red then green (`aura_search_test`, `ubel_walk_test`, `fern_pipe_test`, `FixedArrayRowsTests`); in build 3820.** A member of a fixed number of values (`int32 Stats[4]`, `UObject* Slots[4]`) was handled as its first value alone by Value Search, group scans, snapshots, Find References, Locate and Live Walker. Every value is now a place of its own, `Stats[2]` at `Offset + i * Size`. A walk row says how many there are (`fixed_count`) and has a row for each (`fixed_elements`, up to the array limit); in Live Walker the row opens into them, and the exports write them all. A snapshot row carries whether it is an element of a container (`IsArrayElement`): the name no longer tells. |
| ✅ `[OPTIONAL-STRUCT-VALUES-NOT-SCANNED-2026-12-23]` | design (seen by `aura_search_test` containers.of-a-struct; the maintainer chose to search them) | **Done 2026-12-23, red then green (`aura_search_test` held.*); in build 3822.** A value that is a member of a struct optional (`TOptional<FKit>`, its `Count`) was found by no search, and one in its containers only by a Deep search, whose Next Scan kept it after the optional was reset. `ScanForValue`, group scans and snapshots now go into an optional whose trailing bIsSet is set, one inside another too, and a group scan and a snapshot take an optional of a plain number as well. Each value keeps the way to every bIsSet byte above it (`FieldDescriptor::objectFlags`, a `FlagPath` that holds after a buffer moved, and `valueFlags`), and a Next Scan drops it when one is clear. The container list of a class (the Address Finder's too) goes past an optional in an optional. Left out on purpose: an optional with no such byte (its unset state is its own type's). |
| ✅ `[REFS-OPTIONAL-IN-OPTIONAL-2026-12-23]` | low (read in `CollectRefMetaRecursive`) | **Done 2026-12-23, red then green (`aura_search_test` references.in-two-optionals.* and paths.deep.in-two-optionals); in build 3823.** Find References and Find Path did not see an object held in a struct optional that is itself inside a struct optional, nor one in an optional pointer inside a struct optional: the entry carried one flag offset, and a second was refused. Each entry now keeps a list (`setFlags`, as `ContainerCacheEntry` does), and is read only while every one is set. Checked on a running UE 5.8 game (DumperTest58 Shipping and Development, `s6_optionals.py two`): references, the Address Finder, value and group search. Find Path is covered by the tests only. |
| ✅ `[UNREAD-FLAGS-CALLED-2026-12-23]` | MED (a mutation round of Fern.cpp: the refusal was reached by no check) | **Done 2026-12-23, red then green (`fern_pipe_test` INV.34, `ubel_walk_test` call.one.flags); in build 3819.** A background client (the MCP server) may not invoke a network RPC, nor a function whose flags cannot be read, since it could be one. A `FunctionFlags` that did not read stayed 0, and `Ubel::ResolveFunctionInfo` answered as if it had been read, so the call went ahead. `FunctionInfo::flagsRead` now says which it is. The UI's and CE's own calls are as before. In the same round: `set_packed_consts` ignored a `ptr_mask_bits` that is no mask (1.5, `true`) and answered ok; it refuses it now. |
| ✅ `[SET-STRIDE-ALIGN16-2026-12-23]` | LOW-MED (found the same way) | **Done 2026-12-23, red then green (`ubel_walk_test`); in build 3819.** A `TSet` of a struct aligned to 16 bytes (`FVector4`, `FQuat`, `FTransform`) was stepped through at its size + 8: every element after the first was read from the wrong place, in the walker and in the scans that go through sets. The slot is now padded to the element's own alignment, and a set whose struct could not be read is refused, as a map is. | `Ubel.cpp` `GetSetElementStride`, `Macht.h` `ComputeSetElementStride` |
| ✅ `[STATIC-C-ARRAY-FIRST-ELEMENT-2026-12-23]` | LOW (design) | **Done 2026-12-23** with `[FIXED-ARRAY-PAST-FIRST-2026-12-23]`: the same gap, found twice. |
| ✅ `[START-UNDOES-SHUTDOWN-2026-12-22]` | LOW-MED (found by Heiter.cpp's first C++ test) | **✅ Fixed 2026-12-22, build 3814.** A shutdown that landed in one of the start's waits was undone: the start went on, and its first step or its pipe server clears the shutdown flag. Four places: the injected DLL's first second; its watch on a pipe another process serves, up to five minutes; the proxy's half second, and its pipe start, which then wrote FAILED or READY over the state the shutdown had left; and the pipe start's own watch (`WatchForPipeAndClaim`), which claimed the pipe. Both watches are now `Voll::WatchPipe`, which asks after each wait. Also: a pipe start that deferred after that watch had ended said READY with nobody watching; it gets a watch of its own. | `Heiter.cpp`, `Voll.h`, `Frieren.cpp`; heiter_entry_test STOP; the claim watch: frieren_export_test WAIT |
| ✅ `[PROXY-BYHANDLE-PTR-2026-12-22]` | LOW-MED (found by the proxies' first C++ test) | **✅ Fixed 2026-12-22, build 3814.** Our version.dll declared `GetFileVersionInfoByHandle`'s fourth parameter as a DWORD. It is undocumented; the function in this Windows' KernelBase.dll takes a pointer there and writes a DWORD through it, so a caller's pointer was cut to 32 bits: a game that calls it through the proxy would crash. No game that calls it is known. The other 16 exports and the three other proxies forward every argument whole. | `Lugner.cpp`; proxy_forward_test |
| 🆕 `[CEPTR-FAIL-ONCE-2026-11-23]` | ✅ **FIXED 2026-11-23** (test fixtures; no product change) | Once, `dll_core_test`'s CEPTR-OBJECTS checks for the MindsEye-Extended stock shape failed ("Aura reads no object at slot 5", both number sets), in a build where the new SCANSIBLING block's Vector struct had no class and its pool was block-local. Not reproduced in 13 later runs over four builds, those two conditions included, so the trigger is unknown: suspect a read of memory the CEPTR block did not set. A second one, also once: RESCAN's setup check "...and its head names objects only here and there" read 1 resolved name of 1593 (it needs `kMinResolvedNames`), in a build with a Solitar.cpp mutant; the same mutant passed it 3 times after, and the unmutated build 6 times. Both are in `dll_core_test`, both read state other blocks also set. **Cause, measured:** both fixtures were shorter than what the code reads. The CEPTR chunk held 64 items of 24 bytes while Aura's item-layout probes read 200 items up to 32 bytes apart; RESCAN's held 1024 slots while the scorer samples 4096. The reads past them met whatever the heap put next, so MindsEye-Extended's preset item hint (32 bytes, the object at +0x10) was refused in an ordinary build and taken under AddressSanitizer (3 of 3 ASan runs failed). Fixed by whole chunks, MindsEye's own items for that shape, and a check of the item layout each stock shape latched (`dll_core_test` 2024 checks; 3 ordinary runs and the ASan run clean). | this row; `3f3543d3`'s message has the wrong cause; RESCAN's check had a second cause, `[RESCAN-SPARSE-TABLE-2026-11-24]` |
| 🆕 `[LOG-NOISE-CDO-POLL]` | LOW (log noise; read from logs 2026-12-11) · ✅ **FIXED 2026-12-11** (red `19659210`; green: the commit that marks this row; ships in the next build). The instance lookups remember their last answer per caller and question (`PickLogLevel` in `Aura.cpp`): a repeated answer is a DEBUG line, and a new or changed one keeps its level, so the moment a game spawns the object still shows. `dll_core_test`'s Sein stubs can now capture lines with their level. | The UI polls `get_holds` every 2 s, and each poll reads the Debug Camera state: `DbgCam_ReadState` calls `Aura::FindLiveOrDefaultOf` for `CheatManager` and for `DebugCameraController`. On a Shipping title where only their CDOs exist, each call writes a WARN ("-> only its CDO"): PUKEY GODDESS SHOT TRICK's pipe log holds 2,636 of them among its 2,638 warnings in one session (1,318 per class), which buries any real warning. Finding only the CDO is the normal answer to a state read on such a title, so that caller should log it once, or at DEBUG. | test-games.md, PUKEY GODDESS SHOT TRICK's row; `Aura.cpp` "only its CDO" |
| 🆕 `[LOG-NOISE-ALLSCALAR-STRUCT]` | LOW (log noise; read from logs 2026-12-11) · ✅ **FIXED 2026-12-11** (red `12b0aeb9`; green: the commit that marks this row; ships in the next build). The warning now also needs fewer than half the fields to carry a recognised scalar type name (`Grimoire::WALK_RECOGNISED_SCALAR_TYPES`); a fixture class of unresolvable type names still warns. | `WalkInstance` warns "All N fields of '...' typed Scalar ... property type resolution is probably broken" on structs whose fields are all scalar for real: `CollisionResponseContainer` (enum bytes), `RichCurveKey`, `NavAgentSelector` (bit-field bools), `LightmassPrimitiveSettings`. That is 17 warnings on PUKEY GODDESS SHOT TRICK, where the same session resolved object, struct and array properties everywhere else. The check assumes a class with hundreds of fields; when every field carries a recognised scalar type name, resolution is working. Gate the warning on type names it does not recognise, or on class walks only. | test-games.md, PUKEY GODDESS SHOT TRICK's row; `Ubel.cpp` "probably broken" |
| 🆕 `[LOG-NOISE-EMPTY-MAP-SLACK]` | LOW (log noise; read from logs 2026-12-11) · ✅ **FIXED 2026-12-11** (red `25727988`; green: the commit that marks this row; ships in the next build). The warning needs a count above 0; a fixture map counting pairs with no data still warns. | The TMap reader warns "Cannot read map elements" when `count=0` and `Data` is not null. That is an emptied map that kept its allocation (`Reset`, `Empty` with slack), as normal as the count=0 / Data=null case the code already keeps quiet. PUKEY GODDESS SHOT TRICK: `KeysPressedThisTick` (FKey to FKey), count=0 with Data set, 3 times. Warn only when the count is above 0. | test-games.md, PUKEY GODDESS SHOT TRICK's row; `Ubel.cpp` "Cannot read map elements" |
| ✅ `[BOOKMARK-RERESOLVE-HANDLE-ELEMENT]` | LOW (found by review 2026-12-11; older than `[CEXML-HANDLE-HOP]`) | **✅ Done 2026-12-12, build 3794** (red `a945ebf8`, green `1d46bcce`). The re-walk gives a handle crumb its own branch: `ResolveHandleCrumbTarget` takes a single weak pointer's address as before, and for a crumb whose label ends in `[N]` takes element N of the walk's element list -- a weak array, a delegate's invocation list, or the one weak member of a struct element -- checked against the class the crumb reached (bindings are added in the order the game's code runs). A moved binding is found by that class and the label names its new slot; none, two, or a list cut short refuse, and the spine keeps its saved addresses. Still refused: a handle inside a map or set element (the walk lists no members of their struct elements), and -- since build 3795 (red `519e3975`, green `e7a45c33`, found by the build-3794 review) -- a struct element holding a delegate, soft, lazy, multicast, optional or nested-struct member: Locate follows those too, the crumb does not say which member it took, and the walk shows a pointer for a top-level weak member only, so 3794 could land on that visible member's object instead. The crumb stays a handle crumb, so the export still re-roots there, now at the live address. Unit-tested (`BookmarkReresolveHandleTests`, the restart end to end through a stub walk), and checked live on build 3795 (PUKEY GODDESS SHOT TRICK, 2026-12-12): a bookmark saved from Locate on a widget reached through slot [2] of a subsystem's multicast delegate, with every saved address made dead and its label pointed at slot [0], loaded back onto the live widget with the label naming the binding's real slot, and the UI log recorded the re-walk from live GWorld; the same bookmark with a class no binding holds was refused and fell back to its saved addresses ("Bookmark stale"). *Was:* After a game restart, `TryReresolveBookmarkSpineAsync` re-walks a bookmark's spine by field name and offset. A Locate crumb for a weak-array element, a multicast binding or a weak pointer inside a struct element is ONE crumb named after the container field, and the matched container row has no `PtrAddress`, so the re-walk gives up and the whole spine falls back to the saved, stale addresses. The handle mark survives, so the export re-roots at the old session's address. Fix: let the re-walk take the element by the index in the crumb's label (and the struct member for the deep case). | `LiveWalkerViewModel.TryReresolveBookmarkSpineAsync`, `PathStepToBreadcrumbs` |
| ✅ `[LW-OWNED-OBJECTS]` | FIXED build 3789, seen on the game 2026-12-12 (maintainer's ask 2026-12-12): PUKEY, Owned on the GameInstance lists 30 objects, `BCS_PlayerProgressSubsystem_2147482475` among them with its number; the AOT Address sort, Open, Back and the disconnect clear all behave | Live Walker cannot show what an object owns when no reflected field points there. PUKEY GODDESS SHOT TRICK: `Parent` on `BCS_PlayerProgressSubsystem` goes to its Outer, the GameInstance, whose fields never list the subsystem: UE keeps subsystems in `UGameInstance::SubsystemCollection`, a C++ `TMap<UClass*, USubsystem*>` with no UPROPERTY (measured on the game: the map's element buffer at GI+0x108, Num 21; the subsystem is element 7; no slot of the GameInstance points at it directly). Fix: a `find_objects_with_outer` command (`Aura::FindObjectsWithOuter`) and an Owned list in Live Walker, beside Find Refs. | `Aura::FindObjectsWithOuter`, `ObjectListJson.h`, `LiveWalkerViewModel` |
| 🆕 `[LW-SUBSYSTEM-COLLECTION]` | MED (step S of `[HANDLE-HOP-2026-12-12]`; follow-up to `[LW-OWNED-OBJECTS]`) | **Built in build 3792 (f05156c5..b78472c6) and verified live 2026-12-12: all seven steps of verification-register.md `[LW-SUBSYSTEM-COLLECTION]` (PUKEY, and the UE 4.27 / 5.4 / 5.8 fixtures against a pre-S control DLL). The element index held across three PUKEY sessions, so `[LW-SUBSYSTEM-INDEX-GUARD]` is not opened. Its fixture regression is `[FIXTURE-SUBSYSTEM-CHAIN]`.** Treat a subsystem collection as a path edge, so Locate and Live Walker reach a subsystem by raw pointers and Copy CE XML exports a chain from GWorld with no re-root. **Why it comes first (measured on PUKEY GODDESS SHOT TRICK, 2026-12-12, read-only):** every reflected reference to `BCS_MainGameSubsystem` is a delegate handle (`OnUpdatedAlcohol`, `OnDrinked`, ...), and so is every path to the bartender, even at depth 10 with deep search; the screen's glass strengths (`DrinkDeck` -> `BP_Drink_C.DrinkData` -> `Alcohol`), the bartender's drunk value and the held cards (`BCS_PlayerProgressSubsystem.CurrentSkillItems`) all hang off two subsystems. Only their collections hold them by a raw pointer: the World's at World+0x9F0 (num 41, MainGame element 38) and the GameInstance's at GI+0x108 (num 21, PlayerProgress element 7); each map sits 8 bytes after its collection's vtable, elements are `{UClass*, USubsystem*, hashNext, hashIdx}` (0x18), no holes. `[[GWorld]+0x9F0]+0x398` is a chain CE follows today. **Find it by shape, never by offset:** for a live subsystem X with Outer O, the collection is the TSparseArray in O whose element is `{X's class, X}`; that one match proves the offset, and every other element is checked the same way (value's class == key, value's Outer == O). ⚠ Open before the export trusts the element index: does it stay the same across a game restart (the order subsystems are created)? Measure that first; if not, the export needs a class guard. | `Aura` graph edges (`EnumerateOutgoingObjectPtrs`), `GraphPath.h`, `Ubel` walk, `CeXmlExportService`, `FSubsystemCollectionBase` (UE `SubsystemCollection.h`) |
| ✅ `[FIXTURE-SUBSYSTEM-CHAIN]` | MED (step S2 of `[HANDLE-HOP-2026-12-12]`; regression for `[LW-SUBSYSTEM-COLLECTION]`, test data for B) | **✅ Done 2026-12-12 (5c37f6ad..9a4aef7a).** `tools/ue-sample/subsystem-chain-fixture/` (installed with its `install.py`) is packaged into the UE 4.27, 5.4 and 5.8 Shipping fixtures; `tools/verify/subsystem_chain_fixture.py --exe <game exe>` PASSES on all three, two game starts each, DLL 3792: every object at its expected step shape, every chain from the GWorld static landing on its object with the right marker and values (World ledger 6/72, status 5/50, GI ledger 2/31), the element index unchanged across the restart (4.27: World 0 / GI 0; 5.4: 11 / 1; 5.8: 13 / 1). **Control:** the same rig with a DLL built from the pre-S sources FAILS 7 of 7 on 5.4 and 4.27, and shows the commercial game's shape -- the world subsystem only through `GameState > Children > Status > OnStatusChanged{handle}`, the GI subsystem `not_reachable`. An adversarial review before packaging (3 reviewers, 3 verifiers) found the 4.27 compile break, the component's CDO template twin and a handle-back nothing could reach; all fixed before the runs. *Was:* Move PUKEY's shape into the fixtures so S and B are checked without a commercial game. On the UE 4.27, 5.4 and 5.8 fixtures (`UE427_3rdPerson`, `DumperTest`, `DumperTest58`): a game world subsystem owning a plain `UObject` that nothing else holds by a raw pointer, with fixed known values (the bartender's DrinkerStatus); a delegate bound on it from an actor, so a handle path also exists (B's input); a `UGameInstanceSubsystem` holding the same kind of object (the GI+0x108 case). A committed rig, paths as arguments: launch, scan, Locate, assert the step shapes, follow the chain from the GWorld static and read the known values, restart, assert the index held. Already true without it (measured 2026-12-12): each fixture's existing world subsystem and the actor it spawns resolve through the collection. | `tools/ue-sample/` (the mirrors, `repackage.py`), `tools/verify/` |
| ✅ `[LOCATE-PREFER-RAW-PATH]` | LOW (follow-up to `[CEXML-HANDLE-HOP]`; design) | **✅ Done 2026-12-12, build 3793** (red `85b16352`, green `bd148090`). `Aura::BfsPreferRawObjectPath`: when the shortest path holds a handle hop, a second BFS over raw edges only (the handle edge dropped before the visited check), on the same deadline; its path replaces the handle path, and the handle path stays when it finds none. The level-recovery tail uses it too. Reply keys `raw_pass` / `skipped_handle_hops`; the Live Walker status notes a replacement, or a raw pass cut short. **Live, a DLL built from `bd148090` (build 3793's DLL source) on the 4.27 / 5.4 / 5.8 Shipping fixtures, two starts each:** `subsystem_chain_fixture.py` (now `--deep-expect raw` by default) PASSES; DeepLedger is `(SubsystemCollection)[n] > Holder > Status > DeepLedger`, and its CE chain from GWorld reads marker 0x5CF10002, 11/99 (5.4 `[0x840, 0x110, 0x38, 0x290, 0xC0, 0x0]`). The raw pass ran for that target only, 7-13 ms. **On PUKEY GODDESS SHOT TRICK (DLL 3793 via the dxgi proxy, drinking-contest screen, 45,564 objects), 2026-12-12:** Locate over 1,097 live objects (up to 2 per class, no templates). Depth 5: the raw pass ran on 31 (15 replaced, 16 kept the handle path: no raw route within the depth), at most 8 ms; Locate without it, median 6 ms. Depth 10 + Deep: it ran on 78 (39 / 39), at most 18 ms, median 9 ms. Every replaced path's CE chain, followed from the GWorld static, lands on its object: 18 of 18 at depth 5, 45 of 45 at depth 10 (TArray-of-object steps at stride 8, as the UI takes them). The bartender, the player and their DrinkerStatus are raw through the subsystem collection since S, so B never runs for them. A worst case on a game with millions of reachable objects is still unmeasured; it is bounded by the shared 20 s deadline and keeps the handle path. *Was:* **Its test is `subsystem_chain_fixture.py --deep-expect raw` on the fixtures (2026-12-12).** The fixture's DeepLedger has a 2-step handle path (`(SubsystemCollection)[n] > OnPing{handle}`) and a 4-step raw one (`... > Holder > Status > DeepLedger`). Measured: S's collection edge is what makes the handle path win -- without it the raw route through `GameState > Children > Status > DeepLedger` was the answer -- so the default flips to `raw` with this change. The re-root above trades restart-stability for a correct table. Often a second, slightly longer path exists that uses raw pointers only (measured 2026-12-12: NOT on PUKEY -- the bartender has no raw reflected path even at depth 10, so S comes first there; B is the general fix for games that have one). Step B of `[HANDLE-HOP-2026-12-12]`. Design settled by the 2026-12-12 design workflow: full pass first, and a second, raw-only pass only when the found path has an unchainable hop, sharing the same deadline and never turning a found path into a failure; the raw-only filter goes BEFORE the visited check; optional pipe keys say which path was skipped. Not a 0-1 BFS, not a path picker. Have Locate search raw edges first and fall back to handle edges only when no raw path exists, or rank paths by handle count; then the export needs no re-root. No Lua. | `Aura::FindObjectGraphPath`, `GraphPath.h` |
| ✅ `[CE-SYMBOL-DONOTSAVE]` | LOW (found by the 2026-12-12 design workflow; read from CE source) | **✅ Done 2026-12-12, build 3794** (red `a68df650`, green `37496117`). `CeLuaHygiene.RegisterSessionSymbol` emits `registerSymbol(name, addr, true)`; the AdjustedSymbol, PointerQuery, standalone trainer, Copy CE XML AOB record and GWorld-walk AA script generators and the slot-symbol emitter call it, and `CeSessionSymbolDoNotSaveTests` checks every `registerSymbol` each one emits. The AdjustedSymbol script run on CE's Lua VM sees `donotsave = true`. Checked in CE 7.7 on build 3795 (PUKEY GODDESS SHOT TRICK, 2026-12-12): the Live Walker GWorld record from Copy CE XML, ticked, resolves its symbol to the GWorld slot, and CE's own symbol list (`enumRegisteredSymbols`) marks it `donotsave = true` while a two-argument control symbol has no such mark; a table saved with the record ticked has an empty `<UserdefinedSymbols>`. That file check does not discriminate on this CE build: the control symbol was not written by Lua `saveTable` either, although CE's source writes every symbol without the mark, so the flag is the evidence, not the file. The AA `registersymbol` directive (AOBMaker's scripts, `GenerateRegisterSymbolXml`) was never saved. *Was:* Every symbol our CE Lua registers is saved into the user's .CT: `registerSymbol` keeps a symbol out of the table's `UserdefinedSymbols` only when its third argument is true (CE `LuaHandler.pas` registerSymbol, `OpenSave.pas` save loop), and no generator passes it. After a restart, CE loads the old session's absolute address under the symbol, so a child record reads stale memory instead of `??` until the parent is ticked again. **Fix:** pass `true` wherever the address is per-session, through the `CeLuaHygiene` emitter, red/green. | `CeLuaHygiene` (slot symbol register), `CeXmlExportService` (GWorld walk, AOB and leaf symbols), `AdjustedSymbolScriptGenerator` |
- ✅ `[MCP-WRITE-GRANTS-2026-11-14]` **BUILT (builds 3714-3718)**: a grant per kind of risk or per target instead of a
  prompt on every MCP write (Stage D3: Phases 1, 1b and 2); Phase 3, the "AI sessions" card, not for now (maintainer,
  2026-11-17): [mcp-write-approval-eval.md](mcp-write-approval-eval.md).
### Stage A — a pipe name per game process ✅ build 3695

Built as planned below, with these differences, found while building it:

- **A connect by pid is dialled even when another game serves the legacy pipe.** That pipe may be another game's.
  Only when the named game's own pipe never comes does the error name the legacy pipe as the likely reason. The
  no-pid Connect still refuses the legacy pipe alone, with the message and no list.
- **Connecting to another game while connected switches to it** (disconnect first).
- **The self-check after Fern's first create:** `GetNamedPipeServerProcessId` on a SERVER handle names the
  name's first creator, and a successful create reports `ERROR_ALREADY_EXISTS` on a taken name (measured
  2026-11-10). Another process that created the name first gets no server beside it. Instances already in this
  process are served, with a WARN.
- **The deferring watchers ask with `WaitNamedPipeW`**, which does not connect: opening the pipe to ask connected to
  the serving copy twice a second. A restart with this copy's own straggler connections is not deferred.
- **The competing-dumper-host banner was retired**: its premise, the shared name, is gone.
- **CE: no change in behaviour.** Only the text naming the pipe, and the INIT_FAILED reasons, changed.

The plan as written:

- **Name:** `UE5DumpBfx_<pid>`. The new DLL serves no legacy name. The new UI does not serve the old: a protocol break
  by decision.
- **UI Connect** lists `\\.\pipe\` for `UE5DumpBfx_*`, and also looks for the legacy `UE5DumpBfx`:
  - exactly one new-format pipe: connect at once (today's behaviour);
  - several, or new and legacy together: a connection list showing each game's EXE image name and, when it can be
    read, its main window title. A legacy entry is shown with a warning and cannot be connected to;
  - **only the legacy pipe:** no list and no connect. Show a refusal with an explanation: the game runs an old
    UE5Dumper DLL (typically a proxy that was never refreshed), so refresh the proxy or re-inject. Not shown inside the
    list, and the list is not opened just to show it;
  - a game injected from the UI: connect to that pid directly;
  - after connecting, `get_pointers`' pid confirms the target.
- **Tools** (`tools/verify`, `pipe_client.py` and its users):
  - one pipe: use it;
  - several: use the first, print them all, and warn;
  - `--pid` chooses one. A rig that deliberately drives two games (DumperTest beside DumperTest58) takes two.
- **No stale entries (measured 2026-11-06).** A named pipe leaves `\\.\pipe\` the moment its server process dies,
  a killed one included, even while a client still holds its handle. A listed `UE5DumpBfx_<pid>` is always a live
  server, so a reused pid cannot mislead the list.
- **A second copy in the same process** (a stale proxy plus a fresh injection) has the same pid, so the same name.
  - The startup probes must read 231 as "a server exists".
  - Add a self-check after Fern's first create: `GetNamedPipeServerProcessId` on its own handle must be this process.
  - Not `FILE_FLAG_FIRST_PIPE_INSTANCE`: it refuses a legitimate restart while the server's own straggler instances
    still live.
- **Where the name is hard-coded:**
  - `Grimoire::PIPE_NAME`;
  - the UI's `Constants.PipeName` / `PipeClient`;
  - `tools/verify/pipe_client.py`, which every rig imports;
  - the `PIPE_REJECT_REMOTE_CLIENTS` pin;
  - the docs, about 40 files that mention the name.

  AOBMaker has none. Size M–L.
- **CE: no change.** The Mimic mailbox is an exported variable inside the game process (`g_invokeMailbox`), so it is
  already per process.

### Stage B — more slots: `kMaxPipeInstances` 3 → 6 ✅ build 3696

Built as planned below (dev-log 3696). How it came out:

- **The worker budget** (`Aura::WorkerBudget`) holds what one walk alone spawns beyond its own thread
  (`ScanThreadCount() - 1`). A walk takes what is free when it starts and never waits; a walk that finds it spent runs
  on its own thread. A lease does not grow when another walk returns its workers (the chunks are fixed at the start),
  and a walk starved that way can reach its deadline sooner: the review weighed it and kept it, since a cut walk still
  reports `deadline_hit`. Measured on DumperTest, 3 clients x 160 walks: +16 threads and 1.4 s, against +48 and 8.7 s
  on build 3695.
- **The limit in force is read from the handle** (`GetNamedPipeInfo`): a name an older copy created keeps its lower
  limit (measured 2026-11-10), and the log says which.
- **"Clients handle 231":** the UI lists again when a connect times out, and says either that every connection is
  taken (or the game is not responding) or that the pipe is gone. `pipe_client.py` asks `WaitNamedPipeW`, because
  Python's `open()` reports a full pipe as EINVAL.

The plan as written:

- **Why 6:** the UI's 2 lanes, a rig, MCP, and 2 more for a two-lane UI reconnect whose old instances are still
  unwinding. Each instance is closed by its own thread after its command returns.
  - The listener is itself an instance, so n is the maximum number of simultaneous clients.
  - Windows accepts 1..254 (measured).
  - One instance costs a thread and 2 × 64 KB of buffers.
- **No data race blocks it.** multipipe-eval.md §4's class-cache race is gone. Aura's `s_classContainerCache` /
  `s_classRefCache` take their mutex on every access and are never erased. `Ubel::WalkClassEx` publishes with
  `try_emplace`.
- **Must land with it: a process-wide scan-worker budget** in Aura's `ParallelGObjectsScan`.
  - Each heavy scan spawns min(16, cores − 2) workers, with no limit across connections: 16 on a 32-core PC. k heavy
    scans at once therefore put 16k threads in the game.
  - multipipe-eval §8.2's "cores − 2 headroom" holds for one scan only.
  - The maintainer chose the budget over a one-heavy-command gate. It needs no DLL-side list of heavy commands, which
    exists only as the UI's `BulkCommands` and would drift.
- **Also with it:**
  - a `static_assert` keeping the cap in 1..254, and the effective cap in the log (`GetNamedPipeInfo`);
  - `pipebusy_capacity.py` derives n instead of `range(3)`;
  - clients handle 231, because a game with an older proxy keeps cap 3 until refreshed.
- **Retire** handover §4's "never run `pipe_client.py` while the UI is connected" here.

### Stage C — before any long-lived client (MCP), at any n ✅ build 3698

Built (dev-log 3698), with the maintainer's choices of 2026-11-10: a walk's threads follow the CPU (performance
cores less 2); no client is disconnected for idling, but who holds the pipe can be seen; the watch thread does no pipe
I/O; a second `trigger_scan` / `rescan` is answered "in progress", not an error. How it came out:

- **Threads per walk** (`Aura::ThreadsForCpu`): the physical cores of the highest efficiency class less 2, in 1..16
  and under logical processors less 2 (2-way SMT assumed without a topology). This 16C32T PC: 16 before, 14 now.
- **Who holds the pipe:** `pipe_clients` (106 commands), and the holders on the at-capacity log line, which the UI's
  full-pipe message and `pipe_client.py`'s error read.
- **Owner-scoped teardown:** an owner is a client PROCESS (the UI's two lanes are one) or CE's record. See-through
  goes off with the last claim, the LiveFuncs recording with the process that started it; an explicit OFF still
  turns it off for everyone. Only caches and diagnostics wait for the last client. Stop's drain waits for teardowns.
- **Scan sessions per connection** (another connection's id names nothing; owner-scoped idle sweep; 8 per kind per
  connection; dropped on disconnect).
- **Watches per connection; the watch thread does no pipe I/O** (`Kanne.h`): the handler sends the latest sample
  after each command, with `samples`. A stop is one wake: a 10-minute watch unwatches in about 1 ms (measured).
- **`trigger_scan` / `rescan`** run as one `Routine::SingleFlightJob` each: a claim nobody can share, a cancel token
  of their own (another client's death no longer cancels them; Stop does), `in_progress` for a second asker.
- **Flamme** changes its cache under a named lock in one read-modify-write; `persisted` reports the write.
- **The adversarial review** (5 lenses, every finding refuted or confirmed by a second agent): 23 LOW confirmed, all
  fixed, among them an exception-safe teardown count, one-snapshot status replies and a watch slot taken before its
  thread.

The plan as written:

An MCP client in a spare slot (one of 6 since Stage B) triggers every item:

- **Teardown on the last disconnect** (Fern's `last` block: `Radar` DropAll, `Linie::Reset`, see-through off, the name
  cache) runs unlocked while new clients are being accepted. It also ends what other owners turned on: **closing the
  UI turns off see-through that CE switched on** (Mimic `CMD_SEETHROUGH`), a bug today. Make teardown owner-scoped,
  with CE counted as an owner.
- **Radar sessions** have global ids and no owner, and a second client's activity defeats their idle expiry. Own them
  per connection and drop them when that connection leaves.
- **`watch`** is keyed by address across all connections, so one client can stop another's watch. Replacing a watch
  has a narrow use-after-free window: `StopWatch` unlocks, then the slot is re-locked and assigned. Key watches per
  connection, replace under one lock, and bound the watch joins: a client that stops reading wedges them today.
- `trigger_scan` / `rescan`: check-then-set becomes a compare-and-swap, and `completed` becomes atomic.
- `RunScan` / `RunRescan`: an owning cancel token.
- **Idle and squatting:** a hung client holds its slot forever, and any local process can fill every slot (Everyone
  may read the pipe, and any open takes an instance). This needs a policy before a slot count is relied on.
- **Small:** Flamme rewrites its per-game JSON unlocked, so it needs one mutex.

## 🧭 Idea 2026-11-06 — let an AI or a script drive the UI through a named pipe + MCP `[UI-MCP-AUTOMATION-2026-11-06]`

**Status: built as `[PIPE-PER-PROCESS-2026-11-06]` Stage D (builds 3701-3719).** The route chosen there
(direct to the DLL pipe, `UE5DumpUI.exe --mcp`) replaces the sketch below, which is kept as the idea's record. It was
an idea until then (maintainer, 2026-11-06: "先記進 todo，之後再說").

**The maintainer's sketch.** Reverse-engineering and automation features should be reachable without clicking. The
DLL stays simple.

1. The UI (and the DLL only if needed) opens a named-pipe server, limited to the current user on this machine.
2. A light MCP server: stdio towards the AI, a named-pipe client towards the UI.
3. Another machine reaches it through SSH + stdio, which MCP clients can launch.

**First assessment, from a quick scan with no agents:**

- **The DLL already is a pipe server** (`\\.\pipe\UE5DumpBfx`, 105 commands), and `tools/verify/pipe_client.py`
  drives it with no UI. Most reverse-engineering primitives live there: find objects, walk, read / write memory,
  invoke, value scan. An MCP wrapper over that pipe needs no DLL or UI change.
- **UI-only work lives in the C# services:** CT / CE XML / CSX exports, the script generators, the scoring tables,
  snapshots / Dump Explorer, the AOBMaker bridge, proxy deploy. Only these need a UI-side server.
- **Suggested order:**
  - P0: an MCP wrapper over the DLL pipe. Read-only tools first; writes and invokes as separate tools, so the client
    asks before each. Page or truncate large results.
  - P1: a UI-side server, command-shaped ("export the CT for class X"), not screen-shaped, added only as uses appear.
  - Not full UI automation. Every screen action drags in view-model state and the UI thread, and the API would follow
    every UI change. Avalonia's Windows UI Automation support already lets computer-use drive the screens.
- **Security:** reject remote clients (`PIPE_REJECT_REMOTE_CLIENTS`) in addition to a current-user ACL. A user ACL
  alone still lets the same account connect from another machine over SMB. The DLL's own pipe rejects remote clients
  since build 3694. It keeps the default security by decision: `[PIPE-REJECT-REMOTE]` measured that a "this user"
  DACL adds nothing against SMB clients and would let a non-elevated process into an elevated game. A UI-side
  server would face the same choice.
- **SSH:** the wrapper runs on the target machine and talks to the local pipe, so the pipe never faces the network.
  Needs Windows OpenSSH Server. *Measured 2026-11-11* (verification-register.md `[PIPE-PER-PROCESS-2026-11-06]` item
  18): a server started over SSH works against a normal and an elevated game alike, since an administrator's SSH
  session runs at High integrity; a non-elevated client is refused an elevated game's pipe by UAC.
- ✅ **`[UI-CONNECT-ELEVATED-GAME]` fixed in build 3709, as `[UI-ELEVATED-ACCESS-DENIED]`** (the same defect, found
  first from the MCP side). The UI names an elevated game; its inject picker cannot list one for a UI that is not
  elevated (measured: the main-module read it needs is refused, Win32 5), so the inject-then-connect flow this row
  feared cannot start, and the tooltip and guides now say to start the UI as administrator.
- **Pipe slots: settled by `[PIPE-PER-PROCESS-2026-11-06]` Stage B (build 3696): 6 clients.** It was 3, and in
  practice the third was what `tools/verify/*.py` rigs took during development (the maintainer), so with the UI
  connected and a rig running nothing was left for MCP. Stage C still hardens the pipe for a long-lived client.
  - *Corrected 2026-11-06:* this bullet first cited `[PIPEBUSY-2026-08-18]` for "what the cap protects". That was
    wrong: the tag is a fixed logging bug, not a reason for 3.
  - Routing MCP through the UI as a broker remains an option. It keeps the UI's views in step with what the AI
    changes; a direct client writes memory the UI does not know about.

## 🐞 Maintainer report 2026-10-09 — FINAL FANTASY RESONANCE DEMO's logs `[FFRS-2026-10-09]`

The maintainer added FINAL FANTASY RESONANCE DEMO's logs (build 3646 through the dxgi.dll proxy; docs/test-games.md
has its row). Scan, walk, Live Funcs, Call Trace with parameters and stacks, and the ASM jump all worked. Two
findings, with one cause: the exe has a protector's shape (scrambled section names, a 294 MB writable and executable
section, no ASLR), as Elliot's and P3R's do -- the only three of the 37 UE exes on this machine without ASLR
(measured 2026-10-09 from their PE headers; every other title and fixture has it).

- ✅ `[VER-MARKERS-PAST-504]` **BUILT 2026-10-14, build 3647; LIVE PASS 2026-10-14** (MED; closure and the live results below the row): a title whose PE version is stripped and whose exe holds no `++UE5+Release-`
  string is reported as **504** at most: the runtime marker ladder (tagged FFieldVariant → 503, the
  `SetGravityDirection` UFUNCTION → 504, `DynOff::CmcMarkerVersion`) has no rung past 5.4. FFRS reads 504 and is
  most likely **5.6**; so is Elliot, recorded as 5.4. Evidence, measured 2026-10-09 on every UE title installed here:
  each exe's own PE product version against the files it ships (the IoStore `global.utoc` version byte, then the file
  versions of `D3D12Core.dll`, `tbb12.dll` and NNE's `onnxruntime.dll`):
  - 5.4 (The Outer Worlds 2, 5.4.4): utoc 6, D3D12Core 1.611.2, tbb12 without a version resource.
  - 5.5 (Manor Lords, 5.5.4): D3D12Core 1.614.0, no tbb12, onnxruntime 1.17.24.
  - 5.6 (EVERSPACE 2, Lushfoil, Satisfactory at 5.6.1; Star Trek Voyager at 5.6.0; DumperTest56): utoc 8,
    D3D12Core 1.614.0, tbb12 2021.13.0, onnxruntime 1.20.24.
  - 5.7 (Solarpunk 5.7.1, Titan Quest II 5.7.4): utoc 8, D3D12Core 1.616.1, tbb12 2021.13.0.
  - 5.8 (Ski-E-O 5.8.2, Unknown Operations 5.8.3, DumperTest58): utoc 8, D3D12Core 1.618.5, tbb12 2022.3.0.
  - FFRS and Elliot: utoc 8, D3D12Core 1.614.0, tbb12 2021.13.0, onnxruntime 1.20.24 -- the 5.6 set exactly. FFRS
    reads `UEnum::Names` as the legacy TArray, which caps it at 5.6 (FNameData is 5.7+, `Neu.h`).

  Effect in this run: none seen -- parameters, functions, enums and soft pointers are measured, not versioned; but
  anything still keyed on the version reads 5.4's rules on these titles. Fix: (a) rungs past 5.4 from structural
  facts measured on our PDB-bearing fixtures (5.6 and 5.8 exist; 5.5 and 5.7 do not); or (b) a low-confidence
  signal, below the PE and the build string, from the file versions of the engine modules the game has loaded
  (`D3D12Core.dll`, `tbb12.dll`) -- one-to-one with 5.4 / 5.5-5.6 / 5.7 / 5.8 above; a licensee can ship its own
  Agility SDK, so it should only raise a marker-ladder result. Then correct Elliot's row in test-games.md. Effort
  **M**.
  ✅ **Built 2026-10-14** (red `c54374d6` / green `7e66cca8`, red `e9450b81` / green `292f1be0`, red `08b3ee04` /
  green `0f2d67f6`, pins `cd7b5ce9`, rig `10746aca`, docs `1c956d48`; review fixes `4c47cb38`, `b17fced3`, `5bc9732c`,
  red `a2954fe4` / green `514c75b2`, red `65d1b651` / green `79f636e8`, red `8f37f0c5` / green `d99c4f04`, docs
  `121195c8`, `ff65c039`; 20 mutants killed): two raise-only rungs in `DynOff::ApplyVersionLadder`, FProperty mode,
  after the CMC rung and before 507 / 508. **505** (label 500-504): a clear majority (at least 5, and three quarters)
  of sampled native enums hold their outermost package's FName at UEnum::Names+0x14 (5.5 / 5.6 move EnumPackage there
  from +0x20; FNameData's 5.7+ layout is skipped). **506** (label 500-505): a clear majority of sampled classes, script
  structs and functions read PropertyDataAvailable (1) at PropertiesSize+6 -- 5.6 split MinAlignment into int16 +
  `std::atomic<uint16> StructStateFlags`, which `UStruct::Link` sets. Measured on the four Shipping fixtures' PDBs
  (5.1 / 5.4 old layouts; 5.6 new; 5.8 FNameData + new) and the UE 5.4 / 5.6 / 5.7 / 5.8 headers; 5.5 from RE-UE4SS's
  template only (no 5.5 binary here). The probes live in Grimoire.h (driven by dll_helpers_test), the glue in
  Frieren.cpp / Fern.cpp is pinned by C# source tests; init, Auto over an override and, new, a first offsets probe in
  apply_rescan all climb the same ladder. The early `DetectUEnumNames(latchFailure=false)` never latches a miss. Effect
  of the 506 label, every version gate checked: only the ProcessEvent fallback slot moves (0x268 -> 0x260, what FFRS
  and Elliot measured by pattern). Cost, unmeasured: a 5.0-5.4 label pays the early enum detection and bounded first-N
  walks at each init. On dev: dll_core_test 1239 checks, 0 failure(s); dll_helpers_test Pass 3363, Fail 0; C# 6525
  (6524 passed, 1 skipped); 35 gates. **Live checks owed:** DumperTest (5.4) and DumperTest51 stay 504 / 501 with the
  probes reading the old layouts; DumperTest56 seeded to 504 climbs 504 -> 505 -> 506; `a4_raise_ladder.py` on
  DumperTest58 (504 -> 506 -> 507 -> 508); Manor Lords (5.5.4) seeded to 504 reaches 505 and NOT 506; FFRS and Elliot
  through their proxies climb to 506 and badge UE 5.6 -- then correct their docs/test-games.md rows.
  ✅ **Live, build 3647, 2026-10-14 -- every check PASS** (pipe and logs; the UI badge was not looked at): the
  probes read 31 enums / 46 structs everywhere. DumperTest51 (5.1) and DumperTest (5.4): +0x14 on 0, +0x20 on 31,
  flags on 0 -- 501 / 504 kept. Manor Lords (5.5.4, current build, seeded 504): 505 on 31 of 31, flags on 0, stayed
  505 -- the 5.5 layout, template-only until now, measured on a real 5.5 binary. DumperTest56 Shipping (seeded 504):
  505, then 506 on 46 of 46, no 507 / 508. DumperTest58 Shipping (seeded 504): the enum probe skipped on FNameData,
  506 on 46 of 46, then 507 and 508. FFRS (cached 504) and Elliot (427 -> 503 -> 504): 505 -> 506, 53,036 and
  84,990 objects; test-games.md and both READMEs corrected. The A4 rig learned a 5.6 mode and to pick the entry its
  fixture's own PE hash keys (`62abba2b`, `f2234fda`).
- ✅ `[OVERRIDE-RAISED-BY-LADDER]` **decided 2026-10-14 by the maintainer: keep** -- an override accepts the structural
  version checks' result (「override接受結構性版本判定結果」); working-lessons §6. Was (from `[VER-MARKERS-PAST-504]`'s
  review): every
  raise rung lifts a persisted user override as it lifts a detection (503 / 504 / 507 / 508 already did; 505 / 506 now
  widen it to any 5.0-5.5 override on a 5.5 or 5.6 title), and the override flag stays set, so the badge reads e.g.
  UE 5.6 with the override mark. Since `79f636e8` init logs "User override = N overruled -- the structural markers
  above raise it to M". Should an override be exempt -- from every raise rung, or only the statistical 505 / 506?
- ✅ `[MH-PRERESERVE-PROXY]` **BUILT 2026-10-14, build 3649; LIVE PASS** (LOW; closure below the row): FFRS's game-thread hook failed with `MH_ERROR_MEMORY_ALLOC` at the
  first two Live Funcs Starts (14:34:33, 14:34:48) and recovered at the third (14:35:31, "hook RECOVERED on attempt
  3", validated 1,620 hooks / 1,500 ms): the bounded retry of `[MHPOISON-STARVE-2026-09-07]` working on a real game
  for the first time, and the UI's `hook_detail` advice was the right one. Elliot is where this failure was first
  seen (2026-07-23). Likely cause, not measured (no address-space map was taken): without ASLR the 474 MB image
  stays at `0x140000000`, inside the range the game's heap spans (objects seen from `0x21E4A2A0` to `0x1B61B0008`,
  the viewport at `0x17A9D0FD0`), so MinHook's ±1 GB window around ProcessEvent (`0x141592D00`, `MAX_MEMORY_RANGE`)
  fills up; an image with ASLR is moved high, away from the heap. The proxy DLL is loaded at process start (87 s
  before the first install here), while that window is still free: taking a MinHook block near the image then, and
  holding it, would make the install not depend on luck. MinHook frees a block with its last slot, so this needs a
  held slot or a small change to the vendored MinHook; an injection loads late and gains nothing. Check first, on
  FFRS or Elliot: a `VirtualQuery` map of the window when the install fails. Also INFO: each failing Start logs
  "attempt N/8" twice -- the counted automatic attempt and the uncounted forced one (B24) print the same N; mark the
  second "forced". Effort **S-M**, risk **med** (the hook path).
  ✅ **Built 2026-10-14** (dev `883941e3`..`63eeb57e`, 28 commits: the builder's 6, then 17 review findings fixed --
  none refuted; 30 + review mutants killed; dll_helpers_test 3568, C# 6669, 36 gates). New module `Lager` (pure
  model of vendored MinHook's `GetMemoryBlock` / `FindPrevFreeRegion` / `FindNextFreeRegion`, gated against the
  submodule by `check_lager_vendor_sync.py`). (1) **The held block**: at the proxy's auto-start (process start, off
  the loader lock) and ~1 s after an injection, MinHook is initialised and a hook is CREATED, never enabled, on the
  main image's entry point (else an executable section start), so MinHook's 4 KB trampoline block is taken next to
  the image while the window is free and kept for the process lifetime; `MH_CreateHook` without `MH_EnableHook`
  never writes the target (hook.c / trampoline.c), and ProcessEvent's later hook reuses the block. (2) **The map**:
  an `MH_ERROR_MEMORY_ALLOC` logs the window MinHook searched -- free regions, what can start a block, reserved /
  committed, who holds it (private / image / mapped, the largest occupant), MinHook's two picks measured live, the
  held block, the image and DYNAMICBASE -- bounded and throttled, and tells a full window from a VirtualAlloc refusal
  (LastError). (3) The forced attempt's line says "forced attempt, not counted -- N/8 automatic attempt(s) used";
  RECOVERED fires on any success after a failure. Not built: the out-of-process window-filling rig the design
  proposed -- a safety classifier refused it twice; DumperTest's own `-DumperTestStarveVM` (reserves the window
  in-process at world begin play) serves instead.
  ✅ **Live 2026-10-14, build 3649:** (A) DumperTest Shipping `-DumperTestStarveVM`, injected late: "no MinHook
  trampoline block held (... MH_ERROR_MEMORY_ALLOC)", then the install failed and the map read 2 free regions, 0 that
  can start a block, the space taken by private memory (largest occupant ~1 GB), both picks none, 129 regions walked
  in 0 ms, the second walk throttled; the forced line read as above. (B) The same starvation with the 3649
  version.dll proxy in the package: the block held at process start 64 KB under the image, Live Funcs Start
  installed ProcessEvent's hook first time, its trampoline in the held block, "the held block was NEEDED -- MinHook
  could not have placed a fresh block". (C) Control, the same with the 3648 proxy: `MH_ERROR_MEMORY_ALLOC`, no hook
  (and the old duplicate "attempt 1/8"). The proxy was then taken out of the DumperTest package (Recycle Bin). (D)
  FFRS through its dxgi proxy: the holder took the protector exe's entry point (0x14F647D20), block 0x13FFF0000,
  DYNAMICBASE no; the hook installed first time in the held block, but "a fresh block was also available this time
  -- the window was not starved": on this run the heap-growth hypothesis was neither reproduced nor refuted, and if
  the window fills on a later run the log now says so and the held block covers it.

- ✅ `[REFUSED-STRIDE-NOTICE]` **BUILT 2026-10-13, in source** (LOW, `[LIVE-3646]`; red `c7152586`, green `fc80b377`;
  review fixes `e0aa8560`, red `9fd9b0db` / green `26a4b1f4`; 2 / 2 mutants killed): on a game refused as too old the
  header showed "Object-array stride not detected -- the default is in use ..." although no scan ran (Aura's verdict
  starts "undetected" and FindAll returns before Aura::Init). `EngineState.IsStrideUntrusted(detect, versionTooOld)`
  is the one rule for the top-bar badge and the Dump All stamp, and is false on a refused engine (4.0-4.10 and the
  pre-UE4 sentinel); the Dump All meta line now also says whether the engine was refused. **Live PASS 2026-10-14
  (3648):** IS Defense through its refreshed proxy, UI connected and scanned -- "Connected -- UE410 (0 objects)", the
  red notice, and no orange stride badge in the top bar.
- ✅ `[TOOOLD-VERSION-TEXT]` **not reproduced, 2026-10-13, nothing changed** (LOW, `[LIVE-3646]`): the row quoted the
  notice as "UE 411 is the oldest ... UE 410 and earlier", but `str.Pointers.VersionTooOld` has read "UE 4.11 ... UE
  4.10" since `44f2862e`, the v3646 tag included, and `git log -S"UE 411 is the oldest"` finds no commit; no other
  too-old text the UI shows carries a raw code. The likely source of the observation: on the System tab the UE Version
  card right above the notice shows the raw code (410), and the status line reads "Connected -- UE410" -- the format the
  UI uses for every game, not the notice's. **Confirmed live 2026-10-14 (3648) on IS Defense:** the red notice reads
  "UE 4.11 is the oldest this tool can read. UE 4.10 and earlier ...", with the card above it showing 410.
- ✅ `[PROXYREFRESH-NONSHIPPING-EXE]` **BUILT 2026-10-13, in source** (LOW, `[LIVE-3646]`; red `39781ccc`, green
  `70a83005`; review fixes `67facbe5`, red `ae4e715f` / green `872251e9`, red `1e9d0f46` / green `abf5cc45`; 5 / 5
  mutants killed): `tools/verify/proxy_refresh.py` now takes every game folder that holds one of OUR four DLLs (the
  existing ProductName ownership check), whatever its exe is called. Hardened with it: the running guard reads
  tasklist's CSV row (a non-ASCII exe read as not running), refuses if ANY exe beside the proxy runs, and backups take
  a unique name with a `.source.txt` (path and SHA-256) beside them; `report` no longer prints an all-clear it did not
  check (no dist counterpart, a missing `--lib`). `--selftest` (temp trees only, 39 controls) is the new
  `proxy_refresh_selftest` gate in check_all and ci.yml. Measured read-only: 13 deployed proxies found before, 14
  after (Extinction). **Live PASS 2026-10-14:** `report` listed Extinction STALE beside the Shipping titles (14 proxies, was 13),
  `refresh` backed it up and replaced it, and Extinction then answered the pipe as 3647, later 3648. Was owed:
  `report` shows Extinction STALE and `refresh
  "Extinction"` backs it up and replaces it.
- ✅ `[OVERRIDE-REVIEW2-LOWS]` **BUILT 2026-10-14, in source** (3 LOW, the `[UE-OVERRIDE-HINT-AUTO]` round's first
  review; dev `eea45912`..`6ded0c29`, shared with `[SOLIDE-NATIVE-BOOL]`): (1) a C# source pin holds Mimic's HandleInvoke
  to `Ubel::ParamBufferSize` -> `Mimic::InvokeSlabRefusal` before the first ProcessEvent call; (3) the Auto arm's pin
  checks the version put in force, not only that the ladder ran; (2) get_pointers carries `override_contradicted` and
  the Pointers panel shows an amber "Does not fit this game" badge beside the override badge, with a note. The review
  round closed the builder's own lead: a vote run under a contradicted 4.11-4.17 override latched extra 0 and then
  refused the version that fits a +4 tail for the session -- `DynOff::CheckTailForVersion` now judges with the extra the
  measurement implies (`DynOff::UFUNCTION_TAIL_EXTRAS {0,4}`, pinned by dll_core_test OVERRIDEEXTRA). No mailbox
  contract change. ✅ **Live 2026-10-14 (3648) on OCTOPATH (4.18), 417 persisted in the hint cache:** `override_contradicted` true,
  and the System tab showed 417, User Override and the amber "Does not fit this game" with its note; a fitting 418 was
  accepted and cleared it. Auto answered `stale_detection` (the cached detection was stamped rev 7, current 10, and an
  override in force skips the re-detect), so Auto clearing it at once was not observable there. Was owed: a 4.17
  override persisted on a 4.18+ title (OCTOPATH / DQ XI S), or 4.18 on a 4.11-4.17 one -> `override_contradicted` true, the badge and note; Auto (with a detection on record) clears it; a
  fitting version is then accepted. ✅ **Live CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` on DQ XI S (UE 4.18, injected,
  DLL and AOT UI 3776). ⚠ The ComboBox can no longer put a contradicted override in force: once a scan has sampled the
  tail, choosing UE 4.17 is refused by the DLL (*"UE 4.17 does not fit this game: its UFunctions keep NumParms /
  ParmsSize behind +0x98, where UE 4.17's layout puts them behind +0x9A … The override was not applied."*). So the
  state was staged as the row describes it -- a PERSISTED override: with the game closed, `ueVersionUserOverride: 417`
  was written into its hint-cache entry, whose detection was on record at the current rev (418, rev 12, from a scan
  minutes earlier). Relaunched and injected: `get_pointers` `ue_version` 417, **`override_contradicted: true`**; the
  header `Connected — UE417`, the System tab **417 · User Override · ⚠ Does not fit this game** with its note
  (*"… Choose Auto, or a version that fits."*). **Auto** cleared it **at once** (within 1 s): `set_ue_version_override:
  Auto -- restored the detection on record (UE 418 …) -> UE 418 in force`, `HintCache: Cleared user UE-version
  override`, the card back to 418 with no amber, `override_contradicted: false`. Then **UE 4.18** was accepted (418 ·
  User Override, no badge, no error), and Auto again left the entry with no override. ⚠ Found on the way:
  `[POINTERS-DISCONNECT-STALE-ERROR]` (census Table A). **Decided 2026-10-14 (the maintainer: as built):** the verdict is re-derived on every
  snapshot from the vote's measurement (not a sticky latch), and the note is hidden while Auto is pending.
- ✅ `[CT-FLOOR-208]` **BUILT 2026-10-14, in source** (the maintainer's choice of 2026-10-09; dev `dd464feb`..`ead4e753`,
  red `d542a5c6` carried; round-1 and round-2 review findings all closed; 17 mutants killed, 2 equivalent): the Call
  Trace list's floor `MinListWidth` = 24 + 96 + 88 = **208** (Time and Duration whole and clickable) and it wins over
  the pane's 200 -- `FitPane = max(0, min(remembered, split - 208))`, so below a 408 split the pane gives way; a row's
  columns are still fitted to `MinFittedListWidth` = 512 and cut at the edge. A drag writes a remembered width only
  when it moves the width on screen (pane and all four columns: a vertical jiggle, a push into a cap or a floor writes
  nothing). A view model that replaces another is remeasured again (`5e85d7c8`, reversing `e50b5679`). At the 1400
  default window the pane may now reach 806 and the Call stack shows Frame / Address / Copy-ASM / Where side by side.
  Live check owed on an AOT build (DumperTest58 Shipping, any trace; set ui-options.json `callTrace.detailPaneWidth`
  766 first): at a 1000 window the list is 208 and a row selects; a press-and-release or a push into a limit leaves the
  remembered 766; at 1400 the pane stops at about 806 with the Call stack whole; at the 800 minimum, dragging the tree's
  splitter right narrows the pane to nothing while the list keeps 208. ✅ **Live smoke 2026-10-14 (3648), DumperTest
  Shipping, the default window:** dragging the pane's edge far left stopped the list at its floor (Time and Duration
  whole, the start of Thread's header only), and a second drag into that floor rewrote nothing (ui-options.json's
  value and time unchanged). The window-size steps were not run then: nothing here resized the UI's window.
  ✅ **The window-size steps CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, DumperTest58 Shipping, UE 508,
  DLL 3776 injected; a 10 s traced recording of 2,931 calls; `callTrace.detailPaneWidth` set to 766 first, the
  maintainer's value put back afterwards). The window was sized with `SetWindowPos` to a client width in DIPs and every
  edge read off a screen capture at 2 px per DIP. At **1000**: the list ran 366-574 (**208**), the pane 582-988 (406 =
  614 - 208), and a click selected a row and filled the pane; a press-and-release on the handle and a drag into the
  floor left `ui-options.json` as it was (766, same write time). At **1400**: the pane opened at 766 (list 248);
  dragged far left it stopped at **806** (582-1388, list 208) and remembered 806, and its Call stack (TraceNest_Leaf
  ticked for a stack) showed Frame / Address / Copy-ASM / Where side by side, Where cut in its cell. At the **800**
  minimum: list 208, pane 206; dragging the object tree's splitter right took the pane to 57, then 3, then nothing
  (list 571-779, the handle to 787) while the list kept 208, and the remembered 806 was not rewritten. **Decided 2026-10-14 (the maintainer: keep -- nobody
  narrows it that far in practice, and anyone who does will widen the window):** the list can still drop below 208 when the whole Call Trace panel is narrower than 232 (MainWindow's ContentGrid `*` column has no
  MinWidth -- only with the object tree dragged very wide); once the list has taken the pane below 200, the pane's
  handle moves neither way (round 1's choice, kept).
- ✅ `[VER-410-FIXED-VS-STRING]` **BUILT 2026-10-14, in source** (LOW; red `c6a7ec76` / `c91202d7`, green `87039ea9` /
  `4fecb1fd`; review `caf550be`, `ca6a6cc5`, `d221dab4`, red `789f1bc3` / green `f0eb2150`; 22 mutants killed): a
  fixed-field code yields to the first of the file's ProductVersion / FileVersion strings that
  `Grimoire::EngineBuildStringCode` reads as a DIFFERENT version -- that reading is not a fixed-field one, so below the
  floor it still needs an agreeing CrashReportClient -- and the disagreement is logged as "SOURCES DISAGREE"
  (`FixedFieldOverruledNote`); an agreeing string keeps the old reading. **`kVersionDetectLogicRev` 9 -> 10: every
  cached title re-detects once.** Fixtures `game_fixed405_buildstring_415`, `game_fixed501_buildstring_415`,
  `game_fixed420_buildstring_410`; `pe_version_probe.py` mirrors the rule as a pure `decide()` its `--selftest` runs, and
  `crc_authority_survey.py` reads the probe's new "(overrules fixed N)" lines right. Measured read-only: 0 of 389 exes
  on this PC change reading (both Steam libraries, the corpus, the engine installs). **Live PASS 2026-10-14 (3648):** Extinction (rev 9), NEKOPALIVE and IS Defense (rev 7)
  each logged "re-detecting once and re-stamping" with an unchanged verdict (415, 411, 410), and IS Defense was still
  CORROBORATED and refused (SKIPPING the scan). Was owed: one cached title
  re-detects at rev 10 with an unchanged verdict; IS Defense is still refused.
- ✅ `[VER-410-RIG-EF]` **BUILT 2026-10-14, offline** (LOW; `2a92cba3`, `ba1181ba`; 12 mutants killed):
  `b25_marker_exes.py` builds E (`b25e_crc_agrees`, the IS Defense string, refused by an agreeing 4.10 CrashReportClient)
  and F (`b25f_crc_alone`, an exe reading nothing beside it, scanned), each in an install tree with b25c's 4.10.2 exe as
  `Engine/Binaries/Win64/CrashReportClient.exe`; `build` checks with a port of `Grimoire::CrashReportCandidates` that
  each tree's copy is the first one the DLL finds; every judge clause, positive and must-not, is pinned by a canned log
  (selftest 62 / 62). ✅ **Live PASS 2026-10-14 (3648):** `build`, each exe started, injected and scanned over the pipe -- A 405 scanned,
  B UE3 refused, C 410 refused, D 410 scanned, **E 410 refused, F 410 scanned** -- then `check`: 6 / 6 PASS.
- ✅ `[UE4-ASSETPTR-PROPS]` **BUILT 2026-10-13, in source** (LOW; red `0b9c290f` / `84886f28`, green `a32ffa3c`; review
  red `744045a2` / green `25b13780`, docs `3e288b28`; 18 / 18 mutants killed): 4.11-4.17's FAssetPtr (UE_4.10 headers,
  a 4.15 PDB) is FWeakObjectPtr +0, TagAtLastTest +8, one FString path at +0x10, 0x20 in all; 4.18's FSoftObjectPtr
  keeps the envelope with an FName + FString path. `Ubel::IsAssetPtrProperty` routes AssetObject / AssetClass
  properties to their own reader, never the 4.18+ soft reader (which would latch SOFTPTR_PATH from them). Walk rows,
  obj_class / meta_class, UProperty-mode TArray<TAssetPtr> elements (0x20 stride published), struct-array members, the
  Property Search preview, Live Funcs parameters, Find References, the class matcher and scorer see them. Not covered:
  `[UE4-ASSETPTR-EXPORTS]` below. **Live PASS 2026-10-14 on Extinction (4.15, build 3648):** walk_class gives
  `PreGameWorld` / `FixedOverride` as AssetObjectProperty, size 0x20, obj_class World, and `ZonesToUse` and three more
  as TArray with an AssetObjectProperty inner; a live BC_BlinkGameInstance_C reads
  `/Game/Maps/PreGame/PreGameMap.PreGameMap`, an empty one `(none)`; no envelope line from them. Was owed on NEKOPALIVE (4.11), Extinction (4.15) or Fantasynth (4.13): asset
  paths on AssetObjectProperty rows, a TArray<TAssetPtr>'s element paths, obj_class / meta_class in walk_class, and no
  "TSoftObjectPtr payload envelope measured" line from them.
- ✅ `[DUMPER-SECOND-COPY-AUTOSTART]` **BUILT 2026-11-17 (builds 3728-3730), see its row** (LOW, a lead from the `[AOB-SKIP-OWN-DLL]` builder, not reproduced):
  `Voll::DecideStart` treats a pipe held by our own PID as AlreadyOurs, so a second copy in the same process (an
  injected UE5Dumper.dll beside a proxy) still runs UE5_AutoStartBlocking -- a full scan and Mimic::StartThread; whether
  it also installs the Stark hook a second time was not checked. Re-derive first (Heiter / Frieren / Voll). Effort
  **S**.
- ✅ `[UE4-WIDE-FNAME]` **BUILT 2026-10-13, in source** (LOW; red `d9940165`, green `a8729219`; review `9bf36d33`, red
  `2c2eb686` / green `d25459f8`, `c5625918`, `e6422d73`; 16 mutants killed): UE_4.10 / UE_4.18 NameTypes.h store
  `Index = (slot << 1) | wide`; `Serie::UE4EntryIsWide` believes bit 0 only when the rest of the word equals the slot,
  and `ReadUE4WideName` decodes UTF-16 to its terminator (page-bounded, at most NAME_SIZE units). The narrow read keeps
  its 255-byte window but reads it in page-bounded pieces, so an ANSI name ending just before an unreadable page reads
  whole instead of "". Trade: Aura's `IsCleanFName` used to accept a wide name cut to its first ASCII character and now
  refuses the whole UTF-8 name, so find_by_address reports such a sub-object as 'nearest' (`[UE4-WIDE-FNAME-CLEANCHECK]`).
  NEKOPALIVE, 2026-10-14 (3648): name sanity 10/10 and 0 empty names over 24,997
  objects, but not one non-ASCII name -- the narrow path is unchanged, the wide one still unexercised live.
  ✅ **Live PASS 2026-10-14 (3648) on OCTOPATH (4.18):** 7 non-ASCII names among 273,956 objects read whole --
  `ターゲット`, `カスタムイベント_0` (number suffix kept), full-width `ＭapChangeCameraLockParam` and
  `FxPS_Btl_MonCatch_Ａ`; 0 empty names. Was owed on DQ XI S / OCTOPATH (4.18) or another pre-4.23 title: name sanity stays 10/10, and a Japanese-named
  object or property reads whole in the tree, Class/Struct and a pipe lookup.
- ✅ `[UBEL-ASCII-FIRSTCHAR]` FIXED 2026-11-02 (see the census). As found: (LOW, found with `[UE4-WIDE-FNAME]`, not a regression): six Ubel heuristics refuse a name
  whose first byte is not printable ASCII (ResolvePropertyNameType, ReadSlotObjectName, ReadParamSlotNames,
  ResolveOptionalLayout, CorrectSubclassOffsets, WalkInstance's struct probe), so a CJK-first name is dropped on UE4 and
  UE5 alike. Needs a UTF-8-aware first-character check and a live check. Effort **S-M**.
## 🧭 Maintainer request 2026-10-02 — take parts of external PRs 539 / 540, re-implemented here `[EXTPR-539-540-2026-10-02]`

**The plan, the review's findings and every decision: [ext-pr-539-540-plan.md](ext-pr-539-540-plan.md).** ✅ **Both
PRs are built, reviewed and checked live (2026-10-06, builds 3619–3626).** The open
question below is decided (`[DUMPDIFF-UI]`, build 3628). The reply was posted on both PRs on 2026-10-06; the work
reached `main` in #542, and the PRs' own commits were merged into the history with `git merge -s ours` (no file
changed, #543), so the author's own commits are on `main` and GitHub marked both PRs as merged. ⚠ **Re-checked 2026-10-06** (the plan's
"Re-check 2026-10-06"); its four questions R1–R4 were decided the same day. **Order now:** ✅ `pe_profile_get`
at 32768 measured 2026-10-06 (Avowed: 648 distinct, 543 rows, 144 KB, about 15 ms; it stays on the interactive
lane) → ✅ `diff_dumps.py`'s engine test (R4, `6ade4435`, 2026-10-06) → the features. A commit that carries
code or logic from the two PRs ends with `Co-authored-by: fireundubh <1261664+fireundubh@users.noreply.github.com>`;
our own measurements, UI adjustments, tests, gates and docs do not (maintainer, 2026-10-06). The reply on the PRs
is written after the work, not before. `analyze_dumps.py` got the same fix (`74dc127e`); both scripts now take
the list from `scripts/analysis/engine_paths.py`.

- ⬜ **PR 540 — Live Funcs** (UI). Effort **M**, risk **low**. In order: fetch-limit slider (2^x, default 2^9,
  max 2^15 = 32768, raised from 2^13 on 2026-10-04) → Save `.jsonl` → Min calls slider (default 1, max 32, affects the next capture only). All three
  disabled while recording; both values persisted in `ui-options.json`. ✅ **The fetch-limit slider and its
  persistence are in source (2026-10-06, `51cb4f69`, `baa6dcef`; the plan's "L1 and L5 built")**; AOT publish and
  live check owed. ✅ **Save `.jsonl` (L2) is in source too (2026-10-06, `a20af931`, `feee40cf`)**; AOT publish and
  live check owed. ✅ **Min calls (L3) is in source too (2026-10-06, `f45dca96`, `3d278c75`)**: PR 540's three
  features are all built. ✅ **Live check PASS 2026-10-06, build 3619, Avowed** (the plan's "Live check,
  2026-10-06"). PR 540 is done. PR 539: ✅ D1 (struct lines) in source, build 3620; ✅ D2 (enum lines) in source, build 3621; ✅ D3
  (function parameters, and the DLL's new `parm` flag) in source, build 3622, live PASS on Avowed and
  UE423_Flying. ✅ The Explorer reading (E1), D5 (the diff), D4 (the object index) and D8, builds 3625–3626, live
  PASS on DumperTest and Avowed with the Dump All measurement (the plan's "PR 539 finished"). PR 539 is done.
- ✅ **PR 539 — Dump All** (UI + `scripts/analysis/diff_dumps.py`). Done 2026-10-06, see above; the text below is the plan. Effort **M**, risk **low–med** (the default
  dump grows). Take structs, enums and function params; the object index as an opt-in, OFF by default, that
  shows a size / time estimate and asks before exporting, written to its own `<name>.objects.jsonl` (reversed
  2026-10-02 — Dumper-7 and RE-UE4SS both ship one). `diff_dumps.py` reports struct
  added / removed; timer-based progress (✅ done early, `14ecb189`); fix the Explorer short-name collision and the enum labels; move the
  `DumpJsonlContext` doc comment back; the tooltip names the new contents (it states no time or size — fixed 2026-10-02);
  the Explorer searches parameter names (the reason D3 was taken; the file carries them since build 3622).
- ✅ `[FUNCPARM-CONSUMERS]` (LOW; found by D3, split off by the maintainer 2026-10-06). `walk_functions` lists a
  UFunction's whole property chain, and every consumer but Dump All treated a Blueprint function's locals as
  parameters. ✅ **Fixed in source 2026-10-06, build 3624**, red before green per consumer.
  `FunctionInfoModel.Parameters` holds the one rule: the `parm`-flagged entries, or, from a DLL older than 3622,
  the leading `NumParms`. `InputParams` is it without the return, and Dump All reads it too (`a374ccc8` red,
  `079cf5d6`; ten fixtures that carried no `NumParms`, a shape no DLL sends, were made real first, `3506b595`).
  Then each consumer: the CE Invoke script's form (`5eabb1a5` red, `90a6afb2`);
  `InvokeScriptGenerator.RequiredSpan`, so a local no longer widens the zero-fill or trips the slab refusal
  (`71e35ec6` red, `2bc914dc`); the SDK signature (`cb5e637d` red, `fdc79e38`); the five view-model invoke paths,
  which fed the dialog's form and its post-call readout, where a `CallFunc_*_ReturnValue` local was tagged
  `(return*)` (`9645ff26` red, a source pin since the dialog cannot open in a unit test; `14413e87`); and in the
  DLL `FindFunctionsByClassParam` (Find Func), which reported a Blueprint function as taking a class it only casts
  to (`4a94ab40` fixture, `a47dfc70` red, `987a0dab`). The DLL's other readers of `FunctionInfo::params` needed
  nothing: the gameplay modules look parameters up by name on native engine functions and bound every access by a
  `ParmsSize`-sized buffer, which no local fits. `docs/tips.md`'s vendor tip reads correctly as written.
  ✅ **Review 2026-10-06 (3 reviewers, 3 verifiers), fixed, build 3625:** the zero-fill had followed
  `Parameters`, so from a DLL older than 3622 it depended on a misreadable `NumParms` again; it covers the whole
  walked chain again, the slab refusal and the form keep to the parameters (`13e0465a` red, `fed9b309`).
  Mimic's "clear the return slot" iterated `fi.params`, which `ResolveFunctionInfo` never fills, so it had never
  run since `9f197043`; `Ubel::ReadReturnSlot` reads the chain's CPF_ReturnParm entry and Mimic clears that
  (`a5026d80` red, `620a6c5a`). Seven test fixtures with parameters but no `NumParms` had silently moved to the
  no-parameter script; each carries its count and the form tests pin the form path (`13e0465a`). The SDK
  signature builder has no production caller, so its change shows in no export (the 3624 dev-log line
  overstated it). ✅ **Live PASS, 2026-10-06:** steps 1, 2a and 3 on build 3625, step 2b (the CE Invoke script:
  `PARAM_COUNT = 1`, no local, the zero-fill spans the chain) on build 3626 (`verification-register.md`
  `[FUNCPARM-CONSUMERS]`).
- ✅ `[DUMPDIFF-UI]` **A diff inside the UI.** Release builds do not ship `diff_dumps.py`, so the maintainer decided
  (2026-10-06): a C# port of it, **HTML report only**, started from **a Dump Explorer button**. Built, reviewed and
  checked live the same day, builds 3627–3628: Dump Explorer ▸ **Compare…**, held to the script by 30 shared cases
  and on real dumps; the plan's "[DUMPDIFF-UI] built" has the commits and the checks. Persisted: include-engine and
  breaking-only. The last folder is not: the file pickers take no start folder.
- ✅ `[LIVEFUNCS-HIDE-PERFRAME]` **Live Funcs: hide the per-frame functions, in the DLL** (M, low risk). The
  maintainer's request (2026-10-06), after asking whether Min calls could reach 8192 to drop the 60 fps band: Min
  calls hides LOW counts (`Count < MinCalls`), the opposite end, and a count threshold depends on the frame rate and
  the recording's length (60 fps x 60 s = 3,600; 144 fps = 8,640). Per-frame is a cadence instead: a mean gap of 40 ms
  or less (the band the panel's Periodic only already excludes) held over at least half the recording, so an
  action's short burst stays. `pe_profile_get` skips them BEFORE the fetch limit, so their rows go to the low-count
  functions this panel is for; a UI-side filter could not bring back what the limit cut. Opt-in, OFF by default,
  remembered, fixed at Start like the fetch limit.
  ✅ **Built, reviewed and checked live 2026-10-06, builds 3629–3630.** The review (3 reviewers, 1 verifier; 1 MED,
  6 LOW, the INFO tier, all fixed red before green) moved the rule from the first-to-last span to the time a
  function KEPT firing (gaps of 100 ms or less) over the window the table was recorded in, and made the DLL name what
  it left out, so a Tick left out of a baseline is never a NEW row in the action. dll_core_test now compiles
  Linie.cpp. Live on DumperTest 5.4 Shipping (`tools/verify/livefuncs_hide_per_frame.py`, input from computer use):
  at 60 fps all six per-frame functions left out (camera modifiers at 8.3 ms, the anim updates at 16.7 ms), the jump,
  its input triggers and a 2 s walk kept; at the fixture's usual 15 fps the anim updates (66.7 ms) are NOT per-frame,
  which is the band's floor (25 fps) and is said in the tooltip's 40 ms. The UI: the count in the status line, the
  option persisting across a restart.

*Parent:* PRs [#539](https://github.com/bbfox0703/UE5CEDumper/pull/539) and
[#540](https://github.com/bbfox0703/UE5CEDumper/pull/540) by fireundubh, both based on `main` @ `c74daa4b`.


| id | sev | status | what | where |
|---|---|---|---|---|
| `[AOBM-ATTACH-CHECK]` | MED | ✅ 2026-09-29 `90c732e5` — ✅ live PASS 2026-09-29, build 3599 (verification-register `[AOBMAKER-A1-A9-LIVE]`) (warning only; the one-click fix stays ⛔ AOBMaker R11: accepted, P3, not started) | **Eval A6, and the enhancement that CEB-2 was closed as.** Before any push, ask `GetAttachedProcess` and compare it with `EngineState.ProcessId`. Say so when CE is attached to nothing or to another process; the verification register records three silent clicks for exactly this. It needs a seventh `IAobMakerBridge` method, with no fallback. A one-click fix would need AOBMaker R11. Effort S · Risk low. **Shipped as a warning, not a per-push preflight:** the toolbar at connect and on ⟳, and the text of a refused +CE. **Live 2026-09-29:** CE on another process → the ⚠ and its tooltip name both pids; reattach + ⟳ clears it. Red on 3599: CE closed with the ⚠ showing and it stayed beside "Offline". Fixed in 3600 (`440fd459`, `5e211d6f`): cleared when the plugin becomes unreachable, re-checked when it comes back -- both PASS live (CE killed → ⟳ → no ⚠; CE restarted on another process → a tab switch alone brought the ⚠ back). | `IAobMakerBridge`, `AobMakerBridgeService`; every push site's status text |
| `[AOBM-DISSECT-UETOOLS]` | LOW | ✅ FIXED IN SOURCE 2026-09-29 `36e515c1` (red `6ff7017d`); review round `90c722c8` · `2bca79dc` · `61dea318` (reds `18d97d4f` · `177bdd6e` · `6535e1d4`), pins `f8115488`; CE's untick without `[DISABLE]` fixed `34f3f99c` (red `a098aec7`); its review round `b45dc76f` (red `321ce0a5`) · `4f5d4347` — ✅ live PASS 2026-09-29/30, build 3604, all eight steps (found by the A9 untick check, 2026-09-29, build 3602) | ✅ **FIXED IN SOURCE 2026-09-29, option (a), the maintainer's choice; a review round the same day fixed three findings in it.** All in `scripts/ue5_dissect.lua`, so the CE record and a Lua-console user get it alike. `enableAutoCallback`, AFTER our two callbacks are registered -- and also when they already are, because CE's process-change untick (`disableAllWithoutExecute`) skips `[DISABLE]` and a re-tick lands there -- suspends a live UETools through its own `unregisterUEngineStructureLookupCallbacks()` and unchecks its item, and records that in `_ue5_dissect_state.suspendedUETools`. "Live" means its hooks **and** its menu item: UETools creates the item in the same `synchronize()` that registers the hooks, while a process change rebuilds `UEngine` and leaves its old name lookup registered with no item until the new scan ends. **A suspension is spent per UETools registration, not per enable** (review, MED): UETools starts over on every process open and each finished scan registers under a NEW item, while a user's click re-uses its item. `_ue5_dissect_state.uetoolsSeen` names the engine and item this enable has dealt with, and a 2 s watch timer (`_ue5_dissect_state.autoWatch`, `uetoolsWatch` before the untick follow-up; one across module re-loads) runs while OUR callbacks are registered, suspending any live registration under another engine or item -- a scan finishing after our enable, a game restart, a re-opened process. A re-check of an item already dealt with is the user's and is left alone, and so is an item found with its hooks off (review, LOW: the user turned UETools off before ticking ours, then re-checked it). No UETools functions (older CE): nothing touched, and no timer unless a record was handed in (below). `disableAutoCallback`, after unregistering ours, calls `registerUEngineStructureLookupCallbacks()` and re-checks the item only if we unchecked it, `UEngine` and the item are still the newest ones suspended, and its hooks are not **both** live already (review, INFO: UETools' unregister clears its name lookup first, so a suspension that raised halfway left the dissect override alone set, which the old "either hook" test read as back on); the record and the seen state are cleared on every path, and the AA27 self-unregister restores it too. A suspend or restore that fails is warned ungated and returned as `false, reason` -- a failed suspension once, not on every tick; `DissectScriptGenerator` keeps the Lua Engine window open on it (and the enable still does not untick: our callbacks are live). Setting `MenuItem.Checked` from code does not fire `OnClick` (LCL `TMenuItem.SetChecked` never calls `Click`). The Tools-menu success text (`str.AobMaker.Dissect.Added`) says the record stands in for "Use when dissecting structures" while ticked and puts it back on untick. **CE's untick without `[DISABLE]`, fixed in a follow-up the same day** (the gap the review left documented): a process change with the disable-entries prompt answered Yes (`disableAllWithoutExecute` only clears `Active`, MainUnit.pas / addresslist.pas) or a ticked record deleted (`TMemoryRecord.destroy` frees it without deactivating) used to leave ours registered and UETools suspended under a record showing auto mode off. `[ENABLE]` now calls `enableAutoCallback(memrec)` -- `memrec` is the local CE's auto assembler declares ahead of a `{$lua}` block (autoassembler.pas `luacode`: `local syntaxcheck,memrec=...`) -- and the module keeps the record's **ID** (`_ue5_dissect_state.ownerRecordId`), never the userdata, which points at a freed object once the record is deleted. The one watch timer now also runs for the record, UETools or not: a tick that finds it gone (`getAddressList().getMemoryRecordByID(id)` returns `nil`), or unticked after a tick has seen it ticked (CE sets `Active` only after `[ENABLE]` returns, so a tick can land first), runs the full `disableAutoCallback` -- ours unregistered, UETools restored (its ungated warning on a failed restore unchanged), the watch stopped, the record let go -- logged gated. The record is checked before UETools, so a registration arriving in the same tick is not suspended and put straight back; a lookup that raises decides nothing. The latest enable names the record: a re-tick on the already-registered path re-adopts it and resets the seen-ticked guard; an enable with no record (an older record, the Lua console) follows none and never self-disables, as before. Every disable path, the AA27 self-unregister included, lets the record go. The AA27 self-unregister leaves the record showing ticked, so its ungated warning names it -- untick and tick `'<its description>'` -- instead of the console `dissect.enableAutoCallback()` it used to advise, which follows no record and so walked the user back into this gap (review of the follow-up, LOW + INFO); with no record to name (none handed in, deleted since, or no description) it says to call `enableAutoCallback()` again or untick and tick the record that turned it on, naming no module variable (`dissect` is no global where the record loaded the module). ⚠ In the CE source we have (older than 7.7) a new record takes max(ID)+1 and a pasted one keeps an ID no record holds (`TMemoryRecord.setID`), so a deleted owner's ID can come back on the next record added; it starts unticked, which the watch reads as the owner unticked **once a tick has seen the owner ticked**. Within the first ~2 s after the record's tick, before any watch tick has seen it ticked, a CE untick is still left on, and so is a record deleted and replaced by one that takes its ID -- that newcomer is then followed as the owner (review of the follow-up, INFO: the code comment had claimed this case handled); a delete that leaves the ID free is caught at once. Both sides of the reuse are pinned in `dissect_test.lua`. **Red → green:** first round, `scripts/tests/dissect_test.lua` on `lua53ce.exe` *175 checks, 35 failure(s)* on `6ff7017d` → *175, 0* on `36e515c1`; `DissectScriptGeneratorTests` 3 of 12 failing → 12 of 12. Review round, one red/green pair per finding: restart / re-scan *200 checks, 18 failure(s)* on `18d97d4f` → *200, 0* on `90c722c8`; the user's re-check *209, 4* on `177bdd6e` → *209, 0* on `2bca79dc`; the halfway suspension *217, 2* on `6535e1d4` (the fake unregister now clears in UETools' order) → *217, 0* on `61dea318`; `f8115488` pins the guards that had survived mutation -- *233 checks, 0 failure(s)*, and every one of 13 single-match mutations of the UETools code now fails the suite. Untick follow-up: *319 checks, 30 failure(s)* on `a098aec7` → *326 checks, 0 failure(s)* on `34f3f99c`; `DissectScriptGeneratorTests` 2 of 14 failing → 14 of 14 (one runs the `[ENABLE]` block on CE's Lua VM behind CE's own prefix line, with a record and with `nil`); 12 single-match mutations of the new code all fail the suite. Its review round: the AA27 warning *341 checks, 5 failure(s)* on `321ce0a5` → *342, 0* on `b45dc76f` (five mutations of the new warning code each fail the suite); `4f5d4347` scopes the ID-reuse comment and pins both sides of the reuse and that an enable whose registration raised follows no record (a mutation survivor of the follow-up) -- *351 checks, 0 failure(s)*. **Live check owed** (DumperTest + CE 7.7 with UETools on and its item checked, DLL injected, the record added by Tools → Add Auto Structure Dissect; read state from CE's Lua): (1) tick ours → the item unchecks, `UEngineStructNameLookup` / `UEngineStructDissect` read `nil`, `_ue5_dissect_state.suspendedUETools` and `autoWatch` are set, `ownerRecordId` equals `getAddressList().getMemoryRecordByDescription('UE5CEDumper: Auto Structure Dissect (UObjects)').ID`, the Lua Engine window closes itself, and Define new structure on a `DumperTestActor` gives `DumperTestActor_0` with `VTable` / `ObjectFlags` / `FNameIndex`; (2) untick → the item re-checks, both globals are set again, `autoWatch` and `ownerRecordId` are `nil`, and Define new structure is UETools' again (`DumperTestActor`, `vftable` / `Name` / `PersistentLevel`, no name dialog); (3) a real late registration: with ours ticked, run `LaunchUEInfoScanner()` from CE's Lua (UETools re-scans the same process and makes a NEW item) → the Unreal Engine menu rebuilds with the item checked, then within ~2 s of the scan ending both globals read `nil`, the new item is unchecked, and `_ue5_dissect_state.suspendedUETools.item == UEngine.GUI.miStructureDissectCallbackStatus`; (4) click the item on by hand → both globals set, and still set after waiting well over 2 s (left alone); untick ours → both global ids unchanged across the untick (no second registration); (5) the user first: untick ours, uncheck the item by hand, tick ours (nothing suspended), click the item on → still on after well over 2 s; untick ours; (6) a game restart with ours ticked: restart DumperTest (re-inject the DLL unless it is a proxy deploy) and let CE open it; answer **No** to disabling the table's entries → once UETools' new scan ends, within ~2 s its new item unchecks and Define new structure gives `DumperTestActor_0`; repeat answering **Yes** (the record unticks without `[DISABLE]`) → within ~2 s `_ue5_dissect_state.callbackIdOverride`, `ownerRecordId` and `autoWatch` read `nil`, and once UETools' new scan ends its new item is checked, both globals are set and Define new structure is UETools' (`DumperTestActor`, no name dialog); tick the record → the window closes and the item unchecks; untick → the item re-checks; (7) delete the record while it is ticked (UETools on, its item unchecked by ours) → within ~2 s the item re-checks, both globals are set, `callbackIdOverride` and `autoWatch` read `nil`, and Define new structure is UETools'; re-add the record with Tools → Add Auto Structure Dissect for later checks; (8) the DLL gone with the record ticked: restart DumperTest **without** re-injecting (not a proxy deploy), answer **No** to disabling the table's entries, wait for UETools' new scan to end and ours to uncheck its new item (item (6)), then run Define new structure on a `DumperTestActor` until ours has failed three times in a row (the first failure opens the Lua Engine window with a one-time WARN) → a second ungated `[UE5Dissect WARN]` says to untick and tick `'UE5CEDumper: Auto Structure Dissect (UObjects)'`, `callbackIdOverride` and `ownerRecordId` read `nil` and the record still shows ticked; inject the DLL, untick and tick the record → `ownerRecordId` is set again and Define new structure gives `DumperTestActor_0`. **CE 7.7 ships its own UE dissector, and it pre-empts ours.** `C:\Program Files\Cheat Engine\Extensions\UETools\UEInfoScanner.LUA`, once its background scan recognizes the game, registers a structure name lookup and a `registerStructureDissectOverride2` and adds "Unreal Engine → Use when dissecting structures", checked. With it on, Define new structure is UETools' at once -- no name dialog, `DumperTestActor` with `vftable` / `Name` / `PersistentLevel` -- and ticking our Auto Structure Dissect record changes nothing: our v1 override is never called. Measured on DumperTest: UETools off + ours ticked → `DumperTestActor_0` with ours (`VTable`, `ObjectFlags`, `FNameIndex`, `PrimaryActorTick.*`, bit masks); both off → CE's guess; both on → UETools. The 3599 PASS was ours only because UETools had not registered yet. ⚠ `registerStructureNameLookup(fn, true)` in 7.7 returned id 2 with slot 0 free, so 7.7 changed the slot rule our local CE clone shows -- read 7.7's source before relying on an id. Choices, **the maintainer's call**: (a) `[ENABLE]` suspends UETools' two hooks (its own `unregisterUEngineStructureLookupCallbacks()` + uncheck the item) and `[DISABLE]` restores exactly what it found; (b) `[ENABLE]` says UETools is handling it and unticks (the hygiene rule's bail-out shape); (c) document it and leave CE's choice alone. Effort S · Risk low. **Live 2026-09-29, DumperTest Shipping + CE 7.7, build 3604 (state read with a Lua dump of UETools' globals, its item and `_ue5_dissect_state`):** (1) tick → item unchecked, both UETools globals `nil`, `suspendedUETools` set with `.item` = the current item, `autoWatch` on, `ownerRecordId` 4 = the record's ID, Lua Engine window not shown; Define new structure on the actor → name dialog offers `DumperTestActor_0`, fields `VTable` / `ObjectFlags` / `ObjectIndex` / `FNameIndex`. (2) untick → item checked, globals set (name 2 / ov2 0), watch and owner `nil`; Define new structure → UETools' `DumperTestActor` (`vftable`, `Name`, `PersistentLevel`), no dialog. (3) ticked, `LaunchUEInfoScanner()` → by the first poll (3 s) a NEW item existed, unchecked, both globals `nil`, and the suspension record pointed at the new item. (4) the item clicked on by hand in CE's Unreal Engine menu → globals set (name 4) and still set 9 s later; untick ours → name 4 / ov2 0 unchanged (no second registration). (5) untick, the item unchecked by hand, tick ours → nothing suspended, watch on; the item clicked on → still on 9 s later (name 5); untick → left as is. (6) CE's process change asks two things: *Keep the current address list/code list?* (No would clear the list, so Yes both times) and then *…Do you want them disabled? (without executing the disable part)*. Answered **No**: UETools rebuilt for the new pid and ours re-suspended its new registration (the suspension record's engine = the new `UEngine`, pid 34204); Define new structure on the new actor → *detected as DumperTestActor_0*, fields `VTable` / `ObjectFlags` / `ObjectIndex` / `FNameIndex`. Answered **Yes** (the record unticks without `[DISABLE]`): by the first poll (3 s) `callbackIdOverride`, `ownerRecordId` and `autoWatch` were `nil`; UETools' new scan ended ~9 s in with its item checked and both globals set, and Define new structure was UETools' `DumperTestActor` with no dialog; tick → item unchecked, Lua Engine window not shown; untick → item checked. (7) record ticked, then freed (`destroy()`; CE's own Delete frees it the same way, its destructor never runs `[DISABLE]`) → within 2 s the item was checked, both globals set, ours and the watch `nil`; Define new structure made a third UETools `DumperTestActor`. (8) record ticked, DumperTest restarted **without** the DLL, *disabled?* answered No → ours re-suspended UETools' new item; Define new structure on the module base → the first failure's one-time `[UE5Dissect WARN] … DLL function not found: UE5_GetObjectClass`, the third one's `[UE5Dissect WARN] auto-dissect disabled after 3 consecutive failures -- CE's own structure dissect is back. Once UE5Dumper.dll is injected again, untick and tick 'UE5CEDumper: Auto Structure Dissect (UObjects)' …`; then ours and the owner `nil`, the record still ticked, UETools' item checked again. DLL injected, record unticked and ticked → owner 107 again, UETools suspended, Define new structure → *detected as DumperTestActor_0* with our fields. | `DissectScriptGenerator.cs`, `scripts/ue5_dissect.lua` |
| `[AOBM-PLUSCE-FIDELITY]` | LOW | ✅ 2026-10-01 `78d355ec` (red `387949a6`) — ✅ live PASS 2026-10-01, build 3608 (AOBMaker v20260930) | ✅ **DONE 2026-10-01.** +CE now builds a bit-field bool as a Binary record at its own bit and an FString / FUtf8String / FAnsiString as a String record (`Offsets [0]`, the String Len setting, unicode for FString), through the plugin's record tree: `AobMakerBridgeService.CreateRecordTreeAsync` (Begin / Chunk / End under the plugin's short node names; "Unknown type" = a plugin from before the tree; a Begin that does not list `bulk.binaryBits` -- builds 153 and earlier -- is closed with End before any record exists; a failed chunk sends End once and is never retried). `AobMakerActions.PushRecordAsync` is the one push Live Walker's +CE and flat batch, Instance Finder and the value rows share: the tree first, the old `CreateMemoryRecord` record plus a status note only when the plugin cannot build it, and a tree Cheat Engine refused stays a refusal. Every other +CE record is unchanged. Still numbers: an enum (dropdowns are not on the wire, AOBMaker R2) and an FName (its custom type is `[AOBM-CUSTOMTYPE]`, split out). A UTF-8 string arrives as a one-byte one (no `codePage` on the wire); the absolute address is unchanged. **Red → green:** 21 of the 24 `AobMakerRecordTreeTests` failed on `387949a6` (the 3 others are guards); all pass on `78d355ec`. **Live PASS 2026-10-01, build 3608** (AOT UI 59,054,592 B `0209b0cf739c`, DLL `0acf0977af57`), DumperTest 5.4 Shipping + CE 7.7 + AOBMaker v20260930, Instances → DumperTestActor → +CE, read back from CE's Lua: `bCallPreReplication` → type 9 (Binary), bit 5, size 1, value 1, and `bHidden` → Binary, bit 7, value 0 (the byte at +0x58 is 0x60, which the old Byte record read as 96); `Str_Even2_OneNull` → type 6 (String), one offset 0, length 256, unicode, value 統一, and `Str_Even6_NoNull` → 日本語テスト (both were 8-byte hex pointers). The fallback notes are unit-tested only (no older plugin deployed). **The row as filed:** **Eval B3.** `+CE` degrades a bit-field bool to its byte, an enum or FName to a number, and an FString to an 8-byte pointer, and it pins an absolute address. A partial workaround exists today: a one-node `CreateRecordTree*` carries offsets, length and unicode. | `CeXmlExportService.MapFieldToCeRecordType`; `LiveWalkerViewModel` +CE commands |
| `[AOBM-DEDUP-TABLE]` | MED | ✅ 2026-12-27, build 3828 (red `c70850a7`, green `085bf3ff`) | **Done** for the records whose name says everything their script depends on; the coordinate pickers, the trainer and the inject bootstrap are still added each time, on purpose ([aobmaker-integration.md](aobmaker-integration.md) §3). `FindRecords` was not needed: `ifExists:"skip"` looks and creates in one request. In CE 7.7 with plugin build 201: 27 action records pressed three times, the third from a restarted app, stay 27; a changed coordinate adds one; 34 records, no duplicate. As filed: **Eval C1.** We cannot read CE's table, so pushes duplicate: Teleport's "Add actions" pressed twice puts every record in twice. The B26 workaround remembers pushes in UI memory, and a restart empties it. With R5, as AOBMaker answered it (reply §2.5): record IDs come back as `id` on single creates and `recordIds` (an array in node order) on bulk chunks (P1). `ifExists:"skip"` comes only after R7, and on several matches returns all IDs and creates nothing. `FindRecords` needs a group and a result limit, and filters on `valueType`, not `type` (P2). `DeleteRecords` and `ifExists:"replace"` are on hold, so do not plan on them. Then use `FindRecords` instead of `_pushedQuerySymbols`. | `TeleportViewModel` pushes, `_pushedQuerySymbols`, `PushGameThreadReminderAsync` |
| `[AOBM-PLUSCE-DROPDOWN]` | LOW | ✅ 2026-12-27, build 3829 (red `4c67e6c9` + `451ab084`, green `164dfb69` + `860e108b`) | **Done.** +CE on an enum adds a record that shows the enumerator's name and offers the others: Live Walker's row and flat batch, Instance Finder, an element of an enum array. A plugin without `bulk.dropDown` gets the plain number and the status says so. Still plain numbers, because their rows have no names: Value Search, Snapshot and SPC rows (a type name only), and the enum values of a map or a set (the DLL sends no names for those). Live: DumperTest 5.4 Shipping, CE 7.7, plugin build 201, 11 enum fields of the actor at 1 and 4 bytes, each showing the name Live Walker shows. | `CeXmlExportService.EnumDropDownText`, `AobMakerActions.PushRecordAsync` |
| `[CEXML-ENUM-VALUE-WIDTH]` | LOW | ✅ 2026-12-27, build 3831 (red `6ed92485`, green `da0139b5`) | **Done.** The lists in Copy CE XML / Copy CE Field hold the values their records show: a negative enumerator as the unsigned number of the record's width, one past the width not at all. It covers every list the export writes: a field, an enum array, a list made of the array's own elements, the values of a map, and FName indexes. Records of one enum share a list only at the same width. Live: Cheat Engine 7.7 loaded an exported table with records of 1, 2, 4 and 8 bytes and an array; each showed its name, and picking an entry wrote the right value. | `CeXmlExportService.BuildDropDownContent`, `UnsignedValueText`, `EnumListKey` |
| `[AOBM-GENAOB-WARNING]` | LOW | ✅ 2026-12-27, build 3830 (red `f83df33d`, green `581d080d`) | **Done, and the harm was not small.** A successful `GenerateAob` can end its `message` with `Warning: …` (AOBMaker `v20261223`): the code changed during the search, and the one match can be somewhere else. This row said our replay refuses that. It did not: the replay reads the instruction we asked about, while Cheat Engine's script goes wherever the AOB matches, so GObjects / GNames **SYM** could register a wrong address and call it a success. Now an answer with a warning is not pushed and the warning is shown; an AOB whose bytes are not at that instruction is not pushed either, with any AOBMaker. Live: DumperTest 5.4 Shipping and AOBMaker.UI of 2026-12-24, both symbols still pass the new check. A warning was not provoked live, only in tests. | `PointerPanelViewModel.RegisterSymbolViaGenerateAobAsync` |
| `[CE75-MODULE-SIZE]` | MED | ✅ FIXED 2026-12-27, build 3827 (red `7507bb29`, green `effc7d54`) | Found by reading AOBMaker's own fix (`52e89793`, `1187788e`). Cheat Engine 7.5's `enumModules()` has no `Size`, so on 7.5 the AOB-wrapped CE XML, the GWorld-walk AA script and the Standalone Trainer's Setup all stopped with `attempt to perform arithmetic on a nil value (field 'Size')`: loud, and nothing was registered. The three now share one helper, `CeLuaHygiene.ModuleScanLua`: `Size`, else `getModuleSize`, else it names the module and leaves the record unticked. It is a local, so a copy another table left under a global name cannot run in its place. `CeModuleScanSizeTests` runs each script's whole [ENABLE] block on CE's Lua. No CE 7.5 on this machine. | `CeLuaHygiene.ModuleScanLua` |

| id | sev | status | what | where |
|---|---|---|---|---|
| `[SNAPSHOT-CRASH-PARTIAL]` | LOW | ✅ 2026-10-14 in source (red `e3df3412` / green `8443b0da`, `b788788a`; review `60124c49` (MED: the partial-delete tests had gone vacuous, now asserted from the tables), red `944ff62c` / green `ba0e0e4b`, `ef38c1f6`, `f3728aba`, red `3da406d5` / green `71474b40`, `da0a1793`): a capture's row is in progress until it completes, every list and picker ignores an unfinished capture, a dead process's is removed at the next capture's start -- also when the disk guard refuses that capture -- and a capture's completion commits under synchronous=NORMAL. Kept partials (`[W1-PARTIAL-MARK]`) stay usable. Residuals: a failed in-process delete leaves this process's orphan hidden until a later run captures; quota and count retention still count unfinished rows. Live, 2026-10-14 (3648): **not reproducible on DumperTest** -- a capture of every object (2,932 objects, and 3,519 with Native-C) completes in under 2 s, before a kill can land; owed on a large title (snapshots #6 and #7 of that run are left in DumperTest Shipping's database). ✅ **Live CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` on EVERSPACE 2 (UE 506, 79,835 objects, injected; DLL and AOT UI 3776): a capture with *Game objects only* off was started and, with the UI showing Cancel and its progress bar, the UI's GUI process was killed (`taskkill /F`, 16:37:57). Its database then held row 1 (`object_count` 0, no field rows, `capture_owner` = the dead process's id). The UI restarted and connected: **Saved snapshots empty**, the Diff Old / New pickers empty, SPC Query's snapshot sequence empty, Class Pivot listing none. The next capture's start logged *"SnapshotStore: deleted 1 unusable or unfinished snapshot(s) (reclaimed disk)"* / *"Snapshot: auto-removed 1 unusable or unfinished snapshot(s) before capture"*; row 1 was gone and the new row 2 completed (7,852 objects, 900,941 fields, owner cleared). Row 2 (~206 MB, the only row of a database the test created) was deleted afterwards at the maintainer's request. | `BeginCaptureSessionAsync` justifies `synchronous=OFF` with "a partial capture is discarded", but no startup cleanup of a row a CRASH left behind was found (`is_usable` defaults to 1; `RemovePartialAsync` runs in-process only). A `[W1-PARTIAL-MARK]` kept partial is also committed while `synchronous` is still OFF. | `ISnapshotStore` / `SnapshotStore.BeginCaptureSessionAsync` |

| id | sev | status | what | where |
|---|---|---|---|---|
| `[PROXY-CONFIRM-EXE-KEY]` | LOW | ✅ (the '?' half) 2026-09-25 `b9c5184e`, as `[PATH-MODULE-NAME-UTF8]`; the shared-exe-name half is `[PROXY-CONFIRM-SHARED-EXE]` (`[PATH-SHAPE-2026-09-25]`) | **Judge's out-of-scope finding.** The DLL turns non-ASCII characters in the exe name into '?' (`Fern.cpp` ~1393), so a confirmed record for such a game never matches its row; and two games that share an exe name share one record. Affects the Suggested column today and `[PROXY-USE-CONFIRMED]`. | `dll/src/Fern.cpp`, `ProxyDeployViewModel.RecordConfirmedProxy` |
## 🔎 Maintainer request 2026-09-25 — non-ASCII / multi-space / special-character paths and exe names `[PATH-SHAPE-2026-09-25]`

**Asked** together with the four `[PROXY-DEPLOY-UX-2026-09-25]` follow-ups: while fixing `[PROXY-CONFIRM-EXE-KEY]`
(a non-ASCII exe name), also check the path shapes on this PC -- a non-ASCII folder (`...\common\EVERSPACE™ 2`),
several spaces (`...\common\DragonSword  Awakening`), and special-but-legal characters (`...\common\No Man's Sky`,
not a UE game). **Mapped** by a 6-agent read-only workflow (`wf_c8c461dd-d02`: DLL / UI / scripts mappers, each
followed by an adversarial verifier; the digest is `out/pathaudit/result.json`, gitignored). All 24 raw findings were
CONFIRMED, many with a measurement on this PC (ACP 950, CE's own `lua53-64.dll`, CE source at `D:\Github\cheat-engine`);
18 remain after merging duplicates. **Safe, and checked:** several spaces inside a name (`DragonSword  Awakening`)
everywhere; the Steam scan, deploy, undeploy and the leftover finder for all four shapes; the DLL's own log banner
(already UTF-8, `Heiter.cpp` ~367). Fixed one row per commit, red before green, MED → LOW → INFO; the live checks run
at the END (maintainer's call), with the `[PROXY-DEPLOY-UX]` follow-ups.

⚠ **Two measured facts shape the fixes.** (1) **CE does not see a module's Unicode name.** Its symbol handler names
a module `WinCPToUTF8(szModule)` from ANSI `Module32First` (`symbolhandler.pas` ~6040), and Lua `enumModules` hands
out the raw ANSI bytes (`LuaHandler.pas` ~4610). So on cp950, CE knows `ゲーム-…` as `???-…` and `Game™` as `Game?`,
while it knows `遊戲-…` by its real name. Sending the real UTF-8 name from the DLL fixes every KEY, but it would BREAK
the CE-facing strings that match today only by accident. Those strings need CE's own view of the name, so they are
fixed FIRST. (2) **CE's `injectDLL` passes the path bytes to `LoadLibraryA`** (`CEFuncProc.pas` ~1120/1145). A UTF-8
path with a non-ASCII character fails, and CE then falls back to its manual mapper, which has no TLS and no `.pdata`.
8.3 short names exist on C: but are OFF on D: here, so a short path is not a general answer.

> 📦 **Archived 2026-10-28:** 15 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PATH-CE-MODULE-VIEW]`, `[PATH-MODULE-NAME-UTF8]`, `[PATH-AOBMAKER-ANSI-MATCH]`, `[PATH-UI-LEGACY-QMARK]`, `[PATH-CE-INJECT-ANSI]`, `[PATH-CT-INJECT-ANSI]`, `[PATH-SEIN-TRAILING-SPACE]`, `[PATH-TRAINER-APOSTROPHE]`, `[PATH-CEXML-AMP]`, `[PATH-SERILOG-BRACES]`, `[PATH-PS1-ELEVATE-QUOTE]`, `[PATH-PS1-LITERALPATH]` and 3 more. Grep the tag; tags resolve across files.

| id | sev | status | what | where / proof |
|---|---|---|---|---|
| `[PATH-METHODE-NO8DOT3]` | LOW | ✅ 2026-09-25 `5aa2650c` (red `9d9d3247`) | **Built:** `Methode::NarrowForAnsiLoad` in a new `Methode.h` (exact narrowing, else the alias, else a refusal that names the cause). `dll_helpers_test` +9. ✅ **Live 2026-09-26 (build 3559, DumperTest Shipping, CE `cheatengine-x86_64-SSE4-AVX2`), as far as CE lets it run:** (a) **ASCII path, PASS.** The maintainer registered the plugin as `D:\tmp\UE5Dumper.dll` (D: keeps no 8.3 names). Plugins > "UE5CEDumper: Inject & Connect" injected it and the game logged `UE5_Init: Complete (UE504, ... Objects=24518)`. (b) **The refusal cannot be reached with this CE.** CE's own plugin loader fails on ANY non-ASCII plugin path, before our code runs. Settings > Plugins > Add new gave `The plugin dll could not be loaded:126` for the in-repo `letterlike` shape AND for `big5` (`工具`, which CP 950 holds exactly). `plugin.pas` `LoadPlugin` calls `loadlibrary(pchar(dllname))`, the ANSI entry point, and the `big5` failure shows the string is not converted to CP 950 first. So every plugin path this CE loads is ASCII, and the narrowing's non-ASCII branches (folder alias, exact narrowing, refusal) are defence for another loader. They stay covered by `dll_helpers_test`. A user with the plugin under a non-ASCII folder sees CE's error 126, not our message. The maintainer's `Plugins64` was left as found (the dialog was cancelled; CE reloaded `D:\tmp` as plugin 2 afterwards). ⚠ The first attempt used `ce_plugin_register.py` and CE never saw its write: working-lessons §3.wc. `Methode.cpp` ~332-346 (the CE-plugin inject): the first narrowing reports `usedDefault`, but the 8.3 fallback is re-narrowed WITHOUT that check. On D: (no 8.3 names) the `?`-bearing path goes to CE `InjectDLL`, and the user sees the generic "32-bit / anti-cheat / administrator" failure. **Fix:** check `usedDefault` on the short path too, and refuse with a message that names the real cause. | `dll_helpers_test` on a pure helper (long, short, code page): CP 950 + katakana + short==long → refused (red today). |
| `[PROXY-RISKNOTE-WIPED]` | LOW | ✅ `6a88c45b` | (from `[PROXY-DEPLOY-UX-2026-09-25]`, row kept there) | |
| `[PROXY-PRODUCTNAME-UNREADABLE]` | LOW | ✅ `9e5b7155` | (from `[PROXY-DEPLOY-UX-2026-09-25]`, row kept there; maintainer's decision recorded there) | |
| `[HEITER-PAIRING-COMMENT]` | INFO | ✅ `acde3864` | (from `[PROXY-DEPLOY-UX-2026-09-25]`, row kept there) | |

**Skeptic review of the five MED rows** (`wf_6ba4bc83-14d`: names / inject / legacy / tests lenses, read-only; the
digest is `out/pathaudit/med_skeptics.json`). 24 findings, 4 MED. All of them are being fixed, row by row, red before
green. The column after the id says which row takes it.

> 📦 **Archived 2026-10-28:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PROXY-CONFIRM-SHARED-EXE]`. Grep the tag; tags resolve across files.

| finding | sev | row | what |
|---|---|---|---|
| MODVIEW-5C-TRAIL | MED | CE-MODULE-VIEW / MODULE-NAME-UTF8 | **Measured:** ANSI `Module32First` cuts the ANSI path at the LAST byte `0x5C`, and a DBCS character's trail byte can be `0x5C` (Big5 功 = A5 5C). So CE knows `功夫-Win64-Shipping.exe` as `夫-Win64-Shipping.exe`. The round-trip model misses this, in the UI (`AnsiView`) and in the DLL (`AnsiViewUtf8`). The trainer is unaffected (`process` and `mod.Name` are cut alike). |
| T2 | MED | CE-MODULE-VIEW | Production gets CE's view only through `DumpService`'s OPTIONAL code-page argument. A composition root that forgets it silently falls back to identity (the Audit #4 B27 shape). |
| T8 / T10 | LOW / INFO | CE-MODULE-VIEW | The AOBMaker symbol scripts are guarded only by a negative text pin. `GenerateAobWrappedXml`'s module parameter is never used (its script scans `process`), so the walker change and its pin cover a dead argument. The either-encoding clause is never run by a test. |
| T3 | MED | MODULE-NAME-UTF8 | The red tests exercised the new helpers, never `Fern.cpp` (which no test target compiles). Nothing pins that the three sites use them. `AnsiViewUtf8` has no test at all. |
| RIG-PRINT-NONASCII | LOW | MODULE-NAME-UTF8 | `run_version_evidence.py`, `sweep_title.py` and `dumpgate_case3.py` print `module_name` with a plain `print`. With a real non-ASCII name, a cp950 pipe raises `UnicodeEncodeError` at that line. |
| QM-1 / T6 | MED / LOW | UI-LEGACY-QMARK | A coordinate library saved under a `?`-derived key (`pok_mon` for `Pokémon.exe`) is stranded: refused under the old DLL, and a different key under the new one, with no migration and no notice. |
| QM-2 / QM-4 / QM-5 / QM-6 / QM-7 / T5 | LOW / INFO | UI-LEGACY-QMARK | Four gaps: (a) the refusal text outlives a later usable load; (b) the key-less state before the first connect still says "Added" and saves nothing; (c) the remedy text omits closing the game, and says "re-tick" where re-inject cannot help; (d) a real name with no file-name characters (`★.exe`) gets the old-DLL text and loops. The import-preview comment promises what a reconnect cannot give. Save-pose, duplicate and apply-import have no refusal tests. |
| QM-3 | LOW | UI-LEGACY-QMARK | `JudgeIdentity` treats any `?` name as fully unknown, so a legacy dump is never refused, even against an ASCII game name it cannot be. Treat `?` as a one-unit wildcard for a unit ≥ 0x80. |
| CEINJ-4 / T9 | INFO / LOW | CE-INJECT-ANSI | The bytes are computed in the UI's ACP, but the GAME decodes them (Locale Emulator: another ACP). An ASCII 8.3 form does not depend on the ACP, so prefer it. The production `AnsiPathBytes` (real `GetACP`, real `GetShortPathNameW`) is never run by a test. The generated-Lua check on CE's VM was run by hand and is not committed. |
| CEINJ-1 / CEINJ-2 | LOW / INFO | CT-INJECT-ANSI (+ BREADCRUMB) | The MRU slot's paths come from reg.exe in the console OUTPUT code page (OEM), not ANSI. So a non-ASCII folder never matches where OEM ≠ ACP (Western 850/1252). The self-heal also records OEM/ANSI bytes, and its trailing-separator strip eats a `0x5C` trail byte. The proposed fix is `chcp 65001` for UTF-8 output, to be measured first. |
| CEINJ-3 | LOW | CT-INJECT-ANSI | The refusal says "move the folder and re-tick". But `DLL_PATH` stays set, so the re-tick refuses again forever. Clear both paths on refusal so the next tick reaches the picker. |
| T1 / T4 | MED / LOW | CT-INJECT-ANSI | The "every probe hit sets both forms" check is satisfied by the PICKER line, so reverting the probe line would pass. `_dllAt`'s `fromAnsi` is untested. |
| T7 | LOW | PROXY-CONFIRM-EXE-KEY | The row was closed as fixed, but its second half (two games sharing an exe name share one record) is untouched. It is reopened as `[PROXY-CONFIRM-SHARED-EXE]`. |
| T11 | INFO | tooling | (1) Process note: `3e2f7d03` loosened the red regex (`attach` → `[Aa]ttach`) to match the emitted text. It is recorded here. (2) No gate runs `scripts/tests/*.lua`. Add one that runs `ce_lua53_host.py` when `out/ce_lua53` exists and reports SKIPPED otherwise. |

**Review findings, all fixed (2026-09-25), red → green per row:** CE-MODULE-VIEW `772f393c` → `897c9e57` (MODVIEW-5C-TRAIL UI side, T2, T8, T10); MODULE-NAME-UTF8 `9aad7007` → `62a073c2` (the 0x5C cut in `Methode::CeModuleNameUtf8`, T3, RIG-PRINT-NONASCII -- only `dumpgate_case3.py` lacked the reconfigure; the other two rigs already had it, so that half of the finding did not hold); UI-LEGACY-QMARK `1e2a89b5` → `99790726` (QM-1…QM-7, T5, T6); CE-INJECT-ANSI `29516429` → `964f3ff0` (CEINJ-4 -- also applied to the CE plugin's `NarrowForAnsiLoad`, T9); CT-INJECT-ANSI `e623c164` → `90fc94f5` + `374ac9be` (CEINJ-1 measured, CEINJ-2, CEINJ-3, T1, T4); T11 → gate 25 `check_lua_suites` (`2448a3f5`); T7 → `[PROXY-CONFIRM-SHARED-EXE]`, open. ⚠ **Process note:** `90fc94f5` was committed with `CtDllDiscoveryTests` red. The command chain used `;`, and grepping the test output for a summary line "succeeds" either way, so nothing stopped the commit. `374ac9be` fixed it within minutes: the new comment had pushed `pcall` out of that pin's 3-line window. Since then every commit is gated on an explicit `failed: 0`.

**Second skeptic review** (`wf_af037a8c-153`, 4 lenses, over the LOW rows and the MED review fixes; the digest is
`out/pathaudit/low_skeptics.json`). 27 findings: 1 HIGH, 4 MED. **All fixed (2026-09-25), row by row, red before
green;** a row that closes a test gap (the code was right) has its red measured by MUTATION instead, and its commit
records the mutation and what failed. ✅ The live checks ran 2026-09-25/26 (builds 3555-3558): all 18 PASS, each recorded on its own row; the plan is archived as [archive/path-shape-live-plan.md](archive/path-shape-live-plan.md).

| finding | sev | row | what |
|---|---|---|---|
| T-ALIAS-LEAF-PLUGIN / ALIAS-LEAF-METHODE / ALIAS-LEAF-UI / T-ALIAS-LEAF-UI / T-REALAPI-VACUOUS | **HIGH** / MED / LOW → ✅ `bc21def8` (red `428d943b`) | CE-INJECT-ANSI, METHODE-NO8DOT3 | **A regression from `964f3ff0` (measured).** A real 8.3 alias shortens the LEAF too (`UE5DUM~1.DLL`), and the game then maps our DLL under that name. That broke two things. (1) The CE plugin preferred the alias even for an ASCII path on C:, so every successful inject was reported as a manual map ("likely to crash"). (2) The UI generators' non-ASCII case: `load_mode` became `loaded:ue5dum~1.dll`, and the UI's loaded-module detection missed it. Every test alias kept the long leaf; the real-API test passed vacuously on null. **Fix:** never alias an ASCII path; when an alias is needed, shorten only the DIRECTORY and keep the long leaf. Use realistic fixtures, and make the real-API test assert the leaf. |
| COORD-CARRY-RESURRECT / T-QMARK-RESURRECT / T-QMARK-HASH-STABILITY | MED / LOW → ✅ `72aabd5f` (red `6a9221e3`) | UI-LEGACY-QMARK | "Clear all" deletes the main file, so the next connect carries the legacy library over AGAIN (the `[A1-COORD-RESURRECT]` shape). **Fix:** carry over only into a key that never had a library (no main file, no backups). Also pin the FNV key literally. |
| UNREAD-* (7) + DEPLOYOPTIONS-DOC / DIM-DEFAULT-FALSE | LOW / INFO → ✅ `41dbbf55` (red `1191412d`) | PRODUCTNAME-UNREADABLE | (a) `ReadOwner`'s fallback open shares Write, so a proxy held by a writer reads as NotOurs. (b) A partial Undeploy's "cannot read" note is wiped by the refresh. (c) The VM guard skips even when the selected type is already ours there, and drops the doubled-folder warning. (d) The result line counts unreadable skips as "another of our proxies". (e) Update All duplicates the note for the selected name. (f) Refresh ignores an unreadable file at another proxy name. (g) Two doc/contract items: the displaced `DeployVerdict` doc, and the `IsUnreadableDll` DIM defaulting to false. |
| UPDATEALL-DOUBLED-FAIL-OVERWRITTEN | LOW → ✅ `64dc5b17` (red `aeea38b2`) | RISKNOTE-WIPED (pre-existing) | In a doubled folder, a later type's success overwrote an earlier type's failure on a row the refresh preserves. |
| MRU-REL-MERGE / T-MRU-UTF8-SELFHEAL | LOW → ✅ `3c05a00a` (red `5eb4b134`) | CT-MRU-ZERO, CT-INJECT-ANSI | A RELATIVE recent-files entry (CE started with a relative table argument) is glued onto the previous one. The UTF-8 self-heal claim is guarded only by a text pin. |
| PARITY-NO-EXITCHECK / LUAGATE-SKIP-HIDDEN / T-PARITY-NO-EXITCHECK | LOW / INFO → ✅ `9aeb2045` (red `50addf6e`) | tooling | The parity gate accepts a CI gate line without its `throw`. A SKIPPED Lua gate is counted as a pass in `check_all`'s summary. |
| T-SEIN-MIRROR-UNTESTED / MIRROR-WS-DIVERGE | LOW / INFO → ✅ `954dc694` (red `e1d65466`; the InitProcessMirror case by mutation) | SEIN-TRAILING-SPACE | `InitProcessMirror` itself is never run by the test. The UI mirror adds an `IsNullOrWhiteSpace -> unknown` step the DLL lacks. |
| T-TRAINER-APOS-NOCOMPILE | LOW → ✅ `3f3f9840` (by mutation) | TRAINER-APOSTROPHE | The emitted literal is checked by text only; it should be compiled on CE's VM. |
| T-WALKER-PIN-DROPPED / T-STALE-DOCS | INFO → ✅ `3cbaf14e` (the pin by mutation; DeployVerdict's doc in `41dbbf55`) | CE-MODULE-VIEW, docs | Nothing pins that the GWorld-walk export's module argument stays unused. Stale docs: `AnsiPathBytes`' order, the `Methode.cpp` comment. |

**Third skeptic review** (over the second-round fixes `9a034438..3cbaf14e`, one agent at a time: product code, then
tests). Product code: 3 findings, all LOW; nothing HIGH or MED. The C# / C++ ANSI-path twins and the UI / DLL log-folder
twins agree, and none of the new C# relies on reflection. Tests: 6 gaps (3 LOW, 3 INFO), no live bug -- each a
one-line mutation every test passed. Fixed row by row, red before green (a test gap's red by mutation).

| finding | sev | row | what |
|---|---|---|---|
| UNREAD-NOTE-DOUBLED-OTHERNAME | LOW → ✅ `1f9e9543` (red `a926f00d`) | PRODUCTNAME-UNREADABLE | Since the refresh names an unreadable file at ANY proxy name, Deploy's skip note and Update All's note repeat the sentence for a non-selected name, and a PRESERVED row (Update All, a failure in the same folder) names no file at all. The stub's refresh wrote only the selected-name sentence, so no test saw it. **Fix:** decide at note time from what the row already says. |
| CHECKALL-PESLOTS-SKIP-COUNTED-OK | LOW → ✅ `6ed4585a` (red `58f29232`) | tooling | `check_processevent_slots` says `check_processevent_slots: SKIP -- no vendored templates` (always, on CI: `vendor/RE-UE4SS/` is gitignored), which `classify` counted as a run. **Fix:** accept a `<gate>: SKIP` last line too, with a control. |
| MRU-RELATIVE-SELF-MATCH-SHADOWS | LOW → ✅ `3e2155af` (red `6017c6aa`) | CT-MRU-ZERO (from `3c05a00a`) | A relative `UE5CEDumper.CT` entry, now its own entry, is matched first; its folder is empty, and the loop stops, so a later absolute entry is never tried. **Fix:** skip a match with no folder. |
| T3-MRU-PROBE-CALL-UNPINNED | LOW (tests) → ✅ `5853ab6b` (by mutation) | CT-MRU-ZERO | The suite calls `ue5_probeRecentFiles()` itself; nothing pins that the `.CT` still does (the C# pin's `if not DLL_PATH then` is met elsewhere). Deleting the call passes everything. |
| T3-SEIN-M2-PRESET | LOW (tests) → ✅ `bbd11685` (by mutation) | SEIN-TRAILING-SPACE | "M2 the folder is ready" is preset true by the fixture, so deleting `s_processDirReady = true` in `InitProcessMirror` (retention then never runs) passes. |
| T3-METHODE-FOLDER-ALIAS-UNTESTED | LOW (tests) → ✅ `61f50310` (red `a08a0192`) | CE-INJECT-ANSI / METHODE-NO8DOT3 | The plugin builds the FOLDER alias inline in `Methode.cpp`, which no test target compiles; a revert to the file alias passes every test. **Fix:** a pure `Methode::FolderAliasOf` in `Methode.h`, tested with a fake lookup. |
| T3-MRU-NEGCTRL-DUPLICATE / T3-MRU-LIFT-SILENT-SKIP | INFO (tests) → ✅ `026d3e36` (by mutation) | CT-MRU-ZERO | The extension rule's negative control repeats an old case, so dropping its dot or anchor, or the `.cetrainer` rule, passes; and a failed lift of `_slot` silently drops the end-to-end checks. |
| T3-READOWNER-NO-READER-CONTROL (+ the production-alias test's zero-assert pass) | INFO (tests) → ✅ `c51a0c45` (by mutation) | PRODUCTNAME-UNREADABLE, CE-INJECT-ANSI | No test holds a plain concurrent READER, so `FileShare.None` in the fallback open passes; the real-API alias test passes with no assertion where `%TEMP%` has no 8.3 names. |

**Fourth skeptic review** (over the third-round fixes `da3cdc3e..c51a0c45`, one agent, both lenses; it ran four of its
mutations on CE's VM). 1 LOW in the product, 6 INFO test gaps; nothing HIGH or MED. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R4-MRU-RELATIVE-SUBFOLDER-SHADOWS (+ R4-MRU-SELF-NO-BREAK-PASSES) | LOW → ✅ `17cb811e` (red `acdfede5`) | CT-MRU-ZERO | The third-round fix skips only a relative entry with NO folder: `sub\UE5CEDumper.CT` (CE started as `cheatengine.exe sub\UE5CEDumper.CT`) still stops the loop, probes `sub\` against CE's current folder, and a hit would self-heal a RELATIVE folder into `dll-path.txt`. Deleting the `break` also passed (newest vs oldest entry). **Fix:** a folder counts only when it is absolute, for the self and the top slot, and the self-heal records only an absolute folder. |
| R4-UNREAD-PARSE-FIRST-SENTENCE-ONLY / R4-UPDATEALL-SHORT-NOTE-NAME-UNPINNED | INFO (tests) → ✅ `2a66d61f` (by mutation) | PRODUCTNAME-UNREADABLE | No test has two separate `Cannot read … here (` sentences (the refresh writes that when the selected and another name are both unreadable), so `while` → `if` passed; and `Not updated: <name>.` → `Not updated.` passed. |
| R4-SHORTDIROF-IDENTITY-PASSES | INFO/LOW (tests) → ✅ `c6bfefd1` (by mutation) | METHODE-NO8DOT3 | `%TEMP%` here is already 8.3-legal, so `ShortDirOf` returning its input passed all 7 checks. **Fix:** a non-8.3 subfolder, compared with an independent `GetShortPathNameW`. |
| R4-MRU-PROBE-PIN-SURVIVES-COMMENT-OUT | INFO (tests) → ✅ `d7a53411` (by mutation) | CT-MRU-ZERO | The call-site pin finds a commented-out call (`-- if not DLL_PATH then …`). **Fix:** anchor it to a line start. |
| R4-CLASSIFY-NEGCTRL-CASE-ONLY | INFO (tests) → ✅ `3276b7ea` (by mutation) | tooling | The classifier's negative controls are lower case only, so `re.search`, a dropped `\b` or a `.*` prefix passed. **Fix:** upper-case controls that must stay `ok`. |

**Fifth skeptic review** (workflow `wf_173985a5-eaa`, one agent at a time: a product and a tests reviewer, then one
refuter per finding; over `790d99d7..3276b7ea`, the shared-exe fix and the fourth-round fixes). 13 raised, 13
confirmed: 4 LOW, 9 INFO; nothing HIGH or MED. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R5-01 + R5-T-SUGGEST-INJECTED-NOTE-WRONG-RECORD / -NOTE-WITHOUT-RECORD / -REMEMBERED-DROPPED | LOW → ✅ `26c6b8ee` (red `b50422b8`) | CONFIRM-SHARED-EXE | The Suggested note always says "the confirmed-working record is not used", also for a name with only an INJECTION record -- it claims a record that does not exist. Tests only matched a substring; no pair without a record; the per-game "last used" pick (folder-keyed, kept) unchecked. |
| R5-T-SHARED-DEPLOY-SELECTED-SUBSET / -NOTE-WITHOUT-SUBSTITUTION / -CANCEL-LINE-UNPINNED / -SAMEFOLDER-CONTROL-UNREACHABLE | LOW (tests) → ✅ `3f52d018` (by mutation, one per test) | CONFIRM-SHARED-EXE | Deploy's ambiguity is over the LISTED games, but the test ticks both; no shared name without a substitution; the cancelled line's count unpinned; the "same folder" control is one game and cannot reach its `Distinct`. |
| R5-03 | INFO → ✅ `9f9756ff` (red `6e0f1891`) | CONFIRM-SHARED-EXE (maintainer's "mark ambiguous" carried over) | The Load column is exe-keyed too (`Logs\<exe stem>`), so it credits one game's load to every game of that name while the Suggested column says the name cannot be attributed. **Fix:** say so on the Load text for a shared name. |
| R5-02 + R5-T-MRU-TOP-SLOT-POSITIVE-UNTESTED | LOW → ✅ `88509173` (red `0284ec74`) | CT-MRU-ZERO | A relative entry now dropped still gets the old reasons: "has no UE5CEDumper.CT in it" / "CE reported no recent files" -- false, in the failure dialog and the log. And the top slot's positive case (a renamed table, absolute) is untested. |
| R5-04 + R5-T-WRITER-GUARD-PIN-SURVIVES-COMMENT-OUT | INFO → ✅ `49d4dd93` (red `657955ab`) | CT-MRU-ZERO | A RELATIVE line an older `.CT` wrote into `dll-path.txt` is still read as a breadcrumb (probed against CE's current folder) and carried forward by both writers (the `.CT` keep loop, `DumperDllPathStore`). The writer's guard is pinned by raw text only. |

**Sixth skeptic review** (workflow `wf_9401c10a-2d7`, one reviewer, then one refuter per finding; over the fifth-round
fixes `b50422b8^..49d4dd93`). 6 raised, 6 confirmed: 1 LOW (a regression from R5-04), 5 INFO. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R6-01 | LOW → ✅ `83070d9d` (red `cf475e6d`) | CT-MRU-ZERO (from `49d4dd93`) | **Measured on CE's VM.** Both dll-path.txt writers check "absolute" BEFORE stripping trailing separators, so a DLL folder at a drive root, `E:\`, is written as a bare `E:` -- which every reader now drops as relative. The self-heal and the picker then never stick, and UE5DumpUI started from `E:\` rewrites the file on every start. **Fix:** keep the root separator in both writers; both readers take a legacy bare `X:` as that drive's root. |
| R6-02 + R6-06 | INFO → ✅ `55b644f0` (red `b305af6e`) | CT-MRU-ZERO | When every recorded line is dropped, the breadcrumb slot says "no folder recorded yet" -- false. And the chunk-level `_crumbs = ue5_readBreadcrumbs(...)` is pinned only by a substring. |
| R6-04 | INFO (tests) → ✅ `0775479d` (by mutation) | CT-MRU-ZERO | No control that a list with NO UE5CEDumper.CT still says "has no UE5CEDumper.CT". |
| R6-03 + R6-05 | INFO → ✅ `9f225dad` (red `d3a5c79a`) | CONFIRM-SHARED-EXE | The Load column (150 px) shows ~18 characters, so a mark appended after "loaded 2026-09-25" is clipped away (the Suggested column's too); and `SharedLogFolders` groups by LOG folder ('Game .exe' and 'Game.exe' share `Logs\Game`), so its mark must not say "shared exe name", and its test reaches neither the same-folder nor the trimmed-name case. |

**Seventh skeptic review** (workflow `wf_0081ac66-461`, over the sixth-round fixes `cf475e6d..9f225dad`). 6 raised, 6
confirmed, all INFO (test pins, one tooltip, one column width); nothing LOW or above. Fixed in three rows.

| finding | sev | row | what |
|---|---|---|---|
| R7-01 + R7-02 | INFO (tests) → ✅ `1cffaa01` (by mutation) | CT-MRU-ZERO | The chunk's `ue5_breadcrumbSlots(_appData)` call is still pinned by a raw substring (a commented-out call passes); the slot test has one absolute line (the older-entry loop is unpinned) and no header-only file (the `#` guard on the dropped count is unpinned). |
| R7-03 + R7-04 | INFO (tests) → ✅ `62b6b089` (by mutation) | CT-MRU-ZERO | The C# drive-root test passes on Load's fix alone (no raw-line assert) and its no-rewrite check depends on timing; the lower-case root (`e:\`, legacy `e:`) is untested on both sides. |
| R7-05 + R7-06 | INFO → ✅ `85a61a2d` | CONFIRM-SHARED-EXE | With the tag leading, a shared row's Load shows 'shared · loaded 20' -- the date is cut (widen the column); the Suggested tooltip names the import table as a source (it only annotates) and omits injection. |

**Eighth skeptic review** (workflow `wf_41d4c1ab-5e4`, over the seventh-round fixes `1cffaa01..85a61a2d`). 1 raised, 1
confirmed, INFO. The seventh round's width fix measured the wrong font, so it did not do what it said.

| finding | sev | row | what |
|---|---|---|---|
| R8-01 | INFO → ✅ `8f1df50c` (red `819882bd`) | CONFIRM-SHARED-EXE (from `85a61a2d`) | **Measured from the sources at the pinned versions.** The grid's `FontSize="12"` never reaches a cell: the DataGrid Fluent theme sets `DataGridCell` to 15 px (Inter, `WithInterFont`) with 12 px margins, so a 210 px Load column has ~186 px for text and `shared · loaded 2026-09-25` (~201 px) still lost the day. A trailing `(stale)` never showed at any width we used, so an old load read as a recent one. **Fix:** marks lead (`stale · loaded <date>`), the column is 240, and the header tooltip explains both marks. |

**Ninth skeptic review** (workflow `wf_6619499e-4a3`, over `85a61a2d..` -- R8-01, the NuGet upgrades, the UI-SPACE
layout, the twin rig). 6 raised, 6 confirmed: 1 MED, 1 LOW, 4 INFO. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R9-01 | MED → ✅ `061afafa` (red `2a33372b`) | UI-SPACE (from `aab7263b`) | **Measured by the refuter** (a harness laying out the real MainWindow at 225 %, grid 846.7 DIP): the Snapshot row floors 110 / 350 sat 3 DIP from binding by default, and opening the Noise picker (the last Auto row) overflowed by 299 DIP -- its grid and buttons off the window, no collapse could free them. **Fix:** `SnapshotPanel.RowFloors(room)` caps both floors at the room the Auto rows leave, in proportion, re-applied every layout pass. On screen: default unchanged; Noise open shows its buttons. |
| R9-05 | LOW → ✅ `d81059af` (reproduced first) | CONFIRM-SHARED-EXE rig | `shared_exe_twin.py make` refused any relative path ("not one volume": an unresolved path has no drive letter) and could leave a half-built twin. **Fix:** resolve, compare `st_dev`, remove the twin on a failed link. |
| R9-02 | INFO → ✅ `15de25e3` (red `604b9a59`) | CONFIRM-SHARED-EXE | The longest Load text, "shared · stale · loaded <date>", needs ~272 px at the cell's 15 px Inter; 240 cut the date. **Fix:** 280, pinned with the exact string. |
| R9-03 | INFO → ✅ `fb1c13ab` | CONFIRM-SHARED-EXE | `DetectedGame.LoadObservation`'s comment still gave the pre-R8-01 "(stale)" text. Comment only. |
| R9-04 | INFO (tests) → ✅ `1438f634` (by mutation) | UI-SPACE | `PanelSpaceBudgetTests` pins weaker than claimed (parent-only, "!= Wrap", a proximity regex). Now every ancestor, NoWrap, the scroller Disabled, the real assignment with comments stripped; three mutations caught. |
| R9-06 | INFO → ✅ `e859a8fd` | NuGet (Avalonia 12.1.3) | `InputLayerFaultClassifier`'s TextBox clipboard IL read was 12.1.1's; 12.1.3 catches the expected clipboard exceptions itself. Re-read with ilspycmd; the trade holds; comments updated. |

**Tenth skeptic review** (workflow `wf_0fce41af-86a`, over the ninth round's fixes and the `[SCAN-EARLY-TRIGGER-CONTAINED]`
fix + rigs). 7 raised, 5 confirmed (1 LOW, 4 INFO), 2 refuted. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R10-02 | LOW (tests) → ✅ `b5f084f7` (by mutation) | SCAN-EARLY | The DLL case covered only a module gone BEFORE the scan; a pin that took no reference, or one that over-released, passed (reproduced). Now the module stays loaded after a scan, and a test-only seam frees it DURING one: no fault, pattern found, unmapped on return. Mutations (a) / (b) caught. |
| R10-03 | INFO → ✅ `4e5a0c8b` | SCAN-EARLY | The pin's lifetime trade was undocumented: the scan's FreeLibrary can be the last one, so DETACH may run on the scan thread (measured by the refuter). Comment only. |
| R10-04 | INFO (tests) → ✅ `c19f0e4d` (by mutation) | R9-01 | `Matches("RowFloors\\(")` was satisfied by the declaration; the call is pinned now. |
| R10-06 | INFO → ✅ `69694800` | R9-02 | `SharedTag`'s doc still said the Load column shows ~18 characters. Comment only. |
| R10-07 | INFO → ✅ `98940f39` | SCAN-EARLY rig | The rig could not tell a tree-built proxy from dist's (same stamp); it now prints the SHA per launch and takes `--expect-sha`. |
| R10-01 | refuted (INFO at most) → folded into `98940f39` | SCAN-EARLY rig | No false PASS is reachable (a survivor gives a visible FAIL); the docstring's "confirmed gone" is now enforced -- a survivor stops the run. |
| R10-05 | refuted | R9-04 | Requiring an explicit `HorizontalScrollBarVisibility="Disabled"` is a deliberate pin, not a spurious failure. No change. |

**Eleventh skeptic review** (workflow `wf_9384814d-de6`, over the tenth round's fixes). 4 raised, 4 confirmed: 1 LOW, 3
INFO -- all in tests and the SCAN-EARLY rig; no product code. Fixed row by row.

| finding | sev | row | what |
|---|---|---|---|
| R11-01 | LOW → ✅ `276314a9` (reproduced first) | SCAN-EARLY rig | `--expect-sha` was compared with the 12-hex display: the correct full SHA was refused, `""` skipped the gate, one hex char accepted ~1/16 wrong binaries. Now a prefix of the full digest, 8-64 hex, validated. |
| R11-02 | INFO → ✅ `ca33bad9` | SCAN-EARLY rig | The binary was checked once, before launch 1; a redeploy between launches would have joined the clean count. Now re-checked before every launch, a change stops the run. |
| R11-03 | INFO (tests) → ✅ `38e14bb4` (by mutation) | R9-01 | The writes matched "MinHeight =" with any value, so a fixed floor passed. Now RowFloors' result is pinned into both writes. |
| R11-04 | INFO (tests) → ✅ `a5a9d7a6` (by mutation) | SCAN-EARLY | A leaked pin read as "no usable DLL" (the precondition). Candidates are now qualified with no scan, and "unmaps after the owner's free" is its own check. |

**Twelfth skeptic review** (workflow `wf_4e2ae682-b6e`, over the eleventh round's fixes). 3 raised, 3 confirmed, all INFO,
all in tests and the SCAN-EARLY rig. Fixed row by row. **The loop stops here:** rounds 11-12 found only test and rig
strength issues; the product code has not changed since round 10's fixes, and build 3559 ships it. A thirteenth round
is the maintainer's call. **The maintainer's answer (2026-09-26): no thirteenth round.**

| finding | sev | row | what |
|---|---|---|---|
| R12-03 | INFO (tests) → ✅ `0bb948ef` | SCAN-EARLY | After R11-04's split, a candidate without a code section was picked (and failed) and its reloaded handle leaked. The code-section check is qualification now; the handle is freed on every path. |
| R12-02 | INFO (tests) → ✅ `84787891` (by mutation) | R9-01 | The handler's guard, Auto-row sum and filter were unpinned; four one-token mutations brought R9-01 back green. All four pinned and caught. |
| R12-01 | INFO → ✅ `b9d9cf64` | SCAN-EARLY rig | A copy could land between Popen and the loader mapping the proxy (~15-25 ms, measured), and main hashed three times. Now one hash per decision, and a second one after connect proves the mapped binary. |

**Found during the S5 live pass (2026-09-25, build 3558):** `[UI-TOOLTIP-RIGHT-THIRD]` | LOW | ✅ CLOSED 2026-09-26 --
**an artefact of synthetic input, not a UI bug.** The maintainer hovered the Snapshot "Per-game quota" box with the real
mouse and its tooltip showed. Nothing to fix; the R6-03 / R7-06 / R8-01 tooltips are reachable. What stays true is the
measurement below: computer-use's hover shows no tooltip past physical x ≈ 2560 on this screen, so a tooltip check there
needs the control moved left first, or the maintainer's mouse (working-lessons §3.wb). The original record:
On the 3840x2400 laptop at 225 % (1707 DIP wide; `GetDpiForSystem` and `GetDpiForMonitor` both 216,
one monitor), NO tooltip appears for a control whose position is past ~1138 DIP from the screen's left edge (physical
x ≈ 2560, two-thirds of the width); left of it every tooltip shows. Measured with computer-use (synthetic input), staged
builds, hovering from outside each time:
- shows: Snapshot "Auto detect Engine/System noise" (x ≈ 1080 DIP); Proxy Deploy Force Overwrite; the Proxy Deploy
  "Loaded?" header tooltip once its column is dragged left to ~1120 DIP, and on 3557's own TextBlock header too.
- never shows: Snapshot "Per-game quota" (~1505 DIP), also with `ToolTip.Placement="Bottom"`; the "Loaded?" /
  "Suggested proxy" headers where they sit by default (~1320 / ~1585 DIP); even a style-set tip on the Status header
  past ~1140 DIP, while the same header shows it on its text at ~1115 DIP.
- same on 3557 (Avalonia 12.1.1) and 3558 (12.1.3): not a regression from tonight's upgrade. Clicks there work (the
  headers sort).
So the explanation tooltips of R6-03 / R7-06 / R8-01 are unreachable at the default column widths on this screen, and
so is every right-hand tooltip. **To decide:** hover the Snapshot tab's Per-game quota box with the real mouse. If its
tooltip shows, this is an artefact of synthetic input -- close the row. If not, it is a real Avalonia popup placement
issue at 225 % and needs a repro against Avalonia upstream (a two-control window, one each side of the line). A first
attempt to fix it in the DataGrid (`204e4907`, withdrawn in `eaf7467b`) blamed the header markup; position was the
confounder. Lesson: working-lessons §3.wb.

**Found during the live pass (outside `[PATH-SHAPE]`):** `[SCAN-EARLY-TRIGGER-CONTAINED]` | LOW | ✅ FIXED 2026-09-26 `016a0269` (red `8a8d05ec`) + **live red→green** (`tools/verify/scan_early_live.py`, below); ✅ **repeated on published 3559** (2026-09-26): 5/5 clean, proxy `618fcc388e66` accepted by its full SHA (`--expect-sha`), `gobjects_method=aob` on every launch, trigger at 0.8 s (`out/scan_early_green_3559.log`).
Measured 2026-09-25 on build 3555, DumperTest51 Shipping + the `version.dll` proxy: a `trigger_scan` sent ~1 s after launch
(the S1 rig's first version) logged `RunScan: UNCAUGHT non-standard exception — contained` in 4 of 5 launches
(`GOBJ_ES53_1: 37 match(es), none validated`, GObjects Num ~546: the engine was still booting). `Routine::RunThreadGuarded`'s
`catch (...)` contained it (under `/EHa` that includes an access violation) and the game survived. But the scan was never
retried: `get_pointers` stayed `not_found` until another `trigger_scan`. The launch that happened to scan ~3 s after start
succeeded. The UI's Scan is a manual button, so a user needs an early click to hit this. **To find out:** which read escaped
the guarded memory readers during an early `UE5_Init`; and whether the UI should say "the game may still be loading --
scan again" when a proxy-mode scan finds nothing. Logs: `%LOCALAPPDATA%\UE5CEDumper\Logs\DumperTest51遊戲-Win64-Shipping\`,
`…\Tony's&Jerry-Win64-Shipping\` (scan-0 / pipe-0, 21:24 and 21:31). The rig now waits 15 s and retries. **Where it stops** (a lead
from the local LLM over the 63 KB archived scan log, then checked line by line against it): `FindGObjects`' hint
`GOBJ_G42_2` matched once and did not validate (the engine had not filled GObjects), the full scan's batch 1 gave 37
`GOBJ_ES53_1` candidates, none valid, then a run of per-pattern `AOBScanAll` calls (0 matches each) ran to
21:31:12.008 -- and the exception is logged at 12.009. So the uncontained read is in the step `FindGObjects` takes after
those scans, which logs nothing before it fails. Archived logs: `scan-20260925-213112.log` / `pipe-20260925-213411.log`
in the Tony's&Jerry folder. **Found (2026-09-26):** the step after those scans is `ScanForTarget`'s multi-module fallback, `Macht::AOBScanAllModules`: it snapshots `EnumProcessModules`, then `AOBScanAll(pattern, m.base)` read each module's PE headers and code with no guard and no reference on the module, so a DLL the booting engine freed in between was read after it was unmapped -- each module scan logs only when it ends, hence the silent 1 ms before the exception. **Fix:** `AOBScanAll` takes a reference (`GetModuleHandleExW` from the base) on any module other than the exe for the length of its scan, and skips a module already gone. Red→green in `dll_core_test` (a System32 DLL loaded, a pattern cut from its code found in it, freed and checked `MEM_FREE`, then scanned: red faulted, green returns nothing). **Live red→green (2026-09-26, `tools/verify/scan_early_live.py`, the DumperTest51 fixture with a version.dll proxy, `trigger_scan` 0.8-0.9 s after launch, five launches each):** red on dist 3558 (proxy `33c4372d300d`): 0/5 clean, every launch `RunScan: UNCAUGHT non-standard exception — contained`, `gobjects_method=not_found`. Green on the fixed tree's proxy (`build_dll.py --targets UE5Dumper_Proxy`, `070adbf94f72`, build stamp still 3558): 5/5 clean, and `gobjects_method=aob` on every launch -- the early scan now FINDS GObjects. So the row's "finds nothing that early" half was the fault itself, and the UI question it raised ("the game may still be loading -- scan again"?) is moot unless a real game shows an early scan that ends empty without a fault. Logs: `out/scan_early_red_3558.log`, `out/scan_early_green_tree.log`.

**Found while adding T11's gate (outside `[PATH-SHAPE]`):** `[CI-GATE-DRIFT-2026-09-25]` | MED | ✅ 2026-09-25 `c2835edc` (red `d14cf364`). Nine gates that `tools/check_all.py` runs were never added to `.github/workflows/ci.yml`. They were appended after `854cd406` closed the previous drift on 2026-09-06: `crc_oracle_selftest`, `check_processevent_slots`, `check_property_family`, `check_ce_untick_placement`, `check_badge_prime_symmetry`, `check_ce_idlewait_scope`, `check_clipboard_delivery`, `check_json_default_ignore` and `check_session_gate`. So a PR could break any of them and CI would stay green. `check_all.py`'s own docstring already said "nothing enforces that". **Fix:** add the nine to CI, and add `tools/check_ci_gate_parity.py` as a gate in BOTH lists, so the drift cannot recur silently.


| id | sev | status | what | where |
|---|---|---|---|---|
| `[R7-B-01]` | MED | ✅ `1d0cfaba` | UE 5.0-5.3 default to `gc.PendingKillEnabled=True`, so MarkAsGarbage sets RF_PendingKill (0x20000000) + item PendingKill (1<<29), not the Garbage bits; `[garbage]` missed it on every stock 5.0-5.3 title. Gated to 500-503; both bits must agree when the item flags read. **Live PASS red→green 2026-09-25 on UE 5.1 (DumperTest51), both item layouts** (`docs/archive/review7-live-plan.md` sessions 1-3, rig `tools/verify/r7_destroy_then_walk.py`, evidence `out/r7live/b01/`). `K2_DestroyActor` on the live `BP_ThirdPersonCharacter_C`; its `CharMoveComp` then reads ObjectFlags `0x20040048` through `ReadProcessMemory` (RF_PendingKill set, RF_Garbage clear: the 5.0-5.3 default path, before `0x00040048`). GREEN (dist DLL `a32cb03d`, Shipping 24-byte item and Development 32-byte item): the capsule's `PhysicsVolumeChangedDelegate` / `OnComponentBeginOverlap` read `[CharMoveComp::PhysicsVolumeChanged [garbage]]` / `[CharMoveComp::CapsuleTouched [garbage]]` on all 3 walks (untagged before the destroy). RED (`1d0cfaba` reversed, staged `192fb171`): the same flags, both bindings untagged on all 3 walks. ⚠ **Not reached on a stock UE 5.3 build:** ThirdPerson53 (`Release-5.3-CL-29314046`) is detected as **504** (the `CMC::GravityDirection` marker, which stock 5.3 already has), so the same destroy leaves both bindings untagged there -- filed as `[R7-X4]`. | `Grimoire.h` `IsWeakTargetGarbage` |
| `[R7-D-02]` | MED | ✅ `80474680` | Dump All kept the double-posting `Progress<T>` sink, so its last report replaced the final status (error count, "wrote no classes") on every run. The Dump Explorer parse had the same shape. Both now go through `StatusProgress` (`For<T>` added). **Live PASS red→green 2026-09-25** (repackaged DumperTest 5.4 Shipping, 24,518 objects; `out/r7live/d02/`, `out/r7live/s17_green.txt`). Dump All, three exports each (the first after a UI launch, a second launch, and a later one in that session). GREEN, AOT UI 3550 `133c75b3`: every status ends `Dumped 3,872 classes (9.8 MB) to d02_C#.jsonl`, the count the log line gives (`3872 classes, 0 errors`). RED, build 3549's UI (`c88ca562`, JIT, via `dist_swap.py`): every one ends `Done — 3872 classes (3872/3872)` -- the service's last report over the formatter's line, **3 of 3**. Dump Explorer ⤓ Last export, three loads each: green ends `Loaded. Connect a game and click "Re-check live"…` 3/3; the pre-fix race (`Parsing dump… N rows` last) did not reproduce, **0 of 3**, so that half rests on the `UsmapExportServiceTests` pins. | `MainWindowViewModel.ExportDumpAllAsync`, `DumpExplorerViewModel.LoadFromPathAsync` |

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND9-03]` | ✅ **FIXED + LIVE-VERIFIED, build 3687** (was FIX) | M | ✅ red `d8f69461`; green `bf034ead`. **Live, build 3687** (`vnd9_live.py` P4, DumperTest Shipping 5.4, DumperTest56 and DumperTest58 Shipping): FIRE `KismetStringLibrary::Conv_IntToString(42)` on its class default object returns `str_results [{name ReturnValue, off 8, text "42", read true}]`. `Ubel::ReadStringResults` / `ReadStringResultsFor` read each return / out string's text from the post-call buffer (the function's own parameter chain: `ResolveFunctionInfo` reads no parameters), skipping the slots `str_params` filled; `invoke_function` sends them as `str_results` after a call that returned 0; `DecodeParamValue` prints the text quoted, `(unreadable)` when it did not read. dll_core_test 1476 checks, 0 failures (red: 1); C# 7441 passed, 0 failed (red: 5). **Live check owed:** FIRE `KismetStringLibrary::Conv_IntToString` (static, on its class default object) shows `ReturnValue (return) = "42"`. Was: Pipe FIRE shows a returned or out string (FString / FUtf8String / FAnsiString) as its 16 raw header bytes; the CE route shows the text. The DLL reads the strings after the call and sends an additive key; `DecodeParamValue` prints it. Never free the engine's buffer. | `Fern.cpp`, `InvokeParamDialog.cs`, `pipe-protocol.md` |
| `[VND9-05]` | ✅ DONE 2026-11-19 | S | Build 3772, as vendor audit #10's `VND10-A2` corrected it, once `5.9.0-preview-1` was tagged: a `"5.9."` needle heads `kVersionNeedles` with `kVersionDetectLogicRev` 11 → 12 (a corpus sweep, `tools/verify/needle_sweep/`, found no exe that reads differently); "UE 5.9" in the override list (its test now reads the DLL's ceiling); `/Script/CascadeRuntime` in the three engine-package lists. **No `case 509`**: the ProcessEvent table holds measured rows only, and no template or fixture PDB measures 5.9; the fallback extrapolates 508's `0x250` and says so. Live: verification-register.md `[VND9-05]`. | `VersionNeedleScan.h`, `Grimoire.h`, `Aura.h`, `DumpAllService.cs`, `engine_paths.py` |

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND584-02]` | ✅ **FIXED + LIVE-VERIFIED** (was breaking) | S | **FIXED in build 3650** (red `8167122b` / green `98241a2e`): `ue5_dissect.lua` types Soft / SoftClass / Lazy as `vtQword` like Weak; Interface stays a pointer (its first 8 bytes are the UObject*). dissect_test.lua 360 checks, 0 failures (red: 3). **Hex half, 2026-10-27, after build 3654** (red `ecb7eb07` / green `e58998b0`; build 3655): 3650's "8 hex bytes" never reached the screen -- a `vtQword` element is UNSIGNED DECIMAL unless its DisplayMethod says otherwise (CE's `TStructelement.create` default), so a weak pair read as one meaningless number. The four FWeakObjectPtr-led types, Weak included, now set `DisplayMethod = 'dtHexadecimal'`, as the CE-XML (`ShowAsHex`) and CSX (`hexadecimal`) exports show them; any other spelling is dropped silently by CE (RTTI set inside a bare try/except), so the test pins the name. dissect_test.lua 371 checks, 0 failures (red: 4), also on CE's Lua 5.3 VM. **Live 2026-10-27, DumperTest 5.4 Shipping `-DumperTestWeakGarbage`, build 3654 DLL, CE 7.7** (the worktree's script through `ce_lua_eval.py`, each row rendered by CE's own `getValue`, which the dissect tree draws with): `Soft_Mesh` `00000000` (its weak half is unresolved), `WeakToGarbage` `61300005FD2` = index 0x5FD2 / serial 0x613 (decimal would be 6678674169810), DisplayMethod read back `dtHexadecimal`; the Int64 controls stay `dtUnsignedInteger`. No window screenshot (the CE grant was declined). **Delegate half, same day** (red `54b15735` / green `ad4b5b8e`; build 3655): a DelegateProperty row is its bound object's weak pair in hex, at offset + the DLL's DelegatePad (`DelegatePadFromElementSize` over both FName widths: 16 / 20 -> +0, 24 / 28 -> +8 in build 3655; `[DELEGATE-PAD-ALIGN]` below corrects the padded sizes to 24 / 32 and adds the 4-byte FName's 12), as the CE-XML / CSX exports place it; any other ElementSize keeps the field offset and the row names the size. dissect_test.lua 394 checks, 0 failures (red: 8). **Live, DumperTest 5.4, build 3654 DLL, CE 7.7**, `Del_Unicast` bound to the actor: Shipping (ElementSize 16) at field+0, `5D500005FAD`; Development (ElementSize 24, `delegate_pad` 8 on the wire) at field+8, `5F100006285`, while field+0 -- where the row used to sit -- is the detector's `0`. **Multicast half, same day** (red `680b1ed1` / green `de384998`; build 3655): a multicast row is its InvocationList.Data pointer at offset + DelegatePad (base 16, FName-independent: 16 -> +0, 24 -> +8), as the CSX export hangs its InvocationList pointer; UE4 <= 4.22's `MulticastDelegateProperty` gets a TYPE_MAP row (a pointer, where it fell to the unknown-type dword -- not measured on such a title); sparse delegates are untouched. dissect_test.lua 415 checks, 0 failures (red: 5). **Live, DumperTest 5.4 Development**, `Multicast_Inline` (ElementSize 24, `delegate_pad` 8, 1 binding): the row at field+8 renders `P->234272F7F80`, the DLL's `array_data_addr`; field+0 is the detector's `0`; element [0] through that pointer is index 0x6285 / serial 0x5F0, the actor `Del_Unicast` is bound to. Shipping's multicast side (pad 0, the row where it always was) rests on the test. | `scripts/ue5_dissect.lua` |
| `[VND584-08]` | ✅ **FIXED** (was latent) | S | **FIXED in build 3651** (red `5def7693` / green `347326c7`): `ProbeSoftPathShape` latches the SoftObjectPath struct's PropertiesSize; the payload, the envelope and the AssetName's place come from it (`DynOff::SoftObjectPathPayloadFor` / `SoftPathFNameStrideFor`), sizeof(FName) only as the fallback. dll_core_test SOFTPATH (red: 2 -- env 8). Live no-regression, DumperTest 5.4 Shipping, build 3651: `DetectSoftPath: ... AssetPath, 32 bytes`, envelope +0x08, `Soft_Mesh` reads `/Engine/BasicShapes/Cube.Cube`. Residual, latent: on an outlined-number build `ReadFName` still reads Number at +4, which there belongs to the next field. | `Ubel.cpp`, `Grimoire.h` |
- ✅ `[LW-EMPTIED-CONTAINER-REFRESH]` **FIXED 2026-10-27** (red `c5fd9ceb` / green `fb2a8a60`). Was: `RepopulateContainerView` ignores a container whose count dropped to 0, so a Refresh of
  an emptied array, map or set keeps the old rows, label and status (found by `[WALK-REFRESH-SCALAR-SHRINK]`). S.
- ✅ `[CLASSSTRUCT-DISCONNECT-ERROR]` **FIXED 2026-10-27** (red `0b13f6b9` / green `55df2b3c`). Was: ClassStruct's ClearOnDisconnect never calls ClearError, the sibling of
  `[LW-DISCONNECT-STALE-STATUS]`. S.
- ✅ `[INV-TOOLTIP-DISABLED]` **FIXED 2026-10-27** (red `c073ba4c` / green `6a3b5136`). Was: the INV button sets no `ToolTip.ShowOnDisabled`, and Avalonia shows no tooltip on a disabled
  control, so the corrected tooltip is never seen while AOBMaker is off -- the only time it matters. S (one attribute).
- ✅ `[TOOLBAR-OTHER-MOVERS]` **FIXED 2026-10-27** (red `230f45da` / green `a0bba08a` + `cd50b98a`: Start Scan and the error line share the fixed status slot, which fits at 800 DIP; the attach warning is its own item after the AOBMaker chip). Was: besides the status line, the toolbar's ErrorMessage line, Start Scan (NeedsScan) and the
  `[AOBM-ATTACH-CHECK]` warning (inside the AOBMaker group, before ⟳) can still move the refresh button. S.
- ✅ `[COORDPICK-OVERSIZE-REASON]` **FIXED 2026-10-27** (red `8091d54f` / green `2fcd1b06`). Was: the no-DLL coordinate-picker push calls the bool `CreateAAScriptAsync`, so an oversize
  push still reads "AOBMaker pipe dropped mid-push"; `CreateAAScriptDetailedAsync` carries the size reason. S.
- ✅ `[CSX-PUSH-DISCONNECT-LOG]` **FIXED 2026-10-27** (red `659a973f` / green `3d69eff4`). Was: Push to CE Structure Dissect still logs "cancelled by user" when a disconnect cancels it.
- ✅ `[LW-SYNTH-EMPTIED-BACK]` **FIXED 2026-10-27** (red `86632e39` / green `57ca4625`). Was: Back onto a path-synthetic container emptied since falls through to a parent re-walk:
  `TryRepopulateSyntheticContainerAsync` still requires elements.
- ✅ `[CLASSSTRUCT-DISCONNECT-LOADING]` **FIXED 2026-10-27** (red `0d234f68` / green `743d5a10`). Was: ClassStruct's IsLoading stays true after a disconnect mid-walk (ClearOnDisconnect
  bumps the load id, so the walk's finally never clears it).
- ✅ `[TOOLBAR-CONNECT-WIDTH]` **FIXED 2026-10-27** (red `5661b826` / green `e8891a78`). Was: Connect and Disconnect differ by about 20 DIP, so the AOBMaker refresh button shifts once
  at connect.
- ✅ `[PIVOT-HANDOFF-SHADOWED]` **FIXED 2026-10-27** (red `89748bd8` / green `8de2034a`). Was: Pivot handoffs (PivotForAsync, "Use ->") carry no offset, so they tick only the first
  copy of a shadowed name.
- ✅ `[COORDPICK-TIMEDOUT-TEXT]` **FIXED 2026-10-27** (red `34c0af51` / green `83fb3ae8`). Was: the no-DLL push's TimedOut result still reads "pipe dropped mid-push ... nothing was
  added" although the record may exist (AOBMaker reply §3 rule 8).
- ✅ `[DBGCAM-QUEUEDON-UNDO-TEXT]` **FIXED 2026-10-27** (red `15f269db` / green `277b3ce4`). Was: the queued-ON text (en.axaml `str.DbgCam.QueuedOn`, the helper's [ENABLE] example)
  says "a second toggle would undo the first", which holds only where the toggled CheatManager can disable -- not on
  stock UE 4.18-5.7 (`[DEBUGCAM-QUEUED-OFF-NOESCALATE]`'s reading); the advice not to press again stands.
- ✅ `[TRAINER-PUSH-TIMEDOUT-TEXT]` **FIXED 2026-10-27** (red `e5d9d1c8` / green `b8e1b251`): each entry goes through
  `CreateAAScriptDetailedAsync`, and the push stops at the first one not created, naming it and saying why -- no
  reply (may still have been added), the plugin's reason, the bridge's busy / refused / absent sentence, or a refusal
  without a reason. Was: the Standalone Trainer export still pushes through the bool `CreateAAScriptAsync`:
  a timeout on entry k reads "pipe dropped" although it may exist, and a refusal with a reason (the size cap) reads as a
  dropped pipe -- the `[COORDPICK-*]` fix applies.
- ✅ `[DISCOVER-SHADOWED-POOL]` **FIXED 2026-10-27** (red `b4086675` / green `fec23726`): Rank groups by offset too, so
  each copy is its own candidate, labelled Name@+0xOFF when the class shows the name at more than one offset; the
  Discover grid binds that label. Was: `PivotDiscoveryEngine.Rank` groups by (class, prop, type), so the two copies of a
  shadowed name of one type become ONE discovery candidate with pooled counts.
- ✅ `[DBGCAM-OFF-OVER-QUEUED-ON]` **FIXED 2026-10-27** (red `a7e3ae0f` / green `30f95baf`; DLL): `EnqueueInvoke` hands back
  the completion of a request it leaves queued, `Stark::QueuedInvoke` says whether it has run, and while a queued ON
  has not run every `UE5_SetDebugCamera` answers -5 and sends nothing. Its review changed it -- see
  `[LEADS-REVIEW-2026-10-27]` below. ✅ Live 2026-10-28 on DumperTest dev `--idle`, build 3659 (`[LIVE-3659-2026-10-28]`).
- ✅ `[ASSETPTR-BAKED-TOKEN]` **FIXED 2026-10-27** (red `54e4c1ce` / green `03041d87`): `ue5_invoke_helper.lua` 1.5
  adds the empty-only `asset` token (refused unless 0), `MapToHelperType` sends Asset* there, and the CE, baked and FIRE
  readouts print the `{index, serial}` pair. A script baked from now on needs helper 1.5 resident; an older one refuses
  the token as unknown rather than writing the value. Was: `BakedScriptGenerator.MapToHelperType` falls to int32 for AssetObject / AssetClass (a
  hand-edited baked value would write over the weak index; the dialog keeps it 0), and the return readouts decode an
  Asset* return as int32 / a hex dump rather than the {index, serial} pair. Needs a refusing token in
  `ue5_invoke_helper.lua`, so users re-embed the helper.
- ✅ `[L83-PLAN-QUEUED-STRINGS]` **FIXED 2026-10-27**: § L83 quotes the current queued-ON / queued-OFF strings (UI,
  CE dialog and [DISABLE] print, the DLL's direction-specific errorMsg from build 3658), and steps 6 / 9 now expect a
  queued OFF to leave the camera ON and complete it under Keep Foreground. Was: § L83 quoted the old queued-ON /
  queued-OFF strings; update them before L83 steps 6 / 9 are re-run.
- ✅ `STEALTH-NOTHING-ADVICE-UNCONDITIONAL`, DumperTest 5.4 Shipping: Reset right after Connect (badge Off) -> "Nothing
  is held, so Reset sent nothing."; Detect meter (`DumperTestStealthComponent::StealthDetection = 0.3`, badge Ready)
  then Reset -> the same line; Hold @0 ("✓ Holding StealthDetection = 0 on 1 instance(s) …") then Reset -> "Released
  the stealth-meter hold." (badge Off); Reset again -> "Nothing is held, so Reset sent nothing.". pipe-0.log holds one
  `force_field` and exactly ONE `reset_field` for the whole run. On 3657 the first Reset gave the "Detect the meter
  first" advice, and the Resets after Detect and after the release each sent a `reset_field` and said "Released".
  Control (the card cannot tell): with the UI disconnected, `force_field DumperTestActor.F32 = 0` over the pipe, then
  Connect: the badge reads Unknown (the prime saw a forced field and sent `find_stealth_meter`, which matched none),
  and Reset -> "No stealth meter is known to this card, so Reset sent nothing. Detect the meter first, then Reset.",
  with no `reset_field` -- the fix narrowed the advice to the case it is true for, not away.
- ✅ `LW-ARRAY-REFILLED-ZERO-SILENT`, DumperTest 5.4 Shipping, the fixture's own mutators: Live Walker on
  DumperTestActor_0, `Arr_Churn` drilled ([4 x IntProperty], 7001-7004); `V1a_ShrinkContainers` fired from the
  container view's Functions list ("[#1] ProcessEvent OK (result=0)"), then one Refresh: the crumb reads "[0 x
  IntProperty]" over an empty grid with no status or red line, and ui-pipe-0.log shows that Refresh's `walk_instance`
  TX and NO `read_array_elements` after it (3657 sent one with `"limit":0`). `V1a_GrowContainers` Count 4, Refresh: "[4
  x IntProperty]" 7100-7103 at the new buffer, again from the walk alone. The on-screen race (a refill landing between
  the two requests) is not reproduced; the claim is only that the zero-count request is gone.
- ✅ `LW-EMPTIED-STRUCT-ARRAY-REFRESH-ERRORS` (MED), DumperTest 5.4 Shipping: PA_Mannequin's
  PhysicsConstraintTemplate_9, `ProfileHandles` (+0x298, header 0x1E1942107A8) drilled: "[3 x
  PhysicsConstraintProfileHandle]", elements 0x160 apart (over the DLL's 256-byte cap). CE wrote ArrayNum (+8) 3 -> 0
  (Data and Max untouched), one Refresh: "[0 x PhysicsConstraintProfileHandle]" over an empty grid, no status line, no
  red line; ui-pipe-0.log has that Refresh's `walk_instance` TX and nothing after it, and the DLL's pipe-0.log has no
  "elem_size too large" (3657: `read_array_elements` refused, "DLL error: elem_size too large (max 256)", and the
  three old rows stayed). ArrayNum written back to 3, Refresh: three rows again.
- ✅ `[LW-CRUMB-UNDERSCORE]` **FIXED 2026-10-28** (red `e53ec72c` / green `7531e206`): the crumb, the three
  noise-denylist chips, Class Pivot's Discover snapshot picks and Proxy Deploy's drive boxes hold a TextBlock
  bound to the text, so no access-key presenter sees it (`CrumbUnderscoreTests` headless, `AccessKeyNameButtonsTests`
  pins every such binding in Views -- every access-key control, slot and binding spelling since
  `[LEADFIX-REVIEW-2026-10-28]` widened it). Was (LOW, cosmetic, seen during the check above): Live Walker's breadcrumb drops the first
  underscore of a name -- `DumperTestActor_0` reads "DumperTestActor0", `Arr_Churn` reads "ArrChurn". The crumb is a
  `Button` whose `Content` is the bound label, and a Button's presenter takes the first `_` as an access-key marker.
  Any other Button bound to a game name has the same face. Not fixed.
- ✅ `DISCOVER-SHADOWED-POOL` + `DISCOVER-LABEL-ONLY-WHEN-BOTH-COPIES-MOVED`, DumperTest 5.4 Shipping, CDO
  Default__MovieSceneCinematicShotSection (`PrerollTime` at +0xC4 = 0 and +0x128 = float.MinValue, `FFFF7FFF`), three
  snapshots with Game objects only unticked (2,934 objects, 111,911 fields each). Live Walker wrote +0xC4 = 2.5
  (`EDIT PrerollTime (FloatProperty) @ 0x1E197C4C1C4 = 2.5`), then S2: Discover over S1 + S2 lists ONE row for the class,
  **`PrerollTime@+0xC4`**, Changed 1/1, ↑, `0 → 2.5` -- the Strict path labelled a single moved copy. Then +0x128 =
  1.5, S3: Discover over S1 + S3 lists **two** rows, `PrerollTime@+0xC4` (0 → 2.5) and `PrerollTime@+0x128`
  (-3402823… → …), each 1/1, +0xC4 first at an equal score (3658 gave one bare `PrerollTime` row, 2/2). Restored both
  (+0x128 reads `FFFF7FFF` again) and re-ticked Game objects only. Trap for a rerun: after the double-click, click
  INTO the cell editor before typing; twice the editor opened without the keyboard focus, the typed text went nowhere
  and Enter only walked the editor down a row (nothing was written, the log has no `EDIT` line for them).
- ✅ Discover's Property column sorts on the label in the trimmed build (the critic's check): ascending puts
  `LastPoseTickFrame`, `PrerollTime@+0x128`, `PrerollTime@+0xC4`, `ReplicatedWorldTimeSecondsDouble` in that order
  (text order: "1" < "C"), descending reverses it; no "Pivot: discovery failed" in ui-view-0.log. Seen in passing: the
  app's Inter font draws the "x" of `+0x128` as "×" between two digits (its contextual alternates), so the label reads
  "+0×128" on screen; `+0xC4` is unaffected. Cosmetic; the text itself is right.
- ✅ `TRAINER-PUSH-TIMEDOUT-TEXT` and `COORDPICK-NOTREACHED-BUSY-HINT`, DumperTest 5.4 Shipping, CE 7.7 (SSE4-AVX2) with
  AOBMaker, attached to the game. **Controls**: Standalone Trainer → "Export to CE (this game/version)" -> "Standalone
  trainer pushed to CE (10 entries): tick Setup first, …" (10 `UE5 Trainer` records in CE); Coordinate Library (5) →
  "Push to CE (no DLL)" -> "Pushed the no-DLL picker (5 entries) to Cheat Engine. …". **No reply, then busy**: CE's main
  thread put to sleep for 60 s (`createTimer(3000, function() sleep(60000) end)`, both in celua.txt), then the trainer
  push -> "⚠ Pushed 0/10 entries — no reply from Cheat Engine for 'UE5 Trainer: Setup (tick this first)' (it timed out,
  or the pipe closed): it may still have been added. Check Cheat Engine's address list …" (ui-init-0.log "AOBMaker
  CreateAAScript: no reply within 5000 ms"); pushed again at once -> "⚠ Pushed 0/10 entries — AOBMaker pipe busy — it
  exists, but another program holds its only connection. Close that program, then press ⟳ (starting another Cheat
  Engine will not help); 'UE5 Trainer: Setup (tick this first)' and the rest were not added." (log: "EXISTS but no
  instance was free within 2000 ms"), the card note says the same and the button greys out. When CE woke, the timed-out
  Setup record WAS created (CEPlugin.log: request 08:23:59, "success" 08:24:50) -- the "may still have been added" is
  real. The same block for the no-DLL picker: "⚠ No reply from Cheat Engine for the no-DLL picker (it timed out, or the
  pipe closed): it may still have been added. …", then "⚠ AOBMaker pipe busy — … ; nothing was added."; the timed-out
  picker record appeared at 08:26:18. 3658 said "AOBMaker pipe dropped (CE closed?)" for both trainer clicks, and 3657
  "could not be reached, or refused … without a reason (CE closed?)" for the busy picker. **CE closed** (⟳ while CE
  ran, CE closed with WM_CLOSE and "No" to saving, process gone, no probe after): the picker -> "⚠ AOBMaker not
  connected — open Cheat Engine with the AOBMaker plugin loaded; nothing was added."; the same cycle for the trainer ->
  "⚠ Pushed 0/10 entries — AOBMaker not connected — open Cheat Engine with the AOBMaker plugin loaded; 'UE5 Trainer:
  Setup (tick this first)' and the rest were not added.", card note the same, button greyed. **A refusal with a
  reason** (`tools/verify/sw5_push_branches.py install --mode refuse-record`, CE restarted, so the real plugin replies
  `success:false` with the Lua error): the trainer -> "⚠ Pushed 0/10 entries — 'UE5 Trainer: Setup (tick this first)'
  was not added: …heat Engine\autorun\custom\ue5-sw5-synchronize-split.lua:109: SW5 harness: record deliberately
  refused."; the picker -> "⚠ The no-DLL picker was not added to Cheat Engine: …SW5 harness: record deliberately
  refused."; sw5-ce.log `records=0` at both refusals (nothing added). Harness uninstalled after. Not reached: a refusal
  with NO reason and the 10 MiB size cap (both need a fixture change, per the recipes).
- ✅ **Debug Camera, -5 and -6 in both directions** (`[DBGCAM-OFF-OVER-QUEUED-ON]` and its review's
  `DBGCAM-OFF-OVER-QUEUED-ON-TEXTS-DESCRIBE-A-QUEUED-OFF`, `DBGCAM-SETLOCK-PUSHES-CE-UNTICK-PAST-DEADLINE`,
  `DBGCAM-DLL-QUEUED-TEXT-STALE`, `[DEBUGCAM-QUEUED-OFF-NOESCALATE]`), L83's re-run: DumperTest 5.4 **Development
  `--idle`** (PE 6AE020BA10F2F000, invoke timeout 5000 ms, no override), CE 7.7 + AOBMaker attached, the UI's record
  from this build's "Copy CE Script", `UE5_DEBUG` nil. Control under Keep Foreground: "✓ Debug Camera forced ON." /
  "✓ Debug Camera forced OFF." (`DbgCam_SwapControllerBack`). **Stall A** (camera OFF): Console Force On -> after 5 s
  "⏳ Force ON: the toggle is QUEUED — … Do not press Force ON again: the toggle is already queued.", badge Queued (the
  one `enqueued invoke` + `invoke timeout (5000ms)` + `r=-5` of the stall); Force Off -> at once "⏳ Force OFF was not
  sent — an earlier Force ON is still queued (the game thread is busy) and will turn the camera on. Press Force OFF
  again once the game responds.", badge Queued, init-0.log `UE5_SetDebugCamera(0): an earlier ON is still queued --
  nothing sent`; Force On -> the QUEUED line again, `(1): an earlier ON is still queued`; the Teleport card's Force OFF
  / Force ON give the same two lines with its badge Queued; CE tick -> "[DebugCamera] ON queued -- the game thread is
  busy; … Do not tick again: the toggle is already queued." (mailbox result -5, request 1, errorMsg "Debug Camera: ON
  queued -- it will run when the game thread is free; do not re-send"), record stays ticked, no Lua Engine; CE untick
  -> the ungated print "[DebugCamera] OFF not sent -- an earlier ON is still queued and will turn the camera on. The
  record stays ticked: …", Active still true, result -6, errorMsg "Debug Camera: OFF not sent -- an earlier ON is
  still queued; send OFF again once the game responds". Drain (game in front): `get_debug_camera_state` 1, the free
  camera on screen. **Stall B** (camera ON): CE untick dispatched the real OFF (08:41:57) and the UI's Force On, 1.2 s
  later, answered at once "⏳ Force ON was not sent — an earlier Force OFF is still queued …" with
  `(1): a toggle is being dispatched -- nothing sent` logged BEFORE the stall's `invoke timeout` (08:42:02) -- no lock
  across the wait; CE then printed "[DebugCamera] OFF did not complete -- the game thread is busy, and a queued OFF does
  not turn the camera off on most engines. The record stays ticked: …" (result -5, errorMsg "Debug Camera: OFF did not
  complete -- …"), with no "earlier ON is still queued" for that call (the drained ON's record had cleared). Force Off ->
  "⏳ Force OFF did not complete — … press Force OFF again once the game responds.", badge stays **ON**; Force On -> the
  "was not sent" line, badge ON; the Teleport card the same. Record unticked without its [DISABLE]
  (`disableWithoutExecute`), CE tick -> "[DebugCamera] ON not sent -- an earlier OFF is still queued (the game thread
  is busy). Tick again once the game responds." (result -6, request 1, errorMsg "Debug Camera: ON not sent -- an
  earlier OFF is still queued; send ON again once the game responds"). Exactly one real dispatch per stall (4 enqueued
  in all: 2 control, 1 per stall). Drain: the queued OFF left the camera ON (`state` 1, stock 5.4). **The helper's
  copy-me sample** (helper 1.5 resident, the sample added as a record): ticked under Keep Foreground it turns the camera
  on; in a stall over a queued ON its untick prints "[Debug Camera] OFF not sent -- an earlier ON is still queued and
  will turn the camera on. …" and stays ticked (result -6); over a queued OFF its tick shows "[Debug Camera] could not
  enable -- not sent -- an earlier OFF is still queued; tick again once the game responds". Two defects found here,
  below. Not run: UE 5.8, where a queued OFF does turn the camera off (needs DumperTest58 Development with idle mode).
- ✅ `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]` **FIXED 2026-10-28** (red `49101cff` / green `f49dd008`, the
  wider scope red `0f16c2d1` / green `55815e3d`): `CeLuaHygiene.DeferredUntickWithoutDisableLua` unticks from the
  same 50 ms timer with `memrec.disableWithoutExecute()` (falling back to `Active = false`); Debug Camera's -6 and
  failed-tick branches, the helper's sample, and every own bail-out of Fly, Protection, Foreground, SeeThrough,
  Movement and TimeDilation use it, so a tick that applied nothing sends no OFF / RESET. The shared busy / timeout
  bails keep the plain untick on purpose. The Lua models now run [DISABLE] on an untick. Was (LOW, measured above):
  the generated Debug Camera record's
  [ENABLE] -6 branch shows its message and then defers an untick, and CE runs [DISABLE] for that untick. [DISABLE] sends
  OFF, the DLL answers -5 (the OFF already queued in that stall), and the ungated "[DebugCamera] OFF did not complete
  -- …" prints and raises: the record ends TICKED after a dialog that said "Tick again", the Lua Engine reports an OFF
  the user never sent, and errorMsg is overwritten (`req=1 -> state=-6` at 08:43:42, then `req=0 -> state=-5` at
  08:44:05, when OK was pressed). If the game drains before OK, that [DISABLE] is a real OFF. **Verified from source**
  (workflow `wf_804d1b9d-6f0`, an agent told to refute it): confirmed, LOW. Narrower than first written: a -6 on a tick
  needs an OFF queued by a SECOND sender in the same stall (the UI, another record, the helper's sample), and the
  overwritten errorMsg has no reader on this path. Wider: the same generator's busy and timeout bails re-enter
  [DISABLE] too, and every other stateful mailbox toggle (Fly, Protection, Foreground, SeeThrough, Movement,
  TimeDilation) re-enters a SilentReturn [DISABLE] after a failed tick, sending one unrequested OFF / RESET to DLL
  state the UI may be holding. Fix shape: in this generator only, a deferred untick whose timer calls
  `memrec.disableWithoutExecute()` (celua.txt; it still has to be armed AFTER the modal), or a per-record flag
  [DISABLE] consumes, as `CeInjectScriptGenerator` does with `UE5_StartedByThisRecord`. Not in the shared
  `DeferredUntickLua`: Dissect's failed-enable bail relies on its [DISABLE] to unwind. Same shape in the helper's
  sample, masked there by the next row.
- ✅ `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]` **FIXED 2026-10-28** (red `49101cff` / green `f49dd008`): the sample shows
  its message and then arms the untick; the trainer's TP Save / TP Recall fall through to one message and then the
  untick, with no return before it. `invoke_helper_test.lua`'s showMessage now pumps timers as CE's modal does.
  Was (LOW, measured above): `ue5_invoke_helper.lua`'s copy-me Debug Camera
  sample arms its 50 ms deferred untick BEFORE `showMessage`. The modal pumps the timer while [ENABLE] is still running,
  so the untick is the no-op `[FREEZEUNTICK-2026-08-20]` describes and the record ends ticked after any failed tick
  (here -6: no second mailbox command, Active true). Since `b344d63d` (2026-09-08), which deferred it;
  `invoke_helper_test.lua` models timers pumping only after the chunk returns, and `check_ce_untick_placement` checks
  only that an untick is deferred, so neither can see the order. **Verified from source** (`wf_804d1b9d-6f0`):
  confirmed, LOW, and wider than first written -- `StandaloneTrainerScriptGenerator`'s TP Save and TP Recall rows arm
  their untick before their "Enable Setup first" / "No saved position" / "Could not resolve pawn" messages too (by
  source, not measured). The other generators, `ue5_freeze_helper.lua` and the .CT put the modal first.
  `invoke_helper_test.lua`'s `showMessage` stub never pumps timers and its `runEnableLikeCe` fires them only after
  `fActive = true`, so its cases pass in either order. Fix: message first, then the untick (the order
  `CeLuaHygiene.AppendFailedEnable` uses), plus a test whose modal pumps the timers; fixing the sample exposes the row
  above in it, so fix both together.
- ✅ **Asset pointers on Extinction** (UE 4.15, version.dll proxy refreshed 3657 -> 3659, 200,585 objects at the main
  menu, CE 7.7 + AOBMaker attached). `[ASSETPTR-BAKED-TOKEN]`: Live Walker on Default__KismetSystemLibrary,
  `Conv_AssetToObject` (2 params, 40 B) -> PIPE, FIRE with the box at 0 -> "[#1] ProcessEvent OK (result=0)", "Asset
  (out) = {index 0, serial 0}", "ReturnValue (return) = 0x0" (3658 printed the slot as a 32-byte hex dump); a typed 1
  is refused by the dialog ("ERROR: Asset: AssetObject parameters cannot be built from a textbox …"). Tools → Inject
  Helper into Current CE Table, then AA(Baked) with Verify ticked: the record's PARAMS row reads `{ name='Asset',
  type='asset', offset=0, value=0 },  -- AssetObject 32B` (3658: `int32`), and ticking it prints "[Invoke] OK:
  KismetSystemLibrary::Conv_AssetToObject -> ReturnValue (pointer@32) = 0x0" (pipe-0.log `INVOKE_BY_NAME complete,
  result=0`, the CDO as target). The script edited to `value=1` and ticked: "[Invoke] FAILED: … [ue5_invoke] param
  'Asset' is an asset pointer -- its path is a string inside the game this cannot build, so only value=0 (null) can be
  sent" plus the "Invoke failed:" dialog, and NO new `INVOKE_BY_NAME` line (3658 wrote the 1 over the weak index and
  ran it). **A TAssetPtr member of a struct-array element** (`ASSETPTR-CEXML-CONTAINER-NOPATH`, the struct-array
  preview): Instances → BlinkMapSettings / MapSettings_Chapter01 → Copy CE XML gives `MapsToUse > [0] > Map` as a group
  of `WeakPtr` (+0, 8 Bytes, hex) and `AssetPath` (+10, String 256, Unicode, Offsets 0) (3657: one bare 8-byte
  "Map"); loaded into CE, WeakPtr reads `00000000FFFFFFFF` and AssetPath
  `/Game/Maps/Campaign/Campaign_01/Campaign_01_BG.Campaign_01_BG`. **CSX** (Push to CE Structure Dissect on
  MapSettings_Extinction, "2 structures, 31 elements"): the `MapsToUse` child holds `[0] / Map` … `[13] / Map` at 0x0,
  0x30, … 0x270 (stride 48), each 8 bytes (vtQword) in hexadecimal, `[i] / TerritoryTypes` a pointer at +0x20;
  `[0]/Map` reads `FFFFFFFF` live (before 3657: Array of byte, 32). **A TArray<TAssetPtr> with an element**, made by
  hand because no populated one exists at the main menu: on MapSettings_Chapter01 (0x2121211A6F0) the empty `Maps`
  header (+0x28, `{0,0,0}` read first) was pointed at `MapsToUse.Data` with Num = Max = 1 -- `MapsToUse[0]` begins with
  a real FAssetPtr -- for 37 s (09:09:07-09:09:44) and then written back to zero (Live Walker: "[0 x
  AssetObjectProperty]" again). While it stood, Live Walker read "[1 x AssetObjectProperty]"; Copy CE XML gave `Maps (28)`
  > `[0] /Game/Maps/Campaign/Campaign_01/Campaign_01_BG.Campaign_01_BG (0)` > `WeakPtr (0)` + `AssetPath (10)`, the
  per-element path leaves; the CSX push gave the `Maps` child one element `[0]`, 8 bytes, hexadecimal (an unloaded
  element, so no object name in the label). This proves the array-element export, not a game-filled array, and not
  stride (one element). **In a level**: Game Modes → Extinction → Play loaded a map (301,050 objects), but the only
  BlinkMapGenerator was its CDO, so its four TArray<TAssetPtr> and the label of a LOADED element stay unexercised.
  **Census** (a second launch, Export → SDK Header, `out\extinction-3659_SDK.h`, 34,005 lines): 20 asset-pointer
  declarations -- scalars, TArrays (BlinkMapGenerator's four, `BlinkMapSettings.Maps`,
  `BlinkMapZoneGenerationInfo.Zones`) and struct members -- and **no TMap or TSet of TAssetPtr / TAssetSubclassOf**,
  so the map and set shapes cannot be checked on this title; they need a UE ≤4.17 fixture that declares one.
  **A TAssetPtr in a DataTable row** (batch 3's row loop, `3f3efc07`): DT_LevelSelectData (RowStruct BlinkDataLevel,
  19 rows), Live Walker → Copy CE XML ("1891 XML lines"): every row's `World (20)` and `PreviewImage (58)` is a
  `WeakPtr (0)` + `AssetPath (10)` group; loaded into CE, row 1's World reads `00000000FFFFFFFF` and
  `/Game/Maps/Battlegrounds/2Cities_01/2Cities_01_BG.2Cities_01_BG`. The same export turned up
  `[CEXML-DEFINITION-VIEW-AS-DATA]` below (`RowStruct`'s subtree). **An older resident helper** (the critic's check): in a FRESH CE, helper 1.4 (`git show
  9713066e:scripts/ue5_invoke_helper.lua`) added as the table file `ue5_invoke_helper.lua`, then a 3659 AA(Baked) of
  `Conv_AssetToObject` (`type='asset'`, value 0) ticked -> "[Invoke] FAILED: … [ue5_invoke] Unknown param type 'asset'
  for 'Asset' -- supported: bool/byte/…/delegate" plus the "Invoke failed:" dialog, resident version 1.4, and NO
  `Mailbox: received cmd=4` -- the value is refused, never written. Tools → Inject Helper into Current CE Table
  replaced the file (50,128 -> 51,640 bytes); the same record ticked again ran (`cmd=4`, `INVOKE_BY_NAME complete,
  result=0`, no dialog) and the resident version became 1.5 (the version gate replaced 1.4).
- ✅ `[CEXML-DEFINITION-VIEW-AS-DATA]` **FIXED 2026-10-28** (red `2ba15e93` / green `bfb97890`): the CE XML and CSX
  resolvers skip a definition walk and do not walk a pointer whose target class is ScriptStruct / Class /
  BlueprintGeneratedClass / WidgetBlueprintGeneratedClass (`ReflectionMetaClassifier.WalksAsDefinition`, pinned to
  Ubel.cpp), so such a pointer exports as a plain pointer; Fern.cpp sends `is_definition` on lean walks too; Live
  Walker and Instance Finder stamp no address on a definition view, say what it is, and refuse the exports and
  copies with a reason. Was (**MED** after verification; pre-existing, not from 3658/3659; measured above):
  Live Walker's Copy CE XML on a DataTable follows `RowStruct` (an ObjectProperty to the row's UScriptStruct) with
  `walk_instance {class_addr: ScriptStruct}`. `Ubel::WalkInstance` answers a ScriptStruct / Class /
  BlueprintGeneratedClass / WidgetBlueprintGeneratedClass target with a DEFINITION view -- the struct's own member
  layout, which its comment says must not be read as values -- and the exporter lays that layout out as data under the
  pointer, so CE reads the UScriptStruct object's own memory at the row offsets: on DT_LevelSelectData,
  `RowStruct (28) > World (20) > WeakPtr (0)` = `0000019F684E02C0` and `AssetPath (10)` = garbage. **Verified from
  source** (`wf_804d1b9d-6f0`): confirmed, and the cause is NOT that lean walks drop `is_definition` (they do, but no
  resolver reads `IsDefinition` at all: CE XML's `WalkAndRecurseAsync` and batch resolver, CSX's
  `ResolvePointerInstancesAsync`, which gets the flag and ignores it). Scope: every pointer that reaches a definition
  object -- DataTable.RowStruct, and far more often every ClassProperty / TSubclassOf / UClass* field (a GameMode's
  DefaultPawnClass, ability-class arrays), including TArray / TMap value / TSet of them -- in CE XML (since `a37de27f`,
  2026-05-09) and CSX (since `3238fd79`, 2026-03-05); and at depth 0, Live Walker navigated INTO a definition still
  stamps FieldAddress on its rows, so inline edit, Hex, +CE, freeze and Copy CE XML target the UScriptStruct / UClass
  object's own memory (`_isDefinitionView` is written and never read). MED because the records are silent, writable
  and look plausible. Fix shape: resolvers treat a definition result as unresolved (a plain 8-byte pointer leaf);
  the DLL sends `is_definition` in lean too; Live Walker's definition view stamps no FieldAddress and refuses the
  exports. docs/Features.md and Features_zh-TW.md claim the definition view shows live hex values and works with CE
  XML export; fix them with it.
- ✅ `[CEXML-DEFINITION-VIEW-AS-DATA]`, DumperTest 5.4 **Shipping** (24,530 objects), UI only. The live
  DumperTestGameMode (0x16BA422F580) holds nine ClassProperty pointers -- DefaultPawnClass to `BP_ThirdPersonCharacter_C`
  (a BlueprintGeneratedClass), the other eight to native `Class` objects. DLL side: `walk_instance` of the
  DefaultPawnClass target answers `is_definition: true` (145 fields), and a **lean** walk of it and of GameStateBase's
  class says the same (3659 dropped the key in lean). **Copy CE XML** on the GameMode ("Copied: 66 objects, 33157 XML
  lines.", `out/live3660/gamemode_cexml.xml`): all nine class pointers are `8 Bytes` hex leaves with 0 children; the
  two instance pointers beside them, GameSession and GameState, are still drilled (94 / 97 children). **Live Walker**
  navigated into DefaultPawnClass: "ℹ This is a type definition (its member layout), not a live object: its rows have
  no address and no value, so they cannot be edited, frozen or exported as data.", Value / Hex / Address empty; Addr
  -> "⚠ Addr: nothing done — this is a type definition (its member layout), not a live object, so there is no data at
  these offsets.", Copy CE XML and Copy CE Field the same under their own labels; a clipboard sentinel survived all
  three, and ui view-0.log has `Addr refused` / `Copy CE XML refused` / `Copy CE Field refused: 0x16B931DF580 is a
  type definition, not an instance`. **AA Script is not refused** (`DEFVIEW-REFUSAL-AA`): "CE AA script copied —
  hardcoded address (not a GWorld-rooted path)", the clipboard holding `define(BlueprintGeneratedClass,16B931DF580)` /
  `registersymbol`. Back to the GameMode: no notice, addresses again. **Instance Finder**, class
  `BlueprintGeneratedClass` (4 instances), `BP_ThirdPersonCharacter_C` picked: the same notice, no addresses; Copy CE
  XML and the row's Addr refused under those labels, the sentinel intact. `DEFVIEW-IF-STATUS-STICKY`: object name
  `BP_ThirdPersonCharacter` (4 hits: the pawn, its CDO, the class, the package), the class picked -> the notice; the
  pawn picked -> "Found 4 instances (scanned 24,530, non-null 24,523, named 24,523 (100.0%))" again, rows with
  addresses; the pawn's Addr copies `16BA41F29D8` (0x16BA41F29B0 + 0x28), the positive control.
- ✅ `[CEXML-DEFINITION-VIEW-AS-DATA]` with Cheat Engine, after the reboot below: DumperTest 5.4 **Shipping** relaunched
  (pid 2408, 24,530 objects, DLL 3660), UI connected, CE 7.7 + AOBMaker attached (`openProcess` through the bridge,
  title `00000968-DumperTest-Win64-Shipping.exe`), the AOBMaker dot green after ⟳. **A ScriptStruct target**:
  DumperTestActor_0 → `Table_Small` → DataTable `DumperTestTable_Small_1` (T = 0x1D8952B2EC0), RowStruct S =
  0x1D890B36580 (`DumperTestTableRow (ScriptStruct)`). Copy CE XML: view log `0 structs / 0 pointers resolved,
  depth=4`, and the UI pipe log has no command at all for the export (3659 resolved the same shape with a walk of S on
  Extinction); `RowStruct (28)` is an 8-byte hex leaf with 0 children while `RowMap (30)` keeps its 8 rows. Pasted into
  CE and read back with Lua: `RowStruct (28)` type 3, hex, 0 offsets, 0 children, at T + 0x28, its value read by CE =
  S. CSX (CE 7.7+) file: `<Element … Vartype="Pointer" … Description="RowStruct" …/>` self-closing, 0 `ScriptStruct`
  structures; Push to CE Structure Dissect ("11 structures, 55 elements"): CE's structure has `RowStruct off=28 vt=12
  child=nil`. **Inside the definition** (RowStruct → →): the notice, five rows with no address; Copy CE Fields (2) on
  two selected rows -> "⚠ Copy CE Fields (2): nothing done — …" (the button's own multi-select label), then "⚠ +CE
  Field (flat): nothing done — …", HEX -> "⚠ HEX: …", +CE -> "⚠ +CE: …"; CE's `--state` before and after is
  byte-identical and the clipboard sentinel intact, with the four `refused` lines in the view log. **Still allowed**:
  AA pushed the record `"ScriptStruct"` to CE, which ticked registers `ScriptStruct` = S; Push to CE Structure Dissect
  -> "Structure 'ScriptStruct_DumperTestTableRow' added to CE's Structure Dissect (1 structures, 5 elements)", offsets
  8 / C / 14 / 18 / 28, and that layout read on two real rows gives Index 0 / Value 100.0 and Index 1 / Value 101.0
  (the fixture's BuildTable). Back to the DataTable: no notice, addresses again.
- ✅ `DEFVIEW-FLAG-STALE`, same session: DumperTestActor_0.`Arr_SoftClass` (header H = 0x1D890ADA460) → `[]` → `[0]`
  E0 = 0x1D836996000 → C0 = 0x1D832647600 `DumperTestHolder (Class)`, `[1]` E1 = 0x1D836996028. `[0]` → → the
  definition, whose Addr is refused (the detector fires: `Addr refused: 0x1D832647600 is a type definition`); **Back**:
  no notice, and Addr on `[0]` copies `1D836996000`, which CE confirms is element 0 pointing at the class (`readQword(H)`
  = E0; the element's weak ObjectIndex 2203 = the class's InternalIndex 2203); HEX -> "CE hex view: [0] @
  0x1D836996000" (CE's hex.top = E0); +CE -> "Added to CE: [0]" (a record at E0); Copy CE XML -> "Copied: 0 objects,
  132 XML lines." -- none refused, no `refused` line after `NAV←Back`. **Crumb jump**: `[1]` → the definition
  `DumperTestDerivedHolder`, then the `Arr_SoftClass [3 x SoftClassProperty]` crumb: Addr on `[1]` copies
  `1D836996028` (E0 + the 0x28 stride). The map, set and DataTable-row render sites stay unit-only on DumperTest (no
  class pointer at or below them).
- ✅ `IF-DEFVIEW-FIELDNAME-AS-ACTION` with CE: Instances, object name `BP_ThirdPersonCharacter`, the
  BlueprintGeneratedClass picked: HEX -> "⚠ HEX: nothing done — …", +CE -> "⚠ +CE: nothing done — …" (the button
  labels, not the row's name), CE's `--state` identical before and after. Positive control, the pawn picked: HEX ->
  "CE hex view: AIControllerClass @ 0x1D8963B2C58" (hex.top moved there), +CE -> "Added to CE: AIControllerClass" (a new
  record) -- the witness can change.
- ✅ **Scope control** (the input that must NOT change): the pawn's Mesh (`CharacterMesh0`), `AnimClass` → `ABP_Quinn_C`
  (an AnimBlueprintGeneratedClass, not one of the four definition metaclasses), P1 = 0x1D896177A50. Copy CE XML ("228
  structs / 21 pointers resolved, depth=4"): `AnimClass (8C8)` is a drilled group with 21 children, and the UI pipe
  log walks P1; `ClothingSimulationFactory (AA0)` an 8-byte leaf. Followed in Live Walker: header
  AnimBlueprintGeneratedClass, NO definition notice, real values and addresses (0x1D896177C58 = P1 + 0x208). And a
  double underscore: `Default__DumperTestActor` via Open in Live Walker, crumb equal to the header.
- ✅ `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]`, the trainer's half, same session: Teleport → Standalone Trainer → Export
  to CE, pushed once (10 `UE5 Trainer:` records, none before). Ticked from CE's address list with Setup unticked:
  TP Save -> "[UE5 Trainer] Enable Setup first.", OK -> `Active` false; TP Recall the same. Setup ticked
  (`UE5T_ready` true), TP Recall before any save -> "[UE5 Trainer] No saved position -- run TP Save first.", OK ->
  `Active` false. Control: TP Save then TP Recall with no modal, each unticked. 3659 armed the untick before the
  message, so the modal ran it while CE still had the row unticked, and the row stayed ticked.
- ✅ `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]`, the failed-tick branch on Shipping (a CDO-only CheatManager):
  Console → Load → Debug Camera → Copy CE Script (record created through AOBMaker), ticked in CE -> "[DebugCamera] ON
  failed (state=0) -- no live CheatManager, or the game refused the toggle.", OK -> `Active` false; pipe-0.log has
  exactly one `Mailbox: received cmd=7` + `SET_DEBUG_CAMERA req=1 -> state=0` and NO `req=0` after it (3659's untick
  ran [DISABLE], which sent the OFF).
- ✅ `SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE`, manufactured busy (`sw3_mailbox_busy.py arm`, every thread
  suspended, cmd = 0x7FFFFFFF): God Mode → Add to CE, then the UI card's Force ON (badge ON, walk-0.log `GodMode: set
  ON -> rc=1 (want=1)`) -- a hold the card owns. Ticked `God Mode (toggle)` in CE -> "[GodMode] the DLL mailbox is busy
  with another command -- try again in a moment"; disarmed with the modal still up ("cmd = 0x0 (IDLE, restored)"), so
  the mailbox was idle when OK was clicked -- the moment 3659's [DISABLE] got its OFF through. After OK: `Active`
  false, ZERO `Mailbox: received cmd=9` and ZERO `GodMode: set OFF`, and the card's ↻ still reads ON.
  **Control, the timeout AFTER the command store keeps the plain untick**: God Mode OFF from the card, the game
  suspended whole (`suspend.py`, so status stays 0), the record ticked: its idle wait passed, it stored the ON, and
  after 10 s "[GodMode] timed out and the DLL never saw this command. …"; resumed before OK, so the stored ON landed
  late (`PROTECT op=0 -> rc=1`, `GodMode: set ON -> rc=1 (want=1)` at 13:42:27); OK -> `Active` false and [DISABLE]'s
  OFF (`PROTECT op=0 -> rc=0`, `GodMode: set OFF -> rc=0 (want=0)` at 13:42:31) -- two `cmd=9` in all. An untick that
  skipped [DISABLE] here would have left God Mode ON under an unticked row.
- ✅ `GODMODE-FAILED-TICK-LATCHES-WANT`, last on this instance (it destroys the pawn). Positive control with the pawn
  alive: `God Mode (toggle)` ticked -> no dialog, `PROTECT op=0 -> rc=1`; unticked -> `rc=0`, `set OFF -> rc=0
  (want=0)`. The pawn then sent to 0/0/0 (Teleport to Coordinates (force)); it took about a minute to fall past KillZ,
  when the card's ↻ turned Unknown. Ticked: "[GodMode] ON is armed -- no pawn yet (or this pawn has no
  bCanBeDamaged). It applies as soon as one exists; untick the record to cancel."; OK -> the record STAYS ticked
  (`Active` true), `PROTECT op=0 -> rc=-3`, walk-0.log `GodMode: set ON -> rc=-3 (want=1)`, `mailbox_poke --cmd 9
  --op 2` (GET_STATE) `out0=0xff01` (want 1, live -1), and the card's ↻ reads "ON (pending)". Unticked: no dialog,
  `PROTECT op=0 -> rc=-3`, `GodMode: set OFF -> rc=-3 (want=0)`, GET_STATE `out0=0xff00` -- unticking cancelled the
  hold. (3659's tick unticked itself through [DISABLE], which also cancelled it.) Not reproducible here: the hold
  ENGAGING when a pawn appears -- DumperTest never respawns one.
- ✅ The wider scope of `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]`, no pawn, records from "Add action records to
  CE" (27/27): `Movement: Move Speed (132%)` -> "[Movement] Move Speed -- no pawn / no CharacterMovement (enter gameplay
  first)", one `cmd=10` (`pct=132.4 -> rc=-3`) and NO `pct=100.0` reset; `Time: Player (0.5x)` -> "[Time] Player -- no
  player pawn (enter gameplay first).", one `cmd=15` (`TIME set target=1 value=0.5000 -> rc=-6`) and NO `TIME reset`;
  `Fly: no-gravity 3D flight (WASD)` -> "[Fly] -- no pawn / no CharacterMovement? (enter gameplay first)", `FLY
  preset=0` + `FLY enable=1 -> rc=-3` and NO `FLY enable=0` / `Fly: DISABLED`. Each ends unticked after OK. 3659's
  plain untick sent each OFF / RESET.
- ✅ `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]`, the measured case itself, on DumperTest 5.4 **Development
  `--idle`** (pid 37348, 25,264 objects, DLL 3660; experimental features on), CE 7.7 + AOBMaker attached. Control: Keep
  Foreground ON, Console Force On -> "✓ Debug Camera forced ON."; Keep Foreground OFF (the game thread stalls), Console
  Force Off -> "⏳ Force OFF did not complete — the game thread is busy (stalled or unfocused), and a queued OFF does not
  turn the camera off on most engines: press Force OFF again once the game responds." (invoke timeout 5000 ms), badge
  ON. The Console's Copy CE Script record ticked in that stall -> "[DebugCamera] ON not sent -- an earlier OFF is still
  queued (the game thread is busy). Tick again once the game responds."; OK -> `Active` false, the mailbox result
  still -6 and errorMsg "Debug Camera: ON not sent -- an earlier OFF is still queued; send ON again once the game
  responds", and pipe-0.log exactly one `received cmd=7` + `SET_DEBUG_CAMERA req=1 -> state=-6` with NO `req=0` (3659:
  OK sent `req=0 -> state=-5`, raised, stayed ticked and overwrote errorMsg).
- ✅ `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]`, the helper's copy-me sample, same stall: Tools → Inject Helper into Current
  CE Table, made resident (`UE5_INVOKE_HELPER_VERSION` 1.5); the Debug Camera sample of 3660's helper (lines 38-88) and
  of 3659's (`git show c233a848`, lines 38-86) added as two AA records (`out/live3660b/extract_samples.py`). Both ticked
  -> "[Debug Camera] could not enable -- not sent -- an earlier OFF is still queued; tick again once the game responds";
  after OK **3660's ends unticked, 3659's stays TICKED** -- the live red on the same DLL; three `cmd=7` in all, each
  `req=1 -> state=-6`, never a `req=0`. The 3659 record cleaned up with `disableWithoutExecute()`. Drained (Keep
  Foreground ON): "Debug Camera is ON." (stock 5.4: a queued OFF leaves it on), then "✓ Debug Camera forced OFF.".
- ✅ `SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE` with a REAL command holding the mailbox, same dev `--idle`
  session: the card's God Mode Force ON (badge ON), Keep Foreground OFF, then one CE Lua chunk
  (`out/live3660b/busy_dbgcam.lua`) wrote a raw CMD_SET_DEBUG_CAMERA (ON) and ticked `God Mode (toggle)`.
  `UE5_BUSY_PRE` = `7,255`: the DLL had taken the command (PROCESSING) before God Mode's idle wait began; the DLL held
  it 5.0 s (`received cmd=7` 14:00:26.318 → `invoke timeout (5000ms)` → `SET_DEBUG_CAMERA req=1 -> state=-5` at
  14:00:31.326), longer than the 1.5 s idle wait, so the tick showed "[GodMode] the DLL mailbox is busy with another
  command -- try again in a moment"; OK clicked after the -5, with the mailbox idle again. After OK: `Active` false,
  ZERO `received cmd=9` (God Mode sent neither ON nor OFF) and ZERO `GodMode: set OFF`; the card's ↻ still ON.
  Cleaned up: Keep Foreground ON (the queued ON drained), God Mode Force OFF, "✓ Debug Camera forced OFF.".
- ✅ `FLY-SEETHRU-FAILED-ENABLE-KILLS-PENDING-RESTORE`, **emulated** refusal, same dev `--idle` session. Keep Foreground
  ON, Fly card with Noclip ticked, Fly ON: `Fly: ENABLED (baseMode=1, speed=1200, preset=0)`, `Fly:
  SetActorEnableCollision(0) applied (rc=0)`. Keep Foreground OFF, Fly OFF: `Fly: DISABLED but the pawn's collision
  is still OFF (game thread unresponsive) - keeping the record and polling to restore it` + `Fly: waiting for the game
  thread to resume …` (count 1). The pawn's CharacterMovement (pawn 0x202860DA0C0 +0x330) nulled through CE (saved
  0x202A2E4F010), Fly ON from the card -> badge "Unavailable" (`fly_set: enable=1 … noclip=1` at 14:05:14.801),
  the pointer restored and read back at once. The walk log gained a SECOND `Fly: waiting for the game thread to resume`
  at 14:05:14.802 -- RefusedEnable re-armed what SetEnabled's StopPendingLocked had joined. Keep Foreground ON:
  `Fly: SetActorEnableCollision(1) applied (rc=0)` + `Fly: game thread resumed after 22500 ms — pawn collision
  restored`; CE reads the pawn's `bActorEnableCollision` byte as CB, bit 7 set. Only the refusal's CAUSE is synthetic: a
  natural one with a restore pending cannot be produced on DumperTest (no pawn needs the game thread to run, which
  lands the restore first; a MovementMode write failure cannot be forced). Before 86cd11c6 the second `waiting` line
  and the restore would not follow.
- ✅ **Debug Camera on UE 5.8, the unstalled control** (the first Debug Camera run on any 5.8 build): DumperTest58
  **Development** (pid 19632, 35,859 objects, UE508, DLL 3660), UI connected, CE attached. Console → Load → Force On
  -> "✓ Debug Camera forced ON." (`UE5_SetDebugCamera(1) -> state=1`), Force Off -> "✓ Debug Camera forced OFF."
  (`UE5_SetDebugCamera(0) -> state=0`) with NO `DbgCam_SwapControllerBack` line between them -- on 5.4 every completed
  OFF needed that swap-back; on 5.8 the toggle disables by itself. Reads go `DbgCam_ReadState: DCC … via instance scan
  (CheatManager ref empty)`, as the 5.8 source predicts (the ref is deprecated and unwritten).
- ✅ **FIXED 2026-10-29, build 3663 — the census row `[DBGCAM-58-REENABLE]` has the cause (the Debug Camera's own
  CheatManager picked to toggle) and the fix.** ~~NEW LEAD `[DBGCAM-58-REENABLE]`~~ (pre-existing, not from 3660; severity to be set from source): on that same
  5.8 session, after the one ON→OFF cycle, **no ToggleDebugCamera turns the camera on again**. The CE record's tick
  (14:10:52: ReadState DCC 0x7FF0256AF640 → toggle dispatched, `invoke completed result=0` → ReadState → `state=0`,
  "[DebugCamera] ON failed (state=0) -- …", the record unticked with no OFF -- this round's fix behaving), then the
  Console's Force On twice (14:11:45, 14:12:04: "⚠ Force ON: state is now OFF — …", `state=0` each). Instances finds
  ONE live DebugCameraController (0x7FF0256AF640, the one the first ON spawned) plus its CDO, so the state read is not
  picking a stale instance among several, and the game view stays on the pawn camera. Probably the 5.8
  FDebugCameraManager keeps the deactivated DCC and its toggle no longer reaches EnableDebugCamera from the original
  PC's CheatManager -- unread, to be checked against the 5.8.4 source (DebugCameraManager.cpp / CheatManager.cpp) before
  any fix. The UI states the outcome honestly ("state is now OFF"), so this is a feature gap on 5.8, not a false
  report.
- ✅ **Debug Camera on UE 5.8: a queued OFF DOES turn the camera off** (the 5.8 difference behind the "on most
  engines" hedge). DumperTest58 Development relaunched (pid 4820) for one fresh ON→OFF cycle (see the lead above);
  idle mode set from the game's own console (`t.IdleWhenNotForeground 1`, echoed `t.IdleWhenNotForeground = "1"` in the
  package's Saved\Logs\DumperTest58.log -- no repackage needed). UI in front (the game idles): Force On -> "⏳ Force ON:
  the toggle is QUEUED — …", badge Queued (`ToggleDebugCamera ProcessEvent r=-5`, `invoke timeout (5000ms)`); the game
  fronted (Alt+Tab; `SetForegroundWindow` did not take): the Debug Camera HUD appears; ↻ -> "Debug Camera is ON.". UI
  in front again: Force Off -> "⏳ Force OFF did not complete — the game thread is busy …", badge ON (r=-5); the game
  fronted ~10 s: the HUD is gone, the pawn view back; ↻ -> "Debug Camera is OFF." (`get_debug_camera_state` 14:17:47);
  Force Off again -> "✓ Debug Camera forced OFF." with `UE5_SetDebugCamera: already OFF — no-op`. On 5.4 the same
  drained OFF left the camera ON ([LIVE-3659-2026-10-28]).
- ✅ **Debug Camera on UE 5.8, the CE record: a queued OFF leaves the record ticked over a camera that IS off, and the
  second untick recovers.** DumperTest58 Development relaunched (pid 10892, DLL 3660), idle mode from the game console
  again. UI in front: Force On -> badge Queued (14:22:14); the game fronted: the Debug Camera HUD appears. CE in front:
  tick `Debug Camera (force on/off): setDebugCamera` -> `Mailbox: SET_DEBUG_CAMERA req=1 -> state=1` at 14:22:51 with no
  invoke (already ON), `Active` true. Untick with CE in front -> `enqueued invoke …` → `invoke timeout (5000ms)` →
  `SET_DEBUG_CAMERA req=0 -> state=-5` (14:23:20.943); the Lua Engine prints "[DebugCamera] OFF did not complete -- the
  game thread is busy, and a queued OFF does not turn the camera off on most engines. The record stays ticked: untick it
  again once the game responds."; the record stays ticked. The game fronted ~12 s: the HUD is gone (the queued OFF
  drained, 5.8's behaviour) while the record is STILL ticked -- the state the message's "most engines" hedge covers.
  Untick again -> `req=0 -> state=0` at 14:24:38.715 with no invoke (already OFF), the record unticks, and the Lua Engine
  window closes itself (the clean-success close). `t.IdleWhenNotForeground 0` set back from the console.
- ✅ `CEXML-DEFINITION-VIEW-AS-DATA`, the **Extinction re-check of the original measurement** (UE 4.15, UProperty mode,
  version.dll proxy CURRENT at 3660, `init-0.log` build 1.0.0.3660, main menu, `Connected — UE415 (200585 objects)`,
  the 3659 run's count). Instances `DataTable` / Exact / `Level` → one hit, DT_LevelSelectData T = 0x24C05A0F800,
  RowStruct S = 0x24B951F6140 `BlinkDataLevel (ScriptStruct)`. **Copy CE XML** -> "Copied: 0 objects, 1805 XML lines."
  and `CE XML copied … for DataTable (AOB=False, descOffset=True, descType=False, 0 structs / 0 pointers resolved,
  depth=4)` -- the 3659 log said `1 pointers resolved` with 1891 lines; this run's ui-pipe log has ZERO `walk_instance`
  TX after the export (3659: one, addr 0x19F68566140, kept in `out/live3660b/extinction-3659-ui-pipe-0.log`). In the
  XML `RowStruct (28)` is an 8 Bytes hex leaf with 0 children; the 19 rows' `World (20)` and `PreviewImage (58)` are
  still `WeakPtr (0)` + `AssetPath (10)` groups (38 of each). Pasted into CE, L1: `RowStruct (28) | type=3 hex=true
  offs=0 kids=0 … val=0000024B951F6140` (= S); row 1's World reads `FFFFFFFF` and its AssetPath
  `/Game/Maps/Battlegrounds/2Cities_01/2Cities_01_BG.2Cities_01_BG` (the positive control, as on 3659). **CSX** (CE 7.7+
  Binary): the RowStruct element is self-closing (`Vartype="Pointer" Bytesize="8"`). **Push**: "Structure
  'DataTable_DT_LevelSelectData' added to CE's Structure Dissect (21 structures, 97 elements)"; L2
  `DataTable_DT_LevelSelectData: off=28 vt=12 child=nil`. **The first definition view on a UE4 / UProperty title**:
  RowStruct `→` -> header `ScriptStruct BlinkDataLevel`, the "ℹ This is a type definition …" notice, rows 0x8 Name /
  0x20 World / 0x40 Description / 0x58 PreviewImage with empty Address cells; World's `Addr` -> "⚠ Addr: nothing done —
  this is a type definition (its member layout), not a live object, so there is no data at these offsets." with the
  clipboard sentinel unchanged; `Back` -> DT_LevelSelectData with an empty status line and its Address cells filled.
- ✅ `CEXML-DEFINITION-VIEW-AS-DATA`, **the fourth metaclass, WidgetBlueprintGeneratedClass** (Extinction, same session,
  main menu): Instances `WidgetBlueprintGeneratedClass` / Exact → **78** hits. WB_TextBlock_C (0x24BF738FC10, index
  183668): the "ℹ This is a type definition …" notice, its field rows (0x28 bIsVariable … 0x98 VisibilityDelegate)
  with empty Address cells. On bIsVariable `Addr` / `HEX` / `+CE` each answered "⚠ <button>: nothing done — this is a
  type definition (its member layout), not a live object, so there is no data at these offsets."; the clipboard
  sentinel unchanged, and CE's address list gained no `bIsVariable` record (L1-style count 0). On 3659 Instance Finder
  stamped class + offset here. Not run: the optional ClassProperty-valued-as-a-WBGC export (no holder looked up).
- ✅ `DEFVIEW-FLAG-STALE`, **the hard TArray<TSubclassOf> site** (Extinction, main menu). Holder census by CE read of
  `+0xD8/+0xE0` on five of the 66 BlinkCampaignChapterSettings: only CH01_Campaign01 (0x24C05E5E1A0) is non-empty,
  `TalkingHeadsEventsMapClasses` num=1, Data 0x24BF82CBCC0. Live Walker on it → `[]` → `[0]` ClassProperty, Address
  E0 = 0x24BF82CBCC0, [Ptr] 0x24BE71BC480. `→` -> `BlueprintGeneratedClass TalkingHeadsEventMap_Campaign_01_C`
  (0x24BE71BC480), the definition notice, HUD row `Addr` -> the "⚠ Addr: nothing done — …" refusal (sentinel kept).
  `Back` -> the array view with an empty status line and its Address cell filled; `[0]`'s `Addr` copied `24BF82CBCC0`
  (= E0, no refusal). CE: `readQword(E0)` = 24BE71BC480 = the definition's header address. (The menu has neither of
  the other two sites: its 8 DataTables' RowStructs are LevelSelect / PlayerAttackHit / ParamOverride /
  MomentumReward / PlayerAttack / PlayerSkillsPreset / Reaction, and BC_BlinkPlayer_C lives only in a level.)
- ✅ `DEFVIEW-FLAG-STALE`, **the DataTable-row site and the map site**, in the Skirmish level (23 DataTables there).
  **DataTable row**: DT_OgreAttacks_RedOgre (RowStruct OgreAttackData, `RowMap [34 x OgreAttackData]`) → `{}` on `[0]
  JumpStomp` (0x24BF7F10D00) → `→` on `AttackClass` -> `Class BlinkAbility_OgreJumpAttack` (0x24B8DC45600) with the
  definition notice (this native class declares no fields of its own, so it has no row to press `Addr` on); then the
  `RowMap [34 x OgreAttackData]` crumb -- the two-level jump that renders the cached DataTableData without a walk -> no
  notice, Address cells filled; `[1] Stomp`'s `Addr` copied `24BF7F10E20` (its row address, no refusal, empty
  status). CE: `readQword(0x24BF7F10D00+0x10)` = 24B8DC45600 = the definition. **Map**: the live BC_BlinkPlayer_C
  (0x24BE7225580) `DismemberCameraClasses {Map: 1, EnumProperty → ClassProperty}` → `[0]` → DismemberCam_Head_C,
  Address 0x24D06D8DE68; `→` -> `BlueprintGeneratedClass DismemberCam_Head_C` (0x24C0363E400) with the notice;
  `Back` -> the map view, no notice, Address filled; `[0]`'s `Addr` copied `24D06D8DE68` (no refusal); CE:
  `readQword(0x24D06D8DE68)` = 24C0363E400. Both views showed the `[LW-BACK-CONTAINER-HEADER-ADDR]` header too (the
  RowMap view's header on 0x24B8DC45600 after the crumb jump, the map view's on 0x24C0363E400 after Back).
- ✅ **FIXED, checked live on build 3661** `[LW-BACK-CONTAINER-HEADER-ADDR]` (MED -- PIPE could fire a function at the
  wrong object; pre-existing, not from 3660). Was: **Back or a crumb jump INTO a container view leaves the header on
  the address of the object just left.** A container drill pushes its crumb without changing `CurrentAddress` (the owner's), `→` on an element sets it
  to the element, and the container branches of Back / the crumb jump re-render the rows through
  RepopulateContainerView without putting it back. Measured on 3660, Extinction CH01_Campaign01: a fresh
  `TalkingHeadsEventsMapClasses` view's header reads 0x24C05E5E1A0 (the owner); after `→` [0] and `Back` it reads
  0x24BE71BC480 and its `Addr` chip copied `24BE71BC480`; the same with an ordinary object element
  (`PrimaryObjectives` [0] → BlinkObjectiveDefinitionSaveCivilians_0 0x24BF68BF700, then `Back`, and again via the
  `PrimaryObjectives [1 x ObjectProperty]` crumb). Everything reading `CurrentAddress` on that view acts on the wrong
  object: the header HEX / Addr / AA chips, Find Refs, Related, a bookmark saved there. Refresh and Copy CE XML are
  unaffected (they read the crumb: `CEXML export: containerView=True … BC=Custom(P,0x0,E1A0) >
  TalkingHeadsEventsMapClasses(C,0xD8,E1A0)` in the stale state, base 24C05E5E1A0 in the XML). Fix direction, to be
  re-derived first: restore `CurrentAddress` (and the header identity it keys) from the container crumb on every path
  that re-renders one -- Back, Forward, the crumb jump, the re-rooted-spine Back.
  **Re-derived** (workflow `wf_18f81fd1-6dc`: four readers and a completeness critic over LiveWalkerViewModel): wider
  than filed. The stale header is three things -- `CurrentAddress`, the class the Functions list is for, and that list
  -- and PIPE fires the selected function at `CurrentAddress`; every render of a container view that skips the owner's
  walk left all three on the last object walked (after the Back out of a re-root, an unrelated one), and the GWorld
  root kept the last object's list. **Fix** (red `d209585a`/`17a67241`, green `d206a4ad`): the container crumb records
  its owner's class at the drill (`OwnerClassAddr`) or learns it from a later walk of the owner; every container render
  puts the owner's address and functions back; the GWorld root lists none; a list that lands for a class no longer on
  screen is dropped. **Review, four rounds** (`wf_dc659227-db0`, `wf_c50d74e6-322`, `wf_2d3b7a74-183`,
  `wf_918ee269-60d`; independent refuters on every finding), each confirmed item red then green: a regression of the
  fix -- a late DataTable RowMap row load matched a row view restored at its depth (`f8c4e4b8`/`35cec239`), and its
  pre-existing twin, the trail running ahead of the grid on Back (`f1b9a380`/`802239b4`); the old Functions rows stayed
  actionable under the new address until the new list landed -- they now stay on screen (emptying them resized the
  field grid under a scroll restore, `65c1bc91`/`c3629038` then `6d6fd6b1`/`ebae2bef`) and INV / PIPE / AA(Baked) / ASM
  refuse under their own labels ("⚠ PIPE: nothing done — this object's functions are still loading, …") until it
  lands, the line going with the staleness (`8381aaa4`/`0e0a77f8`); coverage for the Set view, the re-hydrate /
  re-resolve learning, the late-failure guard, the disconnect reset, the class-keyed clear and the load's hand-off
  (`4a80d419`, `108dbdfc`, `e6638c7d`, each verified red under its own mutation in a scratch copy); comments
  (`8fe24d92`, `682cf9c2`). Tests: 6,963, 1 skipped, 0 failed. Refuted and left: ASM refused with the rest (deliberate),
  the test comment's inline-struct case. **Live, build 3661 (AOT 61,352,448 bytes; DLL 1.0.0.3661)**, DumperTest 5.4
  Shipping (24,530 objects): DumperTestActor_0 (0x14389128D40, 40 functions listed) → `Arr_Struct [2 x
  DumperTestStat]` → header 0x14389128D40, the 40 functions; `{}` on `[0]` → header 0x1438FCCB800, Functions hidden
  (a struct lists none); **Back** → header 0x14389128D40 and the same 40 functions, and the header's Addr chip copied
  `14389128D40` (a clipboard sentinel replaced); `{}` on `[1]` (0x1438FCCB820) then the `Arr_Struct` crumb → header
  0x14389128D40, the 40 functions; Start from GWorld → UWorld ThirdPersonMap with no Functions section (3660 kept the
  actor's 40). The stale-rows window lasts one pipe round trip and was not caught live; the unit tests cover it.
- ✅ **FIXED 2026-10-29, builds 3666–3670 — see its census row and dev-log 3666–3670.** ~~Lead:~~
  **`[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS]`** (LOW, pre-existing; found reviewing the fix above): on a
  container view the actions that need a CLASS NAME take the view's own label. INV, AA(Baked) and the PIPE dialog's Copy
  AA Script bake `Array<ObjectProperty>` (or `Map<…>` / `Set<…>` / `DataTable<…>`) as the class to find an instance of,
  so the script finds none in CE; Find Refs started there labels the owner's referrers "References to <container>"; on a
  GWorld-rooted container leaf the AA chip's walked symbol lands on the element buffer, not the owner; a row Copy Addr
  with no FieldAddress falls back to owner + index × size. Separately (any view): an open PIPE dialog keeps the address
  and function it opened with, so a slot freed and reused meanwhile gets the new class's same-named function. PIPE FIRE
  on a container view is otherwise right -- it sends only the address, the owner's since the fix above.
- ✅ `UE4-ASSETPTR-EXPORTS`, **a GAME-FILLED TArray<TAssetPtr> with more than one element** -- the fixture exists, in
  a level. Census in CE over the flat GUObjectArray (24-byte items; class chain followed through
  `UStruct::SuperStruct` at +0x30, checked against UObject's class; `tools/verify/ce/census_maps.lua`): at the **main
  menu** every holder is empty (BlinkMapSettings and subclasses: 54 instances, `Maps` all 0; BlinkMapGenerator and
  subclasses: 1, the native CDO, all four arrays 0). In **Game Modes → Skirmish → Play** (a random battleground,
  paused; 312,312 objects): 4 BlinkMapGenerator-derived instances, 3 non-empty -- **CentralCity_01_MapGen_C**
  (live actor 0x24BF4381B90 in PersistentLevel; its name does not contain MapGenerator, so only the class chain finds
  it): ZonesToUse **51**, ZonesNotToUseOnEmptySpaces 0, LightingSubLevels 4, VistaSubLevels 5. Live Walker:
  `ZonesToUse [51 x AssetObjectProperty]`, rows 0x0, 0x20, … with `/Game/Maps/Zones/…` paths. **Copy CE XML** -> "Copied:
  115 objects, 11041 XML lines."; in the XML (checked by script) `ZonesToUse (3A0)` holds 51 element groups `[i] <path>
  (i*20)`, offsets stepping 0x20, each `WeakPtr (0)` (8 Bytes, hex, +0) + `AssetPath (10)` (String, +10, one offset);
  LightingSubLevels 4 and VistaSubLevels 5 likewise; **the empty ZonesNotToUseOnEmptySpaces holds no element group**
  (the negative). Pasted into CE: the group resolves to Data 0x24BF3ED40C0, [1] to +0x20, [50] to +0x640, and each
  AssetPath reads its path (`/Game/Maps/Zones/Forest/Z_Forest_00.Z_Forest_00` … `/Game/Maps/Zones/Village/
  Z_Village_06.Z_Village_06`). Independent of the DLL, `read_mem.py Extinction 0x24BF3ED40C0 64`: element 0 =
  `FF FF FF FF 00 00 00 00` + TagAtLastTest, then FString {0x24BE8675620, 0x30, 0x30} (the pointer CE's AssetPath
  follows; 47 chars + NUL), element 1 the same shape at +0x20. **Push**: "Structure
  'CentralCity_01_MapGen_C_CentralCity_01_MapGen' added to CE's Structure Dissect (71 structures, 1117 elements)"; CE:
  `ZonesToUse: off=3A0 vt=12 child=ZonesToUse n=51`, element offsets stepping 0x20, `[0]` / `[1]` / `[50]` at 0 / 20 /
  640, 8 bytes, dtHexadecimal, no child; LightingSubLevels (4) and VistaSubLevels (5) the same; ZonesNotToUseOnEmptySpaces
  `child=nil`. Every element here is unloaded (weak pair {INDEX_NONE, 0} on all 60), so each label is `[i]` alone.

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND583-14]` | ✅ **FIXED** (was latent) | M | **FIXED 2026-09-24**: FSoftObjectPath's shape is MEASURED once from the reflected ScriptStruct `SoftObjectPath` (`Ubel::ProbeSoftPathShape`). A field `AssetPath` means the 5.1+ FTopLevelAssetPath (two FNames); `AssetPathName` means the 4.x / 5.0 FName. `DynOff::SoftPathIsTopLevelFor` lets the measurement win and falls back to `>= 501` only when nothing was measured (UProperty mode, or no struct). All four `>= 501` sites use it: `ReadSoftObjectPath`, the soft-path payload size, and the two soft-array exporter flags. It runs once, after validated offsets, like the FName-alignment probe. Tests: `Test_SoftPathShape` (red 2 fail → green) and `dll_core_test` SOFTPATH (red 2 → green): a built SoftObjectPath with AssetPathName on a title LABELLED 5.5 now reads one FName (`/Game/Pkg`, red `/Game/Pkg.Asset`), and the reverse on a 5.0 label. ✅ **Live 2026-09-24** (`29f81f42`, DLL `641f8e2a`): the probe measures the right shape on both sides of the 5.1 boundary. DRAGON QUEST I & II HD-2D Remake is UE 4.27, 105K objects, and logs `FSoftObjectPath holds FName AssetPathName`. DumperTest51 (stock 5.1.1) and DumperTest 5.4 Shipping log `FTopLevelAssetPath AssetPath`. The version rule agrees on all three, so their readings are unchanged. ⚠ The comment that motivated a live victim ("DQ HD-2D series reports UE505 but uses UE5.0 FField layout", `Genau.cpp` Step 6.5) does not describe DQ I & II, which is plain 4.27; no title misdetected across 5.0/5.1 is at hand, so the fixture carries that arm. Evidence: `out\vnd14\`. Was: FSoftObjectPath shape gated on `>= 501`; resolve it from the `SoftObjectPath` struct | UEP-06 |
| `[VND583-DOC]` | ✅ **DONE** (was doc) | S | **Done 2026-09-24**, in five commits, each item checked against the tree or vendor before its edit. `e22ef9bc`: MH-6 (MinHook reaches ±1 GB, `MAX_MEMORY_RANGE`; `UNSUPPORTED_FUNCTION`), BK-A10 (json.hpp includers), BK-F2/F4 (36 RE-UE4SS configs), and BK-X6 (a point-in-time banner on the 09-05 audit, whose body stays unedited, which also records UE583-07: D2 resolved). `c451b90b`: UEP-D1 (the FFieldVariant shrink is 5.3, by Field.h and RE-UE4SS's own templates), CGC-4 (GOBJ_V10 is not a verified Split Fiction 5.5 pattern), PS-12 (GNAM_V6 is UE4's TNameEntryArray allocation), and D7-04 (zeroing a weak pointer is UE's explicit null; the Solide refusal stands for soft/lazy on other grounds, and weak stays refused pending a behaviour decision → **decided 2026-09-24 by the maintainer: open it**. An 8-byte WeakObjectProperty is now HELD at UE's own reset value, `{INDEX_NONE, 0}` on UE4/5.0 and `{0, 0}` from 5.1 (`Solide::ObjectNullShapeFor` / `WeakNullObjectIndexFor`). Remote-handle weak pointers (16 bytes) and soft/lazy stay refused. The UI offers Force-null on weak rows, and says a null hold is not put back on release. The L2 rig was retargeted to a soft field, after a two-lens review workflow. Tests: `Test_ObjectNullShape`, `PropertySearchForceTests` (a CanForceNull pin and a Solide.cpp call-site pin). ✅ **Live 2026-09-24**, DumperTest 5.4 Shipping with `-DumperTestWeakGarbage`, `force_field DumperTestActor.WeakToGarbage object_null`. Red, 3548 (`31868273`): `code=-12 held=0`. Green (`747998c0`): `held=1`, and five reads 3 s apart all show `null` / `0000000000000000` while the fixture re-points it every 5 s (count 7 → 10); after `reset_field` the fixture's next target shows again. The retargeted L2 rig passes on DumperTest dev (soft refused, no job, no worker). Evidence: `out\weaknull\`. `571d450d`: CGC-3 (Halo's signature was superseded upstream by `6c26f038`) and CGC-6 (TOW2's UObject change is a vtable override). `256b9e9f`: UEP-D2 (CPN moves FField::Flags +4, not +8) and UEP-D3 (five version ranges). The last commit covers PS-11 (patternsleuth is on disk) and UEP-11 (three stale hash-table reasons, in the banner). ⚠ Left for the next DumperTest repackage: the "±2 GB" comments in the fixture's own sources (`DumperTestActor.cpp`, `DumperTestSubsystem.cpp`). Editing them now would drift the package identity's source hash for a comment. Was: 20 stale doc/comment rows (2 fixed in the audit commit) — list in the audit's Documentation section | — |
#### The fix list — 13 rows, none repaired

**HIGH**

1. ✅ **`[W1-SNAP-FAULT]` a faulted snapshot chunk is stored and finalised as a complete, usable
   snapshot.** `dll/src/Aura.cpp:9804` is the **only one of seven** `ParallelGObjectsScan` call
   sites that does not fold the fault flag into a published stat — the other six all do:
   ```
   2800  stats->deadlineHit    = scan.incomplete();
   3052  stats->deadlineHit    = (scan.deadlineHit && matches.empty()) || scan.workerFaulted;
   3884  bool deadlineHit      = scan.incomplete();
   5978  out.stats.deadlineHit = scan.incomplete();
   6133  out.stats.deadlineHit = scan.incomplete();
   8251  result.stats.deadlineHit = scan.incomplete();
   9919  if (scan.workerFaulted)          <- the snapshot path: a log line, nothing else
   ```
   `Aura.cpp:9776` sets `result.scanned` to the FULL range regardless, so the C# pager steps over
   the hole; `SnapshotChunkResult` (`Aura.h:1695`) has no field to carry it and `Fern.cpp:2035`
   publishes none. `CompleteSnapshotAsync(..., !driftDetected, ...)` therefore writes
   `is_usable=1`, which means no ⚠ badge and auto-selection as a Diff/Group/SPC/Pivot source.
   ⭐ **This was KNOWN AND LEFT.** `git show -s e6360903` line 25, verbatim, and repeated as a
   comment at `Aura.cpp:9916-9918`: *"…still listening, so that chunk is about to be STORED with
   a hole in it."* The D2 fix shipped a corrected `Sein::Warn` string for it and no channel.
   ⚠ Not vacuous: `SnapshotChunkSize = 8192` vs `ScanThreadCount`'s `if (workItems < 8192)
   return 1` — 8192 is **not** < 8192, so a full chunk always runs multi-threaded and a fault
   leaves a genuinely PARTIAL result, not an empty one (`sw1_worker_fault.py`'s own TRAP 2).
   Reachable in production, not only from the harness: `UE5_SetObjectDecryption` is a shipped
   export on all four proxies and `docs/reversing-nonstandard-ue-games.md:175` documents the
   supported flow as the user passing in their own reversed routine, which `Aura.cpp:322` calls
   raw and unguarded under `/EHa`.
   **Fix shape** (from the finder, and it reuses machinery both sides already have): add the flag
   to `SnapshotChunkResult`, publish it, carry it on the C# DTO, OR it into the producer's
   usability verdict. ⛔ **Do not reuse `deadline_hit`'s wording.** D2's deliberate residual (the
   `⬜ Still open from the sweep` list after blind-spot sweep round 3) already records that mislabelling.
   *(This pointer first read "`docs/todo.md:1738`", a line number that had already drifted.)*
   ✅ **FIXED IN SOURCE 2026-09-10 — the fix pass's second row, in exactly the recorded shape.**
   - **DLL:** `SnapshotChunkResult` carries `workerFaulted`, set where `CaptureSnapshotChunk`
     used to only log the fault (`Aura.cpp`). `Fern` publishes it as `worker_faulted`, its own key
     and never `deadline_hit` wording (`docs/pipe-protocol.md` updated).
   - **UI:** the DTO parses it; an absent key on an older DLL reads as false. The capture ORs it
     into the usability verdict: `CompleteSnapshotAsync(..., isUsable: !driftDetected &&
     !faultDetected)`.
   - **Behaviour on a fault:** the capture keeps what it captured but stops at the faulted chunk. A
     faulting decrypt stub is usually deterministic, so later chunks would fault too.
   - **Status text:** names a worker FAULT, never a deadline or a cancel.
   - **Red before green:** `Capture_WorkerFaultedChunk_IsFinalisedUnusable_AndSaysFault` failed
     first (*"a faulted chunk must NOT be finalised usable, got True"*), then passed. Its control,
     `Capture_CleanChunks_StayUsable`, passes both ways.
   - **Results:** UI tests **4804 / 4804**; gates **21 / 21**; `build.ps1 -Target DLL
     -NoBumpBuildNumber` **SUCCESS** (`dist\UE5DumpUI.exe` left AOT, 54.8 MB).
   - **No DLL unit test:** `dll_core_test` can fault `ParallelGObjectsScan` only through its
     lambda, not inside `CaptureSnapshotChunk`. So the DLL half is proven by the build and by live
     check L2.
   - ⬜ **Live check deferred:** backlog L2 in `[FIXPASS-2026-09-10]`. ✅ *L2 PASSED 2026-09-12; the row
     moved to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md) on 2026-09-26.*

2. ✅ **`[W1-QUOTA-UNLIMITED]` "Unlimited" snapshot quota is never written, silently reverts to
   1 GB, and FIFO-deletes the user's snapshots.** `ExperimentalSettings.cs:31` sets
   `DefaultIgnoreCondition = WhenWritingDefault`, which compares against `default(int) == 0`, not
   against the `= 1024` initializer at `:19`. **MEASURED** on the real source-generated context:
   ```
   Unlimited (0): wrote Enabled=True SnapshotQuotaMb=0
                  { "enabled": true }
                  reloaded => Enabled=True SnapshotQuotaMb=1024
   controls: 2048 -> 2048   1024 -> 1024   512 -> 512
   ```
   `ExperimentalGate.cs:69` clamps only negatives, so 0 survives to `Save`. Eviction is permanent
   (`SnapshotStore.cs:787` skips only on `<= 0`; `:829-836` DELETEs in a committed transaction).
   ⛔ **It violates a written spec rule**: `docs/teleport-coord-library-spec.md:618` —
   `DefaultIgnoreCondition` **MUST NOT** be `WhenWritingDefault` where a legitimate type-default
   value can be saved. Five sibling sites already know the trap by name
   (`UiOptionsSettings.cs:22-25`, `CoordinateLibraryFile.cs:215`, `CoordinateLibraryStore.cs:23`,
   `CoordinateLibraryTests.cs:226`, `UiOptionsStoreTests.cs:123`).
   ⭐ **Blast radius checked and it is a lone case** — the other two context-level users are safe:
   `ClassDenylistSettings` holds `List<string> = new()` (reference-type default is `null`, an
   empty list is still written), and `AobUsageRecord`'s ints/bools carry no initializer at all
   (its only initialized non-string is `Version = 1`, and 0 is never a legitimate version).
   `AobMakerMessage`'s per-property `[JsonIgnore]`s are outgoing wire fields, not persisted state.
   ✅ **FIXED IN SOURCE 2026-09-10 — the fix pass's first row (HIGH first).**
   - **The fix:** `ExperimentalSettingsJsonContext` no longer sets `DefaultIgnoreCondition =
     WhenWritingDefault`, the spec-conforming repair. `AobUsageFile.Version` is marked
     `[JsonIgnore(Condition = Never)]`, which is behaviour-neutral and states the intent.
   - **The gate:** `tools/check_json_default_ignore.py` is now registered in `check_all.py`.
   - **Red before green:** `ExperimentalGateTests.SnapshotQuotaMb_Unlimited_Zero_SurvivesARoundTrip`
     failed first, *"Expected: 0 / Actual: 1024"*, the exact defect, then passed after the fix.
   - **Results:** UI tests **4802 / 4802**; `check_all.py` **21 gates, 0 failed**.
   - ⬜ **Live verification is deferred to the end of the fix pass**, as the maintainer directed. ✅ *Backlog L1
     PASSED 2026-09-12; the row moved to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md) on 2026-09-26.*
     1. In an AOT build, pick *Unlimited*, restart the UI, and confirm `experimental.json` carries
        `"snapshotQuotaMb": 0` and the combo still reads Unlimited.
     2. Confirm no snapshot is FIFO-deleted on the next capture.
   - ⚠ **Not covered by this fix:** the escalation's second, latent hazard (`MbToLabel` maps a
     non-preset quota to "1 GB", and nothing pins it to `AutoSnapshotPlanner.QuotaPresetBytes`). It is
     still open; see below.

**MED**

3. ✅ **`[W1-SPC-JOINMODE]` SPC persists its own auto-chosen join mode and replays it as a fake
   user override.** `SpcQueryViewModel.cs:521`. Opening the SPC tab auto-ticks the two newest
   picks (`:472-478`) and calls `AutoSelectJoinMode` (`:481`), so `In-session` reaches
   `ui-options.json` with **zero user action**. On restart `ApplyOptions`
   (`MainWindowViewModel.cs:2532`) writes it through the public setter; the value differs from the
   `Strict` default so the changed-hook fires with the programmatic flag false and latches
   `_joinModeUserOverride`, which has exactly one write and one read and is never reset.
   `AutoSelectJoinMode` then early-returns forever and the documented cross-session fallback to
   Strict is dead. `docs/experimental-snapshot-spc-pivot.md:448` states the In-session key is only
   valid *"while the object lives"* — using it across launches joins on GObjects slot number.
   ⚠ MED not HIGH: the mode IS visible (combo, status line, per-pick `SessionShort`).
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B15).
   - Auto-selection only ever picks In-session or Strict, so the only fake override ever came from a
     persisted **In-session**, and In-session is launch-scoped by definition. It is now never written
     (`JoinModeForOptions` writes Strict in its place) and never restored
     (`RestoreJoinModeFromOptions` drops it, and anything outside `JoinModeOptions`).
   - A persisted **Loose** can only be the user's, so it still restores as an override, exactly as a
     combo pick does.
   - `MainWindowViewModel`'s `ApplyOptions` / `BuildOptions` call the two members.
   - **Tests.** The wiring lives in `MainWindowViewModel`, which no test constructs, so the red-first
     test is a SOURCE pin (`JoinMode_OptionsWiring_GoesThroughTheSessionSafeMembers`). The members'
     behaviour tests cannot compile before the fix, so their red is the mutation check:
     - an auto-chosen In-session is persisted as Strict;
     - a restored In-session no longer blocks the cross-session fallback;
     - a restored Loose is kept;
     - an unknown value is ignored.
   - ✅ **Review follow-up 2026-09-11** (adversarial review of B14–B21, `spc-restore-doc-strict`, LOW).
     - "The only fake override ever came from a persisted In-session" was incomplete. **Strict** is
       also what an auto In-session is written as, and the default and the auto fallback besides, so a
       persisted Strict cannot be told from a pick nobody made.
     - Restoring it through the setter latched the override. That was latent only because the one
       call site runs while the combo already holds Strict.
     - `RestoreJoinModeFromOptions` now skips Strict like In-session, so the doc holds in every order.
     - Restoring Strict after an auto In-session went red first. 1/1 mutants killed; UI 5088/5088.

4. ✅ **`[W1-PIVOT-SESSION]` Class Pivot row handoffs have no cross-session gate.** (FIXED IN SOURCE 2026-09-11, batch B14)
   `ClassPivotViewModel.cs:165/169` are `SelectedResult != null`; `_engineState` is assigned at
   `:226` and **read nowhere**, while both siblings compare `state.GameSessionId`. Open in Live
   Walker / Copy Address / the two Locates hand a dead process's `obj_addr` to the running game;
   `NavigateToAddressAsync:2812` validates format only and `CopyAddressAsync` validates nothing.
   Worse, `RefreshAsync:501-503` defaults to `Snapshots[0]`, so right after a reconnect the
   default selection IS a previous-launch snapshot. **Historical omission, not a decision** —
   `534314f4` (2026-06-16) added the gate to exactly four files, all Snapshot/SPC, and Class Pivot
   had shipped in `e554639c` (2026-06-02).
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B14, with the P6 detector registered in the same commit).
   - `CanUseResultRowActions` requires a selected row AND results that belong to the live session
     (`_currentSessionId`: set in `SetEngineState`, cleared in `ClearOnDisconnect`), the shape
     Snapshot Diff and SPC use. `CanLocateResult` / `CanLocateResultInGWorld` read it, and Open in
     Live Walker and Copy Address now bind it as `IsEnabled`.
   - The session is STAMPED on the results when they are set, not read from the picker. A DataTable
     run walks the live process whatever the snapshot picker shows, and the picker can move after
     a run.
   - `tools/check_session_gate.py` is registered in `check_all.py`, and the tree is 20/20 gated.
   - **Tests, red first:** `RowHandoffs_AreDisabled_WithNoLiveSession`,
     `RowHandoffs_AreDisabled_ForAPreviousLaunchSnapshot` (which also pins that the post-connect
     DEFAULT is the old launch) and `RowHandoffs_Close_OnDisconnect`.
     - Controls: the current launch, and DataTable rows under an old snapshot pick. The DataTable
       one is what kills a gate keyed on the picker.
     - The AE10 test keeps its point (the client GWorld flag plays no part) under a same-session
       connect; "selection is the only precondition" is exactly what this row ends.
     - `SetEngineState` now keeps its refresh task (`PendingRefresh`), a behaviour-neutral test seam
       as in SnapshotViewModel.

5. ✅ **`[W1-DISCOVER-ARRAY]` "Use →" on a struct-array discovery candidate ticks nothing.** (FIXED IN SOURCE 2026-09-11, batch B16)
   `ClassPivotViewModel.cs:1122`. `BuildDiscoverSql` puts `array_field, elem_index` in the
   identity key and renders `Array[N].Inner`, but `ListPivotFieldsAsync` is `… AND array_field IS
   NULL`, so the name can never match; both lookups return null with no branch that reports it,
   the class match still succeeds, and the pivot runs with 0–3 unrelated pre-ticked fields and a
   status line that reads like success. Array rows rank HIGH by construction —
   `SelectivityWeight = 3.0` rewards exactly the few-instance change an array element produces,
   and `PivotDiscoveryEngine` contains no occurrence of "array" anywhere.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B16, one commit with `[W1-ARRAYCOUNT]`).
   - Discovery already read `array_field` and the inner prop separately, and flattened them into
     the display name. `DiscoveryInput` / `DiscoveryCandidate` now carry `ArrayField` + `InnerProp`,
     and the engine copies them from the group's representative.
   - "Use →" on an array element pivots it through the **Snapshot Array** source: the class, then
     the candidate's OWN array (the array-field load auto-selects the first one), its inner prop,
     then Run.
   - Every lookup that finds nothing says so and runs nothing, the scalar path included: a pivot of
     the pre-ticked fields under a normal status line read as the candidate's own result.
   - Left as is: array elements still rank high by construction (`SelectivityWeight` rewards their
     few-instance change). That is ranking, not this row's silent failure.
   - **Tests, red first:** "Use →" on `Cargo[1].Quantity` (the fixture's `Bags` array sorts first, so
     the auto-pick is the wrong one) and the scalar "Ghost" prop. The two array refusals construct a
     candidate with the new fields, so they cannot compile before the fix; their red is the mutation
     check.
   - ✅ **Review follow-up 2026-09-11** (adversarial review of B14–B21: `discover-array-keyless` MED and
     `pivotfor-silent-miss-twin` LOW, both CONFIRMED).
     - **Keyless elements collapsed into ONE group.** `PivotArrayAsync` gave every element with no inner
       key (no FName / integer key, or a leaf container) the constant key `"(no key)"`. All elements of
       all owners fell together, under a status line saying "elem index group(s)". B16's Use → sent that
       population into it.
     - A keyless element now groups by its own index (`[N]`), which is what the status line and the
       array picker ("key = (elem index)") already said. The collapse itself dated from 0b2abf1f (C6).
     - **The C5 right-click handoff was the same silent miss, one caller over.** `PivotForAsync` said
       "Ready: … press Run Pivot" for a prop the shared helper never ticked (right-click hands off ANY
       field). It now says the prop is not pivotable. A prop that is the key field still reads Ready.
     - **Tests, red first:** a keyless two-owner array, and a handoff of an uncaptured prop.
       2/2 mutants killed; UI 5087/5087.
   - ✅ **Second review follow-up 2026-09-11** (the second adversarial review, of 4880a779: two LOW).
     - **"A prop that is the key field still reads Ready" held in Field mode only**
       (`pivotfor-identity-keyfield-silent-miss`, CONFIRMED).
       - A class with no good key opens in Identity mode, with the key picker on its alphabetically first
         field. That field groups nothing.
       - The shared helper still skipped ticking it, so a handoff of that very prop left it out of the pivot
         under a "Ready" status.
       - The helper now skips the key pick only in Field mode.
     - **"Only captured numeric fields can be pivoted" was false for a struct array**
       (`pivotfor-array-field-misreported-unpivotable`, PLAUSIBLE). A captured struct array pivots under the
       Snapshot Array source.
       - `PivotForAsync` now asks the store for the class's captured arrays before it says a prop cannot be
         pivoted, and points a struct array at that source.
       - It does not switch the source itself: the handoff still only prepares.
     - **Tests, red first:** an Identity-mode handoff of the key pick, and a struct-array handoff. A
       separate control pins that the keyless fixture really opens in Identity mode on "Amount", so a
       fixture drift fails there rather than passing the red test for free. 2/2 mutants killed; UI 5103/5103.
   - ✅ **Third review follow-up 2026-09-12** (review 3, of c294e314: two LOW, both CONFIRMED. A third
     finding, about the field-list pre-tick, was refuted as outside this row).
     - **An element handoff missed the redirect.** Value Search hands off a struct-array inner value by
       its display name (`Cargo[3].Quantity`, Radar's `FieldDisplayName`). That name matched no array, so
       the handoff still said "not a pivotable field". The part before the `[` now names its array
       (`ArrayFieldOf`).
     - **A class with only struct arrays was called missing.** With no scalar field it has no row in the
       class list, so the helper said it "is not in the selected snapshot". `PivotForAsync` now asks the
       store for its arrays and points them at the Snapshot Array source.
     - **Tests, red first:** an element-named handoff, and a class with no scalar field. 2/2 mutants
       killed; UI 5132/5132.
   - ✅ **Review 4 follow-up 2026-09-12** (of c5511519: LOW, CONFIRMED). The arrays-only branch ignored the
     handed-off prop. It named the first array BY NAME (the store orders by `array_field`), so
     ("CargoHold", "Cargo[3].Quantity") was sent to "Ammo". A prop that is no array at all got the same
     line, and was never told it is not pivotable. `ArraysOnlyStatus` now reads the prop as the class-found
     branch does: its own array when it names one; otherwise "not a pivotable field", with the class's
     arrays still pointed at. Red first with a two-array class; 4/4 mutants killed; UI 5154/5154.

6. ✅ **`[W1-CONTAINER-STALE]` TMap/TSet/TArray previews are frozen at the first walk — and the
   staleness reaches EXPORT.** `LiveFieldValue.cs:294/324`. `UpdateDisplay` takes the in-place
   `CopyLiveValuesFrom` branch on every same-object Refresh (`LiveWalkerViewModel.cs:6524-6544`),
   and `MapElements`/`SetElements` are `init`-only and absent from the copy list — they cannot
   even be assigned there. The DLL re-emits both on every walk (`Fern.cpp:1621-1641`, `:1657-1669`)
   and `DumpService` parses them; they are dropped. The class header states the broken invariant
   itself (`:104-106`).
   ⭐ **Two independent mechanisms, same symptom**: `ArrayElements` IS copied, but it is a bare
   `{get;set;}` with no `[ObservableProperty]`, assigned AFTER `ArrayCount` — count unchanged
   raises nothing at all, count changed raises while the OLD list is still in place.
   ⛔ **Why this is MED and not a cosmetic LOW:** `UpdateSelectedFields` stores the surviving row
   OBJECTS, and both exporters read those lists directly — `CeXmlExportService.cs:671/680/702/710/
   3329/3347/3490`, `CsxExportService.cs:551/560/612/652/732/840`. **A CE table or CSX export
   taken after a Refresh carries first-walk values**: wrong data leaving the app into another
   tool. Mitigation: refreshing while already inside the container view is clean (`:5131-5144`).
   ✅ **FIXED IN SOURCE 2026-09-11**, in one commit with `[P4-CONTAINER-BASE]` and `[P4-PTRCLASS]`,
   as planned.
   - **Plain-field backing:** `MapElements` / `SetElements` (and the six geometry and base members,
     see the fix trap under "Widenings") are init-only to the outside, backed by plain fields that
     `CopyLiveValuesFrom` refreshes.
   - **Order:** they are assigned FIRST and silently, then the observable members. After that, one
     explicit `DisplayValue` + `ValueTooltip` notification fires whenever an element list was
     replaced.
   - **Red → green:** map, set, array at the same count, and array that grows (4 tests), each red on
     the recorded mechanism first.
   - **Evidence and live check:** in the `[FIXPASS-2026-09-10]` ledger and backlog.

**LOW** — 7 rows: ✅ `[W1-GROUP-DENYLIST]` (FIXED IN SOURCE 2026-09-12, batch L23: the group status names how many classes the Diff denylist hid and where to see or clear them, on the no-match line too; red first) Group mode filters by a persisted denylist it gives no way
to see or clear (the *applying* is documented design — `docs/snapshot-group-match-spec.md:255`;
only the non-disclosure survives, and `GroupStatusText` already discloses the sibling
`PerSlotCapHit` cause) · `[W1-ARRAYCOUNT]` the Class Pivot array-field picker's element count is a
ROW count, inflated by inner numeric props, and `ArrayPivotStoreTests.cs:90` pins the wrong value
with a one-inner-prop fixture (✅ FIXED IN SOURCE 2026-09-11, batch B16: it counts distinct (owner, element) pairs now, red first with a two-prop fixture) · ✅ `[W1-PARTIAL-MARK]` (FIXED IN SOURCE 2026-09-12, batch L25: a new additive `partial_reason` column, `cap` / `disklow`, shown in the grid label and every picker line; the partial stays usable, so the auto-clean keeps it; red first) a cap/low-disk partial has no PERSISTED marker
(⛔ **the fix is a new marker, NOT `is_usable=0`** — see the refuted-fix note below) ·
✅ `[W1-PIVOT-LOADCTS]` (FIXED IN SOURCE 2026-09-12, batch L18: one CTS per list, pinned by a class load gated on its token) one shared `_loadCts` lets a field load cancel an in-flight class load with
no restart, leaving a stale picker · ✅ `[W1-DT-TRUNC]` (FIXED IN SOURCE 2026-09-12, batch L22: the Run keeps the load's "(showing N of M)", pinned red first) DataTable pivot Run overwrites its own
truncation notice with a bare row count, 17 lines above an array branch that gets it right ·
✅ `[W1-PIPEBUSY-LOG]` (FIXED IN SOURCE 2026-09-12, batch L26: on the connect timeout the bridge asks whether the pipe EXISTS, and a busy one is a Warn naming the likely holder; red first through an internal seam) pipe-busy is logged as "Cheat Engine not running" (see below) ·
✅ `[W1-WINMM-LOADMODE]` (FIXED IN SOURCE 2026-09-12, batch L27: the classifier names all four proxies, and a symmetry pin against Methode's `kProxyDllNames` keeps it so) `Fern.cpp:1408` omits `winmm.dll` from the proxy classifier so it never
earns a confirmed-proxy record.

- ✅ **`[W1-GATE-JSONDEFAULT]`** *(registered 2026-09-10 as `check_json_default_ignore`, in e8e52a4f
  with the `[W1-QUOTA-UNLIMITED]` fix; this marker was stale until 2026-09-11)* — fail any property under a `WhenWritingDefault` JSON context
  whose initializer differs from `default(T)`. It would have caught `[W1-QUOTA-UNLIMITED]` at
  commit time, the rule is already written down (`teleport-coord-library-spec.md:618`), and the
  whole-tree population is **one file**, so the gate ships green after one fix.
- ✅ **`[W2-POSEATTACH-QUIETPOLL]` MED** (FIXED IN SOURCE 2026-09-11, batch B22b) — `TeleportViewModel.cs:1013`/`:1017`.
  - `RefreshPoseQuietAsync`, the 500 ms auto path the tab is left in, calls `ApplyPoseAndMovement(p)`
    and never surfaces `ParentRelative`. Only the manual ↻ sets the ⚠ PARENT-RELATIVE status
    (`:1066`), and any later status erases it.
  - The pipe has published `parent_relative` since 242d48c4, so this is UI-only and testable
    offline.
  - The severity is inherited from `[POSEATTACH]`; the record gave this residual none of its own.
  - This is the only recorded P7 instance.
  - ✅ **FIXED IN SOURCE 2026-09-11** (batch B22b). The degraded read is now a STATE, not a message.
    - `PoseParentRelative` is set in `ApplyPose`, so the quiet poll, the manual ↻ and every other
      pose path share it. It shows as a persistent "⚠ parent-relative" chip beside the source chip.
    - A reply with no read metadata (`teleport_relative`, see `[W2-TPREL-MAP]`) keeps the last
      state instead of clearing it. The disconnect clears it with the rest of the pose.
    - The manual ↻'s status message stays as the fuller explanation; the chip is what survives.
    - **Tests, red first:** the quiet poll surfacing it, a directional TP keeping it, the disconnect
      clearing it, and the chip bound in the panel. A healthy read clearing it is the control.
- ✅ **`[A2-CABI-TELEPORT-PARENTREL]` LOW** (filed 2026-09-12 by review 5 of 76f93b94; FIXED IN SOURCE 2026-09-12, batch L44) — the C ABI pose getters carry no parent-relative flag.
  - `UE5_TeleportGetPose` (`Frieren.cpp:1282`) passes `nullptr` for `outParentRelative`, and
    `UE5_TeleportGetMarker` / `UE5_TeleportGetLast` copy `m.P` and drop `m.ParentRelative`. None has a parameter
    that could report it.
  - A `loadLibrary` / `callFunction` caller on an attached pawn whose world read failed gets rc 0 and
    parent-relative numbers, with no way to tell them from world coordinates.
  - Also: `BugItSave` records `s_bugItMarker.ParentRelative`, and nothing reads it (`BugItGo` uses only `m.P`).
  - ⚠ **Fix shape:** new exports (a flag out-parameter, or an `...Ex` variant), never a change to the existing
    signatures, which CE scripts call by position. The C ABI export count is pinned by `check_derived_counts`,
    and `docs/dll-spec.md` lists the exports.
  - ✅ **FIXED IN SOURCE 2026-09-12** (batch L44), exactly that shape.
    - `UE5_TeleportGetPoseEx`, `UE5_TeleportGetMarkerEx` and `UE5_TeleportGetLastEx` are the same getters plus
      `int32_t* outParentRelative` (nullable).
    - The pose read passes the flag `GetPose` already computes; the marker reads copy the stored `m.ParentRelative`.
    - The originals are unchanged. The export count is 60 → 63 at every derived site, and dll-spec gains the three rows.
    - **Red first:** an InvokeScriptTests source pin, because Frieren.cpp reaches no test target. It checks the three
      declarations, that the original signatures are intact, and each Ex's flag source.
    - ✅ **Residual fixed 2026-11-03** under the census row `[TELEPORT-BUGITGO-PARENTREL]`: `BugItGo` now refuses a
      BugIt whose `ParentRelative` is set (`-16`, nothing moves).
- ✅ **`[W2-TPREL-TRANSPORTS]` LOW** (FIXED IN SOURCE 2026-09-12, batch B29b) — `Mimic.cpp:1176-1177`, `Frieren.cpp:1346-1347` (the table above).
  - Both call `TeleportRelative` without `&landingKnown` and publish the zero-initialised
    `Pose p{}` as the landing. The pipe half was fixed in 5058e971.
  - The mailbox half follows the `MAILBOX_CONTRACT` rules, and its live check needs CE.
  - ✅ **FIXED IN SOURCE 2026-09-12** (batch B29b). Both transports now pass `&landingKnown`. An unknown
    landing is published as NaN, never the zero-initialised Pose:
    - TP_OP_RELATIVE writes NaN doubles plus pose-flag bit1 (contract 4, see `[W2-MARKER-PARENTREL]`);
    - `UE5_TeleportRelative` fills `outNewPose6` with NaN, with `rc` still 0 because the move worked.

    The pin is the same source pin. 4/4 mutants killed; UI 5144/5144.
#### The fix list — 5 distinct rows, none repaired

**MED** — 3 rows, all OBJTREE.

1. ✅ **`[W3-CONSOLE-REINVOKE]`** (FIXED IN SOURCE 2026-09-11, batch B11) `ConsoleViewModel.cs:486`. The sticky-instance self-heal fires on
   `!result.Success`, which is true for **every** non-zero ProcessEvent code — including
   **`-5` (game-thread dispatch timeout)**. `Stark.cpp:412-423` states verbatim that on `-5` *"The
   request stays queued"* and will execute when the game thread next drains, and
   `Fern.cpp:5580-5588` deliberately **leaks the FString buffers** for exactly that reason. So a
   `-5` makes the UI enqueue the **same exec command a second time** — and a stateful console
   command (give item, spawn, teleport, set) then runs twice.
   ⛔ **Fix is partly unsafe**: excluding `-5` is correct; the finding's repair also covers `-4`,
   and **that half must be refused** — a stale pin produces `-2`/`-4`, never `-5`.
   ✅ **FIXED IN SOURCE 2026-09-11, the safe half only.**
   - The self-heal skips its retry on `Constants.InvokeDispatchTimeoutResult` (-5). The constant
     is named, with a comment citing Stark.cpp's timeout path, where "The request stays queued".
   - It keeps the pin, because the queued call runs on it.
   - The status says the command is still queued and was not re-sent.
   - `-2` and `-4` still self-heal: the refused half.
   - **Tests.** `DispatchTimeout_on_a_pinned_invoke_is_not_resent_and_keeps_the_pin` was red
     first: it counts invocations, checks the status, and checks that the pin survives.
     `StalePin_minus4_is_still_retried` is the control, green both ways; the existing `-2`
     self-heal test is unchanged.
   ✅ **Review follow-up 2026-09-11** (the review of B09-B12; B11's share was 5).
   - **A timeout on the self-heal RETRY got no note.** The flag was taken from the first result,
     and the class-name retry goes through the same queued dispatch. So a stale pin (`-4`) followed
     by a retry that timed out (`-5`) said nothing about the queued call. The note now reads the
     FINAL result; the first one still only gates the retry. Red first:
     `DispatchTimeout_on_the_self_heal_retry_is_reported_as_queued`.
   - Pinned: the note stays off `-2` / `-4`, and an unpinned `-5` is reported and not re-sent.
   - **Two DLL-side twins are filed as their own rows below**, both pre-existing and outside this
     row's scope: `[W3-DUNSTE-QUEUED]` (MED) and `[W3-DEBUGCAM-QUEUED]` (LOW).
2. ✅ **`[W3-XREF-CAP]`** (FIXED IN SOURCE 2026-09-11, batch B25) `PropertyXrefDialog.cs:433`. `Aura::FindPropertyXrefs` and
   `FindFunctionsByClassParam` self-cap each worker at `maxResults` then `ConcatTruncate`, and
   **neither folds the cap into any published flag** — both set only
   `out.stats.deadlineHit = scan.incomplete()`, which covers the clock and worker faults but never
   the cap. The dialog renders a capped page as a complete answer.
   ⭐ **Same shape as W1's `[W1-SNAP-FAULT]`, one layer over**: a cap that six sibling sites publish
   and these do not.
   ⛔ **THE CHEAP FIX IS ACTIVELY HARMFUL** — do **not** copy `Aura.cpp:8255-8256`'s
   `if (size >= maxResults) deadlineHit = true;`. That is the very conflation P5 names.
   ⚠ *This line first cited "`docs/todo.md:1314`" as the open row, but that line never held one. The
   value scan's cap merge is recorded only as a rig note in `docs/verification-register.md` (D2,
   note (c), `Aura.cpp:8244`); see the P5 row of the Track-A table.*
   ⚠ **Four call sites, not one**: `InstanceFinderViewModel.cs:977` and
   `GameClassFilterViewModel.cs:356` also call `FindFunctionsByClassAsync(..., 200, ct)` and read
   only `Scan.DeadlineHit`. ⚠ And the only existing hint is **accidental and misleading**:
   `Fern.cpp:4809` reuses `functions_with_script` as "matched" and `Aura.cpp:6130` sums across
   workers that each self-cap, so a capped 8-thread scan can print *"(1,432 matched)"* beside 200
   rows. Do not mistake that for a disclosure when fixing this.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B25). The cap is its own published flag, never folded into
   `deadlineHit`: the recorded unsafe fix, and the P5 conflation, are what did not land.
   - **DLL.** `PropertyXrefStats` gains `capHit` and `cap`, the effective cap.
     - A pure helper beside `ConcatTruncate`, `MergedScanCapHit`, sets it before the merge moves the
       elements out.
     - It is set when a worker reached `maxResults`, or when the workers together found more than
       `maxResults`. A worker at its cap stopped there, so its range MAY be unfinished. The helper cannot
       tell that from a worker whose last object happened to be its 200th match, and flags both:
       conservative, which suits a `200+` cell. Every worker below its cap, with the total within it, is
       NOT capped. *(Corrected by review 3: this line first said a worker at its cap "was not finished".)*
     - Both scans set it, and Fern publishes `cap_hit` / `cap` in both handlers' `scan` objects.
     - An additive wire key: no contract bump, and the CE mailbox is untouched.
   - **UI, FIVE sites, not four.** The dialog, plus four batch loops. Property Search and Interesting
     Properties call `FindPropertyXrefsAsync(…, 200)` and hit the same cap; this row named two batch
     sites.
     - A capped cell shows its count as a lower bound (`200+ · …`). It is NOT a partial cell: a re-run
       asks for the same 200, so it cannot find more, and treating it as partial would re-scan it forever.
     - Its own status clause, `PartialResultNotice.BatchCapClause`, names the cap as the cause.
       `BatchPartialClause`'s "hit the scan deadline … a 0 means not found YET" fits neither the cause
       nor a capped row, which is never 0.
     - The dialog's status comes from a pure `XrefFormat.XrefDialogStatus`: "200+ function(s)", and
       "[CAP HIT — only the first 200 are listed; more may exist]".
     - In class mode the "(N matched)" sum reads as a lower bound when capped, since it adds up
       workers that each self-capped: the accidental "hint" this row warned about.
   - **Tests, red first** against inert stubs:
     - `dll_core_test`: the helper's cases, and a real `FindPropertyXrefs` over the fake object pool
       (five matching UFunctions: cap 3 is capped, cap 10 is not);
     - the cell, the clause and the dialog status as pure tests;
     - the batch loops that have a harness;
     - DumpService's parse over a mock pipe.

     11/11 mutants killed; dll_core_test 214/214; UI 5112/5112.
   - ⚠ **Documented survivors, by construction:** `FindFunctionsByClassParam`'s call site (it mirrors
     `FindPropertyXrefs` line for line, and no test builds UFunction param chains), and Fern.cpp's two
     serialisers (compiled by no test target). The real `UE5Dumper` build and the live check cover them.
   - ✅ **Review follow-up 2026-09-12** (review 3, of F7 / B23b / B24 / F4b / F5b / B25: 9 survived, 2
     refuted; this row's share was one LOW, `batch-cap-clause-overclaims`, CONFIRMED).
     - The batch status said rows "matched more than" the cap. The DLL knows only that a worker REACHED it,
       which means "more may exist", not "more exist".
     - It now reads "reached the 200-result cap … only the first 200 are listed, and more may exist", the
       dialog's own wording. The helper's comment dropped the same overclaim.
     - **Test, red first:** the clause claims only what the DLL knows. 1/1 mutants killed; UI 5130/5130.
3. ✅ **`[W3-BATCH-METHOD]`** (FIXED IN SOURCE 2026-09-11, batch B20) `InterestingFunctionsViewModel.cs:331`. `BatchFindFuncPropsAsync`
   consumes `res.Props` and `res.BudgetHit` and **never reads `res.Method`**. The DLL publishes
   four method tags and **two of them mean nothing was analysed at all** — `"none"`
   (`Aura.cpp:6257`, UFUNCTION_FUNC offset never resolved on this build) and
   `"blueprint_no_script"` (`Aura.cpp:6289`, refused so the shared interpreter is not disassembled
   and misattributed). The "Uses" column writes a bare **0**, indistinguishable from "analysed, found
   none". No DLL change and no contract bump needed — `method` is already published
   (`Fern.cpp:4855`) and already parsed (`DumpService.cs:1329`).
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B20; no DLL change, no contract bump).
   - `FunctionPropRefsResult.NotAnalysed` names the two tags that mean nothing was looked at. An
     unrecognised future tag is not treated as one.
   - The batch reads it: such a row's cell is `n/a` (`PartialResultNotice.NotAnalysedCell`), never a
     bare `0`, and the summary adds a clause counting them (`BatchNotAnalysedClause`).
   - The single-function `FunctionPropsDialog` already handled both tags; the batch was the only
     consumer that did not.
   - **Tests, red first:** a theory over `none` / `blueprint_no_script`. The control over `bytecode` /
     `disasm` keeps a bare `0`, green both ways.
   - ✅ **Review follow-up 2026-09-11** (adversarial review of B14–B21, `batchmethod-bytecode-unread`,
     LOW/PLAUSIBLE). B20's premise, that only two tags mean nothing was analysed, was incomplete.
     - `WalkFunctionPropertyRefs` set `method = "bytecode"` BEFORE reading the Script buffer, and
       returned empty refs when that read failed. That happens with a stale or freed allocation, or a
       mis-resolved `USTRUCT_SCRIPT`. The batch then wrote a bare `0` for a function nobody scanned.
     - The DLL now tags that case `bytecode_unreadable`. `NotAnalysed` includes it, and the
       single-function dialog says NOTHING was analysed, as it does for `blueprint_no_script`.
     - No contract bump: `method` is a pipe string the UI already reads; the mailbox is untouched.
     - **Tests, red first:** a third row in the batch theory, and a `dll_core_test` block. An
       unreadable Script buffer is tagged `bytecode_unreadable`; the control, a readable Script with
       no anchor opcode, stays `bytecode`. 2/2 mutants killed (one UI, one DLL); UI 5090/5090; dll_core_test 191/191.
   - ✅ **Review 3 follow-up 2026-09-12** (`bytecode-unreadable-doc-refusal`, LOW, CONFIRMED). Doc-only.
     - The model's doc still said "the last one is a REFUSAL" after `bytecode_unreadable` was appended, so
       it gave the new tag `blueprint_no_script`'s interpreter rationale.
     - It now names both refusals and each one's cause.
     - The DLL-side lists, Aura.h's `FunctionPropRefResult::method` and Fern's `walk_function_props`
       comment, now carry the two values.

**LOW** — 2 rows: ✅ `[W3-CAP-NOSAVE]` (FIXED IN SOURCE 2026-09-12, batch L30: both caps added to their persist sets, plus a symmetry pin over every BuildOptions line so the next instance fails a test; red first) `PropertySearchCap` and `ClassListCap` round-trip through
`ApplyOptions`/`BuildOptions` but are in **neither** persist set, so `Track()` never calls
`ScheduleOptionSave()` — raising a cap and touching nothing else writes nothing to disk (**found
independently by both APP-SHELL lenses**) · ✅ `[W3-DIP-PIXELS]` (FIXED IN SOURCE 2026-09-12, batch L31: the state machine is given the window's RenderScaling through `SetScale`, pushed with every `SetScreens`; the stash stays in DIPs and only the visibility test converts; red first with the AF21 geometry) `WindowRestoreState.PositionAcceptable`
passes DIP-sized `_pendW`/`_pendH` straight into `WindowPlacement.IsVisibleEnough`, whose header
states *"All coordinates are PHYSICAL pixels"* — the audit-#5 **AF21** unit fix landed in
`MainWindow` and never in this newer 100%-band twin. ⛔ The tempting mechanical fix is harmful; the
safe form is to give `WindowRestoreState` a scale it does not currently have.

##### ✅ `[W3-DEBUGCAM-QUEUED]` LOW — `UE5_SetDebugCamera` folds a queued toggle (`-5`) into `-1`, and every caller invites a second toggle (FIXED IN SOURCE 2026-09-12)

`Frieren.cpp:1248`. The stateful `ToggleDebugCamera` goes through the queued `UE5_CallProcessEvent`,
and any `r != 0`, `-5` included, returns `-1`. Every consumer reads `-1` as "nothing happened":
- both view models say "no live CheatManager / unreadable state (enter gameplay first)";
- the CE Debug Camera record says the game refused the toggle, and UNTICKS itself.

With the game stalled, Force ON queues a toggle and reports failure. A second Force ON still reads
the state as OFF and queues another. On refocus both drain, ON then OFF, against an API documented
as idempotent.
- Pre-existing and outside B11's scope. The refuter judged it LOW: the re-send is prompted, not
  automatic. The 2026-08-13 audit refuted "escalate to the swap on `-5`"; it did not address this.
- ✅ **Probable fix:** return a distinct "queued" code, and have both view models and the CE script
  say "queued; it will run when the game thread is free — do not re-send", without unticking.
  ⚠ Refusing to enqueue while `Stark::IsGameThreadResponsive()` is false is NOT enough on its own
  (review of c8d409f4): its 500 ms grace lets the FIRST press through, the same mechanism as
  `[W3-DUNSTE-QUEUED]` step 1, so it only stops the second toggle. The distinct code is the only fix
  that covers both the misreport and the CE untick.
  ⚠ A new return code reaches the CE script, so check `Mimic.h`'s contract rules first.
- ✅ **FIXED IN SOURCE 2026-09-12** (batch L43), the probable fix:
  - `Stark::StatefulToggleFailure` (header-inline) passes a timed-out `-5` through as
    `kInvokeTimedOutStillQueued`; every other failure is still `-1`. `UE5_SetDebugCamera` returns it.
  - Mimic's `CMD_SET_DEBUG_CAMERA` puts "toggle queued -- do not re-send" in `errorMsg`.
  - Both view models show an amber **Queued** badge and "do not press Force again: a second toggle
    would undo the first" (`Constants.DebugCameraToggleQueuedResult`).
  - The CE record tests `-5` BEFORE `state ~= req`. `[ENABLE]` says it is queued and does **not**
    untick; `[DISABLE]` only `dbg()`s it (`[W2-CEGEN-MODAL]`). Neither closes the window.
  - Docs: Frieren.h, Mimic.h CMD 7, Fern's pipe reply, IDumpService, dll-spec, and
    `ue5_invoke_helper.lua` (its `[ENABLE]` example unticked on `-5` too).
  - **Not a contract bump**, following Mimic.cpp's MB3: a new negative result code is not a contract
    change, because every script treats non-zero as failure and renders `errorMsg`. `[W3-CONSOLE-REINVOKE]`
    already passes `-5` raw. An old `.CT` reads `-5` as a failure and unticks, which is today's
    behaviour, not a break. The surface hash does not move (comments only).
    ⚠ **Recorded, not resolved:** Mimic.h's own list says item 4, "Status / InitState values, or
    result-code meanings", IS contract. MB3 and item 4 disagree about new negative codes; one of the
    two should be reworded.
  - **Red first:**
    - dll_helpers_test DBGCAMQ pins the mapper against an inert stub, with `-4` / `-7` controls.
    - ConsoleViewModelTests and TeleportViewModelTests check the badge and the text.
    - DebugCameraScriptGeneratorTests pins that the queued branch comes first, never unticks and
      never closes. EveryEnableBailout's 8-line window cannot tell, because the failure branch's untick
      sits right below the queued message.
    - An InvokeScriptTests source pin covers Frieren and Mimic.

---

#### The fix list — 5 rows, +1 filed while fixing B23 (each carries its own ✅/⬜)

**MED** — 2 rows.

1. ✅ **`[W5-CEXML-FSTRING]`** (FIXED IN SOURCE 2026-09-11, batch B23; its TArray half reached a live game only through the Live Walker's element fetch until `[W5-STRARRAY-ELEMENTS]`) `CeXmlExportService.cs:3414`. CE XML **drops the whole FString
   family** — `StrProperty` / `Utf8StrProperty` / `AnsiStrProperty` — when it is a **TMap key or
   value or a TArray element**, while the same type exports as a working CE String everywhere else.
   `MapInnerTypeToCeField` has no arm for them and returns `null`; `EmitMapProperty`'s
   `if (ceVal != null) EmitLeaf(...)` then emits **nothing**, and the per-element folder is written
   out empty. ⚠ P3 at the path level: the UE5.5 string-type work reached the scalar path and not the
   container-element path.
   ⛔ **Obvious fix is unsafe**: adding the three arms routes them into `EmitLeaf`, which cannot
   write `Length` / `Unicode` / `CodePage` / `ZeroTerminate` — a CE String needs those.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B23), the safe way: NOT arms in `MapInnerTypeToCeField`.
   - Every container path checks `IsStringProperty` first and calls `EmitContainerStringLeaf`, which
     is `EmitStringLeaf` with `Offsets=[0]`: the scalar path's encoding, one Data-pointer hop.
     `MapInnerTypeToCeField` now carries a ⛔ comment saying why the three types are absent.
   - **Four entrances, not two:**
     - the TArray element;
     - the TMap key, in BOTH the element group and the record-flatten branch;
     - the TMap value;
     - a struct-array element's member (`:3211`), found while fixing: it became a placeholder folder.
   - TSet already worked (its element reaches `EmitFields`) and is the control.
   - **FText folded in**, as the note below asked: a `TextProperty` arm with the scalar path's 8-byte
     hex (the ITextData pointer). No clean CE String encoding exists for it.
   - Copy CE Field's fabricated tail reaches string arrays too, by the generic path's rule.
   - **Tests, red first:**
     - the array theory (all three string types, with their Unicode / CodePage flags and the
       Offsets hop);
     - the map key and value, the flatten key, the struct member;
     - the FText array and the fabricated tail.
     The TSet element is the control. ⚠ The FText test's first form counted `8 Bytes` across the
     whole document and the export's root is 8 bytes too. It was red for the right reason (1, not
     2); it now pins each element, and its red is shown by the mutation check.
   - ⚠ **Corrected by the review of 110cbb4e (MED, CONFIRMED): the TArray half was NOT inert.** The walk
     sends a string array no inline elements, but the Live Walker's array drill then FETCHES them through
     `read_array_elements`, and Copy CE Field from that view reaches this branch, fabricated tail included.
     What the walk itself lacked (so a top-level Copy CE XML still wrote a placeholder) is
     `[W5-STRARRAY-ELEMENTS]`. The first form of this bullet said "inert" without tracing that route.
1b. ✅ **`[W5-STRARRAY-ELEMENTS]`** MED (filed 2026-09-11 while fixing B23; FIXED IN SOURCE 2026-09-11, batch B23b) `Ubel.cpp:2223`.
   `IsScalarArrayType` admits no string type, and no other walker phase reads a `TArray<FString>` /
   `<FUtf8String>` / `<FAnsiString>`. So the walk sends such an array with its count and NO elements.
   - ⚠ **Corrected by the review of 110cbb4e.** This row first said "the Live Walker shows no elements
     for it". It does show them: its drill fetches them through `read_array_elements`, which ran them
     through `ReadArrayElements`. That reader decodes raw element bytes, so each row showed the 16-byte
     header's hex with an EMPTY value. That fetch is the half of this row a user actually saw.
   - A top-level Copy CE XML of the object had no inline elements to iterate, so it wrote a placeholder.
   - Fix: a string phase in the walker, like Phases D–J. It decodes each element with `ReadFString` /
     `ReadFUtf8String` and is capped by the Array Limit, like every other phase.
   - Rather than widening `IsScalarArrayType`: its reader (`ReadArrayElements`) decodes raw element
     bytes, and a string's bytes are a header, not the text.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B23b, the recorded shape).
   - **Phase L**, `Ubel::IsStringArrayType` + `ReadStringArrayElements`:
     - it decodes each 16-byte header with the existing `ReadFString` / `ReadFUtf8String`;
     - the stride is pinned to the header, as Phase D pins 8, so a garbage `FPROPERTY_ELEMSIZE` cannot
       move it;
     - an unreadable header is `"???"`, never `""`, by the D3/D5 rule. A readable header whose text does
       not read still comes back `""`, exactly as a scalar FString field does.
   - Both walker branches call it after Phase K: FProperty mode, and the UE4 < 4.25 UProperty mode. The
     walk now carries a string array's elements inline.
   - **Fern's `read_array_elements` dispatches string inners to it.** That is the half a user saw: the
     Live Walker's drill fetches the elements through this command, and before the fix `ReadArrayElements`
     decoded every element's header bytes as a scalar, showing hex and an empty value.
   - ~~`InferScalarSize` has no string arm, so the walker keeps the engine's own element size: 16 for an
     FString inner. No change was needed there.~~ *Wrong, found by review 3. That holds only when the
     engine's value is right, which is the case the pinned stride exists NOT to rely on. See the follow-up
     below.*
   - **No UI change was needed.** CE XML's element leaves (B23), CSX's scalar-element path (a Data
     pointer with a string child) and the Live Walker's inline-vs-fetch routing all handle decoded string
     elements.
   - **Tests, red first** (against inert stubs, so they failed on behaviour):
     - a `dll_core_test` reader block: all three types, a garbage element size, the limit cap and an
       unreadable header;
     - a pool-faking `STRARRAYWALK` block pinning that the FProperty-mode walk calls the reader;
     - a CSX pin (green both ways) that a string array exports per element.

     5/5 mutants killed; dll_core_test 204/204; UI 5091/5091.
   - ⚠ **Two documented survivors, by construction:**
     - the UE4 UProperty-mode call site, which no test drives (it mirrors the FProperty one line for
       line);
     - Fern's dispatch, because Fern.cpp is compiled by no test target.

     Both are covered by building `UE5Dumper` and by the live check.
   - ✅ **Review follow-up 2026-09-12** (review 3, of 6b48e776: two LOW, both CONFIRMED).
     - **The stride was pinned inside the reader only.** The walk still PUBLISHED the inner's raw
       ELEMSIZE, and the UI lays element rows out by it: `Offset = i * ArrayElemSize`, CE XML's
       per-element leaves, CSX.
       - An in-range garbage value put every element after [0] at the wrong address.
       - A zeroed one made CSX place [1] at +1.

       Phase L now publishes the fixed 16-byte stride (`kStringArrayStride`) in both walker branches.
     - **Fern refused the drill fetch before its string dispatch.** `read_array_elements` checked
       `elem_size` (> 0, ≤ 256) first, so a zeroed or oversized value never reached the pinned reader.
       The string dispatch is now decided first, and those checks guard only a scalar stride.
     - **Test, red first:** a pool-faking `STRARRAYSTRIDE` block whose inner ELEMSIZE reads 0x18. The walk
       still decodes both elements, and now publishes 16. 1/1 mutants killed; dll_core_test 239/239; UI 5132/5132.
     - ⚠ Survivors, as before: the UProperty-mode publish (no test drives that branch) and Fern (no test
       target compiles it).

**LOW** — 4 rows.

2. ✅ **`[W5-CSX-DELEGATEPAD]`** (FIXED IN SOURCE 2026-09-12, batch L03a) `CsxExportService.cs:111`. The `[D4B-DELEGATEPAD]` fix reached the
   DLL readers, CE XML and `ue5_dissect.lua`, and **never reached `CsxExportService`** — every CSX
   offset is the raw `field.Offset`. Wrong on checked builds (UE 5.3+ with `DO_CHECK`).
   ⛔ A blanket `+ field.DelegatePad` is wrong: **Multicast fields also carry `DelegatePad = 8`**.
   ✅ **FIXED IN SOURCE 2026-09-12** (batch L03a), and not as a blanket add. Every element passes through
   `EmitElement`, which now tells the two delegate shapes apart.
   - **Unicast:** the 8-byte leaf is part OF the payload (the `FWeakObjectPtr`), so it moves to
     `Offset + DelegatePad`.
   - **Multicast:** the raw block is the WHOLE field, detector included, so it stays at `Offset`.
     - Its drill was hung on that raw block, and CE follows a child structure only from a POINTER
       element (`StructuresFrm2.pas`: `isPointer` is `vartype = vtPointer`). So the drill was never
       reachable, on either build.
     - It is now its own Pointer element on `InvocationList.Data`, at `Offset + DelegatePad`.
   - **Tests, red first:** a unicast leaf at +0 and +8, and a multicast drill on a checked build and on
     Shipping. 5/5 mutants killed (with `[A4-PUSHCE-UNPADDED]`); UI 5162/5162.
   - ✅ **A `TArray<FScriptDelegate>`'s ELEMENT leaves** were a separate row, `[A4-DELEGATE-ARRAY-PAD]`, now also
     fixed (L03b).
3. ✅ **`[W5-INSTEXPORT-TRUNC]`** (FIXED IN SOURCE 2026-09-12, batch L24) `CeXmlExportService.cs:1311`. `GenerateInstanceXml` computes the
   60,000-entry truncation flag and publishes it as `LastExportTruncated` with an explicit contract
   (`:208-212`: *"The caller reads this right after the synchronous Generate\* call"*). Two of three
   production callers honour it (`LiveWalkerViewModel.cs:4380`, `:4729`); **Instance Finder's
   drops it**, so a truncated table is exported without a word. P1/P7.
   ⛔ Copying LiveWalker's handling verbatim **breaks in four ways**, starting with a warning text
   that is wrong at this call site.
   ✅ **FIXED IN SOURCE 2026-09-12, not by copying** (batch L24). The four ways, and how each is handled:
   - **The text:** Live Walker names its own levers (Drill Depth, Copy CE Field). This panel's are
     Collapse Pointer Nodes and the DropDown Limit, so those are what it names.
   - **The status:** this method blanked `StatusText` after the copy, so it now sets it instead.
   - **The thread:** the flag is `[ThreadStatic]` and a clipboard await follows the Generate call, so it
     is read before that await.
   - **The failure path:** a refused clipboard copied nothing, and its message is unchanged.
   - **Tests, red first:** a 61,000-field instance exports "Copied, but TRUNCATED…" naming this panel's
     levers. The control: a 3-field instance adds nothing. 3/3 mutants killed; dll_core_test 311/311, dll_helpers_test 2721/2721; UI 5236/5236.
   - ⚠ **Survivor by construction:** the read-before-await ordering. The stub completes on one thread.
4. ✅ **`[W5-OFFSETS-UNMEASURED]`** (FIXED IN SOURCE 2026-09-12, batch L15, for the C ABI and the stale TRUE; ⬜ the MAILBOX half is split off as `[W5-OFFSETS-MAILBOX]`, L45) `Genau.cpp:4286`. `ValidateAndFixOffsets` computes `allMeasured`
   and a 16-entry reason and publishes them as `DynOff::bOffsetsValidated` /
   `g_offsetsFallbackReason` — and **only the pipe** (`Fern.cpp:5055-5057`) carries the verdict. The
   C ABI and the CE mailbox, **which build CE structures from those very offsets**, do not. P3.
   ⛔ Making `UE5_Init` return false on `!allMeasured` is harmful — `Grimoire.h`'s *"TWO flags,
   deliberately"* block explains why.
   ✅ **FIXED IN SOURCE 2026-09-12** (batch L15), for the C ABI and the stale TRUE. `UE5_Init` still returns true, as the
   note above requires.
   - A new export, `UE5_GetOffsetsVerdict(reasonBuf, bufLen)`, returns 1 when the offsets were measured and 0 when they
     were not, with the reason (`probe-not-run` before any detection). It is `int32_t`, not `bool`, because `executeCodeEx`
     reads all of RAX.
   - `scripts/ue5_dissect.lua` warns once per distinct reason before building a structure on unmeasured offsets.
   - Both early give-ups now store `validated=false` through one helper, `PublishOffsetsGiveUp`, and `UE5_Shutdown` forgets
     the verdict (`DynOff::ResetOffsetsVerdict`). Together these close the widening below.
   - ✅ **`[W5-OFFSETS-MAILBOX]`** (L45, FIXED IN SOURCE 2026-09-12): the CE **mailbox** carries the verdict now, taken
     the additive way Mimic.h's rules prescribe — a new **Cmd**, not a new field and not a new status meaning.
     - `CMD_OFFSETS_VERDICT = 16`. Output: `result` = 1 measured / 0 not, and the reason (null-terminated, `""` when
       measured, else e.g. `probe-not-run`) in `paramsData[0..127]`.
     - `MAILBOX_CONTRACT` 4 → 5; `MAILBOX_CONTRACT_MIN` stays 1, so every saved `.CT` stays valid. The surface hash
       moves this time (a new enum member, unlike versions 2 and 4), and `check_mailbox_contract.py` records why.
     - **Init-EXEMPT**, the second exemption after `CMD_FOREGROUND`: gating it would answer `-10` ("DLL not
       initialized") exactly when the honest answer, `probe-not-run`, matters most. `Test_Mimic_CommandRequiresInit`
       enumerates the command space and counts exemptions, so the decision had to be made there.
     - `CeMailboxLayout` gains `CmdOffsetsVerdict` and bakes `ContractVersion` 5; the tool's closed registry learns the
       new Cmd.
     - `ue5_invoke_helper.lua` gains `getOffsetsVerdict()` → measured, reason. It keeps `UE5_SCRIPT_CONTRACT = 1`, so it
       still runs against an older DLL: that DLL answers "Unknown command" (`-1`), reported as `dll-too-old`, never as
       measured.
5. ✅ **`[W5-DENKEN-DEADGUARD]`** (FIXED IN SOURCE 2026-09-12, batch L16) `Denken.cpp:221`. The *"bail to save budget in a followed impl"*
   guard is **dead in every reachable state** — `TryFollow` increments `ctx.callsFollowed` before
   recursing, so the inner branch can never be taken.
   ⛔ The obvious repair (drop `&& ctx.callsFollowed == 0`) is a **behaviour regression**.
   ✅ **FIXED IN SOURCE 2026-09-12** (batch L16), by removing the guard rather than "repairing" it. Its
   place carries a comment stating what the code does.
   - The regression is now pinned. `Test_Denken_FollowedImplOutlivesItsAlias` follows an impl whose
     RCX dies (`mov ecx, 5`), and the impl's later `[rdx+0x30]` read must still be recorded.
   - **A test-gap item**, so the red was taken against the obvious repair applied as a source mutant.
     2/2 mutants killed; dll_helpers_test 2721/2721, dll_core_test 304/304; UI 5215/5215.

#### ✅ P1 SWEPT 2026-09-10 `[PATTERN-P1-2026-09-10]` — 240/240 ruled, 7 confirmed (ALL LOW), 1 refuted

`tools/verify/pattern_p1.py` enumerated the shape tree-wide (225 log calls whose message carries a
degradation fact + 15 result-struct members no transport names). 6 adjudicators ruled **every
row**, 5 refuters took the candidates. 11 agents, ~1.95M tokens. **Nothing fixed.**

| batch | rows | ALREADY-RECORDED | PUBLISHED-ELSEWHERE | LOG-ONLY-BY-DESIGN | NOT-A-DEGRADATION | DEFECT-CANDIDATE |
|---|---:|---:|---:|---:|---:|---:|
| DETECT-GENAU | 54 | 9 | 23 | 3 | 15 | 4 |
| DETECT-INIT | 25 | 6 | 13 | 2 | 4 | 0 |
| WALK | 33 | 1 | 12 | 13 | 4 | 3 |
| SCAN + P1a | 41 | 4 | 15 | 10 | 11 | 1 |
| GAMEPLAY | 34 | 6 | 19 | 5 | 1 | 3 |
| INFRA | 53 | 0 | 7 | 30 | 9 | 7 |
| **total** | **240** | **26** | **89** | **63** | **44** | **18** |

⭐ **Coverage is complete and reconciled, not assumed**: every batch returned exactly its expected
number of rulings (the workflow logged any mismatch; there was none), and the 18
`DEFECT-CANDIDATE` rulings map onto the 8 filed findings with nothing left unfiled — checked by hand
(Genau :567/:751/:2304 → P1G-1; Flamme's seven rows → P1X-1; and so on).

⭐ **The known-positive control held end to end, through the agents and not only through the tool**:
`Aura.cpp:1235` and `Aura.cpp:9920` were both present in their batches and both ruled
`ALREADY-RECORDED` (`[W4-STRIDE-TENTATIVE]`, `[W1-SNAP-FAULT]`) by the adjudicators themselves.

---

#### ✅ P3 SWEPT 2026-09-10 `[PATTERN-P3-2026-09-10]` — 112/112 ruled, 6 confirmed (2 MED · 4 LOW), 0 refuted

`tools/verify/pattern_p3.py` — five axes of *"a fix that reached some of its twins"*. 4 adjudicators
ruled every row, 3 refuters took the candidates. 8 agents, ~1.25M tokens. **Nothing fixed.**

| batch | rows | ALREADY-RECORDED | NOT-A-TWIN | LEGITIMATE-DIFFERENCE | DEFECT-CANDIDATE |
|---|---:|---:|---:|---:|---:|
| OUTPARAMS + VALIDITY | 13 | 5 | 5 | 3 | 0 |
| TYPEMAPS | 29 | 2 | 9 | 12 | 6 |
| CONSUMERS | 57 | 3 | 38 | 15 | 1 |
| TAGS | 13 | 3 | 6 | 4 | 0 |
| **total** | **112** | **13** | **58** | **34** | **7** |

⭐ **Coverage reconciled**: every batch returned its exact row count, and the 7 candidate rulings map
onto the 6 findings with nothing unfiled (`SnapshotNumeric.Render` is the display half of P3M-02,
same root, same fix site).

⭐ **The known-positive control held through the agents — nine of nine.** The workflow checked each
named positive's ruling individually, not just the row count: `TeleportRelative.outLandingKnown`,
`GetPoseImpl.outParentRelative`, `bOffsetsValidated`, `MapInnerTypeToCeField`, `WidthBytes`,
`DelegatePad`, `[TPREL-ZEROPOSE-2026-09-10]`, `[POSEATTACH-2026-09-10]` and `[D4B-DELEGATEPAD]` all came
back `ALREADY-RECORDED`.

⚠ **Zero refutations, and why that is not soft refuting.** In P3 the *adjudicators* were the filter:
**92 of 112 rows were dismissed** — 58 not-a-twin, 34 a legitimate difference — each with a named
reason. What reached the refuters was already solid, and they logged the routes they tried and the
evidence they used. P3C-1's refuter is the clearest case: trying route 4, it found commit `860245b0`'s
body stating that guessed fields *"are excluded from all exports"* — the attempt to refute turned up
the contract the SDK exporter breaks.

---

##### ✅ `[P8-BOOKMARK-TIP]` LOW — re-saving into an occupied bookmark slot leaves its tooltip naming the previous target (FIXED IN SOURCE 2026-09-12)

`LiveWalkerViewModel.cs:3641`. `SaveBookmarkToSlot` writes the plain members `SavedAddress`,
`SavedObjectName` and `SavedClassName`, then sets `IsOccupied = true`. That setter raises
`TooltipText` only `if (SetProperty(...))` (`:6859`), and `true → true` raises nothing. The label
repaints, but the hover keeps A's class, name and address, while a click goes to B. Save mode has no
occupied-slot guard (`:3670-3673`), so this is the normal re-save gesture. The existing tests call the
getter directly and only ever save into empty slots, so they cannot see it.

- ✅ **Safe fix:** raise `nameof(TooltipText)` explicitly at the end of `SaveBookmarkToSlot`, through
  a slot method. Also correct the setter's comment at `:6857-6858`.
- ⛔ **Unsafe:**
  - raising on a same-value `IsOccupied` set, which `BookmarkTests.cs:55-65` pins as not happening;
  - replacing the slot object.
- ✅ **FIXED IN SOURCE 2026-09-12** (batch L34), the recorded safe fix:
  - `SaveBookmarkToSlot` ends with `slot.RefreshTooltip()`, a new slot method that raises `TooltipText`;
  - the setter's comment now says it refreshes on a flip only;
  - the same-value setter behaviour is unchanged.
  - **Red first:** a VM-level re-save into slot 0 with a second object must raise `TooltipText` and name the new target.

##### ✅ `[A2-STRUCT-PREVIEW-BOOLMASK]` LOW — the shared struct preview ignores the bool bit mask (FIXED IN SOURCE 2026-09-11)

`Ubel.cpp:2015` → `PreviewScalarValue` (`Ubel.h:820`), which returns `p[0] != 0`. So every packed bool
in a byte previews the whole byte. `AActor::ReplicatedMovement`'s `bSimulatedPhysicSleep` and
`bRepPhysics` share a byte, and a physics actor previews both as `true`. The drill-down rows are
correct. `ReadStructArrayElements` (`:2728-2733`) applies the mask, so the same struct decodes
differently as a field than as an array element. The hand-copied `TOptional<struct>` preview (`:5933`)
repeats the defect, which contradicts "now the ONLY one" (`:1982`).
- ✅ **Safe fix:** use `mask != 0 ? (b & mask) != 0 : b != 0`, the array reader's fallback. Collect
  the FieldMask in `WalkFFieldChain`, because on UE5 `WalkClass` never collects it. Route the TOptional
  copy through the shared decoder.
- ⛔ **Unsafe:** a bare `(p[0] & mask) != 0`. Mask 0 means "unresolved", so every bool on a title
  where the probe misses (DQ XI S) would read `false`.
- ✅ **FIXED IN SOURCE 2026-09-11, the safe shape** (batch B05).
  - `PreviewScalarValue` takes the mask: `mask != 0 ? (b & mask) != 0 : b != 0`.
    `InterpretStructByLayout` passes it.
  - `WalkFFieldChain` now collects it on UE5 (`ProbeBoolLayout`).
  - The hand-copied `TOptional<struct>` preview is gone and routes through the shared decoder, so
    the claim "now the ONLY one" is true again.
  - `dll_helpers_test` pins the packed bit set and clear, mask 0 falling back to the byte, and
    native `0xFF`, plus `ClassifyBoolLayout`'s cases.
- ✅ **Review follow-up 2026-09-11:** the call site is now pinned too.
  - `dll_core_test` BOOLLAYOUT: two packed bits in one byte, plus a mask-0 field, previewed through
    `InterpretStructByLayout`.
  - Dropping the mask argument turns it red (mutation check).

> 📦 **Archived 2026-11-20:** 5 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A2-LAZY-LATCH-GUESS]`, `[A2-WALKCLASSEX-UNMAPPED]`, `[A2-GNAMES-PTRSCAN-ABORT]`, `[A2-CRC-PATH-LS]`, `[A2-HEAP-ANCHOR-TEXT]`. Grep the tag; tags resolve across files.

##### ✅ `[A2-METHODE-MANUALMAP]` LOW — Methode reports a SUCCESSFUL CE force-load as "Injection failed", and blames CE's BOOL (FIXED IN SOURCE 2026-09-12)

`Methode.cpp:385-416`. From CE's source: `ForceLoadModule` re-raises on every failure
(`CEFuncProc.pas:768-811`), so `ce_InjectDLL` TRUE after `EInjectError` means the forced load
SUCCEEDED. That load is CE's manual PE mapper. It never links into the PEB, so the post-inject module
walk cannot see it, and the user reads *"Injection failed — the DLL is not mapped … CE's result cannot
be trusted"*.
- **Measured on `dist\UE5Dumper.dll`:** CE's mapper processes neither the TLS directory nor `.pdata`.
  So no SEH or C++ exception inside the image can be dispatched, and `ReadSafe`'s everyday `__except`
  makes a game crash the realistic outcome.
- Reachable through CE's own "Always force load modules" setting.
- ✅ **Safe fix:** word the TRUE-but-absent message as ambiguous, and name that setting. Optionally
  read HKCU `Always Force Load` before injecting and warn up front; that is the only point where the
  case is distinguishable. Correct the comment and `working-lessons.md:2408-2417`, but not the
  append-only dev-log.
- ⛔ **Unsafe:** saying "CE manual-mapped it" whenever TRUE and absent. The APC path and a
  `GetExitCodeThread` failure also return TRUE with nothing mapped. Do not try to support manual
  mapping.
- ✅ **FIXED IN SOURCE 2026-09-12, the recorded safe fix** (batch L13).
  - The TRUE-but-absent case has its own message, which says it means one of two things: a failed load,
    or CE's manual map. It names Settings -> "Always force load modules" (the label and the HKCU value
    `Always Force Load` were read in CE's source), warns that a manually mapped image cannot handle
    exceptions, and says to untick the setting and inject again.
  - The FALSE case keeps the "Injection failed" text.
  - The comment and `working-lessons.md` are corrected; the dev-log is untouched.
  - Not done, as the row allows: reading `Always Force Load` before injecting.
  - **Test, red first:** a Methode.cpp source pin. 2/2 mutants killed; dll_core_test 304/304, dll_helpers_test 2716/2716; UI 5214/5214.
  - ⚠ **Survivor by construction:** the branch's wiring. No harness drives the plugin's inject path.

##### ✅ `[A3-B30-STALE-FLAG]` MED — the `[B30-REOPEN]` ownership flag survives a table reload, so "already serving" can still tear the pipe down (FIXED IN SOURCE 2026-09-12)

`CeInjectScriptGenerator.cs:264`, and identically `scripts/UE5CEDumper.CT:804`/`:832`.
`UE5_StartedByThisRecord` is ONE global in CE's Lua state, and that state lives for the whole CE
session.

1. Tick the inject record, which sets the flag.
2. File > Open, without merging. CE frees the records and **never runs `[DISABLE]`**; the refuter
   checked `OpenSave.pas`, `addresslist.pas` and `MemoryRecordUnit.pas`.
3. Tick the reloaded record. The "already loaded and serving" branch (`:168-176`) shows its message and
   defers an untick **without clearing the flag**.
4. The untick runs `[DISABLE]`, which passes the stale guard and calls `UE5_Shutdown`.

That is B30's exact symptom, on both shipped artifacts. The live before/after of the B30 fix ran in a
fresh CE session, where the flag was nil.

- ✅ **Safe fix, in BOTH artifacts:** set `UE5_StartedByThisRecord = false` in the SERVING branch
  before its deferred untick, or use a consume-once skip marker. Either one fails safe, leaving the
  pipe up. Pin the ordering in `CeInjectScriptGeneratorTests`.
- ⛔ **Unsafe:**
  - per-`memrec.ID` keying: CE reloads records with their saved IDs;
  - an owner token in the mailbox: a contract bump that makes every saved `.CT` refuse, for a problem
    Lua can solve;
  - fixing the generator only;
  - going back to the symbol probe, which was the original B30.
- ✅ **FIXED IN SOURCE 2026-09-12, the recorded safe fix, in BOTH artifacts** (batch B28).
  - The serving branch sets `UE5_StartedByThisRecord = false` before its deferred untick: in the
    generator's `[ENABLE]`, and in the `.CT`'s `ue5_inject`, before the `return false` that makes
    `[ENABLE]` untick.
  - The untick still runs `[DISABLE]`, which now refuses on the cleared flag and leaves the pipe up.
    That is the fail-safe direction.
  - ~~The stale-flag scenario always lands in the SERVING branch.~~ False, found by review 4 (below): the
    `.CT` bails out on a missing DLL BEFORE its serving check, and a process switch reaches the parked
    branch.
  - None of the unsafe fixes landed: no per-ID keying, no mailbox owner token (so no contract bump), and
    not the generator alone.
  - **Tests, red first:** one ordering pin per artifact. The flag must be cleared inside the serving
    branch, and before its untick (generator) or its `return false` (`.CT`). 2/2 mutants killed; UI 5134/5134.
- ✅ **Review 4 follow-up 2026-09-12** (of 691a797e: one MED, one LOW, both CONFIRMED). The serving-branch
  clear covered one route of three.
  - **MED, the `.CT`'s DLL-not-found bail-out.** It runs BEFORE the serving check. A cancelled file picker
    returned false with the previous table's flag still true. The deferred untick ran `[DISABLE]`, the guard
    passed, and `UE5_Shutdown` tore the serving pipe down: B30's exact symptom.
  - **LOW, a process switch.** CE unticks every record on a process switch WITHOUT running `[DISABLE]`
    (`MainUnit.pas`: `addresslist.disableAllWithoutExecute`, which only clears `factive`). The next tick can
    reach the PARKED branch, whose failed `UE5_AutoStart` defers an untick too, in both artifacts.
  - **The fix:** clear the flag at `[ENABLE]` ENTRY, before the first bail-out, in both artifacts. An enable
    runs only on an unticked record, and an unticked record owns nothing. The success path stays the one
    claim. The serving-branch clear is kept: now redundant, its pin still holds.
  - **Tests, red first:** the clear precedes the first bail-out, in the generator and in `ue5_inject`.
    2/2 mutants killed; UI 5156/5156.

##### ✅ `[A3-BOOL-NATIVE-NOWRITE]` MED — editing a native bool in Live Walker writes nothing and reports "Written" (FIXED IN SOURCE 2026-09-11)

`FieldValueConverter.cs:63` + `LiveWalkerViewModel.cs:5388-5392`/`:5418`. Hand-verified at source:
- The DLL publishes a bool mask only when FieldMask is a single bit (`Ubel.cpp:5427`).
- A native bool — every Blueprint bool, and plain `UPROPERTY() bool bFoo;` — has FieldMask `0xFF`, so
  no mask is sent, and `DumpService` parses it as 0.
- `ApplyBoolMask(cur, 0, v)` returns `cur` for both values. The editor writes back the byte it just
  read and prints `Written: bFoo = true`, and the row still reads false after the refresh.
- AA1 wrote the rule "absent mask = native bool = whole byte" and named `ApplyBoolMask` as a correct
  implementation of it. It is not.
- The same no-op hits map-value, array-element and struct-sub-field bool rows.
- ✅ **Safe fix:**
  1. The DLL recognises the native layout explicitly (`FieldSize==1 && FieldMask==0xFF`) and sends an
     ADDITIVE key, e.g. `bool_native:true`. That is pipe-only, like `bool_bit`, needs no contract bump,
     and leaves older UIs and CSX unaffected.
  2. The UI writes `0x01` / `0x00` only for a confirmed native bool, does the masked read-modify-write
     for a single-bit mask, and REFUSES honestly when the mask is unresolved.
  3. The UI reads the byte back and reports a mismatch instead of "Written".
- ⛔ **Unsafe:**
  - "treat mask 0 as the whole byte". Mask 0 also means "probe missed" (DQ XI S, where every packed
    bitfield reads as mask 0), so that turns a harmless no-op into the AA1 corruption of up to 7
    sibling bools;
  - stamping `0xFF` for true, which C++ that XORs a bool reads as still true.
- ✅ **FIXED IN SOURCE 2026-09-11, the recorded safe shape** (fix-pass batch B05, "bool mask, end
  to end", one commit with `[A3-FIRE-STRUCT-BOOLMASK]` and `[A2-STRUCT-PREVIEW-BOOLMASK]`).
  - **DLL:** `Ubel::ClassifyBoolLayout` names the native layout (`FieldSize 1, ByteOffset 0,
    ByteMask 0x01, FieldMask 0xFF`, i.e. SetBoolSize's `ByteMask = true; FieldMask = 255`).
    ⚠ The first version required ByteMask 0xFF, which no engine writes, and was green only
    because its test pinned the same tuple. The review follow-up below corrected it.
    - The field walk, the UE4 UProperty chain and `WalkClassEx`'s enrichment all record it.
    - Fern publishes the additive `bool_native: true`: pipe-only, kept in lean mode, no contract
      bump.
  - **UI:** `FieldValueConverter.PlanBoolWrite` decides the write.
    - A native bool writes `0x01` / `0x00`; a single-bit mask does a read-modify-write.
    - Anything else is REFUSED with a reason: mask 0 means a missed probe, never native, and a
      whole-byte write there is the AA1 corruption.
    - Every write is READ BACK, and a mismatch is reported instead of "Written".
    - The rows the VM builds itself for map values, array elements and set elements are native
      bools (UE containers of bool always are).
    - An older DLL, with no key, now refuses instead of silently no-opping.
  - **Tests:** `LiveWalkerBoolWriteTests`, red first (5 of 6) on the recorded mechanism:
    - native true and false, the unresolved refusal, the read-back mismatch, and container
      element rows;
    - the read-modify-write control, which was green before and after;
    - planner cases.
  - The DumpService parse of `bool_native` was also red first, then green.
- ✅ **Review follow-up 2026-09-11** (adversarial review of 68a404d6: 10 survived, 1 refuted).
  - ⭐ **The HIGH survivor, reported by three lenses: the fix did not work on any real game.**
    - `ClassifyBoolLayout` required ByteMask 0xFF for native. Every engine's `SetBoolSize` (the
      reviewers read PropertyBool.cpp for 4.11 → 5.8) writes `ByteMask = true; FieldMask = 255`,
      i.e. 0x01.
    - So NO bool classified native, and every native-bool edit was REFUSED.
    - It went green because the unit test pinned the same wrong tuple, and every UI test injected
      `BoolNative` directly.
    - **Fixed:** native = {1, 0, 0x01, 0xFF}, with ByteMask held strict so an all-0xFF read is not
      taken for one.
  - **The missing pins, which are why the defect could hide, now drive the real bytes:**
    - `dll_helpers_test`: the real tuple, with all-FF as Unresolved.
    - `dll_core_test` BOOLLAYOUT: `ProbeBoolLayout` fed SetBoolSize's bytes, plus
      `InterpretStructByLayout`'s per-field mask.
    - `dll_core_test` BOOLNATIVE: a pool-faking block that drives `WalkInstance`, Live Walker's
      own probe loop, for native, packed and unresolved.
    - Red first: helpers 2, core 3.
  - **UI pins:** the masked read-back in both directions, and map-value and set-element rows that
    are native and write the value byte. Green pins; the mutation check kills each.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A3-MIMIC-INIT-FASTPATH]`. Grep the tag; tags resolve across files.

##### ✅ `[A3-FIRE-STRUCT-BOOLMASK]` LOW — FIRE writes a packed-bool struct sub-field as a whole byte (FIXED IN SOURCE 2026-09-11)

`ParamBufferBuilder.cs:381`. This is the write-side twin of `[A2-STRUCT-PREVIEW-BOOLMASK]`, and the AA1
mask never reached it: no mask exists at any tier of the invoke wire.
- `FHitResult`'s `bBlockingHit` and `bStartPenetrating` share a byte. Typing one bit either zeroes its
  sibling or lands on bit 0, and the dialog still says OK.
- The Copy AA Script path (`ue5_invoke_helper.lua`) has the same defect.
- ✅ **Safe fix, only with ALL of:**
  - AA1's accept set: a single-bit mask gets the read-modify-write, and mask 0 / `0xFF` keep today's
    write;
  - collecting the mask in the UE5 FField walk first (A2);
  - an additive key that defaults to 0;
  - changing the Copy AA Script path in the SAME commit.
- ⛔ **Unsafe:** deduping rows by offset, or refusing such structs.
- ✅ **FIXED IN SOURCE 2026-09-11, with ALL four recorded conditions** (batch B05, one commit).
  - **Accept set:** a single-bit mask gets the read-modify-write; mask 0 / `0xFF` keep today's
    whole-byte write.
  - **Mask collection:** the mask is collected in the UE5 FField walk (`WalkFFieldChain` now probes
    it). The invoke params' `struct_fields` carry it on the additive key `bool_mask`, which
    defaults to 0.
  - **Copy AA Script, in the SAME commit:**
    - `BakedParamValue.BoolFieldMask` carries the mask, and `CollectBakedValues` flattens it into
      the row;
    - the generator emits `mask=0xNN`;
    - `ue5_invoke_helper.lua`'s `bool` arm read-modify-writes that bit with CE's `readBytes`.
  - **Rows are not deduped by offset, and such structs are not refused.**
  - **Red → green:** `InvokeBoolMaskTests` (two packed bits sharing a byte; clearing only its own
    bit; the baked row's mask; the dialog's flattening, pinned from the source) and
    `scripts/tests/invoke_helper_test.lua`'s three new cases (2 red first, 97/97 now). The
    whole-byte controls were green both ways.
- ✅ **Review follow-up 2026-09-11, the READ side.**
  - The mask reached the UI, but FIRE's post-call readout and the struct-return grid still decoded
    a packed bool as its whole byte.
  - Both now go through `InvokeParamDialog.DecodeStructSubField`: a single-bit mask reads its own
    bit, and mask 0 / 0xFF keep the byte, like `PreviewScalarValue`.
  - Tests: `InvokeParamDialogTests` / `StructReturnDecoderTests` `*_PackedBools_ReadTheirOwnBit`,
    red first.
  - ✅ **Review follow-up 2026-09-11 (adversarial review of d8a7f44f + d5e9148d + 9abc03c8: 8 survived, 1 refuted):** those cases sat at buffer offset 0, so reading `buf[sf.Offset]` instead of the
    absolute offset survived. `*_PackedBools_AtANonZeroOffset` pins the absolute offset in both
    decoders; they are green pins, killed by a mutant.

##### ✅ `[A3-RECYCLE-GUID-FAILOPEN]` LOW — `RecycleBinPolicy` says a failed volume-GUID lookup fails closed; it fails open (FIXED IN SOURCE 2026-09-12)

`RecycleBinPolicy.cs:75`/`:78-85`. On a failed lookup the per-volume value is null. `IsDisabled` tests
`== 1`, so null reads as "bin enabled", and the verdict rests on `SHQueryRecycleBin` alone, which the
policy's own header measured as blind to NukeOnDelete. A leftover proxy DLL could then be hard-deleted
while the UI says "moved to the Recycle Bin", which is the B13/B41 false claim. `ReadDword`'s doc
("Null is load-bearing") is false too.
- **Measured on this machine:** no fixed volume here fails the lookup. The exposure is SUBST and
  RAM-disk-style volumes, and that path is unmeasured.
- ✅ **Safe fix:** refuse only when the lookup failed AND the per-volume flag would decide: no
  NoRecycleFiles policy, and `UseGlobalSettings != 1`.
- ⛔ **Unsafe:** refusing unconditionally, or changing null semantics inside `IsDisabled`.
- ✅ **FIXED IN SOURCE 2026-09-12** (batch L38), the recorded safe fix. The failed lookup travels as its own fact,
  `volumeLookupFailed`; null semantics are untouched.
  - `IsDisabled` refuses on it only where the per-volume flag would decide: no policy, and not `UseGlobalSettings`.
  - `WindowsPlatformService` passes `volumeLookupFailed: guid.Length == 0`.
  - The two false docs are corrected: `VolumeGuidFromVolumeName`'s and `ReadDword`'s "null is load-bearing".
  - **Red first:** a failed lookup fails closed where the volume flag decides; under the global setting or a policy it
    changes nothing (control); a source pin checks the caller.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A3-COORD-NONFINITE]`. Grep the tag; tags resolve across files.

##### ✅ `[A4-AB4-BETWEEN]` LOW — `Between` still drops a width either bound cannot encode, in both group matchers and the single-value scan (FIXED IN SOURCE 2026-09-12)

Filed 2026-09-11 (batch B13), to close `[A4-AB4-UINT64]`'s records gap. `Radar.h`'s
`BuildNumericTargets` comment and `working-lessons.md` §5 cause 3 both say "see todo.md" for it, and
until now it was not here.
- **Shape:**
  - `Between -5 10` has no unsigned encoding for its lower bound, so every UInt16/UInt32 field
    holding 0..10 is skipped.
  - `Between 10 70000` has no Int16 encoding for its upper bound, so every Int16 field ≥ 10 is
    skipped.
  - Nothing says so.
- **Where:**
  - The two bounds are built by independent `BuildNumericTargets` calls at four `Fern.cpp` sites:
    single-value first scan and refine, group first scan and refine.
  - Every consumer requires BOTH bounds to encode: `Orden.h` and `Aura.cpp`'s scans and refines.
  - The snapshot mirror does the same in `GroupMatch.LeafSatisfiesSlot`'s Between arm, which calls
    `TargetFitsWidth` on both bounds.
- ✅ **Probably safe, unlike Smaller/Bigger:** clamp each bound into the width's range.
  - Between is INCLUSIVE, so a clamped bound loses no row: every uint16 ≥ -5 is every uint16 ≥ 0.
  - Skip the width only when the range misses it entirely.
  - It needs the two bounds built jointly, with reversed bounds normalised first.
  - ⛔ Fix both matchers or neither (`snapshot-group-match-spec.md` §9).
- ✅ **FIXED IN SOURCE 2026-09-12** (batch L42), both matchers.
  - **DLL.** `Radar::BuildNumericBetweenTargets` builds the two bounds jointly.
    - Reversed bounds are normalised first.
    - Each bound is clamped into every integer width's range, on exact int64 / uint64 readings, with ±∞ for a float
      bound beyond both. A width the range misses entirely gets no entry.
    - It emits only `Encoded` entries, never `AlwaysTrue`, because `ComparePredicate`'s entry overload would accept a
      verdict without reading the upper bound.
    - It shares `BuildNumericTargets`' parse, moved verbatim into `ParseNumericBound`.
    - All four Fern sites call it, after their per-bound checks, which keep their messages.
    - The consumers are unchanged: they already take an `Encoded` entry from both sets.
  - **C#.** `GroupMatch.LeafSatisfiesSlot`'s Between arm asks whether the range overlaps the width (`BetweenOverlapsWidth`)
    instead of `TargetFitsWidth` on each bound. `BetweenMatch` already compares doubles.
  - **Red first:** dll_helpers_test's BETWEEN block. It covers -5..10 on unsigned, 10..70000 on Int16, reversed bounds,
    a range that misses a width, 64-bit exactness, a float bound beyond 64 bits, and only-`Encoded`. The same rows are in
    GroupMatchTests, and a source pin covers the four Fern sites.
  - ⬜ **Lead, unverified (found while mapping this row):** `Aura.cpp` `AppendRawHoleLeaves` prefilters with
    `sp.targets.Find(w)`, which hides a Smaller/Bigger `AlwaysTrue` entry. Native-C raw-hole group leaves may therefore
    still lose the verdict that `[W2-ORDEN-FINDENTRY]` restored elsewhere.

> 📦 **Archived 2026-11-20:** 4 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-REROOT-STALE-WARNING]`, `[A4-LW-DISCONNECT-PARENT]`, `[A4-PUSHCE-UNPADDED]`, `[A4-GAMEONLY-ADVICE]`. Grep the tag; tags resolve across files.

##### ✅ `[A4-DELEGATE-ARRAY-PAD]` LOW — CE XML / CSX element leaves of a `TArray<FScriptDelegate>` read the checked-build access detector (FIXED IN SOURCE 2026-09-12)

`CeXmlExportService.cs:2890-2912`, `:4133-4140`, and CSX `ConvertArrayPointerElementsToFields :706`. The
band comment says the field projection folds `DelegatePad`, "so nothing here needs to know". That is
true for FIELDS and false for ELEMENTS. The DLL's sixth D4B site states the contrary for exactly this
type.
- ⛔ **Unsafe:**
  - "add `field.DelegatePad`", which is 0 on an ArrayProperty;
  - setting the pad on the ARRAY field, which moves the group header off `Data`;
  - gating on `ArrayInnerType == "DelegateProperty"` alone, which breaks the correct multicast path.
- ✅ **Safe fix:** a DLL-sent per-element pad, applied only when `TypeName == ArrayProperty`, to the
  live loop, the fabricate tail and CSX.
- ✅ **FIXED IN SOURCE 2026-09-12, the recorded safe fix** (batch L03b).
  - **DLL.** Both walk modes publish `arrayElemDelegatePad` for every `TArray<FScriptDelegate>`, through
    `Ubel::DelegateArrayElemPad`.
    - It is the same `DelegatePadFromElementSize(elemSize, 8 + SizeofFName())` the reader's stride uses,
      clamped to 0.
    - It is published even when no element was read: an empty array still gets fabricated rows.
    - It is never folded into `delegatePad`.
    - Fern sends it as `array_elem_delegate_pad`: additive, and only when non-zero.
  - **UI.** `LiveFieldValue.ArrayElemDelegatePad` is applied only when `TypeName == ArrayProperty`, in
    three places: CE XML's element leaves, its fabricated tail (both through `ElemDelegatePad`), and CSX's
    `ConvertArrayPointerElementsToFields`.
    - The array group header stays on the field offset.
    - The CE XML struct-flatten projection copies the new pad.
    - The band comment's "nothing here needs to know" now says "for a FIELD".
  - **Tests, red first:**
    - dll_core_test: the helper at 24 / 16 / 20 and under CasePreservingName, and a fake walk over a 24-byte
      and a 16-byte delegate array;
    - the parse;
    - CE XML leaves, the fabricated tail, and a multicast control;
    - CSX leaves and a multicast control.

    10/10 mutants killed; dll_core_test 275/275; UI 5169/5169.
  - ⚠ **Survivors by construction:** Fern's key (no test target compiles Fern.cpp), the UProperty-mode walk
    site (no UProperty fixture), and the struct-flatten copy (no nested fixture).

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-STEALTH-PRIME]`. Grep the tag; tags resolve across files.


| # | row | sev | commit | offline evidence |
|---|---|---|---|---|
| 13 | `[A3-FIRE-STRUCT-BOOLMASK]` | LOW | same commit as row 12 (batch B05) | `InvokeBoolMaskTests` 7/7 red → green; `invoke_helper_test.lua` 2 new cases red → green, 97/97; ParamBufferBuilder 120/120, InvokeScript 134/134, CeLuaHygiene 76/76, CeMailboxBailout 262/262. **Review follow-up:** the read side (post-call readout + return grid) now decodes the bit; 2 red first; 2/2 mutants killed. **Review follow-up (d8a7f44f + d5e9148d + 9abc03c8):** packed bools at a non-zero offset pinned in both decoders; 1/1 mutant killed |
| 14 | `[A2-STRUCT-PREVIEW-BOOLMASK]` | LOW | same commit as row 12 (batch B05) | `dll_helpers_test` `PreviewScalarValue` packed set/clear, mask-0 fallback and native `0xFF` cases; the TOptional hand copy routed through `InterpretStructByLayout`. **Review follow-up:** the call site is pinned in `dll_core_test` BOOLLAYOUT; its mutant was killed |
| 17 | `[A2-UFUNC-TAIL-4X]` | MED | `git log --grep A2-UFUNC-TAIL-4X` | `dll_core_test` UFUNCTAIL, 3 red: numParms 52 / parmsSize 3 / rvo 0x30 at 4.15. UFUNCWALK, 2 red: both subclass reads empty at 4.15. The 4.18 / UE 5.5 controls stayed green; `dll_helpers_test` pins the boundary, unknown version and subclass start. 7/7 DLL mutants killed; DLL + 4 proxies built; helpers 2663/0, core 136/0. **Review follow-up (d8a7f44f + d5e9148d + 9abc03c8):** `ParamTargetType` (FindFunctionsByClassParam) twin fixed, UFUNCWALK `CountClassParams` red first; 1/1 mutant killed; the CPN x 4.11-4.17 delta is recorded as an unmeasured lead |
| 18 | `[A3-CEFORM-4X-STALESLAB]` | LOW | same commit as row 17 (batch B07) | `InvokeScriptTests.ZeroFill_*`: 3 red → green; the right-ParmsSize control green both ways; the `ParamsDataBytes_MatchesMimicH` pin. 4/4 mutants killed; UI 4957/4957. **Review follow-up (d8a7f44f + d5e9148d + 9abc03c8):** a param past the slab now refuses the whole script (2 red first); the DEBUG return prints are slab-bounded; 2/2 mutants killed; UI 4969/4969. **Review follow-up 2 (cc430176 + cd73ec38):** the untick is pinned to the refusal itself, and a small-ParmsSize row pins the walked span |
| 25 | `[P3-SNAPNUM-ENUM]` | MED | `git log --grep P3-SNAPNUM-ENUM` (batch B12) | `TryFromHex_DecodesAnEnumUnsigned` (3) + `Render_ShowsAnEnumAsItsNumber_NotRawHex` (2) red first. 2/2 mutants killed. **Review:** snapshots captured before this build keep NULL enum values for the numeric readers; recorded as a decision, not backfilled (the policy first cited does not cover it, corrected by the review of f023a35a) |
| 26 | `[W2-GROUPMATCH-ENUM]` | MED | same commit as row 25 (batch B12) | the first tests were VACUOUS (a one-slot `Run` is always false) and were rewritten on `LeafSatisfiesSlot` + a real two-slot group, so their red is the mutation check, not a pre-fix run. 3/3 mutants killed, including the recorded harmful partial (`WidthBytes` without `IsOneByte`), which the NumericNoByte control catches; UI 4994/4994 |
| 38 | `[W2-GRAVDIR-VERDICT]` | MED | `git log --grep W2-GRAVDIR-VERDICT` (batch B21) | the readout and the apply without a pawn red first; the pre-5.4 apply the control. 9/9 mutants killed across both rows; UI 5057/5057 |
| 48 | `[A3-B30-STALE-FLAG]` | MED | `git log --grep A3-B30-STALE-FLAG` (batch B28) | one ordering pin per shipped artifact (generator + `.CT`), red first: the serving branch clears the flag before its untick. 2/2 mutants killed; UI 5134/5134. The recorded safe fix; no contract bump |
| 60 | `[P1-UPROP-DELEGATE]` | LOW | `git log --grep P1-UPROP-DELEGATE` (batch L06) | dll_core_test, red first: a UProperty-mode walk over a refusing delegate array and a refusing multicast array. 2/2 mutants killed; dll_core_test 283/283; UI 5195/5195. The recorded safe fix, copied verbatim from the FProperty twins |
| 77 | `[W5-INSTEXPORT-TRUNC]` | LOW | `git log --grep W5-INSTEXPORT-TRUNC` (batch L24) | AuditL11HonestyTests, red first: a 61,000-field Instance Finder export says "Copied, but TRUNCATED…" with this panel's levers, never Live Walker's; a small one adds nothing. 3/3 mutants killed; dll_core_test 311/311, dll_helpers_test 2721/2721; UI 5236/5236. The four copy hazards handled, not copied |
| 78 | `[W1-PIPEBUSY-LOG]` | LOW | `git log --grep W1-PIPEBUSY-LOG` (batch L26) | AobMakerInjectTableFileTests, red first through an internal seam (pipe name, 150 ms timeout, existence probe): a busy pipe is a Warn "EXISTS but no instance was free", an absent one stays the Debug "not running". 2/2 mutants killed; dll_core_test 311/311, dll_helpers_test 2721/2721; UI 5238/5238. The public constructor is unchanged |
| 80 | `[W1-PARTIAL-MARK]` | LOW | `git log --grep W1-PARTIAL-MARK` (batch L25) | SnapshotStoreTests + SnapshotViewModelTests, red first: the reason round-trips and the partial survives `DeleteUnusableSnapshotsAsync`; a capped capture persists `cap` and stays usable; a mid-capture low-disk stop persists `disklow`, not `cap`; the grid label and the picker line both carry it; a clean capture carries none. 7/7 mutants killed; dll_core_test 311/311, dll_helpers_test 2721/2721; UI 5244/5244. A NEW column, per the refuted-fix note: `is_usable=0` would auto-delete the partial |
| 87 | `[P8-BOOKMARK-TIP]` | LOW | `git log --grep P8-BOOKMARK-TIP` (batch L34) | BookmarkTests, red first: re-saving into an occupied slot raises `TooltipText`, and the hover names the new target. 2/2 mutants killed; dll_core_test 320/320, dll_helpers_test 2721/2721; UI 5262/5262. `BookmarkSlot_SetSameValue_DoesNotNotify` still holds |
| 89 | `[A3-RECYCLE-GUID-FAILOPEN]` | LOW | `git log --grep A3-RECYCLE-GUID-FAILOPEN` (batch L38) | RecycleBinPolicyTests, red first: a failed volume-GUID lookup fails closed where the per-volume flag would decide; `UseGlobalSettings` or a policy still decides on its own (control); a source pin checks the platform caller. 3/3 mutants killed; dll_core_test 320/320, dll_helpers_test 2721/2721; UI 5267/5267 |

| # | row | the check | needs |
|---|---|---|---|
| L46 | `[P1-UPROP-DELEGATE]` | A UE4 < 4.25 game (UProperty mode) with a `TArray<FScriptDelegate>` or a multicast array:
1. Live Walker shows its elements, or its count, as on an FProperty title.
2. The refusal text ("(delegate array — unexpected … element size N, not read)") appears only for an ElementSize the readers do not recognise. A stock build does not produce one, so dll_core_test covers it. ✅ **PASSED 2026-09-23 — step 1 green on UE 4.23 (UProperty mode) with the 4.27 FProperty comparison, and step 2 RED → GREEN, reached LIVE rather than left to dll_core_test. The wire arm ran on Shipping AND Development; the UI arm ran on Development.** Host: the self-built `UE423_Flying` package with `ADelegatePadFixture` (`Arr_MulticastDelegates`, a `TArray` of a dynamic multicast delegate whose [0] is empty and [1] is bound in BeginPlay), spawned by `UCheatManager::Summon` through a non-CDO CheatManager. ⚠ **The plan's "Use DEVELOPMENT: … Shipping has no CheatManager" (§ L46 Fixture and Traps; sw9's old `--config` help said the same) is UE5's rule, not UE4's.** UE 4.23 has no `UE_WITH_CHEAT_MANAGER` gate: `APlayerController::PostInitializeComponents` calls `AddCheats()` unconditionally (UE_4.23 `PlayerController.cpp:970`), gated only on `AllowCheats` (standalone, `GameModeBase.cpp:1335-1337`), and `Summon` (`CheatManager.cpp:313`) is outside every `#if`. Measured: on the Shipping exe the rig found 2 CheatManagers, 1 of them non-CDO (`out\l46_sw9_ship.txt` line 10), and the Summon spawned the fixture (line 12: 2 instances, 1 non-CDO). sw9's `--config` help and its no-CheatManager error are corrected in this commit. ⚠ Only **Phase K** (the multicast arm) was exercised. The fixture declares no `TArray<FScriptDelegate>`, and no UE4 < 4.25 host known here has one (the real < 4.25 titles in `docs/test-games.md` were not surveyed for it), so **Phase J** (the unicast arm) has no live check. Adding one to `ADelegatePadFixture` (DumperTestActor's `Arr_Delegates` is the shape) and repackaging UE423_Flying would give it one. Until then it is the twin two-line branch that dll_core_test covers (`cb20b61d`'s test walks a DelegateProperty inner with ElementSize 20). ⚠ The row's step 2 says "a stock build does not produce one, so dll_core_test covers it". But the UProperty arm reads the inner UProperty's ElementSize live on every walk, so a 4-byte poke of `inner + uproperty_elemsize` reaches the fix in a running game. **GREEN** (`dist\UE5Dumper.dll` `f0ad99a0` + AOT UI `b1ea2660`). *Step 1, wire:* `uv run python tools/verify/sw9_ue4_delegate_read.py --engine 423 --keep` on **Development** (pid 54800) gave `use_fproperty=False validated=True`, the fixture at `0x1817FBDCE00`, Arr elems elem_size=16 `['(0 bindings)', '(1 binding) [DelegatePadFixture_2147482559::DPad_OnPingProbe]']`, and **SW9: PASS**. The same with `--config Shipping` (pid 12816, fixture `0x28E3854D300`) gave the same list for `DelegatePadFixture_2147482570` and SW9: PASS. *Step 1, UI* (Development): Live Walker → Go `0x1817FBDCE00`. The `Arr_MulticastDelegates` tooltip read **`[2 x MulticastInlineDelegateProperty (16B)] = [(0 bindings), (1 binding) [DelegatePadFixture_2147482559::DPad_OnPingProbe]]`**, with no "not read" text. `walk-0.log`: `UArrayProperty::Inner at UProperty+0x78 (delta=0) for 'Arr_MulticastDelegates' -> 'MulticastInlineDelegateProperty' elemSize=16`. *"As on an FProperty title":* `sw9 --engine 427` (UE427_3rdPerson dev, `use_fproperty=True`, a separate session) gave the same shape, elem_size=16 `['(0 bindings)', '(1 binding) [DelegatePadFixture_2147482531::DPad_OnPingProbe]']`, SW9: PASS. *Step 2, wire* (UI disconnected): `uv run python tools/verify/sw6_stride_refusal.py --class-name DelegatePadFixture --elemsize-key uproperty_elemsize --only Arr_MulticastDelegates --poke 20`. **Development**: `uproperty_elemsize=60`, inner `0x1808FD8B680`, `ElementSize at 0x1808fd8b6bc reads 16`. POKED gave elem_size=20, elements=None and value **`'(multicast array — unexpected multicast element size 20, not read)'`**, with `[2026-09-23 17:11:04.003] [WARN] [WALK] ReadMulticastDelegateArrayElements: ElementSize=20 is neither 16 nor 24 (+detector) -- refusing to guess a stride` and `walk-0.log` `… elemSize=20` at the same instant; restored identical, **SW6: PASS**. **Shipping**: `uproperty_elemsize=52` and the Inner at `UProperty+0x70` (the dev layout is 60 / +0x78, so nothing here is hard-coded), inner `0x28D8BE12600`; the same value string and WARN (18:01:16.848), restored identical, SW6: PASS. *Step 2, UI* (Development, UI connected; the poke done out of process, so it costs no pipe slot, with a scratch helper committed here as `tools/verify/wpm_int32.py` plus argtypes and a read-back check): poke `54800 1808FD8B6BC 20` (before 16, after 20; stdout recovered verbatim from the session transcript into `out\l46\wpm_recovered.txt`, and `walk-0.log` agrees: `elemSize=16` at 17:11:37.054, `elemSize=20` at 17:12:36.252) → Live Walker **Refresh** (`walk-0.log` `elemSize=20` plus the same WARN at 17:12:36.252). The tooltip read **`(multicast array — unexpected multicast element size 20, not read)`**. Poked back to 16 → Refresh (17:13:17.078, `elemSize=16`) → the step-1 tooltip again. **RED**: `out\staged\l46-uprop-refusal-prefix` (spec `tools/verify/staging/l46-uprop-refusal-prefix.json`: `cb20b61d` reversed under `dll/src`; sha `7c532ded`), injected with `sw9 --dll`. It was staged at HEAD `e1c29798` (STAGED.txt), whose `dll/` tree is identical to green's `439c990b`. Both DLLs log the same stale stamp `1.0.0.3546 439c990b-dirty (… 2026-09-23T01:08:46)`, so the red is identified by its `Module identity … out\staged\l46-uprop-refusal-prefix\UE5Dumper.dll` line and its sha. Step 1 on the wire was identical on both configs (Development pid 43168, Shipping pid 22072: same Arr elems, SW9: PASS). The red UI's pre-poke tooltip was not captured; the screenshot shows only the clipped cell. *Step 2, wire:* Development inner `0x2D4DAFEB680` and Shipping inner `0x19DB8352600`: each POKED to elem_size=20, elements=None, with the same WARN (17:15:19.895 / 18:03:00.566) but **value None** → **SW6: FAIL** on both ("the wire carries no refusal string"). *Step 2, UI* (Development): after the poke and Refresh (17:16:04.645, `elemSize=20` plus the WARN) the tooltip read only the bare header **`[2 x MulticastInlineDelegateProperty (16B)]`**: a count of 2 with no elements and no reason. That is the pre-fix defect: the refusal lived only in the log. (The header's "16B" is the first walk's `ArrayElemSize`, an `init` member that `LiveFieldValue.CopyLiveValuesFrom` does not refresh on a same-layout Refresh. A real game's ElementSize is a class constant, so this is not a defect.) Restored → Refresh 17:16:33.922, `walk-0.log` `elemSize=16` with no WARN after it; the red tooltip after this restore was not captured. Rig changes: `sw6_stride_refusal.py` `--class-name` / `--elemsize-key` / `--only` and `sw9` `--dll` came in `e1c29798`. This commit adds `tools/verify/wpm_int32.py`; sw9's offsets line now names the engine it ran on, and its `--config` help no longer calls Development required. The dev and 4.27 outputs predate that and still print `(4.23 -> False = the UProperty path)` on every engine. Evidence: `out\l46_sw9_{green,red,427,ship,ship_red}.txt`, `out\l46_sw6_{green,red,ship,ship_red}.txt`, `out\l46\{green,red,ship_green,ship_red}_logs\` (DLL `*-0.log`, plus the dev runs' `ui-*.log`). The UI tooltips were read from screenshots, copied to `out\l46\shots\` (UTC names; green baseline `…091211…`, refusal `…091307…`, restored `…091327…`; red bare header `…091619…`). The UI pipe log truncates RX lines, so it does not carry them. Cleanup: every sw6 poke restored and read back (`restored : identical to baseline`); the UI-arm pokes restored and read back (`out\l46\wpm_recovered.txt`; `walk-0.log` `elemSize=16` at 17:13:17.078 green, 17:16:33.922 red); games and UI killed. ⏸ **Phase J host survey 2026-11-20** `[LIVEPASS-2026-11-20]` (DLL 3776, headless; every installed UE4 < 4.25 title whose scan runs, at its title screen): `search_properties` over every ArrayProperty, deep descent included, tallied by inner type. OCTOPATH TRAVELER (4.18, 1,229 arrays), EVERSPACE (4.20, 1,200), Extinction (4.15, 708), NEKOPALIVE (4.11, 476) and DRAGON QUEST XI S (4.18, 1,903) all run in UProperty mode, and every one carries the engine's two unicast delegate arrays, **`InGameAdManager.ClickedBannerDelegates` / `ClosedAdDelegates`** (inner `DelegateProperty`, element 16) -- only on the CDO, and empty, so the unicast reader (which needs a non-empty array) is not reached. DQ XI S alone adds a game one, **`JackUMGMapResourceRequester.AsyncLoadDelegateList`** (+0x58, element 16), also CDO-only at the title screen; a live requester would come from the game's map UI loading in gameplay, which needs the maintainer's save. None of them carries a multicast delegate array either. IS Defense (4.10) skips the scan and was not surveyed. ✅ **PHASE J CLOSED 2026-11-20 on that host, in gameplay** `[LIVEPASS-2026-11-20]` (the maintainer cleared loading a save; DRAGON QUEST XI S injected, DLL 3776, UE 418, `use_fproperty` false, `uproperty_elemsize` 68, FName 8 bytes, so the unicast reader's legal sizes are 16 and 24; the autosave loaded, 350k objects). The list was seen non-empty only twice, briefly, each time holding a map widget's `AsyncLoadFinished` binding (the name suggests it fills while that widget's resources load): the first world-map open of the session left one element (*"WBP_Menu_WorldMap_000_modern_C_2::AsyncLoadFinished"*, seen by a poll about every 0.3 s and gone by the next change a second later), and later opens of the map and its Nearby Maps views read empty at every poll (844 polls about 0.14 s apart in one 120 s window). A scratch rig polled every live requester's TArray header (`+0x58`) through `read_mem` and, on `Num > 0`, walked, poked the inner UProperty's ElementSize (`inner + 68`, checked to read the wire's 16 first) to **20**, walked, restored in a `finally`, walked -- all inside the fill. It fired at 19:11:26, after the maintainer walked out of the town, on a requester whose one binding targets the minimap HUD widget (Num 1, Max 4 in the raw header). **Baseline:** `array_elem_size` 16, inner `DelegateProperty`, elements **`['WBP_Hud_MiniMap_000_C_1::AsyncLoadFinished']`** -- the unicast reader decoding a binding the game itself made, in UProperty mode. **Poked:** `array_elem_size` 20, **`value` = `(delegate array — unexpected FScriptDelegate element size 20, not read)`**, elements gone. walk-0.log inside the window: `[WALK:ArrayP] UArrayProperty::Inner at UProperty+0x80 (delta=0) for 'AsyncLoadDelegateList' -> 'DelegateProperty' elemSize=16`, then `elemSize=20`, then **`[WARN] [WALK] ReadDelegateArrayElements: ElementSize=20 is neither 16 nor 24 (+detector) -- refusing to guess a stride`**, then `elemSize=16` again. **Restored:** ElementSize read back 16, and the next walk's elements were identical to the baseline. The UI arm (the refusal rendered in Live Walker) was not run: the one fill that was timed lasted about a second at most, too short to catch by hand in Live Walker. | a UE4 < 4.25 game + UI |
| L63 | `[W5-INSTEXPORT-TRUNC]` | A game, Instance Finder, and an instance whose CE XML export is huge (a dense object with Collapse Pointer Nodes off):
1. Copy CE XML. The status says "Copied, but TRUNCATED at the 60,000-entry export cap", naming Collapse Pointer Nodes and the DropDown Limit.
2. A normal instance copies with no warning. ⛔ **NOT RUN 2026-09-16 — the 60,000-entry cap is UNREACHABLE on this fixture, measured.** DumperTest Shipping 5.4 (pid 43912, 26,000 objects after inflating it) + the AOT UI. The row needs an instance whose CE XML export exceeds the cap; every lever was pushed and the export stayed three orders of magnitude below it: `A9_BuildDeepContainers(60,60,20)` (72,000 leaf floats) → **542** `<CheatEntry>`; Array Limit **16384**, Drill Depth **8**, Deep container scan cap **4096** → **677**; `Spawn_ManyComponents(1500)` → still **677**; **Collapse Pointer Nodes OFF** → **677** (the XML changed, so the setting did take effect); and the `World` instance, the densest object here, → **54**. The instance export does not descend into nested container elements, so a fixture cannot inflate its way past the cap. ⚠ **A UI limit met on the way, recorded as a method note:** the toolbar's **Collapse Pointer Nodes** checkbox could not be toggled by synthetic input — a click on the box or its label, and `Tab`/`space`, only dismissed the flyout (a plain `Flyout` + `CheckBox`, `MainWindow.axaml:107-113`). It was set through its persisted value instead (`%LOCALAPPDATA%\UE5CEDumper\ui-options.json`, `main.collapsePointerNodes`), with the UI restarted, and every option changed for this attempt was restored afterwards. ⭐ **What this row needs:** a commercial title with a genuinely dense object graph, or an export path that expands nested containers. Do not close it on the fixture. ✅ **PASSED 2026-09-23 — step 1 RED → GREEN on DumperTest Shipping 5.4 inflated past the cap; step 2 GREEN on the same actor before inflation. Step 2 is a no-regression check with no red arm, because the pre-fix code also blanks the status on every successful copy. The 2026-09-16 ⛔ above is superseded.** Two UNCLAMPED UFUNCTIONs make the cap reachable: `V1a_GrowContainers(16384)` and `Spawn_Holders(4096)`. `Spawn_Holders` spawns with Owner = the actor (`DumperTestActor.cpp:834`), so it feeds `AActor::Children` as well as `SpawnedHolders`. Rig: `tools/verify/l63_instexport.py`. `counts` reports what the rig's `walk_instance` returns at array_limit 16384; `clip` counts `<CheatEntry>` in the clipboard text. Array Limit 16384 was set through `ui-options.json` with the UI closed; DropDown Limit was 512. ⚠ The row's "(Collapse Pointer Nodes off)" was NOT reproduced: Collapse was ticked (persisted) for every copy. That does not affect the verdict. `_collapsePointerNodes` is read only at `CeXmlExportService.cs:3702`/`:3736`, to add `<Options moHideChildren>`, so neither `_emitEntryCount` nor the TRUNCATED flag depends on it. The plan's step 7 (Collapse OFF on the truncated export) was not run. Status lines were read from zoomed screenshots, because they are not logged; the TRUNCATED line was fully visible. **GREEN** (AOT UI `b1ea2660` from `dist\`, DLL `f0ad99a0`). Instances → `DumperTestActor` (Exact match) → Search → the live `DumperTestActor` (not `Default__`) → **Copy CE XML**. *Step 2 (pristine actor, 12:07:47)*: `counts` gave Map_Churn 6, Arr_Churn 4, SpawnedHolders 0 and Children 3. The copy blanked the status line, which had read "Found 2 instances…". `view-0.log` read `CE XML copied to clipboard for instance DumperTestActor (5 structs resolved)`, with no TRUNCATED. The clipboard held **573** `<CheatEntry>`, not the plan's 677: that was measured on 2026-09-16's actor after `A9_BuildDeepContainers(60,60,20)`, which this run did not call. *Near-miss control (12:08:23)*: `grow` → Map_Churn 16,390 (16,384 returned) and Arr_Churn 16,388 (4,096 returned). Re-selecting and copying gave a blank status and no TRUNCATED, at **53,799** entries (15,461,297 chars). That is EXACTLY the source arithmetic from the measured baseline: 544 non-container entries, + Map_Churn 1 + 3 × 16,384, + Arr_Churn 1 + 4,096, + SpawnedHolders 1, + Children 1 + 3. The exact match also shows the UI walked what the rig walked. *Step 1 (12:09:04)*: `spawn` → SpawnedHolders 4,096 and Children 4,099 (4,096 returned). Re-selecting and copying gave the status **`⚠ Copied, but TRUNCATED at the 60,000-entry export cap — the CE table is incomplete; tick Collapse Pointer Nodes or lower the DropDown Limit`**, and the log line `CE XML copied to clipboard for instance DumperTestActor (5 structs resolved) — TRUNCATED at the entry cap`. The clipboard held **61,870** entries (17,712,449 chars). That is above 60,000, as the recipe predicted. The cap is checked per field in EmitFields (`CeXmlExportService.cs:2179`) but not inside the walked-element loops of EmitArrayProperty (`:2932`) and EmitMapProperty (`:3397`), so the field that crosses 60,000 is emitted whole. It is still a real truncation: uncapped, the export would hold 544 + 49,153 + 3 × 4,097 = 61,988 entries, so 118 were dropped. *The advice itself*: Collapse Pointer Nodes was ALREADY ticked. At 12:09:45, with the DropDown Limit lowered from 512 to its minimum (64), the copy was still TRUNCATED and byte-identical (61,870 entries, 17,712,449 chars). That only shows that no DropDownList here fell between 64 and 512 entries (DumperTest's UENUMs have 4 and 5 members); the source says what the lever does. At 12:10:31, with Array Limit 64, there was no warning, no TRUNCATED in the log, and **797** entries. The limit's setter re-walks the selected instance (`InstanceFinderViewModel.cs:63-73`), so the re-select done here was redundant. The export then held only 64 of Map_Churn's 16,390 pairs, and its status line was empty. The lever that works is not the one the warning names. Raised as `[INSTEXPORT-TRUNC-ADVICE]` (LOW). **RED** (the pre-fix UI, `git archive af5944fa^` → `dotnet build`, run from `dist\` via `dist_swap.py`; HEAD's DLL injected from a byte copy in `out\`; a fresh game with the same inflation: Map_Churn 16,390, Arr_Churn 16,388, SpawnedHolders 4,096, Children 4,099; Array Limit 16384). Its `Loaded 28,605 named objects of 28,612 total` (24,516 + the 4,096 spawned holders) shows the game was inflated before the UI loaded. Step 1, **Copy CE XML** on the live actor (12:12:55): the status line was **blank**, the log read `CE XML copied to clipboard for instance DumperTestActor (5 structs resolved)` with no TRUNCATED, and the clipboard held the same **61,870** entries (17,712,449 chars). A truncated table was copied without a word. Cleanup: `dist\` restored (16 files, 0 mismatches, `UE5DumpUI.exe` `b1ea2660`, no leftover files); `ui-options.json` restored (sha `729f2848`); game and UI closed, and the inflation died with the process. | a game + UI |
| L66 | `[W1-PARTIAL-MARK]` | A game and the UI:
1. Set Max dataset to 512 MB and capture more than that. The saved-snapshots grid label ends "(partial: stopped at the size cap)", and so does the snapshot's line in every Diff / Group / SPC / Pivot picker.
2. Restart the UI. The marker is still there (it is persisted), and the snapshot is still listed (the auto-clean kept it). ✅ **STEPS 1-2 PASSED 2026-09-23, with one deviation — RED → GREEN for the marker on DumperTest 5.4 Shipping.** SPC Query shows no marker, raised as `[PARTIAL-MARK-SPC]`. Step 2's survival half is green-only. Step 3 (a title whose DB predates the column) was not run here. The cap compares the WHOLE per-game DB (db + -wal + an estimate of uncommitted rows, `SnapshotStore.cs:552-553`) against `Max size:`. It checks after every NON-EMPTY chunk the consumer writes; empty chunks are skipped before the check (`SnapshotViewModel.cs:926`, `:943-950`). L61 step 2's captures (ids 7-8, est. 1,068 MB), on top of L57's ids 5-6 (est. 238 MB), had already taken `snapshots.87824811081DA000.db` to 1.3 GB. So a capture at `Max size:` 512 MB trips the cap on its first non-empty chunk, not mid-capture as the recipe planned. The per-game quota was Unlimited (`experimental.json` `snapshotQuotaMb=0`, unchanged), so no FIFO eviction ran: there was no `dropped N oldest (quota)` suffix, and ids 1-8 are intact. **GREEN** (AOT UI `b1ea2660`, 144,509 objects, Game objects only OFF): `Max size:` = `512 MB` → **Capture Snapshot** → status **`Captured 1 objects, 8 fields — stopped at 1.3 GB cap (partial: first 16,384 of 144,509 objects)`**. The one object is the engine CDO `//Script/SlateCore/Default__SlateThemeManager` at index 4016, in chunk 1. Game-only captures never include it: their minimum index is 19,510. The producer had already fetched chunk 2 (0 objects), so the status reports 16,384 = 2 × 8,192 indices. `{size}` is the live db + -wal + uncommitted footprint when the cap tripped (`SnapshotViewModel.cs:945-948`, `:998`; 1024-based, one decimal), not the 512 MB setting. Every `PickerDisplay`-bound picker that was opened carried the marker: the Diff `Old:` list and Class Pivot's `Snapshot:` combo showed **`Snapshot 2026-09-23 14:30:49  (partial: stopped at the size cap)  ·  2026-09-23 14:30:49`**, and so did the Suggest-targets checkbox (seen in L59's 14:41-14:44 session). Group `Snapshot:` / `Compare with:` were not opened. The grid Label read `Snapshot 2026-09-23 14:30:49  (pa…`, truncated by the 280-px column (`SnapshotPanel.axaml:174`). The column was not widened, so the ending is inferred from `LabelDisplay` (`SnapshotModels.cs:50`) and id 9's `cap`, not read on screen. ⚠ **DEVIATION:** SPC Query's Label column shows the raw `Snapshot 2026-09-23 14:30:49` with no marker (`SpcPanel.axaml:78-79`/`:365` → `SpcSnapshotPick.Label => Meta.Label`, `SpcQueryViewModel.cs:217`). The row's "every … SPC … picker" and the fix commit overclaim this; the plan's trap 1 had predicted it. DB (UI closed): id 9 `Snapshot 2026-09-23 14:30:49`, 1 object, 8 fields, `is_usable=1`, **`partial_reason='cap'`**. *Step 2*: the UI was closed, relaunched, and connected to the same game. The Diff pickers still carried the marker, so it persists. `New:` defaulted to that row: RefreshAsync picks the newest usable row (`SnapshotViewModel.cs:656-662`; Group `Snapshot:` likewise, `:650`), and a partial is usable, so the marker is the only warning on the auto-selected pick. Then a capture with `Max size:` Off (and Game objects only ON, to keep it small): `14:33:21`, 717 objects. **The partial row is still listed.** That survival half has no red. The pre-capture auto-clean purges only `is_usable=0` rows (`SnapshotStore.cs:2439`), the DB had none (ids 1-9 were all 1), and the log shows neither `auto-removed` nor `unusable cleanup skipped`. The pre-fix build also finalises a capped capture as usable. **RED**: the pre-fix UI (`git archive 025dc031^` → `dotnet build`, via `dist_swap.py`) on a fresh game over the same DB. Green's id 9 (`partial_reason='cap'` in the DB) showed **no marker**: grid `Snapshot 2026-09-23 14:30:49`, Diff `Old:` `Snapshot 2026-09-23 14:30:49  ·  2026-09-23 14:30:49`. The pre-fix `LabelDisplay`/`PickerDisplay` have no suffix, and its `ListSnapshotsAsync` does not read the column. Its own capped capture (`Max size:` 512 MB, Game objects only ON) gave `Captured 717 objects, 16,942 fields — stopped at 1.3 GB cap (partial: first 24,516 of 24,516 objects)`. ⚠ That capture (id 11) is COMPLETE, so it is not a red for persistence. All 717 game objects are in the last chunk (indices 19,510-24,515). The empty chunks skipped the cap check, so the cap first tripped after the final chunk, and the counts equal the uncapped ids 2 and 10. Id 11's `partial_reason=''` is only the column DEFAULT: the pre-fix build never reads or writes the column (`025dc031^` `SnapshotStore.cs:613`), and the green build's migration added it. HEAD has the same loop, raised as `[PARTIAL-CAP-COMPLETE]`. Cleanup: `dist\` restored (16 files, 0 mismatches, `UE5DumpUI.exe` `b1ea2660`). `ui-options.json` restored (sha `729f2848`); the run had changed `Max size`, Class Pivot's source and key mode, and Game objects only. `experimental.json` was unchanged. Games and UI closed. ⚠ Left in place: the DumperTest 5.4 DB holds 11 snapshots in 1,399,812,096 B (1,335 MiB). Ids 7-8 (L61 step 2) are est. 488 / 580 MB, and ids 5-6 (L57) est. 119 MB each (field-count pro-rata). The recipe says to delete them, but deletion is irreversible, so that is left to the maintainer. They will not expire on their own in practice: the 21-day sweep removes the whole DB, evidence ids 9 and 11 included, and every DumperTest 5.4 connect re-stamps it. ⚠ Until then, any DumperTest 5.4 capture at `Max size:` ≤ 1 GB stops at its first non-empty chunk.
3. An older DB opens without error and gains the column. ✅ **STEP 3 PASSED 2026-09-23, green-only — ROW CLOSED: red→green for the marker (grid, Diff, Class Pivot, Suggest-targets); step 2's survival half and this step green-only; SPC Query shows no marker (`[PARTIAL-MARK-SPC]`); Group `Snapshot:` / `Compare with:` not opened (same `PickerDisplay` binding, `SnapshotPanel.axaml:342`/`:351`, so code-read only).** Why green-only: the pre-fix UI `025dc031^` would open this DB just as cleanly, because user_version 4 equals its SchemaVersion and its list query never names the column (`025dc031^` `SnapshotStore.cs:251`, `:321`, `:721`), and it would leave the DB without `partial_reason`. That absence is the only red it can show, and it is vacuous. The failure this step guards is HEAD's list query (`SnapshotStore.cs:729`) hitting a DB that the migration (`:327`) did not reach, logged as `Snapshot: list failed`; its red would be HEAD with `:327` removed, which was not run, and no unit test pins the migration. An old DB: OCTOPATH TRAVELER's `Snapshots\snapshots.5EEB192C030CE000.db`. Its PE hash is still the installed exe's, since the scan logged `FindAll: UE Version = 418 (cached, rev=7 …)`, a hint HIT on that key. *Before the first Connect*, read with the UI closed through `file:…?immutable=1`: `PRAGMA user_version` **4**, `table_info(snapshots)` = id, label, captured_at, pe_hash, game_session_id, ue_version, object_count, field_count, scope, is_usable, with **no `partial_reason`**, and 0 rows (copy `out\l66\snapshots.5EEB192C030CE000.before.db`, mtime 2026-08-27). *Connect* (L62's red session, 22:04:16; the UI is the AOT dist build, and the staged winmm proxy differs only in `load_mode`): `out\l62\red_logs\uiapp-view-0.log:3` (live archive `Logs\UE5DumpUI\view-20260923-220420.log`) shows `SnapshotStore: active DB -> %LOCALAPPDATA%\UE5CEDumper\Snapshots\snapshots.5EEB192C030CE000.db` at 22:04:16.851, repeated at .852/.853 by the Snapshot, Class Pivot and SPC view models, and the same file has **no** `Snapshot: list failed` (grep count 0). *After the UI closed*: `table_info` gained **`partial_reason TEXT NOT NULL DEFAULT ''`**, `user_version` is still **4**, and there are 0 rows (copy `…after.db`). The Snapshot tab was never opened, so the connect alone opened and migrated the DB, as the recipe says. Separately, at the maintainer's request (2026-09-23), the four inflated DumperTest 5.4 snapshots from steps 1-2 (ids 5-8 in `snapshots.87824811081DA000.db`, 22,932-122,932 objects) were deleted with the app's own four-table DELETE plus its WAL-fold / VACUUM reclaim, with the UI closed: the DB went from 1,399,812,096 to 26,501,120 B, `integrity_check` ok, 0 orphan rows. The partial snapshot #9 (`partial_reason` 'cap') and the small ones are kept. | a game + UI |
| L75 | `[A3-RECYCLE-GUID-FAILOPEN]` | Needs a SUBST or RAM-disk volume. This path is unmeasured, and this check measures it.
1. `subst X: <dir>`, and put a leftover proxy DLL there.
2. Run Proxy Deploy's cleanup. It refuses to "recycle" the DLL, failing closed, instead of claiming "moved to the Recycle Bin".
3. On a normal fixed volume, the DLL is still recycled. ✅ **PASSED 2026-09-22 — ONE physical leftover reached through two paths in one scan, so the volume is the only variable.** However, ⚠ **on this machine the fix is not the only thing refusing a SUBST path.** AOT `dist\UE5DumpUI.exe` (55.0 MB, sha `9001845c`, build 3546), no game. **Rig** (`B13` recipe, a real game rather than a fake one): Steam's *Light Maze* copied to `D:\SteamLibrary\steamapps\common\L75 LightMaze SUBST copy`, and `subst X:` pointed at that folder. Proxy Deploy → Scan Drives with **X: alone** found `X:\LightMaze\Binaries\Win64`, and `version.dll` was deployed there (sha `20b447e8`). The copy was then cut down to the after-uninstall shape: everything removed except that DLL, and X: re-scanned to *Found 0 UE game(s)*. ⚠ Two vetoes cost a run each and are worth knowing. **(a)** A stray `Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe` alone keeps the Steam-shape row as `LiveContentPresent`. **(b)** A row still in the Games grid vetoes its own folder as `LiveGameFolder`, because `LiveBinariesDirs()` is built from `Games`. Either makes the first scan read "No leftover proxy DLLs found (48 folder(s) examined)", and neither the log nor Report… names the per-candidate verdict. **1-2. Find leftovers** → *"Found 2 leftover proxy DLL(s) — nothing removed yet. 1 cannot be removed from here — read the row for why."* **`X:\LightMaze\Binaries\Win64`** (the DeployLog source): *"This volume has no working Recycle Bin (removable/network, or the bin is disabled for it), so a delete here would be PERMANENT. Refused — remove the file by hand if that is what you want."* Its checkbox does not tick (Delete checked stays 0), and the confirm dialog does not list it. **3. Control:** the same file as **`D:\…\L75 LightMaze SUBST copy\LightMaze\Binaries\Win64`** (the SteamShapeScan source) offered *"Recycle version.dll, then remove up to 4 folder(s) it leaves empty"*. Moving it gave *"Cleaned 1 of 1 leftover(s) — 1 file(s) recycled, 4 folder(s) removed"*, and it is genuinely in D:'s bin: `$I4YYY2L.dll` names the original D: path, and its `$R` payload has sha `20b447e8`. ⭐ **Attribution, measured with a replay of `VolumeHasRecycleBin`'s Win32 sequence** (`VolumeRoot.Resolve` → `GetDriveTypeW` → `GetVolumeNameForVolumeMountPointW` → registry → `SHQueryRecycleBinW`). On SUBST, `GetVolumePathNameW(X:\LightMaze\Binaries\Win64)` returns the non-root **`X:\LightMaze\`**; `GetDriveTypeW` on it is 3 (fixed); the GUID lookup fails (err **4390**), so post-fix it refuses at the new `volumeLookupFailed` branch. But `SHQueryRecycleBinW` on that root **also** fails (`0x80070003`), so the pre-fix code would ALSO have refused this path, at its second gate. The `X:\` root itself does not even resolve (err 87). HKCU `BitBucket` has no `UseGlobalSettings`/`NukeOnDelete` and there is no `NoRecycleFiles` policy, so the per-volume branch is the one that applies. **So the fail-open this fix closes was not reachable through SUBST on this build of Windows;** the fix is still correct, and the refusal now comes from the gate designed for it. A RAM-disk volume with a drive-root mount (not available here) remains the case where it would be the only guard. Teardown: `subst X: /D`; the copy folder was removed by the cleanup itself; the real *Light Maze* is untouched; the recycled test DLL is left in D:'s Recycle Bin; `ui-options.json` restored. | UI + a SUBST volume |

| id | sev | what | where |
|---|---|---|---|
| `[USMAP-INHERITED-DUPES]` | ✅ **FIXED 2026-09-17** (was **HIGH**) | ✅✅ **FIXED IN SOURCE AND VERIFIED END TO END ON COOKED CONTENT, 2026-09-17** — commit `5e6cb056`, AOT `dist\UE5DumpUI.exe` 55.0 MB sha `4ab89c5f`, UI **5308/5308**. **The fix:** the boundary rule was NOT invented — the SDK header emitter already had it (audit #5 W2) and its own remark says the emitters share layout logic *"instead of keeping two copies of it. They had two, and both carried the same two defects"*, so it moved to `Core/PropertyOwnership.cs` and BOTH callers use it. Primary boundary = the super's `PropertiesSize`; `OwnPropertiesStart` only ever LOWERS it for the empty-base case; a negative value is "no information" and never enters the comparison. Order is no longer taken on trust either (ties break on the bool field mask, because `Ubel.cpp`'s non-stable `std::sort` leaves packed bools in an arbitrary order), indices restart at 0 per struct, and ⛔ a child drops its ancestry **only when its super is actually in the file** — otherwise the flattened list is kept, because dropping it there would turn over-reporting into silent data loss. ⭐⭐ **THE RED → GREEN, measured on the same fixture both times:** property records **83,879 → 27,545** (Dumper-7: 27,750); schema indices vs Dumper-7 **12,316 of 27,543 different across 2,230 classes → 0 of 27,543 different, 0 classes**; `DumperTestActor` **174 records whose first is `PrimaryActorTick@0` → 94 whose first is `Text_Even2_OneNull@0`**, and `Material` **125 → 118 whose first is `PhysMaterial@0`** — both now record-for-record and index-for-index identical to the canonical writer. ⭐⭐ **AND THE PARSE, which is what the defect actually broke:** CUE4Parse over the fixture's **2,407 cooked exports** (835 packages, every one `PKG_UnversionedProperties`), our mapping against Dumper-7's: **1,919 differed (79.7%) → 331**, and **all 331 differ ONLY by a doubled enumerator prefix, 0 for any other reason** — filed separately below as `[USMAP-ENUM-NAME-QUALIFIED]`. So the readings are now equivalent to the canonical writer's over every cooked export in the fixture. ⚠ **One exposure the fix does not remove, and it is shared with Dumper-7:** if a super IS in the file but its own walk returned no records, a child that drops its ancestry has nothing to recover it from. Only a walk that THREW is covered by the super-reachable guard. ~~The original report:~~ ⛔⛔ **Our `.usmap` repeats every INHERITED property inside the child's own schema, which shifts every own-property index and makes CUE4Parse / FModel misread unversioned cooked assets.** The format carries a super pointer and the reader walks the chain, so a child must list only its OWN properties. `UsmapExportService` adds whatever `WalkClassAsync` returns (`:~180`) and `WriteStructs` writes every one of them as an own record while ALSO writing the super index. ⭐ **Measured 2026-09-16 against Dumper-7's usmap for the same fixture:** of **27,543** properties present in both, the schema index **AGREES on 15,227 and DIFFERS on 12,316 (45%)** — ⚠ the first two were 27,491 / 15,175 until 2026-09-16, each 52 low, because a reader that keys structs by NAME keeps only one copy of `AnimBlueprintGeneratedConstantData`, which BOTH files declare twice and whose second copy has 52 records in ours and 0 in Dumper-7's. **The DIFFERS count is unaffected either way, which is why it is the one to quote**; `usmap_compare.py schema` now prints how many records a duplicate key hides, across **2,230 of 7,684 shared classes** — worst: `CharacterMovementComponent` 161, `Material` 118, `PrimitiveComponent` 106, `DumperTestActor` 94. ⭐ **The diagnosis is exact, not inferred:** for every class checked, the properties ours has that Dumper-7's lacks are **100% the super's** — `MaterialFunction` 2/2 on `MaterialFunctionInterface`, `Material` 7/7 on `MaterialInterface`, `DumperTestActor` 80/80 on `Actor`. **Downstream effect, observed end to end:** CUE4Parse parsing `M_MannequinUE4_Body` under our mapping returns `TranslucentShadowStartOffset: 2.3276131E-12` where Dumper-7's returns `BlendMode: EBlendMode::BLEND_Masked`. ⭐⭐ **THE SCALE, measured 2026-09-16 over the whole fixture:** parsing all **2,407** cooked exports (835 packages, every one carrying `PKG_UnversionedProperties`, so the mapping really is consulted) under our mapping and under Dumper-7's, **1,919 — 79.7% — parse DIFFERENTLY; only 488 agree.** ⭐⭐ **CORRECTED 2026-09-16 after review — the ORDER is wrong too, and that is the part that actually shifts the index.** The engine's schema order is `PropertyLink` order (`vendor/UnrealEngine/…/UnversionedPropertySerialization.cpp:376` walks `Struct->PropertyLink`), built at `…/UObject/Class.cpp:1041` by `for (TFieldIterator<FProperty> It(this); It; ++It)` + `:1096 PropertyLinkBuilder.AppendNoTerminate(*Property)` — a TAIL append over an iterator that (`UnrealType.h:7270 IterateToNext`) yields the struct's OWN `ChildProperties` first and only then climbs to `GetInheritanceSuper()`. So the engine is **OWN-FIRST-THEN-SUPER**; ours is **SUPER-FIRST**, because `Ubel.cpp` captures the own list and then PREPENDS the super chain. ⭐ **The one-line proof, re-measured from the two artifacts:** `Material` — ours 125 records, Dumper-7's 118, the difference being exactly `MaterialInterface`'s 7 — and the witness property `BlendMode`, whose type descriptor is `Enum[under=Byte][EBlendMode]` in **both** files, sits at **schema index 19 in ours and 12 in Dumper-7's**. A shift of exactly 7. `TranslucentShadowStartOffset` likewise 50 vs 43 — and that is the very property CUE4Parse printed `2.3276131E-12` for. Same shape on `DumperTestActor`: ours 174 records whose FIRST is `PrimaryActorTick` at index 0 (AActor's first property), Dumper-7's 94 whose first is its own `Text_Even2_OneNull`. File totals: ours 83,879 property records, Dumper-7's 27,750. ⚠ **And a SHALLOW class hides all of it** — `Actor` (super `Object`, which has 0 records) is record-for-record and index-for-index identical between the two files, so a check that picks a root-ish class passes while the defect is untouched. ⭐ **The fix site is half-built, but NOT the way this row first said.** The DLL publishes `own_props_start` (`Fern.cpp:2210`) and `DumpService.cs:381` parses it into `OwnPropertiesStart` — the usmap writer is the only consumer that ignores it — **but that value is a BYTE OFFSET, not a list position**: `Ubel.cpp:1083-1084` sets it to the MINIMUM `f.Offset` over the own chain. So the fix is a FILTER on `f.Offset >= OwnPropertiesStart`, not a slice, and `-1` means NO INFORMATION and must fall back to `SuperPropertiesSize` — `Ubel.h:64-76` / `ClassInfoModel.cs:26-32` spell out why the two are not interchangeable (an empty USTRUCT reports `PropertiesSize` 1 while EBO puts the derived member at 0). ⚠ **A filter alone still does not pin the ORDER for packed bools.** `Ubel.cpp:1139-1140` sorts `Fields` with a **non-stable** `std::sort` on `Offset` alone, and bitfield bools SHARE one `Offset` (`Ubel.h:421/423`; `Ubel.cpp:5879` reads at `fi.Offset + fv.boolByteOffset`), so tied bools are ordered arbitrarily and their schema indices are not reproducible run to run. **Not yet observed to be wrong** — in this artifact `Actor`'s 80 records match Dumper-7's order and indices exactly — but the fix must make that sort stable (or publish a declaration index) rather than rely on it. ⚠ This predates and is independent of `[A4-USMAP-ENUM-UNDERLYING]`: the 2026-08-22 pre-fix usmap is bloated the same way (**86,068** property records against Dumper-7's 27,750 — ⚠ corrected 2026-09-16 from 86,011, which was a count of DISTINCT `(struct, property)` keys, not of records: a reader that stores properties in a dict by name collapses same-name records and whole structs whose NAME collides. Both other figures in this sentence re-derive exactly) | `ui/UE5DumpUI/Services/UsmapExportService.cs` [L30 session] |
| `[FIXTURE-FRAMECOUNT-DEAD]` | ✅ **FIXED 2026-09-16** (one line in `Tick`, repackaged) — LOW | ⚠ **A fixture field that has never held a value, and two documents say it does.** `ADumperTestActor::Tick` increments the private `FrameCount` and never mirrors it into the reflected `FrameCountReflected`, so the field reads **0** forever — measured 2026-09-16 on 5.4 Shipping: `TickCount` advanced 97 → 100 over 3 s while `FrameCountReflected` stayed 0. The header calls it *"Mirrored every Tick"* and the sample README calls it *"mirrors `FrameCount` each Tick"*. It exists to be **Linie's cadence denominator**, so any row that divides by it divides by zero. The 5.8 fixture's own copy DOES tick (4301 in the same kind of session), which is the control. One line in `Tick` | `DumperTestActor.cpp` Tick, `DumperTestActor.h:667-670` [L12 session] |
| `[FTEXT-REFUSAL-OVERCLAIM]` | LOW | ✅ **FIXED 2026-10-28** (red `e7934130` / green `95f5aa54`; review round 1 widened the rationale comments in `bba29604`: a callee that only STORES the FText leaves the null for a later reader). The reason now reads "a zeroed one is not an empty FText: a function that reads it can crash the game" in app FIRE, the CE form gate and `ue5_invoke_helper.lua` (a third copy this row did not list), and the rationale comments say the same. The vendored 5.8.4 `FSharedReferencer` (the TSharedRef machinery) skips a null controller on copy and on destroy, so the 4.18–5.3 shape probably survives passing too — read, not measured on a 4.x game; either way the reworded reason holds, since it claims only the reader. The helper's version stays 1.5: a resident older copy only shows the old wording. `AuditL11HonestyTests` / `InvokeScriptTests` / `invoke_helper_test.lua` pin the wording. ~~Original:~~ Both FText refusals (the CE form gate and app FIRE) assert that a zeroed FText *"crashes the game"*, and the rationale comment says the same. **Measured otherwise on UE 5.4** (L10 1f): a zeroed FText through the by-value thunk — copied, passed, destroyed, `TRefCountPtr<ITextData>` being null-safe — into a body that ignores it returned `ProcessEvent OK`, `result=0`, with no SEH fault. ⛔ Keep the refusal (a callee that READS it is the dangerous case, and 4.x's `TSharedRef` is a different shape); reword the reason so it does not state as fact something a run can falsify | `ParamBufferBuilder.cs:348`, `InvokeScriptGenerator.cs` FText gate [L10] |
| `[INSTEXPORT-TRUNC-ADVICE]` | ✅ **FIXED IN SOURCE 2026-09-25** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-25 as `[R7-S6]`** (Review 7; R7-D-03 had half-fixed it the wrong way). `InstanceFinderViewModel.ExportStatus` derives the advice from the walk: the Array Limit is named only when a walked Array/Map/Set is bound by it (fewer elements back than it holds, or as many as the limit allows), with the containers that pay for it; otherwise no toolbar lever, and Open in Live Walker → Copy CE Field. Collapse Pointer Nodes and the DropDown Limit are never named. A complete copy with a clipped container now discloses it ("only part of these containers was exported: X (64 of 16,390)"), naming no lever. Red tests (1)-(3) as prescribed below, in `AuditL11HonestyTests`. Live re-check PASS 2026-09-25 on the container arms -- recorded on `[R7-S6]`. **Raised by L63's run, 2026-09-23; predicted from source beforehand** in `docs/fixpass-low-live-plan.md` § L63 (\"Row text vs source\" (a), Traps (2)). The `[W5-INSTEXPORT-TRUNC]` warning (`InstanceFinderViewModel.cs:855-857`) names two levers: *\"tick Collapse Pointer Nodes or lower the DropDown Limit\"*. Neither changes the entry count at this call site. Measured on DumperTest Shipping 5.4 with the AOT UI `b1ea2660`, on a DumperTestActor inflated with `tools/verify/l63_instexport.py` at Array Limit 16384: the export was TRUNCATED at 61,870 `<CheatEntry>` while Collapse Pointer Nodes was ALREADY ticked. With the DropDown Limit lowered from 512 to its minimum (64), the copy was byte-identical (61,870 entries, 17,712,449 chars). That only shows that no DropDownList here fell between 64 and 512 entries (DumperTest's UENUMs have 4 and 5 members). The source is what shows the lever does nothing. Each of its four uses (`CeXmlExportService.cs:2386`, `:2832`, `:3122`, `:3376`) only chooses whether DropDownList content is attached to an entry that is emitted anyway. `_emitEntryCount` is incremented only at `:3686`, `:3726`, `:3750` and `:3795`. Collapse only adds `<Options moHideChildren>` (`:3702`, `:3736`), and `GenerateInstanceXml` gets no `resolvedInstances` here (`InstanceFinderViewModel.cs:836-841`), so no pointer is drilled. Collapse was not toggled on the truncated export (plan step 7 was not run). Its half rests on that source read and on 2026-09-16's untruncated Collapse-OFF measurement (677 → 677). Array Limit 64 removed the warning (797 entries); its setter re-walks the selected instance itself (`InstanceFinderViewModel.cs:63-73`). But that export then held 64 of Map_Churn's 16,390 pairs with an EMPTY status line: Instance Finder has no container-clipping disclosure, unlike Live Walker's `BuildContainerLimitWarning` (`LiveWalkerViewModel.cs:2129`). The already-ticked box is the `[A4-GAMEONLY-ADVICE]` symptom, but the main defect has the `[A3-CONTAINER-4096-ADVICE]` shape: both named levers leave the count unchanged in either state, so \"advise it only while it is off\" would not fix it. This refutes the parent row's reasoning (`[W5-INSTEXPORT-TRUNC]` and commit `af5944fa`), which read \"a lever this panel has\" as \"a lever that shrinks the export\". The wrong text is PINNED by `AuditL11HonestyTests.cs:272` (`Assert.Contains(\"Collapse Pointer Nodes\", …)`). **Safe fix:** derive the advice from the walk, not from a fixed string (the A3 approach). Name the Array Limit only when a walked Map/Set/Array came back as long as that limit allows, so lowering it really shrinks the export: arrays at min(Array Limit, 4,096), maps and sets at the Array Limit. The limit is re-applied live, so no re-select is needed. Otherwise name no toolbar lever, and point to Open in Live Walker → Copy CE Field for the part that is needed. Drop Collapse Pointer Nodes and the DropDown Limit in every case. State what the lever trades away (\"large containers then export only their first N elements\"), or disclose the clipping the way Live Walker does. Red tests: (1) a container-driven truncation names the Array Limit and neither of the other two; (2) the existing 61,000-IntProperty fixture (`AuditL11HonestyTests.cs:246-260`) still says TRUNCATED but does NOT name the Array Limit; (3) invert the `:272` pin. | `ui/UE5DumpUI/ViewModels/InstanceFinderViewModel.cs:855-857`; `ui/UE5DumpUI.Tests/AuditL11HonestyTests.cs:263-274` (the pinning test) |
| `[DEBUGCAM-QUEUED-OFF-NOESCALATE]` | MED | ✅ **FIXED 2026-10-27, option (c), the maintainer's choice** (red `1dd4d0f6` / green `1ff3be91`): a queued Force OFF says it did not complete and to press Force OFF again once the game responds (`DebugCameraText`, en.axaml `str.DbgCam.QueuedOff`; a queued ON keeps its text), and the CE [DISABLE] queued branch prints that ungated and raises, so CE keeps the record ticked (`TMemoryRecord.setActive` sets fActive only on success). (a) and (b) are not done. Live check owed: L83 step 6's queued-OFF text and the CE record's end state (`docs/fixpass-low-live-plan.md` § L83). **Raised by L83's run, 2026-09-23 (the effect measured on DumperTest 5.4 dev, both arms; the mechanism read from stock UE source, 4.18–5.8).** A Debug Camera OFF that times out on a stalled game thread (-5) does not turn the camera off when it finally runs. `UE5_SetDebugCamera` returns at `Frieren.cpp:1280` on any non-zero toggle result, before the escalation at `:1285-1290` (`DbgCam_SwapControllerBack`), and every completed OFF in L83 needed that escalation (green 16:46:52.357, 16:53:20.612, 16:55:55.757; red 16:59:34.660, 17:00:53.852). **Why the toggle cannot turn it off:** `UE5_SetDebugCamera` fires `ToggleDebugCamera` (`Frieren.cpp:1269-1275`) on the CheatManager that `DbgCam_ReadState` picked with `UE5_FindInstanceOfClass("CheatManager")` (`:1183`), the first non-CDO match. On DumperTest that is the ORIGINAL PlayerController's CheatManager (green `0x1D62A1FB1E0`, red `0x24E7462BA00`). The lookup returned it at 16:45:40.769, when the only DebugCameraController was the CDO (green `init-0.log:23-24`). After the first ON, the `via instance scan (CheatManager ref empty)` fallback never appears again, so its DebugCameraControllerRef is set. The 4th CheatManager that appears then (3 → 4) is the DCC's own: `APlayerController::PostInitializeComponents` → `AddCheats()` (UE 5.4 `PlayerController.cpp:1046`), forced for a DCC in non-Shipping builds (`DebugCameraController.cpp:462-468`), with the DCC as outer (`PlayerController.cpp:1123`). The class is stock `CheatManager` (`ToggleDebugCamera … (2 class level(s) searched)`). Stock `UCheatManager::ToggleDebugCamera` branches on the OUTER being a DCC (UE 4.18 `CheatManager.cpp:542-553`, 4.27 `:622-633`, 5.4/5.6/5.7 `:643-657` via `IsDebugCameraActive`), which is false for that CheatManager, so it calls `EnableDebugCamera`. That call does nothing once `UPlayer::SwitchController` (UE 5.4 `Player.cpp:160-170`; 4.18 `:142`, 4.27 `:150`, 5.6/5.7 `:163`) has set the original PC's `Player` to null. So on stock UE 4.18–5.7, wherever the lookup lands on the original PC's CheatManager, only the swap turns the camera OFF. ⚠ **UE 5.8 differs (source-read, not measured):** its toggle goes through `FDebugCameraManager`, which finds the original PC through the DCC's `OriginalControllerRef` when that PC's `Player` is null (`DebugCameraManager.cpp:128`, `:153`), and its `DisableDebugCamera` (`:79-96`) switches back. The header comment (`Frieren.cpp:1136-1146`) names only the "stripped DisableDebugCamera" case. **What the user sees:** the Console and Teleport say a queued Force Off "will run when the game thread is free" (`ConsoleViewModel.cs:805-806`, `TeleportViewModel.cs:1631-1632`), and it runs without effect. L83's UI arm: after the queued Force Off (enqueued 16:49:34.002) the game was refocused and ticked (screenshots 16:50:07 and 16:51:05, the debug camera HUD still up; `get_diagnostics` at 16:52:29 puts the last hook fire at about 16:51:45.4), and the camera was still ON (`already ON — no-op` at 16:51:46; `state 1` at 16:52:29). A CE Debug Camera record unticked while stalled ends unticked with the camera ON, and by default it does so SILENTLY: its `[DebugCamera] OFF queued -- the toggle will run when the game thread is free` is a `dbg()` (`DebugCameraScriptGenerator.cs:105-106`), shown only with `UE5_DEBUG` ≠ 0, which L83 set for the capture (`out\l42\l83_print.txt`). That is the record/camera mismatch `[W3-DEBUGCAM-QUEUED]` fixed for ON, left open for OFF. L83's CE arm: the untick `req=0 -> state=-5` (16:54:54.095); `get_debug_camera_state` at 16:55:32.663 read `state 1` with `game_thread_stalled: false` (a hook fire within 500 ms, after the enqueue), and `get_diagnostics` at 16:55:32.991 read `ms_since_last_fire` 5, `liveness responsive`: it had drained and the camera was still ON. (Both readings are pipe_client replies recovered verbatim from the session transcript into `out\l42\l83_pipe_replies_recovered.txt`; `pipe-0.log` logs only the requests. Stark's drain, `Stark.cpp:195-222`, logs only SEH failures, so each drain is inferred from a hook fire after the enqueue; every fire drains the whole queue unless nested under the DLL's own direct ProcessEvent call, `Stark.h:220-222`, and neither run logged one.) ⚠ **Implication for `[W3-DEBUGCAM-QUEUED]` (inferred, not measured):** by the same code, a second queued toggle on this CheatManager also runs `EnableDebugCamera` and does nothing. So on UE ≤5.7 two queued ONs leave the camera ON, rather than draining "ON then OFF" as the `[W3-DEBUGCAM-QUEUED]` finding says. The "a second toggle would undo the first" texts (`ConsoleViewModel.cs:806-807`, `TeleportViewModel.cs:1632-1633`, `DebugCameraScriptGenerator.cs:103-104`) hold only where the toggled CheatManager can disable. **Fix candidates (not decided):** (a) for OFF, toggle the CheatManager whose outer IS the DCC, so the stock `DisableDebugCamera` runs whenever the queued call drains. (b) Keep a pending-OFF flag and finish it (re-read, swap if still ON) only once the queued toggle is known to have DRAINED. Stark drops a timed-out request's future (`Stark.cpp:426-439`), so this needs a drain signal Stark does not publish today. ⚠ Swapping while the toggle is still queued is the fix the 2026-08-13 audit refuted: escalating on `-5` "is actively harmful because the request stays queued" (`docs/audit-2026-08-13-early-code-findings.md:2635-2638`). By the stock code above, the swap restores the original PC's `Player`, so the toggle that drains afterwards passes `EnableDebugCamera`'s guard (UE 5.4 `CheatManager.cpp:663`) and turns the camera back ON. (c) At minimum, stop promising "it will run" for a queued OFF, and make the CE untick say so and keep the record ticked while the camera is still ON. **Live check:** for (a) or (b), L83 steps 6 and 9 as written (`docs/fixpass-low-live-plan.md` § L83); for (c) alone, the queued-OFF text and the CE record's end state. | `dll/src/Frieren.cpp` (:1136-1146, :1181-1213, :1255-1294), `dll/src/Stark.cpp` (:195-222, :426-439), `ui/UE5DumpUI/Services/DebugCameraScriptGenerator.cs` (:101-106, the queued branch), `ui/UE5DumpUI/ViewModels/ConsoleViewModel.cs` (:805-807), `ui/UE5DumpUI/ViewModels/TeleportViewModel.cs` (:1631-1633) |
| `[WIKI-TIPS-B2]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: all seven reworded (the filters say ANDed; the timeout range and default are the slider's and the VM's; native Props is a heuristic; no GWorld gate is claimed; Clear names BP/Exec only; Category lists every category and the tie order). `WikiTooltipAccuracyTests` derives the timeout text from `ValueSearchPanel.axaml` + `ValueSearchViewModel` and the categories from `KeywordScoringTable.DisplayName` (red on the old text). ✅ **Live check CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, sha256 `cab59503ae5050a1`…; DumperTest Shipping for the two row buttons): **hovered and read word for word** -- (1) Property Search's result filter (ANDed, the five columns), (2) the Interesting Funcs and Interesting Props filters (ANDed), (3) Value Search's Max tooltip (`10–90s, default 25`, and the Timeout slider showed 25s), (6) Interesting Funcs' Clear (names Show All and BP/Exec only), (7) its Category (the tie order Stats > Inventory > Movement > Combat > Utility > Gameplay, and Other). **(4) the row Props and (5) the row Locate in GWorld were witnessed in the binary instead:** a hover on a per-row DataGrid button never opened its tooltip under computer-use (the row's Inst tooltip opened twice, then not again; every non-row control opened at once), so the two new texts were searched in `dist\UE5DumpUI.exe`: each occurs once (UTF-16), and the old *"show nothing"* / *"Disabled until GWorld is resolved"* occur 0 times. The binding that puts them on those buttons is what the source pins. **Raised by the Wiki re-translation check, batch 2, 2026-09-26 (confirmed against the source).** Seven tooltips describe behaviour the code does not have: (1) `str.Tip.PropertySearch.ResultFilter` and (2) `str.Tip.IF.Filter` / `str.Tip.IP.Filter` say *substring*, but all three filters are space = AND (`ObjectTreeFilter.MatchesAllTerms`); (3) `str.Tip.VS.MaxResults` gives the timeout as *10–60s, default 15* while the slider is 10–90 and `ValueSearchViewModel` defaults to 25; (4) `str.Tip.IF.Props` says native functions *show nothing*, but `FunctionPropsDialog` disassembles them (heuristic, with a Conf column) and shows nothing only when `UFunction::Func` is unresolved; (5) `str.Tip.IP.LocateGWorld` says *Disabled until GWorld is resolved*, a gate audit #5 AE10 removed on purpose; (6) `str.Tip.IF.ClearFilters` omits that Clear also turns off BP/Exec only (`CallableOnly`); (7) `str.Tip.IF.Category` omits the Gameplay category (opt-in, lowest tie priority) and Other. **Fix:** reword each; test what can be derived (the timeout range from the slider and the VM default, the categories from `KeywordScoringTable.DisplayName`). | `ui/UE5DumpUI/Resources/Strings/en.axaml` |
| `[GENCT-ONE-ROW]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: both refusals now read *"Select at least one row first (Ctrl/Shift+click adds more)."*; `GenerateCheatTableSelectionTests` pins both (red on the old text). Nothing to live-check beyond reading the status line. **Raised by the Wiki re-translation check, batch 2, 2026-09-26 (confirmed against the source).** Generate CT on Interesting Funcs and Interesting Props answers an empty selection with *"Select 2+ rows first"*, but the guard is `Count == 0` and one row produces a table. **Fix:** ask for at least one row. | `ui/UE5DumpUI/ViewModels/InterestingFunctionsViewModel.cs`, `ui/UE5DumpUI/ViewModels/InterestingPropertiesViewModel.cs` |
| `[SNAPSHOT-MANUAL-GATE]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: Estimate and Capture bind `CanManualCapture`; `SnapshotManualCaptureGateTests` pins both (red on `CanCapture`). ✅ **Live check PASSED 2026-09-26** on build 3566 (AOT `UE5DumpUI.exe` `2e641eb08d76`, DLL `ee31f4023b5d`), DumperTest 5.4 Shipping (pid 42752, UE504, 24,518 objects). Auto snapshot ON (FixedCount 2, 60 s, so nothing was evicted): the first capture ran (717 objects), and during the wait (*"Auto: next snapshot in 48s · captured 1"*) Estimate size and Capture Snapshot were both DISABLED; Auto OFF → both enabled again, and no second capture came 30 s later. Existing snapshots (R1, R2, C1, C2, …) untouched; one test snapshot added. Settings put back to KeepRecent / 10. **Raised by the Wiki re-translation check, batch 3, 2026-09-26 (confirmed against the source).** `SnapshotViewModel.CanManualCapture` (= `CanCapture && !AutoSnapshotEnabled`) exists so the MANUAL Capture and Estimate buttons are off while Auto Snapshot owns capturing, and the VM notifies it, but `SnapshotPanel.axaml` binds both buttons to `CanCapture`: the gate was never wired (the panel has never bound it; `git log -S`). So a manual capture can start between two auto ticks. **Fix:** bind the two buttons to `CanManualCapture`. A behaviour change: tell the Wiki session. | `ui/UE5DumpUI/Views/SnapshotPanel.axaml` |
| `[LW-BACK-SCROLL]` | ✅ **FIXED IN SOURCE 2026-09-27** (was MED) | **Raised by the maintainer, 2026-09-26; reproduced on build 3567** (DumperTest 5.4 Shipping, DumperTestActor_0: scrolled mid-list, top row `0x150 Role`, drilled `0x190 Children` `[]`, Back → the grid showed `0x148 NetDriverName` at the BOTTOM edge and `Children` was off screen). Back / Forward / a breadcrumb jump replayed the saved TOP row with `ScrollIntoView`, which from the top of a rebuilt grid lands a row on the BOTTOM edge, so the view never came back and the drilled row sat below it — since `7cc3d5e2` (build 2550). ✅ **FIXED IN SOURCE 2026-09-27**: the View scrolls to the end first, so the saved top row is ABOVE the viewport and returns as the first visible row (the exact view left), then makes sure the drilled row is on screen; the VM hands it that row (Back: the popped crumb; a jump: the target's child on the old spine; Forward: none, it goes deeper). Bookmark loads take the same exact-position restore. `LiveWalkerForwardNavTests` pin what the VM hands over; the View's scrolling has no headless test, so the live check is the proof. ✅ **Live check PASSED 2026-09-27 on build 3568** (AOT `UE5DumpUI.exe` `83e699018eda`, DLL `355af731e422`), DumperTest 5.4 Shipping (pid 78208, UE504, 24,518 objects), DumperTestActor_0: **Back** — top row `0x150 Role`, drilled `0x190 Children` `[]`, Back → the SAME view (`0x150 Role` first, `Children` at the same height, highlighted); **Back to the GWorld list** — `DumperTestActor` visible and highlighted, the list at the position it was left; **Forward** — back into DumperTestActor at `0x7E0 SpawnedHolders` … `0x980 Del_Unicast`, exactly as left; **a breadcrumb jump** two levels up (GWorld ⇐ DumperTestActor0 ⇐ DumperTestActor0) → `DumperTestActor` visible and highlighted; **a bookmark** saved at `0x7E0`, left via Start from GWorld, loaded → `0x7E0` first again. Not exercised: a bookmark whose rows are gone in a later session — the restore then falls back to the first selected row still present, or stays at the top (code-read). A test bookmark is left in DumperTest's slot 1. | `ui/UE5DumpUI/Views/LiveWalkerPanel.axaml.cs`, `ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs` |
| `[LW-EDIT-UNDER-REFRESH]` | ✅ **ANSWERED 2026-09-27** (was LOW) | ✅ **Measured again 2026-09-27 on build 3568 with typing that reaches the editor** (`send_key.py --post`, after a click INSIDE the opened editor — see below): typing `777` into `F32_Ticking` with Auto on held *paused (editing)*; pressing Refresh then COMMITTED the typed value first (`write_mem` 777 between the Refresh walk and the post-commit walk), exactly as focus loss does — the user's text, not a stale one. The retype case was real and is split out as `[LW-EDIT-RETYPE-DROP]`. The in-flight-tick race (a window of one walk) stays unreproduced; nothing else open. **The rig fault behind the first attempt:** after a computer-use double-click opens the editor, keyboard focus is NOT in the editor's TextBox — every key went to the DataGrid (text ignored, Enter = move to the next row) — so a click inside the box must come first; the box showed the typed number only because it equalled the value already there. **Raised by the maintainer's question, 2026-09-26: what happens when Auto Refresh fires while a Live Walker cell is being edited?** Answer, measured on build 3567 (DumperTestActor `F32_Ticking`, Auto 6 s): the editor sets the `IsEditing` latch, every tick is skipped and the label reads *sec · paused (editing)*; the value in the open editor did not move for 15 s. Pressing Refresh with the editor open closed the editor, wrote nothing (0 `write_mem`) and Auto resumed — a consistent state, not the "editor open, latch cleared, refresh under it" the code-read predicted. Still UNPROVEN, from a code + Avalonia decompile read (workflow `wf_0aacd03d-5f2`, skeptic-checked): a tick already in flight when the edit begins can land under the open editor (a window of one walk), its selection restore can make the DataGrid commit a half-typed value, a refresh can leave the box showing the game's value while Enter writes the earlier typed text, and re-typing exactly the displayed value may drop the last keystroke. ⚠ **Why unproven:** on this rig computer-use keyboard input never reaches the editor's binding — typed text was never committed (3 attempts, 0 `write_mem`), and Enter was taken by the DataGrid (the editor moved down a row) — and `send_key.py` now hands the foreground to the NVIDIA overlay, which then blocks computer-use. **Next:** the maintainer re-runs the typing cases with a real keyboard; fix only what reproduces. | `ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs`, `ui/UE5DumpUI/Views/LiveWalkerPanel.axaml.cs` |
| `[STRUCTCACHE-ENUM-UNCHECKED]` | ✅ **FIXED 2026-09-28, build 3595** — unit-proven; no fixture puts a non-enum pointer in the slot (was LOW; review `wf_63e981ac-5e4` (2026-09-27), S4) | ✅ **FIXED**: the three readers that keep a ByteProperty's Enum pointer — `GetCachedStructFields`, the array reader and `WalkInstance` — share one `IsUEnumObject` check (class `Enum` / `UserDefinedEnum`), so the struct-field cache now keeps the pointer only when it is a UEnum. Red first: `dll_core_test` STRUCTENUM (a struct with a ByteProperty whose Enum slot holds a NAMED non-enum object: cached before, 0 now; a real UEnum still cached). *Original row:* `GetCachedStructFields` stores a ByteProperty's enum pointer without the class check its `WalkInstance` twin applies, and the pointer is cached for the session and dereferenced later. Apply the same `Enum` / `UserDefinedEnum` check before caching. | `dll/src/Ubel.cpp` |
| `[ENUMSLOT-ANY-NAME]` | ✅ **FIXED 2026-09-28, build 3596; no-regression check PASSED on six fixtures** (was LOW + INFO; review of builds 3594–3595, pre-existing); follow-up build 3597; ✅ DataTable live check PASS 2026-09-28 (build 3597; red on 3595) | ✅ **FIXED**: `Ubel::ReadPropertyEnum(prop, typeName)` reads the slot the TYPE has (FByteProperty::Enum or FEnumProperty::Enum, one pointer apart) and returns the UEnum* only if `Ubel::IsUEnumObject` says it is one — now a class-chain test reaching `Enum`, like the struct and class checks, so a UEnum SUBCLASS passes. Every enum-slot reader goes through it: `WalkClassEx`'s field and container-inner enum names (which the SDK and USMAP exports write), the struct-field cache, the array reader, `WalkInstance`, the DataTable row reader and Aura's property-search preview. The DataTable reader also read a TEnumAsByte column's enum at FENUMPROP_ENUM — one pointer past the end of an FByteProperty — and now reads the type's own slot. Red first: `dll_core_test` ENUMSLOT (an EnumProperty, a ByteProperty and an array inner whose slot holds a NAMED Actor instance were named `Decoy`; the struct cache kept that EnumProperty pointer and dropped a ByteProperty's enum whose class is a UEnum subclass). CONTAINERENUM's fixture gave its UEnums no class and now gives them `Enum`. ⚠ The DataTable and Aura call sites are not covered by a unit test. ✅ **DataTable live check PASS 2026-09-28, build 3597:** `FDumperTestTableRow` got the TEnumAsByte column it lacked, `RowLane` (`TEnumAsByte<EDumperTestLane>`: `Lane_Left` / `Lane_Center` / `Lane_Right` = 11 / 33 / 22 by `Index` mod 3, never `Lane_None`), and DumperTest 5.4 was repackaged in all three configs, PDBs included. `tools/verify/enumslot_datatable.py` reads `Table_Small` (8 rows) and `Table_Big`'s first page (64 of 100) and checks each cell's byte and its `enum_name`. **Red, build 3595, Shipping, fresh inject:** 72 / 72 bytes right, 0 / 72 named (no `enum_name` at all). **Green, build 3597, Shipping, fresh inject:** 72 / 72 named right; Development the same as a second opinion. There the pool spells the `Index` column `index` (an FName keeps the casing registered first), so the rig keys columns case-insensitively. **No-regression check PASSED, build 3596** (`tools/verify/pool_walk_diff.py`, every class of every fixture, 3595 against 3596, fresh inject each): UE423_Flying 39,071 fields, UE427_3rdPerson 48,057, DumperTest51 56,387, DumperTest58 92,249, NEKOPALIVE 30,824, DQ XI S 178,445 — **0 changed**, enum names and MetaClass included. No fixture puts a named non-enum in the slot, so the rejection itself is proven by the unit test only. ✅ **Follow-up, build 3597 (review of build 3596, INFO — a regression of build 3595 on give-up sessions):** the kind checks walked the metaclass's SuperStruct chain even for the engine's own metaclasses, and a give-up session never measures USTRUCT_SUPER (its 0x40 default is wrong on 4.11–4.21), so every UserDefinedStruct, Blueprint class and UserDefinedEnum was dropped there where the name-only check kept them. The engine's metaclass names (`ScriptStruct` / `UserDefinedStruct`, `Aura::IsClassLikeMeta`, `Aura::IsListedEnumClass`) now pass first and the chain is walked only for any other subclass; red first: `dll_core_test` KINDNAMES (all three metaclasses with no SuperStruct). *Original finding:* `[STRUCTPROBE-ANY-NAME]` gave the struct and class slots a kind check, and the enum slots kept the old one: the enum-name readers took any printable name, the EnumProperty pointer readers kept any pointer, and `IsUEnumObject` matched the class names `Enum` / `UserDefinedEnum` exactly. | `dll/src/Ubel.cpp`, `dll/src/Aura.cpp` |
| `[LIVEFUNCS-CAP-ADVICE]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ⚠ **Superseded 2026-10-06** (`a1eab927`, `[EXTPR-539-540-2026-10-02]`): the fetch limit is now a slider (64 to 32768, default 512), and the warning offers a higher Fetch limit when the limit cut the page; the text quoted below is the 2026-09-26 state. ✅ **FIXED IN SOURCE 2026-09-26**: the warning now ends *"Only a shorter recording window brings it back; the filter narrows only the rows already fetched."* (still a C# literal, per `[VM-INLINE-STRINGS]`); `LiveFuncsCapAdviceTests` pins it (red on the old text). **Raised by the Wiki's ja-JP translation pass, 2026-09-26 (confirmed against the source).** Live Funcs' capped-fetch warning (diff mode) ends *"Narrow the window or use the filter before trusting the top rows."* The fetch keeps only the top `FetchLimit` (300) functions by count and the filter runs over those rows (`ApplyFilter` over `_allEntries`), so it cannot bring back a function below the cut; only a shorter recording window can. An existing VM literal: under `[VM-INLINE-STRINGS]` it stays in C#, only the wording is the defect. | `ui/UE5DumpUI/ViewModels/LiveFuncsViewModel.cs` |
| `[WIKI-REVIEW-TEXT]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: all seven. Tests extended: the AND-filter test now covers Live Walker's function filter and the Console filter; the gravity test bans `pre-5.4` / `5.4+` case-insensitively and reads `IDumpService.cs` too; the Live Walker test pins the whole-query floor with a behaviour case (`"a b"` is active); Batch Props must name `n/a`; the IP category tip is derived from `PropertyScoringTable.DisplayName`; the Add status must not mention Fly when none was sent (all red on the old text). **Raised by the adversarial review of the Wiki-check fixes, 2026-09-26** (workflow `wf_602420ac-a7a`: 3 area reviewers, one skeptic per finding; 9 of 13 findings skeptic-verified, the other 4 checked by hand). Text the fixes left wrong or half-fixed: (1) Add action records' status still says *movement/time/fly = on/off* when no Fly record was sent; (2) seven `pre-5.4` comments beside the UE5.3+ edits (MovementScriptGenerator, TeleportModels, TeleportViewModel ×4, IDumpService), which the B3 test missed because it looked only for `UE5.4+`; (3) `str.Tip.LiveWalker.FuncFilter` and `str.Tip.Con.Filter` still say *substring* though both AND their terms; (4) Live Walker's search tooltip puts the 2-character floor on each keyword, but `MarkSearchMatches` checks the whole query; (5) `str.Tip.IF.BatchProps` says native functions show 0 — the batch runs the same analysis as Props, and an unanalysed row shows `n/a`; (6) `str.Tip.IP.Category` omits Timing; (7) `Solide.h` still counts *five names* after `UInt8Property` left. | `ui/UE5DumpUI/Resources/Strings/en.axaml`, `ui/UE5DumpUI/ViewModels/TeleportViewModel.cs`, `dll/src/Solide.h` |
| `[WIKI-REVIEW-TESTS]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: the Add-actions tooltip is checked against the records `AddActionsToCeCommand` actually sends (a recording bridge, Experimental on), the .CT tooltip against the four builders `SaveCtAsync` uses; the timeout default comes from `new UiOptionsSettings().ValueSearch.ScanTimeoutSeconds`, and the VM initializer is pinned equal to it. Both were green before and after: they close a gap, not a defect in the text. **Raised by the adversarial review of the Wiki-check fixes, 2026-09-26** (workflow `wf_602420ac-a7a`: 3 area reviewers, one skeptic per finding; 9 of 13 findings skeptic-verified, the other 4 checked by hand). Two tests derive from a proxy: the Add-actions tooltip's counts come from the .CT builders, which `AddActionsToCeAsync` does not use (its lists are hand-written); and the timeout test reads the VM field initializer, while a fresh install's value comes from `ValueSearchUiOptions.ScanTimeoutSeconds`. **Fix:** count what the command actually sends; derive the default from the settings and pin the VM initializer to it. | `ui/UE5DumpUI.Tests/WikiTooltipAccuracyB3Tests.cs`, `ui/UE5DumpUI.Tests/WikiTooltipAccuracyTests.cs` |
| `[WIKI-REVIEW-GATES]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: INLINE now reads quoted `StringFormat` / `FallbackValue` / `TargetNullValue` inside bindings and a `MultiBinding`'s `StringFormat`, with placeholders stripped (the three formats allow-listed by exact text); the ratchet counts per assignment and skips `Res.Get("str.…")` keys; baseline re-taken at 558 in 22 files (red against the old one, `e6abb2c7`). **Raised by the adversarial review of the Wiki-check fixes, 2026-09-26** (workflow `wf_602420ac-a7a`: 3 area reviewers, one skeptic per finding; 9 of 13 findings skeptic-verified, the other 4 checked by hand). (1) `check_axaml_strings` INLINE skips every `{…}` value, so English inside a binding's `StringFormat` passes: three remain (`{0} matches`, `{0} shown`, `({0} held)`), and the claim that views hold no literal was false. Moving them needs `StringFormat={StaticResource …}`, which the repo has never used and only a live run can confirm, so (cost/benefit, as for `[VM-INLINE-STRINGS]`) they are ALLOW-LISTED by exact text and new ones fail; unit formats (`0x`, `v`, `s`, `B`) are not text. (2) `check_vm_status_literals` counted only `StatusText = "…` on one line: a ternary / switch / multi-line literal, or a sibling `*Status` property, passed. It now counts assignments to `StatusText` or any `…Status` property whose right-hand side holds a non-empty literal anywhere, and the baseline is re-taken. | `tools/check_axaml_strings.py`, `tools/check_vm_status_literals.py` |
| `[TP-CURSORHK-TIP]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: the tip now reads *"trying Ctrl+F8 down to Ctrl+F5, then Alt+F8 down to Alt+F5"*; `WikiTooltipAccuracyB3Tests.Cursor_hotkey_tip_spells_out_each_rung_of_the_ladder` takes each modifier's first and last combo from `WindowsGlobalHotkeyService` (red on the old text). **Raised by the Wiki re-translation check, final item, 2026-09-26 (confirmed against the source).** `str.Tip.TP.CursorHotkey` gives the fallback as *Ctrl+F8→F5, then Alt+F8→F5*, which reads like a key sequence (press Ctrl+F8, then F5). `WindowsGlobalHotkeyService`'s ladder is Ctrl+F8, F7, F6, F5, then Alt+F8 … Alt+F5. **Fix:** spell the range out; derive its ends from the ladder in a test. | `ui/UE5DumpUI/Resources/Strings/en.axaml` |
## ✅ UE4 — the UProperty path, finally exercised `[D4B-UE4-2026-09-09]`

`[D4B-DELEGATEPAD]` now gates five DLL readers plus the CE exporter on
`DelegatePadFromElementSize`, and it had only ever met UE 5.4 / 5.7 / 5.8. Two things about UE4
were untested, and CLAUDE.md names UE4 a **priority target**:

* ⭐ **`DynOff::bUseFProperty == false`** (UE < 4.25) — the walker reads `UProperty` objects out
  of GObjects instead of the `FField` chain and reports ElementSize from a different place.
  Nothing had ever asked what that path reports for a delegate, and the derivation **refuses**
  a size it does not recognise, which would blank the field.
* UE4 has **no access detector at all** — `TScriptDelegate` / `TMulticastScriptDelegate` gained
  their `TDelegateAccessHandlerBase` base in UE 5.3, and 4.15, 4.23 and 4.27 were each checked:
  none has it. ⚠ So a UE4 run tests **RECOGNITION, not the pad** — pad 0 in every UE4 build
  configuration. Do not read a pad-0 result here as evidence about the checked-build side.

### The fixture — `tools/ue-sample/ue4-delegate-fixture/`

A portable `ADelegatePadFixture` (`.h`/`.cpp` + `install.py`) rather than a port of DumperTest's
property zoo, which **cannot** be ported: `TOptional` UPROPERTY (`FOptionalProperty` post-dates
5.0), Utf8Str/AnsiStr (5.5) and much else do not exist in UE4. The four shapes the changed
readers actually handle do: a bound `MulticastInlineDelegateProperty`, a bound `DelegateProperty`,
a `TArray<multicast>` with **[1] bound and [0] empty** (the only way an element STRIDE is
observable), and the inherited sparse delegates.

⭐ **The survey needs only the CLASS.** A `UCLASS` in a game module is registered in GObjects at
module load, so `d4b_pad_survey.py` reads its ElementSizes without the actor ever being spawned.
Only the binding-read rig needs an instance.

### Result — UE 4.23 and 4.27, packaged Development, injected

| engine | config | `use_fproperty` | classes | delegate properties | pad | unrecognised |
|---|---|---|---|---|---|---|
| **4.23** `UE423_Flying` | Development | **false** — ⭐ the path under test | 600 | 264 | 0 | 0 |
| **4.23** | **Shipping** | **false** | 600 | **272** | 0 | 0 |
| **4.27** `UE427_3rdPerson` | Development | true | 600 | 235 | 0 | 0 |
| **4.27** | **Shipping** | true | 600 | **235** | 0 | 0 |

All four `validated: true`. Together with the UE5 runs that is **five engine versions across both
property systems** — 4.23 (UProperty), 4.27, 5.4, 5.7, 5.8 (FProperty) — and both build
configurations on 4.23, 4.27, 5.4 and 5.8.

### ⚠ Shipping was added because the first UE4 pass had the population backwards

The 4.23/4.27 runs were **Development only**, which is the wrong way round for this repo: every
real title measured here is a **Shipping** build, and Shipping additionally strips logging and
editor-only reflection. ⭐ On UE4 the PAD cannot differ — no access detector exists before UE 5.3
— so what the Shipping pass actually sanity-checks is the *other* axis: that a stripped build
still reports delegate ElementSizes the derivation recognises, and still carries the fixture at
all. It does, on both:

```
DelegatePadFixture present: True
  Multicast_Inline        ('MulticastInlineDelegateProperty', 16)
  Del_Unicast             ('DelegateProperty', 16)
  Arr_MulticastDelegates  ('ArrayProperty', 16)
```

⚠ **264 → 272 on 4.23 is not a discrepancy to explain away.** The survey walks the FIRST 600
classes `list_classes` offers, and which classes are loaded differs between configurations. It is
a different sample of the same population, not the same sample measured twice.

And the fixture's own rows, identical on both engines:

| property | type | ElementSize | implies |
|---|---|---|---|
| `Multicast_Inline` | `MulticastInlineDelegateProperty` | 16 | pad 0 |
| `Del_Unicast` | `DelegateProperty` | 16 | pad 0 |
| `Arr_MulticastDelegates` | `ArrayProperty` | 16 (TArray header) | — |
| 16 inherited `On*` | `MulticastSparseDelegateProperty` | 1 | `sizeof(FSparseDelegate)` ✓ |

So the derivation recognises everything UE4 reports, on the `UProperty` path, with 264 witnesses.

### ⛔ Three UE4 blockers, all measured, two still open

| engine | state |
|---|---|
| **4.23** | ✅ builds **and packages**, and surveyed. Needed VS2017 **and** write access to `UE_4.23`. ⚠ `--pin-compiler 14.16.27023`, NOT 14.29.30133 — 4.23's UBT maps toolset→VS version and rejects a VS2022 toolset outright. |
| **4.27** | ✅ builds, packages and surveyed, once `UE_4.27` was opened the same way. Its blocker was UAT writing its cook log to `<engine>\Engine\Programs\AutomationTool\Saved\Cook-*.txt`. ⚠ `uebp_LogFolder` does **not** redirect that — tried. |
| **4.15** / **4.18** | ⛔ **NOT a permission problem any more, and NOT a fixture problem — the wall is measured and it has no knob.** Both now compile 30-45 s of real work before dying in a SYSTEM header: `Windows Kits\10\include\10.0.26100.0\ucrt\wchar.h(316): error C3861: '_mm_loadu_si64'`. That breaks every `.cpp` in the module, mine included and mine last. See the ⛔ block below. |
| **4.11** | ⛔ needs VS2015-era support the maintainer ruled out of scope. ⚠ For the record, VS2015's `cl.exe` IS present (`Microsoft Visual Studio 14.0\VC\bin\amd64`), so the obstacle is not the compiler. |

⚠ 4.11 and 4.18 are installed but have **no C++ project**, so there is nothing to host a
`UPROPERTY` fixture. (The other projects under `D:\Unreal Projects` are Blueprint-only; these five
UE4 ones all have a `Source/` module — verified, not assumed.)

### ⛔ 4.15 AND 4.18 CANNOT BUILD HERE, AND THE REASON HAS NO OVERRIDE

Worth writing down in full, because "old engine, probably the compiler" is the wrong diagnosis and
would send the next session installing things.

`UE_4.15` and `UE_4.18` are now writable, `UE418_3rdPerson` was given a C++ module (it was
Blueprint-only, so it could not host a `UPROPERTY` at all), and the fixture installs. Both then
fail identically:

```
Windows Kits\10\include\10.0.26100.0\ucrt\wchar.h(316): error C3861: '_mm_loadu_si64'
```

`wchar.h` is a SYSTEM header pulled in by CoreMinimal, so this breaks every translation unit in
the module — the fixture is the last thing implicated, not the first. The 26100 UCRT uses an
intrinsic that neither VS2015 nor VS2017's final toolset (**14.16.27023**, all VS2017 ships)
defines.

⭐ **AND THERE IS NO SUPPORTED WAY TO POINT THEM AT AN OLDER SDK.** Measured, not assumed:

* Older SDKs **are** installed — 8.1, 10.0.10240, 19041, 22621.
* `--pin-compiler` is inert: 4.15's UBT cannot even parse the modern `BuildConfiguration.xml`
  (`XmlConfigLoader: Reading config XML failed`), and the toolset is not the discriminator anyway.
* Forcing **VS2015** with `-2015` changes the compiler and **not** the SDK — both engines fail
  with the identical line. So the compiler is not what selects it.
* `UEBuildWindows.cs` (4.18) exposes `WindowsPlatform.Compiler`, `StaticAnalyzer`,
  `bStrictConformanceMode` and `ObjSrcMapFile` as `[XmlConfigFile]` — and **no SDK version knob**.
* `VCEnvironment.FindWindowsSDKExtensionLatestVersion` simply enumerates the directories under
  `Windows Kits\10\include\` and keeps the **maximum**. Nothing filters it.

So the only lever is removing or hiding `10.0.26100.0` from that directory — which every UE5 build
on this machine depends on. ⛔ Not a trade worth making for a third data point in a regime 4.23
already covers.

⚠ `UE418_3rdPerson` keeps its new `Source/` module and its `.uproject` change (the maintainer's
call: *"改 .uproject 沒差, 那只是 sample"*). It is correct and will build the day the SDK situation
changes; `UE418_3rdPerson.uproject.pre-cpp.bak` is the exact undo.

### ⛔ AND THE MODULE-PCH RULE HAS TWO OPPOSITE HALVES

Two rules, opposite to each other, and **the engine version is the wrong discriminator** —
4.18 supports both and the template picks one:

* **module-wide PCH** (no `PCHUsage` in `Build.cs` — UE 4.15's template): every `.cpp` must include
  the MODULE header first, or UBT refuses with *"All source files in module X must include the
  same precompiled header first"*.
* **IWYU** (`PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs` — 4.18, 4.23 and 4.27's templates):
  the file's OWN header must be first — *"Expected DelegatePadFixture.h to be first header
  included."*

⚠ Prepending unconditionally fixed 4.15 and **broke 4.18**. `install.py` now reads `Build.cs`,
which is where the answer actually lives, and prepends only in the module-PCH case. The module's
name is per-project, which is why the STORED pair cannot carry the include and the INSTALLED copy
must.

### ⛔ AND A UE4 TRAP THAT READS AS A BROKEN TOOLCHAIN

Both 4.23 and 4.27 ship `Build\InstalledBuild.txt` but **not**
`Binaries\DotNET\AutomationToolLauncher.exe`. `RunUAT.bat` line 12 sets
`UATExecutable=AutomationToolLauncher.exe` and line 24 jumps straight to `:RunPrecompiled` on an
installed build — so it executes a file that is not there. cmd answers **ERRORLEVEL 9009** and
RunUAT prints only `BUILD FAILED`, 0.1 s in, naming nothing. The fallback that would fix it
(line 47, "if the launcher is missing use AutomationTool.exe") lives in the **non-installed**
branch and is therefore unreachable exactly where it is needed. `AutomationTool.exe` is present
and works (`-help`, exit 0); `repackage.py` now calls it directly when the launcher is the only
thing missing.

### ⬜ Open

* **4.15 / 4.18 stay blocked** on the Windows SDK, with no override — see the ⛔ block above. The
  4.18 scaffolding is done and waiting.
* **No UE4 READ test.** The survey covers the class table; `d4b_delegate_pad.py` needs a live
  instance and nothing spawns `ADelegatePadFixture`. `install.py --spawn-from` prints the
  two-line patch rather than applying it — a blind regex edit of someone else's project template
  is the wrong trade.
* **`walk_class` (singular) returned 0 fields for a class `walk_class_batch` walks fine** (76
  fields, same address). Noticed while verifying the fixture landed; not chased, and the survey
  uses the batch form.
  ✅ **Chased 2026-11-02** (`[LEAD-WALKCLASS-SINGULAR-ZERO]`, the census row has the numbers): not
  reproduced on either 4.23 build. The two replies nest their class differently (`class` against
  `classes[i]`), and reading the singular one as top-level `fields` gives exactly 0.

## ✅ D4b extended to a SECOND ENGINE VERSION `[D4B-PADSURVEY-2026-09-09]`

`DelegatePadFromElementSize` had only ever met UE 5.4, and it now gates five readers that run on
**every** title. Its refusal arm is the honest failure mode — but on a title whose delegate
ElementSize this repo has never seen, that refusal turns a working read into a blank. So the
question worth asking separately from "does it read correctly" is the narrower one:

> does the derivation recognise the sizes this engine actually reports?

`tools/verify/d4b_pad_survey.py` answers it with **no fixture at all** — it walks whatever
`list_classes` offers via `walk_class_batch` and reads `FProperty::ElementSize` off the class
field tables, so no instance and no bound delegate is needed. ⭐ **It runs on any injected
title**, which is what makes it the reusable screen for a real game.

| engine | configuration | classes | delegate properties | derived pad | unrecognised sizes |
|---|---|---|---|---|---|
| UE 5.4 | Development | — | read test, see `[D4B-DELEGATEPAD]` | **8** (`elem_size` 24) | 0 |
| UE 5.4 | Shipping | — | read test, see `[D4B-DELEGATEPAD]` | **0** (`elem_size` 16) | 0 |
| UE 5.8 | Development | 600 | 33 | **8** | 0 |
| UE 5.8 | Shipping | 600 | 33 | **0** | 0 |

Same 33 properties on both 5.8 flavours (`EmitterCameraLensEffectBase::OnParticleSpawn` and
friends), differing only by the 8 bytes. `MulticastSparseDelegateProperty` reports ElementSize
**1** on every one — `sizeof(FSparseDelegate)`, which is exactly why the sparse walker cannot use
this derivation and needs `LocateInvocationList`'s invariant-based one instead.

⭐ The rig fails on a **split verdict** as well as on an unknown size: the pad is a property of
the BUILD, not of the class, so two answers within one process would mean one of the two base
sizes (16 for the multicast container, `8 + SizeofFName()` for the standalone unicast) is wrong
for that engine. Neither engine produced one.

⚠ **What this does NOT show.** It reads the class field TABLE, so it says nothing about whether
bindings are read correctly — that is `d4b_delegate_pad.py`'s job and it needs DumperTest's
purpose-built bound delegates. The two rigs are complementary and neither subsumes the other.

### ✅ …and on a REAL title — Titan Quest II `[D4B-PADSURVEY-TQ2-2026-09-09]`

The row above listed "no real title has been surveyed" as its residual. Closed the same day.

**Titan Quest II** (Steam appid 1154030), launched with `steam.exe -applaunch`, engine confirmed
really up before anything was believed: **279,587 objects**. A menu is enough — the survey reads
the class field TABLE, so it needs no world, no pawn and no bound delegate.

> `600 classes walked · 46 delegate properties · all pad 0 · 0 unrecognised sizes`
> e.g. `SkeletalMeshComponent::OnConstraintBroken` / `OnPlasticDeformation` / `OnAnimInitialized`

So the readers changed by `[D4B-DELEGATEPAD]` meet nothing on a shipped title that the derivation
cannot name, on a class graph 460× the fixture's.

### ⛔ TWO THINGS THIS RUN CORRECTED OR LEFT OPEN — read before quoting it

* ⚠ **The case-preserving branch is STILL unexercised.** TQ2 was chosen *because*
  `Ubel.cpp:1735`'s comment names it as the "UE 5.7 + CasePreservingName" example, which would
  have driven the unicast base to `8 + 12 = 20`. It does **not**: `get_offsets` on this build
  reports `case_preserving: false`, so the base was 16 and that arm never ran. ⭐ The rig prints
  the flag it used rather than assuming — worth keeping, because a `.get(key, False)` over a key
  that does not exist would have *silently claimed* non-CPN, which is this sweep's own defect
  shape. The key exists and the answer is genuinely false. Either the Ubel comment is stale or it
  is about a different measurement; not chased. `Grimoire.h` already records that
  `bCasePreservingName` has **12 titles measured false** and no title measured true.
* ⛔ **EVERY deployed proxy on this machine was STALE — 10 titles**, and TQ2's was the reason
  `inject.py` refused: a proxy auto-loads at game start and OWNS THE PIPE, so an inject of the
  current DLL is a no-op and everything measured is the old binary. The injector's stale-module
  guard is what caught it.
  ✅ **ALL TEN REFRESHED 2026-09-09** to dist 3462 — EVERSPACE 2 / Avowed / DQ7R / EVERSPACE /
  Lushfoil / Manor Lords / OCTOPATH / Elliot / The Artisan of Glimmith / Titan Quest II. The report
  now reads `10 deployed proxy(ies), 0 stale`, and every replaced copy is in `out/proxy-backups/`
  with its size and SHA. A future row can boot any of the ten and be measuring current code —
  **but check anyway**: the next `dist` build makes all ten stale again by definition.
  ⚠ **Staleness is a SHA comparison, not a size one.** TQ2 was refreshed at 08:52 and read
  `*** STALE ***` again 25 minutes later at the *same* 2,921,472 bytes — the `-Mode Publish` in
  between rebuilt the proxies with a new build number embedded. A size check would have called it
  current, which is why `report()` hashes.

## ✅ D4b + D3b — the access-detector pad `[D4B-DELEGATEPAD-2026-09-09]`

Both rows filed on 2026-09-08 are **one defect**, and it is not a UE-version defect — it is a
**build-configuration** one, which is why nothing red had ever appeared.

UE 5.3 gave `TScriptDelegate` and `TMulticastScriptDelegate` a base class,
`TDelegateAccessHandlerBase<ThreadSafetyMode>` (`Delegates/DelegateAccessHandler.h`). With
`DO_CHECK` on — Debug, Development, DebugGame — that base holds one
`FMRSWRecursiveAccessDetector`, whose only data member is a `std::atomic<uint64>`, so **every
delegate payload starts 8 bytes late**. With `DO_CHECK` off (Test/Shipping) the base is the
empty `FNotThreadSafeNotCheckedDelegateMode` specialization and EBO applies. UE 4.27 has no
base class at all, so the constants checked against the DropIn 4.27.2 PDB were never wrong —
just narrow.

| | base | `InvocationList` | `sizeof(FMulticastScriptDelegate)` |
|---|---|---|---|
| Shipping / Test, and every UE ≤ 5.2 | 0 (EBO) | `+0x00` | 16 |
| Development / Debug / DebugGame, 5.3+ | 8 | **`+0x08`** | **24** |

### How it read, and the fingerprint to recognise it by

Raw bytes at the bound `OnActorHit`'s `FMulticastScriptDelegate`, DumperTest Development:

```
+0x00  0000000000000000   std::atomic<uint64> State   (the access detector)
+0x08  405CBFF5D5010000   Data = 0x1D5F5BF5C40
+0x10  01000000           Num  = 1        <- the subscriber, invisible at the old +0x08
+0x14  04000000           Max  = 4
```

At the old offsets that is `Data = 0`, `Num = 0xF5BF5C40` — **Num is the LOW HALF OF DATA**.
⭐ The DLL's own `WARN` had been printing it for a day (`implausible InvocationList
Num=322437056`); decoding `322437056` to `0x1337FFC0` and noticing it was half a heap pointer
is what cracked it. **Read the log before re-deriving the layout from source.**

### ⚠ Two types, one spelling — the trap that made this hard to reason about

A multicast's invocation-list **elements** are `TScriptDelegate<FNotThreadSafeNotCheckedDelegateMode>`,
whose base specialization is empty in *every* configuration, so they are **never** padded and
`8 + SizeofFName()` stays right. A **standalone** `FScriptDelegate` — what a `DelegateProperty`
stores — is `TScriptDelegate<FNotThreadSafeDelegateMode>` and **is** padded. Our comments call
both "FScriptDelegate". `Grimoire.h` now carries this as a ⚠; `Aura.cpp`'s
`ClassReferenceMeta` comment had it exactly backwards ("element layout matches the multicast
bindings list") and is corrected.

### What changed

`DynOff::kDelegateDetectorPad` + `DynOff::DelegatePadFromElementSize(elementSize, baseSize)` in
`Grimoire.h`. **Nothing is version-gated or configuration-gated.** Two derivations, each
authoritative where it is used:

* **Where an ElementSize is in hand** (3 sites in `Ubel.cpp`) — UE computes it as
  `sizeof(TCppType)` (`UnrealType.h`, `TProperty::SetElementSize`), so it already answers "how
  big is this in THIS build". `FDelegateProperty` is `TProperty<FScriptDelegate, FProperty>`;
  `FMulticastInlineDelegateProperty` is `TProperty_MulticastDelegate<FMulticastScriptDelegate>`.
  An unrecognised size is **refused**, not rounded to the nearer candidate.
* **Where there is none** (2 sparse sites in `Aura.cpp` — a `MulticastSparseDelegateProperty`'s
  ElementSize is `sizeof(FSparseDelegate) == 1` and says nothing) — `LocateInvocationList`
  derives it from the object's own invariants. ⭐ **This is a derivation, not a probe-and-hope**:
  reaching it means the delegate's FName was *found* in `FSparseDelegateStorage`, and UE erases
  that entry the instant the delegate empties (every remover in `SparseDelegate.cpp` calls
  `DelegateMap->Remove(DelegateName)` as soon as `IsBound()` reads false), so `Num >= 1` is
  **required**. Both misreadings fail on the first test: on a checked build the pad-0 candidate
  reads the zeroed detector as `Data` and dies on the null; on Shipping the pad-8 candidate
  reads `{Num,Max}` packed as a pointer and dies at the element-0 FName read.

Six call sites: `Ubel.cpp` ×3 (`MulticastInline`/`MulticastDelegate`, `DelegateProperty`,
`ReadMulticastDelegateArrayElements`), `Aura.cpp` ×3 (`WalkSparseDelegateBindings`,
`FindReferencesToUObject`'s sparse pass, `ClassReferenceMeta`'s `TArray<FScriptDelegate>`).

Two more repairs made in passing, both the sweep's own defect shape:

* `ReadMulticastDelegateArrayElements` took `int32_t /*elemSize*/` — an **ignored parameter**,
  overridden by a local `constexpr int32_t elemSize = 16`, while both callers were already
  passing the engine's authoritative answer.
* the `MulticastInlineDelegateProperty` handler dropped **both** `Macht::ReadSafe` returns, so a
  faulted read published the affirmative `(0 bindings)` — D3/D5 verbatim, in a reader the
  2026-09-08 sweep walked past.

`WalkSparseDelegateBindings` also stopped returning **silently** when the `TSharedPtr` yields
nothing; that state and a real layout failure shared one unlabelled bucket.

### ⭐ Verified on BOTH build configurations — `tools/verify/d4b_delegate_pad.py`

One configuration proves nothing about a configuration-dependent layout, so the same rig ran
against the same fixture source built twice:

| | `array_elem_size` → pad | `OnActorHit` (sparse) | `Multicast_Inline` | `Del_Unicast` | `Arr_MulticastDelegates` |
|---|---|---|---|---|---|
| **Development** | 24 → **8** | `(1 sparse binding) [DumperTestActor_0::D4_OnActorHitProbe]` | `(1 binding)` | resolved | `['(0 bindings)', '(1 binding)']` |
| **Shipping** | 16 → **0** | identical | identical | identical | identical |

Development is the repair; **Shipping is the negative control** — the side every real title is
built with, and the one that must not regress. Before the fix Development read
`(sparse, bound — invocation list unreadable)`.

### ⛔ The fixture could not falsify D3b until today, and that was the point of the gap

`Arr_MulticastDelegates` had **two empty elements**, so a 16-byte stride and a 24-byte stride
read the same zeros and printed the same `(0 bindings)`. `BeginPlay` now binds element **[1]**
and leaves **[0]** empty: a reader stuck on 16 reads [1] from inside [0] and reports both empty.
Also added, because neither reader had *any* host here: `Multicast_Inline` (the only non-array
`MulticastInlineDelegateProperty`) and `Del_Unicast` (the only `DelegateProperty` — the padded
standalone type). All three bound; an unbound one reads the same at either offset.

Unit tests: `Test_Delegate_AccessDetectorPad` and `Test_Aura_IsBoundInvocationListHeader` in
`dll_helpers_test`. Mutation-tested — reverting the refusal to a silent pad-0 and dropping the
`Num >= 1` requirement produced **exactly** the 5 predicted failures, no more and no fewer.

### ⛔ AND A TOOLING DEFECT FOUND ON THE WAY — `repackage.py --sync-mirror` built stale reflection

`--sync-mirror` used `shutil.copy2`, which **preserves the mirror file's mtime**. UHT decides
whether to re-run by comparing each header against `Intermediate/Build/.../UHT/Timestamp`, and
any earlier build in the same session has already pushed that forward. A file edited at 08:03,
synced after a build that ran at 08:09, is *older* than the Timestamp: UHT skips, regenerates
nothing, and UBT compiles against the **previous** reflection data.

⚠ It reports `BUILD SUCCESSFUL`. Two new `UPROPERTY`s and a `UFUNCTION` were packaged away, the
game booted normally, and the fields were simply **absent** from `walk_instance`; the only tell
was `DumperTestActor.generated.h` still carrying the previous day's mtime. Fixed by stamping
`os.utime(dst, None)` after each copy. ⚠ Also note `--sync-mirror` is **not** the default and
its "packaging would build the REAL project's source" warning is easy to lose in a tail-only
read of the log — which is how this was hit at all.

### ⬜ Still open, deliberately

* ✅ **FIXED 2026-11-02 — a delegate row's hex now holds the whole value** (the census row
  `[D4B-DELEGATEPAD-2026-09-09]` (element bytes) has the detail). ~~`Arr_MulticastDelegates`
  element [0]'s own detector bytes are never shown. The hex now covers the TArray header the
  reader interpreted, not the 8 bytes in front of it.~~
* **DebugGame is STALE** — only Development and Shipping were repackaged.
  `capture_package_identity.py` exits 1 and names it, which is the gate doing its job. DebugGame
  is a checked build, so it would exercise the same pad 8 as Development.
* **No non-DumperTest title has been re-measured.** Every one is Shipping (pad 0) and the
  Shipping column above is that path, but the claim "no regression on real titles" rests on the
  fixture, not on a re-run of a real game.
  ⭐ Now one command away — see `[D4B-PADSURVEY-2026-09-09]`.
* ✅ **`ConcurrentRescores_SettleOnTheNewestMode_NotTheLastToFinish` was load-flaky — INVESTIGATED
  and FIXED 2026-09-12** (`[TESTFLAKE-2026-09-12]`). First seen 2026-09-09 in a `-Target Test` run
  sharing the machine with `check_all.py`, then measured again 2026-09-12 at 1 failure in a 5204-test
  run and 1 of 3 class-isolated runs.
  - **The test raced the window it names, and always had.** `3ad4f524` parked its two siblings with
    `GatedEntryList` and said it had parked this one too; it had not. Firing both toggles straight
    after `ExecuteAsync` left FOUR landing zones — only one of which is the scenario the name
    describes — so `PendingRescore` could be null, the two `if (… != null)` drains could skip
    silently, and the single-slot `PendingToggleRescore` could orphan the first toggle's re-score,
    leaving it rebuilding `Results` while the assertion enumerated it.
  - **Not a product regression:** the OLD test passed 15/15 idle and 25/25 under deliberate CPU
    contention; what varied was which zone it landed in, not the VM's end state.
  - **Fixed by enforcing the interleaving**, not by retrying: a multi-pass `PhasedEntryList` parks
    the load's scoring, the load reconciliation's re-score and the untoggle's re-score, releases the
    NEWER request first and the OLDER one's scoring LAST, and pins both re-scores in flight at once
    (`Assert.False(rLoad.IsCompleted)`), with `Assert.NotNull` replacing both silent skips and the
    repo's bounded wait replacing the bare `await load`.
  - **Shown able to fail:** deleting `RescoreAsync`'s generation check makes it red in 50 ms with the
    original `Assert.DoesNotContain() Failure: Filter matched in collection` — deterministically now,
    where the pre-2026-09-12 version needed luck.
  - ⬜ **Lead, recorded rather than claimed:** `RescoreAsync`'s generation check (`:615`) is still not
    atomic with its publish (`:621-623` + `ApplyFilter`), and `ApplyFilter` rebuilds the shared
    `Results` collection unsynchronised. Avalonia's dispatcher serialises both in the shipped app, and
    no test seam can suspend a run between its guard and its publish — so this window is **not
    reproduced** and was NOT fixed here. It is a real check-then-act nonetheless.


- **✅ DONE + IN-GAME VERIFIED (builds 3363 + 3365) — proxy resolvers survive being called before
  our CRT exists, and no longer self-deadlock the loader** —
  OCTOPATH TRAVELER now starts with our `dxgi.dll` and the dumper attaches (2026-08-27, build 3366:
  `dxgi proxy: lazily forwarded 20/20`, pipe server up, UE 4.18, 406,060 objects). Full dossier:
  [audit-2026-08-26-dxgi-appcompat-crash.md](audit-2026-08-26-dxgi-appcompat-crash.md).
  ⚠ **It took two builds, and the reason is worth keeping.** 3363 fixed the crash (AppCompat shim
  calls `SetAppCompatStringPointer` before `_DllMainCRTStartup`; the resolver logged; logging
  allocated on a NULL `__acrt_heap`) — and the game then **hung**. 3365 fixed that: our own
  `LoadLibraryW` re-enters us **on the same thread** (loading the real dxgi raises
  `apphelp!SE_DllLoaded`, `AcGenral` resolves `dxgi.dll` back to US and calls our thunk again), and
  **SRWLOCK is non-recursive**, so the resolver's lock self-deadlocked and the loader lock was
  never released. That lock was audit #4 **B43**, which had removed it from the winmm twin and
  which §8.6 of that doc had recorded as *"deliberately out of scope"*. The deferral was wrong; the
  lesson is logged in [working-lessons.md §2.13](working-lessons.md).
  Rigs left behind: `tools/verify/proxy_precrt_gate.py` (maps with `DONT_RESOLVE_DLL_REFERENCES` so
  DllMain never runs, calls a thunk in a child process — pre-fix faults `0xC0000005` at the same
  RVA the minidumps name, fixed returns cleanly) and `tools/verify/hang_dump.py` (dumps and
  per-thread-triages a *hung* process; `minidump_triage.py` walks the FAULTING thread and a hang
  has none).
  ✅ **All four flavours now covered.** `version.dll` re-verified **in-game on DQ7R** (build 3366:
  `Loaded real version.dll`, UE 4.27, 190,395 objects) — and the marker landing *after*
  `pipe server started` is the direct evidence for the magic-static fix, since the first forwarded
  call came from a game thread and forwarded. `dinput8.dll` **has no host** — no modern UE title
  uses DirectInput8 — so its forward path is covered without a game by
  `proxy_precrt_gate.py --forward`, which does a normal `LoadLibraryW` (DllMain runs) and calls the
  export for real: dinput8 `DllCanUnloadNow` → `S_OK` where our stub answers `S_FALSE`. All four
  PASS; the verdict is the proxy's own log line, not the return value, because a dead forwarder
  answers a *documented failure value* that looks identical to success from outside.
  ⚠ **Genuinely still open:** `dinput8.dll` has never run inside a game, before or after this
  change, and the *pre-CRT* rig provably cannot discriminate pre/post fix for the two plain-C
  forwarder flavours (§9) — their pre-CRT gate is verified by construction only.
  *Parent: [audit-2026-08-26-dxgi-appcompat-crash.md](audit-2026-08-26-dxgi-appcompat-crash.md) §8/§9.*
- **✅ Multi-pipe Phase 1 — §9.6 item 5 REOPENED, REPRODUCED, FIXED and RE-VERIFIED 2026-09-07;
  the watch item was already closed** — `[MULTIPIPE-CANCEL-2026-09-07]`
  ⭐ **Read the body for the trail, not just this line.** Opened the day it was closed-by-mistake:
  the evidence on file described the *opposite* experiment. Measuring it reproduced a real defect
  (a foreign client's death truncated another connection's scan and answered `ok:true`), which is
  now fixed for pipe handlers (`bea9009c`), for Aura's parallel workers (`257878a3`), flagged when
  it does happen (`c4e270e9`), and **verified end-to-end on a real game with a true before/after**
  (`0ee59c97`). The two remaining sub-questions were *answered*, not deferred: `RunScan` must NOT
  bind to its requester (a scan is a shared product), and the CE partial fix is unsafe. What is
  genuinely still owed is listed below and is small.
  <!-- superseded header: "⛔ §9.6 item 5 REOPENED with a REPRODUCED DEFECT" -->
  Effort: **S** · Risk: low. The two-connection lane split shipped + in-game verified for §9.6 items
  1–5 (dev-log 2026-06-28).
  > ~~**✅ The lane-drop edge is now verified (Elliot 2026-07-23).** Closing the game mid-snapshot
  > dropped the bulk lane and the router did exactly what §9.7 specifies:
  > `Pipe lane dropped — tearing down both lanes for a clean reconnect` → `Pipe disconnected`, with the
  > in-flight snapshot faulting into H1's delete path rather than half-finishing. No wedge, no orphan.~~
  >
  > ### ⛔ THAT EVIDENCE DOES NOT MATCH THE ITEM — reopened 2026-09-07 `[MULTIPIPE-CANCEL-2026-09-07]`
  >
  > §9.6 item 5 asks for *"disconnect only ONE lane — **the other keeps working**; a bulk scan isn't
  > wrongly cancelled by an interactive disconnect (the §9.3.5 caveat)"*. The Elliot run closed the
  > whole **game** mid-snapshot, so **both** lanes died together and the router tore both down —
  > the opposite scenario. A whole-process death cannot show one lane surviving the other's drop,
  > and it never touched the cancellation clause at all.
  >
  > **The clause is not just untested, it is violated.** §9.3's mitigation never shipped —
  > `inFlightHeavy` appears nowhere in the tree. `Fern::MonitorLoop` (`Fern.cpp:861`) calls
  > `Tot::RequestPerCommand()` **unconditionally** for any broken in-flight connection, and
  > `Tot::g_perCommand` (`Tot.h:45`) is one process-wide atomic OR-ed into every `Tot::Requested()`.
  > The comment defends it with a **timing** argument — *"a fast light command finishes before a
  > 200ms peek catches it in-flight"* — that had never been measured.
  >
  > **Measured** by `tools/verify/multipipe_cancel_isolation.py`, DumperTest Development at 1 FPS,
  > build 3405, reproduced twice:
  >
  > | | |
  > |---|---|
  > | baseline `list_enums` | 720,793 bytes (5 samples, spread 0) |
  > | victim replies after a FOREIGN client's death | 5,264, of which **5,157 short** |
  > | truncated sizes | **77 / 78 / 79 bytes** |
  > | blast radius | 0.14 s → 0.71 s, then recovers |
  >
  > ⛔ **The severity is not the truncation — it is that all 5,157 truncated replies said
  > `ok: true`.** A caller gets 77 bytes where 720 KB was due, with a success status, and cannot
  > tell it from a complete answer. Bounded (~0.6 s, audit #5's `ReevaluatePerCommandCancel` clears
  > the latch) but silent. Reachable in normal use: `kMaxPipeInstances = 3` and the UI takes 2, so
  > any `tools/verify/*` rig dying mid-command hits the UI's scans.
  >
  > ⚠ **Why it stayed untested for months, and the trap in reproducing it.** No ordinary command on
  > this fixture occupies its connection for >200 ms (`list_enums` 0.09 s, `list_all_functions`
  > 0.15 s; `trigger_scan`/`rescan` are async), so the monitor essentially never catches one in
  > flight. The lever is `-DumperTestMaxFPS` + a game-thread `invoke_function`. ⭐ **2 FPS is not
  > enough even though the arithmetic says it is** — the invoke does take ~0.50 s there, over the
  > 200 ms poll, yet the run logged **zero** `client gone mid-command` lines because the kill was
  > seen by the doomed connection's own read/write path first and logged as an ordinary
  > `Client disconnected`. The window must span *several* polls. 1 FPS reproduces every time.
  > The rig therefore treats `observed == 0` as **INCONCLUSIVE**, never a pass — at 2 FPS it
  > produced a clean, plausible, entirely meaningless green.
  >
  > **Owed:** either make the cancel per-connection (what §9.3 actually specified), or — at minimum
  > — stop a cancelled scan from answering `ok: true`. Also `docs/multipipe-eval.md:247-248` still
  > lists this item as remaining, so that doc was right and todo.md was wrong.
  ~~Still open: (6) **watch-event delivery** to the interactive lane (System-tab / address watch still
  pushes correctly while the bulk lane is busy). Verify opportunistically.~~
  > ### ✅ (6) CLOSED 2026-09-06 `[MULTIPIPE-WATCH-2026-09-06]` — delivery is completely unaffected by a saturated bulk lane
  >
  > "Verify opportunistically" had meant *not at all* since 2026-06-28, so it was done deliberately:
  > `tools/verify/multipipe_watch.py`, DumperTest dev, build 3401. **No UI** — the UI's two lanes
  > are just two connections, and the DLL side is per-connection by construction
  > (`Fern::StartWatch`, Fern.cpp:6444, gives each watch its own thread writing
  > `WriteLine(*ptr->owner, …)`), so two raw pipe clients test the actual mechanism and let both
  > sides be counted instead of read off a panel.
  >
  > | watch | idle window (20 s) | busy window (20 s) |
  > |---|---|---|
  > | `TickCount` (the mover, 1 Hz) | **50 pushes** | **50 pushes** |
  > | `FrozenInt` (the control, never written) | 50 pushes | 50 pushes |
  >
  > **Delivery ratio busy/idle = 1.00.** The bulk lane completed **286** `list_all_functions`
  > calls inside that 20 s window, so it was genuinely saturated, not nominally busy.
  >
  > Controls both held: `TickCount` rose monotonically across the busy window (853 → 873, 50
  > samples, duplicates present because the watch pushes faster than 1 Hz), and `FrozenInt`
  > reported exactly **one** distinct value, `424242` — so the watch was reading the address we
  > think it was, and the mover really moved.
  >
  > ⚠ **A suspected cadence defect was measured and DISMISSED.** The counts above are ~2.5/sec
  > against a requested `interval_ms=250`, which looked wrong. Polling at 0.05 s instead of 0.2 s
  > returns **48 events in 12.0 s = 4.00/sec** with DLL-stamped gaps of **median 254 ms** (min 252,
  > max 301). The cadence is correct; the low number was the measuring instrument. The ratio above
  > is unaffected because the poll rate was identical in both windows.
  >
  > ⚠ **The rig's first version HUNG** on a raw blocking `read()` of the same handle it sends
  > requests on, before the busy window ever began — producing a 0-byte output that is
  > indistinguishable from "no events are being delivered", i.e. from the defect it exists to
  > detect. It now polls with a bounded request instead, and the docstring forbids reverting that.
  *Parent: multipipe-eval §9 (PR #396).*
  The build-1836 single-handle worker-pool was REVERTED (deadlocked on the synchronous pipe, §8.1).
  The sister repo `D:\Github\discrete` runs a proven alternative: the UI opens **two** client
  connections (interactive + bulk) to a `maxInstances≥2` server that serves **each connection on
  its own thread + own handle**. Each connection stays serial read→write on one handle (one thread)
  → **no same-handle deadlock, and NO overlapped-I/O rewrite needed** (each handle is touched by
  exactly one thread). Safe because the interactive lane never builds the Aura class caches and the
  bulk lane runs scans one-at-a-time (§9.1). DLL work = per-connection refactor of Fern (thread-per-
  connection accept, per-connection write-mutex / in-flight / watch-event routing, monitor + session
  cleanup keyed per-connection — §9.3); UI work = a 2nd `PipeClient` + a `BulkCommands` router like
  discrete's `BackendAdapter` (§9.4). Lane table = §6. **MUST pass the §9.6 in-game checklist before
  shipping.** Open decisions in §9.7 (maxInstances count; session-drop policy; cancellation scope).
  Snapshot SPEED is a SEPARATE issue (§9.5): UI-side single-threaded multi-MB chunk parse (~2.4s/chunk)
  → streaming `Utf8JsonReader`/smaller chunks. *Parent: reverted Phase 1 build 1836 (dev-log 2026-06-28).*
- **✅ CLOSED 2026-09-07 — BOTH horns are dead, and the second one had leaked into shipping source** —
  ⛔ Horn 1, the engineering (thin-shim + renamed `dxgi_orig.dll` + 2-file deploy): **never built and
  no longer needed.** The defect was closed a different way — builds 3363 + 3365 (the AppCompat
  pre-CRT crash, then the SRWLOCK self-deadlock from our own re-entrant `LoadLibraryW`) — and
  verified in-game on the exact witness title: Octopath, 2026-08-27 build 3366,
  `dxgi proxy: lazily forwarded 20/20 exports`, pipe server up, **406,060 objects** (a count
  independently re-measured on that title 2026-09-07). `thin-shim` / `dxgi_orig` exist nowhere in the
  tree. The Proxy Deploy 2-file deploy/undeploy/redundancy work was contingent on this path, so it
  dies with it.
  ⛔ Horn 2, *"or leave dxgi as late-load games only"*: **that restriction was still in force in
  SHIPPING C# SOURCE**, stated as present-tense fact, three days out of date and never revisited —
  `ProxyImportAnalyzer.cs` ("it instant-exits under the dxgi proxy", last touched 2026-08-23) and
  `ProxyDeployViewModel.cs` ("Octopath Traveler instant-exits with the dxgi proxy … Pick dxgi only
  for EXEs importing neither version nor dinput8", last touched 2026-08-24). Both now corrected: the
  restriction is lifted, Octopath is a dxgi **witness** rather than a counter-example, and dxgi
  remaining a non-default is recorded as a timing *preference* (version.dll activates at ordinary
  runtime) rather than a capability limit.
  ⚠ The pre-CRT WARN still appears under dxgi and is **expected** — it is the shim engine's
  fingerprint, not a failure. Say so wherever it is reported.
  *Superseded row kept below for the diagnosis trail.*
- ~~**dxgi proxy early-load fragility — harden (thin-shim + renamed real-dxgi copy), or leave dxgi as "late-load games only"**~~ —
  Effort: **M-L** · Risk: med (loader-time code + deploy flow). **Deferred by owner (2026-06-19); the UI default is back to version.dll.** ⚠ **CORRECTION 2026-08-18: Octopath does NOT use version.dll — that proxy never loads there. It needs `winmm.dll`** (verified end-to-end, `[OCTOPATH-G2T3-2026-08-18]`), so this item's premise that Octopath is served by version.dll in the meantime was wrong. The dxgi proxy instant-exits on games that call dxgi **extremely early — under the loader lock, before our CRT is initialised** (Octopath Traveler: debugger-confirmed across 3 distinct crash dumps — execute-0 / `__tzset` uninit CRT lock / `RtlAllocateHeap` null heap; see dev-log 2026-06-19). Two genuine early-load fixes shipped + kept (`Sein::GetTimestamp`→Win32 `GetLocalTime`; dxgi lazy self-resolving thunks), but they do NOT make Octopath's dxgi work — the **root blocker** is that `LoadLibraryW(real same-named System32\dxgi.dll)` returns NULL under the early loader lock. **version.dll dodges it all by being called at normal runtime, not under early loader lock.** Robust fix = **thin-shim split (like RE-UE4SS):** `dxgi.dll` becomes a tiny CRT-free forwarder that (a) loads the real dxgi via a **renamed copy** (`dxgi_orig.dll`) to dodge the same-base-name-under-lock failure, and (b) `LoadLibrary("UE5Dumper.dll")` to run the heavy dumper as a **separate, normally-named, late-loaded** DLL. Deploy becomes **2 files** (`dxgi.dll` + `UE5Dumper.dll`) → the Proxy Deploy panel's deploy/undeploy/redundancy/Update-All must copy/remove both. NOTE: `/MD` (dynamic VCRuntime/UCRT) alone is only a **partial** fix — it removes the CRT-init crashes (Octopath already loads the shared UCRT early) but NOT the loader-lock same-name `LoadLibrary` blocker (that resurfaces as execute-0). version.dll/dinput8.dll don't need any of this (they load late). *Parent: dxgi proxy build 1172; early-load diagnosis + 2 fixes build 1351 (dev-log 2026-06-19).*
- **✅ DONE 2026-09-07 (`11748702`) — the "RESOLVED" verdict was right for containers and WRONG for
  static C-arrays** — Guess? was inventing a phantom row over every element but the first of a
  `UPROPERTY Type Foo[N]`, because the gap pass built occupancy from the RENDERED field size while a
  static array renders as ONE element (`WalkInstance` never expands `ArrayDim`). Measured on the
  fixture's `int32 FixedArr[8]`: **7 fake rows before, 0 after**, with 34 legitimate guessed rows
  still emitted elsewhere and none overlapping any of the 152 reflected fields.
  ⚠ **Why the original verdict survived review**: its evidence was a TArray + TMap, and for a
  *dynamic* container `ElementSize` IS the whole inline footprint, so the defect is structurally
  invisible there. Correct for the case examined, wrong for the case not examined.
  ⛔ **And a comment asserted it was fine** — when `ArrayDim` was added, the site gained "so its
  output is unchanged by the new ArrayDim field". It was not unchanged, it was wrong, and that
  sentence is why nobody looked again. The fix was a *deletion*: `Ubel::ComputeClassHoles` already
  had the right formula for the Native-C path, so the duplicate local loop is gone.
  ✅ The bullet's one named deliverable is also done: `docs/tips.md` now has a **"Guess?"** section
  covering both shapes (container internals and static arrays) plus what a guessed row is actually
  worth. Guess? had no user-facing documentation at all beyond one tooltip.
  *Superseded row kept below for the reasoning trail.*
- ~~**Guess? "missing" mid-object data — RESOLVED (working as designed; diagnostic kept).**~~ The
  `WALK:guess` diagnostic (build 1364+, `Ubel.cpp` `WalkInstance` fillGaps block, one line per
  Guess? walk, opt-in-gated) confirmed it **live on Elliot `LSGameWork`**: `0x170=16(ArrayProperty)`
  covers `0x170–0x180` and `0x180=80(MapProperty)` covers `0x180–0x1D0` exactly — the region the user
  saw "missing" is the inline allocator bytes of a TArray + TMap, fully owned by reflected container
  properties. The `GAPS:` list has nothing in `0x170–0x1D0` (only small padding/bitfield holes like
  `[0x3,0x8)`, `[0xA04,0xA3C)`). So `Guess?` correctly emits no raw rows there — CE dissect just
  flattens the container internals; our walker shows them as expandable Array/Map rows. **No code
  change.** The diagnostic line is kept as the standing answer to future "why doesn't Guess? show
  region X" questions (gated on `Guess?` being on). Optional future nicety: a `docs/tips.md` note that
  container internals aren't decomposed into guessed rows. *Parent: Guess-What leading-gap fix (builds
  1330-1333) + diagnostic (build 1364, this session); confirmed live 2026-06-19.*
- **✅ Native-C Value Scan — P0–P3 SHIPPED and FULLY VERIFIED (SPC arm closed 2026-09-07, `2b8aad04`)** —
  The 2026-09-06 run closed the Class Pivot half and recorded two honest limits; **both are now
  resolved**, and neither needed a game — that run's capture is still on disk
  (`snapshots.6A9C1C8410F23000.db`).
  (1) **SPC Query arm.** Replaying the product's Strict join key over the real pair: **all 8,556**
  `<raw@0x..>` rows join, **none** with a vacuous `prop_offset`, **8** changed across the 77 s gap.
  (2) **"DumperTestActor's own raw rows did not appear in the changed list — not chased."** They do
  — four of them, including `<raw@0x918>` **4684 → 5829**, and 5829 is the exact pivot group key
  that same run recorded. The absence was an artifact of the *Compare snapshots* view, not the data.
  ⚠ Pinned by two tests rather than left as a one-off replay; the second one exists because a
  `<raw@0xNN>` name already encodes its offset, so a broken offset term would be **invisible on
  exactly the rows P3 is about**.
  *Superseded row kept below for the trail.*
- ~~**Native-C Value Scan — P0–P3 ALL SHIPPED on dev; only in-game verify of P3 remains**~~ —
  Effort: **0** (verify only) · Risk: low. Full design + status in
  [native-c-value-scan-spec.md](native-c-value-scan-spec.md). Opt-in raw/unmanaged
  (non-`UPROPERTY`) scan for native HP/MP via "Guess What" (`Ubel::GuessGapTypes`), across
  Value Search + Group Scan + Snapshot→SPC→Pivot. **DONE + in-game VERIFIED:** P1 single
  (Octopath), P2 group (FF7 Rebirth). **P3 DONE (build+tests+AOT green):**
  `CaptureSnapshotChunk(captureNativeC)` → `AppendRawHoleFields` (GuessGapTypes →
  `NormalizeGuessedTypeToProperty` → drop Pointer/Padding → `<raw@0xNN>` fields,
  numericScope-filtered, ≤256/obj); pipe `native_c` on `snapshot_chunk`; C#
  `SnapshotViewModel.IncludeNativeFields` toggle + intro string. SPC Query + Class Pivot
  consume raw rows with ZERO code changes (key on prop_name=offset + canonical declared_type;
  existing `fields` schema, no migration). ~~**REMAINING: in-game verify P3** — BLOCKED on the
  snapshot-perf item below~~ ✅ **P3 VERIFIED 2026-09-06 `[NATIVEC-P3-2026-09-06]`** — the block
  dissolved rather than being cleared: the row said *"Verify on a smaller / faster game"*, and
  **DumperTest is that game**. The FF7-Rebirth perf item was never a prerequisite.

  > ### ✅ P3 CLOSED 2026-09-06 `[NATIVEC-P3-2026-09-06]` — both halves, on DumperTest dev / build 3401
  >
  > AOT `dist\UE5DumpUI.exe` 54.7 MB, `UE504 (25,215 objects)`. Scope `NumericNoByte` with
  > **Native-C (raw) ticked**. ⭐ The toggle's effect is visible before anything else:
  > **652 objects / 12,327 fields → 1,066 objects / 20,883 fields**.
  >
  > A capture pair 77 s apart (20:51:15 → 20:52:32), then *Compare snapshots (diff)*:
  >
  > | field | old | new | |
  > |---|---|---|---|
  > | **`<raw@0x180>`** (BP_ThirdPersonCharacter) | 312.3358 | **388.67** | ⭐ a raw hole, tracked across the pair |
  > | **`<raw@0x4C>`** (CR_Mannequin_BasicFoo) | 312.277 | 388.627 | |
  > | `TickCount` | 312 | 388 | +76 over 77 s — the 1 Hz control |
  > | `F64_Ticking` | 20078.125 | 20097.125 | +19.0 vs 0.25/s × 77 = 19.25 |
  > | `Health.CurrentValue` | 85 | 9 | falls 1/s and wraps, as documented |
  >
  > The reflected controls all agree with the 77 s gap, which is what makes the raw deltas
  > readable rather than merely present.
  >
  > **Class Pivot decodes it, and NOT as hex.** On the Native-C snapshot, `<raw@0x7F8>`,
  > `<raw@0x918>`, `<raw@0x91C>`, `<raw@0x920>` are all selectable pivot **keys**, and pivoting
  > `DumperTestActor` on `<raw@0x918>` gives **`2 groups from 2 instances`** with group keys
  > **`5829`** and `(missing)` — a decimal integer. The grid also renders raw rows with their
  > guessed type resolved (`<raw@0x17E>` → `Int16Property`, `<raw@0x254>` → `IntProperty`).
  >
  > ⚠ **Scope precision, because the row's own note is easy to over-read:** `AppendRawHoleFields`
  > returns immediately unless the numeric scope is a **meta** type (`Aura.cpp:9481`,
  > `Radar::MultiNumericMembers` → only `NumericNoByte` and `NumericAll` expand). The **default
  > `NumericNoByte` already qualifies**; what would capture nothing is narrowing the scope to a
  > single concrete type such as `Int32`.
  >
  > ⚠ **Two honest limits.** (1) The diff used was the Snapshot panel's *Compare snapshots*, not
  > the SPC Query tab — same corpus and same raw rows, but if the row means SPC Query specifically
  > that arm is still owed. (2) DumperTestActor's own raw rows did **not** appear in the *changed*
  > list even though its raw fields are captured and pivotable; the changed raw rows came from the
  > two Blueprint actors. Not chased — it is consistent with those particular holes being static,
  > but it was not proven, and it is the obvious next question.
  *Parent: P0–P3 shipped on dev (this session); builds on value_search_caveats, the `Orden`
  seam (group-value-scan-spec §3.1), and the "Guess What" build (commit 75ea723).*
- **✅ DONE 2026-09-07 (`5d1a6bfe`) — it was not "benign", and neither proposed fix was right** —
  The write at `Ubel.cpp` WalkInstance was a **third** writer of the `sizeof(FProperty)` family,
  assigning `FSTRUCTPROP_STRUCT` directly and so **splitting the family** — the exact failure
  audit #5 G12 introduced `ApplyPropertyFamily` to prevent, still reachable by the one writer G12
  did not count (its own note says "Both writers now go through here"). Silent and half-right:
  struct reads stay correct while TArray element descriptors and every enum name read 8 bytes off.
  ⛔ **Both fixes this row proposed were wrong.** "Drop the redundant write" — it is not redundant,
  it probes `{0,±4,±8,±0x10}` where `CorrectSubclassOffsets` probes `{0,±4,±8,±0xC}`, so it is the
  only path that can land a ±0x10 layout. "Make the offsets `std::atomic<int>`" — fixes the
  technical race and leaves the actual bug, since a lone atomic store still splits the family.
  Routing it through the helper under the existing `s_calibrationMutex` fixes both.
  ⭐ Now gated: `tools/check_property_family.py` (16th gate), proven to fail on the reintroduced
  defect. A prose invariant plus a hand-counted writer list is what failed here twice.
  *Superseded row kept below for its reasoning trail.*
- ~~**DynOff calibrated offsets are non-atomic — tighten the second writer (low-risk hardening)**~~ —
  Effort: **S** · Risk: low. The race audit of the parallel snapshot flagged a PRE-EXISTING
  technical data race the parallel readers widen: `DynOff::FSTRUCTPROP_STRUCT` (and the sibling
  calibrated `DynOff::` ints) are non-atomic. `Ubel::CorrectSubclassOffsets` serializes its writes
  (`s_calibrationMutex` + acquire/release `s_checked`), but there's a SECOND unguarded writer at
  `Ubel.cpp:~4288` (`DynOff::FSTRUCTPROP_STRUCT = tryOffset;` inside `WalkInstance`), and the
  snapshot/WalkClassEx-enrichment readers aren't gated by `s_checked`. Benign in practice
  (idempotent convergent writes + aligned-int load/store atomicity on x64), so NOT a crash risk,
  but technically UB. Lowest-risk fix: drop the redundant `~4288` write (verify `CorrectSubclassOffsets`
  already covers that calibration first — don't regress StructProperty struct-name resolution), or
  make the calibrated offsets `std::atomic<int>` with relaxed loads. *Parent: parallel-snapshot race audit, this session.*
- **✅ CLOSED 2026-09-07 (`0a7ac3fb`) — the code half shipped in build 2358; the IN-GAME re-check it
  owed is now done** — `[MHPOISON-STARVE-2026-09-07]`
  The row's own acceptance test ran for the first time, against a deliberately starved trampoline
  window (`-DumperTestStarveVM`). It had never been exercised: the only prior attempt is recorded in
  this bullet as "Not reproduced on the build-2361 run" — the hook installed first try, so nothing
  ran.
  ```
  13:52:05.862  MH_CreateHook failed: MH_ERROR_MEMORY_ALLOC
                first-time init complete — offset=616, hook_active=0
                hook install failed (attempt 1/8) … — will retry
                game-thread hook NOT active … Logged once per transition
  13:52:10.893  attempt 2/8      ← 5.03 s apart: the configured cooldown
  …             attempts 3/8 … 6/8
  13:52:36.118  hook RECOVERED on attempt 7 — dispatch available again
  13:52:36.119  hook is ACTIVE again — 61 invoke(s) took the fallback
  ```
  **(a)** six retries, not one → the permanent latch is gone. **(b)** ONE fallback WARN for 61
  fallback invokes → per-invoke logging gone; **nine** WARN lines across two entire runs, against a
  historical **552 unsafe-call lines in 19 seconds**. **(c)** See-through **refused** while the hook
  was down — `seethrough_set` returned `active:false` with `hook_active:false` in the same reply, so
  the UI can say why, instead of hammering the unsafe path. **(d)** recovery observed, which a latch
  could never reach.
  ⛔ **The fixture that made this possible was itself broken and looked fine** — `-DumperTestStarveVM`
  reserved 1 MB at a time stepping 1 MB, and `VirtualAlloc(MEM_RESERVE)` fails for the *whole*
  request on any overlap, so 272 of 4,096 windows failed and left ~960 KB free apiece. It reported
  "reserved 3825 block(s)" (93%, reads as working) while MinHook installed on the first attempt.
  Now it walks the window with `VirtualQuery` and reserves each free run exactly: **2 blocks instead
  of 3,824**, and the count going *down* is the fix.
  *Superseded row kept below for the diagnosis trail.*
- ~~**NEW (Elliot 2026-07-23) — a transient `MH_CreateHook` failure permanently poisons the session
  into the "unsafe direct call" path**~~ — Effort: **S-M** · Risk: **med** (touches the hook path, the
  most crash-prone code in the DLL). **Observed once, on the run right after a session where the same
  hook installed fine at the same address:**
  > `[ERROR] GameThreadDispatch: MH_CreateHook failed: MH_ERROR_MEMORY_ALLOC`
  > `[WARN]  GameThreadDispatch: hook install failed, invoke will use direct call (unsafe)`
  > `ProcessEvent: first-time init complete — offset=608, hook_active=0`

  `MH_ERROR_MEMORY_ALLOC` means MinHook could not place a trampoline within reach of the target, which
  depends on the process's VM layout at that instant — i.e. it is **intermittent by nature**
  (22:24 install at `0x1415968E0` succeeded; 22:43 the same address failed). Two problems follow:

  1. **It is latched forever.** `TryInstallGameThreadHook` sets `static bool s_hookAttempted = true`
     **before** attempting and never clears it on failure, and `EnsureProcessEventReady` wraps the
     whole thing in `std::call_once`. So one unlucky allocation means *every* invoke for the rest of
     the process life takes the fallback — even when the user re-enables the feature minutes later,
     when the VM layout may well have room again.
  2. **The fallback is the historically crash-prone path**, and a WORKER-driven feature hammers it:
     See-Through logged **552** × `UE5_CallProcessEvent: hook not active, using direct call (unsafe)`
     in 19 seconds (~10 ProcessEvent calls/second from a non-game thread). It happened to survive
     here, but a one-shot user invoke and a 10 Hz re-assert worker are very different exposures.

  **✅ FIXED (build 2358) — (a)+(b)+(c) all built, with the UI reflecting failure AND recovery:**
  - **(a) Retry instead of latch.** One install path (`TryInstallGameThreadHook`), no permanent
    `s_hookAttempted`: it returns early when the hook is already up, otherwise retries up to 8 times
    with a 5 s cooldown. Cheap enough to sit on the lazy invoke path (a 10 Hz worker adds at most one
    attempt per cooldown) and bounded so a genuinely unhookable game stops trying. A user-initiated
    enable calls it with `force`, skipping cooldown and cap. Recovery logs
    `hook RECOVERED on attempt N`.
  - **(b) One line per transition.** `ReportHookState` logs the fallback once when the hook goes
    down and once when it comes back, carrying the count of invokes that took the fallback meanwhile.
    The per-invoke `direct call inst=…` / `direct call success` INFO pair is gone (the exception path
    still logs unconditionally — that IS per-call news).
  - **(c) Worker invokes refuse the unsafe path.** `Tot::IsBackgroundWorker()` (the thread-local the
    M4 fix already set on every re-assert worker) gates it: with the hook down, a worker invoke
    returns **-8** instead of calling ProcessEvent off the game thread. `Schlacht::SetEnabled(true)`
    forces one hook attempt and, if it still isn't up, declines with **`STR_ERR_NO_HOOK` (-5)**
    without starting a worker that could only tick uselessly.
  - **UI.** `seethrough_set`/`get_state` now carry `hook_active`; the See-through card shows
    "Unavailable" + *"Game-thread hook unavailable … press Apply again to retry"* on a refusal, and
    a later Refresh CLEARS it once the hook recovers. Gated on the refusal CODE, not on `hook_active`
    alone — the hook installs lazily, so "not installed yet" is the normal state of a fresh session
    and must not read as a failure. Three tests pin exactly that (refusal / recovery / lazy).

  **Re-check in-game:** the failure is intermittent, so it may not reproduce. What to look for if it
  does: the log should show at most 8 install attempts (not one), a single fallback WARN instead of
  hundreds, and See-through should refuse with a visible message rather than silently doing nothing.
  > **Not reproduced on the build-2361 run (2026-07-24)** — the hook installed first try at the same
  > address (`0x1415968E0`) that failed on 07-23, which is consistent with "VM-layout accident, not a
  > property of the game". Zero fallback invokes, zero retries needed. Worth banking from the same run:
  > the post-install validator reported **`hook fired 10238 times in 1500ms`**, i.e. the pattern-based
  > vtable detection (`vtable+0x260`) landed on the RIGHT slot on Elliot — the failure mode recorded in
  > `feedback-pe-vtable-wrong` for ES2 / Geri.
  *Parent: Stark::InstallHook / Frieren::TryInstallGameThreadHook; log review 2026-07-23.*
- **Locate in GWorld — streaming / World-Partition actors — the `ok_via_level` recovery FIRES live
  (Titan Quest II); the drill from the recovered actor to its HP ✅ closed 2026-11-20 on Elliot** — Effort: **0**
  (verify only) · Risk: low.
  ✅ **The drill to HP through the recovery CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` (the maintainer cleared
  loading a save; The Adventures of Elliot through its dxgi proxy, refreshed to 3776, `trigger_scan`; UE 506; the
  autosave labelled Weizen's west gate, `MainField_A2`, 353-356k objects; AOT UI 3776). **No live enemy
  AttributeSet here is unreachable at the default depth (7):** all five live `CharacterAttributeSet`s answered `find_path_from_gworld` (target = object
  = the set, depth 7, shallow and deep) with `status: ok` -- the player's in 5 hops (`GameState > PlayerArray[0] >
  PawnPrivate > AbilitySystemComponent > SpawnedAttributes[2]`), each enemy's in 6 (`AISystem >
  BehaviorTreeManager > ActiveComponents[k] > AIOwner > CachedGameplayTasksComponent > SpawnedAttributes[0]`). So
  the recovery was reached the other way the DLL takes it, a depth-capped miss: **'Locate in GWorld depth' 5** (the
  UI warns first; *Proceed anyway*). Headless: `status: ok_via_level`, hops `Levels` (`WorldLevel`, -1, -1) →
  `PersistentLevel`, `Actors` (`LevelActor`, -1, -1) → **`BP_ENM110_C_2147468650`**, then the tail BFS's real
  edges `AbilitySystemComponent` (+0x7E0) → `LSAbilitySystemComponent` and `SpawnedAttributes[0]` (+0x10A8) → the
  set, shallow and deep alike (the UI's identical deep request logs the same list in its pipe log). **UI** (Instance Finder, `CharacterAttributeSet`, the enemy's row, 🌍 Locate):
  breadcrumb `MainField_A2 > PersistentLevel > BP_ENM110_C_2147468650 > AbilitySystemComponent > SpawnedAttributes
  > [0]`, status *"Located via GWorld — 4 hop(s) to CharacterAttributeSet_2147468638 (CharacterAttributeSet). (via
  the world's level list — streaming/WP actor; the world→level hop is a back-reference, not a static pointer)"*;
  drilling `HealthPoint` gave `… > [0] > HealthPoint (GameplayAttributeData)`, BaseValue (0x8) 20 and CurrentValue
  (0xC) 20. Logs: `[OARR] FindObjectGraphPath: root=0x3A5448A0 target=0x29787CFE0 maxDepth=5 deep=1`, then
  `FindObjectGraphPath: recovered via world-level back-reference (4 step(s))`; ui-view
  `LocateInGWorld: reach mode, 4 hop(s), visited 2830, 0ms | BC=…`, its spine (one line, split here):
  `GWorld(P,0x0,48A0) > (world level)(S,none,6280) > (level actor)(S,none,60A0) >`
  `AbilitySystemComponent(P,0x7E0,C4F0) > SpawnedAttributes(C,0x10A8,C4F0) > [0](P,0x0,CFE0)`. ⚠ Not shown: an
  enemy the forward BFS misses at full depth (a just-spawned or streamed-in one) -- the BehaviorTreeManager reached
  all four live enemy AttributeSets here. `ui-options.json`'s depth (14) was put back.
  ✅ **Corrected 2026-09-27:** this row called the recovery itself
  unverified, but it has fired on a real game. `Logs\TQ2-Win64-Shipping\ui-view-20260823-091415.log`
  shows a 🌍 spine `(world level)(S,0xFFFFFFFF,A960) > (level actor)(S,0xFFFFFFFF,FA60)`, and the
  re-run on **build 3361** (Titan Quest II, UE507, 279,587 objects; `Actor` → 🌍 Locate) produced
  the same two hops (dev-log 2026-08-26 evening, row 5 of `[GWORLDACTORCHAIN-2026-08-26]`). Those
  two hop types, `WorldLevel` / `LevelActor`, are emitted only by `RecoverViaWorldLevel`, whose
  success status is `ok_via_level`. ⬜ **What neither run checked:** the target there was the
  level actor itself, so no tail hop was built — the step below that is still open is 🌍 on an
  enemy or other gameplay actor the forward BFS cannot reach, then drilling from the recovered
  actor to its HP (the bounded tail BFS to an owned AttributeSet). The status note text was not
  recorded either. *Earlier text, kept:* A 🌍 on Elliot **succeeded through the ordinary forward BFS**: `status: "ok"`, `found: true`,
  depth 5, 28 ms, 3,065 nodes visited, root `MainField_A2` — path `GWorld > GameState > PlayerArray[0]
  > PawnPrivate > SupportCharacter > DamageHit`. Worth banking: that request carried `deep: true` +
  `container_depth: 4` and the path hops **through a container ELEMENT** (`PlayerArray` ArrayProperty,
  `element_index: 0`), so the deep / container-element descent is verified live. What it does NOT
  exercise is `RecoverViaWorldLevel`: the target was reachable normally, so `ok_via_level` never fired.
  **To exercise it:** 🌍 on an actor the forward BFS cannot reach — a just-spawned or streamed-in enemy
  (the original Elliot "weapons map, enemies don't" case). Look for the status note "via the world's
  level list" and confirm the breadcrumb spine still drills to its HP.
  ⚠ **The `Actors[k]` in the *Original note* below is STALE — do not expect an element index.**
  Audit #5 F8 (build 3220) deleted the `ULevel::Actors` lookup: that field carries no `UPROPERTY`
  (`Level.h:429`), so the `level → actor` hop is **synthetic too** (`field_type: "LevelActor"`,
  `field_offset: -1`, `element_index: -1`), exactly like the `world → level` hop above it. Both
  are navigation anchors, not pointer derefs — see `docs/pipe-protocol.md`'s `ok_via_level` table
  and `dll/src/Aura.cpp:4085-4105`. *Original note:* `Aura::RecoverViaWorldLevel` now recovers a `not_reachable` actor through its owning `ULevel` (reached by the `ULevel::OwningWorld` back-reference, since an actor's Outer IS its level), emitting `world →(WorldLevel)→ ULevel → Actors[k] → actor [→ target]` with status `ok_via_level`. This makes ANY actor that belongs to the current world locatable + navigable in Live Walker (and a bounded tail BFS reaches an owned AttributeSet/HP), regardless of how its level was streamed in — closing the Elliot "weapons map, enemies don't" case. **Verify in-game:** on a streaming/WP title, 🌍 on a just-spawned enemy now lands (status note: "via the world's level list"); confirm the breadcrumb spine reaches the enemy and you can drill to its HP. Two honest residual limits (acceptable, not bugs): (1) the chain is NOT a clean CE static-pointer chain (the world→level hop is a back-reference) — it's for in-tool navigation; (2) a truly unreferenced actor not in ANY world level still returns `not_reachable` (correct). Edel (build 1400) remains the complementary path when the player references the target. *Parent: Related Objects Phase 1 in-game test (dev-log 2026-06-19); recovery dev-log 2026-06-20.*
- ~~**P1 in-game verification**~~ **DONE** — verified on SEED (UE4.27): single Value Search + Group Search both pass; Deep mode surfaces the buried `Tunes` block. *(dev-log 2026-06-18.)*
- ✅ **FIXED 2026-11-02 as `[CEXPORT-NESTED-TRUNC-NOTE]`** (see the census). As found: **Nested-container truncation
  note** — Effort: **S** · Risk: low. The
  `⚠ Container element limit` note (CE XML + CSX) only scans top-level fields; a
  container clipped by `ArrayLimit` *inside* a drilled struct/pointer is unreported.
  Cheap: scan `resolvedStructs`/`resolvedInstances` values too. (Marked optional in
  the spec.)
- ✅ `[AOBM-SEND-PREFLIGHT]` **FIXED 2026-10-27** (red `22c00202` / green `55704aea`): the bridge refuses a request over the 10 MiB message cap before sending a byte, with the size as the reason; the connection stays available. Left: the no-DLL coordinate-picker push uses the bool `CreateAAScriptAsync`, so an oversize push there still reads "pipe dropped mid-push" (filed below). Was:
- **Unrelated finding, worth doing anyway** — Effort: **S** · Risk: low.
  `AobMakerBridgeService.WriteMessageAsync` (`:495-506`) has **no send-side size check**, and both
  AOBMaker pipes drop an oversize request *without writing a response* (CE bridge
  `pipe_server.cpp:140-141` / `:3108-3117`; AOBMaker.UI `WindowsPipeServer.cs:784-788`; all at AOBMaker
  `9431370`), so an oversized push surfaces as a confusing "no response"/timeout instead of a size
  error. Add a client-side pre-flight check against the 10 MiB cap; AOBMaker's reply (§2.8) asks us to
  keep this row until its oversize reply ships. A 4 000-entry library is ~480 KB so this is not urgent for
  the coordinate library, but it is the failure mode a user would hit first. *Parent: spec §10.6.*
- **Interesting Props: optional "Locate in GWorld" 🌍** — ✅ **DONE (builds 1531+, MERGED main PR #344 `86fb765`; in-game VERIFIED)** — added a leftmost per-row 🌍 icon column that resolves a live non-CDO instance of the row's class then calls `LocateInGWorldAsync(addr, 0, null, stopAtParent:true)` (the Interesting Functions handoff, gated on `IsGWorldAvailable`). Same PR added the prominent Live Walker failure banner. The panel also gained the ⚙ Locate in GameEngine button via PR #345. See dev-log 2026-06-22.
- ✅ **Mimic: zero the ReturnValue slot before invoke — DONE 2026-08-24** (build 3349, `Mimic.cpp`), which is what unblocked `[B636-FASTPATH-2026-08-24]`. ⚠ Scope, measured rather than assumed: the defect was **mailbox-only**. Fern's pipe path already builds a fresh `std::vector<uint8_t> paramBuf(bufSize, 0)` per call (`Fern.cpp:5329`); only the mailbox reuses the persistent global `g_invokeMailbox.paramsData`, which is why a stale input could sit in the return slot. One insertion covers both mailbox branches because it runs before the `isStaticNative` split. Zero, not a `0xCD` sentinel: a partially-filled struct return reads sanely with zeros and as garbage with `0xCD`, and zeroing is what UE itself does. ⚠ Residual: a function that legitimately returns 0 is still indistinguishable by slot contents alone — the slot answers "was it written", not "did it run".
  <details><summary>original entry</summary>

  Effort: **S** · Risk: low. ES2
  showed Before/After dumps identical (stale `0x49`) so we can't tell "wrote 73" from
  "didn't touch ReturnValue". Overwrite the slot with a sentinel / zero before calling PE
  so the After dump is unambiguous. ~2-line patch in `Mimic.cpp` (both fast path + game-
  thread dispatch).

  ⭐⭐ **SECOND, INDEPENDENT SIGHTING 2026-08-23 — and it cost a measurement.** While attempting
  `b636`'s latency half on DumperTest, `Abs(-3.5)` returned `ok:true, result:0` and a parameter
  buffer of `-3.5, 0, -3.5`: the ReturnValue slot simply **mirrored the input**, so "the function
  ran and wrote -3.5" was indistinguishable from "the function never executed". The b636 number was
  discarded rather than published (see `[B636-NOACCIDENT-2026-08-23]`). ⚠ `PointerPanelViewModel`'s
  own docstring already states the hazard in the same words — *"was indistinguishable from a call
  that ran and wrote nothing — the return slot is untouched either way"* — so this is now
  **documented in three places and observed on two titles (ES2, DumperTest)**. It is no longer a
  nice-to-have: it is the thing blocking a verification row. Raising priority.
- **E — Linie cadence flag — DONE + LIVE-VERIFIED on Elliot (UE4.27, build 2158).** `Linie::Stat` Welford
  inter-arrival mean/variance (fed the timestamp `Stark.cpp:143` already reads, zero hot-path cost);
  `pe_profile_get` emits `mean_period_ms`/`cv`/`gap_samples` + logs the periodic candidates; UI
  `PeProfileEntry.IsPeriodic` (≥3 gaps, CV≤0.25, period out of the ~40 ms frame band, ≤30 s) → "Timer" badge +
  Period column + "Periodic only" filter (idle-window workflow). +12 tests. **Verified:** an idle recording
  flagged 3 periodic funcs out of ~90 (`BP_SupportFairy_C::TryAttackEnable`+`ExecuteUbergraph` @ ~325 ms
  cv 0.02 = a real ~3 Hz BP timer; `ProvideSingleActor` ~108 ms), Tick correctly excluded, stable across two
  windows. Native lambda/member-ptr timers bypass ProcessEvent (documented). *Parent: this eval; extended
  Linie/LivePEProfiler build 2109.*
## ✅ DONE 2026-08-17 — `pending-verification_zh-TW.md` rewritten as an OPERATIONAL checklist

*Effort M / risk low. Docs only, no code. **Rebuilt from scratch 2026-08-17** — 60 items, grouped by
what they COST to run (第 0 步 = needs nothing, through 第 5 步 = no sample exists), each a
`| # | 做什麼 | 預期 |` table and nothing else. Kept below as the contract for anyone editing it.*

⚠ **It is GENERATED-shaped, not hand-maintained prose.** When an item here changes, change the step
and the expected result over there — do not re-introduce narrative. When an item is CLOSED here,
delete the whole section there; that file holds only outstanding work.

**It is ~430 builds stale, measured not guessed.** Its own header says
*"目前狀態（2026-08-12，build 2804）"*; the tree is past 3237, and **86 finding IDs present in this
file are absent from it entirely**. It is stuck in the audit-#4 era (B4 / B29 / B18 / B19 / B10 /
B28 / B8) while this file is now almost all audit #5.

**What the maintainer said it is FOR** (2026-08-17, and it changes the shape): it exists so they can
see **how to operate** in order to confirm a bug is fixed, or to sanity-check. So:

- **Steps and expected results ONLY.** No background, no root cause, no "why this matters". This
  file keeps the reasoning; that one keeps the hands.
- ⚠ **Do NOT re-translate this file's ~2,800 lines.** That is precisely how it drifted the first
  time and it would drift again within days. A compact operational index is the deliverable.
- **Priority rule:** anything with **no environment to test on** ranks LOW even when the register
  says MED — e.g. the case-preserving-FName (CPN) work, population zero of 30+ tested games. The
  absence is itself the signal that such games are rare.
- Keep the "第 0 步" idea that CLAUDE.md credits it for: the checks that cost nothing from an
  ordinary session, first.
- This file stays canonical (CLAUDE.md's rule). ⛔ **Do NOT "mirror" it into the 繁中 checklist** —
  that instruction was retired 2026-08-22, because mirroring is exactly what turned that file into
  a second copy of this register (31 items, 20 carrying evidence). A row goes there **only if Auto
  + Computer Use cannot complete it end to end**; everything else stays here.

-----

