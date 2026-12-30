# Todo

The detail of the open work. **To see what is open, read [open-items.md](open-items.md)**: one line per item, with the key to
grep for here.

> 🤝 **How to work here: [handover.md](handover.md)** — the runbook (procedures only).
>
> ▶ **Current programme:** none; the maintainer picks each item from [open-items.md](open-items.md). Waiting for the maintainer: `VND10-A3` of `[VENDOR-AUDIT10-2026-11-19]`, and
> `[I18N-READINESS-2026-11-04]` (its P2 comes before any option list moves). Parked: `[CE-WEAKPTR-SYMBOL-LUA]`, the last
> part of `[HANDLE-HOP-2026-12-12]` (a resolve through the DLL's mailbox was rejected: it makes a DLL-free table depend
> on the DLL). On hold: `[AOBM-CEXML-PUSH]` and `[AOBM-CT-PUSH]`. The programmes before this are in
> [archive/todo-preamble-retired-2026-12-29.md](archive/todo-preamble-retired-2026-12-29.md) and dev-log.md. Change this
> line in the commit that starts or ends a programme.

> ⚠⚠ **A heading in this file is NOT evidence.** A closure is recorded under its own `✅ … [TAG]` block, sometimes
> thousands of lines away or in `docs/archive/`, and the original heading may still say open. Before planning a row,
> `grep` its tag across all of `docs/`; when you close a step, edit its heading in the same commit
> ([working-lessons.md](working-lessons.md) §1.ab).
>
> **Live checks:** [verification-register.md](verification-register.md) holds **7 open batches** needing a running game.
> The number is derived, never hand-adjusted (`tools/check_derived_counts.py` prints the command). Offer them whenever
> the maintainer has a game up.
>
> **Audit #5's findings** are in [audit-2026-08-13-early-code-findings.md](audit-2026-08-13-early-code-findings.md);
> `uv run python tools/check_audit_register.py --list` prints what is open there. What stays open by a decision is the
> census's Table D.

> **2026-06-06 cleanup.** This file was slimmed to open items only. The full
> pre-cleanup history (every shipped build's effort/risk retrospective, files
> touched, test counts, decision rationale) is frozen in
> [archive/todo-completed-build-937.md](archive/todo-completed-build-937.md).
> The running milestone log is [dev-log.md](dev-log.md).
>
> **Conventions:** each item is **flat and self-describing** — the title decodes
> its session shorthand (e.g. "V3-C", "#5 v2"), and a trailing *parent* line gives
> the one-line context (which already-shipped work it follows + the dev-log build).
> **Effort** S/M/L/XL (S=hours · M=1 session · L=multi-session · XL=weeks).
> **Risk** low/med/high (chance of breaking existing behaviour / perf regression).
> When an item ships: write it up in [dev-log.md](dev-log.md), update
> [roadmap.md](roadmap.md) if capability changed, then **delete it here** (don't
> strike-through — the archive holds the history).

-----

## 📋 Open-work census 2026-10-28 (build 3661) `[OPEN-CENSUS-2026-10-28]` — the detail of its items; the index is open-items.md

> ▶ **The one list of open work is [open-items.md](open-items.md)** (2026-12-29): one line per item of this whole file
> and of the verification register. This section keeps the detail of the items it holds. A commit that opens, closes or
> re-scopes an item edits its line there, and its row here when it has one.

> **Why this section exists.** The maintainer asked (2026-10-28) what is still unfixed besides the four AOBMaker rows,
> and asked that the answer be **written down so the next session does not send agents to re-scan** this file.
> Workflow `wf_3b10a1b0-a46`: five readers classified all 122 `⬜` markers in this file (175 items), the audit #5
> register, the OPEN FIXES INDEX and the verification register's pending rows; a consolidator re-checked every open
> item against the code at HEAD and grepped each tag across `docs/` and `git log` for a closure. The four rows it
> was asked to leave out are `[AOBM-CEXML-PUSH]`, `[AOBM-CT-PUSH]`, `[AOBM-GWORLD-GENAOB]` and FIXPASS L64(b) (UX).
>
> **Result: 0 HIGH, 0 MED open defects** (2026-10-28) — **still 0 HIGH / 0 MED: the one MED found since,
> `[STARK-DRAIN-OFF-GAME-THREAD]` (2026-10-29), is fixed (build 3664).** Table A is every open defect and UX item, B
> the live checks owed on shipped fixes, C the feature ideas, D what stays open by a recorded decision.
>
> 📦 **A done item leaves the census** (the maintainer, 2026-11-20): its row or bullet moves byte-identical to
> `docs/archive/` at the next archive pass (`tools/docs_archive/`, the rule in `docs/archive/README.md`), and an item
> not done stays here. A fixed item whose live check is still owed may move once Table B names the check. The first
> pass moved 76 items to `archive/todo-census-closed-2026-11-20-build-3776.md`.
>
> ⛔ **Keep it current — that is the whole point.** A commit that opens, fixes or re-scopes any item edits its row
> here in the same commit (✅ + the commit, or a new row); a ✅ row stays until an archive pass moves it, so a tag
> missing from here may be closed in `docs/archive/` -- grep the whole tree. A `⬜` elsewhere in this file whose tag
> is not below was classified closed; grep the tag before trusting either. Rows the census found with no tag of their own got one
> here (marked 🆕), and their source names the section the original note sits in plus a phrase to grep for — those
> notes may since have moved to `docs/archive/`, where tags still resolve.

### A. Open defects and UX — LOW or unrated; each row says where it was found, and a done row moves to the archive

> 📦 **Archived 2026-11-20:** 73 closed row(s) of the table below moved byte-identical to [archive/todo-census-closed-2026-11-20-build-3776.md](archive/todo-census-closed-2026-11-20-build-3776.md): `[DBGCAM-58-REENABLE]`, `[STARK-DRAIN-OFF-GAME-THREAD]`, `[LEAD-CONSOLE-PIN-EXPECT-CLASS]`, `[LEAD-LW-SYNTH-CONTAINER-STRUCT-OWNER]`, `[LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST]`, `[LEAD-LW-NULLROW-HEX]`, `[FINDINSTANCE-SUBSTRING-USERFACING]`, `[DUMPER-SECOND-COPY-AUTOSTART]`, `[GROUP-DEEP-INDEX-TWICE]`, `[LINIE-THREADS-FLAKE]`, `[LIVEFUNCS-UI-SNAP-MEMORY]`, `[WALKCLASS-STALE-OK]` and 61 more. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 59 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): SHUTDOWN-HOLDS-LEFT-WRITTEN, REENABLE-HOLDS-NO-WORKER-2026-12-22, REFUSED-FORCE-TAKES-OWNER-2026-12-22, LINIE-SEQ-LAST, UI-TEXT-AUDIT-2026-11-18, SCAN-LINKER-LOG-2026-11-19, FLY-REPORTS-WISH, SOLIDE-RELATED-STOPS, VENDOR-AUDIT14-2026-12-22, VENDOR-AUDIT13-2026-12-11, VENDOR-AUDIT11-2026-12-01, RESCAN-DECOY-REINIT and 47 more. Grep the tag; tags resolve across files.

| tag | sev | what goes wrong | recorded at (grep) |
|---|---|---|---|
| `[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS]` | LOW | ✅ **FIXED 2026-10-29** (builds 3666–3670; every red/green pair, review round and live check is in dev-log 3666–3670). On a container view INV / AA(Baked) / PIPE name the owner's class (`60fff318` / `4159e0e7`); Find Refs names the owner it scans (`861a0dcf` / `a96d1d63`, then `825eb0bc` / `ca5bcb32`, `1333684a` / `c177c226`); the AA chip's GWorld walk ends on the owner (`98018a28` / `d4f13f42`); Addr never works an address out from a row's offset and the RowMap row carries its own (`a45626c0` / `3832628c`, then `36edaf8c` / `f4d19e45`, `4afa2299` / `72ee74fd`); an open PIPE dialog sends `expect_class_addr` and the DLL refuses an object of another class there (`4254466a` / `75a8ee27`, `a5bad19f` / `f092ec12`, text `169cb3b7` / `6c7896be`). Six review rounds, each confirmed finding fixed (round 5, the RowMap crumb field's one shape: `ba979b6e` / `57638430`; round 6, its bookmark half's test, checked red under the mutation: `ea943f18`). Live on DumperTest Shipping 5.4 (3666–3669). Not live: INV (needs CE + AOBMaker), a Locate "[0]" spine into a non-empty container (no fixture has one), a real reused slot (the rig sends the mismatch). Leads left: `[LEAD-CONSOLE-PIN-EXPECT-CLASS]`, `[LEAD-LW-NULLROW-HEX]`, `[LEAD-LW-SYNTH-CONTAINER-STRUCT-OWNER]`, `[LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST]`. ~~Original:~~ On a container view, INV / AA(Baked) / the PIPE dialog's Copy AA Script bake `Array<…>` as the class to find an instance of; Find Refs mislabels; a GWorld-walked AA symbol lands on the element buffer; an open PIPE dialog keeps its address. | its own row, `[LIVE-3660-2026-10-28]` |
| `[UBEL-ASCII-FIRSTCHAR]` | LOW | ✅ **FIXED 2026-11-02** (red `5ce075b1`; green: the commit that marks this row). Thirteen guards in Ubel.cpp, not six, tested the first byte against printable ASCII; all go through `Utf8Helpers::IsPlausibleNameStart`, which takes one complete UTF-8 character that is not a control (no C1, no surrogate, no overlong, no U+FFFD). Unit-tested in utf8_helpers_test; a source pin keeps raw checks out. Not live: no fixture has a CJK-first name. ~~Original:~~ Six DLL name checks skip a property / parameter / struct whose name starts with a non-ASCII (CJK) character, UE4 and UE5 alike. | its own row |
| 🆕 `[B21-CSV-QUOTE-HOLES]` | LOW | ✅ **FIXED 2026-10-28, by the maintainer's rule: an unpaired quote stops the import with an error, nothing is repaired, and a typed double quote is refused.** Hole 2 ✅ (red `0e9111bc`, green `433b4c21`): one strict RFC 4180 reader replaces both splitters. Hole 3 ✅ (red `b3a34ce1`, green `c39bdef8`): the Lua import finds keys in a copy with literals and comments blanked, and a string that never closes stops it. Editor ✅ (red `32cb8c82`, green `5257f1fe`): Apply refuses a `"` in the label or group, and nothing changes. A label that already holds one still round-trips through the CSV export (`CoordCsvUnpairedQuoteTests.AQuoteInAnyTextField_SurvivesWriteThenParse`). **Review round 1** (three reviewers, each finding verified): a stray opening quote is named on its own line, not on the later correct row whose quote "closed" it ✅ (red `ef6efeb4`, green `f65fc8d6`); the Lua stop reason names what is unclosed once, a bracket as a bracket ✅ (red `b6b8b5e8`, green `9b1ec09f`); the editor refuses only a quote the edit ADDS (counted against the stored text), so an entry that already holds one stays editable ✅ (red `c68b9bd6`, green `0d170bf2`); a label that begins with an apostrophe before `= + - @` (a single quote is a quote too) now survives the CSV round trip ✅ (red `ed87e7d1`, green `49ae7796`). A file written by an OLDER build holding a label that began with two or more apostrophes before a leader now loses one apostrophe on read: the price of an exact round trip, accepted because such a label is vanishingly rare. The write-only Call Trace and parameter-bytes CSV exports share `Armour`, so such a cell gains one apostrophe there too. **Review round 2** (two reviewers, each finding verified): the editor refuses a quote in any field the edit CHANGES (counting quotes let a typed one through when a stored one was deleted) ✅ (red `f6538649`, green `f9934197`); an even number of stray quotes on one Lua line (`label='Rock 'n' Roll'`), which paired up and silently cut the label, now stops the import: inside the COORDS table only a separator, a closing brace or the next `key =` may follow a string ✅ (red `11c9ceb2`, green `ed62e16c`); a space beside a CSV quote is still refused but named as the space, not as an undoubled quote ✅ (red `2405e3bb`, green `9eba5000`). **Review round 3** (two reviewers, a differential fuzz against Lua 5.4.6, each finding verified): a Lua string beside another (`'It''s'`), or right after a value (`'Fly 'speed=2' here'`), stops the import; strings are masked with a mark rather than blanks, and what precedes a string is checked as well as what follows it ✅ (red `6a8c284a`, green `8e845a55`); the CSV space reason is given only when blanks alone (any Unicode whitespace) run on to the delimiter or line end, checked before the multi-line reason ✅ (red `01da83c0`, green `863a9945`); an untouched field the import cut at a space still counts as unchanged (judged on the text as the editor showed it, not only after Normalize trims it) ✅ (red `d72f3cf3`, green `b2b9dea9`); a case-only fix of an imported label that holds a quote stays refused (any field the edit changes is new input), but the status now states that rule instead of claiming a quote was typed ✅ (red `4a31f9d0`, green `15a6544c`). **Review round 4** (two reviewers, a 60k-line differential fuzz against Lua 5.4.6, each finding verified): a stray pair that closes an entry early (`'Gate B'}, ''`, which also closed the table and silently dropped every later entry), leaves a positional string (`'Rock'], 'Roll'`), or makes a second key (`'Spot 'map=' left'`, where Lua keeps the last and the parser read the first) stops the import; keys are ASCII as in Lua ✅ (red `c46cfe81`, green `5554fb6b`); a stray quote whose `--` comments out an entry's closing brace is named on its own line, not as "braces are unbalanced" on the table's line ✅ (fixed by `5554fb6b`, which runs the string check before the brace check; its test landed after, and fails against the parser before that commit). **Review round 5** (two reviewers, a 60k-line differential fuzz against Lua 5.4.6, each finding verified): a CSV record whose cell count differs from the header's stops the import, because a stray quote PAIR is valid RFC 4180 grammar but merges or splits cells ✅ (red `feb4604d`, green `22b1fbaf`); and the Lua import now reads Lua's grammar instead of the characters beside each string — a Lua 5.3 lexer (escapes validated, so `'C:\'\Games'` stops it) and a table-constructor reader with three levels (the table holds only entries; an entry only `key = value`; a table under an unknown key anything Lua allows). This ends the round-by-round patching: round 4's checks had begun refusing valid shapes (`tags={'chest','rare'}`, `};`) while seven stray-quote shapes Lua refuses still slipped. x, y and z are now required per entry (reported, never imported at the origin). The missing-comma tolerance is unchanged, so `'Gate B'}--'` (valid under it) is reported as an entry without coordinates, not stopped as a quote fault ✅ (red `5a3e062c`, green `e6a27b6c`). **Review round 6** (a 760k-case differential fuzz against Lua 5.4.6 and a line-by-line read; nine findings verified, six distinct): a fault is moved to the previous line only when a comment lies between the two tokens; a `\u{…}` escape no label can hold stops the import instead of throwing (`\u{FFFFFFFF}` read as a negative int); the rest of the block after COORDS is read as the data statements the generator writes, so `'}}N{{'` cannot hide a table closed early; a known key whose value is a table (a deleted opening quote whose comment ate the line) is named on its own line; nesting stops at Lua's 200 levels instead of overflowing the stack and killing the app; a missing entry `}` is named as a brace, not an unescaped quote ✅ (red `79d6bae3`, green `f8d7e272`). **The reference is CE's Lua 5.3** (the maintainer, 2026-10-28): rounds 4-6 fuzzed against a system Lua 5.4.6; re-run through CE's own `lua53-64.dll` (`out/ce_lua53/lua53ce.exe`), 38 decided shapes agree on accept/refuse except where 5.3 and 5.4 differ (`\u{110000}`+ and `<const>`, which 5.3 and the parser both refuse). The lexer had taken 5.4's numeral rule, so it now lexes `5px` as 5.3 does (the numeral 5, then a name; named a malformed number) ✅ (red `565387fc`, green `4d90ea84`). **Review round 7** (a ~230k-case differential fuzz against CE's own Lua 5.3; five findings verified): the statements after the table are read as Lua 5.3 assignments and a fault there is named on its own line — "closes before its last entry" now needs evidence (a brace with nothing to close, or an entry-shaped table), and statements CE accepts (`local Z_TOLERANCE = 2, 5`) are no longer refused; `\u{…}` takes any number of leading zeros; `\z` skips only C whitespace; a table left unclosed before the next statement is named on that statement; a stray `{` is not blamed on the entry before ✅ (red `d50da996`, green `d51ce848`). **Review round 8** (CE's Lua 5.3, a 64k-case tail fuzz): a tail fault is named on its own line — the generator's own comments after the table no longer move it, and "closes before its last entry" is said only when the leftover sits on the closing brace's line or is the very first thing after it that fails (a stray `}` or an entry-shaped table further down no longer counts); a tail statement that ends without its value is named as that, not as an unclosed table ✅ (red `aaabc7df`, green `e563e27e`). **Review round 9** (CE's Lua 5.3, scoped to slips, false refusals and hangs; ~1.6M fuzz cases): the statements ABOVE the table are read too — a stray quote pair there (one stray `'` before the generator's own `-- build's extra field` line was enough) imported silently; and a line number is a binary search over the line breaks, not a count from the start for every entry (20,000 entries took 10-15 s on the UI thread) ✅ (red `517149aa`, `d3250629`). **Known limit, kept on purpose:** `label='Door 'code=' 12'` (an unknown key, no duplicate) cannot be told from the tolerated missing-comma shape `label='Door ' code=' 12'`; catching it means dropping that documented tolerance, which CE's own Lua refuses anyway — the maintainer's call if wanted. ~~Original:~~ Coordinate CSV import: one unpaired quote inside a field silently drops every later entry (the splitter flips `inQuotes` on any quote); a pattern-like literal can import a wrong coordinate (a "Changed" row in the preview). | `docs/audit-2026-08-04-findings.md` B21, "STILL PRESENT" (holes 2 and 3) |
| `[CEFORM-LUAENGINE-VANISH]` | LOW | After a FIRE from the CE parameter form the Lua Engine window was not where expected and the next keys reached CE's address list (Ctrl+A, Delete offered to delete everything). Seen twice, cause unknown. | its own row |
| `[UE4-USTRUCT-GIVEUP-STATS]` | LOW | ✅ **FIXED 2026-11-02** (red `6314d031`; green: the commit that marks this row). `Genau::ProbeUFieldNextUProperty` measures UField::Next on the property UObjects' own chains (the guess first, then 0x28-0x48; the first offset with >= 2 UField hops in a row) before the give-up's head is applied, so a STATS 4.15 ships 38/40/48/50 and a STATS 4.23 48/50/58/60; a Shipping layout keeps 0x28. No property chaining keeps the guess, as before. **Review round 2, fixed** (red `94645cf1`): on a case-preserving layout OuterPrivate (0x28) was a candidate, and an Inner property's Outer chain is two UField hops, so the probe took it (reproduced: 0x28 for a real 0x30). Only offsets past the measured `UOBJECT_OUTER` are tried now; Next always follows it. **Target confirmed live:** UE423_Flying Development on 3671 measures Next 0x30 and the head 48/50/58/60. ~~Original:~~ Development / DebugGame UE 4.11–4.24, when offset detection gives up: struct walks read fields 8 bytes short. Shipping is unaffected. | its own row |
| ✅ `[LAND-UI-RECONNECT]` | LOW, lead (read, not reproduced) | ✅ **Done 2026-12-29, red then green; in build 3839.** A connection lost without the user asking is dialled again, once, as soon as the same game serves its pipe (10 s; not twice within 30 s; silent when it fails). That covers the post-inject retry too. Not seen in a game. After a later copy takes over, the UI shows Disconnected and does not reconnect: one lane's drop tears both down and nothing redials, though the same pipe name is served again a moment later (`LaneRoutingPipeClient`, `MainWindowViewModel`'s disconnect handler). The post-inject retry can also land on the EARLIER copy -- it dials at once and the injected copy scans before it takes over -- and report "connected" just before the hand-off drops it. Only a front-door gap reaches it today (the UI injector refuses a second copy). Found by the reading for `[DUMPER-SECOND-COPY-AUTOSTART]` (`wf_7f32d5e2-dc6`). | `ui/UE5DumpUI` |
| ✅ `[LAND-MCP-FLOOR-AT-SEND]` | LOW, lead | ✅ **Done 2026-12-29, red then green; in build 3839.** Every write's own floor is checked against the build the connection answers with, at the send. The MCP server checks a write's DLL build floor (if_free / keep_undo, raw writes, field writes) against the tool's own `get_pointers`, not at the send; only the own-claim and invoke-grant floors are re-checked against the reconnected `_build`. A take-over by an OLDER copy between the two (the maintainer's rule allows it) could deliver a write below its floor. Same reading. | `Mcp/McpGameLink.cs` |
| ✅ `[GRAUSAM-SUBCLASS-PROP-SHARED]` | LOW, lead | ✅ **Done 2026-12-29, red then green; in build 3838.** The property's name now carries an address in the copy, so each has its own. Every copy of the dumper subclasses the game's windows under one property name (`UE5CEDumper_Grausam_OrigProc`), and a copy skips a window that already carries it -- so after a take-over the later copy's Keep Foreground never installs its WM_ACTIVATEAPP half on the windows the earlier copy subclassed (that copy's SubclassProc stays, gated on its own, now false, flag). Same reading. | `Grausam.cpp` |
| ✅ `[SHUTDOWN-HOOK-REARM]` | LOW, lead | ✅ **Done 2026-12-29, red then green; in build 3837.** Not by refusing the hook: the debug camera would then be released by a call on the connection's own thread. The hook is taken off again once the server has stopped. Found with it and fixed, `[DBGCAM-RELEASE-SHUTDOWN]`: until then a stop never got as far as that call. The shutdown flag cut the read of the camera's state short, so an AI session's camera stayed on, and the log said it was released. `UE5_Shutdown` soft-removes the ProcessEvent hook BEFORE `Fern::Stop`, whose release of background (MCP) holds invokes -- and `TryInstallGameThreadHook` has no shutdown check, so `Stark::InstallHook`'s fast path can mark the hook active again in a copy that just shut down (a CE untick, or a hand-off). Same reading. | `Frieren.cpp` / `Stark.cpp` |
| 🆕 `[LUSHFOIL-VERSION-PROXY-IGNORED]` | INFO, observed | ⬜ Found 2026-11-18 (build 3733): Lushfoil Photography Sim no longer loads the version.dll proxy beside its exe. The running game held `C:\WINDOWS\SYSTEM32\VERSION.dll`, and no UE5CEDumper log folder was written, though the proxy (refreshed to 3733 that night) is in `LushfoilSim\Binaries\Win64`; build 3263 logged `Loaded real version.dll` there (verification-register.md AD18). Something now loads the System32 copy before the folder is searched -- a game patch, or a module loaded with a System32-only search. Not reproduced elsewhere: the next check is which module imports VERSION.dll first (a loader-snaps trace), and whether dxgi / winmm still reach this title. Injection works. | `tools/verify/proxy_refresh.py` report |
| 🆕 `[SEETHRU-HANDOFF-LEFTOVER]` | LOW | ✅ **FIXED 2026-11-18** (red `942c1718`, green `5c733dd8`; dll_helpers_test 4259/0). Review `wf_bbd1bbfe-20d` D7-1 ✅ (red `97411c55`, green: the commit that marks this sentence): the later copy adopted before checking that it was not itself being taken over, and only after YIELD_DONE -- with three copies and a hand-off longer than the pass's wait, the actors landed in a copy that had already handed over. Adopt under the start lock only while this copy is not being taken over, and after "already handing over" ask again until the earlier copy has handed over, bounded. Review `wf_bbd1bbfe-20d` D7-3 / U7-4 ✅ (red `dc46f2c6`, green: the commit that marks this sentence): an adoption while off set `restore_abandoned`, so the card said "the game thread stayed paused past the restore window, so the automatic restore gave up" for actors no restore window had run for (and while one of this copy's own restores could still be waiting). Start this copy's deferred restore for them instead; "gave up" only when none can start (a shutdown). Review `wf_bbd1bbfe-20d` D7-2 ✅ (red `a1ea1ae9`, green: the commit that marks this sentence): a running worker's tick overwrote the record with its result, built from a snapshot, so actors adopted while it waited on the game thread fell out of the record; keep what was added meanwhile (`Schlacht::KeepAddedDuringTick`). Review `wf_846108f2-663` T8-1 / R8-1 / R8-3 ✅ (red `aac92d7b`, green: the commit that marks this sentence): an adoption trusted a deferred restore already running, whose last pass decided it was done from its own snapshot, so actors adopted during the pass were left with no restore waiting and a card promising they would reappear; and a new restore left an earlier "gave up" set. Decide the loop's exit from the record under `s_mutex` and clear its running flag there; clear "gave up" when a new restore starts. Review `wf_eec7e89a-a4a` R9-1 / R9-2 ✅ (red `b014bae5`, green: the commit that marks this sentence): deciding from the record let the responsive give-up fire with nothing failed in the pass -- actors adopted during the pass's last tick were abandoned untried, logged as "gave up restoring 0" -- and the pin did not hold the flag stores inside their sections. Give up only on the pass's own failures, log the record's size, and pin each section whole. The later copy restores them like its own leftovers: a deferred restore when See-through is off. Not run live: it needs a second copy injected through Cheat Engine, which another session holds; covered by the record-move test and the source pins. Review `wf_1b9e937b-a0d` DLL-2 (2026-11-18): a hand-off (`UE5_YieldToLaterCopy` -> `ShutdownBody(true)`) turns See-through off after `Tot::RequestShutdown`. On a game thread that is not firing then (a game paused on focus loss while CE injects a second copy), the un-hides cannot run and no deferred restore starts under a shutdown, so the record is kept "for the next See-through ON". A copy that handed over never gets one: its exports run in the later copy, whose record does not know these actors, so they stayed hidden for the session -- against `[SHUTDOWN-HOLDS-LEFT-WRITTEN]` ("See-through ... released"). **Fix:** the later copy takes the record over after a hand-off it began (`UE5_HandOverHiddenActors`, answered only by a copy that handed over, never forwarded; `Schlacht::AdoptLeftovers`), so its next See-through ON or OFF restores them. A copy from before this export keeps the old behaviour. | `dll/src/Land.cpp` `dll/src/Schlacht.cpp` |
| 🆕 `[COMMENT-NO-HISTORY-2026-11-18]` | LOW, process | 🟡 **(2) DONE 2026-11-18**: `tools/check_comment_history.py`, a per-file ratchet in check_all and CI. 🟡 **(1) pass 1 DONE 2026-11-18**: every counted line (715, in 180 files) rewritten -- the baseline is 0; each batch proven comments-only by `tools/verify/comment_only_diff.py`. 🟡 **Pass 2 DONE 2026-11-18**: the gate's patterns widened to the narrative shapes pass 1 missed (120 more lines in 50 files), all rewritten, and those 50 files swept by hand for history without the keywords (507 more blocks); the baseline is 0 again. CSDOC (`check_comment_refs`) widened to the inline `...</summary>` form: 14 stacked doc blocks fixed. 🟡 **Pass 3 DONE 2026-11-19**: the gate counts audit and review finding ids (`audit #5 A12`, `Audit fix #10`, `audit U17`, `(review DWS-DLL-1)`, `(review F4)`); 489 lines in 143 files rewritten without them (five then three editor/reviewer pairs, `comment_only_diff` on every file), the baseline is 0 again, and six comments the reviewers found contradicting the code were corrected. 🟡 **Pass 4 and the sweep DONE 2026-11-19**: bare finding codes and plan-phase labels (`(A12)`, `(AE13)`, `V1c:`, `the Z10 lie`) cut from 110 files, judged per occurrence so real names stay (UE versions, AOB pattern names, warning codes, game and tool names) -- about 1,020 codes; every comment of the 173 files no pass had touched read, 93 changed; `Genau.h`'s version log keeps the bump rule and one present-tense line per rev (the maintainer's decision); the `Aura.cpp` log string lost its audit id. 🟡 **Test code and the re-sweep DONE 2026-11-19**: the gate now also counts the tests' comments (`dll/tests`, `ui/UE5DumpUI.Tests`, `ui/UE5DumpUI.HeadlessTests`); their 872 lines and the finding codes beside them are rewritten (185 files), and a loose scan's 4,886 candidate lines in the product files earlier passes touched were judged in context (141 files changed). The baseline is 0 across product and test code. 🟡 **XAML, scripts and tools DONE 2026-11-19**: `tools/comment_lang.py` gives XAML, Lua / .CT, PowerShell and Python (docstrings included) a comment scanner and a comment-free view of the code, so the gate also counts `ui/UE5DumpUI`'s .axaml, `scripts/` and `tools/`, and `comment_only_diff` proves those edits; their 537 counted lines (241 files) are rewritten, each verify rig keeping what it runs and compares. The baseline is 0 for the whole repo. 🟡 **Pass Y DONE 2026-11-19**: `check_comment_refs` also reads Python docstrings, Lua block comments, the .axaml and the .ps1 (its 110 findings -- in-repo line numbers in rig docstrings, three false test-target claims, dead doc names -- fixed: a line number became the function or constant it pointed at), and `check_comment_history` counts a dated event with no preposition (`Found 2026-09-06`); then a loose scan's ~4,800 candidate lines in the 633 test / tools / scripts / XAML files no pass had read were judged in context by ten editor/reviewer pairs (321 files changed, every one proven comments-only; the reviewers corrected 111 of the editors' sentences, mostly claims the code no longer supports). Both gates are at 0. ⬜ **Left:** comments outside the gates' scope (`.csproj`, CMake, `.md` beside code) were not swept; the boy-scout rule covers them. No gate counts bare codes or three-digit build numbers (`build 653+` mixes our old builds with AOBMaker's protocol versions and old-DLL compatibility facts), so new ones are caught only by review. Kept in the rigs on purpose: register-row codes the rig closes and commit hashes that tell how to build a red DLL, which are rig inputs. Kept on purpose: `Mimic.h`'s per-contract rationale (CLAUDE.md places it there) and corpus-wide statistics behind a heuristic (`Genau.cpp`), which name no machine, game or date. The maintainer's rule (2026-11-18, working-lessons §8 rule 7): a comment carries no history -- at most a `[TAG]` and its date; a function's header says what it does. The existing comments break it widely: a keyword count on 2026-11-18 found ~520 history-shaped lines ("used to", "Measured", "review of build", review ids) in `dll/src` and `ui/UE5DumpUI` alone, and the narratives without those words are more. The review-fix comments of builds 3733-3743 are among them. **Next:** (1) a clean-up pass, file by file -- each history passage cut to its `[TAG]` + date, a header rewritten to the contract, anything still load-bearing moved to the dev-log or the tag's row first; (2) a ratchet gate so the count per file cannot grow (the pattern of `check_vm_status_literals`). Until then: boy-scout rule in a file you touch. | `dll/src` `ui/UE5DumpUI` |
| 🆕 `[AOBM-LISTING-FLAKE]` | INFO, observed | ⬜ Seen 2026-11-18 on build 3743: one full C# run failed `AobMakerUiClientTests.Listing_sees_a_live_pipe_without_connecting_to_it` (line 125, the listing did not see the pipe the test had just created); it passed alone three times and on the next full run. Not touched by that round's work. **Measured 2026-12-29:** the listing has no budget (150 ms is the connect's), and it is not what misses: a live pipe was in 4,086 of 4,086 listings on an idle PC and in 399 of 399 while eight threads made and closed pipes. **A neighbour, 2026-12-29:** with two suites and the gates running at once, `AobMakerEnumRecordTests.The_flat_batch_counts_the_enums_that_went_as_numbers` failed once in six runs: its fake server took no connection within the test's 5 s. A starved thread pool would do that; not proven. **Next:** nothing until it fails again; then keep the run's output, since the cause is not known. | `ui/UE5DumpUI.Tests/AobMakerUiClientTests.cs` |
| 🆕 `[MSVC-GUARD-2026-11-19]` | LOW, read from source and reproduced | ✅ **FIXED 2026-11-19** (build 3770; rig `tools/verify/msvc_guard_probe.py`, every scenario red then green). The root `CMakeLists.txt` refuses a non-MSVC C++ compiler (GCC, clang-cl); `build.ps1` hands each configure the loaded toolset's `cl.exe` through `CC` / `CXX` (restored after), drops a build dir whose cache names another compiler (FILEPATH, STRING or UNINITIALIZED entries), puts the toolset's `cl` / `link` folder first on PATH in a reused developer prompt, enters the DevShell afresh when that prompt's PATH lists no toolset or names one an update removed, clears the `Platform` every vcvarsall prompt sets (it moved the C# outputs to `bin\x64\` and failed 332 tests), and hands the AOT publish `link.exe` by full path (Git's coreutils `link` had answered it). Two independent reviews; their findings fixed. CMake and Ninja are left where PATH puts them. Not covered: an inherited prompt from a different Visual Studio install is still reused. | `build.ps1` `CMakeLists.txt` |
| `[CADENCEBAND-2026-08-22]` | low, maybe not worth fixing | Below 25 FPS, Live Funcs labels per-frame functions "periodic timer" (a hard 40 ms band). Only ever seen on our 15 FPS fixture. | archive/todo-preamble-retired-2026-12-29.md |
| 🆕 `[CEXPORT-ENUMNAMES-NOTE]` | LOW (UX) | ✅ **FIXED 2026-11-02** (refactor `32300873`, red `66123f2c`; green: the commit that marks this row). The walk reply carries `enum_names_failed` (lean too; Fern's shared encoder), Live Walker and Instance Finder keep it for the session, and an export holding an enum field (EnumProperty, an EnumAddr, or an enum array) opens with a comment and says in its status that the dropdowns are empty because UEnum::Names was not found. **Review round 1** (red `cb4bf195`; green: the commit that marks this text): `enum_addr` goes out without entries (scalar and array), so a TEnumAsByte field and array are recognised under the latch; the export learns the latch from its own resolve walks too (`WatchEnumNamesLatch`, an AsyncLocal sink at the five walk sites), not only from the walks the view rendered; CSX and Push to CE Structure Dissect no longer carry the note (a Structure Dissect has no dropdowns). **Review round 2, fixed** (red `3719dc8c`): a DataTable was never covered. It exports through its synthetic RowMap field, whose rows' fields the note never looked at, and `walk_datatable_rows` did not carry the latch. The note now looks into `DataTableRowData`; the reply carries `enum_names_failed` (additive); and Live Walker's four DataTable reads go through one helper that latches it (`ReadDataTableRowsAsync`). The note's words are corrected too: under the latch an enum field has no dropdown at all, and imports as a plain number, so it no longer says the dropdowns are "empty". Not live: no fixture latches the failure. ~~Original:~~ When enum names could not be read, an exported CE table has empty enum dropdowns and does not explain why. | follow-up of `[P1-ENUMNAMES]`: "the CE exports' per-field enum dropdowns" |
| `[TRACE-UI-READ-SPEED]` | LOW (UX) | ✅ **FIXED IN SOURCE 2026-11-02** (red `f03512e8`; green: the commit that marks this row). The pipe's reply reader was a StreamReader with the default 1 KB buffer, so a 14 MB `pe_trace_get` page was ~14,000 async pipe reads; it now reads 64 KB at a time (`PipeClient.PipeReadBufferBytes`), as the rig does. Measured offline on 14 MB JSON lines through a named pipe (ReadLineAsync + JsonNode.Parse, two runs each): 56 / 62 MB/s before, 575 / 641 MB/s after. That is ~12 s of a 716 MB load's ~38 s, so the load should approach the rig's 31–36 MB/s, where the DLL's own rate is the limit. **Live check owed:** the next 512 MB trace load's read time. ~~Original:~~ Opening a large Live Funcs call trace is slow: about 19 MB/s, ~40 s for 512 MB. | `[LIVEFUNCS-TIMELINE-2026-10-04]`, `live-funcs-timeline-plan.md` |
| `[W4-DEEPWALK-750MS]` | UNDECIDED | Snapshots of very large containers may be cut short on a busy PC, so two snapshots of one state could differ. The cheap A/B (idle vs loaded) was never run. | its own row |
| 🆕 `[USMAP-ENUM-SIGNEDNESS]` | LOW, harmless so far | ✅ **FIXED 2026-11-03** (red `6f7ad78b`; green: the commit that marks this row). WalkClassEx reads an EnumProperty's UnderlyingProp one pointer before its Enum slot, only after that slot validated and only when it names an integer property, and walk_class sends it as `enum_underlying`. The .usmap writes that type when its width agrees with the field's size, and falls back to the size otherwise (an older DLL, a read that did not validate, a disagreeing width). **Checked live on 3674** (DumperTest Shipping, UE 5.4, `tools/verify/enum_underlying_pipe_check.py`): 3,558 EnumProperty fields over 7,696 classes and structs, all carrying a type whose width equals the size (3,326 Byte, 221 Int, 7 UInt32, 4 Int8; missing 0, mismatch 0, stray 0). The engine source agrees on the two the size got wrong: `EPanningMethod : int8`, `ENetObjectCountLimiterMode : uint32`. Not done: parsing a cooked asset that holds a signed enum. ~~Original:~~ The .usmap gets enum widths right but can flip a signed enum to unsigned or back; a real fix needs a DLL-side key. | residual of `[A4-USMAP-ENUM-UNDERLYING]`: "the signedness still needs the DLL-side key" |
| 🆕 `[LEAD-USMAP-UDS-SHADOW]` | unanswered | ✅ **ANSWERED, AND THE REACHABLE PART FIXED 2026-11-02** (red `91027eaa`; green: the commit that marks this row). **Yes, it would shadow:** CUE4Parse at the package's own commit `b4e95441` (`UsmapParser.cs`, read in a gitignored `vendor/CUE4Parse` clone) keeps one struct per name, case-insensitively, the last one winning (`structs[s.Name] = s`), and resolves Super by name; Dumper-7's `MappingGenerator` also writes raw names, so the format cannot carry two same-named structs. **Measured:** ES2's exports hold no duplicate name at all (0 in 11,072 structs). DumperTest 5.1's hold one: two UE 5 `AnimBlueprintGeneratedConstantData` structs (every AnimBP's is named alike, and a child AnimBP's derives from its parent's). The second was written with super = its own name and **0 records**, its inherited fields trimmed as "reachable" through that self-pointer. That is a by-name self-cycle, on which CUE4Parse's `CountProperties` loops and `TryGetValue` recurses without end; whether CUE4Parse ever consults it for a cooked AnimBP, which carries its own struct, is unverified. **Fix:** a super named like its struct, or shared by two structs, is written as none, with the whole chain kept, as for a super missing from the file. ✅ **Live 2026-12-30** (build 3847, DumperTest51 Shipping, 5,776 structs): its two `AnimBlueprintGeneratedConstantData` entries name `AnimBlueprintConstantData` and nothing as their parent, and no struct names itself. ~~Original:~~ Whether a Blueprint struct (UDS) named like a native struct shadows it in a name-keyed .usmap consumer (CUE4Parse) was never checked. | the `[USMAP-UDS-MISSING]` row: "Check first whether CUE4Parse" |
| 🆕 `[LEAD-PUBLISH-FAILED-BUT-BUILT]` | LOW (process) | One `build.ps1` publish run reported `FAILED` while still producing binaries (the re-run said SUCCESS; checked by hash). Most likely a file lock; never reproduced. | under `[A4-ASSESS-2026-09-09]`: "One publish run reported `FAILED`" |
| 🆕 `[MAINWINDOW-INVOKE-LIMIT1-CDO]` | LOW, read from source | ✅ **FIXED 2026-11-03** (red `dad93df2`, green `c9bd1266`). The three handlers look up no object any more. **The param dialog opened from the Console** gets no address: its FIRE sends the class name (`InvokeParamDialog.FireTarget`), and the DLL picks the object at each FIRE with `ResolveUserInstance` -- the resolver the Console's own Run uses: derivation, a live object first, the Debug Camera's last, then the class default object under its `[INVOKE-NONSTATIC-ON-CDO]` warning. A header line says so before the first FIRE (`str.Invoke.Dialog.TargetByClass`), and each result's first line names the object the FIRE landed on (`InvokePickText.Note`, the Console Run's own note). No `expect_class_addr` is sent, since there is no address to keep across FIREs. **The two Copy AA Script (Baked) handlers** (Console, Interesting Funcs) bake no address: the script names the class and the helper resolves it when the record runs (INVOKE_BY_NAME), which it already did: the lookup fed only the dialog's `self` button, and the "clear error if the class is CDO-only" its comment promised was never written. With no address the `self` button stays disabled, as it already was whenever the one result was the CDO. Note: a dialog FIRE is not covered by the Console row's in-flight guard; it never was, and two invokes in flight queue on the game thread as any two pipe clients' do. Nor does it read or set the Console's per-class pin, so it can land on another object than a pinned no-argument Run of the same class. A FIRE by class name, the Console's Run and INVOKE_BY_NAME all resolve a class by its short name: two loaded classes of one name (possible for generated or Blueprint classes) can land on the other one -- as the old exact-name lookup and its `expect_class_addr`, taken from the object it found, already could; a `class_path` on `invoke_function` would close it. **Review 1** (8 confirmed, LOW / INFO, the commit that records this review): the FIRE target's comment gave the wrong reason for sending no class check (the DLL applies `expect_class_addr` to a by-name pick too, as equality, so it would refuse a subclass object); comments that said the lookup "only ever" found the class default object; the pre-FIRE line had no test (now `ShowsTargetByClassLine`, its truth table and a constructor pin); the handler pin only banned text (it now requires the Console dialog's empty address); `TemplateWarning`'s summary; and this row's follow-up described 4 of its 10 handlers. The ten navigate and locate handlers that use the same exact-name lookup are `[MAINWINDOW-NAVIGATE-EXACT-NAME]`. **Checked live on build 3682 (AOT UI).** DumperTest Shipping: Console -> `PlayerController::FOV` -> the param dialog shows "Runs on a live PlayerController (or a subclass), found again at each FIRE ..."; FIRE(90) answered "[#1] ProcessEvent OK (result=0) on PlayerController_2147482495 (PlayerController)". DumperTest58 Development, after the Debug Camera had been on and off (so its own CheatManager exists): `CheatManager::Slomo(1)` FIRE sent `class_name` and landed on the player's CheatManager (`0x7FEAC21B0480`, outer the player's PC), pick `live`, no Debug Camera note -- not the debug camera's CheatManager (`0x7FEAC226F1B0`). ~~Original:~~ Three MainWindow invoke handlers find "a live instance" with `FindInstancesAsync(className, exactMatch: true, limit: 1)` and skip a `Default__` result; a class's default object normally sits first, so the one result is the CDO and the param dialog opens with no address -- even for a stock, live CheatManager. Its FIRE then sends neither `instance_addr` nor `class_name`, and the DLL answers "Either instance_addr or class_name is required". Fix candidates: invoke by `class_name` when no live object was found (it now goes through `ResolveUserInstance`), or drop `limit: 1`. Not measured. | follow-up of `[FINDINSTANCE-SUBSTRING-USERFACING]` (2026-11-03) |
| 🆕 `[DEBUGCAM-FORCEON-CDO]` | LOW, decision | ✅ **FIXED 2026-11-03 — refused, -17** (red `90d18047`; green: the commit that marks this row). **DLL:** `UE5_SetDebugCamera` asks `Mimic::DebugCameraForceStep` (dll_helpers_test) after the state read and the "already" answer, before anything is marked in flight: on a template CheatManager (its class default object -- `FindLiveOrDefaultOf`'s only fallback, so none is live) an ON returns `DBGCAM_ERR_NO_LIVE_CHEATMANAGER` (-17) at once, with no game-thread call and no hook install; an OFF sends no toggle and goes straight to the swap-back, under the lock. No toggle on a template is ever dispatched or queued, so review 2's case is gone: a -5 / -6 always refers to a toggle on a live CheatManager. The per-thread verdict, Fern's `nonstatic_on_template` on `set_debug_camera` and Mimic's template bit on CMD_SET_DEBUG_CAMERA are removed; the mailbox's -17 has its own errorMsg, and -1's no longer claims "no live CheatManager" (that read lands on the class default object and answers 0 or 1, never -1). Contract stays 7 / MIN 1, hash unchanged: a new negative code only an ON gets (every [ENABLE] reports it and unticks), and the bit's meaning did not move. **UI:** the Console row, the Teleport card and the `debugcam_on` hotkey show `str.DbgCam.NoLiveCheatManager` under an OFF badge; a Force's -1 and a refresh's -1 say the read or the toggle failed (`str.DbgCam.ForceFailed`, `str.DbgCam.StateUnknown`) instead of "no live CheatManager -- enter gameplay"; the tooltips say Force ON needs a live CheatManager. **CE:** the Debug Camera record's [ENABLE] has a -17 branch that says so and unticks without [DISABLE]; a record generated earlier shows "ON failed (state=-17)" and unticks the same way; the helper's `setDebugCamera(1)` returns -17. The UI / CE readers of the old warning stay, for a DLL from builds 3676-3681. **Correction to the row below:** by source, `ToggleDebugCamera` on `Default__CheatManager` is a guarded no-op on 4.20-5.8 (`DECLARE_WITHIN_INTERNAL`'s `GetOuterAPlayerController()` answers null on a CDO, and every toggle path guards it; non-Shipping builds also log an `ensure`), undefined behaviour on 4.18/4.19 (a raw cast of the package); the null dereference is real for other commands such as God. UE 5 compiles the CheatManager out of Shipping (`UE_WITH_CHEAT_MANAGER`); a UE 4 standalone game creates one unless it turns cheats off (`AGameModeBase::AllowCheats`, 4.27.2). **House rule:** a deliberate Force ON with no live CheatManager is safe on a DLL that carries this refusal (it touches only the reflection reads `get_debug_camera_state` makes); keep the rule for an older DLL and for a Shipping game whose CheatManager is live. **Review 1** (16 confirmed, LOW / INFO, the commit that records this review): no CheatManager found at all (`cm == 0`, unreachable on a stock engine) now counts as none live too; the docs no longer say no live CheatManager always reads OFF (it reads ON when a Debug Camera controller is already active -- the case the swap-back handles); -1 is "the toggle failed", since -4 faulted inside it (also corrected in `Stark::StatefulToggleFailure`'s doc); the lock's comment states its rule; the source pin ties each step to its branch; the helper's copy-me [ENABLE] gains a -17 Lua test; the Feature Guide, READMEs, tips (standalone) and lessons-learned (God on a CDO faults, by source) are corrected. Not done: `docs/fixpass-low-live-plan.md`'s historical -1 line, kept as recorded. **Checked live on build 3682.** `tools/verify/dbgcam_cdo_refusal.py --stall` on DumperTest Shipping (5.4, only `Default__CheatManager`), 14/14: state 0; Force ON -17 in 8 ms with no `nonstatic_on_template`; OFF 0; with the game thread suspended (liveness `stalled`) ON -17 in 9 ms and OFF 0 (no -5 / -6: nothing queued); mailbox req=1 -17, cmdOutFlags 0, errorMsg naming no live CheatManager, req=0 / 2 answer 0; contract 8 / 1; the DLL log has one refusal line per ON and no toggle-path line. UI (AOT): the Console row's Force On and the Teleport card's Force ON show `str.DbgCam.NoLiveCheatManager` under an OFF badge; ↻ reads "Debug Camera is OFF.". CE (record pushed through AOBMaker, `showMessage` captured): the tick showed "[DebugCamera] ON not sent -- there is no live CheatManager ...", the record unticked itself, and the DLL log shows req=1 -> -17 and no req=0 after it ([DISABLE] did not run). **Controls, a live CheatManager:** UE427_3rdPerson Shipping (4.27) HAS one -- a UE 4 standalone game creates it (`AllowCheats`), as corrected above -- so the rig ran as a control there: ON 1, OFF 0, no refusal line; DumperTest58 Development: `dbgcam_reenable.py` ON/OFF/ON/OFF = 1/0/1/0 and the rig's control 1/0. The refusal on UE 4 was therefore not exercised live (no fixture has a UE 4 build without a CheatManager); dll_helpers_test and the source pins carry it. ~~Original:~~ With no live CheatManager (usual on Shipping) the Debug Camera Force runs `ToggleDebugCamera` on `Default__CheatManager`; since `[INVOKE-NONSTATIC-ON-CDO]` it says so, and still sends it. Refusing it there instead is a separate decision: on UE 5.8 the toggle dereferences a null owner (SEH-caught), on 4.27 Shipping it was a measured no-op. **Also (review 2, 2026-11-03, read from source):** a second Force ON or tick while the first toggle on the default object is still in flight or queued is answered -5 by `UE5_SetDebugCamera` before its template check, so it carries no note; the queued toggle's verdict is not kept with it (`s_dbgCamQueuedWant` is). Only reachable on a build with no live CheatManager. | follow-up of `[INVOKE-NONSTATIC-ON-CDO]` (2026-11-03) |
| ✅ `[CLASSPIVOT-DT-CONNECT-RACE]` | LOW, read from source | ✅ **Done 2026-12-29, red then green; in build 3836.** Found with it and fixed: a class or a table still picked showed no fields after a look at the other source, and a disconnect emptied a class's fields when a table was picked behind it. **The tests: ✅ FIXED 2026-11-04** (the commit that adds this row). PR #554's CI failed one Class Pivot test, `InArraySource_ASwitchToTheDataTableSource_SupersedesTheArrayFieldLoadInFlight` (fields `[]`, expected `[Damage]`); alone on this PC it failed 4 runs of 6. `[CLASSPIVOT-DT-STARTUP-LOG]` (build 3671) made eight tests connect first, and the connect starts a snapshot-list refresh on the thread pool that none of them awaited. A helper, `ConnectAsync`, awaits `PendingRefresh` and the loads it starts: 10 of 10. **Open, the product half:** with a class still picked from a snapshot source, a class reload that lands while the DataTable source is shown (the connect's refresh, when it lands after a table is picked) detaches `SelectedClass`, and `LoadFieldsAsync` clears the table's field list. In the app that needs a source switch and a table pick inside the refresh's few milliseconds; not seen. A fix: a class change in the DataTable source leaves its fields alone. | CI of PR #554 (2026-11-04) |
| 🆕 `[VENDOR-AUDIT10-2026-11-19]` | FIX-low ×2, PREPARE ×2, DOC | ⬜ Vendor audit #10 ([audit-2026-11-19-vendor-delta10.md](audit-2026-11-19-vendor-delta10.md)): `VND10-A1` ✅ done 2026-11-19 (build 3773): Phantom Blade Zero's licensee layout -- the reordered `TUObjectArray` at both anchors and through the Count == 0 recovery, FFieldClass::Name at +0x30 (FField::Next then measures +0x10), PropertiesSize / FunctionFlags past the 0x50 insert, and ProcessEvent found by its flag tests at +0x100 -- **tested on synthetic shapes only; the release notes say it is added but not tested on the game** (the maintainer's call: nobody here owns it). Live: verification-register.md `[VND10-A1]`. Not done: the upstream lea + three-call GUObjectArray AOB (`-04`), which helps PBZ only ranked ahead of the stock mov rows, where it moves stock winners and meets FF7 Rebirth's decoy; `VND10-A2` = `[VND9-05]` ✅ done (build 3772); `VND10-A3` six address-keyed caches without a witness (the maintainer's call: it reopens A10); `VND10-A4` ✅ done 2026-11-19 (the rig prints the write sites and a control covers `4b31c34`'s delta; new-format hashes in `vendor-pin-reviews.md`). zydis HOLD and patternsleuth reviewed through `8e0c071`, both recorded. | `dll/src` `tools/verify` |
| 🆕 `[RESCAN-INIT-THIRD-RECOVERY]` | IDEA | ⏸ **Not now** (the maintainer, 2026-11-20). Run the replace's collect-and-choose as a third Count == 0 recovery inside UE5_Init, before the offsets probe: no decoy session to undo, and the decoy would not come back each launch. Against it: the whole-.data sweep (13.5 s on DumperTest) on every init that ends with no objects -- mostly an engine injected before it booted, where it could also replace a right but empty array. If a title needs it: first tell a decoy from an unbooted engine (GNames' entry count, say); a cheaper alternative is to record the .data slot that pointed at the replaced array (an RVA) in the hint cache and try it first next launch. | `dll/src/Frieren.cpp` UE5_Init |
| ✅ `[UE58-ADJ14-PREALLOC]` | LOW (needs gc.PreAllocateUObjectArray), read from source; pinned by a synthetic 5.8 array in dll_core_test, not measured on a game | ✅ **Done 2026-12-29, red then green; in build 3839.** ValidateGObjects refuses the address of a 5.8 NumElements (`IsUe58ElementCount`), so both arms miss and the scan goes on to the next row; the pins and Himmel.h say so. The GObjects rows with adjustment -0x14 (`GOBJ_DI427_3`, `GOBJ_G427_2`) target ObjObjects.NumElements, which 5.8 moved from ObjObjects+0x14 to +0x08, so on 5.8 the adjusted candidate is base-0x0C (a miss) and the direct arm then offers NumElements itself, base+0x08. On a default-config array that misses too; on a preallocated one Tier 1's `Flat-Base` row takes it -- PreAllocatedObjects (+0x18) read as a flat item array, ObjLastNonGCIndex (+0x24) as its count -- so the row hands over base+0x08 with the frozen disregard-for-GC count. Reached when `GOBJ_ES53_1` and `GOBJ_V10` miss and `GOBJ_DI427_3` (115) hits. Pinned as today's result in dll_core_test's UE58-ADJ10 block (the `-0x14` pins, and "+08" in 5.8's preallocated mask) so a fix moves it on purpose. Himmel.h's UE 5.8 paragraph says -0x14 still lands on ObjObjects on 5.8. | `dll/src/Genau.cpp` ValidateGObjects (Tier 1 `Flat-Base`); dll_core_test's UE58-ADJ10 block |
| ✅ `[MCP-DROP-GLOBAL-CANCEL]` | LOW, lead (Stage D review) | ✅ **Done 2026-12-29, red then green; in build 3839.** A client's leaving raises its own connection's cancel and nothing else, so the owed-cancel bookkeeping (`PerCommandStillOwed`, `m_cancelOwners`, `ReevaluatePerCommandCancel`) is gone: every pipe handler, and the workers it starts, read their own flag. The background scan already ran free of any client. A dropped pipe connection raises the process-wide per-command cancel (`Tot::RequestPerCommand`, in Fern's monitor) until its orphaned handler unwinds; every thread not bound to a connection reads it, Cheat Engine's remote export calls among them, so one running at that moment returns truncated. The MCP server drops its connection only on a timeout or a client cancel. Fix: raise the global only when unbound work is running. | `[PIPE-PER-PROCESS-2026-11-06]` Stage D, "Open, LOW, found by that review" |
| ✅ `[SENSE-COUNTERS-PROCESS-WIDE]` | LOW, lead (Stage D review) | ✅ **Done 2026-12-29:** `Sense` counts per client process too, and the PERF line asks for its own process's commands (`own_commands`). The dispatch counters behind `get_diagnostics` (`Sense`) are process-wide, so the UI's PERF line for an operation counts the MCP server's commands that ran meanwhile. | `[PIPE-PER-PROCESS-2026-11-06]` Stage D, "Open, LOW, found by that review" |
| ✅ `[LW-REFRESH-STATUS-DUP]` | LOW, measured live | ✅ **Done 2026-12-29, red then green; in build 3834.** Found 2026-11-20 by `[LIVEPASS-2026-11-20]` (AOT UI 3776, DumperTest Shipping, `Arr_Churn` drilled at 5,004 elements). Moving the Array Limit slider three steps in a row left Live Walker's status line reading *"Showing the first 4,096 of 5,004 elements — this view is capped at 4,096 per fetch. — Showing the first 4,096 of 5,004 elements — …"* (twice; eight steps gave three or more), until a later Refresh. Each step runs `RefreshAsync`, which calls `ClearStatus()` and then, in the container branch, writes `StatusText = BesideStatus(StatusText, status)`; its `Superseded()` checks only for navigation (address, crumb count, crumb identity), not for a newer Refresh, so Refreshes in flight together each append the same clause after all of them cleared. Crumb and header are right. **Fix:** let only the newest Refresh write (a refresh generation checked beside `Superseded()`), or write the container clause in place of an earlier copy of itself. Red test: two overlapping refreshes of one container view leave the clause once. | `ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs` `RefreshAsync`, `ApplyOwnerReadingAsync` (`BesideStatus`) |
| ✅ `[FTEXT-DISPLAYED-2026-12-23]` | MED (found with the Everspace 2 PDB) | **Done 2026-12-24, red then green (`ubel_walk_test` word.text.*); in build 3825.** A localized text showed its English source, not what is on the screen: 282 of 282 sampled in Everspace 2 in Traditional Chinese. Live: 2,816 of 2,816 sampled texts now read as displayed; the UE 4.27, 5.1 and 5.8 fixtures have none that reads empty while its data holds a string. Not checked live: a string-table text on any version (no fixture has one), and a translated text on UE 5.0 to 5.4 and UE4. |
| ✅ `[DATATABLE-SUBCLASS-2026-12-23]` | LOW-MED (same source) | **Done 2026-12-24, red then green, build 3825.** The rows of a CompositeDataTable or MirrorDataTable were refused. No live table of that kind was at hand. |
| ✅ `[GNAMES-STRINGREF-FINDS-NOTHING]` | LOW (same source) | ✅ **Done 2026-12-29, red then green.** The search now follows the call after the word into `FName`'s constructor, and one call deeper. Measured offline on nine builds with a PDB (UE 4.23, 4.27, 5.1, 5.4, 5.6, 5.8, 5.9, two of Everspace 2): the pool's address was never beside the word; it is in the constructor on seven and one call deeper on Everspace 2. What was filed: The string-reference fallback for GNames found nothing on any Everspace 2 build. It runs only when every pattern failed, and the pointer scan follows it. Fix or remove. |
| 🆕 `[PDB-ORACLE-IDEAS-2026-12-24]` | ideas | ⬜ What the Everspace 2 PDB could still be used for: (1) every `NewProp_*` symbol is a reflected property, so reflection can be checked with no game running; (2) the fields a native function really uses, as a scale for the native analysis; (3) the precision of each Guess? type (now: Float 95%, Pointer? 56%, Int32? 74%, the rest mostly bytes no type claims); (4) a string-table text in DumperTest58, so `[FTEXT-DISPLAYED]` has a live host. |
| ✅ `[POINTERS-DISCONNECT-STALE-ERROR]` | LOW, measured live | ✅ **Done 2026-12-29, red then green; in build 3834.** Found 2026-11-20 by `[LIVEPASS-2026-11-20]` (AOT UI 3776, DQ XI S): the System tab's red DLL error from one game process -- a refused override, *"DLL error: UE 4.17 does not fit this game … The override was not applied."* -- was still shown after that game was closed and a NEW process of it was connected, above a card that now read a different state, until the next override choice cleared it. `PointerPanelViewModel.ClearOnDisconnect` resets `HasData` and the scan strip but never calls `ClearError()`; `[CLASSSTRUCT-DISCONNECT-ERROR]` (fixed 2026-10-27) was the same shape in the Class/Struct panel. **Fix:** call `ClearError()` in `ClearOnDisconnect` (it has no setter that talks to the DLL). Red test: an error set, then `ClearOnDisconnect`, leaves `ErrorMessage` empty. | `ui/UE5DumpUI/ViewModels/PointerPanelViewModel.cs` `ClearOnDisconnect` |
| ✅ `[RADAR-REFINE-HOLDS-MU]` | LOW, lead (read from source 2026-11-20) | ✅ **Done 2026-12-29, red then green; in build 3837.** `Radar::SessionManager::RefineWith` and `GroupSessionManager::RefineWith` run the refine callback (`Aura::RefineCandidates` / `RefineGroupCandidates`: no cancel, no deadline; a group session can hold 4M leaves) under the manager-wide `mu_`, so while one client refines, every other client's Begin, query, view, refine or End on a session of that kind waits, and so does a departing connection's `DropOwner`, with Stop's drain behind it -- the MCP server's `read_value_scan_refine` stalls the UI's Value Search paging. **Fix:** hold sessions as `shared_ptr`, look one up under `mu_`, refine under a per-session mutex. | the Stage C review notes (a machine-local scratch file, deleted once these were filed, 2026-11-20); `Radar::SessionManager::RefineWith`, Fern's `CMD_REFINE_VALUE_SCAN` / `CMD_REFINE_GROUP_SCAN` |
| ✅ `[NAMECACHE-LONG-CLIENT-UNBOUNDED]` | LOW, lead (read from source) | ✅ **Done 2026-12-29, red then green; in build 3836.** Bounded at 1,000,000 names. `Ubel::GetName` adds one entry per UObject address it names, with no bound, and `Ubel::ClearNameCache` runs only when the LAST client leaves (`Fern::HandleConnection`), at Stop, at `begin_snapshot` and at a fresh scan. While a long-lived client stays connected (the MCP server keeps one connection per session), a UI that disconnects and reconnects no longer clears it, so it grows across UI sessions; its own comment sizes it at about 150-200 MB on a 2M-object game. **Fix:** bound the cache on its own terms (clear it past an entry cap). | the Stage C review notes (a machine-local scratch file, deleted once these were filed, 2026-11-20); `Ubel::GetName`, `Ubel::ClearNameCache` |
| ✅ `[PIPE-HOLDERS-PARTIAL-UNSAID]` | lead, unrated | ✅ **Done 2026-12-29, red then green; in build 3837.** With no new token: the ones missing are counted in the line's `more=N`, which every reader shows beside the names. When another copy holds every instance the list is empty and the readers still say nothing (`[PIPE-HOLDERS-NONE-NAMED]`: ✅ **Done 2026-12-29, red then green; in build 3838.** They name the other copy, and how many connections are in use). `Fern::SnapshotHolders` lists only this DLL copy's `m_conns`; the at-capacity line (`Fern::AcceptLoop`) and `Voll::HoldersJson` say so only for entries cut by the line budget. An instance held by a second UE5Dumper copy serving the same name, or a connection between its erase and its close, is left out silently, while the UI's busy message (`str.Connect.BusyHolders`) and `pipe_client.py` present the list as the full set. **Fix:** when fewer holders are listed than the cap in force, add a "K of N listed" token, mirrored in Constants.cs and `pipe_client.py`. | the Stage C review notes (a machine-local scratch file, deleted once these were filed, 2026-11-20); `Fern::SnapshotHolders`, `Voll::HoldersJson` |
| ✅ `[SEETHRU-PIERCE-LAST-WRITER]` | as intended (maintainer, 2026-12-30) | ✅ One depth, and the last one set counts for every holder. See-through has had several owners since Stage C but keeps one depth: `Schlacht::SetPierceCount` writes the process-wide count from `CMD_SEE_THROUGH_SET` (when the request has `count`) and from Mimic's `HandleSeeThrough` on every CE toggle, so with CE's record and the UI both holding it, whichever wrote last decides how many occluders are hidden for both (the MCP server sends no count). That is the design: there is one view to clear, and whoever sets the depth last is looking at it. | the Stage C review notes (a machine-local scratch file, deleted once these were filed, 2026-11-20); `Schlacht::SetPierceCount` |
| ✅ `[CPP-TEST-TARGET-GAP-2026-11-23]` | test debt, closed 2026-12-23 | At the time, 21 of the 33 `dll/src` .cpp files reached no C++ test target, and sessions read that as "untestable": about 190 C# tests in 21 files pin their source as text (Fern.cpp 124, Frieren.cpp 108, Schlacht.cpp 59, Mimic.cpp 34, Stark.cpp 30, Dunste.cpp 29, Methode.cpp 25, Solitar.cpp 25), five fix lists accepted mutation survivors "by construction" (Fern's publish, serialisers and keys; Wirbel's capture), and `[UE410-2026-10-08]`'s glue is "checked by build and reading". A text pin proves the text, not the behaviour. **Fix:** add the files to test targets one at a time, red then green, and replace each file's text pins with behaviour tests; start where the dependencies are fewest (Methode, Solitar, Dunste, Mimic); Fern.cpp needs a pipe / JSON harness of its own. CLAUDE.md's rule "Everything testable is tested" (2026-11-23) stops new ones. **Progress:** ✅ Methode.cpp, 2026-11-23: `methode_plugin_test` drives the Cheat Engine plugin through a fake Cheat Engine (61 checks; negative controls: identity by file name only fails 18, no ambiguous branch fails 5), and its three dialog text pins are gone. Found on the way: the test executables loaded our version.dll proxy from `build\dll\` (working-lessons §3.xg), fixed. ✅ Solitar.cpp, 2026-11-23: `dll_core_test`'s GODMODE drives God Mode over a fake world chain (22 checks: a packed bool's siblings kept, a native bool written 0x01 / 0x00, the re-assert, the debug-camera hop, targets read again when the family epoch moves; negative controls: a whole-byte stamp fails 6, targets keyed by the class alone 1, no hop 2), and its three text pins are gone. ✅ Dunste.cpp, 2026-11-23: it keeps file-local copies of the pawn chain that Solitar.cpp keeps too, so it cannot join dll_core_test's single unit; `ue5_testcore` builds the core files as a library and `dunste_fly_test` compiles Dunste.cpp against it, with a fake world and a fake game thread (57 checks: refusals, a MovementMode write that fails on enable or on the restore (a read-only view of a section; Macht raises a read-only page), enable / hold / hover, Noclip's one SetActorEnableCollision call, the disable's restores, a restore deferred while the game thread stalls, the restore a refused enable re-arms, a queued call, a refused one and its back-off, the knobs; negative controls: no re-arm fails 2, every outcome committed 1, a stall not looked at 3). Its re-arm text pin is gone. The next modules with copied helpers link `ue5_testcore` the same way. ✅ Mimic.cpp, 2026-11-23: `mimic_mailbox_test` #includes it, links `ue5_testcore` and serves commands into mailboxes in its own memory, with the C ABI and the gameplay modules faked, the hold ledger real, and a reflection fixture (Fx: one name table, one object array) for the lookups and invokes (255 checks). Blocks: the dispatch and the init gate; holds; the debug camera's texts; TELEPORT, all 15 ops; FINDLIST -- lookups by derivation, listings and their pages, a freeze pool with no template under either cap, QUERY_PTR; INVOKE -- refused before the conversion and the call when it cannot be sized or is not the instance's own, routed by the function's own flags, a template warned; INVOKEHELD -- the camera's own function changed as CE's, a busy lock not waited for; INVOKEOWNER; WINDOW -- the second look at DONE beside a live command, through a seam into Mimic.cpp's sleeps; BOX -- every command answered in the mailbox it came from while this copy's own holds a decoy; LIFECYCLE -- the real polling thread over this copy's mailbox and two it took over, mirrored, stopped for a hand-off (every byte kept) or an unload (cleared), restarted. Negative controls: 46 TELEPORT, 36 FINDLIST and 35 INVOKE and 58 WINDOW / BOX / LIFECYCLE mutants, every one detected. Of the 20 C# reads of Mimic.cpp's text, 4 stay, each saying why: a comment's wording, the order of two loads around a fence, a cache argument, and the own-mailbox rule for a handler added before BOX has a row for it. ✅ Stark.cpp, 2026-11-23 / 2026-11-24: `stark_dispatch_test` #includes it with MinHook and Falsch.cpp linked, and drives the invoke queue and the game thread's side in its own process -- callers on threads of their own, a fake game thread entering the detour, ProcessEvent a recording fake (71 checks: a queued invoke run on its own copy or the caller's buffer, a timeout that stays queued and runs on its original parameters, abandoned and claimed requests, if_free decided under the lock, counted until answered and settled once before the caller wakes, one request at a time and no nested drain, a departed owner's drop, a shutdown that cuts the wait only on a stalled game; the game thread's fires counted apart, liveness, the own-call mark per thread, faults contained, the profiler fed and a throw contained, the worker-thread skip, the pick and its validation). Negative controls: 57 queue and 43 thread mutants, every one detected. Its queue and own-call text pins are gone but one: a pop outside the lock is a data race only. The MinHook install followed on 2026-11-24, with real hooks: a synthetic main image placed where the test chooses, address-space fixtures that take every block start within MinHook's +-1 GB reach or leave exactly one free, an address space the test writes behind the VirtualQuery seam, seams for GetModuleHandleW and the clock, a probe of MinHook's lock, a count of MinHook's thread freezes, and NtQueryVirtualMemory hooked to lie about one page (62 checks: the install and its refusals; the held block taken once, under MinHook's lock to its last line, MinHook initialised by it, never enabled, disabled or queued, each candidate's 64 bytes read by Falsch with every page rule, a refused entry point falling back; a real hook taking the holder's target only after the vet, the held block untouched by a refusal; the main image's header read whole, every readable protection accepted, a guard or a fault contained; the reach warning's edges; the window clamped at both ends of the address space, each occupant by type, a sub-granule gap, its stop reasons, its exact 2000 ms budget, its throttle, its live picks bounded as MinHook's are, its LastError read straight after MinHook's call, with a dynamic-code policy refusing MinHook's block; whether the held block was needed, walked from ProcessEvent to both ends of its window; a soft removal enabling nothing; the shutdown). Negative controls: 115 mutants of the MinHook glue, every one detected: 64 from the design, then 29, 9, 7 and 6 from four rounds of critics, each asked for an edit that breaks what a deleted pin protected while every check stays green -- every edit they named became a check and a mutant. Found on the way: MinHook's private heap, made by the first MH_Initialize, can take the free granule a fixture opened for the first block, so the fixtures initialise MinHook first. The 9 C# pins are gone, or keep only their Heiter / Falsch / dll/src-wide halves. ✅ Schlacht.cpp, 2026-11-24: `schlacht_seethrough_test` #includes it and drives See-through over a fake world, with a fake engine that records every game-thread invoke and answers what the test scripted, and a seam that makes the deferred restore poll every 50 ms and give up after 1 s (340 checks: the refusal at enable of a build without a producer, the class asked by its path, the LineTraceSingle buffer at UE4 and UE5 widths, the chain from GWorld to the camera, the FHitResult read, the hide / un-hide diff and the pierce loop, what each hide code does to the record, an invoke that did not run never costing it, enable, disable, the deferred restore and its give-up, the hand-off between copies, the owners, the status, the worker, a shutdown; no invoke under s_mutex, and the lock order). Negative controls: 139 mutants, every one detected. Of its 9 C# tests, 4 are gone and 5 keep only their Fern / Frieren / Land / Wirbel halves, but one narrow pin: a running flag stored just past its lock's closing brace has no call a fake can see. The ray runs from the camera along the view, not to the pawn as two file headers said; they say so now. ✅ Wirbel.cpp, 2026-11-24 / 2026-11-25: `wirbel_teleport_test` #includes it and drives Teleport over a fake world -- a UE4 (float) twin of the controller, pawn, root, movement and camera beside the UE5 one, decoys ahead of every lookup a substring or a first match would get wrong, a world whose every field has an offset of its own, memory that cannot be read and a read-only view that cannot be written -- with a fake engine that records every game-thread invoke and whether the op lock was held, and answers what the test scripted (1684 checks: the GWorld chain, the instance-scan fallback and the debug-camera hop; the pose read, attached or not, and the movement state; the trainer offsets and their partial failures; the camera POV, its getters and its raw cached read, with a class in the struct slot ahead of the struct; the move, its packing at both widths, the component setters, the raw write, the deep force and the CMC freeze; the marker, undo and BugIt slots and their map and parent-relative refusals; the cursor and relative teleports; the mouse cursor and its input mode; the C ABI's null outputs; every export that takes the op lock blocked behind a held jump, and the slot copies made under it). Negative controls: 434 mutants of Wirbel.cpp, 433 detected: 328 from the design, then 30, 24, 14, 13, 17 and 8 from six rounds of critics, each asked for an edit a game would see while every check stays green -- every edit they named became a check and a mutant. One survives: ClearMarker's op lock taken and released before its clear: no seam can stop a thread inside that write short of a hardware watchpoint, which means suspending a thread and rewriting its debug registers. Of its 6 C# tests, one is gone and 5 keep only their Fern / Frieren / other-module halves, or the C# side of the code. The mailbox test's fake said the real TeleportRelative leaves the landing pose alone when it cannot tell where the pawn landed; it writes the parent-relative numbers there, and the comment says so now. ✅ Edel.cpp, 2026-11-25: `edel_target_test` #includes it and drives Current Target's detection over a fake world -- decoys ahead of the local controller and in front of every field a substring or a first match would get wrong, every field Edel reads at an offset of its own, memory that cannot be read, a UProperty twin, and a page that raises the per-command cancel in the middle of a run (636 checks: the candidate clamp, the GWorld chain, the instance-scan fallback and the debug-camera hop, the pawn, the exclusions, the class and outer-chain classifiers, the scores and keyword tables, the candidates' fields, dedup and order, the edge cap at all three call sites, the component scan and its budget, the cancel, the sort, the auto-pick margin, every log line and note word for word). Edel makes no invoke and takes no liveness gate, so neither is defined: an edit that adds one fails the link. Negative controls: 190 mutants, every one detected. 174 came from the design, 4 from its critic and 12 from a round of critics hunting edits a game would see while every check stayed green; each of those became a check, among them a table that names a field after every keyword of both tables. Of its 2 C# tests, one drops Edel from its file lists and the other keeps only the tab label the note names. ✅ Hemmung.cpp, 2026-12-12: `hemmung_time_test` compiles it against `ue5_testcore` (its pawn chain is the file-local copy Solitar.cpp keeps too) and drives Time Dilation over a fake world (183 checks: the refusals, the world lever's chain and its scan fallback by derivation past a class default and a look-alike class, the pawn lever's chain, AcknowledgedPawn, the debug-camera hop by derivation and a controller that only has a field of that name, the exact field over MatineeTimeDilation, a reflected offset before the object, a near name that is no float, a float that cannot be read, the clamp, the base and its 1.0 fallback, the re-assert and its tolerance at 0.5 and at 50, the drift log's first five and its numbering per worker, an owner change met by the worker or by a Set first, two levers, a reset with the owner gone, a write that fails on the Set and on the restore, float and double fields, the snapshot, the worker thread ended by the last reset, a shutdown and one called off). Negative controls: 61 mutants, every one detected: 47 from the design (3 survived, each now a check), 14 from one critic round. Not testable without a seam: the critic's three lock edits (a Set or Reset without the worker lock, a tick without the state lock) are races no single-threaded check sees. Its two C# text pins are gone. Found on the way and fixed in build 3796 (`[HEMMUNG-VALUE-FIELD-OWNERGAP]`, red then green, 198 checks; 5 more mutants, each undoing one fix, all detected): a NaN request was held at 100x and an infinity at 100x or 0 (the clamp's `min` / `max` keep their first argument), now refused; the world lever took a class whose only float was `MatineeTimeDilation` and the pawn lever any float whose name contained its own (the near-name match), now only the exact field, as a 4-byte float or an 8-byte double; a Reset within one tick of an owner change restored the old owner's base onto the new one, now it writes only the owner the base was read from. ✅ Laufen.cpp, 2026-12-12: `laufen_movement_test` compiles it against `ue5_testcore` (its pawn chain is the file-local copy too) and drives Movement Tuning over a fake world (281 checks: the refusals, the chain, the scan fallback and the debug-camera hop, AcknowledgedPawn, the knob table and its exact and near names, a near name that passes over a non-float to a float, the clamp, the base refusal, the percent entry point and its off window to its edge, the jump's square root, the re-assert of every knob and its tolerance, knobs not held left alone, the drift log, a respawn onto a pawn that reads 0, negative or infinite, a Set that meets a new pawn first, a refused Set on a held knob, the gravity direction -- its normalisation, its off sentinel, its tolerance, its captured default -- float and double fields, a reset with the pawn gone, a write that fails, the snapshot and GetKnob with the pawn gone, the worker thread's lifetime, a shutdown). Negative controls: 104 mutants, 103 detected: 82 from the design (3 survived; two became checks, one is equivalent: a reset of a knob not held reaches only an INFO line), 17 from one critic round, 5 undoing the fixes below. Its three C# text pins are gone. Found on the way and fixed in build 3797 (`[LAUFEN-VALUE-FIELD-OWNERGAP]`, red then green): a NaN multiplier or percent was held at 10x, an infinity at 10x or 0.1x, a negative jump percent at 10x (the square root of a negative), and a NaN or infinite gravity-direction component wrote a NaN vector -- all refused now, the negative jump floored; a knob's exact name was held whatever its type or width, now only a 4-byte float or an 8-byte double; a reset within one tick of a respawn restored the old pawn's base onto the new one, now it writes only the pawn the base was read from; the snapshot read a held direction as off while the pawn was gone; a gravity direction read as zero length, NaN or infinite was captured as the default and written back by the reset, now straight down replaces it. ✅ Solide.cpp, 2026-12-22: `solide_force_test` compiles it against `ue5_testcore` (its pawn chain is the file-local copy too) and drives Force and the stealth-meter finder over a fake world (535 checks, also under ASan: the refusals, every numeric type at its width and range, packed and native bools, strong, stock-weak and refused pointers, the pool by derivation without templates, the worker, an armed hold, a spawn, a dead object's address, index and name reused, re-arms, refused re-arms, the cap of 256, a client that leaves, one to three overlapping holds, the drift log, one worker's lifetime, failed writes and restores, unreadable memory, a shutdown; the meter's ranking, bounds and pawn chain). Negative controls: 135 mutants, 131 detected; of the four left three change nothing visible, and the hundredth drift's log line would take a 30 s run. Its text pins are gone but two: the outer memo, a cache that changes no answer, and the UI's list of numeric types beside the DLL's. Found on the way and fixed in build 3810 (`[SOLIDE-HOLD-GAPS-2026-12-22]`, red then green, three review rounds): see that build's dev-log entry. Two rows filed for what belongs to other modules: `[REENABLE-HOLDS-NO-WORKER-2026-12-22]`, `[REFUSED-FORCE-TAKES-OWNER-2026-12-22]`. ✅ Land.cpp, 2026-12-22: `land_handoff_test` #includes it and lets one copy of the dumper take over from others in its own process; the others are a small DLL loaded under six names, so the module list, its order, the exports and the VERSIONINFO are the loader's (121 checks: which copies, the pass, its waits and locks, a copy itself taken over, the mailbox, the actors See-through left hidden, the exports' forwarding). Negative controls: 114 mutants, 113 detected, the last changes nothing. Its text pins are gone. Found on the way and fixed in build 3813: `[LAND-HANDOFF-GAPS-2026-12-22]`. ✅ The four proxy forwarders, `Lugner*.cpp`, 2026-12-22: `proxy_forward_test` builds each proxy from its own source, `.asm` and `.def` against a stand-in for the system DLL whose every export records the registers and stack it was called with, and calls every forwarded export through it (199 checks, also under ASan: each argument whole, the return value, the target by name and by ordinal, the caller's registers, a call before the C runtime is up, a system DLL that is missing or lacks an export, two callers at once, a call from another DLL's entry point while the first is loading). Negative controls: 109 mutants; the two left hold a lock only around the load, which a test cannot tell from the loader's own. Found on the way and fixed in build 3814: `[PROXY-BYHANDLE-PTR-2026-12-22]`. ✅ Heiter.cpp, 2026-12-22: `heiter_entry_test` loads DLLs whose DllMain is Heiter.cpp's, injected and proxy flavour, so the loader runs it under its own lock (100 checks, also under ASan: what starts, in which order and on which thread; Cheat Engine and the UI as the host; a held pipe, a real one included; a second proxy; threads, a mutex and a pin that fail; a throw; a shutdown during every wait). Negative controls: 64 mutants, 62 detected, the last two change nothing visible. Its text pins are gone. Found on the way and fixed in build 3814: `[START-UNDOES-SHUTDOWN-2026-12-22]`. ✅ Sense.cpp and BuildStamp.cpp, 2026-12-22: `sense_stats_test` (32 checks, also under ASan; 42 mutants, all detected). Fixed on the way, in build 3816: a dispatch time of weeks wrapped at 21 days, and on a machine with more than 64 logical processors the CPU figure could read past 100%. ✅ Frieren.cpp, 2026-12-22: `frieren_export_test` #includes it, links `ue5_testcore` and drives the C ABI, the scan's publishing and the session's start and stop over a fake world. Found on the way and fixed in build 3816: a scan cut short left its pointers published, so the mailbox and the UI took the session as scanned; a throw during a start left the mailbox at RUNNING; the start wrote RUNNING after it let the start lock go; `UE5_StopPipeServer` did not end a start that waits for the pipe, and a stop's flag ended the next one's wait; and a name cut to the caller's buffer could end inside a character (Wirbel's map name and Mimic's function names too). 357 checks, over four more blocks written for what its mutants got past. ✅ Fern.cpp, part 1, 2026-12-23: `fern_pipe_test` #includes it and talks to it as clients do, over real pipes, with the scan, the hook and the feature modules faked and the hold ledger real (526 checks: the lines, the connections and what a departing client gives back, the stop, the holds' owners, the debug camera, watches, scans and rescans, the version override, the engine state, the gameplay commands). Found on the way and fixed in build 3816: see that build's dev-log entry. ✅ Fern.cpp, part 2, 2026-12-23: the commands that read a game, over a game made in memory and the real Aura, Ubel, Serie, Radar and Linie (916 checks, also under ASan: objects, classes, instances and their fields of every kind, long and lean, value and group scans, lookups and paths, `write_mem`, invokes, data tables, snapshots, the call profiler and its trace). Found on the way and fixed in build 3817: see that build's dev-log entry. 15 more C# text pins are gone. ✅ **Closed 2026-12-23:** all 33 files reach a C++ test target, and every file has had a mutation round, its survivors read (whole files by `tools/verify/mutate_cpp.py`, working-lessons §1.15; Heiter, Sense, BuildStamp and the proxies by a list of their own): what is left is guards against a cut-off, limits, waits and log lines. Fern.cpp's own round: 4,354 mutants, 3,782 noticed; the last one read found `[UNREAD-FLAGS-CALLED-2026-12-23]`. The faults the reviews and rounds found are the rows tagged 2026-12-23. Coverage is not proof: a new decision still brings its own check. Follow-ups the files left, none of them planned: Edel.cpp had one round of survivor-hunting critics (12 found, all killed), where Wirbel.cpp needed six before they ran dry (30, 24, 14, 13, 17, 8), so more rounds would likely find more. ✅ Fly's and God Mode's choice of controller, 2026-12-23: `dunste_fly_test` CHAIN and `dll_core_test` GODMODE drive the scan fallback and the debug-camera hop, and their text pins are gone. Found on the way and fixed (`[FLY-SCANNED-PAWN-2026-12-23]`, red then green): where only the object array gives the player's controller, Fly was switched on and then held nothing, and its OFF left the pawn flying while it reported off. | CLAUDE.md ## Code Changes; working-lessons §7.3 #6 |
| ✅ `[FIXED-ARRAY-REST-2026-12-23]` | LOW (known gaps, left out of the row above) | ✅ **All done 2026-12-29, red then green; in build 3842.** As found, still the first value alone, or no count: (1) ✅ the SDK header writes one member and padding for an array property (**done 2026-12-29**: it writes `Type Name[0xN];`); (2) ✅ Dump Explorer and Compare did not keep `array_dim` (**done 2026-12-29**: the type reads `IntProperty[3]`, and a changed count is a moved field where both files were written by a build that says it); (3) ✅ DataTable rows (**done 2026-12-29**: each value is a column of its own, in the export and in Class Pivot); `ue5_dissect.lua` has a row for each value (the new export `UE5_GetFieldArrayDim`), Property Search lists one (so Freeze, Copy Offset and Force act on it), a hold takes `Stats[2]`, and a cheat table from Interesting Properties has a record for each; (4) a field grant can name one value; (5) Native write sites map a store to the value it is in. At most 32 values of an array are listed by a search or get a record, 64 in the dissector; each says so. |
| ✅ `[LAND-HANDOFF-GAPS-2026-12-22]` | MED (found by Land.cpp's first C++ test and its critics) | **✅ Fixed 2026-12-22, build 3813.** One copy of the dumper taking over from another: (1) a hand-off whose thread could not start, or that the earlier copy refused, was recorded as taken over and never asked again, and the pass went on to the mailbox of a copy that one may serve; (2) a hand-off that crashed left a mailbox saying READY with nobody polling it; (3) three copies, the first a build without the yield: taken over while that one shut down, its mailbox said IDLE and the last copy left it; (4) a copy unticked during its scan or its take-over pass still took a serving copy over, started its pipe and said READY with no mailbox poller; (5) a copy started again beside a later one polled a mailbox that one serves. Three review findings on the first version of these fixes were regressions of it (a re-tick lost while a cut-short scan unwinds; a mailbox dropped for good; the wait of a script polling that start) and are fixed too. Live: register row of the same tag. **Left as it is:** an earlier build's mailbox served by a later copy is not picked up by a middle copy that still runs when the later one is unticked; starting the middle copy again picks it up. | `Land.cpp`, `Mimic.cpp`, `Frieren.cpp`, `Routine.h` (`OneStart`); land_handoff_test, mimic_mailbox_test LIFECYCLE, dll_helpers_test |
| ✅ `[TPCOORD-DIST-STALE-2026-12-30]` | LOW (seen live 2026-12-30) | **Done 2026-12-30, red then green, in the build after 3847.** With the pose poll off, a teleport from the app left the pose card and the Coordinate Library's distances at the old place: an entry just landed on still said 200 uu. Every teleport that moves the player now reads the pose again: library, marker, last, cursor, coordinates and BugItGo (the directional one already did). |
| 🆕 `[CEXML-DISCRETE-PORT-2026-12-13]` | unrated (ideas) | discrete-public's Copy CE XML / Copy CE Field work of 2026-12-13 (its builds 1601-1613), weighed for this tool. ✅ 1. A character XML 1.0 forbids in game text reaches a table as `\uXXXX`: build 3798, `[CE-XML-FORBIDDEN-CHARS]`. ✅ 2. **Count records** (build 3800, `[CEXML-COUNT-RECORDS]`): a TArray's `Num` (+0x8), a TMap's / TSet's `Num` of its element array (+0x8) and `NumFreeIndices` (+0x34, the offsets `Macht.h` reads the header at; the live count is the difference, which CE cannot compute, so both). The maintainer, 2026-12-13: label them in the Description as not to be edited ("Num (read only - do not edit)" or the like) -- a `Num` written past `Max` crashes the game -- rather than build a read-only mechanism. Beside the fabricated slots, they tell the user which rows are live. ✅ 3. **Find entry** (build 3801, `[CEXML-FIND-ENTRY]`): with the Options switch on (off by default), Copy CE XML / Copy CE Field put an AA record first in each array, map, set and DataTable group. Ticked, it asks for text, selects the first record after it in its group whose name or value holds it (any case; a drop-down item's name counts, a leading `[N]` index label does not), ticks and opens the groups on the way, and unticks itself; it finds its group through `memrec.Parent`. A flat list of numbers, strings or enums with at most the skip count of rows (8 by default, padded rows counted) gets none. The maintainer tested discrete's by hand on 2026-12-13 and it works; its Lua pasted onto a node that had none worked there too. Ours runs on `lua53ce` against a model of the address list, a copy pasted into another group included. The maintainer ticked it in a live CE table on 2026-12-18: build 3801 found the record but lost the selection to CE's own click handling; build 3802 (selection from a timer) tested OK. ✅ 4. **Pad by the live count** (build 3804, `[CEXML-PAD-ROWS]`): an Options switch (off by default) pads each container Copy CE Field copies to twice the smallest power of two that holds its items, at most 512, instead of to the slider's one count; and both ways now pad TMap / TSet too, every free slot below the row count included, because `TSparseArray`'s Add takes the free list first. Not checked in a live CE table yet. ✅ `[CEXML-SET-OBJECT-FLAT]` (LOW, read from source; **fixed 2026-12-29**, a set's object pointers now open as an array's do, padded slots too): a `TSet` of object pointers never opens its items in the export although the resolver walks them, because the set emitter writes every element type it has a CE type for as a flat leaf. ✅ 5. **Collapse a pointer to an object of up to N simple fields** (`[CEXML-COLLAPSE-FIELDS]`): the existing "Collapse single-leaf pointers" switch takes a count, 1 to 8 (discrete starts at 2; ours at 1, which still collapses only a pointer to a single shown value; build 3805). Fields the export hides are not counted, an enum row keeps its names, and past 1 an array item's rows take the Record Colors. Checked in Cheat Engine 7.7 on 2026-12-22 (register). ✅ `[CEXML-FLATTEN-ENUM-NAMES]` (build 3806): a flattened struct's enum has its drop-down list, as in its folder. Not ported, already here or Unity-only: one String record per string, map entries named `[i] Key`, the colour Reset, the 4096 cap, the copy status line, gchandle v2, the instance class check, the array header's `max_length`. | discrete-public `20f3caf`..`6bd64d0` |
| ✅ `[CEXML-DROPDOWN-SELF-LINK]` | LOW (found 2026-12-22) | ✅ Build 3806. Cheat Engine finds a `DropDownListLink`'s target by Description, letter case ignored, and the last record of a name answers (`TAddresslist.rebuildDescriptionCache` over a `TStringHashList` made with `Create(false)`). The enum of a container's second item (`State`) therefore linked to itself and showed a number, and any later record of a list's name took the links to it. A record that would repeat a list owner's name is now written with a `.001`, wherever it is; a list is never kept under a type name Cheat Engine leaves out of that lookup (`Short`, `Float`); and the Find entry does not search the added number. Seen in Cheat Engine 7.7 before and after: register row of the same tag. Outside this: ✅ at Drill Depth 0 a struct array's items carried no enum entries and showed numbers (**done 2026-12-29, red then green**: each member says which enum it is, and the walk sends each enum's names once for the array, `member_enums`); ✅ two exports pasted into one table took each other's links when they had a name in common (**done 2026-12-30, red then green**: a list that another record links to has a mark made from its content in its name, `State #4F1C`, and the links carry it; two lists with the same name and mark are the same list; the Find entry does not search the mark). | `RowDescription`, the four record writers |
| 🆕 `[CACHEWIPE-DLL-2026-08-19]` | LOW | ✅ **FIXED 2026-12-23** `4a723481`: a document that does not read is moved aside (`SetCorruptCacheAside`), and the HINTCACHE tests pin it. As found: the DLL still replaces a corrupt hint-cache document with an empty one: `UpdateCacheRecord` in `Flamme.cpp` parses with `allow_exceptions=false`, and a document that is not an object becomes `json::object()` and is published, so every other game's record is lost. The UI half was fixed in build 3262; this half was recorded only in the verification register. | verification-register.md `[CACHEWIPE-DLL-2026-08-19]` |
| 🆕 `[RESCAN-SPARSE-TABLE-2026-11-24]` | ✅ **FIXED 2026-11-24** (test fixture) · ✅ **its lead, a product bug, FIXED 2026-11-24** (`f84c35a7`, build 3780, approved by the maintainer) | `[CEPTR-FAIL-ONCE-2026-11-23]`'s whole chunk did not close RESCAN's setup check "...and its head names objects only here and there": it failed once in ten runs of the 2026-11-23 `dll_core_test` ("0 of 28"). **Measured:** 6 of 50 runs of that exe failed it (0 of 4086, 0 of 1673, 0 of 18, 1 of 1635, 0 of 4074, 0 of 4062), the only check that failed. **Cause, measured:** the sparse structure's chunk table was a six-slot, 48-byte heap block. On that head Aura's +0x00 item pass is weak (past slot 0 every slot holds an object with no class, which reads as bad) and its +0x08 pass finds no object in the chunk, so the last phase of `DetectStrideForCurrentObjOffset` probes the chunk table itself as a flat item array, up to ~28 KB of it: the heap past the block. Three heap pointers there with a two-level class chain were taken as a flat array that named nothing (`Lineal::StrideQualityOk` passes `named == 0`), and the scorer read that heap as items. A new setup check, "...read through its chunk table, not the table read as an item array", whose detail names the layout, failed in 4 of 30 runs (`detected, item 16/24/32/40 at +0x08, flat`): every run the names check failed, and one where the heap happened to resolve enough names. **Fixed:** the table is `OBJECTS_PER_CHUNK` slots, zeros past the six chunk pointers. 0 of 50 runs failed (`dll_core_test` 2025 checks), and the ASan run with its negative control is clean. **The lead, decided 2026-11-24: a product bug, not intended.** With FNamePool up, `DetectItemSize` takes a +0x08 pass that resolved no name outright (`threshold` 3 on the count, `Lineal::StrideQualityOk(0, bad)` true) although the +0x00 pass resolved names. That verdict on objects counted without names is there for a pool whose names do not resolve: both its comments say so, and the flat route for a pool that does resolve, P0-flat, demands two names. Working-lessons §6 settles nothing about it. Once a pass has resolved names, a pass of objects that name nothing is not the item array. It takes a chunk-0 head that the +0x00 pass refuses and that holds no object at +0x08 in 200 probes and 100 deep ones. A real game's master array is densely named at its head and is taken at +0x00 first. The arrays Aura is pointed at while choosing are not (Extra Scan's candidates in `Genau::ChooseGObjectsCandidate`, UE5_Init's heap-fallback candidates), and neither is any array whose first chunk is sparse. There, whatever heap follows the chunk table decides the layout, and `GetByIndex` reads it. **Red test** `62c4f73b`, `dll_core_test` NAMELESSFLAT, owned memory only: three named items among classless ones at +0x00, none at +0x08, three nameless objects past a one-chunk table. Red in 9 of 9 runs, both ⭐ checks `detected, item 16 at +0x08, flat`. Its control (no pass names, so the nameless flat read stays the item array) is green. **Gate** (`f84c35a7`; it changes detection for every game, so it waited for the maintainer, who approved it 2026-11-24): `DetectItemSize` does not take a pass with no resolved name outright once a pass has resolved one. It logs the refusal, and the weak fallback keeps the pass that named (here tentative, at +0x00). With the gate all nine C++ self-tests are green (`dll_core_test` 2030 checks, `dll_helpers_test` 4456, the other seven unchanged). An instrumented run shows it fires in no existing check of `dll_core_test`, `dll_helpers_test` or the three `ue5_testcore` tests, only in NAMELESSFLAT, so no existing check moves. It also closes the original flake: with the gate, and RESCAN's sparse structure put back on its old six-slot heap table for the experiment only, 40 of 40 runs passed. In 5 of them the heap past the table gave nameless +0x08 flat passes of 3 to 142 objects, six per run, and the gate refused every one (without the gate that table failed 6 of 50). **What the gate does not cover:** a +0x00 pass that names nothing is still taken before the +0x08 pass runs (a UE 5.7+ item behind a sparse head), and a flat read whose heap pointers resolve names passes as named. Its live checks are `docs/verification-register.md`'s row for this tag. | this row |
| 🆕 `[CEXML-HANDLE-HOP]` | MED (a wrong CE chain; reported by the maintainer on PUKEY GODDESS SHOT TRICK, 2026-12-11) · ✅ **FIXED 2026-12-11** (red `e3fad473` DLL, `2526dbd2` UI; green: `c87a03d5` and the commit that marks this row; ships in the next build). Review follow-up the same day: a manual drill through a set `TOptional<TWeakObjectPtr>` (its row says only `OptionalProperty`) is marked by the walker (`ptr_via_handle`), and the weak-array and deep struct-element edges are pinned (both mutations caught). Not yet seen on the game: re-run Locate on the bartender and Copy CE XML. | Locate in GWorld followed a delegate binding (`OnUpdatedAlcohol`, a multicast delegate's invocation list) and Copy CE XML turned that hop into an ordinary pointer offset: `0xD0` is an `FWeakObjectPtr` (object index + serial), not an address, so CE showed `??`. The same hole exists for every handle the dumper resolves: weak / soft / lazy pointers and delegate bindings, as fields, array elements or inside a struct element, on a Locate path or a manual drill. Short-term fix (this row): the DLL marks each such edge (`via_handle`), the UI marks the crumb, and every CE export re-roots at the object the handle points to, with a warning, the way an offset-less GWorld actor hop already does. The AA script refuses the GWorld walk through it. | `Aura::EnumerateOutgoingObjectPtrs`, `GraphPathJson.h`; `LiveWalkerViewModel.PathStepToBreadcrumbs`, `CeXmlExportService.AnchorAtLastUnchainableHop` |
| 🆕 `[FINDINST-FNAME-NUMBER]` | LOW, measured live | 🟡 FIXED 2026-12-12, first DLL with it build 3791 (find_instances: red `e8c2b272`, green `783088d4`; the other walks and lookups: red `71d7e144`, green `e19ff932`; `dll_core_test`); not yet seen on the game. Found on PUKEY GODDESS SHOT TRICK (build 3789): `find_instances class_name=BCS_PlayerProgressSubsystem` named its row `BCS_PlayerProgressSubsystem` where Live Walker and `find_objects_with_outer` name the same object `BCS_PlayerProgressSubsystem_2147482475`: `Aura::FindInstancesByClass` decoded the ComparisonIndex alone and dropped the FName number. Now each row's name carries the number, read at the measured `DynOff::FNAME_NUMBER`, and the `name_filter` gate sees that numbered name (a name copied from the walker finds its object; a filter without the number still matches, as before). The `Default__` template test reads a prefix, so a numbered class default object is still skipped. No C# caller compares the name for equality (Instance Finder's keyword box, the DataTable picker, the instance picker, the MCP tool, the legacy live-instance fallback's `Default__` prefix test). The same ComparisonIndex-only decode was swept out of the rest of `Aura.cpp` wherever an object's name is shown or matched: `search_objects` (rows and terms), `FindInstancesDerivedFrom` (rows; `Default__` still a prefix test), `find_by_address`, Find Refs and both container searches (the owner, through one helper), the live-instance pick's log lines, and `find_object`: `FindByName` takes the object whose numbered name is the query and falls back to the first whose name without its number is, so a bare name typed by hand or kept in a script still resolves; `FindByFullName`'s leaf gate compares the numbered leaf, so a path to a numbered object, which never resolved, now does. Left as they are, deliberately: class names (a UClass's FName carries no number), the name-validity probes (they test that a name decodes, not what it is) and delegate function names. **To close:** on PUKEY, Instance Finder for `BCS_PlayerProgressSubsystem` shows `_2147482475`, and `find_object` with that name returns the subsystem. | `Aura.cpp` (FindInstancesByClass, SearchByName, FindInstancesDerivedFrom, FindByName, FindByFullName, FillLookupResult, ReadOwnerNames), `dll_core_test` |
| ⏸ `[CE-WEAKPTR-SYMBOL-LUA]` | LOW (follow-up to `[CEXML-HANDLE-HOP]`; design, the maintainer's idea) | **⏸ PARKED 2026-12-12 (the maintainer): to be looked at later; leaning against it if the table cannot resolve the handle on its own, without the DLL.** The 2026-12-12 understand pass found what it would still need: the DLL to send each handle edge's geometry (an array's stride, a multicast's header pad, a struct member's offset, a delegate's access-detector pad, the TOptional gate), the GObjects layout (objects / count offsets, flat or chunked, item size and object offset, serial offset, packed 5.7+ constants, whether a decrypt function is in use) and a GObjects AOB gated like GWorld's; and a way to pick one binding out of a multicast that holds several of different or the same class, measured for stability across restarts. Without the DLL, the layout must come baked into the table from the session that exported it. Where no raw path exists, the table can still survive a restart: emit a CE Lua block that reads the handle's object index and serial, resolves them through GObjects' chunk table (checking the serial), and `registerSymbol`s the result for the rest of the chain. ⚠ UE 5.7+ packs `FUObjectItem` (`Lineal.h`); the Lua must take that layout from the DLL, not hardcode it. Must follow the CE Lua hygiene rules in CLAUDE.md. Step C of `[HANDLE-HOP-2026-12-12]`, after S and B are verified. Measured 2026-12-12: PUKEY's `OnUpdatedAlcohol` holds 6 bindings, so the element index alone cannot pick the target; check it by class. Needs handle geometry the DLL does not send yet (weak and multicast array edges go out with stride 0 and no header pad; a single weak field drops its payload offset), the same geometry `[BOOKMARK-RERESOLVE-HANDLE-ELEMENT]` needs. v1: re-resolve on enable, `registerSymbol(..., true)`, no watcher timer. | `CeXmlExportService`, `CeLuaHygiene` |

### B. Live checks owed on shipped, unit-tested fixes

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-census-closed-2026-11-20-build-3776.md](archive/todo-census-closed-2026-11-20-build-3776.md): `[INVOKE-NONSTATIC-ON-CDO]`. Grep the tag; tags resolve across files.

- `[FIXPASS-2026-10-27]` batch 1: INV-TOOLTIP-CLIPBOARD,
  QUERYPTR-LOG-ABSENT-LABEL, METHODE-STALE-LOGPATH,
  PIVOT-ARRAY-LOADID (a race, possibly only unit-provable).
- The 2026-10-13/14 pass: ~~CT-FLOOR-208~~ (closed 2026-11-20 `[LIVEPASS-2026-11-20]`), INT8-PREVIEW,
  UE4-USTRUCT-GIVEUP, AOB-SKIP-OWN-DLL.
- `[STARK-DRAIN-OFF-GAME-THREAD]` (MED, build 3664): ✅ (1) the **main-thread fallback** -- **CLOSED 2026-11-20**
  `[LIVEPASS-2026-11-20]` on UE423_Flying Shipping (UE 4.23, 39,225 objects, DLL 3776, injected; no UI):
  `stark_game_thread_drain.py UE423_Flying-Win64-Shipping --gc 20` read `GameThreadDispatch: game thread 41652, the
  main thread (no thread is named GameThread) (176 threads walked)`, then `… kept: 930 hook fires on it in the window,
  0 on other threads`; 20 of 20 `CollectGarbage` invokes answered (returned 0), 0 SEH. (2) one **worker-thread
  skip** seen live, `left N queued request(s) for the game thread`, followed by the request answering as asked.
  Rig: `tools/verify/stark_game_thread_drain.py`; `tools/verify/stark_drain_suspend.py` freezes only the game
  thread while a Debug Camera ON waits, which forces the worker-thread case (2) instead of waiting for it. ⏸ (2) **not reached 2026-11-20** `[LIVEPASS-2026-11-20]` on
  DumperTest58 Development (DLL 3776, UE 508, GameThread named by the engine, validator `kept`, 44 worker-thread hook
  fires in the install window): 1,000 Debug Camera ON/OFF pairs (`--pairs 200`, then `--pairs 800`), 2,000 of 2,000
  invokes answered as asked, 0 SEH -- and no worker-thread ProcessEvent ever coincided with a queued request
  (`worker-thread entries that left queued work`: 0, no `left N queued` line).
- `[BOOL-NATIVE-SEARCH]` (MED): a Freeze from Property Search / Interesting Properties must not write a whole byte
  around a bool. Step 1 closed 2026-11-17 and step 2's Interesting Properties half 2026-11-18 (verification-register.md);
  left: step 2's Property Search -> Freeze half (it needs the AOBMaker bridge, on hold) and step 3 (no host whose
  probe misses: neither stock 5.4 nor DQ XI S).
- Live Funcs: LIVEFUNCS-TIMELINE (a load with little memory free; the load log line was seen 2026-11-20), LIVEFUNCS-STEP2 (UI memory with
  a full buffer; budgets on a busier game), LIVEFUNCS-STEP3 (a frame-time hitch trace; the rig's mutations on a real DLL).
- Teleport: TPREL-ZEROPOSE / FP2 (a relative teleport whose
  landing cannot be re-read says "landing unknown"; hard to stage).
- `verification-register.md` batches: ~~L1 A9~~ (closed 2026-11-17 `[A9-BUDGET-2026-11-17]`); L2 AB12
  (more than 1,024 modules); ~~L8 Z8~~ (closed 2026-11-18 `[Z8-PICKER-2026-11-18]`);
  the b719 freeze on respawning NPCs; ~~FreezeOutcome step 4~~ (closed 2026-08-24 `[AA12-STEP4-TYPO-2026-08-24]`); ~~Locate in GWorld's drill to HP through level-list
  recovery~~ (closed 2026-11-20 `[LIVEPASS-2026-11-20]`); ~~the dinput8 proxy in a game~~ (closed 2026-11-18 `[AD18-DINPUT8-2026-11-18]`).
- Never registered at all: audit #3's 10 UI fixes and about 25 audit #4 fixes rest on unit tests alone.
- `[VENDOR-AUDIT9-2026-11-05]` (build 3687): `[VND9-01]` a REAL soft reference to an actor on UE 5.6+ reads
  `…:PersistentLevel.<actor>` (the width is measured live on 5.6 / 5.8, the display only through a synthetic
  sub-path on 5.4: no fixture field holds an actor reference). ✅ All three seen `[LIVEPASS-B-2026-12-30]`. `[VND9-02]` CE's Structure Dissect shows a UE 5.5+
  Utf8Str / AnsiStr field as a pointer row (needs CE and a class with one); `[VND9-04]` (build 3688) a UE 5.5+ narrow
  string in a TOptional, a struct array and a value search (no fixture holds one; FString's half passed live).
  ⏸ Hunted 2026-11-20 `[LIVEPASS-2026-11-20]` on Star Trek Voyager (UE 506, title screen, 58,050 objects): 0 of 245
  soft properties carry a sub-path, and the only Utf8Str fields are `VerseEnum` / `VerseStruct.QualifiedName` on
  empty class defaults (no AnsiStr), so neither `[VND9-01]` nor `[VND9-04]` has a host there; `vnd9_live.py` off-fixture
  still passed P1 (`SubPathString Utf8StrProperty at +0x10`, measured) and P4 (FIRE's `Conv_IntToString(42)` text).
- No fixture on this PC: UE4-ASSETPTR-EXPORTS (a TMap/TSet of TAssetPtr; a loaded element's label),
  LW-CRUMB-UNDERSCORE (Proxy Deploy drive boxes), W3-XREF-CAP (a 200+ cell), W4-STRIDE-TENTATIVE L33 step 3.

### C. Feature ideas, not defects

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-census-closed-2026-11-20-build-3776.md](archive/todo-census-closed-2026-11-20-build-3776.md): `[DENKEN-WRITE-SITES]`. Grep the tag; tags resolve across files.

- ✅ `[CEXML-SCALAR-DELEGATE]`: a CE table export dropped single-cast delegate fields; only multicast ones appeared. **Done 2026-12-29, red then green:** a single-cast delegate is its bound object's weak pair (8 Bytes, hex), a sparse one its `bIsBound` byte, a `TFieldPath` the field it resolved to; in a DataTable row too.
- `[W4-BOOKMARK-DT]` follow-up: after a restart a DataTable-row bookmark reports the table gone instead of finding it.
- `[CLASSCACHE-FRONTED-2026-09-09]`: no way to force a class layout to be re-read (normal use unaffected).
- CE export drilldown: CSX array-of-struct elements are not re-walked; a "UE FName to String" CE custom type (M–L).
- Snapshot capture of one chosen class's instances.
- `[I18N-READINESS-2026-11-04]`: move the UI's remaining hard-coded English into `en.axaml`, ahead of UI languages. Started 2026-11-05: P1 and P3-P5 are done; P2 (labels that are also values) comes before any option list moves (its section).
- `[MCP-PLAYER2-2026-11-15]`: an AI driving a second pawn (player 2) through MCP -- evaluated, not started. Today: P2
  can be found and its UFunctions called (one Allow each), commands only, no per-frame input. Next would be a
  no-code proof of concept on DumperTest; then grants plus an `FInputActionValue` layout for held stick directions:
  [mcp-player2-eval.md](mcp-player2-eval.md).
> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): MCP-WRITE-GRANTS-2026-11-14. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-census-closed-2026-11-20-build-3776.md](archive/todo-census-closed-2026-11-20-build-3776.md): `[CPP-HARDENING-2026-11-14]`. Grep the tag; tags resolve across files.

- 🆕 `[PIPE-CLIENT-SCRIPT-NAME]`: an optional `"client"` label on a pipe request, recorded once per connection and shown in `pipe_clients` and the at-capacity line, so the rigs stop all appearing as `python.exe`, told apart only by pid (from the Stage C review notes, 2026-11-20).
- 🆕 `[MODLOADER-2026-11-30]`: optional mod-loader add-on: an own-named DLL the proxy loads, which loads the `.asi` /
  mod DLLs the **user** put in a folder. **The loader only: we develop and ship no mod** (maintainer, 2026-12-01).
  Feasible, measured 2026-12-01; not started. See its block below.

### D. Open by a recorded decision — do not re-raise without a new reason

`[SCANIDENTITY-2026-08-19]` (needs a maintainer decision and a churning game; the row is in
[archive/todo-preamble-retired-2026-12-29.md](archive/todo-preamble-retired-2026-12-29.md)) · audit #5 A10 / AA39 / AB23
(`[A10-SCOPE-2026-08-24]`) · the `RescoreAsync` check-then-act lead (never reproduced; the dispatcher serialises it) ·
`AppendRawHoleLeaves` keeps `Find` as its noise filter · the CPN +8 dispute on UE 4.11–4.17 (4.11 passed live) ·
`[GRIMOIRE-507-GUARD]` (maintainer call) · `[CEFORM-LABEL-CLIP]` (lowest priority) · `[FILTER-RESTORE-LOADED-PRIORITY]`
(leave it) · `[P1-SEETHRU-NOPRODUCER]`'s one-shot warning · `[A2-UFUNC-TAIL-4X]`'s optional margin · D2's "DEADLINE
HIT" wording for a crashed worker · Detect Player Stats has no cancel (July L18) · `peHash` with `TimeDateStamp` 0 ·
the invokeUFunction duplicate guard, gate #17, the 4.15 / 4.18 fixtures and LIVEFUNCS-STEP3 B1/E1/P1/O1 · a Rust
rewrite of any part of the DLL (maintainer, 2026-11-14: not worth it, [rust-rewrite-eval.md](rust-rewrite-eval.md)).

## 🧭 Idea 2026-11-30 — optional mod-loader add-on `[MODLOADER-2026-11-30]`

> ⛔ **Scope (maintainer, 2026-12-01): the loader, not a mod.** No mod is developed, bundled or distributed here, and
> no fixture is built for one. What gets loaded is the user's own file. A trivial test `.asi` that only writes a log
> line is allowed, as a test.
> **Verdict: feasible.** Effort **M**, risk **med**. It needs no signed fixture and no other PC: the existing Shipping
> fixtures test it. Before building, weigh "What already works without it" below.

**What `.asi` is:** a renamed DLL. An ASI loader is a DLL the game loads, which then `LoadLibrary`s every `*.asi` in
its folders.

**Architecture** (maintainer, 2026-11-30; the loading moment corrected 2026-12-01):
```
Game.exe → our proxy (dxgi / winmm / ...) is loaded; DllMain only redirects a few kernel32 imports of the main exe
         → the main thread's first such call, off the loader lock: LoadLibrary("<OurModLoader>.dll") if present
         → ModLoader scans its mods folder → LoadLibrary each *.asi, then call its exported InitializeASI() if it has one
```
1. **No system-DLL name needed.** The dumper is already the proxy; the ModLoader is an own-named DLL loaded by full path.
2. **Absent or empty = no-op.** With no ModLoader file beside the proxy, DllMain installs nothing.
3. **Proxy flavours only.** An injected or CE-plugin copy arrives long after startup and must not load mods; neither
   does a passive second proxy.

**Measured 2026-12-01 (this PC, self-built Shipping fixtures, warm starts, ms after CreateProcess):**

| fixture | proxy DllMain | proxy thread runs | end of the proxy's `Sleep(500)` tail | first pak/utoc open |
|---|---|---|---|---|
| UE 4.27 | 27-29 | 47-49 | 553-555 | 80-81 |
| UE 5.4 | 26-27 | 46-47 | 553-557 | 105-107 |
| UE 5.8 | 36-49 | 56-70 | 571-580 | 131-135 |

- **The tail of AutoStart is too late on every warm start.** Only a cold first start (first pak at 426 / 801 / 1014)
  hides it on 5.4 and 5.8, and not on 4.27.
- **An own thread is a race, and a thin one**: 31-75 ms before the first pak opens, and each `LoadLibrary` on it
  competes with the main thread for the loader lock. So the 2026-11-30 answer, "its own early thread", is the fallback,
  not the design.
- **Loading from the main thread's first redirected import call works.** A throwaway winmm probe redirected four of the
  exe's kernel32 imports from DllMain and loaded a test `.asi` at the first main-thread call: 15 of 15 runs on UE 4.23 /
  4.27 / 5.1 / 5.4 / 5.6 / 5.8, the game alive, the loader lock not held at the call nor in `InitializeASI`. It took
  2-5 ms and was done 9-78 ms before the first pak opened (warm starts); on the main thread the game's own startup
  waits for it. The first call was `GetModuleHandleW` on 4.23 / 5.1 and `GetStartupInfoW` on the others, so redirect
  more than one import.
- ⚠ **Require the DllMain thread as well as "lock not held".** On UE 5.8 another thread makes the first call; without
  that rule the probe loaded its `.asi` there (2 of 2 runs). A worker's call must pass straight through.
- **Where the proxy is early enough** (import tables of 35 exes: 20 installed titles + the fixtures): `dxgi` and
  `winmm` are static imports of 34, `version` of 18, `dinput8` of 3. The one without any is modular (Satisfactory);
  its module DLLs import them. A flavour that is not a static import is loaded later: DllMain's `reserved` is null
  then, and the loader takes the thread fallback and says so in the log.
- ⚠ **Not measured: protected exes.** Six of the 20 titles enter outside `.text` (four `.bind`, one `.rodata`, one
  `.idata`). Their stub can consume the redirected imports before the game's own code runs, or rebuild the import table
  afterwards. Ultimate ASI Loader handles it by accepting a call only from the first code section, with inline hooks as
  the fallback. Until one such title is run, a protected title falls back to the thread.

**Corrections to the 2026-11-30 text:** plain `LoadLibrary` is not enough for `.asi` compatibility -- Ultimate ASI
Loader calls the exported `InitializeASI()` right after it, and its documentation tells plugins to do their work there;
it also sets the current directory to the plugin's own folder and scans the loader's folder, `scripts\` and
`plugins\`. Its early-load resource (`UAL_EARLY`), virtual files and `.cxx` snippets are out of scope.
`Routine::RunThreadGuarded` catches C++ exceptions only, so each load and `InitializeASI` call needs its own SEH guard,
and nothing protects the process from what a mod does on its own threads later. Log every file, its order (sorted
scan) and the `GetLastError` of a failure. Hook collisions (a mod hooking ProcessEvent beside Stark) are the user's risk.

**What already works without it** (the reason it is an idea and not a plan): Ultimate ASI Loader (MIT, maintained) can
sit beside our proxy under a name ours does not use, and loads the same `.asi` files. The add-on saves the user that
second file and nothing else.

**If it is built:** the redirect in `Heiter.cpp` behind the passive-proxy check (no allocation, no `LoadLibrary`, no
MinHook under the loader lock; the "does this call start loading" decision in a header a test compiles); the ModLoader
DLL as its own CMake target with a Frieren name; Proxy Deploy copies and removes it only when the user ticks it, and
leaves the mods folder alone. Acceptance: those six Shipping fixtures with a log-only test `.asi`, an absent / empty
folder, a `.asi` whose DllMain returns FALSE, a late-loaded `version.dll`, and one protected title.

## 🧭 Maintainer request 2026-11-20 — run the live checks this PC can run now `[LIVEPASS-2026-11-20]`

**Scope (the maintainer, 2026-11-20: 實機驗證可做的部份開始做):** census Table B, the pending rows of
verification-register.md and `[FIXPASS-2026-09-10]`'s live-check backlog, on the fixtures and games installed here.
**Not in this pass:** a check that needs the MCP server (the maintainer: 如有要測 MCP 的部份先不測), the AOBMaker rows
(on hold), and a check that needs Cheat Engine itself while another session uses it (a mailbox-only check runs
headless through `tools/verify/mailbox_poke.py`). A row closes where it is recorded, as the register's "How to close a
row" says, one commit per row; its census Table B entry is edited in the same commit.

**Closed in this pass** (each row's own record says how):

- `[OBJTREE-SEARCH-TIP]` (2026-11-20, AOT 3776).
- `[QUOTA-NONPRESET-LOWER]` (2026-11-20, AOT 3776, DumperTest Shipping).
- `[WIKI-TIPS-B2]` (2026-11-20, AOT 3776: five hovered, the two per-row buttons witnessed in the binary).
- `[LW-SEARCH-TIP]` (2026-11-20, AOT 3776, DumperTest Shipping).
- `[FABRICATE-DEFAULT-UNSEEDED]` (MED; 2026-11-20, AOT 3776, DumperTest Shipping).
- `[A1-ENVELOPE-2026-09-05]`'s CE-XML leg (2026-11-20, DumperTest Shipping `Arr_SoftMesh`; verification-register.md).
- `[CAPREFRESH-2026-08-24]` (LOW; 2026-11-20: measured fixed by `[WALK-REFRESH-SCALAR-SHRINK]`'s Refresh; verification-register.md).
- `[PARAMSSORT-2026-08-22]`'s Live Walker Params column (2026-11-20, AOT 3776; verification-register.md).
- `[Y11-2026-08-20]`'s FText half and FIRE's container half (2026-11-20, stock `Conv_TextToString` / `JoinStringArray`; verification-register.md).
- `[WALK-NULLCLASS-SILENT]` (2026-11-20, pipe and UI, a zero page and an unmapped-class page).
- `[SNAPDIFF-SHADOWED-PROP]` (2026-11-20, Snapshot Diff and SPC In-session on DumperTest Shipping).
- `[STEALTH-RESET-STALE-HELD]` (2026-11-20, the restart case, DumperTest Shipping).
- `[FIXPASS-2026-09-10]` L58 `[A4-STEALTH-PRIME]`'s optional M9 check (2026-11-20, the gate-off releases a Holding card).
- `[FLY-EXPORT-EXPERIMENTAL]` (2026-11-20, Save .CT with the switch on and off, read as text).
- `[WIKI-TIPS-B3]` (2026-11-20, AOT 3776: the Teleport tooltips hovered, every item witnessed in the binary).
- `[A7-EMPTYBASE-2026-09-05]`'s negative control 2, narrowness (2026-11-20, a fresh SDK export; verification-register.md).
- `[WALK-REFRESH-SCALAR-SHRINK]`'s Array Limit case (2026-11-20, `Arr_Churn` at 5,004).
- FP1 `[POSEATTACH-2026-09-10]` (2026-11-20, an attachment staged with L78's rig; pipe flag, log line and UI status; verification-register.md).
- `[FIXPASS-2026-09-10]` L26 `[W2-TPREL-MAP]` step 3 (2026-11-20, no pawn via `ClientRestart(nullptr)` on DumperTest).
- `[LW-DISCONNECT-STALE-STATUS]` (2026-11-20, the game killed and relaunched under a connected UI).
- audit L11 V10, Extra Scan's result survives its own refresh (2026-11-20, the staged decoy; verification-register.md).
- B18, Extra Scan cancelled by `UE5_Shutdown` mid-sweep (2026-11-20, the staged decoy, a 4 ms join; verification-register.md).
- `[L3-AD10-2026-08-20]` step 1 (2026-11-20, headless: `GWLD_TQ_4`'s one win checked exact against the PDB; step 3 re-swept, 0 hits).
- `[LIVEFUNCS-TIMELINE-2026-10-04]`'s load log line (2026-11-20, DumperTest58 Development; the low-memory load stays open).
- `[A4-508MARKER-2026-09-06]`'s UI badge leg on a raised run (2026-11-20, DumperTest58 Shipping; verification-register.md).
- `[STARK-DRAIN-OFF-GAME-THREAD]` (1), the main-thread fallback (2026-11-20, UE423_Flying Shipping).
- `[SOLIDEHOLD-2026-08-22]` arm (a) re-scoped, a close while moving with See-through on (2026-11-20, DumperTest Development; verification-register.md).
- `[PEHOOK-2026-08-17]`'s 4.15 ProcessEvent-slot witness (2026-11-20, Extinction through its proxy; verification-register.md).
- `[OVERRIDE-REVIEW2-LOWS]` (2026-11-20, DQ XI S with a persisted 4.17 override; Auto cleared it at once).
- `[PEHOOK-2026-08-17]`'s 4.20 ProcessEvent-slot witness (2026-11-20, EVERSPACE through its proxy; verification-register.md).
- `[FIXPASS-2026-09-10]` L11 `[A2-UFUNC-TAIL-4X]`'s ret_offset readout (2026-11-20, NEKOPALIVE 4.11, corroboration).
- `[SCAN-LINKER-LOG-2026-11-19]` item 2, an lld build (2026-11-20, Avowed; verification-register.md).
- Value Search NumericAll's result-volume half (2026-11-20, Avowed: 1 floods to the cap in 1.3 s, 255 gives 679; verification-register.md).
- `[A2-ES2-506-2026-09-05]`'s UI legs (2026-11-20, EVERSPACE 2 injected; verification-register.md).
- `[SNAPSHOT-CRASH-PARTIAL]` (2026-11-20, EVERSPACE 2: the UI killed mid-capture; the orphan hidden, then removed).
- `[PEHOOK-2026-08-17]`'s 4.18 ProcessEvent-slot witness (2026-11-20, OCTOPATH through its winmm proxy; verification-register.md).
- `[FIXPASS-2026-09-10]` L39 `[A4-USMAP-CONTAINER-ENUM]`'s Set arm (2026-11-20, a DQ7R USMAP export: 3 named Set enum inners).
- B28, the Star Trek Voyager UTF-8 FText counter-check (2026-11-20: `版本` reads as CJK; verification-register.md).
- `[A3-FUNCFLAGS-2026-09-05]`'s `Mimic: FIND_FUNCTION` leg (2026-11-20, OCTOPATH, a headless mailbox; 422 no longer degrades -- the offset is voted; verification-register.md).
- `[CT-FLOOR-208]`'s window-size steps (2026-11-20, DumperTest58 Shipping: the list holds 208 at 1000, 1400 and 800).
- `[FIXPASS-2026-09-10]` L46 `[P1-UPROP-DELEGATE]` Phase J (2026-11-20, DQ XI S in gameplay: the minimap requester's unicast list -- a requester bound to the minimap HUD -- read, poked to 20, refused and restored).
- Locate in GWorld's drill to HP through the level-list recovery (2026-11-20, Elliot in gameplay, at depth 5: an enemy's AttributeSet, then HealthPoint).
- `[FIXPASS-2026-09-10]` L28 `[W5-CEXML-FSTRING]`'s FString-valued map (2026-11-20, Avowed: two live maps; the CE chain followed through the pipe; the record-flatten key branch has no host).

**Measured not producible here** (the row says what would close it):

- `[STARK-DRAIN-OFF-GAME-THREAD]` (2): no worker-thread skip in 1,000 Debug Camera pairs on DumperTest58 Development.
- `[AOB-SKIP-OWN-DLL]`: IS Defense (4.10) skips the scan since `[UE410-2026-10-08]`, so its Pass 2 no longer runs;
  Extinction's proxy scan (4.15) resolved in Pass 1. Needs a proxy title whose scan falls to Pass 2.
- `[VND9-01]` / `[VND9-04]`: Star Trek Voyager's title screen holds no actor soft reference and no narrow string with a value.
- `[W3-XREF-CAP]` (L31): no installed title's field reaches 200 functions at its title screen (OCTOPATH peaks at 53);
  a Blueprint-heavy title in gameplay is the likeliest host (DQ XI S and Elliot in gameplay have 5,474 and 3,771
  scripted functions: not them).

**Not run yet, and why** (as of the end of 2026-11-20's session):

- Waits for the maintainer: the gameplay host the survey points at (`[W3-XREF-CAP]`) needs a loaded save, which can autosave over the maintainer's progress.
  (`[LIVEFUNCS-STEP2]` item 2, B28, L46 Phase J on DQ XI S and Elliot's Locate were run once the maintainer cleared
  them.) ⚠ Corrected: L66 `[W1-PARTIAL-MARK]`
  leaves nothing to delete -- its four inflated snapshots went on 2026-09-23 at the maintainer's request (the row
  records it), and no DB of that build's PE remains under `Snapshots\`; listing it here was a stale copy.
- Triaged, not run: census Table B's `INV-TOOLTIP-CLIPBOARD` and `QUERYPTR-LOG-ABSENT-LABEL` are AOBMaker rows (on
  hold); `METHODE-STALE-LOGPATH` is read off the CE plugin's injection dialog, so it waits for Cheat Engine;
  `PIVOT-ARRAY-LOADID` is a race of milliseconds (L59 could not open it live), carried by its red / green unit test.

**Findings the pass raises** (a new defect gets a census Table A row too):

- ✅ `[LW-REFRESH-STATUS-DUP]` (done 2026-12-29; LOW, 2026-11-20, while closing `[WALK-REFRESH-SCALAR-SHRINK]`): overlapping Live Walker
  Refreshes each append the container's status sentence.
- ✅ `[POINTERS-DISCONNECT-STALE-ERROR]` (done 2026-12-29; LOW, 2026-11-20, while closing `[OVERRIDE-REVIEW2-LOWS]`): the System tab keeps
  a previous game process's DLL error across a disconnect and a reconnect.
- `[FTEXT-NEIGHBOR-GARBAGE]` (LOW, 2026-11-20, while closing B28 on Star Trek Voyager): 10 of 1,616 FTexts read a heap
  neighbour's pointer bytes as text.
- ✅ **Done 2026-12-29; in build 3839.** `[CALLEXPORT-PROCESS-NAME]` A short name finds the packaged build, two that fit are
  asked about, and a self-test is a gate. (tools, 2026-11-20, while running B18): `tools/verify/call_export.py --process DumperTest`
  matches only `DumperTest.exe`, so on a Shipping fixture it finds nothing, and under `py -X utf8` the localized
  `tasklist` "no tasks" text fails to decode, so it dies with `'NoneType' object has no attribute 'splitlines'`
  instead of "no process named …". Pass `--process DumperTest-Win64-Shipping`; a fix would decode with the console
  codepage and match the exe stem.

## 🧭 Maintainer request 2026-11-14 — cheap C++ hardening instead of a Rust rewrite `[CPP-HARDENING-2026-11-14]`

**Status: items 1-3 done 2026-11-15** (below). An adversarial review of the whole change (workflow
`wf_034db2b3-55a`, three lenses, each finding re-checked by a second agent) found six defects, all fixed in
`63519807`: `--asan --run` ran zero tests with no targets (MED); ReadSafe's destination unchecked under ASan; the
probe skipping three targets; D9xxx driver lines missing from the diagnostic list; `SetArrayInner`'s caller not
pinned; a TEMP folder left by AsanConfigure. It found no deadlock and sound ordering. Second clean ASan run after
the fixes: 287 / 4070 / 22 / 30 / 1569, every negative control reported.
**Status at filing: not started.** The maintainer decided against rewriting any part of the DLL in Rust (2026-11-14,
[rust-rewrite-eval.md](rust-rewrite-eval.md)): Rust would have prevented about 2-4% of the recorded DLL defects, and
most of what it would have caught is reachable from C++ with the three items below. One commit per item; a red test
first where one applies. The DLL rebuild and the AOT publish follow the usual rules.

1. ✅ **DONE 2026-11-15** (red `ecaea1cb`, green `a019fe17`; the error flags: probe `65d5e984`, green `081d5697`).
   Batch 1 is annotated (Macht's `WriteBytes` / `WriteDataBytes` / `ReadBytesSafe`, the module wrappers that return
   `WriteBytes`' result, Schlacht's and Wirbel's `Invoke`, `SetHiddenCode`, `InvokeSetHidden`,
   `InvokeSetCollision`, Sein's `OpenFileInDir`, Flamme's `WriteJsonAtomic` / `UpdateCacheRecord`). The compiler found
   21 discarding sites: 19 now act on the result (the reset restores and the debug camera's controller swap log or
   stop on a failed write; Wirbel logs each dispatch's real rc; diagnostic dumps say UNREADABLE), 2 are
   `std::ignore` with the reason beside them. `/we4834 /we4858 /we5240` make a new discard a build error on the
   DLL, the four proxies and the test targets that compile DLL sources; `tools/verify/nodiscard_probe.py` proves the
   flags and the behaviour. Found on the way: `build_dll.py` printed only a 4000-character tail, which hid 2 of the
   21 warnings; it now lists every diagnostic (`6242afab`). ✅ **Batch 2 DONE 2026-11-17** (red `9efcefe1`, green
   `49bdcde1`): 28 more declarations -- the public gameplay setters (Solitar, Laufen, Hemmung, Dunste, Schlacht,
   Wirbel's teleport API, Grausam, Solide) and Stark's `EnqueueInvoke` / `InstallHook` / `CallOriginalSEH` /
   `CallAddressAsOwnSEH`. The five discards it found: `fly_set` dropped a refused preset and replied as if applied
   (now the preset goes first and a refused one answers an error, nothing changed and no holder recorded; a source
   pin holds the order); Dunste's `SetSpeed` / `SetNoclip` always return FR_OK, so they stay unannotated, saying why;
   `UE5_Shutdown`'s See-through and Keep Foreground OFFs return 0 by contract, so they are `std::ignore` with that
   reason (See-through reports what it could not un-hide itself). Wirbel's file-local teleport helpers were tried and left
   unannotated: all 9 of their discards are by design, since every teleport measures where the pawn ended up
   afterwards and the cursor's input mode is best effort. Not planned: `Macht::ReadSafe` (173 read-or-zero
   discards; it would need a read-or-zero API first) and the out-param getters, whose code is designed to be
   ignored.
   *Original:* **`[[nodiscard]]` on the DLL's status returns** -- Effort: S · Risk: low. dll/src uses `[[nodiscard]]` nowhere.
   Shipped defects that were a dropped status: `[SEETHRUTALLY]` (`InvokeSetHidden`'s `bool` discarded at both call
   sites, so the hidden counts reported intent), the Fly `MovementMode` writes in `Dunste::SetEnabled` dropping
   `Macht::WriteBytes`' result (dev-log, Slice B: Fly logged ENABLED over a pawn whose mode never changed), and audit
   2026-08-13 SE1 / FL1 / FL2 (Sein's `OpenFileInDir`, Flamme's stream state and `fs::rename`). Start with Macht's
   `WriteBytes`, `WriteDataBytes` and `ReadBytesSafe`, then the gameplay setters that report applied or not. Each
   C4834 warning the build then reports is a call site to read and fix, not to silence with a cast; once they are
   gone, decide whether `/we4834` makes the warning an error.
2. ✅ **DONE 2026-11-15** (`99747557`). The analysis (workflow `wf_67d2f373-6ff`) found the premise below false:
   calibration does NOT always finish before readers start. CorrectSubclassOffsets and WalkInstance's struct and array
   probes correct the family lazily, on purpose, while scan workers and other pipe connections read it. So:
   - the five members are `DynOff::RuntimeOffset`, an int-converting wrapper over `std::atomic<int>` with relaxed
     loads and stores; every read site stayed as it was, and the nine variadic log arguments take an explicit int;
   - one family write lock, `DynOff::g_familyWriteMutex`, taken through `DynOff::FamilyWriteLock`. The writers that
     assume it is held take the lock object as proof, so a call without the lock does not compile. Genau's six
     writers now hold it too (they held only the init mutex);
   - the ArrayProperty probe's lone `FARRAYPROP_INNER` write goes through `DynOff::SetArrayInner`, under the lock;
     `check_property_family.py`'s exception names that function;
   - `dll_helpers_test` pins the five members' type with `static_assert`: no run-time test can see this race.

   Not a snapshot: each walk reads the family once per field across many functions, so an atomically swapped
   snapshot loaded per site still mixes old and new across fields; walk-level consistency already comes from
   `FamilyCacheKey`'s epoch. Two logic defects the analysis found are their own rows: `[DYNOFF-LATCH-STALE]` and
   `[PIPE-WALK-DURING-INIT]`.
   *Original:* **Race-free reads of the calibrated `DynOff` offsets** -- Effort: S-M · Risk: low-med. The writers of the
   `sizeof(FProperty)` family go through `ApplyPropertyFamily` under `s_calibrationMutex` (2026-09-07, `5d1a6bfe`,
   gated by `check_property_family`), but the offsets are still plain `inline int` globals in `Grimoire.h`, read by
   the parallel snapshot workers without synchronisation: a formal data race, benign on x64 in practice.
   ⚠ A per-int `std::atomic<int>` removes the UB but still lets a reader see a half-updated family (one offset new,
   its sibling old), the split the 2026-09-07 fix closed for writers. Read that row (search this file for
   "neither proposed fix was right") and establish when readers can run during a calibration; then choose relaxed
   atomics if a calibration always completes before readers start, or publish the family as one snapshot (an
   immutable struct swapped atomically, or a seqlock) if it does not.
3. ✅ **DONE 2026-11-15, all five test executables.** Phase 2 (dll_core_test, then grausam_window_test and
   sein_retention_test): the inventory run before any exemption gave 1,021 ASan reports, 42 distinct, every one from
   `Macht::ReadSafe` (589) or `Macht::ReadBytesSafe` (432). In the ASan build only, the foreign side of each probe's
   copy goes through `Macht::AsanProbe::CopyUnchecked` (`no_sanitize_address` + `noinline`, a volatile byte loop,
   since memcpy is ASan's run-time interceptor) and this DLL's side through instrumented touches, so a destination too
   small is still reported: dll_core_test's negative control is exactly that, a probe read into a buffer one byte
   short. dll_core_test also gained ASAN-PROBE-EXEMPT (probe over-reads of a global and a heap block, which an ASan
   report would fail). Two checks behave differently under ASan, both by design: the ring-release measurement (ASan's
   quarantine keeps freed blocks: 65 MB) asserts only the refusal there, and VND584-03's floor check SKIPs where its
   premise fails -- which exposed a real gap, `[VND584-03-FLOOR-HIGH-HEAP]`. **Measured 2026-11-15, all under ASan,
   each after its negative control was reported:** 287 / 4070 / 22 / 30 / 1569 (one SKIP), 0 failures, 0 reports.
   Plain tree unchanged: 287 / 4070 / 22 / 30 / 1570. **Not in CI yet**: after a second clean measured run,
   decide on a parallel CI job (`build.ps1 -Target AsanConfigure`, then `uv run python tools/verify/build_dll.py --asan --run`;
   it would need the runner image's `VC.ASAN` and `check_all.GATES` parity).
   Phase 1 detail: (`e8da97f6`, then `/bigobj` and the ASan time bound). `build.ps1 -Target
   AsanConfigure` configures `build_asan\` (Release, no proxies: CMake refuses `UE5DUMPER_ASAN` otherwise);
   `uv run python tools/verify/build_dll.py --asan --targets utf8_helpers_test dll_helpers_test --run` builds and judges it.
   Under ASan it first checks that the import table names `clang_rt.asan` and that a deliberate heap overflow
   (`UE5_ASAN_NEGATIVE_CONTROL`) is reported, then fails on any ASan report, a failure, a missing summary or zero
   checks. Measured on 14.52.37025: both negative controls reported; `utf8_helpers_test` 287 and
   `dll_helpers_test` 4070 checks, 0 failures, no ASan report (17.2 s against 1.7 s plain). One check moved: the
   1M-row filter benchmark runs about 20x slower under ASan, so its bound widens there. `--run` also judges the
   plain tree. `.vsconfig` gains `VC.ASAN` (docs/toolchain.md: an older install re-runs `modify`).
   **Phase 2, open:** `dll_core_test`. It will report false positives until Macht's SEH-guarded probes
   (`ReadSafe`, `ReadBytesSafe`, `WriteDataBytes`, `WriteBytes`) and Falsch's `CopySEH` are exempt in the ASan
   build only: the GENAUABORT section sweeps read this exe's own instrumented globals, and the UE4 name readers
   over-read small static fixtures by design. Plan: an inventory run first (`continue_on_error=2`), then
   `__declspec(no_sanitize_address) __declspec(noinline)` plus a byte loop instead of memcpy (the attribute does
   not stop the memcpy interceptor), all under `#ifdef __SANITIZE_ADDRESS__`, keeping the check on the DLL-owned
   side of each copy; two controls (an exempt over-read not reported, a too-small destination reported). Then
   `grausam_window_test` and `sein_retention_test`. Not in CI until two clean measured runs.
   *Original:* **AddressSanitizer on the C++ test executables** -- Effort: M · Risk: low (test builds only, never the shipped
   DLL). No target builds with `/fsanitize=address` today. Pilot it on `dll_helpers_test` and `dll_core_test`, which
   compile most of the DLL's own data-structure code, as an opt-in switch in `build_dll.py`. Check first that MSVC's
   ASan works with this tree's `/MT` and `/EHa`. ⚠ Macht's SEH-guarded probes read bad addresses on purpose and may
   need `__declspec(no_sanitize_address)`. Measure the run time before deciding whether `-Target Test` runs it.

## 🧭 Maintainer request 2026-11-06 — a pipe per game process, then more pipe slots, then multi-client hardening `[PIPE-PER-PROCESS-2026-11-06]`

**Status: done.** Stage A shipped in build 3695, Stage B in build 3696, Stage C in build 3698 (2026-11-10; dev-log),
Stage D, the MCP server, in builds 3701-3719 (2026-11-11 to 2026-11-17; `[MCP-WRITE-GRANTS-2026-11-14]` Phase 3 not
for now) (maintainer, 2026-11-06: one stage at a time, A and B as separate builds). Still open: verification-register.md
`[PIPE-PER-PROCESS-2026-11-06]` item 13 and the LOW leads Stage D left for the DLL side (census Table A). What the
live checks did not reach is verification-register.md `[PIPE-PER-PROCESS-2026-11-06]`. It comes before
`[UI-MCP-AUTOMATION-2026-11-06]`, which depends on it. Evidence: a read-only review on 2026-11-06 (three
readers plus an adversarial verifier). Windows' named-pipe rules were measured with ctypes on 10.0.26300; the scratch
is `out/pipecap/`, not committed.

**Why.** Every injected game serves the same `\\.\pipe\UE5DumpBfx` (multipipe-eval.md, "the wrong-game hazard").

- Measured: a client lands on the OLDEST listening instance, across processes. With two servers on the name, even the
  UI's own two lanes can reach different games. A scan can then start in one game while its progress and pointers
  are read from another; `invoke_function` rides the bulk lane, so actions can hit the wrong game too.
- Two servers appear when the pipe is full and a second DLL starts. Its startup probes (Frieren's and Heiter's) read
  `ERROR_PIPE_BUSY` (231) as "no pipe", and it starts its own server.

**Correction** (also in dev-log): `[PIPEBUSY-2026-08-18]` is NOT a reason for the 3-client cap. It recorded a logging
bug: a full pipe logged an ERROR once a second. That was fixed 2026-08-19 by Voll. The 3 is only "2 UI lanes + 1
spare" (Fern.h), and no gate or test pins it.

> 📦 **Archived 2026-12-29:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[PIPE-PER-PROCESS-2026-11-06] Stage A`, `[PIPE-PER-PROCESS-2026-11-06] Stage B`, `[PIPE-PER-PROCESS-2026-11-06] Stage C`. Grep the tag; tags resolve across files.

### Stage D — MCP ✅ builds 3701-3719 (2026-11-11 to 2026-11-17)

**Decisions (maintainer, 2026-11-11)**, chosen from a read-only survey of the commands, the client code and the MCP
spec. Each was the recommended option:

- **Route: direct to the DLL pipe.** The MCP server is a pipe client of its own, so it works without the UI, and the
  DLL does not change. Exports the UI makes (CE XML, CT, CSX, SDK) come later inside the same process: they are static
  services that need no view. A UI broker only if a need to keep the UI's views in step appears. Cost: the UI does not
  see what the AI changed.
- **Packaging: `UE5DumpUI.exe --mcp`**, a stdio mode branched in `Program.Main` before the single-instance mutex and
  Avalonia, as `--inject-elevated` is. Every release carries it, with no Python and no new file.
- **Protocol: hand-rolled JSON-RPC 2.0** over `JsonNode`, as `PipeClient` does; no SDK package in the AOT image. It
  speaks the 2025-11-25 handshake and answers 2026-07-28's `server/discover` with an error, which Claude Code
  documents as its fallback to that handshake.
- **First build read-only (D1); writes, invokes and toggles in D2.**

**D1 — the shape it is built to:**

- **stdout carries JSON-RPC only**: one message per line, UTF-8, LF. `Console.Out` goes to stderr before anything
  runs, and the server's log is a file of its own, never a Console sink (the UI's `LoggingService` has one, and it
  archives the UI's own logs when it starts).
- **One pipe connection, opened on first use**, to the only game, or to the `pid` a call names when there are
  several. The game list is a tool. The pid is confirmed from `get_pointers`, as the UI does. A dropped pipe reconnects
  on the next call, and the reply says that scan sessions went with it.
- **Tools are named `read_*`**, so one allow rule (`mcp__<server>__read_*`) admits them all, and they carry
  `readOnlyHint`. One exception: `scan_start` (`trigger_scan`), which a proxy-loaded game needs before anything
  answers, keeps its prompt.
- **Small default limits and a hard cap on a reply's size**, with a paging hint. Claude Code warns above 10,000
  tokens and moves a result over 25,000 tokens (or 50,000 characters) to a file.
- **A call that overruns its time drops the connection.** The DLL has no cancel command; a dropped connection is its
  cancel, checked every 200 ms.
- **Tests:** the protocol and the tools against a fake pipe (C#), and a rig that starts `dist\UE5DumpUI.exe --mcp`
  as an MCP client would and drives DumperTest. Measure first that stdio reaches a GUI-subsystem exe.

**D1 — how it came out, build 3701** (the code is `ui/UE5DumpUI/Mcp/`, the user guide [mcp.md](mcp.md); its live
checks are verification-register.md `[PIPE-PER-PROCESS-2026-11-06]` items 15-18: 15 (Claude Code itself) and 18 (SSH,
an elevated game) closed 2026-11-11; 16 (a large game) and 17 (the UI itself beside the server) closed 2026-11-12):

- **Non-interference, the maintainer's requirement (2026-11-11):** an AI working beside the UI must not disturb the
  UI's long operations (value scan, snapshot) or the user's writes. D1 sends no command whose state another client
  shares (`begin_snapshot`, the LiveFuncs recording, `reset_diagnostics`, the overrides), starts a scan only on a game
  whose scan never ran, and marks every request `"background"`: a GObjects walk it starts takes at most half of the
  free workers (`Aura::BackgroundWalkScope`, a DLL change; pipe-protocol.md General Rules). Measured in dll_core_test
  on this PC: a background walk on 7 threads, a foreground walk beside it on 8 (it got 1 before).
- **Scanned** means scan_status not running at phase 7 with objects found. The pool is published before the offsets
  are validated, so a count alone read a game as scanned mid-scan; a finished scan that found no pool is its own
  state, which `scan_start` refuses rather than loop.
- **Several games: a pid on every call**, even while connected; a game that came back as a new process is named in
  a note.
- **The adversarial review** (four lenses, each finding self-verified): 1 HIGH, 4 MED, about 12 LOW, all fixed but the
  two below. The HIGH: nine `JsonArray.Add` calls bound to the generic `Add<T>`, which the trimmed publish refuses
  (IL2026 / IL3050) -- working-lessons §3.xc's trap again; the analyzer build found 18 errors, then 0.

**Open, LOW, found by that review and left for the DLL side:**

- ✅ **Done 2026-12-29; in build 3839** (`[MCP-DROP-GLOBAL-CANCEL]`).
  A dropped connection raises the process-wide per-command cancel (`Tot::RequestPerCommand`, in Fern's monitor) until
  its orphaned handler unwinds. Every thread not bound to a connection reads it, Cheat Engine's remote export calls
  among them, so one running at that moment returns truncated. The MCP server drops its connection only on a timeout
  or a client cancel. Fix: raise the global only when unbound work is running.
- The dispatch counters behind `get_diagnostics` (`Sense`) are process-wide, so the UI's PERF line for an operation
  counts the MCP server's commands that ran meanwhile.

**Done 2026-11-11 (maintainer's go-ahead): `EnableTrimAnalyzer` / `EnableAotAnalyzer` are on in `UE5DumpUI.csproj`
for every build**, so IL2026 / IL3050 fail the first compile instead of the six-minute publish; the D1 HIGH above would
have failed the first build. Negative control in working-lessons §3.xc.

**D2 — decisions (maintainer, 2026-11-11, each the recommended option)**, from a read-only survey of the DLL's
write commands, the UI's use of the same state, and the client-side safety knobs:

- **The DLL records who holds what.** Every hold (god mode, the movement knobs and gravity direction, both time lanes,
  fly, the foreground lock, force-field jobs, markers, the debug camera) stores its owner -- a client process, CE's
  mailbox, or unknown (a C ABI call) -- and the `get_*` replies report it. A background request may carry `if_free`:
  the module refuses, under the lock that guards its state, when someone else holds it. Today none of these has an
  owner (See-through and the LiveFuncs recording are the only owned ones, Stage C), so a check made by the MCP server
  alone would race the UI's clicks and could not tell the UI from CE.
- **What an AI session turned on ends with it.** When a background client's process leaves, the DLL releases the
  holds it owns, as Stage C does for See-through; the UI's and CE's holds are never touched.
- **Scope, in three builds:** D2-1 the DLL's owner records, `if_free`, the release, and a `background` role in
  `pipe_clients` (the MCP server runs as `UE5DumpUI.exe` too, so the exe name cannot tell it from the UI). D2-2 the
  toggles, force field (the AI's own holds only; never `reset_all_fields`), teleport to explicit coordinates (never the
  marker slots; the undo point is kept). D2-3 `write_mem` (executable pages refused) and `invoke_function` (never
  resent after -5; a debug-camera toggle goes through the guarded command). **D2-1 shipped in build 3704, D2-2 in
  build 3705 and D2-3 in build 3706** (dev-log); what their live checks did not reach is verification-register.md
  `[PIPE-PER-PROCESS-2026-11-06]` items 19-20, 23-25 and 27.
- **D2-3 decisions (maintainer, 2026-11-11, each the recommended option)**, from a read-only survey of `write_mem`,
  the invoke path and the UI's use of both:
  - **`write_mem`, for every client:** refuse executable, read-only, guard and uncommitted pages, and write without
    flipping page protection. Today `Macht::WriteBytes` makes any page READWRITE for the write, so code and `.rdata`
    are writable, a code page briefly loses execute, and a multi-page write restores the first page's protection on
    all of them. The UI only edits heap fields, so it is unaffected. The MCP tool also passes the bytes it read
    (`expect`), and the DLL refuses the write if they changed since.
  - **The invoke queue records owners.** Each queued invoke carries its client, D2-1 style. An AI invoke (`if_free`)
    is refused, naming the holder, while a UI or CE invoke is outstanding, a -5 one still waiting included. An AI
    invoke still queued when its session ends is dropped, so it never runs after the session. The UI never sends
    `if_free`, so its invokes always queue.
  - **A deny list for the AI's invokes, in the DLL, for background requests only:** network RPCs (`FUNC_Net`),
    console-command executors, quit / level travel / restart, actor destruction, save-slot write / delete, and the
    debug-camera toggle (pointing to `write_debug_camera`).
  - **Parameters by name and type:** the server reads the function's signature and builds the buffer with the UI's
    `ParamBufferBuilder`, requires a live instance address, and decodes out parameters and the return value.
  - Not asked, taken as the survey recommended: the MCP never sends `direct_call` or `set_invoke_timeout`; an invoke's
    MCP timeout follows the DLL's `invoke_timeout_ms`; `write_memory` caps at 4 KB and returns the bytes before and
    after; raw writes and invokes do not follow the experimental switch (the decision named four features, and the
    UI's Console and Live Walker are not gated).
  - **D2-2 defects found by the same survey, fixed in D2-3's build:** `write_debug_camera` reported the guarded
    command's -1 / -6 / -17 as success (it answers `state`, not `code`); a queued (-5) debug-camera ON recorded no
    owner, so the AI could not turn it off and its session end did not release it; the MCP's 30 s timeout could end
    before a user-set invoke timeout.
- ✅ **`[UI-ELEVATED-ACCESS-DENIED]` fixed in build 3709** (the maintainer asked for it, 2026-11-12). A UI that is
  not elevated, refused a game's pipe, now says "PID N runs as administrator (elevated) or under another Windows
  account, so Windows refused this UI its pipe. Close UE5DumpUI and start it as administrator, or start the game
  normally, then connect again." It used to show only "Access to the path is denied.". An elevated UI refused is told
  another process probably made the pipe name, and so is the MCP server, which now asks its own elevation. Proxy
  Deploy's post-inject retry stops on a refusal, and its tooltip and the shipped guides no longer promise a UAC inject
  that auto-connects: the inject picker cannot even list an elevated game for a UI that is not. Proof: dev-log 3709 and
  verification-register.md `[PIPE-PER-PROCESS-2026-11-06]` item 4.
- ✅ **`[CT-INITFAILED-HEADLINE]` fixed in build 3708** (the maintainer asked for it, 2026-11-12). INIT_FAILED covers
  an aborted init (the server may be up) as much as a server that did not start. Every INIT_FAILED message now names
  both: "The DLL loaded, but its start-up did not finish: the scan was cut short, or the Pipe Server did not start."
  It used to open with only "initialised, but the Pipe Server failed to start", which the live provoked case
  contradicted. The same change covers the CT, its log line, the generated records (`CeReadinessLua.InitFailedMessage`,
  renamed from `PipeFailedMessage`) and the enum docs. Proof: dev-log 3708 and verification-register.md
  `[PIPE-PER-PROCESS-2026-11-06]` item 5.
- ✅ **`[SHUTDOWN-SEETHRU-WAIT]` fixed in build 3709** (the maintainer asked for it, 2026-11-12). A queued game-thread
  invoke's wait now ends when a shutdown meets a game thread stalled past 1 s (-5, still queued), so a teardown no
  longer waits out the invoke timeout behind a worker parked on a frozen game. Measured: CE untick 25 ms from
  `Cleaning up` to `Stop entry` (was 11.3 s), and a bare `UE5_StopPipeServer`'s drain satisfied in 11 ms (was a 5 s
  TIMEOUT). The same change keeps See-through's and Fly's records when a call that did not run would have cost them.
  Proof: dev-log 3709 and verification-register.md `[PIPE-PER-PROCESS-2026-11-06]` item 12.
- ✅ **`[DBGCAM-RELEASE-STALLED]` fixed in build 3707** (the maintainer chose option 1, 2026-11-11): an AI session's
  camera release that timed out behind a stalled game thread is owed, and the DLL sends the OFF again once the queued
  one has run. Proof and what was not reached: dev-log 3707 and verification-register.md item 24.
- **The experimental opt-in binds the AI too:** Fly, See-through, Keep Foreground and the force-field tools refuse
  while the UI's experimental switch is off, so nothing the AI starts runs behind a card the user cannot see.
- Every state-changing tool is named `write_*`, carries `requiresUserInteraction` (Claude Code then asks on every
  call in every mode, an allow rule notwithstanding) and `destructiveHint: true`. Elicitation is not used: the desktop
  app's Code tab declines it unseen. Measure both permission modes again, and record the Claude Code version (the
  marker needs 2.1.246 or later). *(2026-11-14: "declines it unseen" was never measured; elicitation stays unused
  for another reason, a hook can answer it with no human: [mcp-write-approval-eval.md](mcp-write-approval-eval.md)
  §5.)*

**D2 (in three builds, above):** `write_mem`, `invoke_function`, the toggles, teleport and force field. Each carries
`_meta["anthropic/requiresUserInteraction"]`, which makes Claude Code ask on every call, even under an allow rule.
Measured 2026-11-11 (verification-register.md `[PIPE-PER-PROCESS-2026-11-06]` item 15): under the machine's
`defaultMode: "auto"`, `scan_start` -- outside the `read_*` allow rule, not read-only, not destructive -- ran without a
prompt, while `--permission-mode default` denied it. An allow rule alone does not keep a tool from running in auto
mode, so the marker is required, not a nicety; mark the write tools `destructiveHint: true` as well, and measure both
modes again.
What D2 must not take from the UI: the global holds (force field, teleport markers) and the game-thread invoke queue
-- an MCP write reports a conflict rather than override the UI's.

The 2026-11-06 review had leaned to the UI as the broker for anything that writes or toggles.

**D3, evaluated 2026-11-14; Phases 1, 1b and 2 shipped in builds 3714-3718: grants instead of a prompt on every write
`[MCP-WRITE-GRANTS-2026-11-14]`.**
The maintainer found God mode needing Allow on every call impractical, and doubted that `write_memory` /
`write_invoke` should ask every time when a CE user is never asked; they asked for an evaluation written down, no
implementation yet. The plan, the rejected routes, the measurements and the decisions are in
[mcp-write-approval-eval.md](mcp-write-approval-eval.md). In short:
- the marker moves from the writes to a few grant tools (Claude Code's docs name that use); the server refuses any
  covered write with no grant, through one choke point over `IMcpGame`;
- a gameplay-toggles grant and a movement grant per game run; a per-function invoke grant after M1, with
  indirection, `ExecuteUbergraph_*` and online-service functions refused; `write_memory` and `write_force_field`
  stay asked every call, and a typed `write_field` under a class.field grant is Phase 2;
- grants end with the server process or the game run (pid + `process_creation_time`), or on revoke;
- hosts other than a Claude Code at or above the floor are read-only unless their own registration passes
  `--writes=any-host`; any doubt falls back to today's per-call prompts;
- **decided by the maintainer, 2026-11-14:** Phase 1 includes the UI half. The gameplay cards name who holds each
  feature (`get_holds`), and a new "Block AI writes" switch refuses every AI write and ends every grant when turned on.
  With the cards' existing OFF buttons, that is how the user stops an AI. No copy-text buttons (the eval's §4.10).
Phase 0, 2026-11-16 (the eval's §6.1): **M1** a marked prompt shows every argument in full (140- and 220-character
values, wrapped) -- invoke and field grants can ship; **M10** it shows the tool's name only, not its title or
description -- grant names must state their scope; **M6 / M6b** subagents and workflow agents share the session's
server, and a subagent's prompt is indistinguishable from the main conversation's -- the agent_id deny hook is
required. Not measured, by decision (maintainer, 2026-11-17: not for now): M2-M5 (permission-mode switches), M7
(needs Phase 1's log line), M9's idle lifetime. Side
findings, all fixed in build 3713: `[MCP-INSTR-CLAIMS]`, `[INVOKE-DENY-INDIRECTION]`, `[WRITEMEM-OWN-IMAGE]`.

**Phase 1 shipped in build 3714 (2026-11-16; the maintainer took every §8 recommendation).** The grant core and gate
(`McpGrants`, checked inside `McpGameLink` on every send), the host decision and `--writes`, the two grant tools plus
`read_grants` / `revoke_grants`, refused out-of-range values, the "Block AI writes" switch (server and window), the
`--mcp-agent-guard` hook, and See-through's own-claim OFF in the DLL. A fresh-context review's two MED and two LOW were
fixed before the build (an OFF of what the server does not hold is no release; See-through's OFF ends only the AI's
claim; a release needs `if_free`; the time-dilation wording). Its follow-ups, each closed or decided by 2026-11-17:
- ~~**Live checks**~~ ✅ all five closed 2026-11-16 (build 3715; verification-register.md, "MCP write grants, Phase
  1"). The default (Manual) permission mode stays with Phase 0's M2-M5: the maintainer runs auto mode.
- ~~`[MCP-GRANT-USES-RELEASES]`~~ ✅ fixed 2026-11-16 (the uses count no longer counts releases).
- ~~**The cards' holder labels**~~ ✅ shipped in build 3716 (dev-log 3716), after three review rounds; proven live
  (verification-register.md, "The cards' holder labels": all six closed, the edge states 3-6 on 2026-11-17 with
  build 3719; row 5's premise was corrected -- a departed AI's queued camera ON is dropped, and an OFF is owed only
  when the camera is on as it leaves). The DLL now records who toggles the debug camera through an invoke of its own
  functions.
- ~~**Phase 1b, invoke grants**~~ ✅ shipped in build 3717 (dev-log 3717): one UFunction per grant, the AI's invoke
  deny list from a scan of the UE 4.18-5.8 sources; proven live (verification-register.md, "MCP invoke grants, Phase
  1b": all three rows closed 2026-11-17, the Claude Code prompt and a Blueprint function included).
- ~~**Phase 2's `write_field`**~~ ✅ shipped in build 3718 (dev-log 3718): one field of one class per grant, written
  on that class's live instances and its subclasses'; `get_object` names the DLL's template verdict, which the server
  refuses a class default and an archetype by. Two review rounds (26 and 22 rows) fixed; proven live
  (verification-register.md, "MCP field grants, Phase 2": all four rows closed 2026-11-17, row 3 narrower than
  written; a Blueprint class's field, a packed bool on a live object and the Claude Code prompt included).
- **Phase 3 (optional)**: an "AI sessions" card (the eval's §7). **Not for now** (maintainer, 2026-11-17: the
  holder labels and "Block AI writes" already let the user see and stop an AI; decide again after real use).
- **Phase 2's shipped choices, accepted as they are** (maintainer, 2026-11-17): the grant's `field` / `class` names;
  DLL 3718 for field grants; the instructions' trimmed lines (each tool's own description says them); the invoke
  object check by short class name; the corrected holder-labels row 5 and the narrower Phase 2 row 3; the
  `[[nodiscard]]` sites left unannotated.
- ~~`[INVOKE-OBJECT-PARAM-CLASS]`~~ ✅ fixed 2026-11-17 (red, then green; its review's 2 LOW and 4 INFO fixed): a
  top-level object argument (strong, weak or soft) must be of the parameter's declared class or a subclass, by short
  name; a class parameter takes a class object (its class chain reaches Class); an interface parameter, an Object one,
  a struct's object field and an unread declared class are held to liveness only (a lazy one takes only 0). A chain
  that cannot be read is refused without a claim about the object's kind. Shipped in build 3719 and checked live
  (`mcp_client.py invokeparams` step C: GetPlayerControllerID given the pawn refused, given the PlayerController run). ~~Original:~~ (LOW, hardening, from Phase 1b's review; refuted as a defect): an object argument of
  `write_invoke` or `write_invoke_granted_function` is checked for being a live object, never against the parameter's
  declared class (walk_functions' `obj_class`), so a native function can be handed an object of another class and
  call through its vtable. The grant's sentence says "any arguments", and a scalar can crash a game as well, so this
  narrows one route only; worth doing for both invoke routes when the call builder is next touched.

### Decisions (maintainer, 2026-11-06)

- Order A → B → C → D, and A and B ship as separate builds.
- n = 6.
- The worker budget, not a one-heavy-command gate.
- Name `UE5DumpBfx_<pid>`; the new DLL serves no legacy name.
- The UI behaviour above, the legacy-only refusal included.
- Tools take the first pipe and offer `--pid`.
- CE untouched.

**Stale code comments: rewritten in build 3695.** Fern.h's cap comment, `LaneRoutingPipeClient.cs`'s "must be bulk
because the class caches race", the `firstConn` remarks in Tot / Frieren / Genau / Mimic, and Fern.cpp's note that
Aura's workers read the global cancel flag.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[UI-MCP-AUTOMATION-2026-11-06]`. Grep the tag; tags resolve across files.

## 🧭 Maintainer request 2026-11-06 — guard MinHook's trampoline build, then bump minhook `[MH-TRAMPOLINE-PREFLIGHT]`

**Why.** MinHook's `CreateTrampolineFunction` trusts its own length decoder (hde64). When hde64 misreads an
instruction without flagging it, MinHook returns MH_OK with a trampoline that runs different code. The game then
crashes or misbehaves in the hooked function with nothing logged. Both the pinned hde64 and upstream's rewrite have
such a class; the measurement is [vendor-pin-reviews.md § minhook](vendor-pin-reviews.md#minhook). The maintainer
chose (2026-11-06): guard on the pin first, then bump.

**Step 2, the guard (this programme):**

- `dll/src/Falsch.{h,cpp}` (TrampolinePreflight) replays the x64 walk over a copy of the target's bytes and checks each
  instruction MinHook copies against Zydis: the length, the encoding MinHook's classification assumes, the branch
  target it computes, and where the displacement it re-points sits. An instruction copied unchanged must carry no
  position-dependent operand. A RIP-relative reference farther than a trampoline up to 1 GB away can re-point is
  refused too: MinHook truncates the displacement without checking that it fits, at every revision.
- `Falsch::ReadTarget` is the holder's readability check, now shared by every target. VirtualQuery over the span
  MinHook reads, then a SEH copy: MinHook reads with no SEH inside its spin lock, and ProcessEvent's address had only a
  non-zero check. This also covers upstream `7586d1a`, the `IsExecutableAddress` VirtualQuery check, on the pin.
- Every hook that gets enabled (ProcessEvent in Stark, Grausam's three user32 exports) calls `Falsch::VetHookTarget`
  first; an Unsafe verdict is logged and the hook is not created. The holder is exempt because it is never enabled.
  `InvokeScriptTests.EveryEnabledHook_IsVettedBeforeMinHookBuildsItsTrampoline` pins it.
- `check_lager_vendor_sync` also hashes the MinHook surface Falsch models: `CreateTrampolineFunction`, its defines,
  the rebuilt-instruction structs, and hde64's `F_ERROR` / `F_IMM*`. A minhook bump that changes any of these fails
  the gates until Falsch's replay is re-read. The hash is the same at the pin and at `8af6b4a`.
- Review round 1 (adversarial; the real Falsch beside MinHook's real builder, both decoders, 5.57M function starts):
  0 false positives on real code. Fixed:
  - a jump inside the patch landing elsewhere in the trampoline (862 enumerated shapes, 0 in real functions);
  - a RIP-relative read of the patched bytes;
  - an unchecked hde64 displacement value;
  - a later branch into +1..+4;
  - execute-only pages, which are readable and are now taken;
  - the wiring pin, which could not see an ignored verdict.

  vendor-pin-reviews.md § minhook has the detail, and the maintainer's decision not to report `trampoline.c`'s gap
  upstream.
- Falsch is Zydis's second user. `tools/verify/zydis_bump_diff` replays its verdicts against both Zydis revisions
  (the FALSCH line).
- ✅ The two INFO notes left open then, **done 2026-12-30, red then green** (`[HOOK-REFUSAL-STANDS-2026-12-30]`):
  - A ProcessEvent the pre-flight refused is not asked about again by itself while its code is what was refused
    (`Stark::RefusalStands`): one log line, no budget spent. A feature switched on by the user still asks.
  - The target is read again after MinHook copied it, before it is switched on (`Falsch::StillAsVetted`); a patch that
    landed in between refuses the hook, takes it back and leaves the other tool's bytes alone. The foreground lock's
    three hooks do the same. Tests: `stark_dispatch_test` HOOK unsafe / changed / not switched on, `grausam_window_test`
    REFUSED / CURSOR, `frieren_export_test` HOOK.08-10.
- ✅ **Live, build 3693** (`tools/verify/falsch_live.py`): DumperTest Shipping (UE 5.4) and DumperTest58 Shipping
  (UE 5.8). ProcessEvent's hook installs through the pre-flight ("4 instruction(s) copied, Zydis agrees"), FIRE
  `Conv_IntToString(42)` returns "42", and the foreground lock goes on (1) and off (0) with no refusal logged.

**Step 2 shipped in build 3693.** **Step 3, the bump: ✅ DONE 2026-12-01** (build 3782, `[MH-BUMP-2026-12-01]`; the
maintainer, once upstream had fixed both gaps). The record is in vendor-pin-reviews.md § minhook. What was decided before
that, kept: **deferred to a trigger (maintainer, 2026-11-06).** It is not needed now. On every target we hook, both decoders build identical trampolines, and Falsch makes either decoder safe.
What the bump would add is fewer refusals on targets we do not have yet. Bump when one of these happens:

  - a log shows `MH_ERROR_UNSUPPORTED_FUNCTION` (MinHook's own decoder refused a target);
  - Falsch refuses a real target with "hde64 measures the instruction at +N as X bytes, Zydis as Y": the pinned
    decoder's mis-measurement, which the upstream rewrite fixes;
  - upstream tags a release containing `72fca12..8af6b4a`.

The checklist is in vendor-pin-reviews.md § minhook; `falsch_live.py` and the gates are the re-checks.

## 🧭 Maintainer request 2026-11-06 — the DLL's named pipe rejects remote clients `[PIPE-REJECT-REMOTE]`

**Why.** Fern's `AcceptLoop` created `\\.\pipe\UE5DumpBfx` with default security and no
`PIPE_REJECT_REMOTE_CLIENTS`. A client holding this user's (or an admin's) credentials on another machine could open
`\\host\pipe\UE5DumpBfx` over SMB and drive the DLL, which writes game memory and invokes UFunctions.
`[UI-MCP-AUTOMATION-2026-11-06]` names the same gap for a future UI-side server.

**Step 1, shipped in build 3694:** `PIPE_REJECT_REMOTE_CLIENTS` on the pipe mode in Fern's `AcceptLoop`, which every
proxy flavour links too. No test target compiles Fern.cpp, so
`InvokeScriptTests.EveryNamedPipeTheDllServes_RejectsRemoteClients` pins the flag on every `CreateNamedPipe` call under
`dll/src`.

**Step 2, an explicit DACL (this user + SYSTEM, deny NETWORK): evaluated, NOT shipped.** The pipe keeps the default
security. `tools/verify/pipe_remote_probe.py matrix`, 2026-11-06, from a non-elevated session. An open of
`\\localhost\pipe\<name>` goes through this PC's own SMB server, so the pipe sees a remote client and no second machine
is needed. A control pipe (no flag) opened over that path, so every refusal below is real:

| probe pipe | local open | remote open (SMB loopback) |
|---|---|---|
| default security, no flag (Fern before) | opened | **opened** |
| default security + flag (Fern now) | opened | refused, err 5 |
| candidate `D:P(D;;GA;;;NU)(A;;GA;;;SY)(A;;GA;;;<user>)` | opened | opened |
| candidate + flag | opened | refused, err 5 |

- **The loopback client did not exercise the deny-NETWORK ACE.** The server end impersonated each client: the
  loopback one presents the caller's own interactive token (INTERACTIVE present, NETWORK absent). A client from
  another machine logs on over the network and would carry NETWORK, but nothing here measures that.
- **What nullptr security gives**, read from a probe pipe and from the live DLL pipe alike, for a non-elevated
  creator: `O:<user>G:<user>D:(A;;FA;;;SY)(A;;FA;;;BA)(A;;FA;;;<user>)(A;;FR;;;WD)(A;;FR;;;AN)`: SYSTEM,
  Administrators and the creator-owner have full control, Everyone and Anonymous may read, and there is no integrity
  label.

Why it is not shipped:

1. **It adds nothing against SMB clients.** The flag refused the loopback client, whose token carries no NETWORK
   SID, so it keys on the open arriving through the SMB server, not on the token. Those are the clients deny-NETWORK
   aims at.
2. **It would let a non-elevated process into an elevated game.** For an elevated creator, the creator-owner ACE
   becomes the token owner, which by Windows' default is BUILTIN\Administrators for an elevated administrator. The
   user's own SID is then absent from the DACL, and a non-elevated UI cannot open the pipe for writing: the UAC
   boundary holds. An ACE naming the user SID would admit any medium-integrity process of that user to a DLL that
   writes the elevated game's memory. *Not measured*: an elevated process needs a UAC prompt, which an unattended
   session cannot answer. The default-owner rule is Windows' documented default.
3. **It would refuse clients that work today.** An elevated admin UI facing a game that runs under another account
   is admitted today through the Administrators ACE; the candidate has none. A local client whose token carries
   NETWORK would be refused too. That includes a process in an SSH session if its token carries NETWORK, which is
   how `[UI-MCP-AUTOMATION-2026-11-06]` plans to reach the pipe from another machine. *Measured 2026-11-11* (OpenSSH
   server installed by the maintainer): with today's default security, a process in an administrator's SSH session
   runs at High integrity and opens the pipe of a normal and of an elevated game (verification-register.md
   `[PIPE-PER-PROCESS-2026-11-06]` item 18). Whether its token carries NETWORK was not read.
4. **The load path does not change anything.** Fern's `AcceptLoop` runs on a thread the DLL starts itself, so the
   pipe takes the game process's primary token whether CE, `inject.py` or a proxy loaded the DLL. CE Lua never opens
   the pipe: it uses the C exports and the Mimic mailbox.

If a DACL is wanted later, the one that only tightens keeps SYSTEM, Administrators and the owner (`OW`) and drops the
Everyone and Anonymous read ACEs. Any open, even one asking only READ_CONTROL, takes one of the three pipe instances:
the probe's READ_CONTROL open logged `Client connected`. Measure the elevated combinations at a UAC prompt with
`pipe_remote_probe.py` before shipping it.

**✅ Live, build 3694** (DumperTest Shipping, UE 5.4, injected with `inject.py` from a non-elevated session; DLL
sha256 `93aeae24…`):

- `pipe_client.py get_pointers`: build 3694, all four globals, 24,530 objects.
- `pipe_remote_probe.py live`: the control was reachable, the local open succeeded and the remote open was refused
  (err 5), and the pipe's SDDL is the default above. `get_pointers` worked again afterwards.
- UE5DumpUI (the AOT build 3693 in `dist\`; PipeClient unchanged): Connect showed "Connected — UE504 (24530
  objects)" with both lanes, then Disconnect.
- CE mailbox (`mailbox_poke.py`, CMD_QUERY_PTR x2): PASS, and its GWorld equals the pipe's.
- `pipe-0.log`: no ERROR lines. The refused remote open left no log line.
- Not run live: a proxy-loaded DLL (the proxies are built with the flag, but DumperTest carries no proxy), and every
  elevated combination.

## 🧭 Maintainer request 2026-11-04 — what moving the UI's hard-coded English into en.axaml would take, ahead of UI languages `[I18N-READINESS-2026-11-04]`

> **Status (2026-11-05): P1 and P3-P5 done; the safety nets done too** -- `Res.FormatTemplate` degrades a misfit
> template instead of throwing; gate `check_res_format` (every formatted template fits its call); the status ratchet
> counts `+=`, ignores logic literals and refuses growth on `--update`; gate `check_ui_literals` (a ratchet over
> code-behind controls and dialog / error / progress messages, 176 sites in 19 files). **Remaining: P2**, when a panel's
> strings move.
> **Policy, from the maintainer (working-lessons §6):**
> open an architecture a second language can be built on, Traditional Chinese in view; English stays primary and the
> layout never changes per language; one English word with different meanings keeps different keys; no schedule yet,
> so strings move when a file is touched, never in a sweep. **Was:** scoped, not started. The question was what problems moving the
> remaining hard-coded English into `en.axaml` would raise, as preparation for more UI languages later. The ask's ground
> rules: English stays primary, and another language that overflows the layout or lacks glyphs is out of scope.
> `[VM-INLINE-STRINGS]` (2026-09-26: the existing view-model status literals stay) stands until the maintainer changes it.
> Survey: workflow `wf_1ac0aed5-5f5` (four read-only readers, 2026-11-04). The label-as-value rows (P2), the parse-back
> anchor (P3) and `[PARTIAL-UNIT-PLURAL]` were re-checked by hand. ⚠ **Every count below is a regex or tokenizer
> estimate, and the readers' counts of the same thing differ by up to 50%. Re-derive before sizing any work.**

**Where it stands.** `en.axaml` holds 1914 keys, bound 1779 times by `{StaticResource str.…}`, and the views hold no
inline English (`check_axaml_strings`). C# reaches the dictionary through `Core/Res.cs` (`Res.Get` / `Res.Format`, about
156 calls). `check_vm_status_literals` freezes 545 `StatusText` / `…Status` literals in 22 view models. **Outside both
gates: about 1,311 multi-word display literals.** About 700 are in ViewModels, 190 in Views code-behind dialogs, 220 in
UI-facing Services, and the rest in Models, Core and Helpers. There are also 12 enum-bound ComboBoxes that show raw member
names; they have no literal, so no scan finds them, and `ValueScanType` names are also the wire value
(`DumpService` sends `ToString()`), so never rename a member for display. Size the work from an inventory, not from the
ratchet's baseline, which understates it by more than 2x.

**Prerequisites. Do these before moving any string:**

> 📦 **Archived 2026-11-20:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[I18N-READINESS-2026-11-04] P3`. Grep the tag; tags resolve across files.

| # | Severity | Problem | Fix |
|---|---|---|---|
| P1 | ✅ **DONE 2026-11-05** (was HIGH) | ✅ red `8f5d7622`; green: the commit that marks this row. `Res.Lookup` (internal; the app's default is unchanged) is replaced once by the test assembly's `EnStringsModule` ([ModuleInitializer]) with en.axaml read through `StringTable.Parse` -- in UE5DumpUI.Tests, compiled into HeadlessTests as a linked file, and kept OUT of the app, where it put System.Xml.Linq in the AOT image (+3.1 MB, build 3689, not shipped); a run that cannot find the file throws rather than reading "". The headless `StringTableFidelityTests` pins `StringTable` against Avalonia's own loader, all 1914 keys: **Avalonia keeps leading / trailing whitespace** (a `.Trim()` mutation turns exactly the 11 such keys red), which answers the live check this row asked for. Installed, it turned up one test pinning a C# fallback the app never shows (`AobMakerActivateResultTests`: "Registered CE symbol 'gworld_addr'." where en.axaml says "… — it re-scans on enable, so it survives a game restart."); fixed to the real sentence. C# 7452 passed, 0 failed; headless 71. Still to do, gradually: retire the `Say(key, fallback)` copies, the two `StringLookup` seams and the 14 private readers. Was: **Headless tests read every `Res` string as `""`.** `Res.Get` returns `""` when there is no `Application.Current`, and every `UE5DumpUI.Tests` run has none. About 370–580 asserts compare an English literal with a status or message member, and each moved literal turns its asserts red. Worse, about 160 `DoesNotContain` / `NotEqual` asserts and 37 "stays empty" asserts keep passing on `""` and stop testing anything. Today's workarounds duplicate the English. `AobMakerStatus.Say(key, fallback)` has 132 sites, pinned by 125 hand-written `Same()` rows in `AobMakerWordingTests`. Two view models have a `StringLookup` seam. At least 14 test files hand-roll an `en.axaml` reader. This is why `[VM-INLINE-STRINGS]` judged the move expensive. | Add one seam to `Res`: an internal lookup delegate that defaults to `Application.Current.TryFindResource`. Add one `[ModuleInitializer]` in the test assembly that parses `en.axaml` once and installs it. Existing asserts then check the real sentence, and the `Say` fallbacks, the `StringLookup` seams and the private readers can be retired gradually. Confirm once in the live app that a value with leading whitespace (`str.Dump.Header.EnumsUnread`) renders the way the raw text says. |
| P2 | HIGH | **A label that is also the value.** These ComboBox options are English strings parsed back by a `switch` with a catch-all default, compared with `==`, sent to the DLL, or saved: `SpcQueryViewModel.ParsePredicate` (`_ => SpcPredicateKind.Any`) and its abs-kind and join-mode parsers; `SnapshotViewModel`'s max-dataset, family and quota labels (`LabelToMb`); `ClassPivotViewModel.IsSnapshotSource` (`== "Snapshot"`); `PointerPanelViewModel.LabelToVersion`. Six are saved as label text in `Models/UiOptionsSettings.cs`. A translated label falls into the default arm, which is always the least restrictive one (Decreased runs as Any, a cap becomes no cap), and nothing errors. A label saved under one language does not restore under another. That is about 11–13 lists, and 56 test lines in 8 files set the labels directly. | Give each option a label and a key (the repo's `ValueSortOption(Label, Key)` record, or `SelectedIndex` as `AddressFormatOptions` does). Save the key, and map today's English labels to keys when ui-options loads. CLAUDE.md lists `SelectedItem` bound to a non-string among the failures that appear only after trimming, so check with `-Mode Publish`. |
| P4 | ✅ **DONE 2026-11-05** (was HIGH) | ✅ red `6de9f163`; green: the commit that marks this row. The CE XML export's enum note is an English constant (`CeXmlExportService.EnumNamesUnavailableExportNote`); only the status line's copy comes from en.axaml. The standalone trainer's untick quotes the record Description through `CeLuaHygiene.EscapeLuaString`. A generated CT's categories come from `KeywordScoringTable.CtGroupName` / `PropertyScoringTable.CtGroupName`, apart from the chips' `DisplayName` (the same English words today). The trainer Descriptions and the CE group names are marked do-not-localize. `ArtifactTextTests` pins all of it, plus that no script generator or exporter (CeXmlExportService's status helper aside) reads the string dictionary. The Object Tree filter labels (UE class names) are left for P2, which owns the option lists. C# 7467 passed, 0 failed (red: 4). Was: **Artifacts and external identities must stay English.** `"Teleport to cursor"` is both a button and a CT record's Description. `StandaloneTrainerScriptGenerator` finds records by Description with `getMemoryRecordByDescription`, unescaped. The CE group names (`TeleportViewModel.CeGroupDll` / `CeGroupTrainer`) are find-or-create keys. `CheatTableRow.Category` groups by the chip's display name. The Object Tree filter labels are UE class names sent as filters. `CeXmlExportService` already writes an `en.axaml` text (`str.Export.EnumNamesUnavailable`) into exported XML. | Keep generator and export output (Lua, .CT, CE XML, CSX, SDK, USMAP) out of the dictionary. A text shared with the UI gets two sources: a UI key and an English constant. UE identifiers are never translated. |
| P5 | ✅ **DONE 2026-11-05** (was MED; the DLL error codes stay "later") | ✅ red `4c4095dd`; green: the commit that marks this row. `Constants.cs` gains a do-not-localize protocol-text block (`DllErrorUnknownCommand`, `DllErrorFunctionNotFound`, `DllErrorNoInstanceFound`, `AobMakerErrorUnknownType`, `WindowsIoBeingUsed`); the five matchers (DumpService, PointerPanelViewModel ×2, AobMakerBridgeService, ProxyDeployService ×3) use them, and `ProtocolTextTests` pins the DLL's three to the source expressions that send them. C# 7460 passed, 0 failed (red: 5). Was: **Text that is protocol.** The DLL's ~90 distinct `MakeError` texts have no code field, and the UI branches on some of them: `DumpService` reads `StartsWith("Unknown command")` as a stale proxy, and `PointerPanelViewModel` matches "Function not found" and "No instance found". | Keep DLL text in English and out of `en.axaml`. Move the matched openings to the magic-strings file, marked do-not-localize. Later, add a `code` to `MakeError` for the few texts the UI branches on, and keep the text match for old proxies. Error lines that mix languages are acceptable for an English-primary UI. |

**While moving:**
- **Whole sentences, not fragments** (MED). These cannot be translated as pieces: plural ternaries (`entr{y/ies}`,
  is/are), fragment keys with a leading space (`str.Dump.Header.*`, `str.DumpAll.Index.*`), the `+=` clause chains in
  Live Funcs, and English nouns passed into helpers (`PartialResultNotice`, see `[PARTIAL-UNIT-PLURAL]`). Use one template
  with `{n}` per sentence, a key per variant (…One / …Other), separators inside the key, and enums rather than English
  nouns in helper arguments.
- **Verbatim** (LOW). Do no rewording in a move commit: the docs and the wiki quote UI labels in three languages, and no
  gate checks them.
- **Logs stay English** (LOW). `ProxyDeployViewModel.SetOperationResult` writes one string to both the status line and
  the log. Split it when it moves.
- **Ratchet mechanics** (MED). A move makes a file's count drop, and `check_vm_status_literals` fails until `--update`
  runs. `--update` rewrites the whole baseline with no checks, so a new literal elsewhere in the same run is accepted. An
  `== "ok"` operand keeps a moved line counted, and `+=` is not counted at all. In each commit, run the gate without
  `--update` first and confirm it lists only "shrank" rows. Better: make `--update` refuse when any file grew, ignore
  `==` / `!=` operands, and count `+=`.

**Gates worth adding** (MED):
- A `Res.Format` placeholder check: each key's highest `{n}` + 1 against the argument count, plus unescaped braces. The
  52 call sites have 0 mismatches today, but nothing enforces it.
- `Res.Format` catches `FormatException` and falls back to the en template.
- A wider hard-code gate, added path by path: `Text =` / `Content =` / `Title =` in Views code-behind, and literals
  passed to `SetOperationResult`, progress `Complete` and `ShowAsync`. Exempt the generators explicitly.

**For a second language later (not needed now):**
- **Restart to apply.** The views use 1779 `StaticResource` bindings and 0 `DynamicResource`. Merge the language
  dictionary in `App.Initialize`, before `MainWindow` is built, and record the decision in working-lessons §6.
- **An overlay added after `en.axaml`, never a replacement**, so a missing key falls back to English instead of crashing
  at load time.
- **No `new ResourceInclude(...)` from C#.** It raises IL2026, which `TreatWarningsAsErrors` makes fatal and only
  `-Mode Publish` reports. Compile each language into the exe as an `x:Class` dictionary, or build the dictionary from a
  source-generated file.
- **A parity gate for each non-en file:** its keys are a subset of en's; each key has the same placeholder indices,
  format specs and leading/trailing whitespace as en; and a list names the keys allowed to equal en (glyph-only values,
  URLs, tokens).
- **Switch the dictionary, and at most `CurrentUICulture`; never `CurrentCulture`.** `SnapshotStore` parses typed values
  with `InvariantCulture` + `AllowThousands`, so a comma-decimal display invites "1,5" being read as 15.
- **Translator context.** 110 texts are shared by 389 keys ('Class' ×15), and some keys sit in the wrong namespace.
  ⚠ **Maintainer, 2026-11-05: one English word with different meanings keeps different keys** (working-lessons §6) --
  merge into `str.Common.*` only where the meaning is the same. Edit by `x:Key`, never by value.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[FFRS-2026-10-09]`. Grep the tag; tags resolve across files.

## 🐞 Maintainer report 2026-10-08 — IS Defense (UE 4.10) is not refused as unsupported `[UE410-2026-10-08]`

The maintainer added IS Defense's logs as an unsupported UE game (docs/test-games.md has its row) and said the UE 4.10
source and editor are installed for when they are needed.

- ✅ `[LIVE-3646]` **Build 3646's live checks, 2026-10-09** (quota-limited: the maintainer chose three; the rest
  is listed as not run):
  - `[UE-OVERRIDE-411]` / `[UE-OVERRIDE-HINT-AUTO]`, DumperTest58 Shipping (UE 5.8), through the pipe: 4.15 refused
    ("its UFunctions keep NumParms / ParmsSize behind +0xB0, where UE 4.15's layout puts them behind +0xB2 ... The
    override was not applied"); 5.05 accepted (`get_pointers`: 505, `is_user_override` true); Auto put 508 back at
    once (`auto_restore: "restored"`, the override flag cleared), and the UI then showed 508 Detected, Override Auto.
    The new tooltip was read from the strings; the automation could not raise the hover. Not run: Auto with no
    detection on record (the next-launch path), an override on a UE4 title.
  - `[VER-410-GATE]`, IS Defense (UE 4.10.2) through its refreshed proxy: "PE VERSIONINFO says UE 410, below the 411
    floor, CORROBORATED by the exe's own engine build string '4.10.2-0+++depot+UE4-Releases+4.10' -- accepting it at
    tier 1", then "SKIPPING the scan", no GObjects batch; `get_pointers`: 410, `is_version_too_old` true, 0 objects;
    the System tab's red "Unsupported engine" notice. Two LOWs found, below. Not run: the b25 C / D marker exes,
    NEKOPALIVE.
  - `[CT-DETAIL-COVERS-LIST]` and UE 4.15's parameters, Extinction (proxy refreshed by hand to 3646, see
    `[PROXYREFRESH-NONSHIPPING-EXE]`): Actor::ReceiveTick 976 calls, Params "1 (4B)"; chosen for parameters and a
    stack, Call Trace loaded 1,004 calls over 4.2 s, each with its parameter copy, 125 with a stack; the Parameters
    tab read **DeltaSeconds 0.0167** (60 fps) -- the 4.11-4.17 UFunction tail read right; the Call stack's 16 frames
    all resolve into Extinction.exe and none is named, as expected (ReceiveTick is a Blueprint event reached from
    native tick code: no caller is a UFunction entry), so naming on 4.15 is still not exercised. The list kept its
    floor: dragging the pane's handle stopped with the list at about 512 and Where whole.
  - Also seen: `launch_dumpertest.py` printed "the cap is this machine's saved FrameRateLimit=30".
  - Not in this release, so not run: `[LF-EXPOFF-TRACE]`. Not run: Mimic's invoke slab (the CE mailbox path).
> 📦 **Archived 2026-12-29:** 5 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[REFUSED-STRIDE-NOTICE]`, `[TOOOLD-VERSION-TEXT]`, `[PROXYREFRESH-NONSHIPPING-EXE]`, `[OVERRIDE-REVIEW2-LOWS]`, `[CT-FLOOR-208]`. Grep the tag; tags resolve across files.

- ✅ `[EXPOFF-ROUND3-PAUSED]` **BUILT 2026-10-14, in source** (dev `8ffccb75`..`17f4c0ba`, 43 commits: round 3's 19
  carried onto today's dev, the first review's MED + 7 LOW and the re-review's 2 LOW + 1 INFO, each red then green):
  MED -- an untick decides Fly from the DLL's flag, not `_flyActive`, which `ApplyFlyReadout` clears with no pawn, so a
  flight on a menu or loading screen is turned off; an untick waits for the connect prime; Keep Foreground goes off
  last; only an untick still owed (persisted as experimental.json `teardownOwed`) is torn down at a connect, and the
  debt is paid only when the teardown knew what ran and every OFF it sent landed; a Detect while a Stealth hold runs
  only reads, and the release follows the card's own armed hold (new badge `Armed @0`, `str.TP.StArmed` /
  `str.TP.StRearmRefused`); an untick gives Live Funcs' kept trace back at once (`pe_trace_release`), also when the
  Stop's reply lands after it; the tabs that lock the box are one answer the tooltip and the view share. On dev: C# 6641
  (6640 passed, 1 skipped), headless 68 / 68. Live check owed: `[LF-EXPOFF-TRACE]`'s list below. ✅ **Both below done 2026-12-29, red then green; in build 3839:** the untick waits for the ON still on its way, and
  the fly_toggle path has its tests. Noted by the builder,
  not taken: an Apply / Hold still in flight at the untick can land after the teardown read the card; the fly_toggle
  hotkey path has no test. **Decided 2026-10-14 (the maintainer: accepted):** a connect with the features off now
  tears down only an owed untick, so a Fly or Keep Foreground started from a CE record while the features are off is left alone (reverting
  the narrowing restores the broad teardown).
- ✅ `[VER-410-GATE]` **BUILT 2026-10-08, in source; refused live on IS Defense 2026-10-09, `[LIVE-3646]`; the rest done 2026-12-30, `[LIVEPASS-C-2026-12-30]`** (red `3b4e5e4d`, green `d0260b4f`, rig `5af81317` /
  `9ade3939`; 6 / 6 mutants killed) -- live check owed: `uv run python tools/verify/b25_marker_exes.py build`, run each exe,
  inject, trigger the scan, then `check` (C refused, D scanned, A and B as before); then IS Defense through a
  refreshed proxy (the corroboration line, "SKIPPING the scan", no GObjects batch, `is_version_too_old: true`,
  the Pointers notice) and NEKOPALIVE / Extinction still scanning. A CrashReportClient counts only when it agrees
  with the exe; the 4.18.3 CrashReportClient's `4.18.3-3832480+++UE4+Release-4.18` is a fourth measured shape, also
  parsed. Was: (MED) a genuine UE 4.10 title is scanned instead of refused, and the UI shows garbage
  (`is_version_too_old: false`, 308 "objects", names 0/10). Audit #4 B25 made a sub-4.11 PE reading count only
  when the memory string scan corroborates it, and that table floors at 4.18, so a real 4.0-4.10 title can never be
  corroborated -- the code's own note accepted that, and IS Defense is the first title to meet it. The PE already
  carries the corroboration: ProductVersion `4.10.2-0+++depot+UE4-Releases+4.10` is the engine's build string, a
  second signal independent of FileVersion 4.10.2.0, which a game-authored version would not carry. UBT writes it as
  `Major.Minor.Patch-Changelist+Branch`, full (IS Defense: `+++depot+UE4-Releases+4.10`) or simplified (NEKOPALIVE's
  `Nekopara.exe` and its CrashReportClient both say `4.11.0-0+UE4`), and in a third, branch-first shape (Extinction:
  `++UE4+Release-4.15-CL-0`, FileVersion 4.15.0). Fix: count as corroboration a ProductVersion in any of those
  shapes, its branch naming UE4 and its major.minor equal to FileVersion's -- and a CrashReportClient.exe that
  agrees, when the game ships one (IS Defense does not: its `Engine/Binaries` holds only `ThirdParty`) -- so the
  gate refuses it with the existing "older than the minimum supported" message (Extinction ships none either).
  Red first, on a pure helper, with the three shapes and the counter-cases (a bare game version `4.10.1`, Gal*Gun's `1.0.10897.0`). The memory string
  table floors at `4.18.`; 4.11-4.17 never need it, as a PE reading at or above the floor is taken directly.
  The study adds: `kVersionDetectLogicRev` must go 7 -> 8, or this PC's cached record (IS Defense: 410, low
  confidence, rev 7) keeps the gate off; a CrashReportClient counts only when it agrees with the exe's FileVersion;
  the b25 marker-exe rig gains a refused branch (FileVersion 4.10.2 + the IS Defense string) and a still-scanned one
  (4.10.3 + a bare `4.10.3`); and `Himmel.h`'s "the 4.10 array address is never materialised inline" is false for
  VS2013 builds (IS Defense inlines it), which the same commit corrects. Effort **S**.
  ✅ **Review 2026-10-08/09 (`out/step3/gate_review.txt`: 1 MED, 7 LOW), every finding fixed, in source** (the MED's
  two layers are under `[UE-OVERRIDE-411]`; the round was interrupted by the laptop crash and resumed):
  - *The glue had no test* (LOW): `Genau::DetectVersionFromResources(exePath, crcPath)` is the resource half of
    detection, moved out unchanged; `dll/CMakeLists.txt` builds each `dll/tests/res/*.rc` into a resource-only DLL,
    and dll_core_test runs the reads and the decision on them (the short-circuit's return only since the second
    review, below). The b25 rig reads its C / D scripts from the same files. The reviewer's R4 / R5 are killed.
  - *Two parser constraints unpinned* (LOW): `...+UE4-Releases+5.10` and a branch-first string with text after its
    changelist are 0 (R1 / R2 killed).
  - *The tier-3 log lines put a CrashReportClient's reading in the exe's mouth* (LOW): the verdict carries its
    source (`VersionSource`), and both lines name the CrashReportClient and what the exe read; the exe's own line is
    unchanged (the rig judges it).
  - *The string fallback missed the version-first build string* (LOW): an exe with a game version in its fixed
    fields now reads `4.10.2-0+++depot+UE4-Releases+4.10` / `4.11.0-0+UE4` from ProductVersion or FileVersion, as a
    code that cannot corroborate itself (only an agreeing CrashReportClient refuses on it).
    `kVersionDetectLogicRev` 8 -> 9; measured: 0 of 422 exes on this PC change reading. `pe_version_probe.py`
    mirrors it, and its `--selftest` is a new gate (check_all and ci.yml); the probe's `main()` had run at import
    and answered `crc_authority_survey.py --selftest` with its own selftest, so that gate had gone green unrun.
  - *Text made false* (3 LOW): Grimoire.h's ProcessEvent-slot note, roadmap.md's override range, GROUND-TRUTH.md
    and corpus-preservation.md on the 4.10.4 PDBs (public symbols only) and "never materialised inline" (VS2015
    builds only), test-games.md's IS Defense row, the ResourceReading comment, and EngineBuildStringCode's header
    (the branch is licensee-editable: Satisfactory, Titan Quest II, Dolls Nest measured).
  Live check still owed, as above; `[VER-410-RIG-EF]` below adds the two shapes this round made reachable.
  ✅ **Second review 2026-10-09 (`out/step3/gate_review2.json`), this tag's four LOW fixed, in source** (the MED and
  three LOW are under `[UE-OVERRIDE-411]`; the ninth finding is `[VER-410-FIXED-VS-STRING]` below, not taken):
  - *The glue test skipped the paths production uses* (`d4a069c1`; the reviewer's M1 / M2 / M4, 3 / 3 killed):
    `dll/CMakeLists.txt` lays the fixtures out as an install (`verres_tree`: the 4.10 build-string exe as
    `Game/Binaries/Win64/Game.exe`, b25c's 4.10.2 resource as `Engine/Binaries/Win64/CrashReportClient.exe`;
    `verres_tree_nocrc`: the exe alone), so `DetectVersionFromResources(exe, nullptr)` finds the CrashReportClient
    the way the DLL looks. `DetectVersionDetailed(exePath, base, size)` is a seam (the zero-argument form passes the
    process's own): handed an image whose only tag is a Tier-1 needle for 4.27, the tree returns 410 before the
    memory scan and the lone exe goes on to find 427. New fixture `game_product_fixedfile_410.rc` (game
    PRODUCTVERSION, FILEVERSION 4,10,2,0, the IS Defense string): a fixed-field reading, tier 1 by the string.
  - *The tier-3 line for a reading out of the exe's own build string said no build string corroborates it* (red
    `b6713c35`, green `69bae937`, 3 / 3 mutants): `Genau::Tier3ResourceNote` now says the string cannot corroborate
    its own reading; the exe's fixed-field line and the CrashReportClient's are unchanged word for word, none carries
    a sweep_title.py keyword or judge_d's must-not (pinned). The b25-judged Warn line is untouched.
  - *Rev 9's note and the fallback comment overstated the old gap* (`79b574e5`, comments): the old prefix path finds
    `++UEn+Release-` anywhere, so a version-first string with a full 4.18+ branch read before rev 9 too; rev 9 added
    only the `++depot+UE4-Releases+` and `+UE<M>` branches. The prefix path checks no branch / M.m agreement
    (`4.10.2-0+++UE4+Release-4.11` reads 411), so it and EngineBuildStringCode are not interchangeable.
  - *Two offline mirrors kept their own string checks* (red `6a70df60`, green `0355cce1`, `bd14348b`; 5 / 5
    mutants): `pe_version_probe.py` walks every translation (first non-empty, as ReadVersionInfoString) and takes a
    prefix only when its `%u.%u` gives a code (sscanf's whitespace / sign rules), else the build string, else the next
    key; `tier_triage.py` and `tier1_host_survey.py` read through its `read_resource`. On the fixture install's
    `Game.exe` and `game_buildstring_411` the old tools said FALLS THROUGH / PE_MISS, the new ones Tier0 410 / 411.
    Selftest 46 / 46. The two tools still have no selftest of their own -- checked on the fixtures, before and after.
  Owed: a re-run of `tier1_host_survey.py` over both Steam libraries, to see whether any installed title changes
  verdict (the reviewer's own mirror measured 0 of 422 readings changing between rev 8 and 9).
> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[VER-410-FIXED-VS-STRING]`, `[VER-410-RIG-EF]`. Grep the tag; tags resolve across files.

- ⛔ `[UE410-SUPPORT]` **WON'T DO -- the maintainer, 2026-10-27: UE 4.10 and earlier are not supported** (was: decided
  2026-10-08, not now; the gate above refuses 4.10 cleanly, and stays). The
  feasibility study (UE 4.10 source, IS Defense's PDB, the DLL) found it doable but L (~700-900 lines, 4-6 sessions
  plus 2-3 live): a third object-array shape (`FUObjectArray`+0x10 is an INLINE 512-slot chunk table, 16,384 objects
  a chunk, bare stride-8 `UObjectBase*`, Num at +0x1010, NumChunks at +0x1014, no Max, no `FUObjectItem`), version
  rows below 4.11 (one memory-safety-critical: UFunction's ParmsSize sits 2 bytes on, so invoke buffers would be
  sized short; ProcessEvent at vtable 0x190; UProperty Offset_Internal 0x4C / subclass start 0x70), a no-item mode
  for flags and serials, and a way to find the array -- an AOB reaches VS2013 builds like IS Defense (it inlines
  `GetUObjectArray`: `lea rcx,[rip+GUOA+0x10]`), not VS2015 ones like Epic's 4.10.4. If it is ever taken up: first a
  live CE measurement on IS Defense, then the rows and the shape behind the gate, the floor moved last. Its PDB (310 MB,
  full types) is the only 4.10 type oracle on disk; the 4.10.4 corpus PDBs hold public symbols only.
- ✅ `[UE-OVERRIDE-411]` **BUILT 2026-10-08, in source; live 2026-10-09, `[LIVE-3646]`** (red `a9be4339`, green `7be3b6c6`; 4 / 4 DLL and 3 / 3 C#
  mutants killed): the override's floor is `MIN_SUPPORTED_UE_VERSION` (411..509), and the Pointers list offers
  UE 4.11-4.17 -- AOT publish and live check owed (set 4.15 on a 4.11-4.17 title, then Auto, which since
  `[UE-OVERRIDE-HINT-AUTO]` hands the detection back at once). Was: (LOW, the
  maintainer chose it 2026-10-08) the UE version override accepts only 418..509
  (`Fern.cpp`'s set-override range), so a 4.11-4.17 title cannot be set by hand, although the too-old message names
  the override as the escape hatch. Widen it to 411 (the UI's range with it). Effort **S**.
  ✅ **Review 2026-10-08/09, the MED fixed in two layers, in source** (it shares `[VER-410-GATE]`'s round): a wrong
  4.11-4.17 pick on a 4.18+ title shifted the UFunction tail by 2, so ParmsSize was read from ReturnValueOffset and
  every ProcessEvent buffer sized from it ended where the return value starts.
  - *Buffers* (7 / 7 mutants killed): `DynOff::ProcessEventBufferBytes` = max(ParmsSize, the CPF_Parm chain's end),
    through `Ubel::ParamBufferSize`, for every buffer the DLL hands ProcessEvent -- Wirbel, Schlacht, Dunste and
    `invoke_function` (which reads the chain at the address); Mimic's fixed slab was left unchanged (the second
    review's MED, below).
  - *The override itself* (11 / 11 killed): `set_ue_version_override` asks `Ubel::CheckVersionOverrideTail` first
    and refuses a version whose tail base contradicts the base the sampled UFunctions measure (8 samples, 60 %), with
    an error naming both; clearing is always accepted, and an unmeasured check (no scan yet) applies the override as
    asked. The FunctionFlags vote stores its measurement and warns when it contradicts the readers' base.
  Owed besides the AOT publish and the live check above: Fern.cpp is compiled by no test target, so the refusal is
  checked by build and reading only -- live, `set_ue_version_override` 417 on a 4.18 title (OCTOPATH or DQ XI S)
  must answer the error and change nothing; 4.15 on a 4.11-4.17 title (NEKOPALIVE, Extinction) must be accepted.
  ✅ **Second review 2026-10-09 (`out/step3/gate_review2.json`), the MED and this tag's three LOW fixed, in source**
  (the other four LOW are under `[VER-410-GATE]`). Totals at the round's end: dll_core_test 1162 checks, 0
  failure(s); dll_helpers_test Pass 3179, Fail 0; C# 6495 (6493 passed, 2 skipped); headless 43 / 43; Lua 11 / 11 on
  CE's VM; 33 gate(s) run, 0 failed, 1 skipped (check_processevent_slots: no vendored templates in the worktree).
  - *MED -- Mimic's paramsData slab was never checked against the chain*: CMD_INVOKE handed ProcessEvent the fixed
    1024-byte slab (or a 1024-byte owned copy), and the CE helper's `parmsSize > 1024` gated a baked tail-read
    ParmsSize -- the NumParms byte under a wrong version. DLL (red `61e42820`, green `7efc2006`; 5 / 5 mutants):
    `Mimic::InvokeSlabRefusal` -- HandleInvoke sizes the block with `Ubel::ParamBufferSize` and publishes -13
    (`MB_ERR_INVOKE_TOO_LARGE`) past the slab, -12 (`MB_ERR_INVOKE_UNRESOLVED`) for a function that does not resolve
    (it used to be queued). Not a mailbox contract change (new failures of an existing command; v5 / min 1, hash
    unchanged); Frieren.h now says a buffer must reach the chain's end. CE side (red `bc71b3d5`, green `b92ecb65`;
    7 / 7 mutants): every baked invoke carries `BakedScriptGenerator.BakedParmsSize` -- `RequiredSpan` over the
    parameters for InvokeParamDialog (which also sizes its pipe buffer by it) and the three no-argument fast paths, and
    the DLL's new `buffer_bytes` on list_all_functions rows (`Aura::FunctionEntryFor`) for Interesting Functions'
    cheat-table rows; a source scan holds every call site to it. ue5_invoke_helper.lua's gate is unchanged and now
    sees that number.
  - *The refusal held only while a measurement existed* (red `25a12663`, green `09e49712`; 5 / 5 mutants):
    `DynOff::FunctionTailReadBase` -- the readers (ReadFuncFlagsAndParams, so every walk_functions row / FIND_FUNCTION
    reply / baked script, and the Live Funcs capture) read NumParms / ParmsSize / ReturnValueOffset at
    `UFUNCTION_TAIL_MEASURED` whenever it is >= 0, whatever the version; on a right version it is the vote's base.
    A held measurement judges an override before a re-init's probe. **The pipe refusal is KEPT, not advisory**: the
    tail reads no longer need it, but the version keys more than the tail, and a version the UFunctions contradict is
    wrong for all of it; its message says where the version's LAYOUT puts the tail (`OverrideTailCheck::versionBase`).
  - *No test pinned the vote's +4 extra in the override check* (`87056173`): an OVERRIDETAIL tail 4 past the shift
    -- 5.5 / 5.0 agree, 4.17 contradicts; the reviewer's M1 (`extra = 0`) is killed.
  - *The converted call sites had no pin* (`ba6b090b`, `c86c6fee`, `8e69f5c6`, green `2481406b`, `e42baf50`):
    `tools/check_processevent_buffers.py`, a gate in check_all and ci.yml -- an allocation sized from a ParmsSize
    (directly or through a local, each `?:` arm on its own, a `min()` never lifted) without ParamBufferSize /
    ProcessEventBufferBytes, or a `UE5_CallProcessEventEx` size that is not its buffer's own, fails; 19 controls
    (11 red, 8 green) run first on every run. Its first run on the tree found one real case: `invoke_function` kept
    the caller's parms_size whenever ResolveFunctionInfo failed -- it now reads the chain at the address either way.
    8 / 8 mutants killed after one survivor (a ternary arm) hardened the gate.
  Owed besides the AOT publish (the UI changed): live, CMD_INVOKE on a function whose chain passes 1 KB answers -13 and
  leaves the game untouched; Interesting Functions -> Generate Cheat Table on a function with an out parameter carries
  the chain's end in its invokeUFunction; on a 4.11-4.17 title under a 4.18 override (or the reverse) walk_functions
  shows the real ParmsSize and the vote's WARN says the tail is read at the measured base. Mimic.cpp and Fern.cpp
  are compiled by no test target -- their glue is checked by build, the new gate and reading.
- ⛔ `[DUMPERTEST410-FIXTURE]` **WON'T DO -- UE 4.10 and earlier are not supported (the maintainer, 2026-10-27).** Was
  (the maintainer chose it 2026-10-08): package a Blueprint-only DumperTest410 from the
  installed UE 4.10.4 (the TP_ThirdPersonBP template, the prebuilt UE4Game-Win64-Shipping) while the editor is still
  installed: `tools/ue-sample/repackage.py` needs a content-only mode (no `Build.bat <Project>Editor`, `-nocompile
  -nocompileeditor` instead of `-build`). It serves the gate's refusal now and a 4.10 port if one is ever made (the
  VS2015, not-inlined shape). Unproven: that BuildCookRun completes without VS2015. Effort **S-M**.
  **Not attempted (the maintainer, 2026-10-08):** "先別試" -- a pre-4.18 project needs a C++ toolchain this PC does
  not have (4.18 itself is shaky here), and the night goes to Live Funcs and the 4.11 floor's version strings. The
  gate's refusal is checked on IS Defense instead. Reopen only on the maintainer's word.
- ✅ `[UE-OVERRIDE-HINT-AUTO]` **BUILT 2026-10-09, in source; live 2026-10-09 on build 3646, `[LIVE-3646]`** (built on `[UE-OVERRIDE-411]`'s second-review commits,
  in the same worktree). AOT publish and the live checks below owed. 49 / 49 mutants killed. Totals at the end:
  dll_core_test 1162 checks, 0 failure(s); dll_helpers_test Pass 3242, Fail 0; C# 6508 (6506 passed, 2 skipped);
  headless 43 / 43; 33 gate(s) run, 0 failed, 1 skipped; check_mailbox_contract green (no CE script reads this
  command, so no contract bump).
  - *One ladder, one cache rule* (`5d573026`, 20 / 20 mutants): the cache holds the version from BEFORE init's
    structural ladder, so Auto has to climb the same ladder or Elliot's cached 4.27 fallback comes back on a UE5
    title. `DynOff::ApplyVersionLadder` (UProperty -> 4.18 / 4.24, tagged FFieldVariant 503, CMC 5.0-5.3, reordered
    item 507, virtual ~FFieldClass 5.0-5.7 -> 508; nothing moves before the offsets probe) with
    `FrierenInit::CorrectVersionStructurally` as its live half, which UE5_Init now calls (log text unchanged, the A4
    rig greps it); `Flamme::CachedDetectionTrusted` / `CachedLowConfidence` and `Grimoire::RefusedAsTooOld`, which
    FindAll now calls. `40c796cd` moved the CMC source pin after it (the UI suite was not run before `5d573026`).
  - *Auto restores at once* (red `f5a73a22`, green `7c04b376`; 13 / 13 DLL mutants, 7 / 7 source-pin mutants):
    `Flamme::PlanAutoRestore` -- with an override in force, the record's detection under the launch's own rules
    (logic rev, publisher), refused when the next launch would refuse it as too old. Restored: the ladder climbs it,
    the lazy markers refine it, the record's detected / low-confidence flags, the override flag cleared, the soft /
    lazy envelopes dropped as an override drops them. Otherwise (`no_detection`, `stale_detection`, `too_old`) the
    override's version stays in force AND stays an override -- so a UI reconnect cannot record it in the hint cache as
    a detection, which the old flag-only clear allowed, poisoning the next launch -- and `auto_pending` says it waits
    for the next launch (only when persisted). The reply carries `auto_restore`, `auto_pending`, `version_detected`,
    `is_low_confidence`; get_pointers carries `auto_pending`; UE5_Init resets it; setting an override ends it.
    Scan-time choices (the too-old refusal, the sparse-delegate scan) are not re-made in-process.
  - *The panel* (red `370d8838`, green `bc32657c`; 9 / 9 mutants): the ComboBox keeps Auto while it is pending (it
    snapped back to the override's label), the override badge stays and the detected badge does not, and
    `str.Pointers.VersionAutoPendingText` says Auto applies at the next launch; the log line names what the DLL did
    (`DumpService.DescribeAutoRestore`, one line per `Flamme::AutoRestoreName`, read from the header by a test).
  - *The tooltip* (`4df180ae`): `str.Pointers.VersionOverrideTooltip` now says what is measured and stays, what follows
    the version (UE4 property fields, soft / lazy pointers, sets and maps, the CE export layout, UFunction parameters
    until a scan has measured them), the risk, use only when detection is wrong, per game at every launch where it
    skips the too-old check, what follows only at the next launch, and when Auto lands. `VersionLowConfidenceText`
    pointed at "the Override ComboBox below" (it is above) and named only exports; fixed, and the badge's tooltip
    says the override holds until Auto.
  **Owed:** the AOT publish; live, set an override then Auto on DumperTest58 (badge back to Detected at 508 at once;
  the pipe log says `set_ue_version_override: Auto -- restored the detection on record`) and on a UE4 title
  (NEKOPALIVE or Extinction: the same, at its detected 4.x); on Elliot the restored 4.27 fallback must climb back to
  its UE5 minor (the init log's `set_ue_version_override: structural marker ...` lines); and a record with no detection (seed the hint cache the
  A4 rig's way, override only) must show the pending note and Auto still chosen after a UI reconnect, then Detected
  after a game restart. Fern.cpp and Frieren.cpp are compiled by no test target: their glue is checked by build, the
  C# source pins and reading. Not done, by the maintainer's choice: detecting afresh in-process when nothing is on
  record (DetectVersionDetailed is ~0.35 s; Auto would then never wait). The GitHub wiki's Pointers / System page,
  if it describes the override, is not in this repo and was not checked.
  Was: (MED, the maintainer asked 2026-10-09 whether the UE version override is only a
  label; it is not): (1) **the tooltip** says only "Force a specific UE version for this game. Saved per-game and
  reapplied on every launch. Choose Auto to revert to auto-detection." -- nothing on what it changes. Set over the
  pipe, it rewrites the cached version at once (no rescan), and everything derived from the version follows it:
  where UFunction's flags are read while the FunctionFlags vote is undecided, and its NumParms / ParmsSize /
  ReturnValueOffset until a scan has measured the tail (since `[UE-OVERRIDE-411]`'s second review the measured
  tail wins; Teleport, invoke_function, Live Funcs parameters), UE4 UProperty subclass fields, the soft / lazy pointer envelopes, the set / map layout, FName
  alignment, the weak-pointer garbage test, the CE export layout; GObjects, GNames and the measured DynOff offsets
  stay (the handler does not re-run ValidateAndFixOffsets, on purpose). Saved, it replaces detection before the next
  scan and skips the too-old refusal. A wrong pick misreads, and the [UE-OVERRIDE-411] review's MED was a crash
  shape. (2) **Auto does not revert in the session:** the handler only clears the override flag ("would require
  re-init"), so the DLL keeps the overridden version until the game restarts, and the UI shows it unbadged, as if
  detected. **The maintainer chose (2026-10-09): rewrite the tooltip, and make Auto restore at once** -- the last
  real detection from the hint cache, its soft / lazy envelopes dropped as the override drops them; with no real
  detection on record, the UI says Auto applies at the next launch. Scan-time choices (the too-old refusal, the
  sparse-delegate scan) change only with a rescan, and the tooltip says so. After `[UE-OVERRIDE-411]`'s review fixes
  land on dev (they touch the same handler). Effort **S-M**.

**Found by the 4.10 study, worth doing whatever 4.10's fate** (they help titles already supported):
> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[UE4-ASSETPTR-PROPS]`. Grep the tag; tags resolve across files.

- ✅ `[UE4-ASSETPTR-EXPORTS]` **FIXED 2026-10-27** (six red/green pairs, e3a318e7 .. 0d55ecff; no DLL change): USMAP writes AssetObjectProperty = 16; the SDK declares TAssetPtr<T> / TAssetSubclassOf<T>; CE XML and CSX lay them out as Soft* (an 8-byte hex leaf; a TArray<TAssetPtr> gets each element's path as a CE String at +0x10); Property Search suggests them and the scorer penalises them; Live Walker's drill keeps the walk's paths; an invoke parameter is empty-only, as Lazy. Batch 3's review (`[BATCH3-FINAL-REVIEW-2026-10-27]` below) widened it: a single TAssetPtr, and one in a DataTable row, is a CE XML group of the weak pair and its path string, as an array element is; CSX labels a loaded element with its object; the dissect Lua (`ue5_dissect.lua`) shows the 8-byte hex pair; and the review of those fixes (`[FIXREVIEW-2026-10-27]`) gave a map key or value, a set element and a struct-array member the same group. Left: `[ASSETPTR-BAKED-TOKEN]` below. **Live PASS 2026-10-27 on Extinction, build 3657** (`[BATCH3-LIVE-3657]` below): CE XML, the CT's Structure Dissect and Push to CE Structure Dissect on a single TAssetPtr. **Live 2026-10-28, build 3659** (`[LIVE-3659-2026-10-28]`): a struct-array member (`BlinkMapSettings.MapsToUse[i].Map`) in CE XML and CSX, and a TArray<TAssetPtr> element in both (a hand-aliased one-element `Maps`, restored after). ⬜ **Still owed:** a TMap / TSet of one, a game-filled TArray<TAssetPtr> and the label of a LOADED element (`BlinkMapGenerator` had no instance in the Extinction-mode level either). Was: (LOW, left by `[UE4-ASSETPTR-PROPS]`): the UI consumers are still keyed on Soft* names --
  the SDK export (`MapCppDeclCore` has no Asset arm, so the field is raw bytes), CE XML and CSX (unknown type), USMAP
  (maps by name, so Asset* is Unknown although `EPropertyType.AssetObjectProperty` = 16 exists), Property Search's
  type filter, Live Walker's array drill (read_array_elements returns raw bytes for an asset inner), and the invoke
  dialog (an Asset* parameter falls to WriteParam's 4-byte fallback over FWeakObjectPtr's index; it belongs with the
  empty-only parameters). Effort **S-M**.
- ✅ `[UE4-USTRUCT-GIVEUP]` **BUILT 2026-10-13, in source** (LOW; red `d32a4fa6`, green `b6405cab`; review pins `37318445`,
  `23dab73d`; 8 / 8 mutants killed): neither give-up exit of `Genau::ValidateAndFixOffsets` wrote a UStruct offset in
  UProperty mode, so the 4.25+ head shipped. `DynOff::UPropertyUStructHeadFor(UFIELD_NEXT, version)` gives
  Super / Children / PropertiesSize / Script per version: 4.11-4.21 0x30/0x38/0x40/0x48 (UE_4.18 Class.h, a 4.20
  Shipping PDB), 4.22-4.24 0x40/0x48/0x50/0x58 (FStructBaseChain first: UE_4.23 headers, a 4.23 Shipping PDB; the
  4.21 -> 4.22 step from RE-UE4SS's templates only), applied before both exits. Live check owed, Shipping only (every
  real UE4 game has Guid and Vector, so it needs a staged DLL that skips FindStructByName): the offsets summary shows the
  version's head and walks keep their sizes.
- ✅ `[UE4-USTRUCT-GIVEUP-STATS]` **FIXED 2026-11-02, in source** (LOW, left by `[UE4-USTRUCT-GIVEUP]`; the census row
  has the commits): Next is measured on the property chains before the head is applied. ~~The head follows the
  UField::Next it is given, and a give-up's Next is DetectUPropertyMode's guess, which cannot see a STATS build's
  TStatId -- a Development / DebugGame 4.11-4.24 build that gives up ships the head 8 short (4.15 Dev 30/38/40/48
  against the PDB's 38/40/48/50).~~ The target is confirmed live: UE423_Flying **Development** on build 3671
  (2026-11-02, a measured run) reports `ufield_next` 0x30 and Super / Children / PropertiesSize 0x48 / 0x50 / 0x58,
  the 48/50/58/60 head this fix ships for a STATS 4.23 give-up. Live check still owed on the give-up path itself,
  like `[UE4-USTRUCT-GIVEUP]`'s: it needs a staged DLL that skips FindStructByName, on a Development 4.x fixture.
- ✅ `[AOB-SKIP-OWN-DLL]` **BUILT 2026-10-13, in source** (LOW; red `e46518b9`, green `b0b9ea4c`; review red `1ea19cf0` /
  green `92ed1d64`; 11 mutants killed, one equivalent survivor): `Macht::ClassifyModuleForScan` (pure, pinned) leaves
  out our own image (`__ImageBase`) and every other build of the dumper (`Macht::IsDumperModule`: it exports
  `g_mailboxContract` with the contract magic, or failing that `UE5_Init`), each logged once; an impostor exporting the
  name without the magic is still scanned. Three /NOENTRY fixture DLLs (`dll/tests/res/owncopy_fixture.cpp`). Known
  limit: the version.dll proxy builds of 2026-03-02 to 03-04 export neither name. Live check owed: a title whose scan
  reaches Pass 2's multi-module fallback through our proxy logs "not scanning '<proxy>' ... the dumper's own image"
  and no "N matches in '<our proxy>'" (IS Defense's 2026-10-08 log had 2 matches in VERSION.dll). ⏸ **That host is
  gone** (measured 2026-11-20 `[LIVEPASS-2026-11-20]`): IS Defense with its version.dll proxy refreshed to 3776 logs
  `UE 410 is older than the minimum supported 411 — SKIPPING the scan` since `[UE410-2026-10-08]`, so no pass runs at
  all; Extinction's proxy scan (4.15) the same day resolved all three in Pass 1 (no `AOBScanAllModules` line). A host
  needs a proxy-loaded scan that falls through to Pass 2.
> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[DUMPER-SECOND-COPY-AUTOSTART]`, `[UE4-WIDE-FNAME]`. Grep the tag; tags resolve across files.

- ✅ `[UE4-WIDE-FNAME-CLEANCHECK]` **BUILT 2026-10-14, in source** (LOW; red `e9347b7f`, green `338348f2`, docs
  `a1110418`; 9 mutants killed): Aura's `IsCleanFName` keeps a well-formed non-ASCII name (well-formed UTF-8, no '?',
  no C0 / C1 control, no DEL, bounded) and still refuses the DQ3 HD-2D junk it was written against. **Known issue, accepted 2026-10-14 by the maintainer:**
  a short CJK mojibake (24 code units or fewer, which Serie's `IsImplausibleWideName` keeps) is now accepted where it
  was refused. Why it happens: a garbled name of a few CJK characters is well-formed UTF-8, and nothing short of a
  dictionary tells it from a genuine short CJK name. Why it is accepted: refusing it would refuse genuine short CJK
  names again, which was the defect; the gate only picks which object find_by_address's backward scan names, and its
  containment check still keeps an address from being attributed to an object that does not contain it. Live check owed with `[UE4-WIDE-FNAME]`'s: find_by_address on a sub-object whose
  class name is wide reports 'backward' again, not 'nearest'.
> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[UBEL-ASCII-FIRSTCHAR]`. Grep the tag; tags resolve across files.


## 🧭 Idea 2026-10-04 — Live Funcs call timeline and stack snapshots `[LIVEFUNCS-TIMELINE-2026-10-04]`

- ✅ **Step 1 (the timeline) BUILT, build 3633, 2026-10-07** — reviewed (36 findings, all fixed) and checked live on
  DumperTest 5.4 and DumperTest58 (18/18); details in the plan's "Step 1 built". ✅ **Avowed 2026-10-07:** 9.8–14.5k
  calls/s; a full 128 MB ring loads in the UI in 11.5 s (1.3 GB), a full 512 MB one in 44 s (3.25 GB peak) — the
  plan's "Avowed". ✅ **D1–D4 BUILT, builds 3634–3638, checked live on Avowed** (the plan's "D1–D4 built"):
  - `[TRACE-UNLOADED-NAMES]` every function is named from its first call: 697 of 697 in a recording that unloaded 304
    of them, where 3633 left 184 of 796 without a name. Unloaded ones are marked "(unloaded)" and never ticked by
    their dead address.
  - `[TRACE-UI-LOAD-MEMORY]` a full load's peak fell from about six times the ring to within 2.25 × N + 45 MB
    (+303 MB at 128 MB, +1,054 at 512). The estimate shows beside the slider, marked as a developer-PC reference,
    with a warning (never a refusal) above the free memory. Since 3638 the load collects more often as the free
    memory runs low.
  - The "1 calls began" wording is fixed, and 512 MB stays.
  - ✅ 3638's load log line, **seen 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, DumperTest58 Development, UE
    508): a 10 s Live Funcs trace (2,568 records, 1,284 calls, 9 functions) opened in Call Trace logged *"CallTrace:
    memory -- at the load's start heap 133 MB, working set 436 MB; working set at its peak (sampled per page) 436 MB,
    1 collections while it read (96 ms in all, as often as every 16 page(s) by the free memory); after it heap
    130->129 MB, working set 431->314 MB (after the compacting collection)"*. ⬜ Live, still open: a load with little
    memory free. `[TRACE-UI-READ-SPEED]`: about 19 MB/s against the rig's 31–36.

  Folded into step 2 (maintainer, 2026-10-07): the Call Trace list's columns and detail pane resizable, the
  detail pane's addresses labelled as object addresses with the function's native entry as a CE address, and
  the Address setting honoured (the plan's "Also built with step 2").
  ✅ **Step 2 BUILT, builds 3639-3640, 2026-10-08** (T10-T14; every item of the ledger
  [live-funcs-step2-items.md](archive/live-funcs-step2-items.md), now archived, closed): ticks and parameter snapshots follow a function by
  name; the Call Trace tab shows each chosen call's parameters (view C), with the list's columns and pane resizable
  and the detail's addresses fixed. Checked live (the plan's "Step 2 built"): DumperTest58 33/33 and the UI
  walkthrough on the AOT build; **Avowed 7/7** -- 64 inventory functions chosen by name, 32 of them unloaded by the
  time the trace was read, and all their copies decode; a second run proved a reload as a second arm (34 names
  armed twice, every arm decoding with its own layout) and the budget on a real game. ⬜ Open, in the verification
  register (`[LIVEFUNCS-STEP2]`): the UI's memory while it loads snapshots, the default budgets on a busier game
  (the cost measured on Avowed: -0.4% calls/s, fps unchanged). ✅ **Step 3 (native stack snapshots) BUILT in build 3641
  (2026-10-08), proven live on DumperTest58** -- [live-funcs-step3-design.md](live-funcs-step3-design.md) and its
  ledger [live-funcs-step3-items.md](live-funcs-step3-items.md); T15-T19 confirmed, T20 (Low budget, warning) added.
  ✅ The budget decided as (A), Standard 50 a second in all and Low 25 (build 3642); the ledger's next items S3-U6 /
  U7 / A1 / R2 built and checked live (build 3643). ⬜ **Open:** the register's "Live Funcs step 3" batch (the
  hitch, the rig's real-DLL mutations; DQ XI S ✅ 2026-10-08); deferred: B1 / E1 / P1 / O1.
  ✅ `[CT-COLUMNS-OVERLAP]` (LOW, seen in the step-3 walkthrough 2026-10-08; fixed the same day, the list now cuts
  its columns -- checked live in build 3643): with the Call Trace detail pane dragged
  wide, the list's Thread and Object columns overlap -- their remembered widths are not clipped to the narrower list.
  ✅ `[CT-STACK-WHERE-WIDTH]` (LOW, seen in the build-3643 walkthrough 2026-10-08; fixed in build 3644, live on
  DumperTest58): the Call stack tab's Where column had a fixed width (`CallTracePanel.axaml`), so with the detail
  pane dragged wide a long name stayed cut beside empty space. Where is now a star column with a 420 floor (red
  0a2a5a87 / green 9ec9fb8a, 3 / 3 mutants); live, a wide pane showed every name whole and a narrow one scrolled.
  The live look also found Address squeezed to its floor in a narrow pane; its floor is now its width (red 3c1ea493 /
  green d7da0d04, build 3645; **live 2026-10-09** on DumperTest58 Shipping: with the detail pane dragged to about
  400 px, Address kept its 170 with Copy / ASM beside it, and Where kept its floor and scrolled).
  ✅ `[CT-DETAIL-COVERS-LIST]` (MED, the maintainer on build 3645, 2026-10-09, Extinction, UE 4.15; fixed in source
  2026-10-09, build 3646; **live 2026-10-09, `[LIVE-3646]`**; the floor of 208 is `[CT-FLOOR-208]`): 「Call Trace
  UI有個問題：Call, Call Stack, Parameters 那個 Panel 可以完全蓋掉左側的 timeline，我剛剛使用時，由於 timeline 的UI完全看不到，
  我只看到 C,S,P 那個完全沒內容的 panel，沒內容是因為就算我選了 C,S,P要錄，但是沒辦法點到 timeline 項目，整個資料沒顯示」 --
  the detail pane covered the whole list, so no row could be clicked and the pane had nothing to show. Layout only:
  the UI's log has the trace (31,320 calls and 225 stacks loaded, then 32,068 and 250, 0 orphaned). Cause: the pane
  was docked at `DetailPaneWidth`, clamped to [200, 4096] and never against the panel's width, so a remembered width
  (`ui-options.json` `callTrace.detailPaneWidth`, 766 on that machine) or a drag left the list nothing, its handle
  with it. The same shape in the list: no column was fitted to the list either, so a wide one hid Function and the
  handles of the columns after it -- the "remembered widths are not clipped to the narrower list" that
  `[CT-COLUMNS-OVERLAP]` names. That row's overlap had another cause (a fixed cell centred in a narrower slot); its
  fix, aligned left and cut at the edge, stays and still lays out a list below its floor.
  **Built:** every width keeps its remembered value (dragged, saved, never written by a layout, so it comes back
  when the panel can show it) and gets a shown one, which the pane, the header and the rows bind: the remembered
  width fitted to the room the panel has. The view hands the view model that room in `MeasureOverride`, before the
  children are measured, so a window resize, the object tree folded or unfolded, a width restored at start, the tab
  shown again or a view model set late is fitted in the same layout. The list's floor (`CallTraceViewModel.MinListWidth`)
  is 512: a row's item padding (24), Time / Duration / Thread at their defaults (96 / 88 / 64), Object at its floor
  (80) and 160 of Function (a root row's glyph and about twenty Consolas characters, a dozen beside its (p) and (s)
  marks). Narrower than both floors, the pane keeps its 200 and the list takes the rest: below its floor the list
  still shows Time and Duration to click, while a pane under 200 wraps the call into fragments; its columns are then
  laid out as at the floor and cut at the edge. The columns are fitted left to right, each to what Function's 160,
  the columns before it and the floors of those after it leave, so they give way from the right, Object first. A
  drag adds its step to the SHOWN width and remembers what it leaves shown, capped where the list or Function keeps
  its floor: a drag past the limit stops there and the next drag back moves at once. AOT-safe: compiled bindings,
  `FindControl`, no reflection. Red d1b84799 (UI 9 of 6495 failing, headless 6 of 49), green 834a8231, wiring tests
  f2738a26, e50b5679 (drops a remeasure on a new view model that no test could tell from none). Totals on e50b5679:
  UI 6495 total, 6479 succeeded, 16 skipped, 0 failed; headless 54 / 54. **Mutants: 24 / 25 killed**, each a
  single-anchor edit restored byte for byte (the pane's fit, its 200 floor, its drag's start and cap; the columns'
  fit, the row room's floor, the cap's later floors, the column drag's start and cap; the refit on a new room, a
  layout writing a remembered width, Function's 160, the item padding, the unlaid-out path, the shown pane raised;
  the view's room, handle and margin; Object's, the pane's and Duration's handles; the three Shown bindings); the
  survivor (the remeasure) is removed. **Live check owed** (an AOT `-Mode Publish` build; any fixture with a trace,
  DumperTest58 Shipping is enough): before start set `callTrace.detailPaneWidth` to 766 or more in `ui-options.json`;
  in a narrow window (about 1000, the object tree unfolded) the list keeps at least 512 px beside the pane, a row
  shows Time / Duration / Thread whole and the start of Function, a click selects it and the pane fills; drag the
  pane's handle far left: it stops there, and a drag back moves at once; widen the window or fold the object tree:
  the pane returns to its remembered width; drag Thread's handle far right: Object narrows to its floor and Thread
  stops with Function's slice left.
  ⚠ **Superseded in part by `[CT-FLOOR-208]` (2026-10-14):** the list's floor is 208, not 512 (512 is now
  `MinFittedListWidth`, the narrowest list a row's columns are fitted to); below a 408 split the PANE gives way, down
  to 0, while the list keeps 208; a drag writes a width only when it moves it; the panel remeasures on a new view model
  again (`e50b5679` reversed by `5e85d7c8`). The live recipe owed is `[CT-FLOOR-208]`'s.
  ✅ `[SNAPRIG-S5-RATE]` (LOW, the same walkthrough; fixed 2026-10-08, offline by `--self-test`; **live 2026-10-09**:
  DumperTest58 Shipping at ~30 fps, DLL 3644, `--stacks --pdb` with no budget given chose 11/s ("between 6.1 and
  20.2 ... 30/s does not fit"), S5 kept 99 in its 77..99 window and dropped 141, the parameter counters were checked
  as refused calls were measured, 35 / 35 and 8 recorded -- the run that failed on 2026-10-08 at that rate passes): `livefuncs_snap_live.py --stacks`'s S5 needs SnapProbe_PerFrame
  called faster than `--stack-per-ring` (30 on the fixture). With the fixture at about 30 fps it reported a DLL
  failure (written 240, dropped 0) for a precondition the run did not meet. Derive the budget from the plain
  recording's rate, or report "not run: the probe ran at N a second, under the budget". Effort **S**.
  **Fixed:** without `--stack-per-ring` the fixture run picks the budget from the plain rates (30 when it sits 1.5x
  under SnapProbe_PerFrame and over SnapProbe_Call, else between them), printed and in the output; a given budget that
  cannot bite, or no fit, reports S5's window not run with the rates instead of failing.
  **The review's findings, fixed 2026-10-08:** with the window not run, S5's parameter-counter check is not run
  either, for the same reason -- a budget that refuses nothing leaves nothing to miscount, so 0 there proved nothing
  (MED-2). The budget is still chosen on the plain recording, but S5 also stands down, with both rates, where the
  main recording's own SnapProbe_PerFrame rate is under 1.5x the budget (LOW-1). The total is one total for every
  stack choice, admitted in call order each second: a chosen budget leaves the others 1.5x their rates beside
  SnapProbe_PerFrame's share, and a given total that does not is said in the output, with S5's window not run (LOW-2).
  **The second review's findings, fixed 2026-10-08:** MED-2 went too far -- where the window cannot run the stack
  budget may still refuse calls, and a DLL counting them as parameter skips passed. The counters are now checked
  wherever a call was refused (measured beside the DLL's counters: the main table's SnapProbe_PerFrame count over
  its ring's written, or trace.stack's skips and drops), a nonzero one always fails, and only where nothing was
  refused are they reported not run (MED-A). A main table that cannot give SnapProbe_PerFrame's rate (an error, no
  window, no row) was read as 0.0/s and stood S5 down; it now fails a check of its own, and S5's window runs from the
  trace ring as before (LOW). The starve prediction from the plain rates no longer stands S3's two in-scope checks
  down by itself: Linie admits in call order, so a SnapProbe_Call early in a second keeps its stack. They are reported
  not run only where the main recording shows every in-scope stack refused (none kept, each entry flagged 64) and the
  total starves the others at SnapProbe_PerFrame's plain or main rate; otherwise they run over the stacks kept. The
  scripted DLL admits in call order too, and books a refused call taken for its parameters as skipped (LOW).
  **The third rig review's LOWs (round 4), fixed 2026-10-09** (worktree ids): S5's, S3's and the step-2 budget
  check's stand-downs weigh the main rate as the table's, or the probe's own ring's where that is higher (red
  807b0de9 / green adac8c4c; R1a-R1f killed), two comments no longer say a budget that cannot bite drops nothing
  (24e1a358), and S3's in-scope checks fail on an in-scope refusal neither budget explains, stacks kept or not (red
  060f4181 / green 0412afc4; R3a-R3g killed).
  ✅ `[A1-SCRIPT-FUNCS]` (MED, found by the DQ XI S review 2026-10-08): S3-A1's native-entry index is built through
  `NativeFuncSlot`, which returns 0 for a function without FUNC_Native -- so no script function enters it, and so
  neither does their Func, the interpreter (`UObject::ProcessInternal`). The contract says the opposite in four places
  (Aura.h's S3-A1 header, Fern's `shared` comment, pipe-protocol.md's `shared`, the step-3 design's 4.3: "`shared: N`
  for ProcessInternal"); the UI's shared sentence has never shown live, and a frame in the interpreter reads "+0x..
  into the function at ..." with no name. Fix: index a script function's Func too, as the design says, so the count
  names the interpreter -- or, if that is decided against, correct the four places. Red first: a test that a script
  function's Func enters the index. Effort **S-M** (CollectCodeEntries reads live memory: the gate may need a seam).
  ✅ **Fixed in build 3644** (red 22465c0c / green a97da808, 3 / 3 mutants), live: the index grew from 12,445 to
  13,176 entries of 13,179 functions on DumperTest58 and from 12,482 to 19,160 of 19,162 on DQ XI S, where a frame
  in the interpreter was named with `shared: 6678` -- exactly the script functions added.
  ✅ `[A1-INTERP-LABEL]` (LOW, found by that live check; built for build 3645; **live 2026-10-09** on DQ XI S, the
  autosave loaded: JackUMGMiniMapWidget::OnDrawMapSymbolRenderTarget's 111 stacks show frames 5 and 7 as "the
  Blueprint interpreter +0xBF (UObject::ProcessInternal, the native entry of 6,678 Blueprint functions)"): the interpreter's
  frame read "native entry of <the lowest-addressed script function> (one of 6,678 ...)" -- on DQ XI S a level
  script's function on the minimap widget's stack, which was not running. The pipe now says `script: true` on the
  script functions' entry (DLL red 6e63a7b1 / green 7a964f0e, 3 / 3 mutants) and the Call stack tab names "the
  Blueprint interpreter +0x.. (UObject::ProcessInternal, the native entry of N Blueprint functions)" (UI red
  e29ec156 / green 1996e3c6, 5 / 5 mutants). Live look: DQ XI S, OnDrawMapSymbolRenderTarget's stacks.
  ✅ `[SNAPRIG-NAMES]` (LOW, the same review; built 2026-10-08, offline by `--self-test`; live 2026-10-09 on
  DumperTest58 Shipping, `--stacks --choose "" --names --stack-depth 62`: the 14 functions chosen named no frame, so
  both A1 checks were reported not run with that reason, as designed; **with names, live 2026-10-09** on DQ XI S,
  DLL 3645, the autosave loaded: 48 per-frame functions chosen, 195 frames named over 2 distinct entries, both
  entries' `ufunc` a Function of that name in that class and their `fn` at UFunction+0xC0, all 195 one frame from the
  next `process_event` frame toward the root, 7 / 7 and 8 recorded):
  `livefuncs_snap_live.py --stacks --choose` checks no S3-A1 name; DQ XI
  S's were checked by scratch probes (`get_object` on each `ufunc`; the site's `fn` at one offset inside the
  UFunction; the named frame exactly one below a `known: "process_event"` frame, which sits directly below the hook).
  Add them as `--names`, so the check can be repeated from the repo. Effort **S**.
  **Built:** `--names` (and `--stack-depth N`, both only with `--stacks --choose`) checks the 64 most frequent (ufunc, fn)
  entries by `get_object` and by `read_mem` (fn at one offset common to all), records the shared entries and each
  named frame's distance to the next ProcessEvent frame, and reports both checks not run when nothing is named.
  **The review's findings, fixed 2026-10-08:** `read_mem` is one copy, all or nothing, and a UFunction (0xC8-0xE0
  bytes) is smaller than the 0x180 once read, so a read at the end of a block failed a correct DLL: the run now reads
  the DLL's Func window (0x160) and retries a failed read at 0x100 / 0xE0 / 0xC8; an entry no read reaches, or read
  short of the slot, is listed and kept out of the offset and the count, and with none read the check is not run; a
  `get_object` error is the wrong entry's reason (MED-1). An entry named "" -- a name read that gave nothing, on the
  frame and from `get_object` alike -- is wrong, not a match (LOW-3).
  **The second review's findings, fixed 2026-10-08:** a UE5 layout (Func at 0xD8, so a read retried down to 0xE0
  still reaches it) has controls of its own beside the scripted 0x148 (MED-B). The DLL named each frame by reading
  its slot, so an entry read short of the common offset, or not read at all, now has that slot read alone (8 bytes):
  fn holds, another value fails, and an unreadable slot is listed as gone since the frame was named; a decoy copy of
  fn in the one entry read whole is ruled out the same way. The line counts the entries judged and gives the number
  asked beside it ("in 40 of 40 read (64 asked)"), so entries gone are not read as failures. Controls were added for
  a frame without fn, a half-name read empty, and the branch where nothing reaches a slot.
  **The third rig review's LOWs (round 4), fixed 2026-10-09** (worktree ids): an entry headed for 'gone' is asked
  about again, and one `get_object` still names is absent, not gone (red 0d316ef2 / green 2078f9a6; R4a-R4e
  killed), and candidate offsets lie only inside the DLL's Func window, +0x80..+0x158, so a decoy below it never
  wins (red ed5b3aed / green a3813522; R5a-R5e killed).
  ✅ `[SNAPRIG-STEP2-RATE]` (LOW, found by the review of `[SNAPRIG-S5-RATE]` 2026-10-08; fixed the same day, offline by
  `--self-test`; **live 2026-10-09**: the default step-2 run on DumperTest58 Shipping at ~30 fps, DLL 3644, chose a
  parameter budget of 10/s ("between 5.9 and 20.2 ... 30/s does not fit"), wrote 82 and dropped 160, 34 / 34): the step-2 run (`run_full`, no `--stacks`) sends a fixed parameter
  budget of 30 a second and checks that SnapProbe_PerFrame's lone calls over it are dropped -- on a fixture at about
  30 fps it fails a correct DLL exactly as S5 did, and its `written <= 31 x (record_s + 3)` bound is the 30 written
  out. Choose the budget from the plain recording's rates by S5's rule, or report the check not run with the rate;
  bound what is written by the budget sent. Effort **S**.
  **Fixed:** S5's rule is one helper (`per_frame_budget`) for both runs; the step-2 run chooses its parameter budget
  from F1's plain rates (30 while it fits), bounds what is written by the budget sent, and reports the check not run
  with the rates where none bites or the main recording ran the probe under 1.5x it. The scripted DLL now scripts
  step 2 as far as that budget, so `--self-test` drives `run_full` too.
  **The second review's findings, fixed 2026-10-08:** the main recording's `pe_profile_get` was never checked: an
  error, no window or no row for the probe read as 0.0/s and stood the budget check down. It is now a check of its
  own (ok, a window, the row with a count), and a broken reply fails there while the budget check still runs.
  **Round 4 (2026-10-09):** the main rate is the table's, or the parameter ring's (written + dropped over the trace's
  span) where that is higher, so a plausible but wrong table cannot stand the check down (807b0de9 / adac8c4c in the
  worktree, cherry-picked; R1c killed).
  ✅ `[SNAPRIG-ROUND5]` **BUILT 2026-10-14, in source** (LOW; red `bc1a9066` / green `8ad29314`, `d018c885`, red
  `c638d18a` / green `62317052`, docs `83af51bf`): the scripted DLL's Start and Stop take time and its rings count only
  while the trace is open; run_stacks and run_game_stacks end a recording's span at the Stop's reply; a ring-only rate
  just under 1.5x pins the span; `total_starves` weighs SnapProbe_PerFrame's share of the stack total at 1.5x its rate,
  as the others are (per 100, total 40, pf 30 is explained). Self-test only; no live run was needed.
  ✅ `[OT-COLLAPSE-PERSIST]` (LOW, the maintainer, 2026-10-08, not Live Funcs; built in 3642 and checked live the
  same day: collapsed, restarted, still collapsed; expanded, the width back, `false` saved): the left Object list collapses to a
  strip with its arrow button, and the next start forgot it. Remember it in ui-options.json (`Main.ObjectTreeCollapsed`,
  off by default so an older file opens the tree); tracked, applied and saved by MainWindowViewModel like every option.
  ✅ `[MODULE-HELPERS-FOLD]` (LOW, step-3 design 2.5; done 2026-10-08): Genau's file-static ModuleOfAddress /
  ModuleNameOf and Macht's DescribeCode found a module the same way; Macht now owns ModuleOfAddress and
  ModuleLeafUtf8 (any path length), and Genau's "(unknown)" fallback is a thin wrapper.
  ✅ `[INT8-PREVIEW]` **BUILT 2026-10-13, in source** (LOW; red `d07e98f5`, green `12e247ee`; 2 / 2 mutants killed):
  `PreviewScalarValue` reads an Int8Property as int8_t (ByteProperty stays unsigned), and the snapshot decoder's own
  signed branch folded back into it. ✅ Live `[LIVEPASS-2026-12-30]`. Was owed on DumperTest: a struct preview whose Int8 member is negative --
  Live Walker's `{...}` on a StructProperty row, or a struct TMap key / value -- shows -N, not 256-N (Live Funcs read
  Int8 signed before and after, so it is only the control). ⏸ **Not producible on DumperTest Shipping as packaged**
  (measured 2026-11-20 `[LIVEPASS-2026-11-20]`): its 3,822 script structs hold 16 Int8 members in 6 structs
  (`NetFaultState`, `EscalationState`, `RPCDoSState`, `RPCDoSStateConfig`, `EnumInt8NetSerializerConfig` /
  `Int8RangeNetSerializerConfig`, `StructSerializerNumericTestStruct`), and no class's StructProperty / Array / Map
  field (2,529 / 1,047 / 145 searched) is typed by any of them, so no live object carries one. Closing it needs a
  fixture member -- an Int8 inside a USTRUCT on `DumperTestActor` -- which means a repackage.
  ✅ `[LF-CLEAR-CHOICES]` (LOW, the maintainer, 2026-10-08; built and review-fixed; **live 2026-10-09**, build 3645
  on DumperTest58 Shipping: with T, P and S ticked and the settings folded, Clear T/P/S on the header emptied all three
  columns and the summary went to "ticked 0, parameters 0, stacks 0", its orange gone): the table's
  three choice columns (Trace, Params?, Stack?) had no clear-all -- Clear ticks empties the first and the Parameters
  row's Clear the other two. A "Clear T/P/S" button empties all three at once (both clears run, so every count and
  estimate follows; disabled while recording). Built: red ef95e913 / green b8963e8b, 6 / 6 mutants. Review fixes:
  tests that pin what it leaves alone (the rows on screen, the filter, Trace on/off, the stack budget) and a filtered,
  Trace-off and stack-only start (886e8454; R1-R7 killed); it moved off the status line, which wrapped one line sooner
  for it, onto the capture settings' header beside the fold button, shown folded or not and adding no line (8616cf31 /
  5ae8cc8b); its label, "Clear choices" until then, names the columns it clears, "Clear T/P/S", the tooltip unchanged
  (5b0f4957 / 822b5851, worktree ids; the orchestrator's wording, the maintainer may change it); working-lessons 3.xc
  on what a clean analyzer result proves (a0952263, 022d19f0). Effort **S**. The second review's LOWs (an unfold-path
  test, two more estimate-raise cases, one settled post, two counting comments, the headless width note) were fixed
  2026-10-09, in round 4 (under [LF-COMPACT-TOP] and [LF-SNAP-WARN-RAISE]).
  ✅ `[LF-COMPACT-TOP]` (MED, the maintainer chose the whole package, 2026-10-08; built and review-fixed; **live
  2026-10-09**, the last sentence): with a stack chosen the controls above the Live Funcs table took 13-16 lines, over 40 % of the panel; the
  4-line stack warning was the biggest block. Built: (1) the warning is one line of essentials with a Details toggle
  for the unchanged whole text, the orange variant kept (7e0bb92a / 5f799482); (3) the "No baseline" hint is in Set
  Baseline's tooltip and the baseline line shows only with a baseline or Diff on (8c0638c7 / b6132dfc); (2) the
  capture settings fold under a header line (the fold button, Clear T/P/S, Open in Call Trace, then the Fetch limit
  row); folded, it sums up what is set and carries a short warning for every orange line it folds away plus a short
  stack warning, orange when any warns; remembered as LiveFuncs.CaptureSettingsCollapsed in ui-options.json, unfolded
  by default (8616cf31 / 5ae8cc8b). **The review's findings, fixed 2026-10-08** (worktree ids, renumbered when
  cherry-picked): the summary is raised only while folded, once a burst through one dispatcher post, its estimates
  made once a getter and its tooltip bound once -- a choice click built it 28 times folded or not, now not at all
  unfolded and once a binding folded (ea03527e / 5c7b859a; P1-P6 killed, P1b near-equivalent); the one line says the
  risk ("Stacks: a soft capture on the game's own thread, added to its frame — it could stall or crash the game. Save
  first; choose few functions.") and the folded summary carries "⚠ stacks: save first, choose few" in its place, also
  while the estimate is orange (5b0f4957 / 822b5851; W1-W6 killed; the orchestrator's wording, the maintainer may
  change it); tests for the memory warning with Trace unticked, the summary's counts by the choices under a filter,
  and Start / Stop / the filter / the fold button on screen folded (afc24900; L1-L6 killed); working-lessons 3.xc (the
  analyzer check sees C# only, read the editorconfig at once; 022d19f0) and 3.xd (headless text is about twice as wide
  as the app's Inter; db242747). Measured headless (1389x868), the table's top with a stack chosen: 490 px before the
  item, 408 unfolded now (the new one line wraps in the headless font only; in Inter it is 772 px of the 1,308 px
  row), 142 folded (the summary 164 characters, 916 px in Inter). Effort **M**. The second review's LOWs (an
  unfold-path test, two more estimate-raise cases, one settled post, two counting comments, the headless width note)
  are being fixed. **The round-4 LOWs, fixed 2026-10-09** (worktree ids): the coalesced raise's unfold path is
  pinned and each raise case settles its own post (8d93d359; M1, M4 killed), the raise's comments stop counting
  inputs and bindings (178ecd96), and the one-line check's 0.7 is stated against the harness's row, the panel alone
  at 1,373 px, about 0.95 of the app's 1,011-px row beside the object tree -- the 1,308 px above did not reproduce
  (935d3c37, working-lessons 3.xd). **Live 2026-10-09**, build 3645 on DumperTest58 Shipping, the app maximized on
  the laptop panel: the stack warning is the one line, and Details opens the whole text and closes it again; no
  baseline line shows without a baseline; folded, the settings are the header and a summary that wraps once ("Fetch
  limit 512, min calls 1 · Trace on, 64 MB · ticked 1, parameters 1, stacks 1 · stack budget Standard · snapshot
  buffer 32 MB · ⚠ the busiest parameter choice keeps less time than the trace · ⚠ stacks: save first, choose
  few"), orange; a tick under the fold changed it at once (ticked 0); Open in Call Trace joined the header once a
  trace existed; and the fold was in ui-options.json (`captureSettingsCollapsed: true`) the moment it was clicked.
  ✅ `[LF-SNAP-WARN-RAISE]` (LOW, found by the [LF-COMPACT-TOP] review 2026-10-08, older than it; fixed the same day,
  offline by a unit test, seen live with [LF-COMPACT-TOP]'s look): `SnapshotEstimateWarn`, T13's orange on the
  parameter estimate, weighs the busiest choice against what the trace keeps (`TraceSecondsForComparison`), which
  reads the trace buffer and the ticked set -- but neither a buffer change nor a tick raised it, so the line kept its
  old colour and the folded summary could disagree with it. `OnTraceBufferExponentChanged` and `RefreshTickedList` now
  call `RaiseSnapshotEstimate` (red 2f0980a6 / green 883c177c, worktree ids; S1-S4 killed). Effort **S**. Two more
  cases (Clear ticks; the buffer with Trace off) are being added. **The round-4 LOWs, fixed 2026-10-09:** Clear ticks,
  and the buffer with Trace unticked, flip the orange and raise it (06bafa08, worktree id; M2, M3 killed). **Live
  2026-10-09**, build 3645 on DumperTest58 Shipping: SnapProbe_PerFrame's parameters chosen, the estimate was orange
  (its 3,027 s against a trace scoped to the chosen rows); Trace ticked on all 14 rows turned it grey (the trace then
  about 48.8 min), and Clear ticks turned it orange again.
  ✅ `[LF-EXPOFF-TRACE]` **BUILT 2026-10-14, in source** (LOW, found 2026-10-09; built with `[EXPOFF-TEARDOWN]` and
  `[EXPOFF-ROUND3-PAUSED]`, dev `8ffccb75`..`17f4c0ba`): a trace recorded while the experimental features were on
  survived turning them off, and the opt-out could be bypassed through Live Funcs' "Open in Call Trace". The maintainer
  chose 2026-10-09 first 「只能在斷線時取消 + 保留防線」, then, after the review found that Fern's last-client teardown ends
  only the trace and See-through, 「連線中也可取消，立即清理」: the box unticks connected or not (only the session lock,
  `str.Experimental.LockedForSession`, disables it) and the untick tears down at once what the features run (Fly,
  See-through, a Stealth hold, Keep Foreground last, a running Detect Stats scan, Live Funcs' kept trace and its
  sentences); unticked while disconnected, the next connect pays the debt from the primed state. The gate's purpose is
  to keep a new user's effort on the basic tools, not to save tabs (working-lessons §6). **Live check owed on an AOT
  build:** (1) Keep Foreground, Fly and a Stealth hold on, untick while connected -> all off, Keep Foreground last, in
  the game and on the badges; (2) Fly on, then a menu (badge Unavailable), untick -> `fly_set enable:false`; (3) Detect
  while holding keeps `Holding @0`; (4) Hold @0 with no live instance -> `Armed @0`, then untick -> `reset_field`;
  (5) disconnect, untick, restart the UI, reconnect -> the three go off once primed, `teardownOwed` true then false;
  (6) an OFF that fails leaves `teardownOwed` true for the next connect; (7) features off, a CE Fly record, reconnect
  -> left alone; (8) a traced Stop, System, untick -> `pe_trace_release`, nothing offered after a re-tick; (9) untick
  before an auto-stop's reply lands -> released as it lands; (10) with Snapshot opened, the greyed box's tooltip reads
  the session-lock text.
  ✅ **Live 2026-10-14 (3648), DumperTest Shipping -- steps 1, 3, 5, 8 and 10 PASS:** (1) Keep Foreground, Fly and a
  Stealth hold on, untick while connected -> the pipe log reads `fly_set enable:false`, the hold's `reset_field`, then
  `set_foreground_lock enable:false`, `teardownOwed` false, the Fly card back to OFF; (3) Detect while holding kept
  `Holding @0` (value "(held)"); (5) Fly on, Disconnect, untick -> `teardownOwed` true, still true after a UI restart;
  Connect -> the prime read the three states, then `fly_set enable:false`, `teardownOwed` false; (8) a traced Stop
  (1,488 records), System, untick -> `pe_trace_release`, "trace buffer released"; re-ticked, Live Funcs offers no
  trace and no "Trace: N records"; (10) after Call Trace was opened the greyed box's tooltip read the session-lock
  text. ✅ **The rest, the same day -- steps 2, 4, 6, 7 and 9 PASS, so all ten have run** (no program change: a pawn
  destroyed by a teleport below KillZ, `suspend.py`, and `call_export.py --arg` (`5952a1c3`) for a CE-style start):
  (2, the MED) a CE-style Fly on, the pawn destroyed -> the Fly card "Unavailable", `fly_get_state` active with no
  CMC; untick -> `fly_set enable:false`, "Fly: DISABLED"; (4) Detect, the pawn destroyed and collected, Hold @0 ->
  amber `Armed @0`; untick -> `reset_field`, Keep Foreground last; (6) Keep Foreground on, the game suspended, untick
  -> the OFF sent and never answered, the game killed -> `teardownOwed` stayed true; a fresh game and a connect paid
  it (false); (7) features off, nothing owed, `UE5_SetFly(1)` through the export, then a connect -> only
  `fly_get_state`, no `fly_set`, the flight kept; (9) a traced recording, the game suspended, System and untick,
  resumed -> the Stop's reply landed and `pe_trace_release` went out in the same millisecond, "trace buffer released".
  Seen with it: after a reconnect with no pawn the Stealth card reads Unknown and leaves its job alone, by design.

-----

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[EXTPR-539-540-2026-10-02]`. Grep the tag; tags resolve across files.

## 🧭 Maintainer request 2026-09-29 — what else UE5CEDumper could hand to AOBMaker `[AOBMAKER-EVAL-2026-09-29]`

**Asked:** where UE5CEDumper can still use AOBMaker. That covers places that only copy to the clipboard, places with
no AOBMaker path that need no clipboard fallback, and places AOBMaker cannot serve yet. The answer is split by what
today's AOBMaker can do.

**Re-read 2026-12-27 at AOBMaker release `v20261227` (build 201):** `[AOBM-DEDUP-TABLE]` is done (build 3828), the drop-down
gap of `[AOBM-PLUSCE-FIDELITY]` is closed (`[AOBM-PLUSCE-DROPDOWN]`, build 3829), and `[AOBM-CEXML-PUSH]` lost its last blockers. What shipped:
[aobmaker-requests.md](aobmaker-requests.md).

**Evaluated** 2026-09-29 by reading both repositories (AOBMaker `dev` @ `2528712`).
**A1–A9 implemented the same day in `90c732e5`** (UI only). Built on Windows and published AOT-trimmed as build 3599
(`21687f7c`: `UE5DumpUI.exe` 58,864,640 B, C# 5895/5895). ✅ **Checked live 2026-09-29** on DumperTest 5.4 Shipping with
the new CE plugin (build 153) and AOBMaker.UI: every item PASS on build 3599, two defects the check found (A6's warning
outliving CE, A9's false "not loaded" when CE opened the game before the inject) fixed and re-checked on build 3600;
[verification-register.md](verification-register.md) `[AOBMAKER-A1-A9-LIVE]` has each result. The eval's per-item
**Done** lines record where the build differs from the plan.
**AOBMaker replied in `9bb34461`** (AOBMaker `docs/UE5CEDumper-Requests-Reply.md`): its §1 is each request's status,
its §3 the client rules in force, its §4 the row changes applied below. R17 was filed after the reply.
- [aobmaker-integration-eval.md](aobmaker-integration-eval.md) holds the analysis: items A1–A9, B1–B5 and C1–C7.
- [aobmaker-requests.md](aobmaker-requests.md) holds what AOBMaker would have to change: R1–R17.
- README.md's claim that the plugin delivers "Structure Dissect data" was corrected in the same commit as this section.

**Related rows, not duplicated here:**
- `[INV-TOOLTIP-CLIPBOARD]`;
- `[QUERYPTR-LOG-ABSENT-LABEL]`;
- the 10 MiB pre-flight check under "Teleport Coordinate Library";
- the FName custom type under "CE export drilldown — remaining gaps".

> 📦 **Archived 2026-10-28:** 17 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[AOBM-INSTFINDER-AA]`, `[AOBM-VALUE-ROWS-CE]`, `[AOBM-INSTFINDER-CE]`, `[AOBM-OBJECT-HEX]`, `[AOBM-PTR-SCANASM]`, `[AOBM-FUNC-DISASM]`, `[AOBM-GNAMES-SYMBOL]`, `[AOBM-UI-INDICATOR]`, `[AOBM-UI-BUSY]`, `[AOBM-UI-FUNC-VISUAL]`, `[AOBM-SYSTAB-ASM-SILENT]`, `[AOBM-LIVEWALKER-HEX-SILENT]` and 5 more. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-11-20:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[DENKEN-WRITE-SITES]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 8 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[AOBM-ATTACH-CHECK]`, `[AOBM-DISSECT-UETOOLS]`, `[AOBM-PLUSCE-FIDELITY]`, `[AOBM-DEDUP-TABLE]`, `[AOBM-PLUSCE-DROPDOWN]`, `[CEXML-ENUM-VALUE-WIDTH]`, `[AOBM-GENAOB-WARNING]`, `[CE75-MODULE-SIZE]`. Grep the tag; tags resolve across files.

| id | sev | status | what | where |
|---|---|---|---|---|
| `[AOBM-DISSECT-INJECT]` | LOW | ✅ 2026-09-29 `90c732e5` — ✅ live PASS 2026-09-29, build 3599 (verification-register `[AOBMAKER-A1-A9-LIVE]`) · the CSX half ✅ 2026-10-01 `58d12f86` + `2e312c90` (red `c952d959`) — ✅ live PASS, build 3613 | **The CSX half, DONE 2026-10-01.** Live Walker's Export CSX dropdown has "Push to CE Structure Dissect" (enabled with the CE plugin): the CE 7.7+ CSX is translated in the UI (`CsxStructurePushGenerator`, reading our own export with the purpose-built `CsxReader` -- XDocument added 3.3 MB to the trimmed binary) into one `{$lua}` AA script that builds the structures the way CE's own import does (children first, a nested structure only under a Pointer element, only the root listed globally), pushed through `CreateAAScriptDetailedAsync` with `autoActivate` into "UE5CEDumper (DLL)". All or nothing: a failure destroys what it built, registers none and raises (no modal: the record is enabled through the plugin). CE before 7.7 has no element `BitStart`/`BitSize`, so there a bit becomes its byte named "(bit N)"; a second push replaces the same-named structure; the record unticks itself and re-ticking rebuilds. **Red → green:** 9 of 11 `CsxStructurePushTests` failed on `c952d959` (the status mapping and the wording pins pass); all pass on `58d12f86`, run on CE's own Lua VM against recording stubs. **Live PASS 2026-10-01, build 3613** (AOT UI 59,153,408 B `a37a918570cb`, DLL `f52edf4944c8`), DumperTest 5.4 Shipping + CE 7.7 + AOBMaker v20260930, Live Walker on DumperTestActor_0 → Push: status *Structure 'DumperTestActor_DumperTestActor_0' added to CE's Structure Dissect (366 structures, 3959 elements)* plus the Array Limit note; the plugin reported `activated=true` for the 302,976-character script; CE's Lua read one global structure (230 top-level elements) reaching exactly 366 structures / 3,959 elements, `bCallPreReplication` Binary BitStart 5 / BitSize 1, `Str_Even2_OneNull` a Pointer whose child holds a 512-byte Unicode String, `I32` 4 Bytes, `F32` Float; the record unticked itself under "UE5CEDumper (DLL)", and ticking it again rebuilt the structure in place (still one global) and unticked again. Not done: a side-by-side with CE's own "Import from file" of the same .CSX. Test note: a synthetic click on this MenuFlyout's items does not register (neither the new item nor the CSX ones); open it and press Up, Enter. **Eval A9.** Embed `scripts/ue5_dissect.lua` the way the two helpers are embedded. A Tools-menu action injects it (`InjectTableFile`) and pushes an enable record (`CreateAAScript`) that loads it with `findTableFile` and turns auto mode on and off, emitted through `CeLuaHygiene`. Effort M · Risk low. **The CSX half (Eval C3, low priority) is our own work now:** AOBMaker declined R12 (no XML parsing inside CE, reply §2.12). Generate `createStructure` / `addElement` Lua from `CsxExportService`'s model and push it as `{$lua}` through `CreateAAScript`; it inherits `[AOBM-ACTIVATE-RESULT]`'s gap. **Live 2026-09-29:** the file (39,968 B) and the unticked record land; ticked, Structure Dissect → Define new structure names the object and fills reflected fields. Red on 3599: CE opened the game BEFORE the inject, and ticking said "UE5Dumper.dll is not loaded" (a modal, which also blocked the bridge). Fixed in 3600: the `[ENABLE]` re-enumerates CE's symbol handler before that verdict -- same order, PASS live. | `UE5DumpUI.csproj` `EmbeddedResource`; `MainWindowViewModel` Tools actions |
| `[AOBM-GWORLD-GENAOB]` | LOW | part 2 ✅ 2026-10-01 `ede78f94` (red `cd299b9c`) — ✅ live PASS, build 3614 (Avowed) · part 1 ⛔ CLOSED, won't do (the maintainer, 2026-10-27) — no case to serve on this machine (measured 2026-10-01) | **Part 2 (adjusted signatures), DONE 2026-10-01.** The DLL publishes the winning RIP signature's `adjustment` (`get_pointers` `gobjects_adjustment` / `gnames_adjustment`; 0 for a non-RIP winner, and reset by a GObjects recovery). `RegisterSymbolViaGenerateAobAsync` looks for the seed at `resolved - adjustment` first (Genau's own order: target + adjustment, then the bare target), checks the replay against that RIP target, and, since `CreateSymbolScript` cannot add a constant (R17, unanswered), pushes `AdjustedSymbolScriptGenerator`'s script through `CreateAAScriptDetailedAsync`: `AOBScanModuleUnique`, read the disp32, register `hit + aobLen + disp + adjustment`, all on enable; bail-outs raise (no modal, and CE never ticks a record whose [ENABLE] raised: `MemoryRecordUnit.pas` `setActive`), so `CeMailboxBailoutTests` lists it with a checked raise-only exemption. An adjustment that did not apply (the bare target won) still goes through the plugin's own `CreateSymbolScript`. **Red → green:** the 3 VM tests and 3 run-on-CE's-Lua-VM script tests in `PointerPanelAobMakerTests` plus the `DumpServiceTests` parse failed on `cd299b9c` and pass on `ede78f94`. **Live PASS 2026-10-01, build 3614** (AOT UI 59,163,136 B `1053af5b20cd`, DLL `87dc24552e2f` through Avowed's refreshed dxgi proxy), Avowed at the main menu + CE 7.7 + AOBMaker.UI: `get_pointers` → GObjects `0x7FF67714E398` `GOBJ_AV1`, scan hit `0x7FF6735F0666`, `gobjects_adjustment` -16 (GNames `GNAM_V5`, 0), 92,036 objects. System tab → GObjects SYM(UI) → green *Registered CE symbol 'gobjects_addr' — it re-scans on enable, so it survives a game restart.*; in CE `gobjects_addr` = `0x7FF67714E398`, `NumElements` (+0x24) = 92,036, `MaxElements` 2,162,688, the record "GObjects → gobjects_addr" active, AOBMaker.UI's AOB `?? 8B ?? ?? ?? ?? ?? ?? 63 ?? ?? C1 ?? 04 ?? 8B ?? 00` rescanning to the unique hit `0x7FF6735F0666`, `-0x10` added; unticked → no symbol; ticked → rescanned and re-registered at the same address. Control: GNames SYM → `gnames_addr` = `0x7FF677082F40` through the plugin's own record. **Red** on the same game, build 3603 (2026-09-29): *no RIP operand in 64 bytes at 0x7FF79FF90666 lands on 0x7FF7A3AEE398; not asked*. Evidence `out/aobm-genaob/live-3614.txt`. **Measured 2026-10-01, before building part 1:** its trigger -- Genau withholding the GWorld / &GEngine triple -- has never fired here. Every `scan-*.log` across the 31 process folders in the 21-day window: GWorld 411 runs by AOB (direct arm, triple published) and 7 by export symbol, all 7 in UE4Editor / UnrealEditor; GEngine by AOB (`GENG_X*`) except 6 `GENG_EXP` symbol-export wins, the same editor runs; no `withholding the triple` WARN anywhere (the 2026-08-20 sweep of 437 logs found none either, verification-register `[L3-AD10-2026-08-20]`). So on every shipped title here SYM for GWorld and &GEngine already has its triple, and part 1 could not be verified live. A deref-arm win would also need our own symbol script with one dereference (`CreateSymbolScript` registers the raw RIP target), and the editor's symbol-export case needs no AOB at all (the export name is itself a CE symbol). **Rest of Eval A8.** (1) GWorld and &GEngine when Genau withholds the triple: seed `GenerateAob` the same way (`AobMakerActions.FindRipSeed`); for the RipBoth deref arm the symbol names the SLOT, so the export has to add one dereference. (2) Signatures with an `adjustment` (eight GObjects and one GNames entry in Himmel): needs AOBMaker R17 (filed after AOBMaker's reply, so not answered yet), or a symbol script of our own through `CreateAAScript`. Effort M · Risk low. | `PointerPanelViewModel.RegisterSymbolViaGenerateAobAsync`; Genau's `CeReplayMatchesResolved` |
| `[AOBM-CEXML-PUSH]` | MED | ⏸ ON HOLD 2026-10-01 (the maintainer: record it, do not build it yet) · unblocked by AOBMaker release `v20260930` (build 157) for AOBMaker.UI + DLL of the same build, 155+ (156 for symbolic offsets, `ByteLength`, `Async`; reply §3 rules 14–15) · from `v20261227` (build 201) the import also keeps drop-downs, colours and `CodePage`, and an export over 10 MiB can go to the CE plugin as a record tree (CE does not answer meanwhile: 30,000 records took 24 s) | **⏸ On hold 2026-10-01.** The maintainer asked for it, then held it the same day in favour of `[CEXML-CAP-60K]`; what was learnt is recorded for when it resumes in [aobmaker-integration-eval.md](aobmaker-integration-eval.md) B1, *Findings 2026-10-01*: the design the maintainer set (keep the clipboard; push through AOBMaker.UI only while it runs, marked with the UI accent like SYM; fall back to the clipboard on every failure), the exact `ImportCheatTableXml` contract at v20260930, and the size question. Since `[CEXML-CAP-60K]` the exports go well past AOBMaker's 10 MiB message (NestedBag: 30.35 M characters), so more of them will need the clipboard, or AOBMaker raising the cap. **Eval B1: the item working-lessons §6 lists as DEFERRED.** Push Copy CE XML, Copy CE Field and Instance Finder's Copy CE XML through AOBMaker.UI's `ImportCheatTableXml`. Our XML passes its validator as-is, which removes §6's tree-model blocker. But the import drops `BitStart`/`BitLength` (so bit-field bools can show the wrong value), dropdowns and colours. Do not ship before R2. R3's stage 1 also rejects loudly (or reports as dropped) the records the importer cannot carry, so our Binary bools may be refused outright until R2's bits ship. Splitting a large export into several `ImportCheatTableXml` calls does not help: each builds a new tree at the root. | `LiveWalkerViewModel.ExportCeXmlAsync` / `ExportCeFieldXmlAsync`, `InstanceFinderViewModel.ExportCeXmlAsync` |
| `[AOBM-CT-PUSH]` | LOW | ⏸ ON HOLD 2026-10-01 (the maintainer) · unblocked by AOBMaker release `v20260930` (build 157) (R3; R7 steps 1–2) for AOBMaker.UI + DLL of the same build, 155+ · on build 153 and earlier keep a unique `group` name (reply §3 rule 11) | **⏸ On hold 2026-10-01.** The maintainer: a generated .CT is already what people use when the AOBMaker plugin is not there, so pushing it through the plugin is not needed now. **Eval B2, the roadmap's "direct-inject … is also v2".** Send generated .CT files into CE: Interesting Properties / Functions, and Teleport's Save .CT. Today `ImportCheatTableXml` rejects them whole, because `CheatTableBuilder`'s root and category folders have no `<Address>`. They import after R3's stage 1, with the folders looking like address headers until stage 2. A lossy interim: one `CreateAAScript` + `group` call per row, which loses the nesting and the colours: `group` names one group (matched at any depth, created at the root when missing), not a path. | `MainWindowViewModel.SaveCheatTableAsync`, `TeleportViewModel.SaveCtAsync`, `CheatTableBuilder` |
| `[AOBM-FIND-ACCESS]` | INFO | ⛔ hold: AOBMaker R9 partly shipped in release `v20260930` (build 157) (clamp, failure replies, exited-process / failed-attach replies); the extension is not started, and an address needs CE's Windows debugger (reply §3 rules 13, 17–18) | **Eval B5.** A "what writes this field" button built on `FindMostAccessed`. Today it returns only the top hit, cannot tell reads from writes, and holds the bridge for the whole window. It also probably reports the instruction after the access; that is inferred, not measured. Until R9 lands, use +CE and then CE's own "Find out what accesses". AOBMaker holds R9 until a live check (reply §2.9). It also found that hit counts are unfiltered (`EV-2`) and that a failed debugger attach reads as "No accesses detected" (`EV-3`). ⚠ The plugin calls `startdebuggerifneeded(false)`, which attaches CE's debugger to the game without asking: keep this button away from games with anti-debug checks. | a future `IAobMakerBridge` method; Live Walker and Value Search rows |
| `[AOBM-RECORD-HOTKEYS]` | INFO | ⛔ on hold: AOBMaker did not accept R10 for now (the Lua call that creates a record hotkey is unverified), and on proof | **Eval C2.** Carry the Teleport tab's bindings onto the pushed records as CE record-level hotkeys. lessons-learned records that Lua-created hotkeys were unreliable, and the app's own hotkeys are the primary path. Only worth doing if R10's hotkeys fire like user-bound ones. Risk AOBMaker raised (reply §2.10): our own `RegisterHotKey` Teleport keys may fire twice, or never reach CE. | `TeleportViewModel.AddActionsToCeAsync` |
| `[AOBM-CUSTOMTYPE]` | INFO | ⏸ SPLIT 2026-10-01 (the maintainer) → the FName custom type under "CE export drilldown — remaining gaps" | **⏸ Split out 2026-10-01.** The `customType` field itself is easy (AOBMaker build 155+, `bulk.customType`, on the record tree `[AOBM-PLUSCE-FIDELITY]` now sends); what does not exist is a custom type worth pointing at. The maintainer chose to design the "UE FName to String" type as its own item; the constraints found on 2026-10-01 are recorded with it under "CE export drilldown — remaining gaps". **Eval C7.** The FName custom type needs `customType` on pushed records; see "CE export drilldown — remaining gaps". Registering the type itself can ride a `{$lua}` `CreateAAScript`. Two warnings from AOBMaker (reply §2.15): reading `NumericalValue` from a record whose custom type is not registered yet crashes CE (`pcall` cannot catch it), and `showAsHex` on a custom-type record silently breaks `Value` both ways, so never push the two together. | `CeXmlExportService`; the drilldown gaps item |

## 🐞 Found by the comment-integrity sample 2026-09-26 — rows behind stale comments `[COMMENT-INTEGRITY-2026-09-26]`

Surfaced while rewriting the sampled stale comments (workflow `wf_8a72cf58-837`: three proposers, one lead
investigator, one adversarial reviewer). Only `[BOOL-NATIVE-SEARCH]` was re-derived by hand; the rest are LEADS
from the agents' notes, not yet reproduced (working-lessons §1.8).

> 📦 **Archived 2026-12-29:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[SNAPSHOT-CRASH-PARTIAL]`. Grep the tag; tags resolve across files.

| id | sev | status | what | where |
|---|---|---|---|---|
| `[BOOL-NATIVE-SEARCH]` | MED | ✅ 2026-09-26 `2093ea91` (red `85c9e8ed`) — live check owed: verification-register `[BOOL-NATIVE-SEARCH]` | **A Freeze built from Property Search or Interesting Properties can whole-byte-write a packed bool whose layout probe missed.** `[A3-BOOL-NATIVE-NOWRITE]` made a bool three-state (Packed / Native / Unresolved) and taught the Live Walker to refuse Unresolved via `FieldValueConverter.PlanBoolWrite`, but only `walk_instance` publishes `bool_native`. `Aura::PropertyMatch` has no `boolNative`, so `SearchProperties` / `SearchPropertiesBatch` drop the `FieldInfo.boolNative` WalkClassEx computed, `search_properties` / `search_properties_batch` emit only `bool_mask`, and every UI consumer reads "no mask" as "native". `FreezeScriptGenerator` then emits no `boolMask`, and `ue5_freeze_helper.lua`'s `writeBool` stamps `0x01` / `0x00` over the whole byte every 50 ms on every instance of the class tree -- the AA1 corruption of up to 7 sibling bools, on exactly the engines where the probe misses (DQ XI S reads every packed bitfield as mask 0, per `[A3-BOOL-NATIVE-NOWRITE]`). Found as the stale `Fern.cpp` comment "Absent = native bool" (the eval's lead). Force ON/OFF is NOT affected: `Solitar::ReadBoolLayout` re-probes and refuses an Unresolved layout (since `[SOLIDE-NATIVE-BOOL]` it also takes a native bool, written 0x01 / 0x00). **Fix:** carry `boolNative` through `PropertyMatch` and both encoders (additive pipe key, no mailbox-contract change); UI parses it and routes every bool freeze through `PlanBoolWrite` -- Property Search refuses before the value prompt, the batch CT skips and counts, the generator throws as the last line of defence. The Lua helper's no-mask path stays (a saved table for a native bool keeps working). **Fixed as above** (`2093ea91`): `FreezeScriptGenerator.IsUnresolvedBool` is the shared predicate; 10 red tests (parse x2, Property Search refusal, batch skip+count, generator throw x5, source pin) went green, native / packed controls stayed green; UI 5610/5610. | `Aura.h` `PropertyMatch`; `Aura.cpp` `SearchProperties` / `SearchPropertiesBatch`; `Fern.cpp` search encoders; `DumpService` search parsers; `PropertySearchViewModel.CopyFreezeScriptAsync`; `InterestingPropertiesViewModel.BuildRowsFromSelection`; `FreezeScriptGenerator` |
| `[HOTKEY-REBIND-DEAD]` | LOW | ✅ 2026-10-14 in source (red `f3412025` / green `37a0421a`; review `5000a086`, red `e54a441d` / green `f2bb172e`, `42fc37c4`): a re-bind claims the new combo before letting the old one go, so a refused combo leaves the row's hotkey registered and labelled; re-binding the same combo is a no-op; a refusal names our own holder when it is ours. With it `[HOTKEY-STARTUP-CONFLICT-ERASED]` (red `b883baad` / green `ba011b49`): a saved combo taken at startup stays in the persisted set (the next save of ANY row used to erase it) and is tried again when the box is ticked again. ✅ **Done 2026-12-29, red then green; in build 3836.** The startup conflict banner said "Free the combo and reconnect", but a reconnect re-registered nothing; a connect now tries the refused combos again. Live, 2026-10-14 (3648): the re-bind refusal is **not reachable through the capture box** -- Windows hands a combo another program holds with RegisterHotKey to that program as WM_HOTKEY, so the UI never sees the keys (it stays "Press keys..."); binding a free combo and firing it works. The startup half **PASS**: with Ctrl+Alt+F9 held, the banner named Save marker 2 (Ctrl+Alt+F9), and clearing Save marker 1 rewrote teleport-hotkeys.txt with `save1=3,120` kept | `TeleportViewModel.ApplyCapturedKey` -> `RegisterMarkerHotkey` disposes the row's existing registration BEFORE trying the new combo and returns early when the new one is taken: the old hotkey is dead, the row still shows the old label, `Conflicted` stays false and no banner appears. | `TeleportViewModel.ApplyCapturedKey` / `RegisterMarkerHotkey` |
| `[SOLIDE-NATIVE-BOOL]` | LOW | ✅ 2026-10-14 in source (dev `eea45912`..`6ded0c29`: God Mode targets and Force take a native bool, written 0x01 / 0x00, packed bools byte-identical, Unresolved still refused; the standalone trainer bakes ByteMask 0x01 through `Solitar::TrainerMaskFor`; every Solitar bool path pinned to ReadBoolValue / WriteBoolValue) — **live PASS 2026-10-14 (3648), DumperTest Shipping**: Force ON / OFF on the native `DumperTestActor.bPlainBool` (+0x661, no FieldMask) held 1 and wrote 01 / 00, and reset_field put back 01. ✅ 2026-12-30 (3847): a packed bit changes only its bit (`bFlagB` 05 → 07 → 05, `AActor::bReplicates` 21 → 29 → 21, `bEnableAutoLODGeneration` 21 → 20 → 21). ✅ The rest passed `[LIVEPASS-2026-12-30]`. Was owed: Force on a Blueprint bool through the UI and the Live Walker reading 01 / 00, never FF; God Mode on a BP bInvincible-style bool logs mask=0xFF and flips 00 / 01; get_trainer_offsets gives it mask 1 | Force ON/OFF holds nothing on a NATIVE bool: `Solitar::ReadBoolLayout` accepts only a single-bit FieldMask, so a Blueprint / native bool is refused (`PR_ERR_REFLECT`, 0 held). Safe, but useless there; could accept the `ClassifyBoolLayout` Native verdict and write `0x01` / `0x00`. | `Solitar.cpp` `ReadBoolLayout`; `Solide` K_BOOL |
| `[GRIMOIRE-507-GUARD]` | INFO | maintainer call | The 507 rung of the UE-version raise ladder (`IsReorderedFUObjectItem57`) carries no `ver >= 500` guard while its comment used to say both rungs did (the comment now states the per-rung rule). Whether `Object@+0x08` is a layout no UE4 build has -- so no guard is needed -- is the open question. | `UE5_Init` version ladder; `Grimoire.h` |
| ✅ `[HIMMEL-PAL51-OFFSETS]` | INFO | lead | ✅ **Done 2026-12-29; in build 3839.** The note names what the two fields are, and what the validator reads. Himmel.h's PAL51 note says "its +0x8 / +0x34 int32s are the very fields the validator checks"; `ValidateSparseDelegates` reads +0x0C / +0x2C for its range check (+0x00 / +0x08 for the content check). Needs its history read before rewording. | `Himmel.h` PAL51 note |
| ✅ `[SEIN-UNROUTED-CATS]` | INFO | lead | ✅ **Done 2026-12-29, red then green; in build 3839.** PROXY is routed to init.log by name; See-through's lines go to walk.log beside the other gameplay workers'. `LOG_CAT "PROXY"` and `"SEETHRU"` have no `s_catMap` row, so they land in init.log by fallback; intent unrecorded. | `Sein.cpp` `s_catMap` |

## 🔎 Maintainer request 2026-09-26 — code comments drift from the code `[COMMENT-INTEGRITY-2026-09-26]`

**Maintainer's pick: items 1 (prevention) and 2 (mechanical cleanup) -- DONE 2026-09-26**; what each commit
did is §5 of [comment-integrity-eval.md](comment-integrity-eval.md). **Still open:** the targeted semantic pass
(one module per session, ≤ 3 agents), version-tagging the 79 external engine / CE line references, and the leads
filed in the section above. The lead below turned out to be a real code gap: `[BOOL-NATIVE-SEARCH]`, fixed.

The evaluation, as filed:
- **Measured:** 69% of the 141 in-repo `File:line` references in comments have drifted.
  - A 90-block sample judged against today's code: 26% of substantive comment blocks are stale (DLL core 33%,
    DLL features 30%, UI + Lua 13%), roughly 1,600 blocks.
  - No block was stale because of a UE-version change; the cause is additive drift in comments that enumerate
    callers / fields / keys, and in "only" claims.
- **Proposed:** prevention first.
  - Gates: no in-repo line numbers; "no test target compiles X"; references must resolve.
  - Asserts beside numbers, a C# doc lint, a change-time "comments naming this symbol" report, and a style rule.
  - Then a mechanical cleanup (about 200 edits, no agents), then a targeted semantic pass, one module per session
    with at most 3 agents.
- **Lead to check:** `Fern.cpp:2992` documents the two-state bool rule after `[A3-BOOL-NATIVE-NOWRITE]` made it
  three-state; `search_properties` may emit no `bool_native`.

## 🐞 Maintainer report 2026-09-25 — Update All ignores Force Overwrite `[PROXY-FORCE-UPDATEALL-2026-09-25]`

Reported by the maintainer. Mapped by a 3-agent read-only workflow (`wf_d56b3fa7-097`: two maps and one design
critic, who checked the maps against the source and corrected four of their claims).

> 📦 **Archived 2026-10-28:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PROXY-FORCE-UPDATEALL]`, `[PROXY-DEPLOY-NOOP-COUNT]`. Grep the tag; tags resolve across files.

| id | sev | status | what | where |
|---|---|---|---|---|

## 🧭 Maintainer request 2026-09-25 — Proxy Deploy: no double proxies; deploy the confirmed-working type `[PROXY-DEPLOY-UX-2026-09-25]`

Evaluated, designed and judged by a 5-agent read-only workflow (`wf_b499f5ad-c49`): two maps, a "minimal" and a
"user-first" design, and a judge that spot-checked both designs against the source and rejected five of their claims.
Verdict: build both, as one synthesis. The last four rows are the judge's out-of-scope findings.

> 📦 **Archived 2026-10-28:** 5 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PROXY-DOUBLE-GUARD]`, `[PROXY-USE-CONFIRMED]`, `[PROXY-RISKNOTE-WIPED]`, `[HEITER-PAIRING-COMMENT]`, `[PROXY-PRODUCTNAME-UNREADABLE]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[PROXY-CONFIRM-EXE-KEY]`. Grep the tag; tags resolve across files.

| id | sev | status | what | where |
|---|---|---|---|---|

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[PATH-SHAPE-2026-09-25]`. Grep the tag; tags resolve across files.

## 🔎 Review 7 — the code added since Review 6, read adversarially `[REVIEW7-2026-09-24]`

**Scope:** product code in `8a22f413..29114cfb` (`dll/src`, `ui/UE5DumpUI`, `scripts`): about 3.6K added
lines over 98 commits. That is the fix pass after Review 6, vendor audit #7's fixes, weak Force-null and the
case-preserving-name bundle. Tests, rigs and docs were out of scope. **Method:** four area finders (detection,
walker / scan / force, C ABI + mailbox + Lua + emitters, UI), run one at a time. Each got the area diff, the
claims every commit wrote, the do-not-re-raise lists and working-lessons §6. Then one skeptic per area,
defaulting to REFUTED (8 agents; run `wf_529ebf6e-d25`; digests and result in `out\review7\`).
**Result:** 20 raised, 1 refuted, and R7-A-01 = R7-B-03. Of the rest, **2 MED**, 12 LOW and 4 INFO. The group skeptics added `[R7-S1]` .. `[R7-S14]` (below the Review rows): the third one, over the UI group and the late fixes, found five problems in twelve commits, all LOW (S6-S10); the fourth, over those fixes, found two in seven, both LOW (S11, S12); the fifth, one in two (S13); the sixth, one pre-existing gap the S13 fix left open (S14); the seventh found S14 OK. The live regression added `[R7-X2]` / `[R7-X3]`.
**Live verification (2026-09-25, `docs/archive/review7-live-plan.md`, sessions 1-26):** every row with a live check is a live PASS red→green, each recorded on its own row (a few partial, and each partial says which arm stays unit-only); the rows with no live check are recorded as such. The live checks found three more: `[R7-X4]` (fixed, MED), `[R7-X5]` and `[R7-X6]` (open, LOW), and the plan's own errors, corrected in the plan (D-07 / S10 need a pointer array; S12's own-probe arm does not discriminate; S11's truncated arms wait on X6). `[R7-X4]` .. `[R7-X7]` ship in build 3551 (published AOT 2026-09-25, `44bb3d2e`); X5 and X6 were checked live too, red→green 2026-09-25, each on its own row.
**Rule (maintainer, 2026-09-24):** fix every tier, MED → LOW → INFO, one row per commit, red before green where
testable. After each group of fixes, one skeptic reviews that group's commits. No Review 8 round.

> 📦 **Archived 2026-10-28:** 38 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[R7-A-01]`, `[R7-B-02]`, `[R7-B-04]`, `[R7-C-01]`, `[R7-C-03]`, `[R7-C-02]`, `[R7-C-04]`, `[R7-D-01]`, `[R7-D-03]`, `[R7-D-04]`, `[R7-D-06]`, `[R7-D-08]` and 26 more. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[R7-B-01]`, `[R7-D-02]`. Grep the tag; tags resolve across files.

| id | sev | status | what | where |
|---|---|---|---|---|

#### ⛔ REFUTED — do not re-raise (review 7)
- **R7-A-02** "`IsCompactSetLayout` gates on the version label, which is under-detected on stripped 5.7 titles": a stock
  5.7+ title is raised to 507 at init by the reordered FUObjectItem (Frieren.cpp:466-476) and to 508 by the FFieldClass
  marker, before any class walk can meet a Set/Map.
- **Narrowed away**:
  - **R7-D-04:** the Property Search Freeze tooltip sits on a disabled button, and Avalonia does not show tips on
    disabled controls; the Teleport ExportTrainer line is gated by `CanExportTrainer`.
  - **R7-C-01:** the CE Disable→Enable route cannot land an invoke during init; the enable block polls paint-only.
  - **R7-D-07:** the slider's setter re-walks, so the premise "changing the slider does not re-walk" is false.

## 🔎 Vendor audit #9 — RE-UE4SS / UEPseudo / Dumper-7 / zydis deltas + the UE 5.9 branch `[VENDOR-AUDIT9-2026-11-05]`

Full detail, both-side citations and fix shapes: [audit-2026-11-05-vendor-delta9.md](audit-2026-11-05-vendor-delta9.md). **No upstream commit forces code on us, and nothing we
support today decodes wrong.** Reading how upstream handles the same types exposed three **pre-existing** gaps
(VND9-01..03; VND9-04 is their low tail). UE 5.9 is unreleased; stock 5.9 moves nothing we read, and VND9-05 is the
bookkeeping a 5.9 title would need. Everything is read from source; none is measured on a running game. Fix-pass rules
apply: one row per commit, red before green where testable.

> 📦 **Archived 2026-11-20:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[VND9-DOC]`, `[SYNCTOOLS-FALSE-FETCH-FAILED]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[VND9-03]`, `[VND9-05]`. Grep the tag; tags resolve across files.

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND9-01]` | ✅ **FIXED + LIVE-VERIFIED, build 3687** (was FIX) | M | ✅ red `4c735736`; green `e70e538e`. **Live, build 3687** (`vnd9_live.py`): the probe logs `SubPathString StrProperty at +0x10` on DumperTest Shipping 5.4 and `SubPathString Utf8StrProperty at +0x10` on DumperTest56 and DumperTest58 Shipping -- the 5.6 switch, measured; Soft_Mesh still reads `/Engine/BasicShapes/Cube.Cube`; a synthetic sub-path (its header pointed at `Str_Even2_OneNull`, restored by mutate_guard) reads `/Engine/BasicShapes/Cube.Cube:統一`. Still owed: a REAL soft reference to an actor on 5.6+ (no fixture field holds one; census Table B). `ProbeSoftPathShape` walks on past the first field and latches `SubPathString`'s width from its reflected type (`StrProperty` 2, `Utf8StrProperty` / `AnsiStrProperty` 1) and its offset (`DynOff::SOFTPATH_SUBPATH_OFFSET` / `_WIDTH`); `ReadSoftObjectPath` appends `:` + the sub-path. Unmeasured: the FString rule in UProperty mode or below 5.6, nothing on 5.6+ (`SoftPathSubPathWidthFor`). dll_core_test 1470 checks, 0 failures (red: 4); dll_helpers_test 3746, 0. **Live check owed:** DumperTest58 (5.8, FUtf8String) shows a soft reference to an actor as `…:PersistentLevel.<actor>` and its log says `SubPathString Utf8StrProperty`; one ≤ 5.5 fixture shows the same through an FString. Was: A live soft pointer drops its sub-path: a soft reference to a level actor reads as the map's path (`ReadSoftObjectPath` returns the asset path only; the snapshot fix `[LIVEFUNCS-STEP2 B7]` covered only the snapshot). All versions. ⚠ `SubPathString` is **FUtf8String from UE 5.6** (FString before): take the width from the reflected type name, never `ReadFString` on 5.6+. | `Ubel.cpp`, `Grimoire.h` |
| `[VND9-02]` | ✅ **FIXED, build 3687** (was FIX); CE check owed | S | ✅ red `84d07e76`; green `7aeb186e`; shipped in build 3687. Both types are `{ vt = vtPointer, size = 8 }` beside `StrProperty`; dissect_test.lua 437 checks, 0 failures (red: 6). Ships with the next UI build (the script is an embedded resource); live check owed: a CE Structure Dissect on a UE 5.5+ class with a narrow string field, or on 5.6+ an inline `FSoftObjectPath`. Was: `ue5_dissect.lua`'s `TYPE_MAP` has no `Utf8StrProperty` / `AnsiStrProperty` (UE 5.5+): CE's Structure Dissect shows the Data pointer's low 4 bytes as a decimal dword. Add both as `vtPointer`, 8 bytes, with a `dissect_test.lua` case. | `scripts/ue5_dissect.lua` |
| `[VND9-04]` | ✅ **FIXED, build 3688** (was FIX-low); FString half checked live | S–M | ✅ **Live, build 3688** (`vnd9_live.py` P5 / P6, DumperTest Shipping 5.4): `Arr_StrRows[0]` reads `Text = RowStrAlpha` (it said `(str)`; `Note`, the FText control, reads `RowNoteAlpha`); an FString value search finds `Str_Even2_OneNull` (統一), `Arr_Str[1]` and `Arr_StrRows[0].Text` and a next scan keeps each -- the four rerouted readers, no regression. The narrow arm is unit-tested only: no fixture holds a UE 5.5 narrow string (census Table B). Three red/green pairs. (1) red `88ba8656`, green `607d94a7`: one reader, `Ubel::ReadStringPropertyAt`, at `Ubel::StringPropertyWidth`'s width; a TOptional of a narrow string is decoded like a `TOptional<FString>` (it was refused); a struct array's string member shows its text, where an FString said `(str)`; `ReadStringResults` and the SubPathString probe use the same width. (2) red `f05f9d45`, green `8dcd1007`: an FString value scan takes the narrow types and every reader of a match decodes at the property's width (direct field, container element, struct-array leaf, next scan); V1c gates their intrusive optionals on FString's sentinel; Scharf and Genau align them at 8. (3) red `c27a81cf`, green: the commit that marks this row -- Property Search suggests both types. dll_core_test 1487, 0; dll_helpers_test 3754, 0; C# 7443, 0. **Live check owed** (no fixture holds a narrow string): DumperTest's `Arr_StrRows` element shows `Text = RowStrAlpha`, not `(str)`, and an FString value search still finds a direct field, an array element and a struct-array member and keeps them on a next scan. Was: The other UE 5.5+ narrow-string gaps: struct-array sub-field preview (hex), `TOptional<FUtf8String/FAnsiString>` (refused), value search (`kFString` is Str only). ⚠ Each needs its decoder switched too, or the fix misdecodes (the audit lists the sites). | `Ubel.cpp`, `Ubel.h`, `Aura.cpp` |
| `[VND9-06]` | — | — | zydis +13: **HOLD** (new ISA extensions only; Denken reads none of the changed fields). minhook: **HOLD** unchanged. patternsleuth: nothing after `8bcbd43`, no Himmel re-scan. Dumper-7: nothing to take. `origin/5.8` past 5.8.4: nothing. | `vendor/` |

## 🔎 Vendor audit #8 — UE 5.8.4 + RE-UE4SS / UEPseudo / Dumper-7 deltas `[VENDOR-UE584-2026-10-26]`

Full detail, both-side citations and fix shapes: [audit-2026-10-26-vendor-ue584.md](audit-2026-10-26-vendor-ue584.md).
**UE 5.8.4 itself needs nothing**, and no upstream change forces code on us (UEPseudo's 5.3+ `TSoftObjectPtr`
fix is what `Ubel` already does). Every row below is **pre-existing**, exposed by reading how upstream handles the
same types. All are read from source: none is measured on a running game yet. Fix-pass rules apply: one row per
commit, red before green where testable.

> 📦 **Archived 2026-10-28:** 7 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[VND584-01]`, `[VND584-03]`, `[VND584-04]`, `[VND584-06]`, `[VND584-07]`, `[VND584-DOC]`, `[GWT-BRANCH]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[VND584-02]`, `[VND584-08]`. Grep the tag; tags resolve across files.

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND584-05]` | ✅ **FIXED + LIVE-VERIFIED** (was latent) | S | **FIXED in build 3651** (red `9c9514f4` / green `6932472f`): `Stark::NarrowedFlagTestsFunctionFlags` pairs clang's byte tests (FUNC_Native imm8 0x04 at FunctionFlags+1, 0x400000 imm8 0x40 at +2, same offset), run as a SECOND pass only when the dword pass finds nothing, so no binary answered today can change. **Corpus sweep** (`tools/verify/pe_pattern_regression.py`, 37 binaries: the 22-game backup plus every DumperTest config): 36 same, 1 FIXED -- Avowed, none -> `0x268`. **Live 2026-10-27, Avowed, build 3651 (dxgi proxy refreshed):** `DetectProcessEvent (pattern, byte tests): match at vtable+0x268 (FunctionFlags +0xB0)` where every earlier run logged `(fallback) ... primary=0x268`; hook installed, 206 ProcessEvent calls in 10 s. **Corpus question (2026-10-27): nothing to add.** `tools/verify/linker_survey.py` over the corpus and both Steam libraries (114 large exes): Avowed is the one lld (clang) UE build on this PC, and the corpus holds it already; the seven other UE exes with no Rich header carry an MSVC mark (a toolset linker minor, or VC_FEATURE / POGO debug entries). A clang-built DumperTest would need LLVM's clang-cl, which this PC does not have; installing it is the maintainer's call. | `Stark.h`, `Frieren.cpp` |
| `[VND584-09]` | — | — | minhook: **HOLD** unchanged (upstream has nothing after `8af6b4a`); audit #7's triggers stand. `sync_tools.ps1` fixed in `19953711` (it never fetched RE-UE4SS's submodules). | `vendor/minhook` |

✅ `[CT-DELEGATE-PARAM-PAD]` **FIXED + LIVE-VERIFIED 2026-10-27** (red `71c3dfa5` / green `e467f16d`, rig `2e20ba80`;
build 3655). Found the same day while placing the dissect's delegate row. Call Trace's parameter decoder
(`Ubel.cpp` `DecodeSnapElement`) read a `DelegateProperty`'s weak pair at +0 / +4 and applied
`DelegatePadFromElementSize` to the FName only, so on a UE 5.3+ checked build the pair came from the access detector.
It now reads the pair at the pad too. An ElementSize that is neither shape is not read: the value says
`(delegate — unexpected ElementSize N, not read)` and gives the copy's bytes, marked hex, and no pair is resolved, as the
walk refuses the same size. dll_core_test CT-DELEGATE-PARAM-PAD (red: 5 -- ElementSize 24, 24 behind a detector that
looks like a live pair, 28 with a 12-byte FName, and 20, which was read as a pair (two checks); the 16 control held).
dll_core_test 1335 checks, dll_helpers_test 3626, 36 gates, 0 failed; the `UE5Dumper` target builds. **Live, DumperTest
5.4** (`tools/verify/ct_delegate_param_live.py`): a DIRECT invoke of `InvokeGate_TakeDelegate` on the actor is traced,
because `AActor::ProcessEvent`'s Super call is the hooked entry; its `Callback` is the actor's own `Del_Unicast`. The
witnesses are the walk's text, the slot's own bytes and the fixture's `InvokeGate_LastDelegateBound`. **Development**
(ElementSize 24, `delegate_pad` 8): dist 3654 (`422142ff`) decoded `(stale)::D4b_OnPingProbe` (exact), while the slot
held the actor's pair `85620000 F0050000` at +8 behind the detector's 0 and the engine reported a bound delegate. The
fixed DLL (`9476150f`, built by `build_dll.py`, so it still reports 3654) decoded `DumperTestActor_0::D4b_OnPingProbe`
(now), 10/10 checks. **Shipping** (ElementSize 16, pad 0), fixed DLL: the same text, 10/10. Evidence:
`out/ct_delegate_param/` (`dev-red-3654`, `dev-green`, `shipping-green`). Notes draft for the release that carries it
(`## Fixed`): "On a Development or Debug build of a UE 5.3+ game, Call Trace names the object a delegate parameter is
bound to, instead of showing it as stale."

✅ `[CT-MULTICAST-PARAM-PAD]` **FIXED + LIVE-VERIFIED 2026-10-27** (red `4e074d71` / green `26c26f4b`; fixture `3c6faa2e`,
rig `deb841ab`, package identity `921dd405`; build 3655). Found while fixing `[CT-DELEGATE-PARAM-PAD]`. The same decoder read a
`MulticastInlineDelegateProperty`'s invocation-list header at +0 / +8 whatever its ElementSize, so on a UE 5.3+
checked build (ElementSize 24) it showed the detector as Data and Data's low half as Num: the fingerprint `Grimoire.h`'s
`kDelegateDetectorPad` block describes. It now reads the header at `DelegatePadFromElementSize(ElementSize, 16)`. A size
that is neither shape is not read: `(multicast — unexpected ElementSize N, not read)` and the copy's bytes, marked hex,
the walk's own wording. Reached by a native UFunction taking a multicast by value (UHT 5.4 only drops Blueprint
support for it: `UhtMulticastDelegateProperty` clears `IsParameterSupportedByBlueprint` and emits the thunk argument)
and by a struct parameter's multicast member. dll_core_test CT-MULTICAST-PARAM-PAD (red: 3, `Num=30576 (Data 0x0)` for
ElementSize 24, the same in a struct member, and 20 read as a header; the 16 control held). dll_core_test 1340 checks,
dll_helpers_test 3626, 36 gates, 0 failed; the `UE5Dumper` target builds. **The fixture:** DumperTest had a bound
`Multicast_Inline` but no UFunction taking a multicast, so it gained a native
`UFUNCTION() int32 InvokeGate_TakeMulticast(FDumperTestPingSignature Handlers)` with `InvokeGate_MulticastCalls` /
`InvokeGate_LastMulticastBound` (`IsBound()`), mirroring `InvokeGate_TakeDelegate`. Development, Shipping and DebugGame
were repackaged with `repackage.py --sync-mirror` (DebugGame too, so the identity record keeps no stale config; every
pe_hash changed). **Live, DumperTest 5.4** (`ct_delegate_param_live.py --case multicast`: a direct invoke with the actor's
own `Multicast_Inline` as `Handlers`; witnesses: the walk's count and Data, memory at the field + `delegate_pad`, the
slot's bytes, `InvokeGate_LastMulticastBound`). **Development** (ElementSize 24, `delegate_pad` 8): the DLL with only
the delegate fix (`9476150f`) decoded `Num=1627291968 (Data 0x0)`, Num being Data's low half (`0x60FE8140` of
`0x24B60FE8140`) and Data the detector, while the slot held `Num 1` at +16 and the engine reported a bound multicast. The
fixed DLL (`aec17750`, built by `build_dll.py`, so it still reports 3654) decoded `Num=1 (Data 0x1D485CD8740)`, equal to
the walk, 10/10. **Shipping** (ElementSize 16, pad 0), fixed DLL: `Num=1 (Data 0x17422BA6480)`, 10/10. The delegate case
re-run on the new packages: 10/10 on both. Evidence: `out/ct_delegate_param/` (`dev-mc-red`, `dev-mc-green`,
`shipping-mc-green`, and the delegate runs). Notes draft (`## Fixed`): "On a Development or Debug build of a UE 5.3+
game, Call Trace shows a multicast delegate parameter's real handler count, instead of a number read from the bytes in
front of it."

🔎 **Review of the 21 commits above** (2026-10-27, `wf_2c0c898c-c5d`): three independent lenses -- the DLL decoder,
the dissect script against CE's source, the rig / fixture / docs -- and each lens's findings put to a refuter. No HIGH
or MED survived; every LOW and INFO is closed below or in its own commit: the rig exited 1 on set-up failures
(`594ddc31`); `getTypeInfo`'s delegate width reached no row while its comments said it placed one, and the
DisplayMethod note said "verbatim" where CE also takes the ordinal (`d806c06a`); `[CT-UE4-MULTICAST-SPELLING]`;
`[DELEGATE-PAD-ALIGN]`.

✅ `[CT-UE4-MULTICAST-SPELLING]` **FIXED 2026-10-27** (red `9dcaf143` / green `e239d721`, build 3655). Call Trace's
decoder matched `MulticastInlineDelegateProperty` only, so on a UE 4.18-4.22 title, whose class is
`UMulticastDelegateProperty`, a multicast parameter or struct member fell to raw hex; the walk and `ue5_dissect.lua`
already took both spellings. No build before UE 5.3 has the detector, so the header is read at +0. dll_core_test 1341
checks, 0 failures. Not checked live.

✅ `[DELEGATE-PAD-ALIGN]` **FIXED + LIVE-VERIFIED 2026-10-27** (LOW, failed safe; found by the review above as
CT-PAD-CPN-ALIGN / DIS-1 / F2 / DIS-2). The delegate pad rule took a checked build's padded size as `base + 8`. The detector is a
`std::atomic<uint64>` (`MTAccessDetector.h`), so a padded delegate is 8-aligned and its size rounds UP: a standalone
FScriptDelegate with a 12-byte (case-preserving) FName is 8 + 8 + 12 -> **32**, not 28 -- the refuter read 0x20 for
`TScriptDelegate<FNotThreadSafeDelegateMode>` from the UE 5.4 editor's `UnrealEditor-CoreUObject.pdb` (FName 0xC, the
never-padded list element 0x14, a checked multicast 0x18) -- and with a 4-byte FName (UE_FNAME_OUTLINE_NUMBER) 8 + 8 + 4
-> 24. With an 8-byte FName, and for every multicast, base + 8 is already a multiple of 8, which is why every live
check passed. Before the fix, on a case-preserving checked host (the UE 5.4 editor running DumperTest `-game`,
working-lessons §4.3h) the walk, Call Trace and the exports refused a delegate as "unexpected ElementSize 32", an array
of them was refused, Find Refs scanned such an array at the unpadded stride, and the dissect row stayed on the detector;
while 28, a size no build has, was accepted, and tests pinned it. A 4-byte-FName build split the two sides: the
dissect labelled a Shipping 12 "payload start unknown" and placed a checked 24, which the DLL refused. **Fix:**
`DynOff::DelegatePaddedSize` rounds base + 8 up to 8 and `DelegatePadFromElementSize` accepts only that; the array
readers and Find Refs step by the engine's ElementSize once it is recognised, never base + pad (28 against 32 drifts
every index >= 1). DLL red `191461d4` / green `ac8f5264` (dll_helpers_test 4, dll_core_test 7; a mutant restoring
base + pad turns element [1]'s check red); dissect red `756b1dbc` / green `91bd17a7` (5; Lua 5.3 and 5.4); the rig
mirrors `07afc413`. **Live, the UE 5.4 editor running DumperTest `-game`** (12-byte FName, DO_CHECK; 39,328
objects): `Del_Unicast`'s 32 bytes in memory are the detector's 0, the actor's pair, a 12-byte FName and 4 bytes of
tail padding -- the PDB's 0x20 in the flesh. **Build 3655** (dist, before the fix): `Del_Unicast` "(delegate —
unexpected ElementSize 32, not read)", `Arr_Delegates` "(delegate array — unexpected FScriptDelegate element size 32,
not read)". **The fixed DLL** (`a79d9f37`, built by `build_dll.py`, so it reports 3655): `Del_Unicast` ElementSize 32,
`delegate_pad` 8, `DumperTestActor_0::D4b_OnPingProbe`; `Arr_Delegates` element size 32, per-element pad 8, element
[0] unbound and element [1] `DumperTestActor_0::D4b_OnPingProbe` -- the element a base + pad stride reads 4 bytes
early. The multicast (24, its list elements 20) reads the same on both. Evidence: `out/va9/cpn_probe_cpn-red-3655.json`,
`out/va9/cpn_probe_cpn-green.json`. **Not run live here:** Call Trace -- the DLL took ProcessEvent's slot from the
version table, which an editor build does not share (the register's PDB-oracle note: editor-only virtuals come before
it), so the validator turned the hook off and
`ct_delegate_param_live.py` exits 2 before any call is traced; the decoder shares `DelegatePadFromElementSize` and its
32-byte arm is unit-tested. The dissect consumes the ElementSize measured above; its placement is unit-tested.
**Second review** (2026-10-27, `wf_590d9a97-4a4`: the fix range, two lenses, each put to a refuter) found older
gaps of the same family, all closed in build 3656: **Find Refs** (MED) took a standalone DelegateProperty's weak pair
and an inline multicast's TArray header at the FIELD offset, so on any UE 5.3+ checked build it read the detector
and silently dropped those bindings -- red `f849e243` / green `c5aeea81` (`payloadOffset` / `headerOffset`; a
reference still reports the field's offset), and its delegate-array stride got the test it lacked (a base + pad
mutant goes red); **Scharf** answered alignment 4 for a checked delegate (8-aligned: a TMap<int32, FMyDelegate>
value sits at +8) and 0 for every inline multicast (its search string was UE4's spelling) -- red `d4df1927` /
green `28b7c656`; comments that gave delegate sizes as 16 / 24 or "8 bytes larger", and a pad test that read its
base from global FName state (`fcca7cb6`); `ct_delegate_param_live.py` let a later stop hide a failed starred check
(`b9e47ef3`); and the delegate rigs guessed the FName width from `case_preserving`, so `get_offsets` now carries
`fname_size` and SW6 pokes 28, a size no build has (`85178079`). **Live, DumperTest 5.4 Development**
(`tools/verify/findrefs_delegate_pad_live.py`: every fixture delegate is bound to its own actor, which Find Refs
suppresses, so the rig lends the actor's bindings to the class default object for one call and restores them): build
3655 found only the control (`Arr_Delegates`) of 25,264 objects scanned, missing `Del_Unicast` and `Multicast_Inline`
(2/4); build 3656 (dist, AOT) found all three, 4/4, the CDO's bytes restored. On the same host with 3656:
`ct_delegate_param_live.py` delegate and multicast 10/10 each, `d4b_delegate_pad.py` PASS, `get_offsets`
`fname_size` 8. **DumperTest 5.4 DebugGame, 3656** (the other checked config, ElementSize 24 / `delegate_pad` 8):
`ct_delegate_param_live.py` delegate and multicast 10/10 each, `findrefs_delegate_pad_live.py` 4/4. The 32-byte
case-preserving shape exists only in an editor build, where Call Trace cannot run yet (`DetectProcessEvent
(fallback): pattern scan missed` on the 5.4 editor, then the version table's slot, which an editor build does not
share). Notes draft (`## Fixed`): "On a Development or Debug build of a UE 5.3+ game, Find References lists
objects bound to a delegate field, which it used to miss."

🔧 **The 2026-10-27 fix batch** `[FIXPASS-2026-10-27]` (the maintainer: fix every open LOW / INFO, in the recommended order): `[FABRICATE-DEFAULT-UNSEEDED]`,
`[DEBUGCAM-QUEUED-OFF-NOESCALATE]` (c), `[SNAPDIFF-SHADOWED-PROP]`, `[STEALTH-RESET-STALE-HELD]`, `[WALK-NULLCLASS-SILENT]`,
`[METHODE-STALE-LOGPATH]`, `[WALK-REFRESH-SCALAR-SHRINK]`, `[LW-DISCONNECT-STALE-STATUS]`, `[INV-TOOLTIP-CLIPBOARD]` (b),
`[PIVOT-ARRAY-LOADID]`, `[QUOTA-NONPRESET-LOWER]`, `[L64-TOOLBAR-FIXED-SLOT]`, `[QUERYPTR-LOG-ABSENT-LABEL]`,
`[AOBM-SEND-PREFLIGHT]`, `[CE-CLEARALL-3DIALOGS]` -- each red then green, closed in its own row. Leads the fixes left, each
LOW and open:
> 📦 **Archived 2026-12-29:** 5 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[LW-EMPTIED-CONTAINER-REFRESH]`, `[CLASSSTRUCT-DISCONNECT-ERROR]`, `[INV-TOOLTIP-DISABLED]`, `[TOOLBAR-OTHER-MOVERS]`, `[COORDPICK-OVERSIZE-REASON]`. Grep the tag; tags resolve across files.


🔎 **Review of the batch** (2026-10-27, `wf_c716aff9-63a`: three lenses, each finding put to a refuter): no HIGH; two
MEDs lowered to LOW by their refuters; every confirmed finding fixed red then green, with the five leads above:
Live Walker -- a container Refresh whose parent is gone says so and drops the rows (`c19ac52c` / `14e9e429`), an array
view takes its total from the read's live count (`adba0f02` / `d1272917`), a disconnect-cancelled export is not a user
cancel (`556fbb20` / `855c0829`), the fill_gaps skip log names its verdict (`be295bd0` / `7d04a464`), comments
(`15fbf21e`); Class Pivot -- a source / snapshot switch supersedes the array-field load (`448370c5` / `495fc7cf`), a
shadowed name's two copies are told apart (`7c2e88a8` / `b0fe95af`); the toolbar fits at 800 DIP (above); the injection
dialogs name CE's AVX2 log folder (`e344ebb4` / `3f77727f`); Stealth Reset with no meter known claims nothing
(`36d79dad` / `39a61460`); the invoke helper's Debug Camera example keeps a queued OFF's record ticked (`763188cf` /
`8ea53986`); a queued OFF's badge reads ON (`4c3aa4f2` / `f27687fe`); the coordinate-library spec records the size cap
(`00e1f90a`). Leads these left, each LOW and open:
> 📦 **Archived 2026-12-29:** 7 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[CSX-PUSH-DISCONNECT-LOG]`, `[LW-SYNTH-EMPTIED-BACK]`, `[CLASSSTRUCT-DISCONNECT-LOADING]`, `[TOOLBAR-CONNECT-WIDTH]`, `[PIVOT-HANDOFF-SHADOWED]`, `[COORDPICK-TIMEDOUT-TEXT]`, `[DBGCAM-QUEUEDON-UNDO-TEXT]`. Grep the tag; tags resolve across files.


🔧 **Batch 3** (2026-10-27): the leads above, `[CLIPBOARD-ROUND3-TAIL]` (red `78ef73aa` / green `00adb131`: eleven convenience copies claim "Copied" only
when the clipboard took it; the rest make no claim, by design), `[UE4-ASSETPTR-EXPORTS]` (closed in its row) and
`[VND584-04]`'s list half (core red `e1fd4e08` / green `c4ea4cfe`, UI red `820ea9fc` / green `3c1db3cb`: walk_functions'
`include_interfaces` lists what a class gets only through an interface, and Live Walker's Functions list shows it as
"DoFoo  (via FooInterface)"; dumps and exports keep the class's own functions). Leads these left, each LOW and open:
> 📦 **Archived 2026-12-29:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[TRAINER-PUSH-TIMEDOUT-TEXT]`, `[DISCOVER-SHADOWED-POOL]`, `[DBGCAM-OFF-OVER-QUEUED-ON]`. Grep the tag; tags resolve across files.


🔍 **Review of the five leads' fixes** `[LEADS-REVIEW-2026-10-27]` (workflow `wf_7ef3848e-f32`, range `92ed8aa8..9c7a17e8`,
two lenses then one adversarial verifier per lens): 13 findings, none refuted, none above LOW; all fixed on 2026-10-27:
- Debug Camera (DLL red `4bceabca` / green `daff8235`, consumers red `a26a2306` / green `69dfc25b`, doc/test `37928fc4`):
  `DBGCAM-OFF-OVER-QUEUED-ON-TEXTS-DESCRIBE-A-QUEUED-OFF` (+ its twin `DBGCAM-QUEUED-OFF-TEXTS-ASSUME-AN-OFF-WAS-SENT`) --
  a Set refused over an opposite queued toggle now answers -6 ("not sent"), which both cards, the generated CE script
  and the helper's sample say as such; `DBGCAM-SETLOCK-PUSHES-CE-UNTICK-PAST-DEADLINE` -- the lock no longer spans the
  invoke wait, a toggle being dispatched counts as queued; `DBGCAM-UE58-QUEUED-OFF-STALE-READ` -- both directions are
  tracked; `DBGCAM-PIN-MISSES-QUEUED-WIRING` -- the pin sees the slot handed over and filled;
  `QUEUEDINV-DOC-AND-LABEL-OVERSTATE` -- Shutdown's -7 counts as completed, and the test can see the record clear.
- Discover: `DISCOVER-LABEL-ONLY-WHEN-BOTH-COPIES-MOVED` (red `1af9b4a2` / green `b39d8f08`: the Strict path asks the
  snapshot which names are shadowed) and `DISCOVER-TIEBREAK-UNPINNED` (`e3814e9f`, a mutant fails).
- `PARAMBUF-ASSET-NO-HELPER-TOKEN-COMMENT` (`2cff0272`); L83 plan -- `L83-STATUS-SAYS-STEPS-6-9-FAIL`,
  `L83-TRAP-STALE-AFTER-DBGCAM-FIX` / `L83-TRAP-BOTH-DRAIN-STALE`, `L83-STALE-LINE-REFS` (`a3b21c30`, with step 4b). Was (inferred from `UE5_SetDebugCamera`, not measured): Force OFF / an untick while an ON
  is still queued reads the camera OFF ("already OFF -- no-op"), reports a clean OFF, and the queued ON then turns it on.
> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[ASSETPTR-BAKED-TOKEN]`, `[L83-PLAN-QUEUED-STRINGS]`. Grep the tag; tags resolve across files.

- The live checks this batch owes, all on the AOT build: ✅ three done 2026-10-27 on **build 3657 (Native AOT, 58.4 MB),
  DumperTest 5.4 Shipping**, UI at 225 % scale `[BATCH3-LIVE-3657]`:
  - ✅ **Toolbar at 800 DIP** (client area set to 1800 px at DPI 216): one row, nothing clipped; Connect and Disconnect
    fill the same width, and "Address:" and the AOBMaker ⟳ sit at the same x disconnected and connected, at 800 DIP and
    maximised. The connected-only Export menu appears AFTER the ⟳, so it moves only Tools.
  - ✅ **Live Walker's interface functions**: DumperTestIfaceActor lists `Vnd584_IfaceMagic  (via DumperTestIface)`;
    the filter finds it by "DumperTestIface" (a term only the interface holds) and by "Magic DumperTestIface", and
    "NoSuchIface" shows 0. The Name sort works trimmed: DumperTestActor's 40 functions go A9_ / AD4_ / D4_ first
    ascending and Vnd584_EchoWeakRef first descending.
  - ✅ **Class Pivot's shadowed names**: on a fresh snapshot (2,934 objects, 111,915 fields, Game objects only
    unticked, then restored) MovieSceneCinematicShotSection lists `PrerollTime@+0xC4` and `PrerollTime@+0x128`; Live
    Walker's "Pivot this property..." on the +0x128 row ticks that copy and leaves +0xC4 unticked.
  - ✅ **The asset-pointer exports, on Extinction (UE 4.15, 200,569 objects, version.dll proxy refreshed to 3657),
    CE 7.7**, BC_BlinkGameInstance_C's `PreGameWorld` (+0x100, unloaded): **CE XML** pasted into CE is a group of
    `WeakPtr` (8 Bytes hex, `00000000FFFFFFFF`: index -1, serial 0) and `AssetPath`, which CE resolves through the
    FString's data pointer to `/Game/Maps/PreGame/PreGameMap.PreGameMap`; the **CT's Structure Dissect**
    (`dist\ue5_dissect.lua` through `ce_lua_eval.py`) builds it as one 8-byte `vtQword` in `dtHexadecimal` reading
    `FFFFFFFF` (it used to be a 0x20-byte decimal dword block); **Push to CE Structure Dissect** (CSX, 581 structures)
    gives the same 8-byte hex element. Controls kept their types (LocalPlayers a pointer, GameType a decimal byte).
    ⬜ **Not tested live:** any TArray<TAssetPtr> export (CE XML's element path leaves, CSX's elements and the label
    of a LOADED one), nor a map, set or struct member of one -- `ZonesToUse` is on
    `BlinkMapGenerator` (+0x3A0), which has no instance at the main menu; it needs a run into a level. Unit-tested
    (`GenerateCsx_ArrayProperty_LoadedAssetPointerElement_IsLabelledWithItsObject`). Since 2026-10-28
    (`[LIVE-3659-2026-10-28]`): the struct member and an array element are live; a map, a set and a loaded label are not.

🔍 **Batch 3's review** `[BATCH3-FINAL-REVIEW-2026-10-27]` (workflow `wf_69ca757d-f90`, range `19a16423..dev`: batch 3
and `[VND584-04]`'s list half; lenses, then an adversarial verify per finding). ⚠ This block first called it a final
review of batches 1-3. It was not: its prompt's range starts at `19a16423`, and batch 2 (`b1b5c782..19a16423`) had no
review until `[BATCH2-REVIEW-2026-10-27]` below. 13 findings, 1 refuted (`ASSETPTR-USMAP-SLOT`: the USMAP slot is
documented in code and the vendored writers have no branch that returns another), 12 confirmed: 11 fixed on
2026-10-27, and F4 is a check owed rather than a defect. Finding ids, for the comments that cite them:
`ASSETPTR-CEXML-INNER-UNPINNED`, `ASSETPTR-DISSECT-LUA-UNMAPPED`, `ASSETPTR-CSX-ELEM-LABELS`,
`ASSETPTR-CEXML-SCALAR-NOPATH` (the single field and the DataTable row), `ASSETPTR-REFMATCH-COMMENT`,
`ASSETPTR-TODO-STALE-OPEN`, `COORDPICK-TIMEDOUT-COVERS-PIPEBREAK`, F1-F5:
- `[VND584-04]` F1 (LOW) walk_functions read `UClass::Interfaces` past the end of a struct view's UScriptStruct: red
  `bc838022` / green `a8d4b4db`. F2 + F3 (LOW) the Functions filter could not find the "(via X)" the Name column shows,
  and neither wiring hunk of the list half was pinned: red `232d69a0` / green `10398bab`. F4 (INFO) the DisplayName
  sort is binding-rooted; its AOT check is the one owed above.
- `[UE4-ASSETPTR-EXPORTS]` the CE XML inner-type arm had no test (`26dbe9fd`, a mutant without it fails); the dissect
  Lua had no Asset* row (red `71bbb4d3` / green `ea36a6af`); CSX labelled a loaded asset element "[i]" alone (red
  `dc5b7cd9` / green `e19404c6`); a single TAssetPtr exported no path (red `76603431` / green `bf70f623`, and the
  DataTable row loop red `59787f70` / green `3f3efc07`); `ReferenceMatch.FieldType`'s doc cited the wrong row
  (`c45e8415`); the "current programme" line still listed the row as open (this commit).
- `[COORDPICK-TIMEDOUT-TEXT]` (INFO) the no-reply line said "in time" although the bridge folds a broken pipe into
  TimedOut (red `96b1e947` / green `e7f76e6e`), and the "nothing was added" line said "mid-push" for a pipe that never
  opened (red `932eb6fc` / green `48886407`).
- `[TOOLBAR-CONNECT-WIDTH]` F5 (INFO) the fit note measured Segoe UI; the app renders Inter (`6d071f23`).

🔍 **Review of those fixes** `[FIXREVIEW-2026-10-27]` (workflow `wf_a293ab76-cff`, range `636ac9a4..9a930a01`, three
lenses then an adversarial verify per finding; 20 agents, over the "ask before 10" line because the verifiers scale with
the findings): 17 findings, 1 refuted (`DEVLOG-EVERY-EXPORT-OVERCLAIM`), 16 confirmed, none HIGH or MED:
- `ASSETPTR-CEXML-CONTAINER-NOPATH` (INFO) a map key or value, a set element and the struct-array preview still gave a
  TAssetPtr only its weak pair: red `8a3353b4` / green `81b342d9`.
- `VND584-GUARD-UNPINNED` (LOW) only the class-only predicate was tested, not its call: `f763621e` (WALKIFACEGUARD; a
  mutant without the clause lists `DoFoo` for a struct view).
- `COORDPICK-NOTREACHED-BUSY-HINT` (LOW) the not-reached line said "(CE closed?)" for a busy pipe and "could not be
  reached" for a reply that refused: red `302ac64c` / green `795c39ea`.
- Comments: `CEXML-ASSETPTR-NULL-PAIR` (`07136861`), `ASSETPTR-DISSECT-TEST-STALE-COMMENT` (`b0f7b942`),
  `COORDPICK-AXAML-COMMENT-STALE` (`c69b1b47`), `VND584-FILTER-COMMENT-STALE` (`ee13e0ce`),
  `TEST-COMMENT-UNRESOLVABLE-ID` (the ids above are now recorded here).
- Docs: `PROGRAMME-LINE-MISSES-1027-PASS` (`605cea6d`), `ASSETPTR-TARRAY-LIVE-UNDERSTATED` (`a3ab75ac`),
  `VND584-04-ROW-STALE` (`c37ca724`), and
  five in the 3657 dev-log entry -- `DEVLOG3657-OMITS-FABRICATE`, `DEVLOG-NOHEADER-WAS-SILENT`, `DEVLOG-F4-NOT-FIXED`,
  `DEVLOG-EACH-BATCH-REVIEWED`, `DEVLOG-CSX-WAS-HEX` -- corrected in build 3658's entry (`dc92c1ce`), since the
  dev-log is append-only.

🔍 **Batch 2's own review** `[BATCH2-REVIEW-2026-10-27]` (workflow `wf_0458321c-629`, range `b1b5c782..19a16423`, which
shipped in 3657 unreviewed; three lenses, then one adversarial verifier per lens): 7 findings, 1 refuted
(`PIVOT-ARRAY-LOADID-REFRESH-SWITCH`: the Refresh path skips the bump, but its probe showed the same state with and
without the race), 6 confirmed, all fixed on 2026-10-27:
- `LW-EMPTIED-STRUCT-ARRAY-REFRESH-ERRORS` (MED) and `LW-ARRAY-REFILLED-ZERO-SILENT` (LOW), one cause: the wire sends no
  elements for an empty array, so Refresh sent read_array_elements, which refuses a struct inner over 256 bytes (the
  old rows stayed under "elem_size too large") and answers for a count the walk did not see. Red `14d6066f` / green
  `1476d8d3`.
- `PIVOT-SCALAR-FIELDLOAD-SOURCE-SWITCH` (LOW) a source switch did not supersede the scalar field load: red `d54f8da8`
  / green `77b5fcac`.
- `SHADOWED-LABEL-UI-UNPINNED` (INFO) the Field column, the suggested key and the pre-tick skip were unpinned:
  `73460391` (three mutants, each red).
- `STEALTH-NOTHING-ADVICE-UNCONDITIONAL` (LOW) "Detect first" showed on a card that knew nothing is held, and
  Detect-then-Reset said "Released" for a job that never existed: red `dbaad9ed` / green `30a37f87`.
- `DBGCAM-DLL-QUEUED-TEXT-STALE` (LOW) the DLL's -5 texts, and the mailbox errorMsg a CE script shows, told a queued
  OFF not to be re-sent: red `f30f8121` / green `224ae02b`.
- Shipped in **build 3658** (AOT, 61,253,632 bytes) with `[FIXREVIEW-2026-10-27]`'s fixes. ✅ Checked live on build
  3659 on 2026-10-28 (`[LIVE-3659-2026-10-28]` below): the Stealth card, both Live Walker array cases, the DLL's queued
  texts and errorMsg. Not live-checkable: `PIVOT-SCALAR-FIELDLOAD-SOURCE-SWITCH` (a race), `SHADOWED-LABEL-UI-UNPINNED`
  (tests only).

🎮 **Live checks of builds 3658 and 3659** `[LIVE-3659-2026-10-28]`, all on **build 3659 (Native AOT, 61,331,968 bytes; DLL
`1.0.0.3659`)**. The recipes were derived by workflow `wf_f9fa919f-e87` (four areas, then a completeness critic) and
are not repeated here; each line says what ran and what it showed.
> 📦 **Archived 2026-12-29:** 12 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): STEALTH-NOTHING-ADVICE-UNCONDITIONAL (live 3659), LW-ARRAY-REFILLED-ZERO-SILENT (live 3659), LW-EMPTIED-STRUCT-ARRAY-REFRESH-ERRORS (live 3659), `[LW-CRUMB-UNDERSCORE]`, DISCOVER-SHADOWED-POOL + DISCOVER-LABEL-ONLY-WHEN-BOTH-COPIES-MOVED (live 3659), Discover Property column sort (live 3659), TRAINER-PUSH-TIMEDOUT-TEXT + COORDPICK-NOTREACHED-BUSY-HINT (live 3659), Debug Camera -5 / -6, L83 re-run (live 3659), `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]`, `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]`, Asset pointers on Extinction (live 3659), `[CEXML-DEFINITION-VIEW-AS-DATA]`. Grep the tag; tags resolve across files.


🔍 **Review of the four leads' fixes** `[LEADFIX-REVIEW-2026-10-28]` (workflow `wf_d4c344e9-f03`, the fixes of
`[CEXML-DEFINITION-VIEW-AS-DATA]`, `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]`, `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]`
and `[LW-CRUMB-UNDERSCORE]`): 15 findings, 1 refuted (`TODO-RECORD-UNCOMMITTED`); the other 14 -- 2 MED, 11 LOW,
1 INFO -- all fixed on 2026-10-28, one red/green pair each unless noted. Shipped in build 3660; not yet checked live.
- **MED** `DEFVIEW-FLAG-STALE` (red `1599ff8f` / green `d1d2e7c2`): Live Walker's container and DataTable-row views
  render without a walk, so Back from a definition into one kept the definition flag and refused every action on rows
  that DO have addresses. Each such view now clears it.
- **MED** `GODMODE-FAILED-TICK-LATCHES-WANT` (red `c7f04776` / green `ca2b53f0`): `Solitar::SetGodMode` stores the want
  before it applies and keeps re-asserting, so a tick answered negative is ARMED; unticking it without `[DISABLE]` left a
  live hold under an OFF row. The row stays ticked and says the hold is armed and that unticking cancels it.
- `MOVE-TIME-WRITEFAIL-LEAVES-ACTIVE` (red `0f1936ff` / green `67e5fbdd`): the same for Movement / Time's -10
  (`MR_ERR_WRITE` / `TR_ERR_WRITE`: the override is latched, the raw write failed, the worker retries);
  `Constants.OverrideHeldWriteFailedResult`, pinned against both headers.
- `SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE` (red `0d6c497f` / green `01df0178`): the contract check and the
  idle-mailbox wait bail before anything is sent, yet unticked the plain way. After a busy-mailbox bail `[DISABLE]`
  sent a real OFF once the mailbox went idle; after a contract-check bail its own check stopped it, so that half
  changes nothing visible. New mode `MailboxTimeout.UntickWithoutDisableAndReturn` for the seven stateful toggles; the timeout
  after the command store keeps the plain untick (the DLL may still apply the command).
- `FLY-SEETHRU-FAILED-ENABLE-KILLS-PENDING-RESTORE` (red `35b7c6ee` / green `86cd11c6`, Fly only): `Dunste::SetEnabled`
  stopped the deferred collision restore before the enable could fail; a refused enable now re-arms it
  (`RefusedEnable`). A source pin -- no C++ test target compiles Dunste.cpp; the UE5Dumper target builds. SeeThrough's
  two refusals cannot follow an enable that hid anything on the same build. The shipped path was the Teleport tab's
  Fly card and hotkey (pre-existing since B8); a CE tick only lost the wait once its untick stopped running
  `[DISABLE]`, whose OFF had re-armed it (the dev-log 3660 fact-check).
- Instance Finder: `IF-DEFVIEW-FIELDNAME-AS-ACTION` (red `85ac5817` / green `94b65ecf`) -- HEX / +CE refused as
  "⚠ World: nothing done", the row's name where the action belongs; `DEFVIEW-IF-COPYADDR-GUARD-BYPASS` (red `a194f69a` /
  green `890fc2a5`) -- with a definition's rows still shown during the next selection's walk, Addr copied `0x9020`, the
  new instance plus a type-layout offset; it now acts on the rows shown ([R7-S14]); `DEFVIEW-IF-STATUS-STICKY` (red
  `72ff5ab3` / green `6f3d59b2`) -- the definition notice outlived the definition's rows.
- Live Walker: `DEFVIEW-REFUSAL-LABELS` and **INFO** `DEFVIEW-REFUSAL-AA` (red `93cb3727` / green `def0d7dc`) -- the
  refusals name each button by the label it shows, pinned in `AobMakerWordingTests` (72); AA Script is no longer refused
  (it registers a symbol at the object's own address, as Instance Finder's does).
- Tests: `DEFVIEW-COPYCEFIELD-IF-HEX-UNTESTED` (with the two pairs above); `DEFVIEW-LEAN-MIRROR-STALE` (red `bcef4b36` /
  green `34edc365`: the lean mirror kept dropping `IsDefinition`, and the fixture now points at a definition);
  `DEFVIEW-PAYLOAD-AUDIT-STALE` (`c0eaa2f5`, `walk_payload_audit.py`); `LW-PIN-NARROW` (`c958e029`: the access-key pin
  covers every control, slot and binding spelling; it finds no new offender).

🎮 **Live checks of build 3660** `[LIVE-3660-2026-10-28]`, all on **build 3660 (Native AOT, 61,345,280 bytes; DLL
`1.0.0.3660`)**. Recipes: workflow `wf_511f7284-1a9` (four areas, then a completeness critic).
> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[CEXML-DEFINITION-VIEW-AS-DATA] (live 3660, UI)`. Grep the tag; tags resolve across files.

- ✅ `[LW-CRUMB-UNDERSCORE]`, same session, every place but one. **Breadcrumb**: `DumperTestGameMode_2147482507 >
  BP_ThirdPersonCharacter_C`; DumperTestActor_0 via Instances → Open in Live Walker, then Arr_Churn's `[]`:
  `DumperTestActor_0 > Arr_Churn [4 x IntProperty] >` (3659 measured "DumperTestActor0" / "ArrChurn"), the crumb equal
  to the header's name and to the DLL's walk-0.log `WalkInstance 'DumperTestActor_0' (DumperTestActor)`. **Class
  Pivot's hidden-class chip** (Snapshot source, filter `ThirdPerson`, right-click → Hide selected class from picker):
  `BP_ThirdPersonCharacter_C`, the per-game `snapshots.C361A341081CE000.denylist.json` holding `"pivot":
  ["BP_ThirdPersonCharacter_C"]` (view log `saved Pivot denylist (1 classes)`); a click on the chip's text removed it
  (`(0 classes)`). **Snapshot Diff's chip** (S1-before → S2-after, "18 changed · +0 added · −0 removed", noise row
  `ABP_Quinn_C` ticked, Apply & re-run): the chip `ABP_Quinn_C`, `"diff": ["ABP_Quinn_C"]`, and the re-run "17 changed"
  -- the entry denied exactly that class's one row; the chip click restored it. **SPC Query's chips** (class
  `ThirdPerson`, S1-before + S2-after, "340 match across 2 snapshots (In-session).", noise rows
  BP_ThirdPersonCharacter_C 248 / ThirdPersonMap_C 92): the chips `BP_ThirdPersonCharacter_C` and `ThirdPersonMap_C`,
  `"spc"` holding both, the re-run "No fields match the chain across 2 snapshots."; Clear all emptied it. **Class
  Pivot's Discover pick**: a snapshot captured with Label `S4_after` ("Captured 719 objects, 17,040 fields") reads
  `S4_after · 2026-10-28 12:57:33` in the picks and in the Diff's Old / New lists; a click on the pick's text ticks
  and unticks it ("3 snapshots selected." / "2 snapshots selected."). The snapshot is kept. ⬜ Proxy Deploy's drive
  boxes cannot be exercised here: no volume on this PC has an underscore in its label (C: Windows, D: Data, G: Google
  Drive, Y: DataExchange, Z: SteamBackup), and renaming one is not on.
> 📦 **Archived 2026-12-29:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[CEXML-DEFINITION-VIEW-AS-DATA] (live 3660, CE)`, DEFVIEW-FLAG-STALE (live 3660, DumperTest), IF-DEFVIEW-FIELDNAME-AS-ACTION (live 3660). Grep the tag; tags resolve across files.

- ✅ `DEFVIEW-IF-COPYADDR-GUARD-BYPASS`, the walk held in flight by suspending the game (`suspend.py`, whole process),
  same list: A = the class (definition rows, AIControllerClass o = 0x2A8), B = the pawn 0x1D8963B29B0. Suspended
  (13:26:16) and B picked: the grid keeps A's rows; Copy CE XML -> "The fields shown are not this selection's — copy
  again once they have loaded (if loading failed, re-select the instance)."; Addr -> "⚠ Addr: nothing done — this is a
  type definition …", the clipboard sentinel intact (3659 copied B + o, the finding's `0x9020` shape). The UI pipe log
  has B's `walk_instance` TX at 13:26:18.228, inside the hold, and its RX at 13:26:36.549, after the resume at
  13:26:35.304. After it landed, Addr copies `1D8963B2C58` = B + o. **Live-rows variant**: B's rows shown, suspended, A
  picked, Addr -> `1D8963B2C58`, the rows shown (the old code copied A + o, 0x1D893C9F828, a word of the class object).
  Rig trap: while a walk loads, a 2-px progress bar appears above the field grid and moves its rows down, so a click
  aimed from a screenshot taken before the selection can miss the button. Two attempts missed that way, and a control
  under the same suspension with no selection change copied at once. Zoom again after the selection, then click.
> 📦 **Archived 2026-12-29:** 21 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Definition-view scope control (live 3660), `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] (live 3660, trainer half)`, `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE] (live 3660, failed tick)`, SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE (live 3660, manufactured busy), GODMODE-FAILED-TICK-LATCHES-WANT (live 3660), `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE] wider scope (live 3660)`, `[DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE] measured case (live 3660)`, `[INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] (live 3660, helper sample)`, SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE (live 3660, real command), FLY-SEETHRU-FAILED-ENABLE-KILLS-PENDING-RESTORE (live 3660, emulated), Debug Camera on UE 5.8, control (live 3660), `[DBGCAM-58-REENABLE]` and 9 more. Grep the tag; tags resolve across files.

- ⛔ `UE4-ASSETPTR-EXPORTS`, **the label of a LOADED TArray<TAssetPtr> element** -- **not reproducible on Extinction**,
  by the recipe's own stop rule (no loaded source to alias). Every TAssetPtr census came back unresolved: there is no
  SoundNodeWavePlayer instance at the menu or in the Skirmish level (its CDO only -- the game's sound does not go
  through SoundCue nodes); in the level, all 32 LevelStreaming `WorldAsset` (+0x30), both BlinkMapSegment-derived
  `FixedOverride` (+0x3A8), BC_BlinkGameInstance's `PreGameWorld` (+0x100, `{-1,0}`) and the 60 map-generator
  elements above; at the menu, the 19 DT_LevelSelectData rows' `World` and `PreviewImage`. This game reaches its soft
  references by path and never through `Get()`, so nothing stores a weak pair (`tools/verify/ce/census_weak.lua`). Not
  tried: a FULLY synthetic source (a CE-allocated FAssetPtr whose weak pair is copied from a live object's GUObjectArray
  item) -- that tests the label path against a pair we wrote, not one the engine resolved. The control half ran
  naturally: 60 unloaded elements labelled `[i]` alone in the CSX push above. The 3657 → 3658 fix stays covered by its
  red/green test (`dc5b7cd9` / `e19404c6`).
- ⛔ `UE4-ASSETPTR-EXPORTS`, **a TMap / TSet of TAssetPtr**: **no fixture on this PC**, now measured on both UE ≤ 4.17
  titles. Extinction (4.15): zero, the 3659 census. **NEKOPALIVE (4.11)**: launched (appid 469990), DLL 3660
  injected into the inner `Package\Nekopara\Binaries\Win64\Nekopara.exe` (its `Logs\Nekopara\init-0.log` reads
  build 1.0.0.3660), `Connected — UE411 (25750 objects)`, Export → SDK Header → `out/nekopalive-3660_SDK.h` (2,176
  structs): 5 TAssetPtr fields, all on engine types (LevelStreaming, SoundNodeWavePlayer, PaperTileMap,
  PreviewAttachedObjectPair, PaperSpriteAtlasSlot); 6 TMaps, none with an asset key or value; 0 TSets (4.11 has no
  USetProperty). Coverage limit: the census ran at the game's own launcher menu -- its UMG buttons took no synthetic
  click or Enter, so no scene loaded; native types are all present there, a scene's Blueprint types are not.
- ⛔ **Not checked live on 3660, and why** (each stays covered by its red/green test in `[LEADFIX-REVIEW-2026-10-28]`):
  `MOVE-TIME-WRITEFAIL-LEAVES-ACTIVE` -- the -10 branch needs a held-override WRITE to fail, which no fixture can be
  made to do (the no-pawn Movement / Time failed ticks above ran instead); SeeThrough's and Keep Foreground's OWN
  failed ticks -- unreachable on DumperTest (SeeThrough's enable refuses only a missing hook or reflection and succeeds
  with no pawn; Keep Foreground's script fails only on a hook error), covered by `CeMailboxBailoutTests`; the
  contract-check half of `SHARED-IDLE-BUSY-BAIL-STILL-REENTERS-DISABLE` -- not discriminating live, since its
  [DISABLE] fails the same contract check and returns silently on 3659 and 3660 alike;
  `[LW-CRUMB-UNDERSCORE]`'s drive boxes -- no volume label on this PC has an underscore; `DEFVIEW-LEAN-MIRROR-STALE`,
  `DEFVIEW-PAYLOAD-AUDIT-STALE` and `LW-PIN-NARROW` -- test / tool changes with nothing to observe in a running game.
- ⚠ **The PC bug-checked at about 13:02:40**, 10-20 s after Cheat Engine started (CEPlugin.log `listening` at
  13:02:27) with DumperTest 5.4 Shipping (15 FPS) and the UI running; it was back at 13:03:02. **BugCheck 0x113
  VIDEO_DXGKRNL_FATAL_ERROR, (0x19, 0x1, 0x10DE, 0x2C18)**: the DirectX graphics kernel, on the NVIDIA GeForce RTX
  5090 Laptop GPU (VEN_10DE DEV_2C18, driver 32.0.16.2101 of 2026-10-19). Not ours by the evidence that can be read
  without elevation: the same signature hit this laptop on 2026-08-16 and 2026-10-09, plus a 0x10E with
  STATUS_DEVICE_REMOVED on 2026-08-20, across two NVIDIA drivers; CE's kernel driver was not loaded (every `Use dbk32 …`
  and `Use Kernel Debugger` 0); the DLL does no graphics work and DumperTest is injected without a proxy; no local-LLM
  model was resident (Ollama idle since 11:39). The GPU clients alive then were the game (15 FPS), the UI (Avalonia
  renders through ANGLE on D3D11) and CE; none of them can legitimately bug-check dxgkrnl from user mode. Three of the four fell in live game sessions, so GPU use is the common
  factor, not a feature of ours. The dump (`C:\Windows\Minidump\102826-13234-01.dmp`) needs an elevated read to name
  the faulting module and the current process -- working-lessons §3.6c. Every result above was committed before it;
  `dist\` hashes were unchanged after the reboot.

## 🔎 Vendor audit #7 — UE 5.8.3 + UEPseudo / patternsleuth read for the first time `[VENDOR-UE583-2026-09-24]`

Full detail, both-side citations and fix shapes: [audit-2026-09-24-vendor-ue583.md](audit-2026-09-24-vendor-ue583.md).
**UE 5.8.3 itself needs nothing** (layouts byte-identical; DumperTest58 repackaged with 5.8.3 and
`tools/verify/fixture_smoke.py` found 57/57 verdict lines and every AOB winner unchanged). Every row
below is **pre-existing**, exposed by upstream sources this repo had never read. Fix-pass rules apply:
one row per commit, red before green where testable. ⚠ Rows tagged UNVERIFIED lost their verifier to
the usage window — re-derive before acting.

> 📦 **Archived 2026-10-28:** 13 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[VND583-01]`, `[VND583-02]`, `[VND583-03]`, `[VND583-04]`, `[VND583-05]`, `[VND583-06]`, `[VND583-08]`, `[VND583-09]`, `[VND583-10]`, `[VND583-12]`, `[VND583-13]`, `[VND583-16]` and 1 more. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[VND583-14]`, `[VND583-DOC]`. Grep the tag; tags resolve across files.

| id | sev | effort | what | where |
|---|---|---|---|---|
| `[VND583-07]` | ✅ **FIXED** (was gap) | M | ✅ **FIXED 2026-09-24 — all three steps, each measured on a case-preserving host before any code changed.** **The host** (`d936681f`): `SymbolCallFollow` now follows up to four calls in the exported `FName::ToString`; the 5.4 editor's reaches NamePoolData through a resolver, so the EOSSDK pool (its own, not case-preserving) stopped winning -- `Name sanity: 10/10`, validated=YES. **Step 11** (`937c216c`): `DynOff::FNAME_NUMBER` comes from a vote in `DetectCasePreservingName` (which of NamePrivate +4 / +8 repeats the ComparisonIndex) and is read by `Ubel::ReadFName`, `GetName` and `DecodeFNameBytes`; `UE5_ResolveFName` returns the base name where its 8 bytes cannot carry the number; the both-Outers-valid tie-break checks +0x1C and +0x20. Live on the UE 4.27 editor running UE427_3rdPerson `-game` (Number at +8): red `d936681f` -- 3145 of 3145 names took the DisplayIndex as the number (`Object_246`; four distinct TextureThumbnailRenderer objects all `_291756`); green -- 3300 of 3300 right, 1051 of them with a Number (`TextureThumbnailRenderer_0` .. `_3`), and the log says `DisplayIndex at NamePrivate+4 on 199 object(s), +8 on 0 -> FName::Number at +8`. The 5.4 editor keeps +4 (display at +8 on 745 of 745). **Steps 1 + 7** (`c88ca562`): `sizeof(FName)` is the modal NameProperty ElementSize (`DynOff::PickFNameSize`: 4 / 8 standard, 8 / 12 case-preserving, at least 5 samples agreeing on 3/4); `SizeofFName()` prefers it; `ValidateArrayElemSize` stops overriding a plausible engine NameProperty size with the rule (a measured size still beats one disagreeing read, and a disagreement is a Warn). Engine values: 12 on 331 of 331 NameProperty fields (5.4 editor) and 239 of 239 (4.27 editor). Live: the 4.27 editor logs `DetectFNameSize: sizeof(FName) = 12, the ElementSize of 64 of 64`, TArray<FName> Tags / Layers stride 12, no disagreement Warn; DumperTest 5.4 Shipping logs `= 8, ... 64 of 64`, stride 8; `fixture_smoke shipping` with the new DLL against 3548 differs in 0 of 53 offset verdicts and 0 of 6 AOB winners. Tests (each red first): FNAMENUMBER, FNAMESIZE, CALLFOLLOW in `dll_core_test`; `Test_FNameNumberOffset`, `Test_FNameSizePick` in `dll_helpers_test`. Evidence: `out\vnd07\` (`ue427_red`, `ue427_green`, `ue427_size`, `dt54ship_size`, `smoke_ship_3548`, `smoke_ship_v4`). ⚠ Seen, not in scope: `find_instances` / `search_objects` render base names without the number on every build (they decode the ComparisonIndex alone), and on a case-preserving host `GetName` spells the ComparisonIndex where UE's `ToString` spells the DisplayIndex (they differ on 2 of 3300 objects on 4.27). ✅ **Both done:** the number since `[NAME-NUMBER-DROPPED-2026-12-23]`, and the spelling 2026-12-30, red then green: every name, a value, an enumerator and a Live Funcs row included, takes the DisplayIndex's text (`DynOff::FNameDisplayOffset`, `Serie::TextIndex`), and the ComparisonIndex's when that does not read or is another name. Tests: `dll_core_test` FNAMENUMBER, `ubel_walk_test` word.name.preserving. — The filing, kept: **FILED 2026-09-24** (this row is the filing): A9 steps 1 (measure `FNAME_SIZE` from NameProperty ElementSize), 7 (stop the NameProperty ElementSize override) and 11 (publish `FNAME_NUMBER` from the existing vote) stay unbuilt until a CPN host is MEASURED. The audit says: do not change code on upstream notes alone. ⭐ **A CPN host now exists on this machine, found 2026-09-24:** the UE 5.4 editor binary running the DumperTest project as a game (`UnrealEditor.exe "D:\Unreal Projects\DumperTest\DumperTest.uproject" -game -windowed`; WITH_EDITORONLY_DATA = WITH_CASE_PRESERVING_NAME = 1). Injected with `4068ef06`, it logs `DetectCasePreservingName: votes standard=0, CPN=20` / `CPN ACTIVE — UObject::Outer = +0x28`, the first CPN measurement this project has made. GObjects comes from the modular DLLs' symbol export, 39,310 objects. ⚠ But the host is not usable YET: GNames is taken by AOB (`GNAM_SAT425_3`, in a modular editor build), `Name sanity: 0/10 objects resolved`, and offset validation falls back to DEFAULTS (`reason=no-guid-or-vector-struct`). The next step is to make this host's name pool resolve. Then measure steps 1/7/11 on it, and on the 5.1 editor for 11's ≤5.0 order while that editor is still installed. Evidence: `out\vnd07\` (DLL logs). Was: 09-05 A9 (CPN bundle) steps 1/7/11 never built, never filed; no CPN title measured yet | `Ubel.cpp:1800`, `:1833-1849`, `:1878-1879` |
| `[VND583-11]` | ✅ **FIXED** (was latent) | S | **FIXED 2026-09-24**: `DynOff::PropertyFamilyFor(propOffsetOff, casePreservingName)` starts the subclass family at Offset_Internal **+0x34** under CPN. The reason: `FName RepNotifyFunc` follows Offset_Internal and is 12 bytes there, so the pointer run after it moves 8. RE-UE4SS 4.27: Offset_Internal 0x4C → FStructProperty::Struct 0x78, and 0x80 in the CasePreserving template. All three Genau sites pass `DynOff::bCasePreservingName`; the default argument stays non-CPN. Test: `Test_PropertyFamilyIsCoherent` +4 (red 2 fail → green). ✅ Live regression (DLL `77c14d06`, `fixture_smoke` on DumperTest 5.4 Shipping against `out\vnd09\shipping\`): 0 verdict lines differ, and `FStructProp::Struct = +0x70`. The CPN arm waits for a usable CPN host (VND583-07). Was: `PropertyFamilyFor` ignores CPN (+0x34, not +0x2C) | `Grimoire.h:621-622` + 3 Genau call sites |
| `[VND583-15]` | 📋 **FILED — no code, by the audit's instruction** (was latent) | — | **Done 2026-09-24**: the existing watch-item in `docs/technical-notes.md` (the far-future `UE_WITH_REMOTE_OBJECT_HANDLE` one) now also says FWeakObjectPtr grows 8 → 16 bytes under the define. Source: 5.6+, `FRemoteObjectId ObjectRemoteId` in WeakObjectPtr.h @5.8.3, default 0 in CoreMiscDefines.h. Every weak / soft / lazy / delegate reader assumes 8. Was: `UE_WITH_REMOTE_OBJECT_HANDLE` grows FWeakObjectPtr to 16 bytes — add to the existing watch-item | D7-05 |
| `[VND583-18]` | — | — | minhook: **HOLD** (3 behind upstream on purpose); bump triggers in the audit's MINHOOK section | `vendor/minhook` |

## ⛔ THE BLANK SWEEP — `[BLANK-0601-PLAN-2026-09-10]` the 50,451 lines no audit ever scoped

**Status: ✅ ALL FIVE WAVES SWEPT 2026-09-10 — 39 distinct defects confirmed (2 HIGH · 19 MED · 18 LOW), NONE repaired.** The whole-sweep table is at the end of `[BLANK-W5-2026-09-10]`. This section is the batching
plan and the resume ledger; a fresh session should start by reading the ledger table.

### What this is, and why it is the largest open item in the repo

`[A4-ASSESS-2026-09-09]` measured the coverage timeline and found a **31.3% hole**: every line
authored between **2026-06-01 and 2026-07-03** falls outside every audit's scope *by
construction*. Audit #5's predicate is "authored before 2026-06-01"; audit #3's window opens
2026-07-03. Nothing covers what sits between them.

Derive it, never quote it:

```
uv run python tools/verify/audit_coverage.py timeline
uv run python tools/verify/blank_sweep.py clusters
```

At HEAD (2026-09-10) that is **50,451 surviving production lines across 211 files** — and
**14,095 of them sit in 110 files that not one of the six audit documents so much as names**.

⭐ **It is real code, not rename churn.** 74.2% of the band sits in hunks of **≥25 contiguous
lines** (37,457 lines / 452 hunks); only 3.8% is 1–3-line fragments. Measured, not assumed —
the fragmentation histogram is what decided that this is worth an audit at all.

### The batching table — 14 clusters, and why clusters

⛔ **Not "N files per agent".** Every defect the 2026-09 fix pass actually found sat in the
**wire** — a field the DLL never creates, a consumer that never asks — where no per-file read
can reach. A batch that carries the DLL side, the pipe command and the UI consumer *together*
is the only shape that can see those. Line count is the **secondary** key.

⚠ **`band%` decides the agent's diet.** It is the share of the files an agent must open that is
actually never-audited code, and it runs **8% to 95%**. Handing an 8% cluster's whole files to
an agent means reading 5,613 lines to audit 451 — and then reporting findings in the 92% that
five earlier audits already cleared. Below 40% the agent gets **hunks**
(`uv run python tools/verify/blank_sweep.py hunks <CLUSTER>` prints the exact line ranges); at or above,
whole files.

| cluster | band | whole | files | band% | UNNAMED | diet |
|---|---:|---:|---:|---:|---:|---|
| SNAPSHOT | 5,358 | 6,236 | 14 | 86% | **79%** | whole |
| PIVOT-SPC | 4,581 | 4,805 | 18 | 95% | **81%** | whole |
| TELEPORT | 8,084 | 12,415 | 19 | 65% | 15% | whole |
| AURA-GRAPH | 5,581 | 12,701 | 4 | 44% | 3% | whole |
| LIVEWALKER | 4,199 | 10,427 | 9 | 40% | 5% | whole |
| VALUESEARCH | 3,631 | 7,173 | 10 | 51% | 29% | whole |
| WIRE | 3,618 | 13,382 | 12 | 27% | 0% | hunks |
| EXPORT | 3,814 | 11,700 | 9 | 33% | 2% | hunks |
| APP-SHELL | 4,926 | 12,865 | 31 | 38% | 41% | hunks |
| OBJTREE | 2,676 | 9,940 | 23 | 27% | 12% | hunks |
| SCAN-CORE | 1,809 | 19,446 | 14 | 9% | 0% | hunks |
| WIRE-DTO | 1,220 | 3,508 | 31 | 35% | **79%** | hunks |
| CE-BRIDGE | 451 | 5,613 | 6 | 8% | 0% | hunks |
| DLL-OTHER | 503 | 3,985 | 11 | 13% | 9% | hunks |
| **TOTAL** | **50,451** | **134,196** | **211** | 38% | 28% | |

⚠ These numbers are **derived** — `blank_sweep.py clusters` re-prints them and fails loudly if
any file matches no rule. Do not hand-edit the table; re-run it.

### The five waves — sized for the 5-hour session limit

⛔ **ONE WAVE PER SESSION is the plan.** Run a second only if the first closed with obvious
headroom. **Never start a wave you cannot also finish, adjudicate and commit** — a wave killed
mid-flight loses its finders' work, and the finders are the expensive half.

| wave | clusters | band | finders | retires |
|---|---|---:|---:|---|
| **W1** | SNAPSHOT · PIVOT-SPC · WIRE-DTO · CE-BRIDGE | 11,610 | 4 | **63% of all UNNAMED lines** |
| **W2** | TELEPORT ×2 · VALUESEARCH | 11,715 | 3 | the area that already yielded 3 real defects |
| **W3** | APP-SHELL ×2 · OBJTREE | 7,602 | 3 | the UI shell + browse surfaces |
| **W4** | AURA-GRAPH ×2 · LIVEWALKER | 9,780 | 3 | the two big DLL cores |
| **W5** | WIRE · EXPORT · SCAN-CORE+DLL-OTHER | 9,744 | 3 | the remainder |

**16 finder agents total.** `TELEPORT ×2` / `APP-SHELL ×2` / `AURA-GRAPH ×2` are splits of one
cluster, not two batches: **both halves get the same brief and the same file list**, one reading
*DLL-publishes → UI-consumes* and the other the reverse. Splitting a cluster by file would
destroy the very cross-side visibility the clustering exists for.

⭐ **W1 first on purpose.** SNAPSHOT (79% unnamed), PIVOT-SPC (81%) and WIRE-DTO (79%) are the
code nobody has ever even mentioned, and `Models/` is exactly where "a field the DLL never sets"
lives. One wave retires 8,936 of the 14,095 never-named lines.

### Per-wave protocol

1. **Finders** — one agent per cluster (or half-cluster), all launched together.
2. **Refuters** — findings go out in batches of ~4 to adversarial refuters prompted to
   **default to refuted**. ~3 per cluster; ~10 per wave.
3. **I adjudicate the survivors by hand.** ⚠ Not optional and not a formality: on 2026-09-09 I
   hand-checked four phase-2 findings' *structure* correctly and got **all four verdicts wrong**
   (§1.w4 — the consequence decides, not the structure), and one of them is on the "do not
   re-raise" list twice.
4. **Write the ledger row + the fix list. Commit.** ⛔ Then stop, whatever time is left.
5. ⛔ **Record, do not fix.** Same discipline as the four-phase pass: a fix round against the
   *complete* list is cheaper and lands clean. Repairs come after W5.

### The brief every finder gets — non-negotiable

Calibration is the whole ballgame: the last agent sweep ran **~4 refuted for every 1 real**.

1. **Report the EFFECT, not the ATTEMPT.** A finding with no consequence is not a finding.
2. **§1.w4** — a discarded return is a *structure*, not a defect. Name what breaks for a user.
3. **The refuted lists are binding**: `audit-2026-08-04-findings.md` (bottom),
   `audit-2026-08-13-early-code-findings.md` §3 + §3345, `audit-2026-09-05-vendor-ue582.md`
   §424, `audit-2026-08-26-dxgi-appcompat-crash.md` §7. **Do not re-raise them.**
4. **Anti-vacuity**: "X is ABSENT" is satisfied for free by an empty run. A missing host is
   UNDECIDED, never a pass.
5. **Scope is the band's line ranges** — code outside them was cleared by five earlier audits.
   ⭐ **The one exception is a wire defect with one side in-band**: those are exactly what this
   sweep exists to find, and they cross the boundary by nature.
6. Every finding names **file:line · the effect · a failure scenario with concrete inputs ·
   whether any test or gate would have caught it**.

### Ledger — a fresh session resumes from here

⬜ pending · 🔄 running · ✅ swept (fix list written, committed)

| wave | status | finders | raw | survived refutation | confirmed | commit |
|---|---|---|---|---|---|---|
| W1 SNAPSHOT · PIVOT-SPC · WIRE-DTO · CE-BRIDGE | ✅ | 4 | 16 | 13 | **2H 4M 7L** | 2026-09-10 |
| W2 TELEPORT ×2 · VALUESEARCH | ✅ | 3 | 13 | 10 | **0H 6M 4L** | 2026-09-10 |
| W3 APP-SHELL ×2 · OBJTREE | ✅ | 3 | 8 | 6 (**5 distinct**) | **0H 3M 2L** | 2026-09-10 |
| W4 AURA-GRAPH ×2 · LIVEWALKER | ✅ | 3 | 12 (**10 distinct**) | 6 (+1 undecided) | **0H 5M 1L** | 2026-09-10 |
| W5 WIRE · EXPORT · SCAN-CORE+DLL-OTHER | ✅ | 3 | 8 | 5 | **0H 1M 4L** | 2026-09-10 |

⚠ **A `⬜` here is evidence; a heading anywhere else in this file is not** — see the 2026-08-24
reconciliation at the top. This table is updated in the same commit as the wave it describes,
which is what makes it trustworthy.

### ✅ W1 SWEPT 2026-09-10 `[BLANK-W1-2026-09-10]` — 16 raised, 13 confirmed, 3 refuted

4 finder agents over **11,610 never-audited lines / 69 files**, then 7 adversarial refuters
(default verdict REFUTED), then hand-adjudication. **Nothing was fixed** — record-only, per the
plan; repairs come after W5.

| | HIGH | MED | LOW | REFUTED |
|---|---|---|---|---|
| SNAPSHOT | SNAP-1 | — | SNAP-2 · SNAP-4 · SNAP-5 | SNAP-3 |
| PIVOT-SPC | — | PIV-1 · PIV-2 · PIV-3 | PIV-4 · PIV-6 | PIV-5 |
| WIRE-DTO | DTO-1 | DTO-3 | DTO-2 | — |
| CE-BRIDGE | — | — | CEB-1 | CEB-2 |

⚠ **CALIBRATION UPDATE, AND READ BOTH WAYS.** The brief told every agent to expect roughly **four
refuted for every one real** — the rate the last agent sweep ran at. W1 came back **13/16
confirmed**. Two readings, and the evidence favours the first:
1. **The blank was genuinely unswept.** These files had never been read by anyone; ordinary
   first-pass defects were simply still there. Two of the confirmed rows have their **origin
   commit inside the band** (PIV-2: Class Pivot shipped `e554639c` 2026-06-02, the session gate
   landed `534314f4` 2026-06-16 naming only Snapshot/SPC).
2. The refuters were soft. **Against this:** 3 outright refutations, three MED→LOW downgrades,
   four findings materially narrowed, and — the tell that they were not rubber-stamping —
   **SNAP-5's refuter proved the finding's own implied fix would be actively harmful.**

⭐ **Two of the seven refuters MEASURED instead of arguing**, which is why their verdicts are
worth more than the others: DTO-1's ran the serializer round-trip with three controls, and
CEB-1's decompiled the shipped `System.IO.Pipes.dll` to read `NamedPipeClientStream.TryConnect`.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[BLANK-W1-2026-09-10] fix list`. Grep the tag; tags resolve across files.

#### ⛔ REFUTED — do not re-raise

- **SNAP-3** "the grid shows UTC while pickers show local". The mechanism is exactly as filed, but
  the column header is literally **"Captured (UTC)"** (`en.axaml:550`, mirrored for SPC at `:638`).
  Someone knew and said so; a canonical UTC sort column beside local-time pickers is disclosed
  design.
- **PIV-5** "SPC Group mode has no noise picker". Deliberate and documented: commit `d01b5861`
  (2026-06-23) says verbatim *"noise picker is diff-only"* and is the commit that added the
  `IsVisible="{Binding !IsGroupMode}"`; the SPC twin `be21af16` allocated six rows against single
  mode's seven, i.e. no row for a picker. A Single-mode denylist IS honoured by the group query
  (one shared `_excludedClasses`). The unread `TopContributors` half is a **structure** (§1.w4) and
  is symmetric across all three result models.
- **CEB-2** "the bridge does not establish WHICH Cheat Engine it reached". The finding's own
  load-bearing premise — *"nothing anywhere defines what available means"* — is **false**:
  `Core/IAobMakerBridge.cs:9-10` defines it as *"true if the last pipe connect succeeded"*, and
  `AobMakerBridgeService.cs:367` honours exactly that. AOBMaker's own client sends
  `GetAttachedProcess` and gates nothing on it either. An enhancement request, not a defect.

⛔ **AND ONE REFUTED FIX, which is rarer and more dangerous than a refuted finding.** SNAP-5's
obvious repair — mark a cap/low-disk partial `is_usable=0` for parity with drift — is **actively
harmful**: `DeleteUnusableSnapshotsAsync` (`SnapshotStore.cs:2419-2432`) auto-deletes unusable
snapshots before the next capture, destroying the partial the design deliberately keeps, and
`docs/audit-2026-07-14-findings.md:125` explicitly instructs that the partial-keep path
*"legitimately finalizes usable"*. The row needs a NEW marker.

#### Two gates this wave earned

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[W1-GATE-JSONDEFAULT]`. Grep the tag; tags resolve across files.

- ⬜ **`[W1-GATE-SESSIONGATE]`** — the three panels that hand a snapshot row's address to the live
  game must all compare `GameSessionId`. Two do; `[W1-PIVOT-SESSION]` is the third. A gate pins
  the symmetry the way `check_badge_prime_symmetry.py` does for badges.

#### ⚠ A documentation defect the sweep found by tripping over it

The **two-concurrent-Cheat-Engine hazard measured live on 2026-09-10** — CE is not
single-instance, only one process can own `\\.\pipe\AOBMakerCEBridge`, the losers retry-spam
`err=231` forever, and every CE window looks fine — **is in neither of the two documents a fresh
session is told to read.** It lives in `tools/verify/front_window.py`'s docstring and
`pipebusy_capacity.py`, plus scattered dev-log/register entries. `handover.md` §3 ("Starting the UI")'s
"single-instance" line is about **UE5DumpUI**, not CE.

⭐ **This was not deduced, it was demonstrated**: a W1 refuter grepped both files for the hazard,
found nothing, and argued from that gap that two concurrent CE instances are outside the supported
state — the day after the maintainer hit exactly that, twice. An operational lesson that lives
only in a tool docstring is one grep away from invisible. ⬜ Move it into
`docs/working-lessons.md`, and reference it from the handover's CE section.

### ✅ W2 SWEPT 2026-09-10 `[BLANK-W2-2026-09-10]` — 13 raised, 10 confirmed, 3 refuted

3 auditors over **11,715 never-audited lines**; TELEPORT's 8,084 read **twice along opposite
arrows** over the same 19 files (DLL-publishes→UI-consumes and back) rather than split by file.
7 adversarial refuters. 10 agents, ~1.95M tokens. **Nothing fixed** — record-only, per the plan.

| | MED | LOW | REFUTED |
|---|---|---|---|
| TELEPORT-A | TPA-3 | TPA-4 | TPA-1 · TPA-2 |
| TELEPORT-B | TPB-1 · TPB-2 | TPB-4 | TPB-3 |
| VALUESEARCH | VS-1 · VS-2 · VS-4 | VS-3 · VS-5 | — |

⭐ **Reading TELEPORT twice paid for itself immediately**: both auditors, from opposite ends,
independently reported that two of the **2026-09 fix pass's own rows are incomplete**. Neither
re-filed them (the brief forbids it) — both raised them as notes. See the next block.

---

#### ⛔⛔ FP1 and FP2 ARE FIXED ON THE PIPE ONLY — the fix pass's own claims are half-true

This is the most important thing W2 produced and it is about **this project's own recent work**.
Both were verified by hand at HEAD, not taken from the agents.

**`[TPREL-ZEROPOSE-2026-09-10]` — one transport of three.**
```
Fern.cpp:6395-6397   bool landingKnown = true;  TeleportRelative(..., &tier, &landingKnown);   ✅ pipe
Mimic.cpp:1176       TeleportRelative(distance, horizontalOnly, p, &tier);                     ⛔ CE mailbox
Frieren.cpp:1346     TeleportRelative(distance, horizontalOnly != 0, p, nullptr);              ⛔ C ABI export
```
`Mimic.cpp:1177` then does `if (rc == 0) writePoseBlock(p, nullptr, 0, tier)` and
`Frieren.cpp:1347` does `Teleport_CopyPose(p, outNewPose6)` — both publishing the **zero-initialised
`Pose p{}`** as the landing, which is the original defect verbatim. `Wirbel.h:235-238` states the
contract at the function (*"publish nothing for the landing rather than zeros nobody measured"*)
and two of its three callers do not honour it.
⚠ **Correcting the agent's framing**: it said the header "claims all three transports were the
problem". It does not say that — it states the contract without scoping it. The substance stands;
the characterisation was loose.

**`[POSEATTACH-2026-09-10]` — the read warns, the SAVE cannot know, and the mode users actually
run never shows the warning.**
```
Wirbel.cpp:1366  GetPose      GetPoseImpl(..., outParentRelative)   ✅
Wirbel.cpp:1374  GetPoseFull  GetPoseImpl(..., outParentRelative)   ✅
Wirbel.cpp:1352  SaveLastImpl GetPoseImpl(m.P, ..., nullptr)        ⛔
Wirbel.cpp:1490  SaveMarker   GetPoseImpl(m.P, ..., nullptr)        ⛔
Wirbel.cpp:1757  BugItSave    GetPoseImpl(m.P, ..., nullptr)        ⛔
```
⭐ **The irony is exact.** The warning the fix shipped reads *"Do not save these as a marker"*
(`TeleportViewModel.cs:1066-1069`) — and the save path has **no way to know**. `struct Marker` has
no flag, `teleport_save_marker` (`Fern.cpp:6216-6234`) publishes none, and `TP_OP_SAVE` /
`TP_OP_GET_POSE` (`Mimic.cpp:1071-1086`) carry none.

**And the warning is invisible in normal use.** `RefreshPoseAsync` (manual ↻) sets the
`⚠ PARENT-RELATIVE` status at `:1066`. `RefreshPoseQuietAsync` — **the 500 ms auto-refresh, the mode
this tab is left in** — calls `ApplyPoseAndMovement(p)` at `:1017` with no warning at all, and any
later status message erases the one the manual path did set. The Current Pose card has a persistent
element for `MovementNote` and for the source chip, and **none** for the degraded-read state.

⬜ **Action: FP1 and FP2's register rows must record that they cover the pipe half only**, and the
residuals above become their own rows. ⛔ Do **not** close FP1/FP2 on a pipe-only measurement.

**Residual rows, filed 2026-09-11.** Only the save-path residual had become a row
(`[W2-MARKER-PARENTREL]`). The fix-pass inventory's completeness critic found the other two never
filed, so Track A's "P7: 0 new" counted a row that did not exist:
> 📦 **Archived 2026-12-29:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[W2-POSEATTACH-QUIETPOLL]`, `[A2-CABI-TELEPORT-PARENTREL]`, `[W2-TPREL-TRANSPORTS]`. Grep the tag; tags resolve across files.


---

#### The fix list — 10 rows (each carries its own ✅/⬜; this heading read "none repaired" until 2026-09-11)

**MED** — 6 rows.

1. ✅ **`[W2-GRAVDIR-VERDICT]`** (FIXED IN SOURCE 2026-09-11, batch B21) `TeleportViewModel.cs:3184`. On a UE5.4+ game that fully supports
   arbitrary gravity, the Gravity Direction card states *"needs UE5.4+ (no reflected
   GravityDirection)"* and paints an amber **Unavailable** badge whenever a pawn/CMC does not
   resolve **at that instant** — main menu, loading, cutscene, spectator, vehicle pawn. A
   transient absence is reported as a permanent verdict about the user's engine.
   **Fix is display-side and the data is already on the wire**: split `!mp.HasCmc` from
   `mp.HasCmc && !g.Resolved`, and discriminate on `r.State`.
   ✅ **FIXED IN SOURCE 2026-09-11, the recorded display-side shape** (batch B21).
   - The readout splits `!mp.HasCmc` (no pawn / CMC at this instant: the badge stays Unknown and the
     text says to enter gameplay) from `mp.HasCmc && !g.Resolved` (the pre-5.4 verdict: Unavailable,
     "needs UE5.4+"). The ↻ status splits the same way.
   - The apply status states the pre-5.4 verdict only when BOTH signals agree: the set refused with
     -4 (`MR_ERR_REFLECT`, `Constants.LaufenErrReflect`) AND the fresh read shows a live CMC without
     the field. Neither is enough alone. `resolved` is false with no pawn as well. -4 is also returned
     when `ResolveCtx`'s pawn/CMC class lookup fails, or `SetGravityDirection`'s vector read does.
     That second half was caught by reading the DLL after a first cut keyed on -4 alone.
   - The badge gained a real Unknown state. The connect/disconnect reset's comment always said "back to
     Unknown", while the code painted the amber Unavailable.
   - **Tests, red first:** the readout without a pawn, and an apply without a pawn. Then a
     both-signals theory, red against the first cut: -4 with no live CMC, and -4 from a failed read.
     Its third row (-3, then a pre-5.4 CMC by the read) pins the code half. The pre-5.4 apply is the
     control, green both ways, beside the existing not-reflected readout test.
   - ✅ **Done 2026-12-29, red then green; in build 3836.** Walk speed, Gravity, Super Jump and both time levers said the same and are fixed with it. Residual, not this row: any other refusal (`MR_ERR_WRITE` -10, a transient read failure) still
     lands on the generic "no pawn / no CharacterMovement" text. That wording predates B21.
   - ✅ **Review follow-up 2026-09-11** (adversarial review of B14–B21, finding `gravdir-locate-twin`,
     MED, CONFIRMED). **A third entrance B21 missed:** the card's Locate-in-GWorld command re-read
     the params, painted the right Unknown badge, then overwrote the status with "needs UE5.4+".
     Locate now takes the readout's split. A no-pawn Locate was red first, with the pre-5.4 Locate
     as the control. 2/2 mutants killed; UI 5079/5079.
2. ✅ **`[W2-TPREL-MAP]`** (FIXED IN SOURCE 2026-09-11, batch B22) `TeleportViewModel.cs:3281`. After a directional teleport the Current
   Pose Map row goes blank, because `teleport_relative`'s reply carries no `map` key. Every
   Coordinate Library row is then re-flagged as belonging to another map (`Dist` collapses to `—`,
   the summary reads `⚠ different map (you are on '')`) — and the durable half: an entry added with
   *Add from fields* at that moment is **written to disk with `map = ""`**.
   ⚠ **Second entrance, from the same auditor**: on a fresh connect nothing reads the pose at all
   (`SetConnected` calls only `RefreshMarkersAsync` + `PrimeHeldBadgesAsync`), so `PoseMap` is `""`
   until the user presses ↻ — *Add from fields* persists the same empty-map entry then too.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B22), on the UI side, so it holds against every DLL build.
   - `TeleportPose.MapAbsent` records that the reply carried NO `map` key, and `ApplyPose` then keeps
     the last-known map. The KEY decides: a reply of `map = ""` did report a map.
   - **Second entrance:** the connect prime now reads the pose (`RefreshCurrentMapAsync`, already
     quiet). *Add from fields* reads the map at add time, the rule the teleport guard already
     follows. With no map knowable (disconnected, no pawn), its status says the entry has NO map.
   - **Third entrance, found while fixing:** an UNKNOWN map (`""`, e.g. connecting in the main
     menu) meant "no filter" to the filter and the teleport guard, but "another map" to the row
     flag and the summary. One predicate, `IsOnCurrentMap`, now serves all four.
   - **Twin, fixed with it:** a reply with no `source` key relabelled the pose "raw", a claim about
     how it was read that nobody made. `SourceAbsent` keeps the last label.
   - **Tests, red first:** the ParsePose key test, a directional teleport keeping the map and the
     source, the add-time read, the connect prime, and an unknown map. A reply that does report a
     map is the control.
3. ✅ **`[W2-MARKER-PARENTREL]`** `Wirbel.cpp:1490` — the FP1 residual above, filed as its own row.
   ✅ **The pipe half, FIXED IN SOURCE 2026-09-12** (batch B29a). ⬜ The mailbox half is batch B29b.
   - `struct Marker` gains `ParentRelative`. `SaveMarker`, `SaveLastImpl` and `BugItSave` capture it
     from `GetPoseImpl`, which already reported it. The save path used to pass `nullptr`, so it could
     never know.
   - Fern publishes `parent_relative` on `teleport_save_marker` and on every `teleport_get_markers` entry,
     including the "last" sentinel. The key is absent on a healthy save, like `get_pose`'s own key.
   - **UI.**
     - `TeleportMarker` / `TeleportMarkerRow` carry the flag.
     - The row summary and the Last summary read "⚠ parent-relative (not world)".
     - The save status says the marker came from a PARENT-RELATIVE read, so recalling it drives the pawn
       to those numbers as if they were world coordinates.
   - **Tests, red first** against inert properties:
     - a parent-relative save (the status and the row);
     - a refresh that flags a marker and the Last slot;
     - the parse.

     A healthy save and a healthy marker are the controls. 5/5 mutants killed; UI 5139/5139.
   - ⚠ **Survivor by construction:** Fern.cpp's publish, which no test target compiles. The real
     `UE5Dumper` build and the live check cover it. ✅ Wirbel.cpp's capture is driven by
     `wirbel_teleport_test` since 2026-11-24 (MRK.08, LAST.01, BUG.01).
   - ✅ **Review 5 follow-up 2026-09-12** (of 7490c24e: two LOW, both CONFIRMED).
     - **The pose-card chip never saw the save's flag.** `ApplyPose` trusts a reply's read metadata only when
       the reply carries `source`, and `teleport_save_marker`'s never does. So a degraded save showed
       parent-relative numbers under a chip that stayed off, and a healthy save left a stale chip on. The VM
       test faked a `source` the wire never sends.
     - Fern now ALWAYS sends `parent_relative` on the save reply. "Absent when healthy" looked exactly like an
       older DLL's silence. The parse records whether the reply carried it (`ParentRelativeKnown`), and the
       card honours a carried flag.
     - **Tests, red first:** the chip both ways through a source-less reply, the parse, and a Fern pin. An
       older DLL's silent reply keeping the chip is the control. 3/3 mutants killed; UI 5193/5193.
     - The C ABI transport this row once folded in is now its own row, `[A2-CABI-TELEPORT-PARENTREL]`.
   ✅ **The mailbox half, FIXED IN SOURCE 2026-09-12** (batch B29b, together with `[W2-TPREL-TRANSPORTS]`).
   ⚠ Until review 5 this line said "the mailbox and C ABI half". The C ABI carries only RELATIVE's NaN landing. Its
   three pose getters stay flagless, and are now their own row, `[A2-CABI-TELEPORT-PARENTREL]`.
   - ✅ **Review 5 follow-up 2026-09-12** (of 76f93b94: four LOW, two of them filed MED).
     - **The freeze-helper Lua rig broke.** The contract bump to 4 left `freeze_helper_test.lua` faking a
       contract-3 DLL, so every case expecting a freeze was refused as "the DLL is older than this script".
       The Lua suite is no gate, so "UI 5144/5144" never saw it. It fakes 4 now: 159/159 (measured on a
       patched copy before the commit).
     - **The pins let one-line mutants of the core fix through.** They now count each flag write per site,
       and pin the NaN landing on both transports, bit1, Wirbel's copy and the CE records' `% 2 == 1`
       predicate. 7/7 mutants killed; UI 5187/5187.
     - **The pose-block spec** (`docs/teleport-spec.md` §8) lacked the `[178]` byte, and the freeze helper's
       contract comment stopped at 3. Both are updated.
   - The pose block gains `paramsData[178]`, pose flags: bit0 parent-relative, bit1 RELATIVE's landing
     unknown. It is written by GET_POSE, SAVE, GET_MARKER, GET_LAST, BUGIT_SAVE and RELATIVE.
   - `BugItSave` gains an optional `outParentRelative`.
   - **Contract 3 → 4, ADDITIVE.** [178] was an unused output for every pose-block op (only CURSOR writes
     it, as its own usedCenter), so `MAILBOX_CONTRACT_MIN` stays at 1. Like version 2 it moves on meaning
     alone: the surface hash is unchanged, and `tools/check_mailbox_contract.py` records why.
     `CeMailboxLayout.ContractVersion` follows.
   - The CE Save / Get current coords / BugIt records read the flag. A parent-relative pose shows a
     PARENT-RELATIVE message and keeps the window open (`hadError`).
   - **Tests, red first:**
     - a theory over the three records;
     - a source pin on Mimic.cpp / Frieren.cpp (no test target compiles them) plus the contract claim.

     RECALL not reading the byte is the control. 4/4 mutants killed; UI 5144/5144.
4. ✅ **`[W2-ORDEN-FINDENTRY]`** (FIXED IN SOURCE 2026-09-11, batch B13) `dll/src/Orden.h:102`. A Group Scan slot with **Bigger** or
   **Smaller** silently skips every field of a width the target cannot be *encoded* at, even when
   every value of that width satisfies the comparison. Because a group candidate needs ALL slots at
   distinct leaves, one lost width class drops the whole object. The user sees zero or far fewer
   matches with no warning, no error and no log line.
   ✅ **FIXED IN SOURCE 2026-09-11** (batch B13, one commit with `[W2-GROUPMATCH-WIDTH]` and `[A4-AB4-UINT64]`).
   - `Orden::LeafSatisfiesSlot` looks the target up with `FindEntry` and hands the ENTRY to
     `ComparePredicate`, so an AlwaysTrue verdict is honoured. Between still needs a real encoding.
   - The group REFINE had the same `Find` (`Aura.cpp` `RefineGroupCandidates`). It now uses the
     single-value refine's two-shape compare.
   - ⛔ The raw-hole pre-filter (`AppendRawHoleLeaves`) keeps `Find` on purpose. It is the noise
     filter the unsafe-fix table names: a verdict there would turn every hole probe of that width
     into a leaf.
   - Fern already built group targets with the slot's own predicate, at first scan and at refine,
     so the verdict was always in the set. Only the lookup hid it.
   - **Tests, red first:** `Test_Orden_OrderedVerdictWidths` (3 ⭐, plus the Bigger 70000 and
     Between controls) and dll_core_test `GROUPREFINE` (2 ⭐, one control). The refine's leaves are
     the block's own statics, read through `ReadBytesSafe`, so the block is pure.
5. ✅ **`[W2-GROUPMATCH-WIDTH]`** (FIXED IN SOURCE 2026-09-11, batch B13) `GroupMatch.cs:167`. The same defect in the C# mirror, for
   Snapshot Group Match: *"no objects matched"* over a corpus that does contain the group,
   indistinguishable from a correct empty answer.
   ✅ **FIXED IN SOURCE 2026-09-11, in the same commit as its DLL twin** (both sides, as §9 requires).
   - When an ordered target has no encoding at an integer leaf's width, `LeafSatisfiesSlot` now
     returns `EveryValueSatisfies`: Smaller above the max, or Bigger below the min, holds for every
     value. That is the mirror of Radar's `Fit::AlwaysTrue`. Exact and Between keep the gate.
   - **Tests, red first:** `OrderedSlot_UnencodableTarget_*`: 5 theory rows and the group fact went
     red. The Bigger 70000, Smaller -5 and Exact rows are the controls.
6. ✅ **`[W2-GROUPMATCH-ENUM]`** (FIXED IN SOURCE 2026-09-11, batch B12) `GroupMatch.cs:84`. `WidthBytes` has no `EnumProperty` case, so an
   enum-backed state field (weapon type, quest stage, class) that IS a matchable leaf in the live
   group scan can **never** satisfy any slot in Snapshot Group Match. A user reproducing a live
   group across the corpus gets an empty result and no hint that a field was ineligible.
   ✅ **FIXED IN SOURCE 2026-09-11, after its root `[P3-SNAPNUM-ENUM]` and in the same commit.**
   - `EnumProperty` joins ALL THREE predicates together, mirroring the live matcher (Radar maps
     EnumProperty → UInt8 and admits it under `kNumericAll`, not `kNumericNoByte`):
     - `WidthBytes` (1);
     - `IsOneByte`, so `NumericNoByte` still excludes it;
     - `IsUnsigned` (0..255).
   - The recorded harmful fix, `WidthBytes` alone, is what the `NumericNoByte` control kills.
   - ⚠ **The first version of the Group Match tests was VACUOUS.** `Run()` rejects fewer than two
     slots, so a single-slot `Run` was false whatever the leaf, and the "control" passed for the
     wrong reason. They were rewritten on `LeafSatisfiesSlot`, with an anti-vacuity partner (an
     IntProperty leaf satisfying the same NoByte slot) and a real two-slot group. Their red is
     shown by the mutation check, not by a pre-fix run.

**LOW** — 4 rows: `[W2-MS-PROMISE]` Move Speed Apply promises *"the override applies once a pawn
exists"* when `Laufen` returned before storing anything, so the queued override silently does not
exist (`TeleportViewModel.cs:2169`; its two siblings at `:2588`/`:3053` word it correctly) — ✅ FIXED IN SOURCE 2026-09-11 (batch B21): the clause is deleted, the recorded safe fix. **A twin was found and fixed with it:** the time-dilation status promised the same for both levers, and `Hemmung::SetDilation` also returns before storing anything when its owner does not resolve ·
✅ `[W2-CEGEN-MODAL]` (FIXED IN SOURCE 2026-09-12, batch L37: both generators' `[DISABLE]` bails now go through `SilentReturn` / `dbg`, as Movement's already did, and `[ENABLE]` is unchanged; red first) the GodMode and Debug-Camera `[DISABLE]` blocks bail with `showMessage` instead
of the documented `SilentReturn`, so unticking pops a modal over a fullscreen game — **twice** on
the contract-check path (`ProtectionScriptGenerator.cs:64`) · ✅ `[W2-BETWEEN-PREVIEW]` (FIXED IN SOURCE 2026-09-12, batch L28: Value Search's Between preview parses with the DLL's grammar, so a bound the DLL refuses previews nothing. SPC keeps its own query's grammar, which is unchanged. Red first) the Between
live preview parses with `NumberStyles.Any`, so for FVector/FRotator/FTransform it concatenates the
three components into one fabricated number and for scalars it accepts thousands separators and
parenthesised negatives the DLL refuses (`RoundModePreview.cs:75`) · ✅ `[W2-DEADSCAN-LOADMORE]` (FIXED IN SOURCE 2026-09-12, batch L29: Load More is gated on a live session and the window status says the rows are the previous scan's; the rows stay, per the refuted-fix table below; single and group alike; red first) a
cancelled or failed First Scan leaves the previous session's rows on screen with a **Load More**
button whose DLL session has already ended — a dead control that produces no rows, no error and no
log line (`ValueSearchViewModel.cs:1031`).

---

#### ⭐⭐ FIVE OF THE TEN CONFIRMED ROWS HAVE AN UNSAFE OBVIOUS FIX

W2 added an `implied_fix_safe` field to the verdict schema, because W1 produced a *wrong fix* that
only surfaced by accident. It fired on **half the confirmed rows** — read these before repairing:

| row | the obvious fix | why not |
|---|---|---|
| `[W2-GROUPMATCH-ENUM]` ✅ B12 | add `"EnumProperty" => 1` to `WidthBytes` | ⛔ **actively harmful** — two sibling predicates key on the same string set; `IsOneByte` (`:93`) changes meaning with it |
| `[W2-GROUPMATCH-WIDTH]` ✅ B13 | fix the C# side | ⛔ `snapshot-group-match-spec.md` §9 says *"Do not fork per-feature SDR logic"*, and `GroupMatch.cs:109-112` declares itself a **mirror** — fix both sides or neither |
| `[W2-ORDEN-FINDENTRY]` ✅ B13 | mechanical `Find` → `FindEntry` | ⚠ safe at `Orden.h:102` and `Aura.cpp:9609`, **not** at `Aura.cpp:9155`, where `Find()` is a deliberate **noise filter** |
| `[W2-MS-PROMISE]` ✅ B21 | make `Laufen` arm on failure so the promise becomes true | ⛔ harmful — the safe fix is to delete the clause, matching its two siblings |
| `[W2-DEADSCAN-LOADMORE]` | clear the grid in the catch blocks | ⛔ would blank a 1,000-row result because the user mistyped or hit Cancel; those rows are still valid |
| `[W2-MARKER-PARENTREL]` | make `SaveMarker` refuse | ⚠ the **reporting** fix is safe (pass `&parentRel`, carry a bool on `struct Marker`, emit the key); a **refusing** fix is not |

#### ⛔ REFUTED — do not re-raise

- **TPA-1** *"`Wirbel` measures the pawn never reached the target, then returns `TP_OK`"*. Three
  independent routes. ⭐ **It is already on a refuted list** — `docs/todo.md:3130`, row 0 of the
  a4-p2 no-channel table: *"published-elsewhere — it is the same read `teleport_get_pose`
  returns"*. And the origin commit `29079c8c` calls the post-move check a **diagnostic** and names
  the log as its channel. ⚠⚠ **That same phase's own closing note at `docs/todo.md:3153` warns
  that an LLM agent re-reading unchanged code will keep reaching this plausible conclusion — and
  five days later one did.** The note was right; keep it.
- **TPA-2** *"the GodMode CE record unticks itself on the failure that DID arm the DLL"*. Settled
  against CE's own source, not by argument: `D:\Github\cheat-engine\...\memoryrecordunit.pas:2573`
  `setActive` → `:2671` `autoassemble(..., state=false)` **executes the `[DISABLE]` block**, which
  writes 0 and disarms `Solitar`. The repo already states this twice at HEAD.
- **TPB-3** *"the UI's Apply at 100% pins the knob while the CE path treats 100% as off"*.
  Documented design in three places: `Laufen.cpp:530`'s own comment scopes the sentinel to *"the
  single-call API the CE-Lua/mailbox path uses"*, `docs/pipe-protocol.md:1752-1756` publishes the
  pipe's two-command pair, and commit `1dc90354`'s body says the rule was created **for** the
  mailbox, not dropped from the pipe.

#### Calibration

10/13 confirmed, against W1's 13/16 and a predicted ~1-in-5. The brief's do-not-re-raise list held
for six of the seven named tags — the one leak (TPA-1) was caught by a refuted list, which is the
second line of defence working as designed. **The agents' restraint is visible in what they did
NOT file**: TELEPORT-A held back four adjacent observations as too close to `[POSEATTACH]`, and
raised the two genuine residuals as notes instead of findings, which is exactly the behaviour the
brief asked for.

### ✅ W3 SWEPT 2026-09-10 `[BLANK-W3-2026-09-10]` — 8 raised, 6 confirmed (5 DISTINCT), 2 refuted

3 auditors over **7,602 never-audited lines**. APP-SHELL's 4,926 read through **two lenses** over
the same 31 files — *persistence and lifecycle*, then *composition and cross-panel wiring* —
deliberately **not** W2's opposite-arrows shape, because APP-SHELL is not a wire cluster and the
productive division there is which question you ask, not which end you start from. 5 refuters.
8 agents, ~1.6M tokens. **Nothing fixed.**

| | MED | LOW | REFUTED |
|---|---|---|---|
| APP-SHELL-A | — | ASA-1 · ASA-2 | — |
| APP-SHELL-B | — | ASB-2 *(= ASA-1)* | ASB-1 · ASB-3 |
| OBJTREE | OT-1 · OT-2 · OT-3 | — | — |

⚠ **ASA-1 and ASB-2 are the SAME defect** — same file, adjacent lines, same two properties. Both
lenses reached it independently. That is corroboration, **not two rows**: the honest count is
**5 distinct confirmed defects**, and the ledger records 6/5.

---

#### ⭐⭐ This wave's largest output is NOT findings — it is MECHANICAL VERIFICATION

APP-SHELL-A filed only two LOW rows and spent its budget proving things instead, with scripts
rather than by eye. That is the right trade and the results close real open questions:

- **The ~90 model-default / VM-default pairs.** `UiOptionsSettings.cs:18-20` declares the
  invariant (every model default MUST equal the corresponding VM `[ObservableProperty]`
  initializer, because an older options file hydrates missing keys to the model default), and W1's
  WIRE-DTO agent flagged that `UiOptionsStoreTests` pins **3 of ~90**. A script parsed every
  property + initializer out of the 15 sub-classes and every backing-field initializer out of the
  15 mapped ViewModels, then resolved 4 name mismatches and 5 constant references by hand:
  ⭐ **ZERO disagreements. The other 87 hold.**
- **`ApplyOptions` ↔ `BuildOptions` coverage**: all 90 model fields are both written on load and
  read on save. The only asymmetry in the whole options pipeline is the change-tracking gap now
  filed as ASA-1.
- **The W1 `WhenWritingDefault` trap, swept tree-wide.** Only three context-level users exist:
  `ExperimentalSettings` (**is** `[W1-QUOTA-UNLIMITED]`, deliberately not re-raised),
  `AobUsageRecord` (no initialized non-string member whose 0/false is legitimate) and
  `ClassDenylistSettings` (only `List<string> = new()`, whose default is null, so an empty list is
  still written). ⭐ **Independently reproduces the blast-radius analysis recorded in W1 — no new
  instance exists.**
- **Resource integrity**: all **1,322** `x:Key` definitions unique within their dictionaries, and
  every `{StaticResource}` / `{DynamicResource}` / `Res.Get("...")` in the whole UI resolves. A
  missing key is a XAML **load failure**, not a blank label, so this is a crash class now measured
  rather than assumed. `MainTabIndex` 0..18 matches `MainWindow.axaml`'s 19 `TabItem`s in order, so
  the index-based cross-tab handoffs land on the tabs they name.
- **Hotkey failure reporting** — the shape the brief flagged as high-yield — came back **clean**:
  a failed `RegisterSpecific` returns false, sets the row's `Conflicted` flag, raises a banner
  naming the combo, and the cursor-hotkey ladder reports "Ctrl/Alt+F5..F8 are all taken" and unticks
  itself. **No hotkey is shown as bound while dead.**

---

#### ⛔⛔ `[W1-QUOTA-UNLIMITED]` ESCALATES — a second entrance that needs NO user action

W1 framed that HIGH row as *the user choosing "Unlimited"*. It is worse than that, and I verified
it at HEAD:

```csharp
// SnapshotViewModel.cs:1184-1186
if (bytes == null)                        // exceeds every preset → Unlimited
{
    if (_gate.SnapshotQuotaMb != 0) SelectedQuotaLabel = MbToLabel(0);
```

With **Auto-snapshot quota adjustment on**, `AutoSnapshotPlanner.RaiseQuotaBytes` returns `null`
once the retained set exceeds the 5 GB top preset, and `ApplyAutoQuota` then sets **Unlimited by
itself** → `_gate.SnapshotQuotaMb = 0` → the key is omitted from `experimental.json` → next launch
reloads **1024 MB** → `SnapshotStore` FIFO-deletes. ⭐ **A user who never opened the quota combo can
lose snapshots.**

⚠ **This machine's `experimental.json` currently reads `"snapshotQuotaMb": 5120` — one preset below
the trigger.** ⬜ Widen the W1 row rather than filing anew; the fix is the same one line.

✅ `[QUOTA-NONPRESET-LOWER]` **FIXED 2026-10-27** (red `bffacdee` / green `c86a876c`): the quota combo is built from `AutoSnapshotPlanner.QuotaPresetBytes` (a test holds the lists equal), a non-preset quota gets its own label, and MbToLabel / LabelToMb are exact inverses. ✅ **Live check CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, DumperTest Shipping, UE 504, 24,530 objects): with `experimental.json` hand-edited to `snapshotQuotaMb: 3000` before the start, the Snapshot tab's Per-game quota read **3000 MB**, listed in size order (512 MB · 1 GB · 2 GB · 3000 MB · 5 GB · Unlimited), and the usage line `103.7 MB / 3000 MB`; Auto snapshot with **Auto-adjust quota** on captured one snapshot (719 objects, 17,040 fields), so `ApplyAutoQuota` ran, and the combo and the file both still read 3000 afterwards (the file was restored to its value before the check). Was:
⚠ **And a second, latent hazard in the same pair of methods:** `MbToLabel`
(`SnapshotViewModel.cs:545-553`) maps anything not exactly 512/1024/2048/5120/0 to `"1 GB"` and
`OnSelectedQuotaLabelChanged` writes that back — so `ApplyAutoQuota`, whose own doc says *"Raise
(never lower)"*, **would lower a non-preset quota to 1 GB**. Unreachable today *only* because
`AutoSnapshotPlanner.QuotaPresetBytes` happens to hold exactly those four values, and **nothing
pins the two lists together**. A hand-edited `experimental.json` already shows "1 GB" in the combo
while eviction runs at the hand-edited number.

---

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[BLANK-W3-2026-09-10] fix list`. Grep the tag; tags resolve across files.

#### Filed by the fix-pass review of 3561c93c (2026-09-11)

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): W3-DUNSTE-QUEUED. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[W3-DEBUGCAM-QUEUED]`. Grep the tag; tags resolve across files.

#### ⛔ REFUTED — do not re-raise

- **ASB-1** *"the experimental-tab lock covers 3 of 4 tabs; Detect Player Stats is missing"*. Every
  cited fact is true — `MainWindow.axaml.cs:734` really does list only three tags, and
  `"DetectStats"` really is consumed nowhere else — but **the harm does not exist**: the only
  toggle lives on the System tab, so the hidden tab is never the selected tab, and the lock is
  documented as session-only, making the same end state deliberately reachable.
  ⚠ *Citation slip in the finding worth noting: there is no `MainTabIndex.cs`; the enum is at
  `MainWindowViewModel.cs:22-47`.*
- **ASB-3** *"ColorPickerDialog's hue strip latches into permanent drag mode"*. The code shape is
  as cited and the dialog is production-reachable, but the load-bearing premise — *"a bare `Border`
  does not capture the pointer, unlike `Button`"* — **is factually wrong for Avalonia**. Settled by
  **decompiling the exact assemblies the csproj references** (Avalonia 12.1.1 /
  Avalonia.Win32 12.1.1, via `ilspycmd` out of the NuGet cache) and reading
  `MouseDevice.MouseDown`, `Pointer.Capture` and `WindowsMousePointer` — not by argument.

#### The `implied_fix_safe` field fired again — 4 of 6

W2 introduced it and it hit 5/10; W3 hits **4/6**. Across the two waves it has now flagged a
harmful or partly-harmful obvious repair on **nine of sixteen confirmed rows**. It is no longer an
experiment: ⬜ **make it a permanent part of the verdict schema for W4 and W5**, and treat any
confirmed row without it as un-triaged.

#### Calibration

6/8 confirmed, against W1's 13/16 and W2's 10/13. **The falling raw count is the signal to watch,
not the ratio**: APP-SHELL-A opened 46 files and filed two LOW rows, because it kept finding that
the code was right and said so with a script. Eleven `clean_areas` entries, several of them
measured tree-wide, are worth more than eleven speculative findings would have been.

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): BLANK-W4-2026-09-10. Grep the tag; tags resolve across files.

### ✅ W5 SWEPT 2026-09-10 `[BLANK-W5-2026-09-10]` — 8 raised, 5 confirmed, 3 refuted — THE JUNE BLANK IS CLOSED

3 auditors over the **last 9,744** never-audited lines: WIRE (all three DLL transports in one
cluster), EXPORT, SCAN-CORE+DLL-OTHER. Each auditor also **piloted the eight-shape pattern
catalogue** (`pattern_sweep`, mandatory). 5 refuters. 8 agents, ~1.8M tokens. **Nothing fixed.**

| | MED | LOW | REFUTED |
|---|---|---|---|
| WIRE | — | — | WR-1 · WR-2 |
| EXPORT | EX-1 | EX-2 · EX-3 | — |
| SCAN-CORE | — | SC-2 · SC-3 | SC-1 |

---

#### ⭐⭐ The pattern-catalogue pilot worked — and it produced BOUNDED NEGATIVES

Instances each auditor reported per shape, **before** refutation:

```
cluster      P1   P2   P3   P4   P5   P6   P7   P8
WIRE          2    0    3    0    0    0    0    0
EXPORT        1    1    2    0    0    0    1    0
SCAN-CORE     1    0    1    0    0    0    0    0
```

- **P3 was enumerated MECHANICALLY, not sampled.** The WIRE auditor extracted every module symbol
  each transport references — **`Fern` 209, `Mimic` 36, `Frieren` 90** distinct `Ns::Symbol`s —
  and intersected them: **18 functions are reachable from all three** (16 feature-level). For
  those plus the 7 that `Mimic` reaches *through* a `Frieren` export, it compared every call
  site's argument list and every published result field. That is the systematic version of W2's
  headline, and it is now a population with a known size.
- ⛔ **The FP1 residual goes one hop further than W2 recorded.** `Mimic.cpp:1074`
  (`TP_OP_GET_POSE`) and `Frieren.cpp:1280` (`UE5_TeleportGetPose`) both pass `nullptr` for
  `outParentRelative` — the degraded-read flag is **unrequested at the transport level**, not only
  inside `Wirbel`'s save paths. ✅ The mailbox half folded into `[W2-MARKER-PARENTREL]` (B29b). ⬜ The C ABI
  half is `[A2-CABI-TELEPORT-PARENTREL]` (review 5).
- **P3 is W5's dominant confirmed shape** — three of five confirmed rows (EX-1, EX-2, SC-2), all
  *a prior fix that reached some of its consumers and not the rest*.
- **P1: "the pipe is mostly GOOD at this."** `search_properties` publishes both `truncated` and
  `aborted`; `list_all_functions` publishes `truncated` + `aborted` + `limit`; `find_by_address`
  publishes a full `container_scan` stats block precisely so a clean miss can be told from a
  cut-off. **The confirmed P1 rows are outliers, not the rule** — which is what makes them fixable
  by copying the local convention.
- ⭐⭐ **P5 HAS A TEMPLATE, AND THE FIX PASS SHOULD COPY IT.** `begin_group_scan` publishes
  `deadline_hit`, `per_slot_cap_hit` and `per_slot_cap` as **three distinct fields for three
  distinct causes**, with an in-code comment explaining why they must not merge
  (`Fern.cpp:3609-3616`). That is the correct shape for every P5 row on the fix list. And one merge
  that *looks* like P5 is **correct**: `LI_OUT_TRUNCATED` folds cap+abort into one bit because
  `Mimic.h:243-246` defines it as *"the returned set is a PREFIX and more instances exist unheld"* —
  true of both causes, and the only thing a CE Lua freeze loop can act on.
- **P2 re-confirmed tree-wide a THIRD independent time** — the EXPORT auditor's `1` is the recorded
  `[W1-QUOTA-UNLIMITED]` row, not a new one. Three measurements (W1, W3, W5) now agree the
  whole-tree population is exactly one file.
- **P4, P6, P8: zero instances across all three clusters.** P6 has one UNDECIDED over an empty host:
  the entire watch subsystem has no consumer (`DumpService.WatchAsync`/`UnwatchAsync` are referenced
  only by their interface declaration and nothing subscribes to `IPipeClient.EventReceived`), so
  `interval_ms` having a 50 ms floor and **no ceiling** is a latent gap, not a defect.

---

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[BLANK-W5-2026-09-10] fix list`. Grep the tag; tags resolve across files.

#### ⛔ `implied_fix_safe`: 5 of 5 again

W2 **5/10**, W3 **4/6**, W4 **6/6**, W5 **5/5** — **twenty of twenty-seven** confirmed rows across
four waves carry a harmful or partly-harmful obvious repair.

#### ⛔ REFUTED — do not re-raise

- **WR-1** *"a cancelled noise-classification flags a GAMEPLAY class as engine package"*. Mechanism
  real, harm unreachable: commit `bea9009c` (2026-09-07) took the process-wide cancel flag out of the
  pipe path, and the only delivering trigger left is followed by a disconnect that resets every
  picker.
- **WR-2** — the WIRE auditor's own *"one new P3 instance"*: the 2026-09-07 cancelled-reply fix
  landed on three loops, and `find_instances` / `search_objects` never set `rset.aborted` while
  `Mimic.cpp:966-967` folds `truncated || aborted`. Harm unreachable for the same `bea9009c` reason.
  ⚠ **The contract mismatch itself is real and stays recorded as a latent gap**: the pipe publishes
  only `truncated`, and the mailbox folds an `aborted` its producer never arms.
- **SC-1** *"Denken's budget flag is the one that never fires"*. ⭐ **Settled by measurement on the
  real log corpus**: 4,315 `AnalyzeNativeFunctionProps` lines pulled from
  `%LOCALAPPDATA%\UE5CEDumper\Logs` across DQ7R, DumperTest and other titles — **0** hit the
  instruction budget, **0** hit the chunk window. The fourth verdict this sweep settled by reading
  the real artifact instead of arguing.

---

#### ⛔⛔ THE JUNE BLANK IS CLOSED — the whole sweep in one table

| wave | lines | raised | confirmed | HIGH | MED | LOW |
|---|---:|---:|---:|---:|---:|---:|
| W1 | 11,610 | 16 | 13 | 2 | 4 | 7 |
| W2 | 11,715 | 13 | 10 | 0 | 6 | 4 |
| W3 | 7,602 | 8 | 5 *(6, one cross-lens duplicate)* | 0 | 3 | 2 |
| W4 | 9,780 | 12 *(10 distinct)* | 6 *(+1 undecided)* | 0 | 5 | 1 |
| W5 | 9,744 | 8 | 5 | 0 | 1 | 4 |
| **total** | **50,451** | **57** | **39 distinct** | **2** | **19** | **18** |

Plus two **escalations** of recorded rows that are worth as much as new ones: `[W1-QUOTA-UNLIMITED]`
has a second entrance needing no user action (W3; this machine sits one preset below the trigger),
and FP1/FP2 are fixed on the pipe only — now traced one hop further, to the transports' own get-pose
calls (W2, W5).

**Nothing has been repaired.** Next, in order: **P1** (the pattern sweep — tool shipped, control
green), the remaining shapes, then **one fix pass grouped by shape across both blanks**, reading every
row's `implied_fix_safe` first.

### What this sweep does NOT cover

- **The `>2026-08-03` band** — 31,784 lines, 19.7%, also never inside an area audit. Larger per
  line than what W3 covers. Not planned here; it is the *next* blank.
- **The 4,648-line / 80-file hard core** from the audit #3 re-check (`Grausam.cpp` first) and
  the **3,409 lines / 31 files** of the audit #4 window that no later document names. Both are
  separate rows on the fix list and are **not** subsumed by this plan.

-----

## ⛔ THE SECOND BLANK — `[BLANK-AUG-PLAN-2026-09-10]` the 31,784 lines after audit #4 closed

**Status: PLANNED, NOT STARTED.** Planned while W4 of the June sweep was still running, at the
maintainer's direction, because the June sweep's confirmed defects fall into **repeating shapes**
and a fix pass that repairs a shape everywhere at once is far cheaper than one that repairs it
twice.

### What it is — measured, not estimated

```
uv run python tools/verify/blank_sweep.py --band aug months
uv run python tools/verify/blank_sweep.py --band aug clusters
```

**31,784 surviving production lines across 242 files (19.7% of the tree)**, authored after audit
#4's window closed on 2026-08-03. By author-month:

```
  2026-08     27516   86.6%  ##################################
  2026-09      4268   13.4%  #####
```

⭐ **86.6% is a single month**, and it is the month that followed audit #4 — heavy fix and feature
work. ⚠ **Audit #5's own fixes are inside this band**: #5 audited pre-2026-06-01 code and its
repairs were written in August, so the repairs have never themselves been audited.

⛔⛔ **THE ONE STRUCTURAL DIFFERENCE FROM THE JUNE BLANK, AND IT CHANGES THE PLAN.** `jun` is a
**closed** 32-day interval: sweep it once and it is done forever. `aug` runs to **HEAD** and
accumulates every commit made since — **sweep it and it starts refilling the next day.** A
one-shot area sweep of this band therefore has a shelf life. That is the argument for Track A
below being permanent machinery rather than another read-through.

| cluster | band | whole | files | band% | UNNAMED | notes |
|---|---:|---:|---:|---:|---:|---|
| APP-SHELL | 6,695 | 22,514 | 69 | 30% | **2,966 (44%)** | biggest; `CeLuaHygiene.cs` 742/864 |
| SCAN-CORE | 4,469 | 20,177 | 17 | 22% | 28 | `Ubel.cpp` 1,586 · `Genau.cpp` 840 |
| WIRE | 3,429 | 13,337 | 11 | 26% | 0 | `Fern.cpp` 1,232 · `Frieren.cpp` 797 |
| DLL-OTHER | 2,865 | 5,726 | 15 | **50%** | 130 | the only whole-file cluster |
| CE-BRIDGE | 2,471 | 9,359 | 17 | 26% | 70 | 5.5× its June size |
| AURA-GRAPH | 2,126 | 12,641 | 4 | 17% | 77 | |
| VALUESEARCH | 1,892 | 6,939 | 7 | 27% | 112 | |
| LIVEWALKER | 1,781 | 10,277 | 7 | 17% | 84 | |
| OBJTREE | 1,623 | 9,506 | 20 | 17% | 91 | |
| WIRE-DTO | 1,509 | 4,595 | 32 | 33% | **821 (54%)** | |
| TELEPORT | 1,360 | 13,593 | 17 | 10% | 116 | |
| EXPORT | 1,146 | 12,021 | 9 | 10% | 0 | |
| SNAPSHOT | 283 | 5,753 | 9 | 5% | 130 | |
| PIVOT-SPC | 135 | 3,319 | 8 | 4% | 122 | |
| **TOTAL** | **31,784** | **149,757** | **242** | 21% | 4,747 | |

⚠ **band% is 21% here against 38% in June**, so **thirteen of fourteen clusters get HUNKS**, not
whole files. Only `DLL-OTHER` (50%) is read whole.

---

### ⭐⭐ TRACK A — the PATTERN sweep, and it goes FIRST

The June sweep's confirmed defects are not independent bugs; they are **instances of a small number
of shapes**. Each shape can be searched for mechanically across the **whole tree** — not just this
band — which is both cheaper than reading and strictly more complete than any reader.

⛔ **Two of these are already on the fix list as gates.** That is the point: **a gate IS a permanent
tree-wide pattern sweep**, and it is the only form of this work that survives the band continuing
to grow. Build the gates first and Track B shrinks.

| # | shape (from the June sweep's confirmed rows) | mechanical search | status |
|---|---|---|---|
| **P1** | **computed and never published** — a fault flag, a cap, a refusal, a method tag. *The single most common shape.* | `tools/verify/pattern_p1.py`: **P1b** log calls whose message carries a degradation fact (225) + **P1a** result-struct members no transport names (15). ⛔ *This row first said `pipe_wire_parity.py` "already does this" — false: that tool measures the MIRROR (published, never read) and would miss four of P1's five confirmed instances, which never become reply keys at all.* | ✅ **SWEPT 2026-09-10** — 240/240 ruled, **7 confirmed, all LOW**, 1 refuted; see `[PATTERN-P1-2026-09-10]` below |
| **P2** | **serializer drops a legitimate value** — `WhenWritingDefault` vs a non-`default(T)` initializer | JSON contexts × property initializers | ✅ **REGISTERED 2026-09-10** in the fix-pass commit that repaired both instances (`[W1-QUOTA-UNLIMITED]` fixed; `AobUsageFile.Version` marked `Never`). `tools/check_json_default_ignore.py`, selftest 7/7, tree now clean. Built and measured earlier as a detector; see `[PATTERN-P2-2026-09-10]` below. |
| **P3** | **fix landed on 1 of N transports** — a contract stated at a function, honoured by one of three callers | every function with an optional out-param → do `Fern` / `Mimic` / `Frieren` all pass it? | ✅ **SWEPT 2026-09-10** — 112/112 ruled, **6 confirmed (2 MED · 4 LOW)**, 0 refuted; see `[PATTERN-P3-2026-09-10]` below. Tool: `tools/verify/pattern_p3.py`, five axes, control 7/7. ⛔ *This row first said "new gate" — wrong: twins legitimately differ (a pipe-only feature, an exporter that does not need a field), so P3's legitimate population is NOT empty and it is a SWEEP, like P1. It was also widened from "transports" to "twins": the sweep found the same shape between code-path arms, exporter siblings and callers of one function.* |
| **P4** | **`init`-only member absent from a copy path** | types with a `Copy*From` method → members it never assigns | ✅ **SWEPT 2026-09-10** — 44/44 ruled, **4 confirmed (1 HIGH · 2 MED · 1 LOW)**, 0 refuted; see `[PATTERN-P4-P7-P8-2026-09-10]` below. All of `LiveFieldValue`'s own `init` members; it has the only copy path that has any (`SpcQueryViewModel.CopyGroupCellsFrom` has none). ⚠ The population missed 10 of 54 members; the one that matters (`StructDataAddr`) was found by reading. |
| **P5** | **cap conflated with deadline/cancel** | `deadlineHit =` assignments and `>= maxResults` sites | ✅ **SWEPT 2026-09-10** — 86/86 ruled (35 DLL/pipe · 29 UI · 22 UI supplement), **2 confirmed, both LOW**, 1 refuted, 1 overridden to recorded; see `[PATTERN-P5-2026-09-10]` below. Tool: `tools/verify/pattern_p5.py`, control 6/6; its UI axis first missed 36 flag reads, now fixed. ⚠ *This cell first said "partly covered by `docs/todo.md:1314`", a line that never held a P5 row. The value scan's cap-in-`deadline_hit` is filed nowhere, and **needs no filing**: its one consumer names the cap and gives the cap's remedy.* |
| **P6** | **control outlives its backing session** | panels that hand an address to the live game vs those comparing `GameSessionId` | ✅ **REGISTERED 2026-09-11 (fix pass B14)** — `tools/check_session_gate.py`, selftest 5/5; 20 snapshot-address handoffs, all 20 gated since B14 gated Class Pivot's 4 in the same commit. See `[PATTERN-P6-2026-09-10]` below. |
| **P7** | **warning only on the manual path** | a status set in `X()` and not in its `X*QuietAsync` sibling | ✅ **SWEPT 2026-09-10** — 5/5 ruled, **0 new**: the tree-wide residue is the one recorded instance (Teleport's pose poll). Every other auto path runs its manual path's own code. See `[PATTERN-P4-P7-P8-2026-09-10]` below. |
| **P8** | **repaint never fires** — no `[ObservableProperty]`, or assigned *after* the property whose `[NotifyPropertyChangedFor]` was to repaint it | AST over the VMs | ✅ **SWEPT 2026-09-10** — 9/9 ruled, **1 confirmed (LOW)**, 0 refuted, plus `[W1-CONTAINER-STALE]` widened to `ValueTooltip`; see `[PATTERN-P4-P7-P8-2026-09-10]` below. Tool: `tools/verify/pattern_p8.py`; 3 of its 9 rows were name-collision artifacts (limit recorded in its header). |

⚠ **P9 — "a promise in a status line the code did not keep"** has no mechanical form and stays a
reading job. It is the reason Track B still exists.

⭐ **Run Track A against the WHOLE TREE, including the June band.** June was swept by *readers*;
a pattern matcher will reach instances a reader's attention did not, and the June band is now the
best-labelled corpus we have for validating each matcher (every confirmed row is a known positive —
**a matcher that does not re-find its own June instances is broken**, which is the red-before-green
control for this work).

---

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): PATTERN-P1-2026-09-10. Grep the tag; tags resolve across files.

#### ⭐⭐ The result: P1's tree-wide residue is ALL LOW — the pattern sweep BOUNDED the shape

**196 of 240 rows (82%) are fine** — published by another route, log-only by genuine constraint, or
not a degradation at all — and **the seven survivors are all LOW**. Every P1 instance of MED or
HIGH severity in this tree had already been found by the June area sweep.

That is the two-track design working as intended, and it is worth stating as a method result: **the
area sweep finds the severe instances, because a reader follows consequences; the pattern sweep
proves the shape is bounded, because a matcher cannot skip a row.** Neither substitutes for the
other. What P1 bought is not seven more defects — it is the right to say *there is no eighth serious
one hiding in a log line*.

⚠ **And the adjudicators did not simply follow the brief's steer.** The SCAN brief called Radar's
*"skipping TArray with Num=%d"* (`Aura.cpp:7770/7817`) a **strong candidate**. It was ruled
`NOT-A-DEGRADATION`, correctly: the guard fires only on `Num < 0` or `Num > 10,000,000`, which the
in-code comment classifies as freed memory or an `OptionalProperty` misread as a `TArray` — there is
no real value inside such a header to lose. **My steer was wrong and the agent overruled it with the
code**, which is the behaviour the brief asked for.

---

#### The fix list — 7 rows, all LOW, none repaired

1. ✅ **`[P1-GENAU-ABORT]`** (FIXED IN SOURCE 2026-09-12, batch L01) `Genau.cpp:567` (+ `:751`, `:2304`). Three sweeps poll
   `Tot::Requested()` and each spends its abort on a log line, then returns a result that reads as
   "nothing found" — `DataScanGObjectsCandidates` (void), `FindGObjectsStaticStruct` and
   `FindGNamesByStringRef` (both return 0). `bScanCancelled` never sees them, so `UE5_Init`'s latch
   guard (`Frieren.cpp:583`) can **latch a partial init after a per-command cancel** — and GNames
   cannot be rescanned afterwards. ⚠ Fix shape: record the abort **at the bail** as an out-flag and
   OR it into `bScanCancelled`; never re-derive it from `Tot::Requested()` later.
   ✅ **FIXED IN SOURCE 2026-09-12, the recorded shape** (batch L01, with `[A2-GNAMES-PTRSCAN-ABORT]`).
   - **Each abort is recorded at its bail.**
     - `DataScanGObjectsCandidates`, `FindGObjectsByDataScan`, `CollectGObjectsCandidates` and
       `FindGObjectsStaticStruct` take an optional `bool* outCancelled`.
     - The two GNames tiers set `s_gnamesReport.cancelled`. `FindGNames` resets that report before
       calling them, and `FindAll` already ORs it into `bScanCancelled`.
   - **Inside `FindAll`**, the data-scan fallback feeds `s_gobjectsReport.cancelled`.
   - **After `FindAll`**, `UE5_Init`'s two recovery sweeps (static struct, then heap candidates) OR their
     aborts into `ptrs.bScanCancelled`. That is the predicate the latch guard reads, and until now it
     could never see them.
   - ⛔ `ExtraScanGWorld`'s bail is left out. That is the recorded harm: it would refuse a complete init
     over a non-critical pointer.
   - **Tests, red first:**
     - a `GENAUABORT` block in dll_core_test. Each sweep, run with a pending cancel over the test exe's
       own sections, records its abort; an uncancelled candidate sweep and pointer scan are the
       controls.
     - A source pin on Frieren's recovery, since no test target compiles Frieren.cpp.

     6/6 mutants killed; dll_core_test 249/249; UI 5149/5149.
   - ⚠ **Survivor by construction:** `FindGObjects`' call site. A pending cancel is always recorded by the
     tier-1 AOB scan first, so no deterministic test reaches the fallback's bail alone.
   - ✅ **Review 5 follow-up 2026-09-12** (of 785b1730: two LOW, both CONFIRMED).
     - **Two sweeps had no uncancelled control.** `FindGObjectsStaticStruct` and `FindGNamesByStringRef` were
       checked only with a cancel pending. A bail store hoisted above its poll, set on EVERY call, passed every
       test, and on a real game it would refuse the init latch on every scan. Both now have an uncancelled
       control, red against exactly that hoist; 2/2 mutants killed; dll_core_test 279/279; UI 5187/5187.
     - **Live check L40 could not work.** A UI disconnect never cancels `UE5_Init` (its thread is unbound, and
       the monitor cancels only an in-flight command). L40 now says so and keeps only its control live.
2. ✅ **`[P1-ENUMNAMES]`** (FIXED IN SOURCE 2026-09-12, batch L02) `Genau.cpp:5476`. When `DetectUEnumNames` fails it latches
   `bUEnumNamesFailed` for the process, and **no exit publishes it**. `list_enums` then answers `ok`
   with every UEnum's entries empty, and the USMAP and CE exports ship without enum names — none of
   them saying why. ⛔ **Partly harmful as filed**: publishing the permanent-fail latch unconditionally
   is wrong, because `ForEach`'s void abort (`Aura.cpp:1467`) lets a *cancelled* detection latch FAILED.
   ✅ **FIXED IN SOURCE 2026-09-12, the unharmful half first** (batch L02).
   - **`Aura::ForEach` returns `bool`:** false when a cancel cut the walk short. Every other caller ignores
     it, as before.
   - **`DetectUEnumNames` does not latch on a cancel.** If any candidate search was cut short it returns
     false and touches neither flag, so the next enum lookup retries. Only a search that ran to completion
     latches FAILED.
   - **Then the real failure is published.**
     - `list_enums` carries `enum_names_failed`.
     - The UI's `ListEnumsDetailedAsync` carries it with the long-ignored `truncated`. It is a default
       interface member, so fakes are untouched.
     - The USMAP export's progress line names both: "enum member names are unavailable on this build …" and
       "the enum list was cut short …".
   - **The widening.** Under the latch, `GetEnumEntries` no longer claims "truncated read, retry pending"
     (false there, and unthrottled: one line per enum field per walk).
   - **Tests, red first:**
     - dll_core_test: a cancelled ForEach says so, and a cancelled `DetectUEnumNames` latches nothing, so the
       next, uncancelled search really runs and, finding nothing, latches FAILED itself. (Before the fix it
       could not: the FAILED latch also sets `bUEnumNamesDetected`, and the next call returned true at its
       first line.) An uncancelled ForEach is the control.
     - The parse, and the export note.

     5/5 mutants killed; dll_core_test 253/253; UI 5152/5152.
   - ⚠ **Survivors by construction:** Fern's key, which no test target compiles, and Ubel's quieted
     warning, which is log-only.
   - ✅ **FIXED 2026-11-02 as `[CEXPORT-ENUMNAMES-NOTE]`** (see the census). As found: **Not in this row:** the CE
     exports' per-field enum dropdowns still come back empty under the latch
     with no note. They read the entries from the walk, not from `list_enums`.
   - ✅ **Review 5 follow-up 2026-09-12** (of 7e5a71fc: one MED, CONFIRMED by both skeptics, and four LOW).
     - **MED, a regression L02 introduced.** A cancelled `DetectUEnumNames` sets neither flag, and
       `ResolveEnumValue` ignored its return. It read on with the DEFAULT Names offset and format, and cached
       that answer, which nothing erases. On a UE5.6+ game every enum the cancelled walk touched kept an empty
       table for the process, and `enum_names_failed` stayed false. Before L02 the cancel latched FAILED,
       which cached nothing. Now `ResolveEnumValue` reads and caches nothing until detection has run to
       completion, and `GetEnumEntries` treats that as the retry it is.
     - **The USMAP warning was a passing progress line,** overwritten one round-trip later. The export ended
       on a bare "USMAP exported". `GenerateUsmapAsync` now collects it (`EnumWarning`), and the final status
       and the log carry it.
     - **Test gaps:** the parse test set both flags (a swapped key passed), and nothing pinned the export's
       use of them. The survivors list above was wrong to omit it.
     - **Live check L41** asked one game for both halves, which need opposite games. It is split.
     - **Tests, red first:**
       - dll_core_test: a cancelled lookup caches nothing, against a control where a completed detection
         does cache;
       - the export's warning, through a stub that reports a FAILED latch, and a healthy control;
       - a per-flag parse theory.

       5/5 mutants killed; dll_core_test 277/277; UI 5187/5187.
     - ⚠ **Survivors by construction:** `GetEnumEntries`' quiet branch (log-only), and the
       MainWindowViewModel status line (no export harness).
3. ✅ **`[P1-UPROP-DELEGATE]`** (FIXED IN SOURCE 2026-09-12, batch L06) `Ubel.cpp:4697`. The UProperty-mode (UE4 < 4.25) delegate-array arms
   still **drop the readers' refusal `error`** — commit `e16d2052` fixed exactly this on the FProperty
   arm, and that arm's comment calls the old behaviour a defect in so many words. ⭐ **P3 at the
   code-path level**: a fix that reached one of two twins. ✅ **The only fully SAFE fix in the batch**:
   copy the two shipped, verified `else if (!r.ok && !r.error.empty())` branches into the UProperty
   arm.
   ✅ **FIXED IN SOURCE 2026-09-12, exactly that** (batch L06). Both UProperty-mode arms (Phase J unicast,
   Phase K multicast) now write the reader's refusal into the field's value, as their FProperty twins do.
   **Red first:** dll_core_test walks a fake UProperty-mode class (`bUseFProperty = false`). Its two array
   UProperties carry 20-byte inners, neither 16 nor 24, so both readers refuse, and each field must now name
   its refusal. 2/2 mutants killed; dll_core_test 283/283; UI 5195/5195.
4. ✅ **`[P1-WALK-UNREADABLE]`** (FIXED IN SOURCE 2026-09-12, batch L07) `Ubel.cpp:3981`. `WalkInstance` knows the object is gone
   (`IsAddrReadable` false, logged *"not readable (freed?)"*) and returns an `InstanceWalkResult`
   carrying **only `addr`** — no `stale`, no error. Live Walker shows a silently blank grid.
   ⚠ Fix shape: a **distinct** `unreadable` key in both lean and full replies, **not** folded into
   `stale` (which means something narrower).
   ✅ **FIXED IN SOURCE 2026-09-12, in that shape** (batch L07, with `[A4-REROOT-STALE-WARNING]`).
   - `InstanceWalkResult.unreadable` is set at the readability bail. Fern sends `unreadable`, like `stale`,
     in BOTH lean and full replies, as its own key.
   - The UI parses it (`IsUnreadable`). Live Walker says "⚠ This object is no longer readable (freed?)", and
     never retries fill-gaps on it.
   - **Tests, red first:** a dll_core_test walk of a reserved, uncommitted page (a readable control), the
     parse, a Fern pin that the key is not lean-gated, and the VM status. 6/6 mutants killed; dll_core_test 287/287; UI 5204/5204.
5. ✅ **`[P1-SPARSEDELEGATE-REFS]`** (FIXED IN SOURCE 2026-09-12, batch L08) `Aura.cpp:3966`. Find References silently drops sparse-delegate
   bindings whose InvocationList cannot be located and reports a complete, clean sweep
   (`deadline_hit=false`) — so when that binding was the only reference, Live Walker says *"No
   references found — likely held by a non-reflected pointer"*, blaming the game for our gap. An
   aggregate channel already exists (`ContainerScanStats`).
   ⚠ *Widened 2026-09-10 (`[PATTERN-P5-2026-09-10]`): the same hint also prints on a PARTIAL scan,
   i.e. `deadline_hit=true` from a deadline or a worker fault (`LiveWalkerViewModel.cs:2694`). One fix
   covers both: never blame the game unless the scan was complete.*
   ✅ **FIXED IN SOURCE 2026-09-12, both paths** (batch L08).
   - The DLL counts the unreadable delegates into the aggregate channel,
     `ContainerScanStats.sparseUnlocated`, and the reply publishes it as `scan.sparse_unlocated`.
   - The UI parses it, and `IsComplete` honours it.
   - The empty-result status blames the game only after a COMPLETE scan: no deadline, no faulted worker,
     no unreadable delegate. Otherwise it says what was missed.
   - A non-empty result names the unreadable delegates too.
   - **Tests, red first:** a dll_core_test sweep over a planted sparse-delegate map (two unreadable
     delegates and one readable one; exactly two counted), the parse, a Fern pin, the status rule, and
     both Live Walker status lines. 9/9 mutants killed; dll_core_test 291/291; UI 5212/5212.
6. ✅ **`[P1-SEETHRU-NOPRODUCER]`** (FIXED IN SOURCE 2026-09-12, batch L05) `Schlacht.cpp:361` (+ `:443`). On a build missing
   `SetActorHiddenInGame`, `LineTraceSingle` or `KismetSystemLibrary`, or when a hit cannot be
   resolved to an actor, See-through does **nothing at all** — and Tick still ends `STR_OK` with
   `hasTarget = true`, so the card reads **"Active — nothing blocking the view"**. The header already
   defines `STR_ERR_REFLECTION` for exactly this case. ⛔ Partly harmful as sketched; the right shape
   is to refuse at enable (`-3` from `SetEnabled`), which reaches all three exits through the return
   code.
   ✅ **FIXED IN SOURCE 2026-09-12, in the recorded shape** (batch L05).
   - `SetEnabled(true)` asks `ProbeProducers` whether the build can hide anything: `LineTraceSingle` on
     the KismetSystemLibrary CDO (with its `OutHit`), and `AActor::SetActorHiddenInGame`.
   - If either is missing it returns `STR_ERR_REFLECTION` (-3) BEFORE a worker starts. The pipe's `state`,
     the mailbox result (the CE script shows the error and unticks) and the `code` on every later poll all
     carry it.
   - The card reads "Unavailable — not supported on this game build", with no retry offer (unlike the hook
     refusal: this one is the build).
   - ⬜ **Not in this row:** a hit that resolves to no actor is per-tick. It keeps its one-shot warning in
     `CollectOccluders` (`[SEETHRUNOOP]`).
7. ✅ **`[P1-SEETHRU-GIVEUP]`** (FIXED IN SOURCE 2026-09-12, batch L05) `Schlacht.cpp:626`. After the 5-minute restore give-up
   (`PENDING_RESTORE_MAX_MS`) the card still promises *"Click back into the game and they
   reappear"* — `hidden_count > 0` with `active = false` means both "restore pending" and "restore
   abandoned", and the pipe cannot tell them apart. The log names the real remedy; the card does not.
   ✅ **FIXED IN SOURCE 2026-09-12** (batch L05).
   - The give-up branch records `restoreAbandoned`, and every `SetEnabled` clears it (either direction
     re-decides).
   - `GetStatus` and the pipe publish `restore_pending` (the waiter is running) and `restore_abandoned`,
     both additive.
   - The card keeps "click back into the game and they reappear" for a pending restore. For an abandoned
     one it gives the log's remedy: turn See-through on and off again with the game running.
   - **Tests, red first:**
     - the VM: the -3 refusal, the abandoned card, and a pending control;
     - the parse;
     - source pins for `Schlacht.cpp` and `Fern.cpp`, which no test target compiles.

     With `[P1-SEETHRU-NOPRODUCER]`: 9/9 mutants killed; UI 5183/5183. The real `UE5Dumper` build compiles both
     DLL halves.

`implied_fix_safe`: **5 of 7** unsafe or incomplete; one fully safe (#3), one mostly safe (#7).
⭐ **The one fully safe fix is the one that copies an already-shipped, already-verified fix** — which
is itself a useful rule for the fix pass.

#### ⛔ REFUTED — do not re-raise

- **P1X-1** *"a failed override save is dropped and the reply still says `persisted: true`"*. The
  shape is real — `Fern.cpp:1832`/`:1878` publish `data["persisted"] = persist`, which is the
  *request* flag echoed back, unrevisited since `2c6b7e54` — but the failure trigger is asserted, not
  demonstrated, and `Flamme.h` documents both savers as *"Never throws"*. Route 5 + P1-b.

#### Widenings to rows already recorded

- ✅ **`[W5-OFFSETS-UNMEASURED]` has a latent stale-TRUE.** (fixed with the row in batch L15: both give-ups store false, and `UE5_Shutdown` resets all three) The two early returns in
  `ValidateAndFixOffsets` (`:3459`, `:3859`) rely on `bOffsetsValidated`'s *initial* false and never
  store false, and `UE5_Shutdown` never resets `bOffsetsValidated`, `bOffsetsProbeRan` or
  `g_offsetsFallbackReason`. A second `UE5_Init` (CE Disable → Enable) taking an early return after a
  validated run would report **`validated = true` alongside a non-empty `fallback_reason`, over
  default offsets**. Practically unreachable today; ⬜ store false explicitly in the same fix.
- ✅ **`[W4-STRIDE-TENTATIVE]`'s fix must reset at entry** (done, batch B27: the verdict and the layout are reset at the top of `DetectItemSize`). `DetectLayout`'s early returns (`:1061`,
  `:1077`) fire before `s_layoutMode` / `s_itemObjOffset` / `s_itemSize` are touched, so on a re-init
  (heap-fallback loop `Frieren.cpp:299`, restore `:349`, `apply_rescan` `Fern.cpp:5215`)
  `item_layout_mode` can describe a **previous** candidate.
- ✅ **Done 2026-12-29; in build 3839.** **Two stale comments**, wording only: `Genau.cpp:4277-4283` (G7) still says `apply_rescan`
  "flips NO→YES", impossible since the G3 gate (`Fern.cpp:5231-5250`); and `Ubel.cpp:6080` labels
  `supported=false` *"UE < 5.0 unsupported"* when its only producer is now a key-shape probe that
  fires on any version. ✅ The label half was fixed by `[R7-A-01]` (2026-09-24): it now reads "storage layout not
  decoded on this build", which covers both producers.

---

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): PATTERN-P3-2026-09-10. Grep the tag; tags resolve across files.

#### ⭐⭐ The method result: a WRITTEN twin contract is what decides P3, in both directions

Every one of the six confirmed rows has **a written statement that the two places are twins**, and one
of them breaks it: Y11's doc names "two paths" and Y16 names the CE form as the third; `GroupMatch`'s
width helpers say they *mirror SnapshotNumeric's declared-type set*; the invoke dialog's
`IsEmptyOnlyParam` groups FString with the opaque family; `PropertyScoringTable`'s doc says delegates
count as non-value; the SDK's container-inner map already mirrors five scalar arms; `860245b0` says
guessed fields are excluded from *all* exports.

And the 34 `LEGITIMATE-DIFFERENCE` rulings were decided by written statements too — a documented
pipe-only command, `Mimic.h`'s definition of `LI_OUT_TRUNCATED`, a transport that says it cannot
carry a fact. **Where the relationship is written down, P3 is decidable; where it is not, the tool's
pairing was usually noise.** That is also why the fixes in this batch are the safest of the whole
sweep: when the twin contract is explicit, "copy the fix into the twin" has something to be checked
against.

---

#### The fix list — 6 rows, none repaired

**MED**

1. ✅ **`[P3-INVOKE-Y11-CEFORM]`** (FIXED IN SOURCE 2026-09-11, batch B06 — see the fixed note at the end of this item) `InvokeScriptGenerator.cs:553`. Three invoke paths build the same
   ProcessEvent params from the same `FunctionInfoModel`. **FIRE** has audit #5's Y11 unwritable-param
   gate (`ParamBufferBuilder.TryValidateScalar` + `IsEmptyOnlyParam` / `IsRefusedParam`, called at
   `InvokeParamDialog.cs:664`); the **interactive CE invoke form does not** — an FText param is sent
   zeroed, and a typed container or delegate value is written as a raw int32. Y11's own doc says
   "two paths"; Y16 already names this form as the third.
   ⚠ **Safe only through the SHARED predicates**, never a hand-copied type list — the twin shares the
   contract (same params, same zero-filled buffer, same ProcessEvent), so the fix is to call what FIRE
   calls.
   ✅ **FIXED IN SOURCE 2026-09-11, through the shared predicates** (batch B06, one commit with
   `[P3-INVOKE-STRUCT-FSTRING]`).
   - **The form's FIRE handler** now opens with a gate, `InvokeScriptGenerator.AppendUnwritableParamGate`,
     classified by `ParamBufferBuilder.IsRefusedParam` / `IsEmptyOnlyParam`, the calls FIRE makes.
     - An FText is refused whatever the box holds.
     - An empty-only type (TArray/TMap/TSet, delegates, TFieldPath, TOptional, the layout-less
       struct) is refused only when the box holds typed text.
     - It runs BEFORE the idle wait and the zero-fill, so a refusal sends nothing. It bails the way
       the busy-mailbox bail does: says so, leaves the form open, no untick.
   - **Only the TEXT test is Lua** (`_isZeroDefault`, the twin of `IsZeroDefaultText`), because
     the text is typed at FIRE time. Its exact spelling is pinned and was run through a Lua
     interpreter against that predicate's cases, 16/16.
   - **The write loop** skips every `IsUnwritableParam` type, so the zero-fill is the value sent.
   - **The labels** say so up front: `CANNOT BE SENT` / `EMPTY ONLY`.
   - **Tests (red first):**
     - `InvokeScriptTests.CeForm_WritesAParamExactlyWhenFireWould`: parity over 34 type names,
       with 10 red (every non-struct unwritable type).
     - The gate, the FText refusal and the predicate spelling: 8 red.
     - The controls (scalars, pointer, in/out FString not gated) were green throughout.
   - ✅ **Review follow-up 2026-09-11 (adversarial review of d8a7f44f + d5e9148d + 9abc03c8: 8 survived, 1 refuted).**
     - **Copy AA Script, the third path, had no gate:** a typed TFieldPath / TOptional value was
       baked as a raw int32, and this row's doc claimed the helper refused them. The dialog now runs
       `TryValidateInputsForInvoke` (FIRE's shared predicates) before generating.
     - **The gate's Lua was pinned by substrings only.** `CeForm_TheEmptyOnlyGate_IsWellFormedLua`
       and `CeForm_TheFTextRefusal_IsOneWellFormedStatement` now pin its shape.
2. ✅ **`[P3-SNAPNUM-ENUM]`** (FIXED IN SOURCE 2026-09-11, batch B12) `SnapshotNumeric.cs:17` (+ `Render` `:169`). No `EnumProperty` arm, so
   every enum field captured since **AB14** made enums scannable gets `numeric_value NULL`: every SPC
   numeric predicate and every Group Match slot skips it, and the grid shows raw hex. The DLL side
   (`Radar.cpp:287` `kNumericAll`, `:407` EnumProperty→UInt8) and snapshot *capture* both have it; the
   C# decoder does not. Reachable under the non-default `NumericAll` capture scope.
   ⭐⭐ **This is the ROOT of `[W2-GROUPMATCH-ENUM]`.** `GroupMatch.WidthBytes`' own header says it
   *mirrors SnapshotNumeric's declared-type set* — so the W2 row is the mirror of this one, and fixing
   `WidthBytes` alone (which W2's refuter already showed is unsafe in isolation) would leave SPC
   broken. ⬜ **Fix order: SnapshotNumeric first**, then the Group Match mirror.
   ✅ Safe on its own: an `EnumProperty` arm in `TryFromHex` **and** `Render`, decoding unsigned at the
   captured `byteLen` (the DLL always stores 1 byte, `Radar.cpp:407`).
   ✅ **FIXED IN SOURCE 2026-09-11, exactly that shape** (batch B12, one commit with `[W2-GROUPMATCH-ENUM]`).
   - Both `TryFromHex` and `Render` gained an `EnumProperty` arm. It reads the zero-extended
     little-endian value at the captured length, so an enum is never `-1`.
   - **Tests, red first:** `TryFromHex_DecodesAnEnumUnsigned` (3) and
     `Render_ShowsAnEnumAsItsNumber_NotRawHex` (2).
   - ⚠ **Known limitation, a decision for this row** (the review of 25904d02). Corrected by the
     review of f023a35a, which found three claims in the first version of this note wrong.
     - `numeric_value` is decoded once, at insert. A NumericAll snapshot captured between ab0fd6a6
       (2026-08-19, when enums became capturable) and B12 keeps it NULL for its enum rows.
     - The grid shows their numbers, because `Render` decodes the stored hex. The NUMERIC readers
       still skip them: SPC's numeric predicates (Increased / Decreased / Exact / Between / ≥ / ≤),
       Group Match's absolute and Increased / Decreased slots, Diff direction, and Class Pivot's
       change Discovery (its ↑/↓ arrow and its ranking read `numeric_value`; the row still appears,
       because its HAVING clause compares hex). Changed / Unchanged compare `hex` and are unaffected.
       (Discovery was missing from this list until the review of 31f79d66.)
     - Not backfilled, by choice. The hex IS present, so a one-time UPDATE, or a lazy decode where
       `numeric_value` is NULL at the load sites, would work; neither was done.
     - ⚠ The first version claimed "SPC runs in SQL, so a read-time fallback could not cover it"
       (false: the load sites decode rows in C#), and cited a "recapture, not migrate" policy plus the
       build-1827 precedent. That policy is about schema bumps, and at build 1827 the rows were
       ABSENT rather than undecoded (`docs/archive/dev-log-2026-07-pre-build-2200.md`); neither
       covers a derived column.
     - Until a backfill lands: take fresh snapshots.

**LOW**

3. ✅ **`[P3-INVOKE-STRUCT-FSTRING]`** (FIXED IN SOURCE 2026-09-11, batch B06) `ParamBufferBuilder.cs:353`. On the FIRE path a **top-level**
   string param goes through `InvokeStringParam` and the DLL builds the FString by value — but an
   FString-family **struct sub-field** takes the scalar route and is written as a raw int32 over
   `FString.Data`: a third hole beside Y11-OPAQUEDROP, and a code-path twin inside one builder.
   ✅ Safe with one caveat: refuse a *non-empty* string member in `TryValidateStructSubFields`; an
   all-zero FString `{null,0,0}` is the valid empty and must still pass.
   ✅ **FIXED IN SOURCE 2026-09-11, exactly that shape.**
   - `TryValidateStructSubFields` refuses any typed text in a string member, named. The comparison
     is UNTRIMMED, because a space is a string too.
   - The empty box passes.
   - `WriteStructParam` leaves a string member zeroed, so a caller that skips the gate drops the
     text instead of stamping an integer over `Data`.
   - The dialog maps a cleared (null) string box to `""`, not `"0"`: the gate would read `"0"` as
     the text "0".
   - `TryValidateScalar` is unchanged. It still accepts strings, because a TOP-LEVEL string is built
     for real (`Y11_StringAndPointerParamsAreStillAccepted` stays green).
   - **Tests:** `AuditL11HonestyTests.StructFString_*`.
     - All three string types, the texts `42` / `0` / space, and the write-never pin: 7 red first.
     - The empty-member control was green before and after.
   - ✅ **Review follow-up 2026-09-11 (adversarial review of d8a7f44f + d5e9148d + 9abc03c8: 8 survived, 1 refuted).** Copy AA Script still baked a struct's string members as CE-allocated FStrings,
     including inside an OUT struct, where the callee's assignment frees memory UE never allocated.
     `CollectBakedValues` now skips them (the zeroed slot is the empty FString, as FIRE leaves it),
     and typed text is refused by the gate above. Pinned from the source (red first).
4. ✅ **`[P3-SCORING-MCDELEGATE]`** (FIXED IN SOURCE 2026-09-12, batch L33: the UE4 name added to the set, and nothing more; red first) `PropertyScoringTable.cs:397`. `IsNonValueType` holds
   `DelegateProperty`, `MulticastInlineDelegateProperty` and `MulticastSparseDelegateProperty` and
   misses the **UE4 ≤ 4.22** name `MulticastDelegateProperty`, so old-UE4 delegates escape the
   non-value penalty the map's own doc (`:394-396`) says they get. The calibration games are all 4.23+,
   which is why nobody saw it. ✅ Safe: one name, a private predicate, one consumer.
5. ✅ **`[P3-SDK-INNERS]`** (FIXED IN SOURCE 2026-09-12, batch L04) `SdkExportService.cs:334`. The scalar path (`MapCppDeclCore` `:278-303`)
   spells `TSoftClassPtr<>`, `TLazyObjectPtr<>`, `FScriptDelegate` and `FFieldPath`; the
   container-inner map declares all four as `uint8_t`. ⚠ Partly safe: copying the four scalar arms is,
   the rest of the finding's sketch is not.
   ✅ **FIXED IN SOURCE 2026-09-12** (batch L04): the four scalar arms, copied, and nothing more.
   - A container inner of `SoftClassProperty` or `LazyObjectProperty` now spells what the scalar path
     spells, with its class when the walk carries one.
   - So does a `DelegateProperty` or `FieldPathProperty` inner.
   - **Red first:** an Array of each, an Array carrying its class, a Map value and a Set element.
6. ✅ **`[P3-SDK-GUESSED]`** (FIXED IN SOURCE 2026-09-12, batch L04) `SdkExportService.cs:561`. CE XML (`:2178`) and CSX (`:102`) both skip
   Live Walker's **Guess?** rows; the SDK header export declares them, and their `?0x…` names **do not
   compile**. The contract is written: commit `860245b0` — guessed fields are *"excluded from all
   exports"*. ✅ **Safe and measured**: filter `!f.IsGuessed` in `EmitClassHeaderFromLive`. Confined to
   the live path; the schema path (`walk_class`) can never see guessed rows.
   ✅ **FIXED IN SOURCE 2026-09-12, the recorded safe fix** (batch L04).
   - `EmitClassHeaderFromLive` filters `!f.IsGuessed`, so a guessed row's bytes become padding, as they do
     in CE XML and CSX.
   - **Red first:** a header over a class with a `?0x…` row.
   - With `[P3-SDK-INNERS]`: 5/5 mutants killed; UI 5176/5176.

`implied_fix_safe`: **4 safe or safe-with-caveat, 2 partly** — the safest batch in the sweep, for the
reason given above.

#### Widenings to rows already recorded

- ✅ **`[W2-GROUPMATCH-ENUM]`** — its root is `[P3-SNAPNUM-ENUM]`; fix that first. (Both done 2026-09-11, batch B12.)
- ✅ (done in B23) **`[W5-CEXML-FSTRING]` should also carry `TextProperty`.** `MapInnerTypeToCeField` has no FText arm
  either: `TArray<FText>` becomes a group placeholder and an FText map value leaves an empty folder.
  Low value (`:2581` notes FText has no clean CE encoding) — fold into that row's fix.

#### Leads — noticed while reading, NOT verified, NOT filed

- ⬜ **CE XML scalar `DelegateProperty`** — `MapCeField` has no arm for it, so a **bound** single-cast
  delegate (which `Ubel` stamps with `ptrValue`, making it navigable) becomes an empty placeholder
  folder — the very outcome `MapCeField`'s own comment (`:3966-3973`) calls a defect for pointer types.
  A code-path twin with no mechanical form.
- ✅ **FIXED 2026-11-02 as `[LEAD-DT-EXPORT-64ROWS]`** (see the census). As found: **DataTable exports stop at 64 rows
  with no note** (P1/P7, not P3). `DataTableRowData` is a fixed
  64-row page (`IDumpService.cs:125`) while `DataTableRowCount` is the true total, and
  `BuildContainerLimitWarning` (`LiveWalkerViewModel.cs:1993-2015`) checks only Array/Map/Set — so
  *Copy CE XML* and *Export CSX* both export at most 64 rows of a larger DataTable silently. Audit #5's
  V8 fixed the Live Walker badge for this path, not the export note. **Checked only by grep.**

#### What the adjudicators measured about the tool — and the one fix it forced

- ⛔ **A recall bug, found and fixed.** The type-map axis matched braces with a bare counter;
  `SdkExportService` emits C++ source full of `"{"` / `"};"` literals, so one method's body swallowed a
  later one — spotted because `EmitClassHeaderFromLive`, which has no type switch, inherited
  `MapFunctionParamType`'s exact lacks-list. The same bug run the other way (an unbalanced `"}"`
  literal) would end a body early and **hide** a map. Fixed with a literal- and comment-aware scanner,
  then **measured**: 29 rows → 28, the one removed row was the fabricated one, **none added, none
  changed**. No map had been hidden; the adjudicated bound stands. Control 7/7 after the fix.
- The validity axis **inverts reality** for flags published through a renamed cache global; consumers
  over-reports four ways (43 of its 57 rows were gaps against an exporter that is not a live-value
  twin); tags over-counts shared callees and pipe-only commands. All four are now in the tool's header.

---

> 📦 **Archived 2026-09-26:** `[PATTERN-P2-2026-09-10]` (P2's measurement and its applied fix)
> moved byte-identical to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md). It was the one Track A write-up whose findings
> are all closed; P1, P3, P4/P7/P8, P5 and P6 each still hold a kept backlog row or an unfiled lead.

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PATTERN-P6-2026-09-10]`. Grep the tag; tags resolve across files.

#### ✅ P4 / P7 / P8 SWEPT 2026-09-10 `[PATTERN-P4-P7-P8-2026-09-10]` — 58/58 ruled, 5 confirmed (1 HIGH · 2 MED · 2 LOW), 0 refuted

Two adjudicators ruled every row, one per batch. Each defect candidate then went to an adversarial
refuter, which defaults to REFUTED; none was refuted. `[P4-OTHER-INSTANCE]`'s branch guard and
navigation path were then re-read by hand. These are source reads only: nothing was built, launched
or measured, because CE and a game were in use by another session. **None of the five is repaired.**

| batch | rows | ruled | defect rows → findings | legitimate | recorded | n/a | known positives |
|---|---:|---:|---:|---:|---:|---:|---|
| P4 — `LiveFieldValue`'s own `init` members | 44 | 44 | 9 → 4 | 33 | 2 | 0 | `MapElements`, `SetElements` → ALREADY-RECORDED ✅ |
| P7 — auto / timer paths that do real work | 5 | 5 | 0 | 3 | 1 | 1 | Teleport pose poll → ALREADY-RECORDED ✅ |
| P8 — computed reads of a plain member | 9 | 9 | 3 → 1 | 0 | 3 | 3 | `ArrayElements` (both axes) → ALREADY-RECORDED ✅ |

**P7's residue across the whole tree is the one recorded instance.** Every other auto path runs its
manual path's own code: Live Walker's auto-refresh, the System-tab diagnostics timer, and the
Snapshot auto loop, whose cap and low-disk note lands in a `StatusText` that the countdown never
overwrites.

⭐⭐ **ONE COMMIT, FIVE DEFECTS.** All four P4 findings came from the same change, and so did
`[W1-CONTAINER-STALE]` before them: `[LWREFRESH-2026-08-21]` (ce6f5426). Before that commit,
`Fields[i] = newFields[i]` replaced every row object, so every `init` member was fresh. The fix for
the one-row grid drift copies values onto the surviving rows instead. That is correct for the drift,
but it silently narrowed "fresh" to the members `CopyLiveValuesFrom` assigns. The class header
(`LiveFieldValue.cs:104-108`) states the premise that all four break: the `init` members are
"exactly what the same-layout branch checks". What the branch at `LiveWalkerViewModel.cs:6524-6525`
actually checks is the field **count** and **`Fields[0].Name`**, and nothing else.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[P4-OTHER-INSTANCE]`, `[P4-GUESS-SHIFT]`. Grep the tag; tags resolve across files.

##### ✅ `[P4-CONTAINER-BASE]` MED — `ArrayDataAddr` / `MapDataAddr` / `SetDataAddr` stay at the first walk's buffer (FIXED IN SOURCE 2026-09-11)

`LiveFieldValue.cs:206/263/315`. A container's DATA pointer moves when the container reallocates,
and is omitted while it is unallocated (`Fern.cpp:1515/1611/1651`). A refresh copies `ArrayCount`
and `ArrayElements`, but not the base. Drilling the refreshed row then computes each element's
address from the stale base (`PopulateArrayContainerFields :1478-1517`). The result is **current
values shown next to addresses in the freed allocation**. An inline edit of a scalar element writes
into freed heap and still prints `Written: …` (`:5406`, `:5418`).

- **Scenario:** a `TArray<FInventorySlot>` at Num = Max = 4 grows on a pickup and is reallocated.
  Refresh, drill the array, edit `[2].Count`.
- A refresh from **inside** the container view re-walks and is correct (`:5131-5144`).
- ✅ **Safe for arrays:** make `ArrayDataAddr` copyable. Its elements are already copied from the
  same walk, and nothing binds it, so no notification is needed.
- ✅ **Safest for all three:** re-walk the parent at drill time in `NavigateToContainerAsync`, the
  way `RefreshAsync`'s container branch does.
- ⛔ **Do NOT copy `MapDataAddr` / `SetDataAddr` on their own.** `MapElements` / `SetElements` are
  still first-walk (`[W1-CONTAINER-STALE]`), so a fresh base would pair **old sparse indices with the
  live buffer**. Edits would then corrupt a live entry instead of freed memory, which is worse. Those
  two must move in the same change as the W1 fix.
- **Also needed:** `ArrayCount`, `MapCount` and `SetCount` need
  `[NotifyPropertyChangedFor(nameof(IsContainerNavigable))]`. Without it, a realized row that goes
  from 0 to N elements never shows its `[]` button.
- ✅ **FIXED IN SOURCE 2026-09-11, BOTH safe shapes, with `[W1-CONTAINER-STALE]`:**
  - **(1) Refresh:** the three data addresses are refreshed by `CopyLiveValuesFrom`, but only
    together with the element lists and the map/set stride and value offset. The ⛔ note above is
    honoured: never a base on its own.
  - **(2) Drill:** `NavigateToContainerAsync` now calls `RereadContainerRowAsync` before opening a
    non-DataTable container.
    - It re-walks `CurrentAddress` with the crumb's `ClassAddr`, the same walk as `RefreshAsync`'s
      container branch.
    - It requires the same address, the same class and a row with the same Name / Offset /
      TypeName / Size, and copies the fresh values onto the row.
    - It then re-checks `IsStillOnParent`, and that the container is still non-empty.
    - On failure it opens what the row held and **appends** a "could not re-read" warning after
      the drill, so the drill's own truncation notice cannot overwrite it.
  - This closes the **no-refresh variant** as well: the game reallocates after the walk, and the
    user drills without a Refresh.
  - The three counts gained the `IsContainerNavigable` notification.
  - **Red → green:**
    - the array reallocated on a refresh, then drilled;
    - a map gaining its first entries (geometry, base, `IsContainerNavigable`);
    - an array and a map reallocated since the walk, then drilled with no refresh;
    - the failed re-read path.
  - `ContainerTruncationTests`' stub now answers the parent re-read. Its own header already said "a
    real drill always has a walked parent instance".
  - ⚠ **The batch's adversarial review** (3 lenses, 15 agents, refuters defaulting to REFUTED):
    **7 survived, 5 refuted.** It was repaired in a follow-up commit.
    - **Blanked address:** the re-read copied a raw walk row, and those are never address-stamped.
      That blanked the grid row's Address, and with it Hex and +CE, whenever the row stayed on
      screen: the container emptied, or the drill threw. The row now keeps its own address.
    - **Find Refs owner auto-drill:** it is fire-and-forget. A re-read there repeated the walk
      `UpdateDisplay` had just applied, and in a real pipe let the drill's truncation notice
      overwrite the "← Back returns to" hint, the only way back out of a re-rooted spine. That path
      now skips the re-read.
    - **Deadline:** the re-read carries `RefreshAsync`'s deadline. It was refuted as a finding, and
      adopted because it costs nothing.
    - **Pins:** for the post-re-read parent check (a gated stub), the "empty now" branch, the
      class / address / offset gates one fact at a time, and the array and set
      `IsContainerNavigable` notifications. Two comments that overstated were corrected (when the
      DLL publishes a data address).
    - Each deleted check was **mutation-checked** against its pin, with each file restored
      byte-exact.
  - **Refuted, and recorded here so they are not re-raised as this change's defects** (both are
    pre-existing, and the change does not worsen them):
    - an unbound sparse delegate's `ArrayInnerType` / `ArrayElemSize`, which stay init-only;
    - an unset→set `TOptional<Struct>`'s `Struct*` members, which stay init-only.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[P4-PTRCLASS]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): P8-BOOKMARK-TIP. Grep the tag; tags resolve across files.

##### Widenings of recorded rows

- **`[W1-CONTAINER-STALE]` reaches a second reader: `ValueTooltip`** (`LiveFieldValue.cs:457`, bound at
  `LiveWalkerPanel.axaml:624`). That hover exists because the 200 px cell clips long array previews.
  A fix must raise **both** `DisplayValue` and `ValueTooltip`. `LiveFieldValueTooltipTests` pins the
  pair only at the attribute level, so a hand-written `OnPropertyChanged` must pair them by hand.
  ✅ *Done 2026-09-11: the hand-written notification raises both, and every staleness test asserts
  both.*
- **`[W1-CONTAINER-STALE]` fix trap:** `MapStride`, `MapValueOffset` and `SetStride` are published
  only when the container had elements, and the three data addresses only when non-null. Suppose a
  W1 fix makes `MapElements` / `SetElements` copyable but leaves these `init`. The fresh elements are
  then paired with a **zero stride**, which falls back to the client-side guess that audit #5 V2
  retired. **Six members must travel with the element lists.** ✅ *Done 2026-09-11: all six travel
  together in `CopyLiveValuesFrom`. `Refresh_MapGainsItsFirstEntries_…` pins the zero-stride trap
  (it failed first with "Expected 24, Actual 0").*

##### What the sweep did not cover, and the tools' limits

- ⚠ **The P4 population missed 10 of the 54 `init` members.** Every one has a name containing
  `StructType` / `StructClass` / `StructData` / `StructName` / `RowStruct`, and the enumerator was an
  uncommitted scratch script. Nine of the ten are layout or synthetic-row-only. The tenth,
  **`StructDataAddr`, is the sharpest consequence of `[P4-OTHER-INSTANCE]`**, and it was found by
  reading, not from the list.
- ⚠ **`pattern_p8.py` produced 3 artifact rows out of 9, with its control green.** Its `.P =` match
  goes by member name, not type, so `GroupSlotMatch.ClassName` writes (`DumpService.cs:2191/2429`) were
  attributed to `PropertySearchMatch`. It also counted a read (`PropertyName = match.PropName`,
  `PropertySearchViewModel.cs:375`) as a write. These are false positives, which adjudication
  removes; they cannot hide a real row. The limit is recorded in the tool's header.
- **Stale comment, not a finding:** `OnFieldsRebuilt` (`LiveWalkerViewModel.cs:763-775`) still
  describes the in-place branch as `Fields[i] = newFields[i]` raising Replace. ✅ *Corrected
  2026-09-10 in the `[P4-OTHER-INSTANCE]` commit.*

##### Leads, not filed (unmeasured)

- ✅ **Done 2026-12-29, red then green; in build 3837.** `[DATATABLE-REFRESH-REBUILD]`: a refresh keeps the RowMap row and copies the new reading onto it, or takes the row away when the read fails, which is what the DLL answers for an emptied table. **DataTable objects.** The RowMap row is appended after `UpdateDisplay`, so every refresh of one
  takes the **rebuild** branch and scrolls to the top. An auto tick that lands before the previous
  row load finishes could take the in-place branch, and both loads pass the `:6662` guard, which
  would append two RowMap rows.
- ✅ `[SNAPCAP-WHOLE-DB-2026-12-29]` **Done 2026-12-29, red then green; in build 3843.** The cap now measures what the capture itself
  added; nothing brought the file back under it while the quota was larger. **Snapshot auto loop.** The dataset cap measures the whole db+WAL file (`SnapshotStore.cs:546`).
  Once the file is above the cap, every later auto capture may stop after one chunk and still count
  as captured. Each stop IS disclosed. Whether FIFO eviction brings the file back under the cap was
  not traced.
  Rows that went into pages a deleted snapshot had left were not counted: 135 KB of 9 MB in the test. The gauge asks the
  database for the pages in use now.
- **Live Walker status messages.** `RefreshAsync` opens with `ClearStatus()`, so with Auto on, a
  message from another action stays up for at most one interval (≥ 6 s). No warning whose loss matters
  was found.
- ✅ **Done 2026-12-29, red then green; in build 3834.** **Pointer panel.** `ResetDiagnosticsAsync`'s "Reset done" is erased at once by the refresh it
  awaits (`PointerPanelViewModel.cs:1480-1483 → :1458`). It is a confirmation, not a warning.

⬜ **For the fix pass:** `[P4-OTHER-INSTANCE]` and `[P4-GUESS-SHIFT]` share one gate and land
together. ✅ *The gate landed 2026-09-10, and the same-object staleness trio on 2026-09-11.
`[P8-BOOKMARK-TIP]` remains, independent.*
🟡 **Lead, LOW, not filed (unmeasured):** Back / Forward / a breadcrumb jump into a container view
re-renders from the crumb's cached `ContainerField` (`RepopulateContainerView`). That is the grid
row object, as last read at drill time or at a refresh of the parent grid. A Refresh from INSIDE
the container view re-walks, but hands `RepopulateContainerView` a fresh field object and leaves the
crumb's `ContainerField` as it was. So a later Back into that view can show element addresses from
before a reallocation. Fix shape: the `RereadContainerRowAsync` treatment on those re-entry paths. ✅ *Fixed
2026-11-02 as `[LEAD-LW-BACK-CACHED-ELEMENTS]` (the census row): an owner re-check after the held render, which refreshes
only when the container moved.* After the gate, the copy path runs only for a same-object, same-layout refresh. Then
`[W1-CONTAINER-STALE]`, `[P4-CONTAINER-BASE]` (the six members above) and `[P4-PTRCLASS]` are
same-object staleness, and they land as one change right after. `[P8-BOOKMARK-TIP]` is independent.

---

#### ✅ P5 SWEPT 2026-09-10 `[PATTERN-P5-2026-09-10]` — 86/86 ruled, 2 confirmed (both LOW), 1 refuted, 1 overridden to recorded

Three adjudicators ruled every row. Refuters then took every candidate, defaulting to REFUTED. After
that, three things were settled by hand: both confirmed rows, and one disagreement between batches.
These are source reads only, because CE and a game were in use by another session. **None of this is
repaired.**

| batch | rows | ruled | defect rows → outcome | correct merge | not a conflation | recorded | known positive |
|---|---:|---:|---|---:|---:|---:|---|
| DLL flags + pipe keys | 35 | 35 | 1 → 1 confirmed | 0 | 24 | 10 | `ScanForValue`, `FindInContainersDeep` → ALREADY-RECORDED ✅ |
| UI renderings | 29 | 29 | 3 → 1 confirmed, 1 refuted | 7 | 17 | 2 | `ScanSuffix` (`InstanceFinder:647`) → ALREADY-RECORDED ✅ |
| UI supplement — rows the first population missed | 22 | 22 | 1 → overridden to recorded (below) | 2 | 19 | 0 | none mechanical; the widening is pinned by the tool's control |

⭐⭐ **P5 IS MOSTLY BOUNDED BY ITS OWN CONSTANTS.**
- **Deadlines the user cannot change.** Every scan whose flag folds cancel + clock + fault into
  `deadline_hit` runs on a `constexpr` deadline (`Aura.cpp:2670/2961/3589/5850/6073`). So every
  rendering says "retry" or "re-run", which is right for all three causes.
- **The user's own cancel never reaches these texts.** The DLL has no cancel command, and every VM
  catches its `OperationCanceledException` with its own "cancelled" line. A DLL-side cancel comes
  only from a dropped connection, and that reply is never delivered (`Tot.h:78-110`).
  ⚠ *Holds for the scan VMs P5 covered, NOT for every VM. Proxy Deploy's Deploy / Undeploy have no
  `OperationCanceledException` handling at all, and a cancel there crashes the UI
  (`[A3-DEPLOY-CANCEL]`, `[TRACKB-A3-2026-09-10]`).*
- **Every neutral pipe key is single-cause** (`truncated` / `aborted` / `budget_hit`). Where a producer
  has both a cap and an abort, they go out as separate keys.

The two real instances are both places where **advice** was written for only one cause.

⚠ **The value scan's cap folded into `deadline_hit` needs no filing.** Its only consumer
(`ValueSearchViewModel.cs:1026`) names it: *"(Ns deadline / result cap) — raise the Timeout slider or
narrow the predicate"*. "Narrow the predicate" is the cap's remedy, and Max is visible in single mode.
⛔ Do not "fix" this half. Only its group twin gives the wrong advice (`[P5-GROUP-ADVICE]`).

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[P5-GROUP-ADVICE]`, `[P5-PIVOT-FETCHCAP]`. Grep the tag; tags resolve across files.

##### ⛔ Refuted or overridden — do not re-raise

- **REFUTED: `PropertyXrefDialog.cs:430` "[DEADLINE HIT — partial]" for a worker fault** (P5U-2).
  - The harm rested on "a Refresh repairs a fault", which the source does not support. These scans
    rebuild no reused index, so a stub that faults on an index faults again.
  - The fault-as-deadline label itself is D2's residual.
  - ⛔ Its proposed fix, reusing `DeadlineClause`, is **unsafe**. It adds "retry to continue", a
    promise neither cause can keep: the 30 s scan restarts from index 0.
  - If this text is ever re-worded, name both causes without promising anything, e.g.
    *"[⚠ partial — the 30 s budget ran out, or a scan worker faulted (see offsets log)]"*.
- **OVERRIDDEN to ALREADY-RECORDED: Live Walker Find Refs' "DEADLINE HIT, retry to continue" for a
  worker fault** (P5S-1).
  - The refuter CONFIRMED it as new, reading D2 as covering only `DeadlineClause`.
  - But `DeadlineClause` has **one** call site, so D2's "8 emit sites" cannot mean it. `git grep
    DeadlineHit e6360903` lists **exactly eight** fault-reachable renderings, and both
    `LiveWalkerViewModel.cs:2679` and `PropertyXrefDialog.cs:430` are among them.
  - D2 accepted this label for all eight. Its residual text now names them.
  - ⚠ **Its by-product is real, and is filed as a widening, not under P5.** When the scan is partial,
    `:2694` still says *"No references found — likely held by a non-reflected pointer"*, blaming the
    game for a scan that did not finish. `[P1-SPARSEDELEGATE-REFS]` records the same wrong blame on
    the `deadline_hit=false` path. Its fix should also suppress the hint whenever `DeadlineHit` is set.
    ✅ It does: batch L08 put both paths under one status rule.

##### Tools and records corrected on the way

- ⚠ **`pattern_p5.py`'s UI axis dropped 36 of 64 flag reads.** It missed every ternary broken across
  lines and every flag passed to a renderer as an argument, including `ScanSuffix`, the only
  `DeadlineClause` caller. Fixed in 8a3f65ad (control 6/6). The 22 rows it missed were adjudicated as
  the supplement above.
- **Its remaining limits**, now written in its header:
  - The flags axis misses a flag assigned to a local and copied later. `FindReferencesToUObject` was
    reached through its wire row instead.
  - `FindInContainersDeep`'s cancel cause arrives through `scan.deadlineHit` and is not expanded.
  - `per_slot_cap` numbers are pulled in by key name.
  - The "text names" heuristic was wrong on **~12 rows**. Treat it as a pointer to look, never as
    evidence.
- **D2's residual said "`DeadlineClause` and its 8 emit sites".** `DeadlineClause` has one. It is now
  re-worded to list the eight renderings, so "not through `DeadlineClause`" can no longer be read as
  "not recorded".
- The brief's first claim, that `todo.md:1314` recorded the value scan's cap, was false. Fixed in
  70f13d74.

##### Leads, not filed (unmeasured, and not checked against every record)

- ✅ **Done 2026-12-29; in build 3839.** The comment now says what the gate tests: a scan already partial, for either reason, does
  not go on to the pass. **A comment contradicts the code** at `Aura.cpp:3881-3883`. It says Find Refs' sparse-delegate pass
  is gated on `scan.deadlineHit`, but the gate at `:3899` tests the local `incomplete()`. So a worker
  fault also skips that pass. That is harmless if intended, but both the comment and e6360903's body
  say otherwise.
- **P1-shaped stops that are published nowhere:**
  - Find Refs' 32-match cap (`ConcatTruncate`, `Aura.cpp:3875`). "Found 32 reference(s)" does not
    say it was capped; this is the `[W3-XREF-CAP]` shape.
  - `pe_profile_get`'s `emitted < limit` bound (`Fern.cpp:4247`).
  - `SearchByName`'s and `ListClasses`' aborts (`Aura.cpp:1562-1564`, `:5484-5486`). These run on
    connection-bound threads and abort only when their own reader is gone, so they are likely
    harmless.
- **Z10-shaped, verify before filing:** Console and Interesting Functions advise *'tick "Game classes
  only"'* on a row-cap stop even when it is already ticked (`ConsoleViewModel.cs:290-292`,
  `InterestingFunctionsViewModel.cs:655-656`).
- **The class-picker badge** says *"the result list was capped"* on Value Search when a timeout or a
  fault set it. That is harmless, because its acted-on claim is "lower bound". But if it ever gains
  advice, it must not say "raise Max".

⬜ **For the fix pass:** two independent text-level changes, neither needing a wire change.
`[P5-GROUP-ADVICE]` is one string. `[P5-PIVOT-FETCHCAP]` is one flag and one sentence, C# only.

---

### TRACK B — the area sweep, 4 waves

Same protocol as the June waves: finders → adversarial refuters (default REFUTED,
`implied_fix_safe` mandatory) → hand adjudication → ledger row + commit. **One wave per session.**

| wave | clusters | band | finders | shape |
|---|---|---:|---:|---|
| **A1** | APP-SHELL ×2 | 6,695 | 2 | two lenses, as W3 |
| **A2** | SCAN-CORE ×2 · DLL-OTHER | 7,334 | 3 | the DLL core — `Ubel` (the UStruct walker) and `Genau` (the offset finder) barely appeared in June |
| **A3** | WIRE · CE-BRIDGE · WIRE-DTO | 7,409 | 3 | ⭐ the whole wire surface in ONE wave, so P1/P3 can be judged across all three transports at once |
| **A4** | AURA-GRAPH · VALUESEARCH · LIVEWALKER · OBJTREE · TELEPORT · EXPORT · SNAPSHOT+PIVOT-SPC | 10,346 | 4 | ⭐ **every one of these was already swept in June** — same files, different lines, so the recorded rows are a map and the agents start with context |

⭐ **A3 is deliberately shaped around the patterns, not around size.** Putting `WIRE`, `CE-BRIDGE`
and `WIRE-DTO` in one wave means a single agent set holds the pipe, the mailbox, the C ABI exports
and the DTOs simultaneously — which is exactly what it takes to see P3 (a fix on one transport of
three), the shape that produced the June sweep's most important result.

### Track B ledger — a fresh session resumes from here

| wave | status | finders | raw | survived refutation | confirmed | commit |
|---|---|---|---|---|---|---|
| A1 APP-SHELL | ✅ | 3 (+0 gap-fill) | 7 | 6 | **0H 1M 5L** | 2026-09-10 |
| A2 SCAN-CORE ×2 · DLL-OTHER | ✅ | 4 (+0 gap-fill) | 11 | 9 | **0H 2M 7L** | 2026-09-10 |
| A3 WIRE · CE-BRIDGE · WIRE-DTO | ✅ | 4 (+0 gap-fill) | 13 | 12 | **0H 4M 8L** | 2026-09-10 |
| A4 AURA-GRAPH · VALUESEARCH · LIVEWALKER · OBJTREE · TELEPORT · EXPORT · SNAPSHOT+PIVOT-SPC | ✅ | 5 (+0 gap-fill) | 18 | 14 | **0H 4M 10L** | 2026-09-10 |

### ✅ A1 SWEPT 2026-09-10 `[TRACKB-A1-2026-09-10]` — APP-SHELL: 7 raised, 6 confirmed (1 MED · 5 LOW), 1 refuted

- **Scope: 6,695 never-audited lines in 69 files.** Re-derived at the start of the wave, and unchanged
  since the plan, because nothing but docs and tools has been committed since.
- **Three lenses, not the plan's two:**
  - **A** persistence, lifecycle and fault handling, and **B** composition, wiring and promises. Both
    read the same 60 files.
  - **C** took the 9 CE Lua emitter files. These have their own rulebook in CLAUDE.md, and a generic
    lens would have spread thin over them.
- **Coverage was reconciled, not assumed.** Each finder returned the list of files it opened: 60/60,
  60/60 and 9/9. So the gap-fill stage never had to run.
- **Cost:** 7 agents, ~1.7M tokens.
- **Constraints:** source reads only, because CE and a game were in use by another session.
  **Nothing fixed.**
- **Hand adjudication:** every confirmed row was re-read at its source before being recorded here.

⭐⭐ **FIVE OF THE SIX CONFIRMED ROWS ARE REPAIRS THAT STATE A CLAIM THEY DO NOT KEEP.** The brief
predicted this: the band is August/September fix-pass code, and no audit has ever read a fix pass.

| row | the claim | where it is stated |
|---|---|---|
| `[A1-COORD-RESURRECT]` | the `.bak` fallback is for a **corrupt** main file | `CoordinateLibraryStore.cs:109`, commit 93bb0f5e |
| `[A1-COORD-BACKUP]` | a `.preclear.bak` / `.preimport.bak` makes a clear or an import recoverable | the B6 fix (d98e143b), `en.axaml:1267-1269` |
| `[A1-LOG-RESUME]` | after startup, "slot 0 is free for the new session" | the B31 fix, `LoggingService.cs:286-288`, `:298` |
| `[A1-SLOTSYM-FAILED]` | refcounting makes "a second live record's symbol survives" true | `CeLuaHygiene.cs:803-804` |
| `[A1-LUA-WAIT]` | a real deadline, "iteration count only as fallback" | `CeLuaHygiene.cs:191`/`:640`, commit 45eb7c2f |

The sixth, `[A1-DETECT-REPUBLISH]`, is a fix (X5) that an older, still-open gap (L18) undoes; the fix
never accounted for it.

> 📦 **Archived 2026-11-20:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A1-COORD-RESURRECT]`, `[A1-COORD-BACKUP]`, `[A1-LOG-RESUME]`. Grep the tag; tags resolve across files.

##### ✅ `[A1-DETECT-REPUBLISH]` LOW — a Detect Player Stats run in flight at disconnect republishes the old game's rows (FIXED IN SOURCE 2026-09-12)

`DetectStatsViewModel.cs:250`. X5's `ClearOnDisconnect` (`:110-112`) promises that a reconnect never
shows the previous game's fields. But `DetectAsync` has no cancellation (July **L18**, still open), and
its per-class probe catch (`:206-209`) swallows every pipe failure. So a run that was suspended at the
disconnect finishes anyway and republishes its rows at `:250-255`.

- **Deterministic window:** with the snapshot signal on, the multi-hundred-ms
  `TryLoadDecreasedFieldsAsync` await (`:170`). The probe-loop window is an ordering race.
- **Why LOW:** the feature is experimental-gated, the rows are labelled "reference only", and the
  handoffs pass class names only.
- ✅ **Safe fix:** a generation guard, in the `InstanceFinderViewModel` mould. Bump it in
  `ClearOnDisconnect`, check it after every await, and bail without touching the results or the
  status.
- ⛔ **Unsafe or insufficient:** L18's own fix, a CTS cancelled from the tab.
  - The per-class catch swallows the `OperationCanceledException`, so the loop still publishes.
  - A `ThrowIfCancellationRequested` outside that catch makes the outer catch print "Detect failed"
    over the reset.
- ✅ **FIXED IN SOURCE 2026-09-12, the recorded generation guard** (batch L19, with
  `[A4-LW-DISCONNECT-PARENT]`).
  - `_detectGen` is bumped in `ClearOnDisconnect` and compared after every await: the batch, the
    snapshot signal, each class's instance lookup and walk, and each loop turn.
  - A superseded run bails without touching the rows or the status. The outer catch is guarded too,
    so a superseded failure cannot print "Detect failed" over the reset.
  - No CTS.
  - **Tests, red first:** a run gated in its first await is disconnected and then resumed, once with a
    result and once with a pipe failure. The rows and the reset status stay untouched. 7/7 mutants
    killed; dll_core_test 311/311, dll_helpers_test 2721/2721; UI 5218/5218.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A1-SLOTSYM-FAILED]`, `[A1-LUA-WAIT]`. Grep the tag; tags resolve across files.

##### ⛔ REFUTED — do not re-raise

- **`A1-A-2`** `ProxyOrphanScanner.cs:472`: "the already-gone branch drops the prune stop reason".
  - `RemoveOrphanProxyAsync` re-plans from disk first. A folder whose file of ours has gone classifies
    as `NoFilesAtAll` and is *Skipped* before any prune happens.
  - What remains is a millisecond race inside one `Task.Run`.
  - "Never listed again" is the documented rule (`OrphanScanTypes.cs:88-94`).
  - ⛔ Do not add `NoFilesAtAll` to `ShouldSurface`: every empty `Binaries\Win64` in every library
    would then be listed.

##### Measured clean — worth as much as the rows

- **Deletes that reach user folders are scoped right.**
  - `ProxyOrphanScanner`: non-actionable plans carry their files for display only. Removal re-plans
    from disk and refuses a non-actionable verdict. The prune is non-recursive and deepest-first.
  - `AppDataFolderMaintenance` / `AppDataRetentionPolicy`: a delete needs the literal `{prefix}.`
    lead-in inside the enumerated folder, and `maxAgeDays <= 0` deletes nothing. Migration moves a
    whole group, never overwrites, and rolls back on failure.
  - Log compression deletes nothing, and re-measures success with `GetCompressedFileSizeW`.
  - `VolumeRoot`'s four callers each fail to a safe sentinel.
- **The fault spine fails closed.**
  - `InputLayerFaultClassifier` (476 lines, never named by any audit) rethrows on every truncation,
    no-stack and classifier-throw path, and the AOT build keeps the type names its markers match on.
  - `DispatcherFaultGuard` fixes its verdict before logging.
- **The CE Lua emitters use only real CE API.** Every call was checked against
  `D:\Github\cheat-engine`'s `LuaHandler.pas` registrations. `processMessagesPaintOnly`, which is
  absent from CE 7.5, is feature-tested rather than called.
- **The mailbox layout matches `Mimic.h` field for field:** offsets, command ids, status and init
  values, magic, and `ContractVersion 3`.
  - Every bail branch leaves its record in the state its shape requires, and the success-close is
    unreachable after every bail.
  - The round-2 `onUnreadable` fix holds at all five callers. Teleport's two omissions are correct for
    its shape.
- **Composition.**
  - Every cross-tab handoff lands on the tab it drives, and is wired exactly once.
  - `AppComposition`'s 13 parameters line up with the constructor (B27 closed).
  - The in-band keyword boxes all follow the space-AND rule.
  - `Constants.cs` adds no per-game root file.

##### Leads, not filed (unmeasured or doc-only)

- ⚠ **A byte-corrupted test fixture — the CLAUDE.md NUL class.** `ProxyOrphanScannerTests.cs:614`
  holds a literal `0x0B` byte where the `\v` of `\version.dll` was meant (verified by byte scan;
  committed in 4f2f2dec). No current assertion reads that path:
  `BuildReport_ListsEveryPathAndTheFileDetail` passes on `DllNames`. So the test would not notice if
  the authorised-file line vanished from the report.
- ✅ **Done 2026-12-29; in build 3839.** The gate reads the C# generators' own copies, inline offsets included, against Mimic.h, and
  a new one nobody registered fails. **The mailbox gate pins only `ContractVersion` on the C# side.** `check_mailbox_contract.py` hashes
  the DLL surface, but nothing compares these against `Mimic.h`: `CeMailboxLayout`'s offsets and
  command ids, `InvokeScriptGenerator`'s private offsets, or Teleport's inline `0x331` /
  `0x340-0x358`. The tests pin them to their own literals. Today they all agree. But a layout change
  made by the gate's own procedure would bump the version and pass, while UI scripts kept writing the
  old offsets.
- ✅ `[PTRQUERY-SHARED-BUFFER-2026-12-29]` **Done 2026-12-29, red then green; in build 3843.** It did, and the disable's own guard
  against it compared two symbols that are both shared, so unticking one record always freed the other's buffer. The symbol is counted on
  the buffer path too, and the buffer goes with the last holder. `scripts/tests/pointer_query_owner_test.lua` runs the emitted record.
  **`PointerQueryScriptGenerator.cs:161-162`** (out of band): the ENABLE-side stale-buffer clear may
  free a buffer that belongs to another live record. It is the same two-record family as
  `[A1-SLOTSYM-FAILED]`.
- **`CeReadinessLua`** (out of band, `:79`/`:84`).
  - ✅ **Done 2026-12-29, red then green; in build 3838.** `[READY-WAIT-GAME-EXITED]` The next bullet as well, and
    `UE5CEDumper.CT`'s own copy of the wait, which claimed success over the dead game. `[INJECT-CLICK-IN-WAIT]` The
    wait now takes clicks on a Cheat Engine without `processMessagesPaintOnly`; a second one on the record is ignored.
    An unreadable mailbox (the game has exited) is reported as *"AOB scan may be wedged"*. That is the
    guess-instead-of-read shape the MUST rule forbids.
  - The 250 ms poll does not pump messages, so CE freezes for up to 25 s.
- **`en.axaml` contradicts itself or overclaims.**
  - ✅ **Closed 2026-12-29 by re-reading:** one text is left, and it matches the code (10–90 s, default 25).
    `:143` and `:156` disagree on the Value Search timeout ("10–60 s, default 15" vs "10–90 s,
    default 25").
  - ✅ **Done 2026-12-29, red then green; in build 3837.** It calls ProcessEvent directly, so it never tested the hook at all; the text of a pass no longer says so either. `:429` says the Self-Test "confirms the ProcessEvent hook is on the correct vtable slot", which
    `SelfTestAdvice`'s own doc says it cannot establish.
- ✅ **Closed 2026-12-29 by re-reading:** the parameter doc already says the write time, never the last access.
  **`AppDataRetentionPolicy.cs:13-15`**: the parameter doc says "unused" means max(write, access), but
  the method it points to deliberately uses write time only. A maintainer who "restores" the doc's
  version would silently disable the `Snapshots\` sweep.
- ✅ **Done 2026-12-29, red then green; in build 3834.** The symbol exports too. **SDK / USMAP exports** write straight to the final file name (`MainWindowViewModel.cs` ~3512/3660).
  A disconnect mid-write can leave a truncated file, where DumpAll uses `.partial`.
- ✅ **Done 2026-12-29, red then green; in build 3834.** **Live Funcs' Diff baseline survives a reconnect to a different game** (`ResetOnDisconnect` keeps
  `_baseline`). Also, `SetBaseline` sets `DiffMode = true` expecting a refresh, which does not fire
  when it is already true.
- ✅ **Done 2026-12-29, red then green; in build 3834.** The same shape in Instance Finder, Interesting Functions / Properties and Property Search is fixed too. **Game Class Filter:** a disconnect cancels the batch, and its catch then writes "Find Func cancelled
  at N/M" on an emptied grid.
- ✅ **Done 2026-12-29, red then green; in build 3837.** `[DETECT-SORT-THREE-STATES]` **Detect Stats' ✓ column** sorts on a two-state bool under a three-state badge.
- **Smaller doc and code mismatches:**
  - ✅ **Done 2026-12-29; in build 3839.** `PropertyScoringTable.cs:93-95` claims "Max" does not fire on `ChannelMaxIndex`, but the tokenizer
    splits that name so it does.
  - ✅ **Done 2026-12-29.** `ProxyImportAnalyzer.cs` spoke of three DLLs where it tracks four.
  - ✅ **Checked 2026-12-29: handled.** `DumperDllPathStore` writes UTF-8 without a BOM; the `.CT` turns each path into
    the bytes CE needs (`ue5_pathForms`, `scripts/tests/ct_ansi_path_test.lua`).
  - ✅ **Done 2026-12-29, red then green; in build 3842.** `TeleportScriptGenerator.cs:126-127` has a ~15 ms boundary where
    a busy flag suppresses the command's own error message. Clear all passed over a slot in silence there too.
  - ✅ **Read again 2026-12-29; in build 3842.** Stale comments at `CeLuaHygiene.cs:324-329`, `MainWindow.axaml.cs:290` and
    `Constants.cs:199-261`: gone, but for one wrong word in the last.

⬜ **For the fix pass:**
- `[A1-COORD-RESURRECT]` and `[A1-COORD-BACKUP]` land together (same store).
- `[A1-LUA-WAIT]` joins the P3 group, as a twin of AA29.
- `[A1-SLOTSYM-FAILED]` belongs with `[B30-REOPEN]`'s family: every `[DISABLE]` must be safe to run
  after an ENABLE that applied nothing. That rule deserves a shared rig case for every toggle.

### ✅ A2 SWEPT 2026-09-10 `[TRACKB-A2-2026-09-10]` — the DLL core: 11 raised, 9 confirmed (2 MED · 7 LOW), 2 refuted

**7,334 never-audited lines in 32 files.** This covers SCAN-CORE (the walker `Ubel`, the offset finder
`Genau`, `Himmel`, `Sein`, the four `Lugner` proxies, `Macht`, `Linie`) and DLL-OTHER (15 files, read
whole).

- **Finders: 4, not the plan's 3.** The walker got two lenses, one for layout across engine versions
  and one for memory safety, caches and threads. It is the heart of the DLL and barely appeared in
  June.
- **Coverage was reconciled.** Every finder opened every assigned file (5/5, 5/5, 12/12, 15/15), and
  no gap-fill ran.
- **Known positives:** both open recorded rows whose sites sit in the Genau hunks,
  `[W5-OFFSETS-UNMEASURED]` and `[P1-GENAU-ABORT]`, were reported by the Genau finder. Those hunks
  were demonstrably read.
- **Cost:** 11 agents, ~2.6M tokens.
- **Constraints:** source reads only, because CE and a game were in use by another session.
  **Nothing fixed.** Every confirmed row was re-read at its source, and S1a-02's premise was
  re-checked by hand in the vendored RE-UE4SS templates.

⭐⭐ **The layout claims were settled against REAL engine source, not argued.** The refuters read
`vendor/UnrealEngine` at the 5.8.2 tag and every tag back to 5.2, all 31 `vendor/RE-UE4SS`
member-layout templates, the vendored UHT, and CE 7.5's Pascal source. They also modelled one arithmetic
chain in Python. That is how one MED was **refuted** — UHT turns every bitfield container into
`UhtBoolType.UInt8` — and how both MEDs were **confirmed**.

⭐ **Seven of the nine are again a repair or a comment that states a claim the code does not keep**,
the same shape as A1:

| row | the claim | where it is stated |
|---|---|---|
| `[A2-UFUNC-TAIL-4X]` | the UFunction tail is "stable across all UE versions" | `Ubel.cpp:1468-1470` |
| `[A2-TOPTIONAL-INTRUSIVE]` | pointer / weak optionals are unset-by-null, and containers carry a trailing flag | `Ubel.cpp:5708-5715`, `technical-notes.md:586-603` |
| `[A2-STRUCT-PREVIEW-BOOLMASK]` | the shared struct decoder is "now the ONLY one" | `Ubel.cpp:1982` |
| `[A2-LAZY-LATCH-GUESS]` | "a real ElementSize gets MEASURED and latched" | commit 0c0660b0, `Ubel.cpp:391-393` |
| `[A2-WALKCLASSEX-UNMAPPED]` | an unmapped class gets the shared EMPTY ClassInfo, "never a cached one" | `Ubel.h:157-162`, commit 902e6702; and A10b's "FIXED" |
| `[A2-HEAP-ANCHOR-TEXT]` | "the data-scan fallback anchors just as well as the AOB" | `Genau.cpp:1666`, `verification-register.md:7940` |
| `[A2-METHODE-MANUALMAP]` | CE's `InjectDLL` TRUE "can be true on a real failure" | commit b491b1dc (AB2), `working-lessons.md:2408-2417` |

##### ✅ `[A2-UFUNC-TAIL-4X]` MED — on UE 4.11-4.17, `ParmsSize` is really `NumParms`, and invoke buffers are undersized inside the game (FIXED IN SOURCE 2026-09-11)

`Ubel.cpp:1472-1474`. `FunctionFlags` itself is measured (`DynOff::FunctionFlagsOffsetFor`, which is
correct for these versions). But the three fields behind it are read at a hardcoded `+4/+6/+8`, under a
comment that calls this "stable across all UE versions".

The RE-UE4SS templates put a `uint16 RepOffset` first on **every version from 4.11 to 4.17**: at 4.11,
`FunctionFlags` is 0x88, `RepOffset` 0x8C and `NumParms` 0x8E. The field disappears at 4.18, where
`NumParms` is 0x8C. Re-checked by hand in `MemberVariableLayout_4_11/4_17/4_18_Template.ini`. On 4.11-4.17
the three reads therefore land one field late:

| field read | what it actually gets |
|---|---|
| `numParms` | `RepOffset`'s low byte |
| `parmsSize` | `NumParms` |
| `returnValueOffset` | the real `ParmsSize` |

- **The consequence is an invoke that corrupts the game's heap.** `Fern`'s `invoke_function` sizes its
  buffer from `max(caller, fi.parmsSize)` (`Fern.cpp:5459-5473`). The UI's own buffer comes from the
  listed `parms_size` (`InvokeParamDialog.cs:596`), and it silently skips every param past it. So both
  are the same small number. ProcessEvent then reads inputs from, and writes out-params and the return
  value into, heap memory past the end of that buffer. `Wirbel`, `Schlacht` and `Dunste` size their
  feature invokes the same way.
- **Reachable on supported titles.** NEKOPALIVE is UE 4.11, "the verified floor", and Extinction is
  4.15 (`test-games.md`). There is no version gate on the invoke path.
- The CE mailbox path does **not** overflow: its return clear is bounded by a fixed slab. It only
  reports a wrong `parmsSize` to CE.
  ⚠ *Corrected by wave A3 (`[A3-CEFORM-4X-STALESLAB]`). The CE invoke FORM bakes that wrong
  `parmsSize` as its zero-fill span, and `Mimic` runs ProcessEvent on the persistent 1024-byte slab. So
  struct and out-FString slots past NumParms carry the previous command's bytes, and an out-FString
  assignment then frees a stale pointer inside the game. The root fix above cures it.*
- ✅ **Safe fix:** shift the tail by the `RepOffset` width when the **engine version is below 418**.
  Put it in a `constexpr` beside `FunctionFlagsOffsetFor` so `dll_helpers_test` can pin the
  4.17 / 4.18 boundary. Defence in depth: invoke sizing may also take the max with the param walk's
  `max(offset+size)`.
- ⛔ **Unsafe:**
  - "when `funcFlagsOff == 0x88`, read `+6/+8/+0xA`". 0x88 is ALSO the offset for 4.18-4.21, which
    have no `RepOffset`, so this would break OCTOPATH and DQ XI S.
  - Sizing from the walked params ALONE. A failed walk yields 0, which recreates the zero-length-buffer
    overflow documented at `Fern.cpp:5441-5452`.
- **Same family, a lead:** the UProperty-mode param `StructProperty` / `PropertyClass` reads in
  `WalkFunctions` use a fixed `UPROPERTY_OFFSET+0x2C` (`:1632`, `:1651`). For 4.11-4.17, c0b4e709's
  own measured table says 0x28. Fix the two together.
- ✅ **FIXED IN SOURCE 2026-09-11, the recorded safe shape** (batch B07). It is one commit with
  `[A3-CEFORM-4X-STALESLAB]` and the lead above.
  - **The shift.** `DynOff::FunctionTailShiftFor(ueVersion)` sits in Grimoire.h beside
    `FunctionFlagsOffsetFor`.
    - It is 2 on 4.11-4.17 and 0 otherwise.
    - It is keyed on the VERSION, never on `funcFlagsOff == 0x88`.
    - An unknown version (0) keeps the old reads.
  - **The reader.** `ReadFuncFlagsAndParams` shifts its tail by it. It is the one reader
    WalkFunctions and `ResolveFunctionInfo` share, so everything that lists or invokes functions
    gets the real `ParmsSize`, Fern's invoke sizing included.
  - **The lead.** WalkFunctions' two UProperty-mode subclass reads use
    `DynOff::UPropertySubclassStartFor`.
    - For a known version it is exactly `UBoolPropFieldSizeFor`'s measured delta: 0x28 on
      4.11-4.17, 0x2C from 4.18, plus the CPN slot.
    - An unknown version keeps +0x2C.
  - **Tests, red first.**
    - `dll_core_test` UFUNCTAIL: a 4.15 UFunction read back numParms 52 / parmsSize 3 /
      rvo 0x30, exactly the table above. 3 red.
    - `dll_core_test` UFUNCWALK: a pool-faking WalkFunctions walk. Both subclass reads came back
      empty at 4.15. 2 red.
    - The 4.18 and UE 5.5 controls were green throughout.
    - `dll_helpers_test` pins the 4.17/4.18 boundary, the unknown and below-floor versions, and the
      subclass start against `UBoolPropFieldSizeFor` at every known version, CPN both ways.
  - ⬜ **Not done (the row calls it optional):** Fern's invoke sizing does not also take the max
    with the walked params' `max(offset+size)`. The root fix makes `ParmsSize` right, and the CE
    form (below) carries the walked-max hardening.
  - 🟡 **Lead, not filed:** the Array / Map / Set UProperty-mode probes in WalkInstance also start
    at a fixed `UPROPERTY_OFFSET + 0x2C`. Their `{0, ±4, ±8, ±0x10}` spread already covers 0x28 and
    the CPN +8, so only the probe ORDER differs on 4.11-4.17. Left as is.
- ✅ **Review follow-up 2026-09-11 (adversarial review of d8a7f44f + d5e9148d + 9abc03c8: 8 survived, 1 refuted).**
  - **Missed twin:** `Aura.cpp` `ParamTargetType` (FindFunctionsByClassParam), which calls itself
    WalkFunctions' mirror, kept the flat `UPROPERTY_OFFSET + 0x2C`. It now uses
    `UPropertySubclassStartFor`. `dll_core_test` UFUNCWALK asks `CountClassParams` over the same
    fakes: 4.15 was red first, 4.18 the control.
  - 🟡 **Lead, recorded and NOT changed:** a reviewer argues the CPN +8 does not apply on 4.11-4.17.
    RE-UE4SS ships no CasePreserving template below 4.27, so nothing measured settles it, and two
    derivations disagree:
    - the reviewer's: the delta stays 0x28;
    - a field-by-field layout: RepNotifyFunc grows by 4 and moves Offset_Internal, and FieldSize
      moves +8 absolute, so the delta is 0x24.

    `UBoolPropFieldSizeFor` has always applied +8, and its compound-miss pins encode that. It needs
    a 4.11-4.17 CPN build or template, not a guess.

> 📦 **Archived 2026-11-20:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A2-TOPTIONAL-INTRUSIVE]`, `[A2-TOPTIONAL-STRUCT-DESCENT]`, `[A2-TOPTIONAL-VALUESCAN]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): A2-STRUCT-PREVIEW-BOOLMASK, A2-METHODE-MANUALMAP. Grep the tag; tags resolve across files.

##### ⛔ REFUTED — do not re-raise

- **`A2-S1a-01`** "packed bools in a uint32 container never get a mask — c0b4e709's FieldSize==1
  tightening was a regression". **False premise**:
  - the vendored UHT turns EVERY bitfield container into `UhtBoolType.UInt8`
    (`UhtUInt32Property.cs:76-78` and its three siblings), so FieldSize is 1;
  - ByteOffset is always 0 (`DetermineBitfieldOffsetAndMask`);
  - live evidence agrees: `Wirbel::SetMouseCursor` writes `bShowMouseCursor` (a `uint32 :1`) through
    the `fieldSize == 1` probe, verified on TQ2 and DQIII HD-2D (ec016229).
  - ⛔ Its implied fix (accept 2/4/8) would reopen the false pointer-byte latch c0b4e709 closed.
- **`A2-D-2`** "a same-PID pipe holder is treated as go, so a second DLL image runs a full duplicate
  init". The facts are right, but the second image still **declines to serve**. `AlreadyOurs` creates
  no second server, so `IsOurModule`'s fail-open argument holds; only its "returns INIT_SKIPPED" clause
  is stale. The mailbox thread and the feature-state split pre-date the change. What is left is an
  eager, unrequested scan in a contrived two-image state.

##### Measured clean — worth as much as the rows

- **The four proxies forward every export, measured with `pefile` against this machine's System32**:
  - version 17/17, dinput8 6/6, dxgi 20/20, winmm 180/180;
  - 0 missing, 0 wrong ordinals (winmm's NONAME `@2` is deliberately unforwarded);
  - the tables, thunks and `.def` files agree;
  - the real DLL loads only via `SystemDllPath`, with truncation refused;
  - loader-lock rules hold per the dxgi appcompat audit;
  - the `.asm` thunks keep RSP aligned and preserve every argument register.
- **`Grimoire`'s `FunctionFlagsOffsetFor` / sweep and `UBoolPropFieldSizeFor` were re-derived from all
  31 RE-UE4SS templates:** every row matches. `Lineal` is byte-identical to the vendored
  `UObjectArray.h`. `Methode`'s plugin ABI matches `cepluginsdk.h`.
- **`Renge.h`:** all 100 command constants are referenced in `Fern` and present in the UI. No orphan.
- **Walker memory safety:**
  - no `catch(...)` or `__try` anywhere in `Ubel.cpp`;
  - every allocation and loop bound sized from game memory is clamped;
  - the `s_walkClassCache` LRU copies out under its mutex, and no band hunk adds an eviction to the
    reference-returning caches;
  - the blind-spot DLL fixes (`[D5-LAZYGUID]`, the multicast header reads, the sparse "(0 bindings)"
    claim) hold as promised.
- **`Sein`:** thread-safe; every failed open reroutes; retention is by age, stamped from each file's
  own mtime.
- **`Flamme`:** never trusts a cached pattern as truth; it re-validates every hint.

##### Leads, not filed (unmeasured, or near-misses the finders held back)

- **Layout:**
  - `Macht.h:408-410` claims TSet call sites "need no change". That is false for `alignof(T) >= 16`
    (a struct with FQuat / FTransform), which is strided 8 bytes short per element.
  - `WalkDataTableRows` (`:7050-7061`, out of band) reads a ByteProperty's enum at `FENUMPROP_ENUM`,
    not `FBYTEPROP_ENUM`, and has no 2-byte arm.
  - ✅ `ReadEnumRawValue` picks signedness from width, not from the underlying property. **Fixed 2026-12-29:** a negative
    value that names nothing is looked up once more as the unsigned number of its width (`Ubel::ReadEnumNamed`).
- **Caches enriched before `CorrectSubclassOffsets` recalibrates are never invalidated,** so
  `objClassName` / `enumName` can stay stale for the process on a layout where +0x2C is wrong.
  Relatedly, `Ubel.cpp:5327-5328` claims the family write "is not a data race" while the readers never
  take the lock.
- **`[P1-ENUMNAMES]` widening:** when `bUEnumNamesFailed` is latched, `GetEnumEntries` warns "truncated
  read, retry pending", which is false. The warning is unthrottled: one line per enum field per walk.
- ✅ **Done 2026-12-29, red then green; in build 3836.** The start of a run had the same shape and is fixed too. **`Sein` rotation:** a tailer that holds `-0.log` without delete-share makes the rename fail. The
  truncating reopen then silently destroys the previous 8 MB.
- **`Flamme`:** the scan thread and the pipe threads share `<cache>.tmp.<pid>` with no serialization.
- **`Dunste.SetEnabled(true)`** kills a pending collision restore before `ResolveCtx` can fail, and
  never re-arms it.
- **`Genau` Step 6.5:** can mark as measured an `FFIELD_NAME=0x28` that Step 5 had disproved. No known
  title reaches it.
- ✅ **Done 2026-12-29; in build 3839.** The templates carry the tracked comments again, and the gate reads the exports from the tracked
  `.def`, not from the machine's System32. **Gate gap:** `check_all.py` does not run `gen_proxy_forwarders.py winmm --check`, though the winmm
  files are generated.
- **Stale comments:**
  - ~~four places still say no test target compiles `Ubel.cpp` (`dll_core_test` has since 2026-08-25);~~
    none left (grep, 2026-11-23);
  - `VersionNeedleScan.h:257-260`;
  - `Heiter.cpp:464` vs `Grimoire.h:937`;
  - `GetCachedStructFields :2580-2587`.

⬜ **For the fix pass:**
- ✅ `[A2-UFUNC-TAIL-4X]` + the `WalkFunctions` +0x2C lead form one "UE 4.11-4.17 layout" change: a
  version-keyed constexpr pinned at the 4.17 / 4.18 boundary. (Done 2026-09-11, batch B07.)
- ✅ `[A2-TOPTIONAL-INTRUSIVE]` + the Find Refs twin + `technical-notes.md` land together. (Done 2026-09-11, batch B08.)
- `[A2-WALKCLASSEX-UNMAPPED]` + the `GetCachedStructFields` twin land together, with the `VirtualFree`
  test.
- `[A2-GNAMES-PTRSCAN-ABORT]` joins `[P1-GENAU-ABORT]`.
- `[A2-LAZY-LATCH-GUESS]` goes with the soft-path discriminator.
- `[A2-CRC-PATH-LS]` is worth a `%ls`-in-log gate so the next instance is caught mechanically.
  ✅ It has one (batch L11).

### ✅ A3 SWEPT 2026-09-10 `[TRACKB-A3-2026-09-10]` — the wire: 13 raised, 12 confirmed (4 MED · 8 LOW), 1 refuted

- **Scope: 7,409 never-audited lines in 60 files** — WIRE (`Fern`, `Frieren`, `Mimic`, `Stark`, `Tot`,
  the UI pipe client), CE-BRIDGE (proxy deploy, `ParamBufferBuilder`, the CE script generators) and
  WIRE-DTO (32 files, 25 never named by any audit).
- **Four finders:** one per cluster, plus **A3-X, a cross-transport lens** that held the pipe, the
  mailbox, the C ABI and the UI parser at once, which is the reason the plan put these in one wave.
- **Coverage reconciled:** 11/11, 11/11, 17/17, 32/32 files; no gap-fill.
- **Every lens hit its known positive:** `[P1-GENAU-ABORT]`'s latch guard, the FP1/FP2 pose residuals,
  the `[B30-REOPEN]` fix, `[W1-CONTAINER-STALE]` / `[P4-*]`.
- **Cost:** 12 agents, ~2.9M tokens.
- **Constraints:** source reads only, with no CE, game, UI or build, because CE was in use by another
  session. **Nothing fixed.** All four MEDs were re-read at their source by hand.

⭐⭐ **THREE OF THE FOUR MEDs BREAK THE FIX THEY SIT IN.** `[A3-B30-STALE-FLAG]` defeats
`[B30-REOPEN]`, fixed earlier TODAY. `[A3-ST1-SUPER-DRAIN]` defeats ST1's "our calls stop entering the
detour at all". `[A3-DEPLOY-CANCEL]` defeats AE20's "the token-taking commands carry a whole cancelled
reporting path". The fourth, `[A3-BOOL-NATIVE-NOWRITE]`, breaks the rule AA1 wrote down, and AA1 names
the very function that breaks it as its correct implementation. **Nine of the twelve are fix-pass
claims not kept**, the same shape as A1 (5/6) and A2 (7/9).

⭐ **The wire itself is measured clean where the plan feared it most.**
- **`Mimic.h` vs every mirror.** A3-X checked it against `CeMailboxLayout`, the generators' inline
  offsets and both Lua helpers, for **layout AND meaning: 0 mismatches**. That answers A1's lead: the C#
  side is still pinned only by `ContractVersion`, but today it agrees.
- **Fern reply keys vs `DumpService` parse sites, diffed mechanically:** 34 commands (A3-X) and the
  band DTOs (A3-D), **0 name or type mismatches**.
- **Reach re-derived at HEAD.** `Fern` reaches 374 module symbols, `Mimic` 43 and `Frieren` 140; 23 are
  reachable from all three and 89 from two or more. The in-band multi-exit functions were compared and
  **only `[A3-ST1-SUPER-DRAIN]` survived**. P3 on the transports is now bounded.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A3-ST1-SUPER-DRAIN]`, `[A3-DEPLOY-CANCEL]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 3 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): A3-B30-STALE-FLAG, A3-BOOL-NATIVE-NOWRITE, A3-FIRE-STRUCT-BOOLMASK. Grep the tag; tags resolve across files.

##### ✅ `[A3-CEFORM-4X-STALESLAB]` LOW — an ADDENDUM to `[A2-UFUNC-TAIL-4X]`, correcting that row (FIXED IN SOURCE 2026-09-11)

`InvokeScriptGenerator.cs:396`/`:420`. The A2 row said the CE mailbox path "only reports a wrong
`parmsSize`". But the CE invoke form bakes that wrong `parmsSize` as its zero-fill span, and `Mimic`
runs ProcessEvent **on the persistent 1024-byte slab**, which LIST_INSTANCES (every Freeze rescan), the
pose handlers and the pointer query all dirty.
- So on 4.11-4.17, struct and out-FString slots past NumParms carry the previous command's bytes.
- An out-FString assignment then frees a stale pointer inside the game.

A2's root fix cures it. The hardening is safe only as `max(PARMS_SIZE, max(Offset+Size))` clamped to
1024, never the walked size alone.

- 🟡 **Unfiled lead:** the CE form has **no 1024 clamp on any version**, and `Mimic` never refuses
  `ParmsSize > 1024` on the DLL side.
- ✅ **FIXED IN SOURCE 2026-09-11, the recorded hardening** (batch B07).
  - The CE form's zero-fill span is now `InvokeScriptGenerator.ZeroFillSpan`:
    `max(ParmsSize, max(Offset+Size))` over every param, the return slot INCLUDED.
  - It is clamped to `CeMailboxLayout.ParamsDataBytes`, 1024. That is Mimic.h's
    `paramsData[1024]`, read back by `InvokeScriptTests.ParamsDataBytes_MatchesMimicH`.
  - It is never the walked size alone.
  - Both call sites use it. That includes the direct no-input path: a return FString slot is the
    same stale-free hazard.
  - `PARMS_SIZE` still reports the DLL's number.
  - **Tests:** `InvokeScriptTests.ZeroFill_*`.
    - Red first (3): a wrong ParmsSize, the direct path's return slot, and the clamp.
    - The right-ParmsSize control was green both ways.
  - The 🟡 lead above is half closed. The CE form now clamps to the slab on every version; the
    DLL side still never refuses `ParmsSize > 1024`, which stays a lead, not filed.
  - ✅ **Review follow-up 2026-09-11 (adversarial review of d8a7f44f + d5e9148d + 9abc03c8: 8 survived, 1 refuted).**
    - **The clamp covered only the zero-fill.** A param at or past +1024 was still WRITTEN past the
      slab, and the call fired. `InvokeScriptGenerator` now computes the unclamped `RequiredSpan`
      and, past the slab, emits a refusal before the first round-trip: it says so and unticks.
      `ParamsPastTheSlab_*` was red first, and `ParamsInsideTheSlab_*` is the control.
    - **The DEBUG return decode was bounded by ParmsSize only**, which is 0 when unknown. It is now
      bounded by the slab in both the form and Copy AA Script (`BakedScript_DebugReturnPrint_*`).
      ⚠ That test was added with the fix, not before it, so it was never observed red; the
      mutation check is what shows it bites.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A3-RADIO-MIDDEPLOY]`, `[A3-CONTAINER-4096-ADVICE]`. Grep the tag; tags resolve across files.

##### ✅ `[A3-PTR-NAV-REPAINT]` LOW — a pointer that gains a target after refresh shows its name but no → button (FIXED IN SOURCE 2026-09-11)

`LiveFieldValue.cs:158-161`. `_ptrAddress` notifies `DisplayValue` / `ValueTooltip` / `EditableValue`,
but not `IsPointerNavigation`. That property drives the → button and the Ptr copy column. A pointer that
was null at the first walk therefore repaints its name after an auto-refresh, and cannot be drilled.
This is a P4-CONTAINER-BASE twin that P8 could not see, because `PtrAddress` IS observable.
- ✅ **Safe fix:** add the `[NotifyPropertyChangedFor]` attributes. Land them in the same-object
  staleness bundle, next to `[P4-CONTAINER-BASE]`'s `IsContainerNavigable` notifications.
- ✅ **FIXED IN SOURCE 2026-09-11, the safe shape, as the bundle's follow-up.**
  - ⚠ **It should have landed IN the bundle** (aa71e997), as this row and the A3 fix-pass notes say.
    The fix-pass inventory's completeness critic caught the miss.
  - **How it was missed:** the implementer's check for a bound navigability flag grepped for
    `IsNavigable`, which is unbound. The bound flags are `IsPointerNavigation` and
    `IsStructNavigation`.
  - **The fix:** `_ptrAddress` now raises both, plus `IsNavigable`.
  - **Red → green:** `Refresh_PointerGainsATarget_ShowsTheDrillButton` failed first (no
    `IsPointerNavigation` notification), then passed.
  - ✅ **Live 2026-12-30** (build 3847, DumperTest Shipping): a null `Instigator` given a target gained the → button, the
    target's address and its Ptr buttons on the next Refresh, with the row in view.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): A3-RECYCLE-GUID-FAILOPEN. Grep the tag; tags resolve across files.

##### ⛔ REFUTED — do not re-raise

- **`A3-W-START-RESURRECT`** — "a shutdown landing mid-auto-start is undone: the pipe restarts".
  - The mechanics are right, but the end state is FR1's **recorded, chosen option**: "keep serving but
    re-arm the mailbox poller"; "an aborted scan publishes INIT_FAILED" (audit-2026-08-13:552-562,
    commit cfaa5cdb).
  - It is only reachable through the autorun menu's Shutdown after a >25 s wedged scan.
  - ⛔ Do NOT remove `Tot::ResetShutdown` from `Fern::Start`, and do not gate `:890` without the
    maintainer reversing FR1.
  - The one safe piece: re-test `Tot::ShutdownRequested()` after the claim watcher's sleep.

##### Leads, not filed (unverified by a refuter unless stated)

- **Pipe-claim watcher never re-arms:** `s_claimWatcherStarted` (`Frieren.cpp:2298`) is never reset.
  After a Disable/re-enable, a deferring `UE5_StartPipeServer` never claims the pipe when the other
  holder exits. That is RELAUNCHPIPE's permanent deferral again.
- ✅ **Done 2026-12-29, red then green; in build 3836.** **Two-lane stall banner can stick ON:** `RaiseStalledIfChanged` fires outside its lock, and the
  consumer posts the event ARGUMENT. That is X7's symptom via a microsecond race.
- ✅ **Done 2026-12-29, red then green; in build 3836.** **The router's reconnect-both teardown** cancels the SURVIVING lane's requests with `TrySetCanceled`,
  so a bare OCE catch reads a game exit as a user cancel (AC10's promise, on that lane).
- ✅ `[PIPE-DISCONNECT-LATE-SEND]` (done 2026-12-29, red then green; in build 3836. The reader's own ending raced it too: a user's Disconnect could read as an error; LOW, read from source 2026-12-29): a request sent while the user's own Disconnect runs.
  `PipeClient.TearDownAsync` completes `_pending` and then clears it: one registered between the two is removed
  uncompleted, and a caller with no token waits for good; one registered after it ends as an `IOException`, not a
  cancel. **Fix:** remove the entries one by one, and let the late-death reap ask what kind of teardown it was.
- ✅ `[PIPE-CLOSE-WRITE-IN-FLIGHT]` (LOW-MED, found and done 2026-12-29, red then green; in build 3836): a disconnect with a
  request still being written threw out of the teardown (the writer refuses to be disposed), so the pipe stayed open and
  the client stayed "connected".
- ✅ `[PIPE-WRITE-NEVER-ENDS-2026-12-29]` (LOW-MED, found and done 2026-12-29, red then green; in build 3842): now and then
  a write whose pipe is closed under it is never told that it ended (seen in the test below, which hung about once in 55 runs under
  load). It kept the write lock, so every request behind it waited for good though the disconnect had finished, and so did
  every request of the next connection. A request now waits for its own end beside its write, and each connection has its own lock. A sender
  stopped between taking its writer and putting its request down, for a whole disconnect and reconnect, is told so too (in build 3843). Tests:
  `A_write_that_never_ends_holds_nothing_up`, `A_disconnect_ends_every_request_as_a_cancel_however_the_reader_ends`.
- ✅ **Live pass, third part `[LIVEPASS-C-2026-12-30]`** (build 3849, Shipping builds, through the pipe unless a line says otherwise):
  - `[FLY-NOCLIP-SWITCH-2026-12-30]`, `[FLY-MODE-NONE-2026-12-30]`, `[SEETHRU-FREED-ACTOR-2026-12-30]` (`fly_switch_live.py`, DumperTest, UE 5.4, all
    checks passed): with two characters, the one switched away from collides again while Fly goes on, both ways round; an OFF
    after a destroyed first one gives the second its collision; Fly turned on with the movement disabled gives back a mode the
    pawn moves in; a wall See-through hid and the game then destroyed left the record at once.
  - `[CEPTR-OBJECTS-2026-11-19]`: DumperTest56 (UE 5.6), in the register.
  - In Cheat Engine 7.7 on the same game: the invoke helper 1.8 called `KismetStringLibrary.Len` with "hello world" and read 11; the
    dissect module made a structure of 411 rows for `CharacterMovementComponent`, gave the same one the second time, and a new
    one after it was deleted `[DISSECT-FREED-STRUCTURE-2026-12-30]`.
  - `[RESCAN-SPARSE-TABLE-2026-11-24]`: UE 4.11, 4.23 and 4.27, in the register.
  - `[UE-OVERRIDE-411]`, `[UE-OVERRIDE-HINT-AUTO]`: on UE 4.23 and 4.27, 4.11 and 4.15 are refused and 4.18 to 5.4 accepted; on NEKOPALIVE
    (UE 4.11) 4.11, 4.15 and 4.17 are accepted and 4.18 to 5.4 refused, each time with the two offsets named and the version left as it
    was. Auto gave 423, 427 and 411 back at once.
  - `[VER-410-GATE]`, its last three checks: the six marker programs pass (A, D and F scanned, B, C and E refused); NEKOPALIVE is
    scanned, reads 4.11, and a function call works; the survey of both Steam libraries reads 23 programs, IS Defense
    alone below the floor.
  - `[SCANDRIVES-FLAT-PROJECT-2026-12-30]`: a scan of a real drive and `ac15_drive_oracle.py` gave the same 79 rows with the same names.
- ✅ The second code re-read of 2026-12-30, 22 defects, red then green; the panels first:
  - `[VS-CANCELLED-REFINE-2026-12-30]`: a cancelled Next Scan was finished by the DLL all the same, so Load More put rows of the pruned
    set under the old page. The panel now waits for it and shows what the session holds, single and group.
  - `[LIVEFUNCS-LEFT-DURING-START-2026-12-30]`: leaving the tab while Start was still being answered left the recording running.
  - `[DETECT-OLD-ROWS-BACK-2026-12-30]`: typing in Detect Stats' filter brought back the rows of the run before.
  - `[VS-DISCONNECT-STALE-ERROR-2026-12-30]`: Value Search and Game Classes showed the last game's error to the next one.
  - `[CLASSSTRUCT-SPARSE-SIGNATURE-2026-12-30]`: a sparse delegate's signature showed the fields of its class, not its parameters.
  - `[SDK-FLAG-BYTES-RUN-TOGETHER-2026-12-30]`, `[SDK-BP-UNALIGNED-TAIL-2026-12-30]`, `[SDK-CONTAINER-ENUM-2026-12-30]`: the SDK header put
    the flags of a second byte in the first one's unused bits, a Blueprint child's first variable past its parent's rounded size, and
    a 4-byte enum in an array as bytes. `compile_sdk_header.py` holds the first two to `static_assert`s; the 2026-09-05 audit's
    "skip packing" was measured on native classes.
  - `[DUMP-CONTAINER-TYPES-2026-12-30]`, `[DUMP-BOOL-BIT-2026-12-30]`: Dump All did not say what a map or set holds, nor which bit a packed
    flag is, so Compare called a retyped map or a flag that moved within its byte unchanged. It writes both from build 3849 on, Compare
    and `diff_dumps.py` compare them when both files have them, and Dump Explorer shows and searches them.
  - `[INVOKE-QUEUED-STRING-FREED-2026-12-30]`, `[INVOKE-BUSY-MAILBOX-2026-12-30]` (invoke helper 1.8): a call that ended as "still queued" lost its
    string buffers to the next one, and a command a generated script had left running was overwritten and reported as a success.
  - `[DISSECT-FREED-STRUCTURE-2026-12-30]`, `[DISSECT-OPTIONAL-WIDTH-2026-12-30]`: the dissect module returned a structure Cheat Engine had
    freed, and showed the low half of an optional's pointer as a decimal number.
  - `[CEFORM-UNREAD-ADDRESS-2026-12-30]`: the CE invoke form sent a null pointer or None for text it could not read in an address or FName box.
  - `[FLY-NOCLIP-SWITCH-2026-12-30]`, `[FLY-MODE-NONE-2026-12-30]`: Noclip across a character switch left the first pawn without collision for
    good, and Fly turned on in a cutscene gave back "no movement" when it was turned off.
  - `[SEETHRU-FREED-ACTOR-2026-12-30]`: after a level travel See-through un-hid by address, on freed actors or on ones the new level hides.
  - `[SCANDRIVES-FLAT-PROJECT-2026-12-30]`: a drive scan never found a UE5 game left in its package folder `Windows`, and one project folder lying
    on its own hid every other game beside or below it. A game in `WindowsNoEditor` or `Package` is now called by the folder above.
  - `[PROXY-SCAN-HELPER-EXE-2026-12-30]`: on a modular build a helper that sorts first (`EpicWebHelper.exe`) was taken for the game, so Load,
    Suggested and Confirmed described the wrong program. `[PROXY-LASTUSED-SHARED-NAME-2026-12-30]`: two listed games of one name no longer share
    a "last used" proxy.
- ✅ **A .usmap could not be read when a class had an optional list `[USMAP-NESTED-CONTAINER-2026-12-30]`** (2026-12-30, found
  by the live pass on DumperTest59, red then green, C++ and C#). `TOptional<TArray<X>>`, and an optional map, set or
  optional, was written as "optional, list" with nothing said of what the list holds, so a reader took the next record's
  bytes for it and every record after that was wrong. The DLL told the UI one level only. It now sends a side that is a
  container itself as a field of its own (`inner_of` / `elem_of` / `key_of` / `value_of`), to a depth of 4, and the
  export writes it whole. An enum wider than a byte inside a container comes the same way, so it is no longer written as
  a byte, a width that put a reader off by the rest of each element. With an older DLL a nested container is written as
  one of bytes: wrong for that property, and the rest of the file reads. **Live check done** (build 3848, UE 5.9
  Shipping fixture): the export reads whole, 13,304 structs, the optional arrays among them.
- ✅ **Live pass `[LIVEPASS-2026-12-30]`** (build 3847, DumperTest Shipping, UE 5.4, 24,575 objects, unless a line says
  otherwise; the fixture was repackaged that day with the new fields its README lists):
  - `[INT8-PREVIEW]`: `Int8Box` previews as `{Low=-7, High=250, ...}`, an array item of it as `{Low=-128, High=128, ...}`.
  - `[UBEL-ASCII-FIRSTCHAR]`: a Blueprint variable `生命值` and the field `能力` of a struct `屬性` are listed by the
    object walk with their values, and a property search for `生命` finds both classes.
  - `[SOLIDE-NATIVE-BOOL]`: God Mode took a Blueprint `bInvincible` on the pawn 00 → 01 → 00, and `get_trainer_offsets`
    gives it mask 1. Force OFF from Property Search's menu held `BP_FieldsA_C.bBpFlag` at 00, never FF, with the same
    field of the sibling class still 01; Clear all put 01 back.
  - `[DATATABLE-SUBCLASS-2026-12-23]`: a CompositeDataTable's 8 rows open with the right values. MirrorDataTable shares
    the code and was not tried.
  - The teleport from the app: a saved entry, two jumps of 200 uu, Teleport back to the exact place, no raw write. An
    entry of another map is hidden by "Current map only", refused by Teleport with no command sent, and moved to by
    Force teleport. It showed one defect: `[TPCOORD-DIST-STALE-2026-12-30]`.
  - Experimental gating: with the switch off the Coordinate Library card and the right-click menu are gone; back on, the
    card returns and the import that was pending reads "Import cancelled".
  - `[SEETHRU-HANDOFF-LEFTOVER]` (`seethru_handoff_live.py`, 5/5): with the game thread frozen, a second copy took over
    from one that had hidden an actor; the actor showed again 0.2 s after the thread was resumed.
  - `[DUMPER-SECOND-COPY-AUTOSTART]`: Cheat Engine called `UE5_TeleportSaveMarker` in the copy that had yielded, and the
    marker was in the active copy's list over its pipe.
  - `[A2-CABI-TELEPORT-PARENTREL]`: called from Cheat Engine, `UE5_TeleportGetPoseEx` gave flag 0, and 1 with the pawn
    attached and its world read made to fail (`l78_parentrel_arm.py`). After a jump `UE5_TeleportGetLastEx` gave the place
    before it with flag 0; a parent-relative pose did not replace it.
  - `[EXECCODEEX-NEGCTL-2026-08-24]`: `ue5_callDLL`'s own text, given `kernel32.Sleep`, returned after 2,000 ms for a
    2 s sleep, and for a 12 s one gave up at 5,015 ms with "Execution timeout". The next call worked at once.
  - `[CEXML-DROPDOWN-SELF-LINK]`: two exports with a `State` of different enums, pasted through Cheat Engine 7.7's paste
    window in either order; all four rows show their own enum's name, and still do after the other export is deleted.
- ✅ **Live pass, second part `[LIVEPASS-B-2026-12-30]`** (build 3847; DumperTest58 Shipping, UE 5.8, 34,596 objects, for the
  first four, then DumperTest Shipping, UE 5.4, with Cheat Engine 7.7):
  - `[VND9-01]`: a soft reference to an actor reads
    `/Game/ThirdPerson/Lvl_ThirdPerson.Lvl_ThirdPerson:PersistentLevel.DumperTest58Anchor_<n>` and resolves to it.
  - `[VND9-04]`: Utf8 and Ansi strings show their text as plain fields, in an optional, in an array and in a struct array;
    a value search finds each one and a next scan keeps it.
  - `[VND9-02]`: Structure Dissect shows `Str8_Plain` and `StrA_Plain` as 8-byte pointer rows whose target is the text.
  - `[RESCAN-SPARSE-TABLE-2026-11-24]`: 24-byte items, object at +0x08, 200 of 200 named, no "not trusted" line.
  - `METHODE-STALE-LOGPATH`: the CE plugin's inject menu item on a 32-bit process. Its dialog names init-0.log under
    `%LOCALAPPDATA%\UE5CEDumper\Logs\`, in Cheat Engine's folder and in the game's, and both folders exist.
  - `[CE-CLEARALL-3DIALOGS]`: with the game paused, Clear all markers waited 10,000 ms, raised one dialog and unticked;
    before and after that it took 47 ms with none, and the pipe then listed every marker as empty.
  - `[CEXML-PAD-ROWS]`: with "Pad by the live count" on, an array of 4 came as 8 rows and a map of 6 slots as 16, each live
    row equal to Live Walker's. The map's removed first slot read -1; once the game added an item, that row read the new
    key and value, and the array's rows followed the array to its new block.
  - The app with 4,005 coordinates: importing them held the window for 151 ms, scrolling and a two-word filter for 73 ms at
    most. Cheat Engine's picker did stutter: `[COORDPICKER-FILTER-SLOW-2026-12-30]`.
  - `[AOBM-DISSECT-INJECT]`: the structure "Push to CE Structure Dissect" builds against the same export read by Cheat
    Engine's own Import: 5,526 rows, 1,206 of them single bits, equal in path, offset, name, type, size, bit place and
    display. Rows that are not bits keep CE's default bit size, which CE uses for bits only.
  - `[W5-OFFSETS-MAILBOX]`: inside Cheat Engine the helper answers `false, dll-not-initialised` for -10 and `dll-too-old`
    for -1. The replies were put in by hand: a DLL of today never gives -10 here, because the command needs no scan.
  - `[BOOL-NATIVE-SEARCH]` step 2: Freeze from Property Search on `bPlainBool` made a script without a mask, on `bFlagA`
    one with `boolMask = 0x01`. Both ticked, the bytes went 01 to 00 and 05 to 04. Without the freeze helper in the table
    each says so and unticks.
  - `[DENKEN-WRITE-SITES]`: "Write site in CE" on `StartFrameOffset` of `SetStartOffset` put CE's disassembler on
    `mov [rsi+00000100],eax`, the address the dialog lists.
  - `[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS]`: INV on the view of `Map_Churn` made a record for `DumperTestActor`; run, it took
    one item out of the map. A Locate that ends inside a container still has no host.
  - `[QUERYPTR-LOG-ABSENT-LABEL]`: Get GWorld twice logs the push, then "already in CE's table, nothing added"; with Cheat
    Engine closed it logs `clipboard XML (AOBMaker absent)`.
  - `[INV-TOOLTIP-CLIPBOARD]`: with Cheat Engine closed INV is grey and its tooltip says it needs the AOBMaker plugin.
  - `[W2-MS-PROMISE]`: with the level's WorldSettings pointer null and the object itself marked as a template (both put
    back after), Apply on the world lever says "No WorldSettings — enter a level first.", the badge reads Unavailable and
    nothing is held. With the pointer alone null the lever still works, through the live object.
- ✅ `[COORDPICKER-FILTER-SLOW-2026-12-30]` **done 2026-12-30, red then green.** The Coordinate Library picker in Cheat Engine
  filled up to 2,000 rows again for every key typed in its filter box, about 3 s each at 1 ms a row. It now shows 500 rows
  at most and fills once, 250 ms after the last key. In CE 7.7 with 4,005 entries, six keys took 62 ms and the list was
  right 0.6 s later; closing the window during the wait leaves nothing behind. A table saved before keeps the old list.
- ✅ `[HOOK-MOVED-ADDRESS-2026-12-30]` **done 2026-12-30, red then green.** When the version table's guess for ProcessEvent's
  slot never fired and the next detection found another address, the first address stayed patched while the detour ran the
  new address's original: a later call of the first function ran ProcessEvent with that function's arguments. The first
  address is now switched off (its own code back, its trampoline kept) before the second is hooked, and it can be hooked
  again. Tests: `stark_dispatch_test` HOOK moved. Not seen on a game: it needs a wrong guess followed by a right one.
- ✅ Batch of 2026-12-30, 26 defects, each red then green, in build 3846. Coordinate library:
  - `[COORDLUA-CRLF-2026-12-30]`: the Lua import refused a script whose lines end in CR LF.
  - `[COORDCSV-BLANK-XYZ-2026-12-30]`: a blank x, y or z in a CSV was read as 0. It is a bad line now.
  - `[COORDCSV-ANSI-2026-12-30]`: a CSV that Excel saved in the PC's code page came in with broken names. It is read in that code page, with
    a note.
  - `[COORDSTORE-LOCKED-2026-12-30]`: a library another program held at start was then saved over with an empty one. It is copied aside.
  - `[COORDIMPORT-STALE-2026-12-30]`: an import preview did not follow the Replace box or an edit made under it.
- ✅ The same batch, Call Trace, Self-Test and exports:
  - `[TRACE-DISCONNECT-DURING-BUILD-2026-12-30]`, `[TRACE-ONLY-PARAMS-BOX-2026-12-30]`, `[TRACE-EXPORT-HALF-2026-12-30]`,
    `[TRACE-OFFER-FREED-2026-12-30]`: a trace built across a disconnect read as the new connection's, and its
    release could free that game's own recording; the filter box did not follow the
    list; a failed export left half a file; Start offered a trace that the pending stop then freed.
  - `[SELFTEST-OLD-GAME-2026-12-30]`: the last game's Self-Test and process figures stayed up for the next one.
  - `[INVOKE-RESULT-SIGN-2026-12-30]`, `[CSX-INT32-SIGN-2026-12-30]`: an int8 result read unsigned and a uint32 one signed; structure exports
    showed a negative int32 as a large number.
- ✅ The same batch, snapshots and search pages:
  - `[SNAPCAP-OTHER-GAMES-DB-2026-12-30]` (HIGH): a capture that ended after another game connected was finished, or thrown away, in the
    other game's database; one whose game changed before the first fetch saved the other game's objects as its own. It stops.
  - `[SNAPROW-GATE-PICKS-2026-12-30]`: the per-row buttons went by the snapshots picked now, not by those the rows came from.
  - `[SPC-OLD-ROWS-BACK-2026-12-30]`, `[PIVOT-OLD-ROWS-BACK-2026-12-30]`: typing in a filter brought back the rows of an earlier run.
  - `[PIVOT-USE-STALE-SNAPSHOT-2026-12-30]`: Use on a found target could pick a snapshot that is no longer in the list.
  - `[DUMPEXP-MATCH-FAILED-EMPTY-2026-12-30]`: a live match that failed left the list empty with no reason.
- ✅ The same batch, the DLL:
  - `[HOLD-RETURNING-PAWN-2026-12-30]` (HIGH for Movement, and Time the same): a party swap there and back multiplied the held value
    again, and a reset then restored the held value. Each object a hold has written keeps its own base, for as long as it still holds
    that write: a value the game gave it meanwhile is a new base, and a reset leaves it alone. A new pawn at the
    held one's address is met as new. A pawn left behind at the reset still keeps the held value: it may be freed already. One left for a
    vehicle without a movement component, or for no pawn at all, keeps its base whatever the game wrote meanwhile: a cutscene's slow walk
    would otherwise become the normal speed.
  - `[SEETHRU-GAME-HIDDEN-2026-12-30]`: a wall the game itself hides took See-through's depth, and was shown again when the view moved.
  - `[TELEPORT-ROT-TILTS-2026-12-30]`: a cursor jump handed the view's pitch to the body. It keeps its own rotation.
  - `[POV-ATTACHED-RELATIVE-2026-12-30]`: the camera card gave a mounted pawn's parent-relative position as its world one.
  - `[EDEL-CUT-BEFORE-MARGIN-2026-12-30]`: with a result limit of 1, an unclear target was picked as if it were clear.
  - `[FLOAT-RANGE-EXACT-2026-12-30]`: a scan of every width for 1e-50 found each float 0, and for 1e39 each infinity.
- ✅ `[ADJSYM-SHARED-2026-12-29]` (LOW, found and done 2026-12-29, red then green; in build 3843): pushing a pointer's adjusted symbol to Cheat
  Engine twice made two records of one name, and unticking either removed the symbol the other still used. The name is counted now, as the
  other pointer scripts count theirs.
  The count also let go of nothing after a game restart or a File > Open, where Cheat Engine drops the rows without their untick:
  the symbol, and for Get GameEngine its buffer, then stayed for good. A row that is no longer ticked, or whose ID is another
  record's by now, holds nothing.
- ✅ `[HELD-NO-PAWN-2026-12-29]` (MED, found and done 2026-12-29, red then green; in build 3843): Move Speed, Gravity, Super Jump, Gravity Direction and both
  time cards said "Unavailable" for a hold that was on while no pawn or level existed (menu, loading). The DLL applies it to the next
  one, and the hotkey sent another ON where the user wanted OFF. They now read "ON (pending)".
- ✅ `[GODMODE-OFF-NO-PAWN-2026-12-29]` (LOW, found and done 2026-12-29, red then green; in build 3843): God Mode's Force OFF with no pawn said "the flag
  will apply once a pawn exists". Nothing is held after an OFF.
- ✅ `[SCAN-OFFSETS-VERDICT-2026-12-29]` (MED, found and done 2026-12-29, red then green; in build 3843): after Start Scan (a game loaded through a proxy
  DLL) the warning that the offsets were not measured never showed, as `scan_status` does not carry that verdict and the state then reads
  "validated". The UI now asks for it, as a connect does.
- ✅ `[INJECT-ROW-OWNS-NOTHING-2026-12-29]` (LOW, found and done 2026-12-29, red then green; in build 3843): when the scan took longer than the inject
  script waits, or start-up failed, the row stayed ticked and its untick did nothing, though the DLL was in the game and its server came
  up later. The row now owns what it loaded. Where the DLL never showed its state the row is unticked. `UE5CEDumper.CT`'s own record
  already unticks in both cases.
- ✅ `[FLY-PRESET-OFF-2026-12-29]` (LOW-MED, found and done 2026-12-29, red then green; in build 3843): with two Fly key presets ticked,
  unticking the older one stopped the flight the newer one had taken over. A record now ends only its own, and that of a row
  which was deleted while it flew.
- ✅ `[COORDLIB-SECOND-RECORD-2026-12-29]` (MED, found and done 2026-12-29, red then green; in build 3843): ticking a newer Coordinate Library record
  while an older one's window was open brought up the old window, with the old list, and both rows stayed ticked. It now closes that
  window, which unticks its record, and opens its own. Checked live in Cheat Engine, two records ticked in turn: each showed its
  own list, the other row unticked, and no window was left.
  A window left open by a row that is deleted since no longer reads that row when it closes.
- ✅ `[TRAINER-SETUP-AGAIN-2026-12-29]` (MED, found and done 2026-12-29, red then green; in build 3843): the standalone trainer's timers live in
  Cheat Engine, not in the game or the table. Ticking Setup again after a game restart or a reopened table left the old ones running with
  nothing to stop them: speed was forced with its row off, and ticking the row multiplied it twice. Setup now ends them first, and
  nothing is written in a process other than the one Setup ran in.
  The rows of the last Setup are unticked with it, a row ticked before Setup after a restart is refused, and the state of an
  older version's trainer no longer stops Setup with an error: its God Mode and Fly are put back.
- ✅ `[TRAINER-SETUP-UNTICK-2026-12-29]` (LOW, found and done 2026-12-29, red then green; in build 3843): unticking Setup turned every cheat off
  and left their rows ticked. It now unticks them.
- ✅ `[SCRIPT-NAME-PERCENT-2026-12-29]` (MED, found and done 2026-12-29, red then green; in build 3843): the Freeze script put the
  property's name into a `string.format` text that runs after the freeze has started, so a name with a `%` raised there: Cheat Engine
  left the row unticked and the freeze ran on with nothing to stop it. The baked invoke's return line had the same. No game with such a
  name is known here. Names are concatenated now.
- ✅ `[INVOKE-RETURN-SIGN-2026-12-29]` (LOW, found and done 2026-12-29, red then green; in build 3843): an invoke script printed a return of
  -1 as 4294967295 (int32), 65535 (int16) or 255 (int8), and the verify path a large uint32 as negative. The UE type now picks the read.
- ✅ `[STALL-BANNER-AFTER-DISCONNECT]` (LOW, found and done 2026-12-29, red then green; in build 3837): the interactive lane goes down first and the
  banner is cleared; a first "stalled" reply on the bulk lane then puts it back. `GameThreadStalledLevel.Reset` on the
  next connect raises nothing, so it stays until the next stall ends. Connecting again while connected (Inject on the open
  game) forgot the level without a word too; it now says so. **Fix:** clear the banner on connect too, and
  ignore a level that arrives while disconnected.
- **`Fern::RunScan` ignores `UE5_Init`'s return** and publishes `scanned:true` over an aborted scan: a
  P3 twin of FR1/D5, reachable only via the unbound RunScan thread.
- **`Mimic::StopThread` runs before `Stark::Shutdown`.** A CE invoke pending on a paused game adds
  3 s to Disable and repopulates the mailbox.
- **Invoke error texts:**
  - ✅ **Done 2026-12-29, red then green; in build 3837.** `-3` renders as "(ProcessEvent offset not found)", but also means "distrusted";
  - ✅ **Done 2026-12-29:** `DeferAndWatch` publishes INIT_READY where `Mimic.h` defined INIT_SKIPPED. It is deliberate
    (another copy does serve the pipe), so `Mimic.h` now says so.
- **`get_ce_pointer_info`'s `flat_layout` is never parsed by the UI:** `DumpService.GetCePointerInfoAsync`
  drops it, and no production code calls that method -- UNDECIDED over an empty host. ⚠ **Corrected 2026-11-19
  (`[CEPTR-OBJECTS-2026-11-19]`): the pipe command itself HAS a production caller.** Since Stage D1 (2026-11-11) the
  MCP tool `read_ce_pointer` (`McpTools.cs`) sends it and forwards the DLL's reply as is (`McpTools.Pipe` strips only
  `id`, `ok` and the timing keys), so `flat_layout`, `warning` and the chain reach the AI unparsed.
- **CE generators:**
  - ✅ **Done 2026-12-29, red then green; in build 3838.** `[FREEZE-KEY-SHARED]` The last tick on a field takes over,
    and the record it took over from is unticked, one saved by an older build too (an older one ticked last takes over
    without unticking, as before). Freezes narrowed to other classes (`className` edited in the script) or by a `filter`
    run side by side; nothing notices that a class and its subclass share instances, where both then write.
    `FreezeScriptGenerator`'s `FREEZE_KEY` is shared by two freeze records on the same field, so
    enabling the second silently stops the first;
  - ✅ **Done 2026-12-29, red then green; in build 3838.** `[DISABLE-OFF-LOST-UNSAID]` In every stateful toggle, not Time
    Dilation alone: an OFF a running game did not take is printed (never a dialog), and says how to repeat it. Not
    after the DLL was stopped: it let go of everything then.
    TimeDilation's `[DISABLE]` uses SilentReturn, so a busy mailbox leaves the cheat running with the
    record unticked;
  - several generators hand-roll closes or unticks (B15-class exposure against the MUST rule; they
    behave the same today).
- **`RecycleBinPolicy` leads:** whether Explorer still honours `UseGlobalSettings`; ✅ `MoveToRecycleBin`
  lacks `FOF_WANTNUKEWARNING`, so a file larger than the bin is nuked with rc=0 (**fixed 2026-12-29:** such a file is
  refused before the call, by the bin's `MaxCapacity`; read from the settings, not tried on a bin made small).
- **`ContainerGeometry.SetStrideOf`** repeats A2's TSet `alignof >= 16` claim, so the UI inherits the
  DLL's under-stride. Fix the two together.
- ✅ **`AddressHelper.TryNormalizeAddress`** (out of band) treats a hex-letter base as a module name and
  never compares that name to the game module. Its consumers only read. **Fixed 2026-12-29:** a base that is all hex is
  an address and takes the offset, and the name of another module is refused as an invalid address.
- **Latent:** `list_enums` / `pe_profile_get` emit `truncated` and nothing reads it. The harm is
  unreachable while handlers stay connection-bound.
- **Stale comments:**
  - four sites still say `g_perCommand` clears only at the first accept;
  - `Frieren.cpp:3` "~30 C ABI exports";
  - `ConnectWithRetryAsync`'s give-up line renders green.

⬜ **For the fix pass:**
- `[A3-BOOL-NATIVE-NOWRITE]`, `[A3-FIRE-STRUCT-BOOLMASK]` and `[A2-STRUCT-PREVIEW-BOOLMASK]` form one
  **"bool mask, end to end"** change: collect the mask on UE5, add `bool_native`, and fix every write
  and preview path in one commit.
- `[A3-B30-STALE-FLAG]` lands in both artifacts together, and its live check needs CE (**ask first**).
- `[A3-ST1-SUPER-DRAIN]` needs a live check, which also needs CE (**ask first**).
- `[A3-DEPLOY-CANCEL]` and `[A3-RADIO-MIDDEPLOY]` are one Proxy Deploy change.
- `[A3-PTR-NAV-REPAINT]` joins the same-object staleness bundle.
- `[A3-CEFORM-4X-STALESLAB]` rides on `[A2-UFUNC-TAIL-4X]`.

### ✅ A4 SWEPT 2026-09-10 `[TRACKB-A4-2026-09-10]` — the feature surfaces: 18 raised, 14 confirmed (4 MED · 10 LOW), 4 refuted — TRACK B IS CLOSED

- **Scope: 10,346 never-audited lines in 81 files, across seven clusters:** AURA-GRAPH, SNAPSHOT,
  PIVOT-SPC, VALUESEARCH, LIVEWALKER, OBJTREE, EXPORT and TELEPORT.
- **Five finders, not the plan's four:**
  - A4-1: Aura + Snapshot + Pivot/SPC
  - A4-2: Value Search
  - A4-3: Live Walker
  - A4-4: the browse panels + the exporters
  - A4-5: Teleport + the gameplay modules
- **Coverage reconciled:** 21/21, 7/7, 7/7, 29/29 and 17/17 files; no gap-fill.
- **Every lens hit its known positive:** `[P1-SPARSEDELEGATE-REFS]`, `[P5-GROUP-ADVICE]`,
  `[A3-CONTAINER-4096-ADVICE]` + the LWREFRESH loop, `[P3-SDK-GUESSED]` and `[P1-SEETHRU-GIVEUP]`.
- **Cost:** 15 agents, ~3.7M tokens.
- **Constraints:** source reads only, with no CE, game, UI or build. **Nothing fixed.** All four
  MEDs were re-read at their source by hand.
- **Evidence beyond reading:**
  - decompiled Avalonia 12.1.x (DataGrid and Base);
  - fetched CUE4Parse's enum readers;
  - vendored UE 5.8 unversioned serialization, Dumper-7 and RE-UE4SS;
  - Python models of the CDOSCOPE preview loop, the AB4 verdict chain and the export anchor/clean order.

⭐⭐ **THIRTEEN OF THE FOURTEEN ARE FIX-PASS CLAIMS NOT KEPT.** Each fix is named with its tag in the
rows below; they are CDOSCOPE, AB4, V4, e88190ba, e0dec505, X5, CEPATHS, audit #5 W1, Z10,
D4B-DELEGATEPAD, BADGEPRIME and AF5. Across Track B the count is **34 of 41**. See the close-out at the
end of this section.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-NAV-BACKFIRST-GRAFT]`. Grep the tag; tags resolve across files.

##### ✅ `[A4-EDIT-STALE-PENDING]` MED — reopening an edited cell and closing it without typing writes the PREVIOUS edit into the game again (FIXED IN SOURCE 2026-09-11)

`LiveFieldValue.cs:578-583` + `LiveWalkerPanel.axaml.cs:448-459`. `_editableValue` is set only by the
editor's TwoWay binding and is never reset. Since LWREFRESH the row object survives the post-commit
refresh, so the last typed text survives with it. The refuter decompiled Avalonia to confirm two
things:
- **Opening the editor does not overwrite it:** `BindingExpression.StartCore` publishes to the
  target before subscribing.
- **Committing does not push the TextBox either:** the template column's `CellEditBinding` is null.

**Scenario:** type 250 into Health and commit; the game drops Health to 57; double-click the cell and
press Enter without typing. 250 is written again, with *"Written: Health = 250"*. An older variant
needs no refresh at all: Escape, then reopen and Enter. Under `[P4-OTHER-INSTANCE]`, instance A's text
is written into instance B. *(That cross-instance variant is closed by the `[P4-OTHER-INSTANCE]`
gate, 2026-09-10: a different object now gets fresh rows. The same-object variants stand.)*
- ✅ **Safe fix:** reset the pending value when an edit BEGINS. `FieldGrid_BeginningEdit` calls a
  `LiveFieldValue.ResetPendingEdit()` after its `!IsEditable` check. This also closes the Escape
  variant.
- ⛔ **Unsafe:**
  - resetting in `CopyLiveValuesFrom` only: it misses the Escape variant, and a mid-edit refresh
    would drop typed text;
  - going back to row replacement;
  - comparing against the current value, which silently drops a deliberate re-type.
- 🟡 **UNDECIDED, same loop:** the in-place branch clears the `IsEditing` latch unconditionally
  (`:6562`) while an editor may now survive the copy.
- ✅ **FIXED IN SOURCE 2026-09-11, the recorded safe shape** (fix-pass batch B02).
  - **The fix:** `LiveFieldValue.ResetPendingEdit()`, called by `FieldGrid_BeginningEdit` right after
    the non-editable veto. This also closes the Escape variant.
  - **Deliberately kept:** the refresh's copy does not reset the pending text, and there is no
    "same as current" comparison. The first is pinned on `CopyLiveValuesFrom`. The second is
    pinned on the model AND, since the review follow-up, in `FieldGrid_CellEditEnded`'s commit
    decision, where the unsafe comparison would naturally go.
  - **The batch's adversarial review:** 3 survived, all LOW, all about the tests and comments; 2
    refuted. It was repaired in a follow-up commit, and the production code is unchanged.
    - **The hook pin was weak:** it compared raw substring positions, so it stayed green with the
      call moved INTO the veto block or commented out. It now reads code lines only (the
      `CodeOnly` rule) and requires the call after the veto block's end.
    - **A new pin reads `FieldGrid_CellEditEnded`:** the commit is exactly "a non-empty pending
      value", and nothing current is read.
    - **Comments corrected:** the pending text is also written when the bool ComboBox is picked, not
      only when the user types; and `GetPendingEditValue` does not "fall back to the getter".
    - **Mutation-checked:** 4 mutants (the call moved into the veto, the call commented out, the
      guard removed, a comparison added) were all killed, and each file was restored by sha256.
  - **Tests:** the code-behind hook cannot be driven by a VM test, so it is pinned by reading the
    code-behind back (the `ClassListCapTests` pattern). That pin failed first ("must call
    `ResetPendingEdit()`"), then passed. The semantics are pinned on `LiveFieldValue`: a reset
    empties the pending text, the editor still opens on the current value, and a deliberate
    re-type of the current value is still committed.
  - 🟡 **Still undecided:** the `IsEditing` latch above is not part of this fix, and still needs
    its live experiment.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-PARENT-CRUMB-VTABLE]`, `[A4-USMAP-ENUM-UNDERLYING]`. Grep the tag; tags resolve across files.

##### ✅ `[A4-USMAP-CONTAINER-ENUM]` MED — a container's TEnumAsByte inner is exported to USMAP as a bare ByteProperty (filed 2026-09-12 by review 3; FIXED IN SOURCE 2026-09-12)

`UsmapExportService.cs` `WriteInnerPropertyTypeFromField` + `Ubel.cpp:1298-1318`. B24's Arm 3 writes a
TEnumAsByte as the canonical `[26][0][enumName]`, but only at the top level. A `TArray` / `TSet` / `TMap` /
`TOptional` whose inner is a TEnumAsByte still goes out as `[8][0]`. The walker's container branches set the
inner's type, struct and object class, never its enum: nothing named `inner_enum` exists in `dll/` or `ui/`.
- **Why it matters:** in the vendored UE 5.8, an array of an enum-carrying byte cannot bulk-serialize
  (`PropertyArray.cpp:121-126`), and each element serializes BY NAME (`PropertyByte.cpp:66-112`). A
  consumer handed a plain 1-byte ByteProperty inner reads 1 byte against an 8-byte FName and misaligns.
  Dumper-7 (`MappingGenerator.cpp:195-213`, the `:226` recursion) and RE-UE4SS (`Generator.cpp:90-92`,
  `:256-263`) both emit `[8][26][0][E]`.
- B24's header called a container enum desync "doubtful". That holds for an FEnumProperty inner, which we
  already write as `[26]`. For a TEnumAsByte inner the same FName fact makes it certain.
- ✅ **Fix shape:**
  - the walker reads the container inner's `FBYTEPROP_ENUM` (Array / Optional, Set, and the Map key and
    value) and publishes it as a new additive key, e.g. `inner_enum`;
  - `WriteInnerPropertyTypeFromField` gains the Arm 3 branch.

  A UI-only fix cannot work, because the enum name is not on the wire.
- By comparison the top-level Arm 3 is display-only: a top-level TEnumAsByte serializes as an integer.
- ✅ **FIXED IN SOURCE 2026-09-12, the recorded fix shape** (batch B32).
  - **DLL.** `WalkClassEx` reads each container inner's own UEnum, with the same validation as the field's
    own `enumName`: `FBYTEPROP_ENUM` for a TEnumAsByte, `FENUMPROP_ENUM` for an EnumProperty. It stores it
    in four new `FieldInfo` fields: `innerEnumName` (Array / Optional), `elemEnumName` (Set), and
    `keyEnumName` / `valueEnumName` (Map).
  - Fern publishes them as `inner_enum` / `elem_enum` / `key_enum` / `value_enum`. Additive keys, and the
    CE mailbox is untouched.
  - **UI.**
    - `FieldInfoModel` carries the four enum names.
    - `WriteInnerPropertyTypeFromField` gains the Arm 3 branch, so a TEnumAsByte inner writes `[26][0][E]`.
    - Each caller now passes the inner's OWN enum: arrays used to pass the field's always-empty
      `EnumName`, and sets and maps passed `""`. An EnumProperty inner therefore carries its real name
      instead of "None".
    - `RegisterPropertyNames` registers all four names, and the band header records the fix.
  - **Tests, red first:**
    - a pool-faking `CONTAINERENUM` block in dll_core_test (an Array's TEnumAsByte inner, a Set's
      EnumProperty element, a Map's TEnumAsByte key);
    - the byte-exact USMAP shapes for an array and a map;
    - the parse.

    A plain byte array, and a Map value with no enum, are the controls. 6/6 mutants killed; dll_core_test 243/243; UI 5148/5148.
  - ⚠ **Survivor by construction:** Fern.cpp's four keys, which no test target compiles.
  - ~~⬜ The offline Dump All JSONL lacks the inner enums, so a USMAP built from an offline dump lacks them.~~
    False (review 5): no USMAP is ever built from an offline dump. `GenerateUsmapAsync` reads live `walk_class`
    replies only, so extending the JSONL would change no USMAP output.
  - ✅ **Review 5 follow-up 2026-09-12** (of 53baca47: three LOW, one refuted by one skeptic).
    - **The Set and Optional arms were unpinned.** Reverting either to its exact pre-fix code passed every
      test. Byte-exact tests for both now. 2/2 mutants killed; UI 5195/5195.
    - ⚠ **Still unpinned, and said so:** the DLL's Map-value and Optional-inner enum reads. The CONTAINERENUM
      fixture has an IntProperty value and no OptionalProperty; a later fixture should add both.
    - **L39's example was wrong.** No collision component declares a `TArray<TEnumAsByte<E>>`; it now names one
      that exists.

> 📦 **Archived 2026-11-20:** 4 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-CDOSCOPE-ANCESTOR]`, `[A4-CDOSCOPE-NESTED-PREVIEW]`, `[A4-PIVOT-CROSSGAME-ID]`, `[A4-AB4-UINT64]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): A4-AB4-BETWEEN, A4-DELEGATE-ARRAY-PAD. Grep the tag; tags resolve across files.

##### ⛔ REFUTED — do not re-raise

- **`A4-2-2`** "the All-fields token is global, so slot B's click drops slot A's list". The command is
  a default `AsyncRelayCommand`, which disables every bound button while one fetch is pending, so the
  second click cannot happen. The token's justifying comment is inaccurate; correct it.
- **`A4-4-02`** "ClassStruct / ObjectTree ClearOnDisconnect leaves IsLoading stuck". The in-flight
  load's failure continuation is Posted BEFORE the reset, and at higher dispatcher priority (Normal vs
  Default, from decompiled Avalonia.Base). So the ticketed `finally` clears the flag first. Lead,
  unmeasured: ClassStruct's `ClearOnDisconnect` never calls `ClearError`.
- **`A4-5-2`** "ClearAll's busy bail still clears the markers". The mechanism is RECORDED (the "Clear
  all markers can raise three dialogs" row, d515ec19, byte-identical code). **But its recorded fix is
  insufficient**: a flag at the top of the slot loop cannot stop slot 0's `:266` write after the modal.
  The safe repair is `if hadError then break end` right after each wait. That row is amended in place.
- **`A4-5-3`** "TeleportRelative's landing publishes a parent-relative pose unflagged". `pattern_p3.py
  outparams` at HEAD lists exactly these sites, and `[PATTERN-P3-2026-09-10]` ruled them
  ALREADY-RECORDED under `[POSEATTACH]`.

##### Leads, not filed

- ✅ **Done 2026-12-29, red then green; in build 3834.** **Float Exact twin:** live Value Search matches `513.36` against a float `513.36f`; Snapshot Group
  / SPC never do. `SnapshotNumeric.ExactMatch` compares the float against the user's double.
  Unmeasured.
- **Value Search on a two-lane disconnect:** a game crash mid-scan may read "First Scan cancelled."
  (AE23-shaped). The experiment is written in the result.
- **Group refine:** it re-targets slots in place before knowing every slot parses (`Fern.cpp:3674-3707`).
- **Live Walker refresh inside a container view** shrinks a full-length scalar array back to
  ArrayLimit rows. `[P4-CONTAINER-BASE]` calls that branch correct only below the limit. → **Filed** as `[WALK-REFRESH-SCALAR-SHRINK]` after L60's run hit the same branch through the Array Limit slider (2026-09-23); a Refresh at an unchanged limit is still code-read only.
- **Solide SOLIDE-REFUSAL:** a refused re-arm has already changed the job's value. Unreachable from the
  UI today. (✅ Fixed 2026-12-22, `[SOLIDE-HOLD-GAPS-2026-12-22]`: a refused re-arm puts the hold back as it was.)
- **Laufen's B22 refusal** lands on the "no pawn" message, widening `[W2-MS-PROMISE]`. (✅ Covered by B21: that message no longer promises anything.)
- ✅ **Done 2026-12-29, red then green; in build 3834.** **`UsmapExportService.GenerateUsmapAsync`** drops classes whose walk throws, without counting them
  (P1).
- ✅ **Done 2026-12-29, red then green; in build 3836.** Property Search has no such pass. **Interesting Functions / Properties / Console / Property Search `ClearOnDisconnect`** do not
  supersede an in-flight Task.Run scoring pass. The window is sub-second.
- ✅ **Done 2026-12-29, red then green; in build 3838.** **Serie off-by-one** at `maxChunks`. Effect near nil.
- **A third `[A2-TOPTIONAL-INTRUSIVE]` twin** in Value Search's V1c gate. String scans only.
- **Stale comments** say no test compiles `Aura.cpp`.

---

#### ⭐⭐ TRACK B CLOSE-OUT — the >2026-08-03 blank is swept

| wave | lines | finders | raised | confirmed | refuted | fix-pass claims not kept |
|---|---:|---:|---:|---|---:|---:|
| A1 APP-SHELL | 6,695 | 3 | 7 | 6 (1M 5L) | 1 | 5 / 6 |
| A2 DLL core | 7,334 | 4 | 11 | 9 (2M 7L) | 2 | 7 / 9 |
| A3 the wire | 7,409 | 4 | 13 | 12 (4M 8L) | 1 | 9 / 12 |
| A4 feature surfaces | 10,346 | 5 | 18 | 14 (4M 10L) | 4 | 13 / 14 |
| **Total** | **31,784** | **16** | **49** | **41 (0H 11M 30L)** | **8** | **34 / 41** |

- **Coverage:** every assigned file in every lens was opened (the reconciliation never needed a
  gap-fill), and every known positive was reported.
- ⭐ **The finding of the whole track: 34 of the 41 are repairs that state a claim they do not keep.**
  The claim sits in a comment, a commit body, a doc row, or a test that pins it. The recurring
  mechanism is a fix that reached some of its twins and not the others: the third producer, the third
  handler, the other exit, the sibling panel, the batch form of a per-row button. The June band was
  new code, and its defects were mostly P1 / P3. This band is FIX code, and its defects are mostly P9.
  **A fix pass is not evidence; the claim it writes down is a new thing to verify.**
- **The single fix pass comes next, LAST and grouped by shape.** It covers the June blank, Track A and
  Track B. ⚠ **Live confirmations that need Cheat Engine wait for the maintainer's go-ahead** (another
  session was using CE throughout Track B):
  - `[A3-ST1-SUPER-DRAIN]`, `[A3-B30-STALE-FLAG]`;
  - the USMAP asset-parse step;
  - the UNDECIDED `IsEditing` latch;
  - each row's written experiment.

### 🔧 FIX PASS `[FIXPASS-2026-09-10]` — one commit per row, HIGH → MED → LOW; live checks DEFERRED to the end

**The maintainer's direction, 2026-09-10:**
- Fix one row at a time, HIGH first.
- **Verify everything live together at the END.**
- Every fixed row adds its live check to the backlog below, and nothing here is closed until its
  check passes on a running game.

⚠ **Before the live round:**
- A full `build.ps1`, then `-Mode Publish -NoBumpBuildNumber` (AOT), with size and SHA checked.
  Per-row work tests through `dotnet test --project ui/UE5DumpUI.Tests/...` only, so `dist\` stays
  AOT.
- ONE `dev-log.md` entry for the pass.
- Any step that needs Cheat Engine is announced to the maintainer first.

#### Review 6 (2026-09-12) — the fix pass adversarially reviewed

A read-only 14-agent review of `76f93b94..HEAD` (24 commits, 126 files, +6844 / −631): six area
finders, then one skeptic per top finding, each defaulting to REFUTED. **11 raw findings, 8 verified,
4 confirmed** (3 distinct defects), 4 refuted, and 3 lower-ranked LOWs reported unverified and then
checked by hand. Nothing in the review built or ran anything.

> 📦 **Archived 2026-11-20:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A2-SENTINEL-OVERREAD]`, `[A2-TOPTIONAL-REFINE]`. Grep the tag; tags resolve across files.

##### ✅ `[A1-VERDICT-STALEMB]` MED — `getOffsetsVerdict` drops the AA19 stale-mailbox latch (found 2026-09-12 by review 6; FIXED IN SOURCE 2026-09-12)

`scripts/ue5_invoke_helper.lua`'s new wrapper (`[W5-OFFSETS-MAILBOX]`, batch L45) clears
`_ue5_invoke_busy` unconditionally after a timeout and never sets `_ue5_invoke_stale_mb`. The next
`invokeUFunction` therefore passes its entry guard and writes className / funcName / params into a
mailbox the DLL still owns — the exact overwrite audit #5 AA19 exists to prevent, and which
`invokeUFunction` itself latches against.
- ⚠ **Two corrections from the verifier, both worth keeping:** the wrapper clears `status` BEFORE
  waiting, so at the deadline `waitDone` reads STATUS_IDLE and reports *"the DLL never picked this up
  (stale g_invokeMailbox address?)"* — a guessed diagnosis at the moment the DLL is actively using the
  mailbox. And the consequence of the overwrite is not always "reported OK": the completing handler
  publishes DONE + cmd=IDLE, so the next invoke can be dropped entirely while its caller reads the
  OTHER command's result.
- **`dbgCamMailbox` has the identical pre-AA19 shape** and predates this fix pass, so the fix belongs
  to both wrappers rather than to the new one alone.
- ⬜ **Also recorded (LOW, same wrapper):** against an *uninitialised* pre-contract-5 DLL the mailbox
  answers `-10` ("DLL not initialized"), not `-1`, so reporting `dll-too-old` is the wrong diagnosis.
- ✅ **Safe fix:** mirror `invokeUFunction` — latch `_ue5_invoke_stale_mb` on a timeout, release
  `_ue5_invoke_busy` only when the mailbox is ours again, re-test the latch on entry, and tell `-10`
  apart from `-1`.
- ✅ **FIXED IN SOURCE 2026-09-12** (batch L48), taken as a fix to the SHAPE: one shared
  `simpleMailboxCall` carries the entry re-test, the latch and the latch-aware release, and **both**
  small wrappers go through it — the new verdict one and `dbgCamMailbox`, which had the same
  pre-AA19 shape and predates the fix pass. It also clears `errorMsg` (AA18) and writes `cmd` LAST,
  so no wrapper can get that order wrong.
  - `-10` is now `dll-not-initialised`, distinct from `-1` `dll-too-old`: on a pre-contract-5 DLL the
    command is not init-exempt, so `-10` is what arrives first, and telling the user to update a
    current DLL is the wrong instruction.
  - **Red first:** the CE helper is Lua, so InvokeScriptTests pins the shape — the shared helper, both
    call sites, the latch, the latch-aware release and the `-10` branch.
  - ⬜ **Left as it was:** `invokeUFunction` keeps its own inline copy of the guard. It also frees
    string buffers and carries its own refusal text, so folding it in was out of scope for a LOW-risk
    repair; the duplication is recorded rather than hidden.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A1-REVIEW6-PINS]`. Grep the tag; tags resolve across files.

#### ⛔ REFUTED — do not re-raise (review 6)

- **`[W1-GROUP-DENYLIST]` "the note reports the denylist's SIZE, not how many classes it hid"**. The
  code reads as filed, but in this app's vocabulary a denylisted class IS a hidden class: the noise
  picker's column is `Hide`, `en.axaml` labels the persisted list *"Active denylist for this game"* and
  *"Hidden classes (Pivot only)"*, and `ClassPivotViewModel.HasHiddenClasses` is the same Count-based
  meaning, shipped earlier. The operative half of the note is *"switch to Diff mode to see or clear
  it"*, and that block is `IsVisible="{Binding !IsGroupMode}"`.
- **`[W3-DIP-PIXELS]` "`_scale` is a snapshot, so a cross-DPI drag discards the position again"**. The
  staleness is real and the fix is incomplete on that path, but it is **not a regression**: with a
  stale scale of 1.0 the guard computes exactly the pre-commit expression, so no state is discarded
  that was not already discarded. `_screens` has identical cadence from the same two call sites.
- **`[A1-SLOTSYM-FAILED]` "the test pins substring ORDER, not the ownership gate"**. The shipped
  behaviour is correct and was walked through end to end. ✅ **Done 2026-12-29:** `scripts/tests/slot_symbol_owner_test.lua`
  runs the emitted blocks and fails on both mutants. As found, the **test-strength half stands as a
  lead**: the refuter agrees the two named mutants (`if false then`, `_mine = (_hs ~= nil)`) would
  leave the pin green, because both keep the pinned substrings in order.
- **`[A4-AB4-BETWEEN]` "the pin counts call sites, so a mis-wired bound stays green"**. All four
  Fern.cpp sites pass two distinct sets in lo-then-hi order today, and the count of 4 is complete —
  the other five `ScanType::Between` mentions are the vector and single-value branches, which build no
  `NumericTargetSet`.

#### Ledger

> 📦 **Archived 2026-09-26:** 74 of the 103 rows moved byte-identical to
> [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md): each one's fix shipped and every
> backlog row carrying its tag passed live. The 29 below are the rows whose live check is still owed
> or that carry an unfiled item. Row numbers are unchanged; grep the tag to find a moved row.

> 📦 **Archived 2026-10-28:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[W1-DT-TRUNC] + [P5-PIVOT-FETCHCAP]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-11-20:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[W2-TPREL-MAP] ledger #40`, `[A4-STEALTH-PRIME] ledger #72`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 14 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): A3-FIRE-STRUCT-BOOLMASK (ledger 13), A2-STRUCT-PREVIEW-BOOLMASK (ledger 14), A2-UFUNC-TAIL-4X (ledger 17), A3-CEFORM-4X-STALESLAB (ledger 18), P3-SNAPNUM-ENUM (ledger 25), W2-GROUPMATCH-ENUM (ledger 26), W2-GRAVDIR-VERDICT (ledger 38), A3-B30-STALE-FLAG (ledger 48), P1-UPROP-DELEGATE (ledger 60), W5-INSTEXPORT-TRUNC (ledger 77), W1-PIPEBUSY-LOG (ledger 78), W1-PARTIAL-MARK (ledger 80) and 2 more. Grep the tag; tags resolve across files.

| # | row | sev | commit | offline evidence |
|---|---|---|---|---|
| 8 | `[A3-PTR-NAV-REPAINT]` | LOW | `git log --grep A3-PTR-NAV-REPAINT` (the bundle's follow-up; it belonged in 5's commit) | red → green |
| 12 | `[A3-BOOL-NATIVE-NOWRITE]` | MED | `git log --grep A3-BOOL-NATIVE-NOWRITE` | `LiveWalkerBoolWriteTests` 5/6 red → green (the read-modify-write control green both ways) + the `PlanBoolWrite` theory; `DumpServiceTests` `bool_native` parse red → green; `dll_helpers_test` `ClassifyBoolLayout`. DLL + 4 proxies + both C++ test exes built via `build_dll.py`, exit 0; UI 4892/4892; gates 21/21. **Review follow-up:** 10 survived / 1 refuted. The HIGH was that native is SetBoolSize's {1,0,01,FF}, not {1,0,FF,FF}, so no real bool classified native. It is fixed; helpers + `dll_core_test` BOOLLAYOUT / BOOLNATIVE were red first (2 + 3). The read side and the masked read-back / map / set pins also landed. 4/4 DLL + 6/6 UI mutants killed; UI 4952/4952 |
| 39 | `[W2-MS-PROMISE]` | LOW | same commit as row 38 (batch B21) | Move Speed without a pawn red first, plus the Hemmung twin (both time lanes, red first). The clause is deleted, not made true |
| 42 | `[W5-CEXML-FSTRING]` | MED | `git log --grep W5-CEXML-FSTRING` (batch B23) | 7 tests red first (the 3-row array theory, map key + value, flatten key, struct member, FText array, fabricated tail); the TSet control green both ways. 10/10 mutants killed; UI 5077/5077. The walk's own TArray elements came with `[W5-STRARRAY-ELEMENTS]` (row 43, B23b); the review of 110cbb4e corrected "inert" |
| 45 | `[W3-XREF-CAP]` | MED | `git log --grep W3-XREF-CAP` (batch B25) | dll_core_test (the merge helper, and FindPropertyXrefs over the fake pool) and the UI (cell, clause, dialog status, batch loops, the parse) red first against inert stubs. 11/11 mutants killed; dll_core_test 214/214; UI 5112/5112. Five UI sites, not four |
| 47 | `[W4-STRIDE-TENTATIVE]` | MED | `git log --grep W4-STRIDE-TENTATIVE` (batch B27) | dll_core_test (re-inits over throwaway arrays: detected, tentative, undetected, forced, and the reset at entry) and the UI (parse, badge, dump stamp) red first against inert accessors. 12/12 mutants killed; dll_core_test 237/237; UI 5129/5129. Its own field, not a fourth layout mode |
| 53 | `[A4-USMAP-CONTAINER-ENUM]` | MED | `git log --grep A4-USMAP-CONTAINER-ENUM` (batch B32) | dll_core_test (a fake Array / Set / Map whose inners carry a UEnum), the byte-exact USMAP shapes and the parse, red first. 6/6 mutants killed; dll_core_test 243/243; UI 5148/5148 |
| 84 | `[W2-BETWEEN-PREVIEW]` | LOW | `git log --grep W2-BETWEEN-PREVIEW` (batch L28) | RoundModePreviewTests, red first: `1,2,3~4,5,6`, `1,000~2,000`, `(5)~10` and `5-~10` preview nothing in every scope, because the DLL refuses each of them. Control: SPC's absolute window keeps `NumberStyles.Any`, because `SpcQueryViewModel` Lo()/Hi() parse it that way. The kit's first draft assumed SPC used `SnapshotStore.TryParseValue`, which is the snapshot GROUP matcher's parse, and a read of the real call site refuted that. Whether SPC itself should accept `(5)` is a separate question, not filed. 4/4 mutants killed; dll_core_test 320/320, dll_helpers_test 2721/2721; UI 5256/5256 |
| 92 | `[A2-CABI-TELEPORT-PARENTREL]` | LOW | `git log --grep A2-CABI-TELEPORT-PARENTREL` (batch L44) | InvokeScriptTests source pin, red first: three `...Ex` exports carry `int32_t* outParentRelative` from `GetPose`'s flag and `m.ParentRelative`; the original signatures are unchanged. 3/3 mutants killed; dll_core_test 320/320, dll_helpers_test 2721/2721; UI 5277/5277. The export count is 60 → 63. Residual: BugItGo ignores the stored flag |
| 93 | `[W4-HEXSORT]` | LOW | `git log --grep W4-HEXSORT` (batch L32) | DataGridSortWiringTests adds a fourth rule, red first: every address-like sortable column must have `DataGridSortComparers.Hex` wired, even when its Binding roots it. Two `HexValue` exemptions carry reasons, with a stale-exemption check. DataGridSortComparersTests pins the five new `ulong` accessors. 5/5 mutants killed; dll_core_test 320/320, dll_helpers_test 2721/2721; UI 5279/5279. The pin found a tenth column outside the cluster (Class / Struct's field Address), fixed here too |
| 99 | `[W5-OFFSETS-MAILBOX]` | LOW | `git log --grep W5-OFFSETS-MAILBOX` (batch L45) | Red first: dll_helpers_test pins `CMD_OFFSETS_VERDICT` = 16, the contract range 5 / 1, the new init exemption and the exemption COUNT (the test enumerates the whole command space on purpose). An InvokeScriptTests source pin covers Mimic.cpp's case + handler and the Lua wrapper, which no test target compiles. 4/4 mutants killed; dll_helpers_test 2748/2748, dll_core_test 327/327; UI 5296/5296. Contract 4 → 5, MIN stays 1: additive, so every saved `.CT` stays valid |
| 102 | `[A1-VERDICT-STALEMB]` | MED | `git log --grep A1-VERDICT-STALEMB` (batch L48) | Review 6's second MED. One shared `simpleMailboxCall` for both small wrappers, carrying the AA19 latch; `-10` told apart from `-1`. Red first: InvokeScriptTests pins the helper, both call sites, the latch, the latch-aware release and the `dll-not-initialised` branch (the CE helper is Lua, so no test can run it). 4/4 mutants killed; dll_core_test 332/332, dll_helpers_test 2752/2752; UI 5297/5297 |

#### Live-check backlog — run at the end of the pass

⭐ **LOW rows (L40-L90): the session order, per-row status and per-row recipes are in [fixpass-low-live-plan.md](fixpass-low-live-plan.md)** (read-only survey, 2026-09-22). ⛔ After each verified row, update BOTH that file's status column and the row's record below, in ONE commit, then push. A row the survey found unreachable here gets a DumperTest / DumperTest56 / DumperTest58 change first, where one would make it reachable (that file's *Fixture changes*).

⚠ **The “CE: announce first” / “announce it first” prefixes below are STALE.** The maintainer cleared Cheat Engine for standing use on 2026-09-16 (*「除非我另外提示，否則CE接下來皆可使用」*), so read them as a LABEL meaning “this row needs CE”, not as a gate to stop at. The rules that travel with CE are unchanged: **one injected game at a time, and kill the game / CE / UI the moment a row is done.**

> 📦 **Archived 2026-09-26:** 68 of the 90 rows moved byte-identical to
> [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md): each one's own record says PASS or
> ROW CLOSED and nothing in it is still owed. The 22 below still say otherwise (a `⬜` step, a
> clause not run, an unfiled observation). [fixpass-low-live-plan.md](fixpass-low-live-plan.md) still
> names every L-number; a moved row is found by its tag.

> 📦 **Archived 2026-10-28:** 1 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): L61 [W1-DT-TRUNC] [P5-PIVOT-FETCHCAP]. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-11-20:** 2 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): L26 [W2-TPREL-MAP], L58 [A4-STEALTH-PRIME]. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 4 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): L46, L63, L66, L75. Grep the tag; tags resolve across files.

| # | row | the check | needs |
|---|---|---|---|
| L9 | `[A3-BOOL-NATIVE-NOWRITE]` `[A3-FIRE-STRUCT-BOOLMASK]` `[A2-STRUCT-PREVIEW-BOOLMASK]` | On DumperTest, with the NEW DLL:
1. **Native bool:** edit a Blueprint bool in Live Walker. It flips in the game, the row reads the new value, and the status says "Written".
2. **Packed bitfield:** edit a `uint8 b:1` bool. Only its bit changes; read the sibling bools back in CE or via a Refresh.
3. **Unresolved:** a bool whose mask shows as 0 must be REFUSED with the reason.
4. **Preview and invoke:** a struct holding two packed bools (e.g. `FHitResult`, or a DumperTest struct) previews each bit separately. FIRE with both ticked sets both bits. Copy AA Script run in CE sets both bits too.
5. **Read-back:** a field the game recomputes each tick reports the read-back mismatch, not "Written". ✅ **CLOSED — steps 1, 2, 4a on 2026-09-12; steps 4b, 4c and 5 on 2026-09-16 (at the end of this row). Step 3 is NOT PRODUCIBLE on a stock 5.4 host and is carried forward, not claimed.** DumperTest **Shipping** (pid 42732, 24,497 objects, UE504) + the AOT UI. ⭐⭐ **FIRST, THE BUILD IDENTITY — and `assert_build()` CANNOT establish it here.** `dist\build_number.txt` holds **3546** dated **Sep 10**, while the three fixes landed **2026-09-11** (`68a404d6`, `d5e9148d`) and every build since used `-NoBumpBuildNumber` — so a DLL with no bool fix at all passes that gate cleanly. The `init` command settles it instead: `build_git 943975f3`, `build_time 2026-09-11T23:56:03`, and **`git merge-base --is-ancestor` confirms BOTH fix commits are ancestors of `943975f3`**. Second, independent identity witness: `bPlainBool`'s wire row carries **`bool_native: true`** — an additive key **no pre-fix DLL emits at all**. **STEP 1 — native bool. ✅** `bPlainBool` (off 1633, seeded `true`/`01`; `true → false` is the discriminating direction) edited in Live Walker. Status `Written: bPlainBool = false`, the row re-reads `false`, and ⭐ **the byte at `0x208254AE681` reads `00`** on an independent pipe client. ⚠ **The status string is NOT the evidence** — a pre-fix build prints exactly `Written: bPlainBool = false` too; that IS the defect. The byte is. Note the fix writes `0x00` / `0x01`, **not `0xFF`**, which the ledger names as unsafe (C++ that XORs a bool reads `0xFF` as still true). Two controls: the packed byte next door (`bFlagA/B/C` at `0x208254AE680`) stayed **`05`**, so the whole-byte native write did not spill; and the **CDO** kept `true`/`01`. ⚠ **Stated plainly: "it flips in the game" was NOT shown.** Nothing reads `bPlainBool` after the constructor (`DumperTestActor.cpp:204` is its only writer and there is no consumer), so this step demonstrates persistence and re-read, not a gameplay effect. **STEP 2 — packed bitfield. ✅ but recorded as a REGRESSION CONTROL, not evidence.** `bFlagB` `false → true`: byte **`05` → `07`**, `bFlagA (bit 0)` and `bFlagC (bit 2)` unchanged, status `Written: bFlagB = true`. ⚠⭐ **This is byte-identical on the pre-fix build** — `git show 68a404d6^` shows the old edit path was already `ReadMemAsync → ApplyBoolMask → WriteMemAsync`, the same masked read-modify-write as the fixed `MaskedBit` arm, and the ledger says as much (*"the read-modify-write control, which was green before and after"*). It guards only against the NEW native path mis-firing on a packed bool. **STEP 3 — unresolved mask. ⛔ NOT PRODUCIBLE on this fixture, measured.** `ClassifyBoolLayout` returns Unresolved only for `fieldSize != 1` or a mask that is neither the native `0xFF` shape nor a single bit; the documented mask-0 host was DQ XI S's shifted layout. Checked here rather than assumed: across the live `PlayerController`'s **48** BoolProperty rows the DLL classified **2 native, 46 single-bit, 0 unresolved**, and `bShowMouseCursor` — declared `uint32 b:1`, i.e. the FieldSize-4 shape one would expect to fail — comes back as an ordinary **`bit 0, mask 0x01`** with `bool_bit`/`bool_mask` keys. So a refusal cannot be produced on a stock UE 5.4 host, and **a refusal appearing here would be a probe regression, not a pass**. Carried forward to a shifted-layout host; `UnresolvedMask_IsRefused_NothingIsWritten` covers it as a unit. **STEP 4a — the struct PREVIEW. ✅** ⚠ **The drilled rows are NOT the witness:** drilling re-walks the struct as an INSTANCE, so its rows come from the live field walk, which applied the mask before the fix too. The fix lives in `PreviewScalarValue(…, boolMask)` (`mask != 0 ? (p[0] & mask) != 0 : p[0] != 0`), reached only for the **PARENT** row's preview string. Measured on `ReplicatedMovement` (off 208, `FRepMovement`): `bSimulatedPhysicSleep` (bit 0, mask 0x01) and `bRepPhysics` (bit 1, mask 0x02) **do share offset 96**. ⭐ **The byte had to be ARMED first** — its default is `00`, which previews `false, false` on BOTH builds. With exactly one bit set (byte → `02`) the parent preview reads **`{bSimulatedPhysicSleep=false, bRepPhysics=true, …}`**; a pre-fix build reads the whole byte for each and shows **both true**. Restored to `00`, both false again. ⚠ The preview was read **from the wire**, not from the grid: the Value column is a fixed 200px with **no ellipsis**, so a longer preview is cut with nothing on screen saying so (`[V8PREVIEWCLIP-2026-08-23]`). ✅ **4b, 4c AND 5 CLOSED 2026-09-16 — the row is now COMPLETE except step 3, which stays not-producible on a stock 5.4 host (above).** DumperTest **Shipping pid 34428**, DLL injected by `tools/verify/inject.py`, the AOT UI *Connected — UE504 (24508 objects)*, CE attached for 4c's run. ⭐⭐ **BUILD IDENTITY, again established the hard way** (`assert_build()` still cannot): `init` reports `build_number 3546`, **`build_git 6203d23c-dirty`**, `build_time 2026-09-16T05:44:33`, and `git merge-base --is-ancestor` confirms **both** `68a404d6` and `d5e9148d` are ancestors of `6203d23c`. The `-dirty` is C#-side and datable: the last C++ commit was `88632f29` (12:41), the build ran 13:44, and the only uncommitted work at that moment was the ProxyDeploy change committed at 13:49 as `e82d0cf0`. Second witness, as before: `bPlainBool`'s wire row carries **`bool_native: true`**. ⭐ **THIRD witness, new this round and the one 4b/4c actually depend on:** the `struct_fields` of `D4_OnActorHitProbe`'s `Hit` param carry **`bool_mask`** (1 and 2) — an additive key whose ABSENCE is what makes a pre-fix build do the whole-byte write (`DumpService.cs:1687-1688`, *"additive; absent = 0 (whole-byte write)"*). **THE HOST, measured over the pipe rather than read out of an engine header:** `D4_OnActorHitProbe(AActor*, AActor*, FVector, const FHitResult&)`, ParmsSize **288**; `Hit` is a `StructProperty` at param offset **40**, size 248; `bBlockingHit` is at struct offset **173** with `bool_mask 1` and `bStartPenetrating` at struct offset **173** with `bool_mask 2` — **the same byte**, so the absolute params offset under test is 40 + 173 = **213**. ⭐ **The function is DELIBERATELY EMPTY** (`DumperTestActor.cpp:273-276`: *"its only job is to exist so `OnActorHit` is a bound sparse delegate… must never DO anything"*), so nothing in the game can perturb the buffer and the observable is purely what the WRITER wrote — an unusually clean host for this. **STEP 4b — FIRE. ✅ IN BOTH DIRECTIONS.** Driven from Live Walker → the function row's **PIPE** button (the shipped route; `str.Tip.LiveWalker.FuncPipeInvoke`). **(i)** `bBlockingHit=true, bStartPenetrating=false` → byte 213 = **`01`**, and the dialog decoded `bBlockingHit=true, bStartPenetrating=false`. Pre-fix would be `00`. **(ii)** `bBlockingHit=true, bStartPenetrating=true` → byte 213 = **`03`**. Pre-fix would be `01`. ⭐ **(ii) is the stronger direction and the reason it was added:** a pre-fix build produces `01` there, which decodes as a perfectly plausible *true, false* — a reader checking only that "the first bool took" would pass a broken build. Only the masked read-modify-write can produce `03`. ⚠ **The dialog's own `raw:` line CANNOT carry this evidence** — it truncates at 64 hex chars (`InvokeParamDialog.cs:762-764`) and byte 213 sits at hex offset 426; the full 288-byte `result_hex` was read out of `ui-pipe-0.log` instead. Controls: bytes **212** (`ElementIndex`) and **214** read `00` in both runs, so the masked write did not spill into the neighbours. The fix under test is `ParamBufferBuilder.WriteStructParam`'s `IsSingleBitMask` branch (`ParamBufferBuilder.cs:214-218`); without it the second sub-field's `false` reaches `WriteParam` and zeroes the whole byte. **STEP 4c — Copy AA Script. ✅ BOTH HALVES.** *Clipboard half, no CE:* the emitted text carries `{ name='Hit.bBlockingHit', type='bool', offset=213, mask=0x01, value=1 }` and `{ name='Hit.bStartPenetrating', type='bool', offset=213, mask=0x02, value=1 }` — same offset, two masks. Emitter: `BakedScriptGenerator.cs:225-226`, `$"mask=0x{v.BoolFieldMask:X2}, "`, gated on `helperType == "bool" && IsSingleBitMask`. ⭐ **`git show 68a404d6^:…/BakedScriptGenerator.cs | grep mask` returns NOTHING** — the pre-fix emitter had no mask token at all, so the Lua (`ue5_invoke_helper.lua:303-307`) fell to the whole-byte write. Built-in control inside the same text: `{ name='Hit.ElementIndex', type='byte', offset=212, value=0 }` — a byte-sized NON-bool neighbour carries no mask, so the token is not simply stamped on everything. *CE half:* the helper was exported via **Tools → Export CE Helper Lua File…** and is **sha256-identical** to `scripts/ue5_invoke_helper.lua` (`91125c657d5ce3666b4d…`), embedded as a table file, the script pasted into CE's address list with Ctrl+V (the route the UI's own status line names), and the record ticked → `[Invoke] OK: DumperTestActor::D4_OnActorHitProbe (void return)` with `params[213] = 03` at `g_invokeMailbox + 0x328` — **the value predicted from the script text before CE ran it**. ⚠⭐ **An ambiguity that had to be killed, not argued away:** the UI's FIRE (ii) had ALSO left `03`, so the value alone could not prove the CE script wrote it. The byte was zeroed from CE Lua (`params[213] now = 00`), the record re-ticked, and it came back **`03`**. Controls: `params[208..218] = 00 00 00 00 00 03 00 00 00 00 00`. ℹ The second copy is ~2× the first because *Verify return value* was ticked, which makes the emitter add the `[Invoke] Before/After` params dump and a contract check BEFORE the first mailbox write. ⛔ **Do NOT reach for that dump as the observable on a re-run — it cannot carry this byte.** `ComputeDumpLength` (`BakedScriptGenerator.cs:68-84`) starts at `DefaultDumpBytes = 32` (`:44`) and only grows to reach a RETURN slot; `D4_OnActorHitProbe` returns **void**, so the dump stays **32 bytes** and byte 213 is outside it. Observed exactly that: both dumps read all-zero. The mailbox read above is the observable; the tick-box is useful only because `AppendCleanupAndClose(sb, keepEngineOpen: verifyReturn)` then suppresses the Lua Engine auto-close. ⚠ **And the clipboard half only exists while CE is CLOSED.** `OnCopyBakedScriptClicked` PREFERS AOBMaker (`InvokeParamDialog.cs:893-899`) and pushes straight into CE's address list when it is available, in which case nothing reaches the clipboard and this row's *"readable without CE"* claim silently evaporates. The witness that the clipboard branch actually ran is the status line's own opening literal, **`AOBMaker not connected.`**, which is what it read here — CE was launched only afterwards, for the run half. ℹ The record unticks ITSELF ~100 ms after a successful run (`BakedScriptGenerator.cs:433-438`), so `Active == false` a second later is the expected SUCCESS state, not a refusal to tick. **STEP 5 — read-back mismatch. ✅ BOTH ARMS.** ⭐⭐ **First, the finding that decides the whole step: THE READ-BACK IS BOOL-ONLY.** The verify branch lives inside `if (field.TypeName == "BoolProperty")` (`LiveWalkerViewModel.cs:5711`, read-back at `:5749`); the scalar/enum `else` writes and never reads back. So the fixture's ticking FLOAT (`F32_Ticking`), the obvious "field the game recomputes each tick", **can only ever print "Written"** — a run that picked it would have measured nothing and looked like a failure of the fix. ⛔ **And the fixture has NO tick-written bool:** `ADumperTestActor::Tick` (`DumperTestActor.cpp:473`) writes `FrameCount`, `FrameCountReflected` and, only when armed, `ContestWrites` plus the PLAYER PAWN's `bCanBeDamaged` — every one an int32 except that pawn bool, which moves at the frame rate (~15 Hz) against a write→read-back gap of about one pipe round trip. An in-game contender is therefore structurally ~2 orders of magnitude too slow, which is WHY this row demanded a deterministic contender rather than suggesting one. ⭐ **The contender is OUT-OF-PROCESS (`WriteProcessMemory`), costing ZERO pipe slots.** `Fern.h:51` `kMaxPipeInstances = 3`, the UI holds 2, and `docs/handover.md` §4 rule 4 forbids a third pipe client while the UI is connected — so the row's own suggestion (*"a third-slot pipe client"*) is the one thing that must NOT be done. Same trick as `tg1_clearall_result_gate.py`. **Rate MEASURED, never quoted:** 203,427 writes in 35.00 s (**5,812/s**), 258,421 in 45.00 s (**5,743/s**), and **342,501 in 60.00 s (5,708/s)** during the armed edit itself. Host: `bPlainBool`, offset `0x661`, address **`0x191703EA061`** (base `0x191703E9A00` + 1633), read off the grid's own Address column rather than computed and trusted. **ARMED →** *"⚠ Wrote bPlainBool = false, but the game now reads true (byte 0x01) — it may be recomputing this field."*, byte-for-byte the template at `LiveWalkerViewModel.cs:5756-5757`. **DISARMED →** *"Written: bPlainBool = false"*, and the byte really became `00`. ⭐⭐ **THE PRE-FIX FACT, which is the real discriminator and is stronger than the byte:** at `68a404d6^` the editor had **NO READ-BACK AT ALL** — `git show 68a404d6^:…/LiveWalkerViewModel.cs` matches `nowReads` / `readBackMismatch` / `read back` **zero** times, and `:5627` is an **unconditional** `StatusText = $"Written: {field.Name} = {newValue}";`. So a pre-fix build prints `Written:` for every bool edit that did not throw, and the warning observed here is **unreachable on it by construction** — not by winning a race. `68a404d6` is the commit that added it (51 lines in that file). ⚠ **CORRECTED 2026-09-16 by the adversarial review of this run: there were TWO armed runs, not one.** An earlier draft reported a single armed edit because I read the TOP status bar instead of Live Walker's own status line and concluded the first armed edit had not committed. It had. `ui-view-0.log` carries all three edits, and every one falls cleanly inside or outside a contender window whose start is derived from that run's own end time minus its own measured duration: **15:32:30.568 WARN** (inside `bzd2tcj26` 15:31:58–15:32:43, ARMED) · **15:33:06.927 clean** (between windows, 15:32:43–15:33:45, DISARMED) · **15:34:51.396 WARN** (inside `bvz7oesgq` 15:34:45–15:35:45, ARMED). **2 armed → 2 mismatches; 1 disarmed → 1 clean**, with no mismatch outside an armed window. ⭐ **The review proposed the opposite reading and it was checked rather than waved away:** from the log timestamps alone it argued `bPlainBool` mismatches non-deterministically with nothing armed, which would have voided the attribution. It did not have the contender schedule; against that schedule the claim does not survive. Recorded so the next reader does not re-open it. ⭐ **The same-byte control, which the log gives for free:** the WARN line is `EDIT bPlainBool @ 0x191703EA061: wrote 0x00, read back 0x01` (`LiveWalkerViewModel.cs:5757` prints `writeAddr` verbatim) — **byte-identical to the contender's target address**, so "the contender and the UI wrote the same byte" is measured, not assumed. A contender parked on the wrong byte would otherwise read as a clean pass. ⭐ **The arms are a true A/B:** same starting state (`true` / `01`), same target (`false`), same keystrokes (double-click the Value cell, type `f` for the ComboBox's prefix match, Enter); the ONLY difference is whether the contender was running. ⚠ **Two honest notes.** (1) `pipe_client.py` WAS run while the UI was connected for the layout queries above, which `docs/handover.md` §4 rule 4 forbids; slot 3 happened to be free and nothing broke, but it was against a recorded rule — the step-5 contender was deliberately built out-of-process so the violation was not repeated where it would have mattered. (2) The read-back at `:5749` runs BEFORE `RefreshAsync()` at `:5779`, so the status line and the grid row are two different samples of the same byte; under a live contender they can disagree, and that is expected rather than a fault. ℹ **No machine state left:** the contender's last write put `bPlainBool` back to `01`, which is the fixture constructor's own value. | DumperTest + UI; **CE for the Copy AA Script and bit read-back steps** — go-ahead given 2026-09-12 |
| L11 | `[A2-UFUNC-TAIL-4X]` `[A3-CEFORM-4X-STALESLAB]` | On a **4.11-4.17** title (NEKOPALIVE 4.11 or Extinction 4.15, per `test-games.md`), with the NEW DLL:
1. **ParmsSize:** list a class's functions. A UFunction with params reports a `parms_size` of at least its last param's offset + size, not a small number equal to its param count, and `num_parms` matches the param list.
2. **Invoke:** FIRE a function that has an out-param or a return value. It completes, and the game survives several repeats; the old buffer was undersized inside the game.
3. **Param types:** in UProperty mode, the invoke dialog shows each Object param's class and each Struct param's struct name.
4. **CE form:** use Copy CE Invoke Script on a function with an out FString. The script's zero-fill loop covers the whole param span. Run it twice after a Freeze rescan: no crash. ✅ **ALL FOUR STEPS PASSED 2026-09-16 — the first row in this pass closed on a COMMERCIAL UE4 title.** **NEKOPALIVE**, `…\NEKOPALIVE\Package\Nekopara\Binaries\Win64\Nekopara.exe`, pid 20820, DLL build 3546 + the AOT UI + CE. ⭐ **THE ERA IS PROVEN FROM INSIDE THE RUNNING PROCESS, not from a file on disk.** The packaged `Engine/Build/Build.version` says `MajorVersion 4, MinorVersion 11` — but that is a JSON file anyone could edit, so it is the hint, not the evidence. The DLL's own detection reported **`ue_version = 411`** with 25,750 objects and both globals resolved, the UI header read **`Connected — UE411 (25750 objects)`**, and a third, independent witness fell out of the walk: `FVector` params measure **12 bytes** and `FVector2D` **8** (`ProjectWorldLocationToScreen`), i.e. float32 — UE5's doubles would be 24 and 16. **STEP 1 — ParmsSize. ✅ And the discriminator is a NUMBER that cannot coincide.** Over `PlayerController`'s **126** functions: `GetHitResultUnderFingerForObjects` reports **`num_parms = 5`, `parms_size = 169`**; `GetHitResultUnderCursorForObjects` **4 / 161**; `GetHitResultUnderCursorByChannel` **4 / 145**. Pre-fix each of those `parms_size` values would have been the PARAM COUNT — 5, 4, 4 — because `NumParms`/`ParmsSize`/`ReturnValueOffset` were read at a flat `+4/+6/+8` behind `FunctionFlags` while 4.11-4.17 puts a `uint16 RepOffset` first, so what came back as ParmsSize was really NumParms (`9abc03c8`; the shift is `DynOff::FunctionTailShiftFor`, **2** on this era). ⭐ **The pre-fix number is derivable to the BYTE, so it needs no appeal to the commit message.** `vendor/RE-UE4SS/…/MemberVariableLayout_4_11_Template.ini` reads `FunctionFlags = 0x88`, `RepOffset = 0x8C` (uint16), then a `uint8 … Padding: 0x1`, then `NumParms = 0x8E`, `ParmsSize = 0x90`. So the flat `+4/+6/+8` put `parms_size` on the u16 at **`0x8E`** — `NumParms` in the low byte and that 1-byte pad in the high byte, which is zero on a zero-initialised UObject. **That is why pre-fix `parms_size` came out EXACTLY equal to the param count**, rather than merely small. **The row's "at least its last param's offset + size" was checked exhaustively, not on one example: across every function on the class that has params, the count with `parms_size < max(offset+size)` is ZERO.** ⚠⭐ **A trap that would read as a failure, and the control that dissolves it:** **16** of those functions DO have `parms_size == num_parms`, which is the pre-fix SHAPE. Every one of them was inspected and every one is a coincidence of the only kind that can produce it — all params are 1 byte, so the byte span genuinely equals the count (`SetCinematicMode`: five bools at offsets 0-4, span 5, count 5; the other fifteen are single bools/bytes). **So `parms_size == num_parms` is not evidence of the defect on its own** — the discriminator has to be a function where the two CANNOT coincide, which is why the 169/161/145 hosts were chosen. ⬜ **A second, FREE readout this run did NOT take, recorded so a re-run does:** `ret_offset`. Post-fix it is the u16 at `0x92`; pre-fix the flat `+8` put it on `0x90`, i.e. **the REAL ParmsSize**. So a void UFunction should now report `ret_offset = 65535` and could not have done so pre-fix — a third independent witness from the same walk, at no extra cost. ⚠ Keep it as CORROBORATION only: nothing in this repo pins that UE writes `MAX_uint16` there; the only in-source evidence is `Mimic.cpp:696` treating `0xFFFF` as the no-return sentinel. ✅ **Taken 2026-11-20** `[LIVEPASS-2026-11-20]` (NEKOPALIVE, UE 4.11, 25,750 objects, DLL 3776 injected, pipe only, nothing fired): `walk_functions` on `/Script/Engine.PlayerController` returned 126 functions; all **105** void ones read `ret_offset` **65535**, and all **21** with a return value read `ret_offset < parms_size` (e.g. `WasInputKeyJustReleased` Bool at 24 of 25, `ProjectWorldLocationToScreen` at 20 of 21, `IsMoveInputIgnored` at 0 of 1). Corroboration, as said above. **STEP 2 — Invoke. ✅ With a PREDICTED payload, not just "no crash".** Host chosen for safety first: this is the user's installed game, so only READ-ONLY queries were fired and `ClientSetViewTarget` (a real side effect) was opened but never FIRED. `GetHitResultUnderCursorByChannel` — out `FHitResult` **136 bytes at offset 8** plus a bool return at 144 — was fired **10 times**: every one `ProcessEvent OK` / `result 0`, and each reply carried **145 bytes back**, not 4. The process was re-enumerated and the object count re-read after EVERY call, so "the game survived" is a positive reading rather than a silence. ⭐ **The sharpest single call is `GetViewportSize(out int32 SizeX, out int32 SizeY)`** — `num_parms 2`, `parms_size 8` — which came back **`SizeX = 1280, SizeY = 720`**, exactly the `-ResX/-ResY` given on the command line. Pre-fix the buffer would have been sized **2** bytes for an 8-byte write, and only 2 could have been read back: that value pair is unreachable on a pre-fix build. **STEP 3 — Param types in UProperty mode. ✅** 4.11 is pre-FField, so this title IS UProperty mode, and the reads under test are the ones `DynOff::UPropertySubclassStartFor` (0x28 on 4.11-4.17, `+0x2C` when unknown) governs. On the wire: `SetAudioListenerOverride`'s `AttachToComponent` carries **`obj_class: "SceneComponent"`**, its `Location` **`struct_type: "Vector"`** and `Rotation` **`"Rotator"`**; `ClientSetViewTarget`'s `A` is **`"Actor"`** and `TransitionParams` **`"ViewTargetTransitionParams"`**; `ClientPlaySoundAtLocation`'s `Sound` is **`"SoundBase"`**. In the invoke dialog itself, opened on `ClientSetViewTarget`: header **`PlayerController::ClientSetViewTarget (ParmsSize=24)`**, object param **`A  [UObject*: Actor, 8B, off=0]`**, struct param **`TransitionParams  [FViewTargetTransitionParams •, 16B, off=8]`** with its four sub-fields. ⚠⭐ **Getting there needed a detour, and it is a FILED DEFECT rather than a UI choice.** `Ubel::WalkFunctions` walks the `UField::Children` chain of the class it is given (`Ubel.cpp:1592`) and **never climbs `SuperStruct`** — that is **`[INVOKEINHERIT-2026-08-20]`** (`tools/verify/invoke_inherited_function.py`). So filtering the list for `ClientSetViewTarget` on the live `NekoparaPlayerController_C` returns nothing, because the function is declared on the parent. The route that works is the **CDO**: Instances → exact-match `PlayerController` → `Default__PlayerController` (`0x2317D461980`), whose class IS `PlayerController`. ⭐ **The converse is what step 2 silently depended on, so it is worth stating:** the BY-NAME invoke path is NOT limited that way — it searches *"own class + supers"* (`Mimic.cpp:608`'s own failure string). That is why firing `GetViewportSize` and `GetHitResultUnderCursorByChannel` — both declared on `PlayerController` — succeeded against the `NekoparaPlayerController_C` INSTANCE, while the LIST could not show them. The two paths differ, and a run that assumes they agree will mis-read one of them. **STEP 4 — CE form. ✅** Host: `KismetSystemLibrary::GetObjectName(Object, out FString)` — `num_parms 2`, `parms_size 24`, the out FString at **offset 8**. The UI's own function row prints **`2 (24B)`**; pre-fix it would read `2 (2B)`. **INV** pushed the script straight into CE, and its zero-fill line reads **`for i = 0, 23 do writeByte(PD + i, 0) end`** beside `local PARMS_SIZE = 24` — **24 bytes, the whole span**. Pre-fix that loop was bounded by the reported ParmsSize of **2**, leaving the out FString slot (8..23) as the stale slab the tag is named for. **Run twice:** ticked → FIRE (`INVOKED OK!`, `ReturnValue (FString@8) = None` for a null Object), unticked, re-ticked → FIRE again with a real object → **`ReturnValue (FString@8) = NekoparaPlayerController_C_0`**. The second run over the SAME mailbox slab returned a real heap string out of the slot the pre-fix build never zeroed, and the game was alive afterwards with the UI still reading 25,750 objects. ⚠ **Said precisely: the "Freeze rescan" of the row's wording was NOT performed** — the two runs were separated by an untick / re-tick, which reuses the slab but is not CE's rescan. ⚠ **A setup fact that cost most of the time and is not in any doc:** the **INV** command is `IsEnabled`-bound to AOBMaker, and the CE plugin ships ENABLED in CE's Plugins list yet had never loaded — no `CEPlugin.log`, and `\\.\pipe\AOBMakerCEBridge` absent. It came up on its own only after CE had been attached to the game and the Settings dialog had been opened and cancelled; the cause was not isolated. ℹ **AA(Baked) is NOT a substitute for step 4**: `BakedScriptGenerator` zero-fills from `parmsSize` alone (`Math.Min(Math.Max(parmsSize, 0), ParamsRegionBytes)`), while the fix under test is `InvokeScriptGenerator.ZeroFillSpan` = `max(ParmsSize, max(Offset+Size))`. ℹ **Nothing was left in the user's game:** every invoke was a read-only query, the one side-effecting function was opened and closed without firing, and the process was killed at the end. ℹ **Reconciled with `docs/test-games.md`'s existing NEKOPALIVE row, which predates this run (user-tested 2026-07-27):** that row records **29,799 objects** and *"Loads via the `version.dll` proxy"*. This run measured **25,750** and loaded by DIRECT injection (`tools/verify/inject.py`, `LoadLibraryW`). Neither is a contradiction — the object count depends on the scene, and the proxy is a supported route rather than the only one — but both are recorded so the next reader does not treat either number or either route as the title's fixed shape. | a 4.11-4.17 title + UI; **CE for step 4 — announce first** |
| L16 | `[P3-SNAPNUM-ENUM]` `[W2-GROUPMATCH-ENUM]` | On a game with an enum-backed state field (weapon type, quest stage):
1. **Capture:** take two FRESH snapshots under the NumericAll capture scope (one captured before B12 keeps NULL enum values, so the numeric predicates skip it). The diff grid shows the enum as a number, not raw hex, and SPC `Increased` / `Exact` find it.
2. **Group Match:** a Snapshot Group Match with the enum's value in one slot (NumericAll) plus a neighbouring int in another finds the object. Under NumericNoByte the enum slot finds nothing, exactly as the live Group Scan does. ✅ **BOTH STEPS PASSED 2026-09-12.** DumperTest **Shipping** (pid 42036, DLL `1.0.0.3546`) + the **AOT-trimmed** UI (`dist\UE5DumpUI.exe` 55.0 MB, sha256 `e278e02a`; the non-trimmed one is ~107 MB), UE504 / 24,497 objects. ⚠⚠ **The obvious gate is the WRONG gate, and this is the trap to remember:** the capture has a SECOND, persisted axis the database does not record — the **`Type` / `numeric_family`** ComboBox beside Scope. `snapshots`' columns are `id, label, captured_at, pe_hash, game_session_id, ue_version, object_count, field_count, scope, is_usable, partial_reason` — **no family, no game_only, no auto_skip_noise, no native_c** (measured). A capture with Scope=NumericAll and Type=*Floats only* would store `scope='NumericAll'` and hold **zero** enum rows, so a scope-only gate passes on a corpus that cannot exercise the fix, and BOTH the positive and its control then come back empty. So all five controls were **read off the panel and recorded before capturing**: Scope=**NumericAll**, Type=**All numeric**, Game objects only=**ON**, Auto detect Engine/System noise=**OFF**, Native-C (raw)=**OFF**, Per-game quota=**Unlimited**; and the PRIMARY gate is a row count: **1,719 `EnumProperty` rows in EACH capture, every one with a NON-NULL `numeric_value`** — which is `[P3-SNAPNUM-ENUM]`/B12 itself, since pre-B12 those are NULL. **Arming:** `Grade` was written **10** (`0x0A`) before capture A and **200** (`0xC8`) before capture B, on the **LIVE actor only** — the CDO was left at `Elite`/`02` as an in-run control. ⭐ **10 and 200 are chosen so BOTH cells are unambiguous:** a pre-fix renderer shows `0A` → `C8` and the fixed one `10` → `200`, so no cell is one character from its broken form (a `2` → `7` pair would have rested half the evidence on a leading zero). **Uniqueness gate:** exactly **one** row on a DumperTestActor holds 200 in capture B — `Grade / EnumProperty / off 1634`. ⭐ The `FixedArr[1] = 200` collision a review warned about (`DumperTestActor.cpp:208` seeds `(i+1)*100`) **does not materialise, and now as a MEASUREMENT rather than an inference**: `FixedArr` is captured as a single `IntProperty` holding **100**, i.e. `FixedArr[0]` only — the capture never expands `ArrayDim`. **STEP 1:** the diff (Old=`L16-A-grade10`, New=`L16-B-grade200`, both 715 objects / 16,896 fields / NumericAll) reports **8 changed · +0 added · −0 removed**, and the row reads **`DumperTestActor | Grade | Old 10 | New 200`** — decimal numbers, **not** `0A`/`C8`. The CDO's `Grade` is absent from the changed list. SPC then: with `Compare=Any` + `Field=Grade` the query returns **4** rows (CDO `Grade 2→2`, CDO `WideGrade 192→192`, live `Grade 10→200`, live `WideGrade 192→192`); switching to **`Increased`** narrows it to **exactly 1** — the live `Grade 10→200` — and an **`Exact` 200** value filter likewise returns **exactly 1**. ⭐ The 4-row `Any` result is what makes the 1-row answers evidence: three unchanged enum rows were available to be wrongly kept. (`Join` auto-selected **In-session**, both captures sharing session `1DD428159E9` — the `[W1-PIVOT-SESSION]` behaviour, seen again here.) **STEP 2:** Value1 = **NumericAll** `Exact 200` + Value2 = NumericNoByte `Exact 1234567` (`I32`) → **`1 object(s) matched · scanned 715`**, Matched values **`Grade=200, I32=1234567`**. Flipping ONLY Value1's scope to **NumericNoByte** → **`No object holds all 2 values across 2 snapshots.`** ⚠⭐ **That empty control is NOT, by itself, evidence of the fix** — a fully pre-fix build returns empty under BOTH scopes, because `WidthBytes` had no `EnumProperty` case at all. The evidence is the POSITIVE. And to show the empty answer is the enum leaf being out of scope rather than NumericNoByte being dead, a third arm was run: Value1 = NumericNoByte `Exact 8899001122334455` (`I64`) + the same Value2 → **2 objects matched**, `I64=8899001122334455, I32=1234567`. ⚠ **Recorded in passing, worth its own row:** `WideGrade` — the deliberate **4-byte** `EnumProperty`, real value `Wide_Base = 24000 = 0x00005DC0` — is captured as **192 = `0xC0`**, its LOW BYTE. That follows `kNumericAll`'s own comment (*"enums are 1-byte in the overwhelming majority, resolved to UInt8"*), and DumperTest built `Wide_Base`/`Wide_Target` to share the low byte `0xC0` precisely to catch it — so a 4-byte enum is not findable by its real value in a snapshot. | a game + UI |
   ✅ **`WideGrade` read whole, 2026-12-29** `[WIDE-ENUM-LOW-BYTE]`: an enum of 2, 4 or 8 bytes is scanned and captured as the integer it is stored as (`IntProperty` and its like, by the enum's underlying type), so 24000 is 24000 and not 192. A snapshot taken before that keeps its one-byte rows; take it again to compare such a field.
| L25 | `[W2-GRAVDIR-VERDICT]` `[W2-MS-PROMISE]` | On a UE5.4+ game, in the main menu or a loading screen (no pawn):
1. **Gravity Direction:** press ↻ and Apply. The badge stays Unknown and the text says to enter gameplay, never "needs UE5.4+". In gameplay the card works; on a pre-5.4 game it says Unavailable.
2. **No promises:** Apply Move Speed and both time levers. None says the override "applies once" a pawn or world exists. ✅ **PASSED 2026-09-16 — all three arms, plus the THIRD entrance the row does not mention.** Two hosts, run sequentially: DumperTest **Shipping 5.4** (pid 14988, UE504, 24508 objects) for the gameplay and no-pawn arms, then **UE427_3rdPerson Shipping** (pid 19360, **UE427**, 15,887 objects) for the pre-5.4 arm; the AOT UI against each in turn, CE only to drive the pawn away. ⭐⭐ **THE DEFECT AND THE FIX IN ONE TABLE, from the DLL's own replies rather than from the UI's wording.** `get_movement_params` was read on BOTH hosts: 5.4 with no pawn gives **`has_cmc=false, code=-3` (`MR_ERR_NO_PAWN`), `gravity_direction.resolved=false`**; 4.27 with a live pawn gives **`has_cmc=true, code=0`, `gravity_direction.resolved=false`**. **`resolved` is false in BOTH** — which is exactly why a pre-fix build, which keyed on `resolved` alone, could not tell a menu from a pre-5.4 engine and answered *"needs UE5.4+"* to both. The fix splits on `HasCmc` FIRST (`TeleportViewModel.cs:3232-3243`). Everything below is that split observed through the UI. **ARM 1 — GAMEPLAY (5.4, pawn present). ✅** Badge `State: OFF` → after Apply `State: ON`; readout `Current: (0.00, 0.00, -1.00)` matching the pipe's `x=0,y=0,z=-1`; ↻ → *"Read gravity direction."*; Apply → *"✓ Gravity direction held at (0.00, 0.00, -1.00)."*; and **Locate** navigated to `CharacterMovementComponent CharMoveComp` and selected `0x1A8 GravityDirection StructProperty {X=0, Y=0, Z=-1}` at `0x2B97AFD3278`. The card works. **ARM 2 — NO PAWN (5.4). ✅ All three entrances.** Badge **`Unknown`** (grey), NOT the amber Unavailable; readout *"Current: — (no pawn / no CharacterMovement right now; enter gameplay)."*; ↻ → *"Gravity direction: no pawn / no CharacterMovement right now (enter gameplay first)."*; Apply → *"Gravity direction: no pawn / no CharacterMovement (enter gameplay first)."*; ⭐ **Locate → the same "right now (enter gameplay first)" text** — that is the third entrance `19a47fc2` added after the review of `3e1413c1`, which the row's own steps never mention; pre-fix it overwrote the correct badge with *"No GravityDirection field to locate (needs UE5.4+)"*. **"needs UE5.4+" appears nowhere in this arm.** ⚠⭐ **THREE ATTRIBUTION GUARDS this run satisfies by its ORDERING, added 2026-09-16 after the adversarial review — a re-run that ignores them gets a false pass.** **(a) The badge's DEFAULT is already `Unknown` / `#888888`** (`TeleportViewModel.cs:779-780`), and the connect/disconnect reset sets exactly that with `GravDirCurrentText = "—"` (`:907-909`). Worse, `PrimeHeldBadgesAsync` (`:2404-2418`) runs fire-and-forget on EVERY connect and calls `ApplyGravDirReadout(mp)` at `:2417`, which sets the badge AND the readout — deliberately WITHOUT touching `StatusText` (`:2379-2383`, *"QUIET IS THE WHOLE CONTRACT"*). So a run that disconnects and reconnects after the pawn is gone sees the correct badge and the correct readout **with no click at all**. This run never reconnected: the UI connected ONCE with the pawn present, the gameplay arm drove the badge `OFF → ON`, and the no-pawn reading is the transition **`ON → Unknown`** with the readout moving off a real vector — not a default. **(b) ↻ and Locate emit a CHARACTER-IDENTICAL string** (`:3262` and `:3354`) and issue the same single `get_movement_params`, so pressing them back-to-back cannot tell a working Locate from a dead button. The attribution here is the ORDER: **Apply sits between them** with a DIFFERENT string (`:3301`, no "right now"), so the bar demonstrably went `:3262` → `:3301` → `:3354`. **(c) A badge reading `Unknown` is ALSO what an exception looks like** — the catch at `:3267-3272` calls `ApplyGravDirState(-1)` and returns WITHOUT touching `StatusText` or the readout, so a pipe timeout renders a correct-looking card over a stale status bar. Here `StatusText` CHANGED on every click and no error banner appeared, so no click took the catch. ⭐ **How the no-pawn state was reached, and what it measured on the way.** The fixture has no menu, so the pawn was driven off through CE's mailbox (zero pipe slots). It took THREE calls, and the first two failing is itself a finding: `invokeUFunction('PlayerController','UnPossess')` returned ok **and `has_cmc` stayed true**; so did `DetachFromControllerPendingDestroy` on the pawn. The reason is in `Laufen.cpp:211-216` — **`ResolvePawn` falls back to `AcknowledgedPawn`** when `Pawn` is null, and neither call clears it. `ClientRestart(nullptr)` does, and only then did the DLL report `code=-3`. ⭐ **Confirmed against the vendored engine, not just inferred from behaviour:** `AcknowledgedPawn = NULL;` appears at `vendor/UnrealEngine/…/Private/PlayerController.cpp:821` (inside `APlayerController::ClientRestart_Implementation`, declared `:816`) and `:909` (inside `OnPossess`) — and **nowhere inside `UnPossess` or `PawnPendingDestroy`**. Both pawn readers carry the same fallback: `Laufen.cpp:211-216` and `Wirbel.cpp:364-369` are the same four lines. ⚠ **Which means every "no pawn" witness in this project is ONE predicate, not several.** A regressed `FindFieldOffset(cls, "Pawn"/"AcknowledgedPawn")` would make every module report "no pawn" with the character still standing in the level, and this run took no screenshot of the game window. What rules it out is the BEFORE/AFTER inside a single process: the same lookup resolved a pawn in arm 1 minutes earlier, and — sharper — `UnPossess` and `DetachFromControllerPendingDestroy` both left it STILL resolving. A broken lookup would have answered "no pawn" from the first call, not the third. ℹ CE was convenient but not required: `invoke_function` is a pipe command (`Renge.h` / `Fern.cpp:5494-5505`, taking `class_name` / `func_name` / `params_hex` / `parms_size`), so `ClientRestart(nullptr)` is reachable from `pipe_client.py` with the UI disconnected. Worth knowing before anyone tries to stage a menu on a fixture again. **ARM 3 — PRE-5.4 (UE427). ✅ And it is the CONTROL that makes arm 2's absence mean anything.** Badge **`Unavailable`** (amber); readout *"Current: unavailable (needs UE5.4+ with a reflected GravityDirection)."*; ↻ → *"Gravity direction unavailable (needs UE5.4+ with a reflected GravityDirection)."*; Apply → *"Gravity direction unavailable — needs UE5.4+ (no reflected GravityDirection)."* — the **both-signals** branch the fix narrowed (`r.State == Constants.LaufenErrReflect && mp.HasCmc && !g.Resolved`). So the string EXISTS in this build and this code path can emit it: arm 2 is silent because the split works, not because the card never rendered. **STEP 2 — NO PROMISES. ✅ where the refusal branch is reachable.** Run in the no-pawn state, so the refusals are real: **Move Speed** Apply → *"No pawn / no CharacterMovement — enter gameplay first."*; **Player-pawn time lever** Apply → *"No player pawn — enter gameplay first."* (its readout also went `State: Unavailable` / *"Current: unavailable (no player pawn — enter gameplay first)."*). Pre-fix both ended `…; the override applies once a pawn exists.` (`git show 3e1413c1` removes exactly that clause). ⭐ **The absence is non-vacuous because the FIRST HALF of each sentence is still there** — the refusal branch demonstrably ran; only the promise is gone. ⛔ **The WORLD lever's refusal was NOT exercised, and is not claimed.** ⚠ **Corrected 2026-09-16:** an earlier draft said that branch "needs a state with no `WorldSettings`". It does not. `TeleportViewModel.cs:2527-2529` selects the text by **LANE, not by cause** (`< 0 => lane == TimeLane.Pawn ? … : "No WorldSettings — enter a level first."`), so that sentence is what the world lane prints for ANY negative state. What went untested is the world lane's `< 0` branch as such (pre-fix it ended `…; the override applies once a world is loaded.`); a map was loaded throughout, so Apply SUCCEEDED — *"✓ World time held at 2× (200%). Drag + Apply to change; Reset to restore."* That satisfies "none says applies once" only trivially. Reaching it needs a real main menu, i.e. a commercial title. | a game + UI |
| L28 | `[W5-CEXML-FSTRING]` | ⚠ Needs CE. A game with a `TMap` keyed or valued by an FString, and a struct array with an FString member:
1. **Map / member:** Copy CE XML and paste into CE. The key, value and member rows are CE Strings showing the live text (Unicode for FString; UTF-8 CodePage for FUtf8String).
2. **TArray<FString>** (with `[W5-STRARRAY-ELEMENTS]`, B23b): both a top-level Copy CE XML of the object and a Copy CE Field from inside the drilled array write CE Strings showing the live text. ✅ **CLOSED 2026-09-16 — both steps, in real CE.** DumperTest **Shipping** 5.4 (pid 52648, UE504, 24,508 objects) + the AOT UI + CE 64-bit attached by `openProcess('DumperTest-Win64-Shipping.exe')`. ⭐ The struct-array host was built for this row (`a54d4374`): `FDumperTestStrRow {FString Text; int32 Num; FText Note}` in `Arr_StrRows`, a NEW type rather than a widened `FDumperTestStat`, which would have moved every offset the README quotes for `Arr_Struct`. **XML SHAPE — read BEFORE CE, and it is the discriminator.** Pre-fix, a string that was a TMap key/value, a TArray element or a struct-array element's member was emitted as **nothing** (`MapInnerTypeToCeField` returned null and `EmitLeaf` was skipped), leaving an empty folder; the fix routes all of them through `EmitContainerStringLeaf`. Parsed out of the exported table (1,241 `<CheatEntry>`, 35 String leaves): `Map_StrToInt[0..2]` each carry `Key → String(unicode=1 codepage=0 zeroTerminate=1 length=256 offsets=[0])` beside a `Value → 4 Bytes`; `Arr_Str[0..3]` are four such Strings; `Arr_StrRows[0..1]` carry `Text → String(…)`, `Num → 4 Bytes` (the scalar control) and `Note → 8 Bytes` — the FText arm folded into the same fix, the ITextData pointer, which `Arr_Struct`'s `Label` shows too. **STEP 1 — in CE. ✅** The table was loaded with `loadTable(…, true)` (1,241 records) and every `vtString` row read back through CE's own renderer, not off a screenshot: the map keys resolve to **`StrAlpha` / `StrBeta` / `StrGamma`**, and the struct-array members to **`RowStrAlpha` / `RowStrBetaBeta`** — each through a `P->…` pointer chain, i.e. CE followed the Data hop. **STEP 2 — both halves. ✅** Top-level export: `Arr_Str[0..2]` read **`StrElemAlpha` / `StrElemBetaBeta` / `StrElemGammaGammaGamma`** in CE. Copy CE Field from inside the drilled array (element `[1]` selected in Live Walker) produced a 44-line table whose single leaf is `[1] (10)` → `String`, chained `21BA82E9A00` → `+A38` (Offset 0, the TArray Data hop) → `+10` (Offset 0, the FString Data hop); loaded into CE it reads **`StrElemBetaBeta`**, the same text from an independent export. ⚠ **`[3]`, the EMPTY element, renders as `??` in CE** — correctly: an empty FString's `Data` is **null**, so the row is `P->00000000` and CE has nothing to read. Worth knowing before someone reads `??` as a broken export; it is the difference between "no string" and "an empty string". ⚠ **NOT COVERED:** a TMap **valued** by an FString (this fixture's map is keyed by one, so the value entrance and the record-flatten branch of the key entrance are unexercised); and the `FUtf8String` **CodePage** half, since `FUtf8String` does not exist before 5.5 and the 5.8 fixture has none either. No pre-fix build was run — the "empty folder" behaviour is from the row's own finding text and `CeXmlExportService.cs`'s history. ✅ **The FString-VALUED map, 2026-11-20** `[LIVEPASS-2026-11-20]` (Avowed through its dxgi proxy, UE 503, 92,031 objects, the title screen; DLL and AOT UI 3776; CE was in another session's use, so CE's read was stood in for by following each record's own `<Address>` / `<Offsets>` chain through the pipe's `read_mem`, as CE resolves it). A survey of every MapProperty (433 in 262 classes, `walk_class` for key and value types) found two live hosts: `RedirectorMap.RedirectorMap`, a `TMap<FString, FString>` of 2,658 entries, and `Conversations.ConversationNameLookup`, a `TMap<FGuid, FString>` of 1,198. **Copy CE XML** of each (the container limit took 64 entries, and said so): every entry is a folder with **`Value (10)` → `String` (unicode=1 codepage=0 length=256 offsets=[0])**, beside `Key (0)` → the same String for the first map and the FGuid in the entry's label for the second (`[0] {A=-1567939293, B=542066715, …}`). Followed as CE would: RedirectorMap `[0]` reads *"/Engine/ArtTools/…/BoundingSphereBased_0-1_UVW…"* → *"…/BoundingSphere_LightTransform…"*, and ConversationNameLookup `[0..2]` read *"0001_bs_cta_examinables"*, *"0001_bs_ff_almhurst_general"*, *"0001_cv_almhurst_caerholm"* under the labelled keys. An FString member inside a map VALUE struct came out too (`chatter.VariantSets[0].Value.LanguageCode` → String). ⬜ **Still not exercised:** the key entrance's record-flatten branch -- a string-keyed map whose value is a leaf record, with Flatten leaf records on (it was) -- has no host here: the two string-keyed maps with entries carry object pointers (`PlayerLight_GlobalSettings.PlayerLightsData`, MainLight / SecondaryLight) or an array (`VariantSets`, Variants) in the value; and the `FUtf8String` CodePage half still needs a 5.5+ host that has one. | a game + UI + CE |
| L31 | `[W3-XREF-CAP]` | A connected game with a hot field or class (a property most Blueprint functions touch, or a class many functions take):
1. **Dialog:** Find Funcs on it. With more than 200 hits, the status reads "200+ function(s)" and "[CAP HIT — only the first 200 are listed; more may exist]"; a deadline, if one also hit, is reported separately.
2. **Batch:** run Find Funcs in Property Search, Interesting Properties, Instance Finder and Game Class Filter over rows that include it. Its cell reads `200+ · …`, the status names the cap, and a re-run does not re-scan that row. ✅ **STEP 1 PASSED, STEP 2 PASSED IN INSTANCE FINDER, 2026-09-12** — EVERSPACE 2 with a save loaded (1,154,902 objects, UE 506, pid 37112, injected). **Host picked by measurement, not by guess:** `find_functions_by_class` was probed over 11 common classes; `Object`, `PlayerController` and `Class` each returned exactly **200** — i.e. sitting on the cap — while `SceneComponent` gave 111 and `Texture2D` 151. Used `PlayerController` @ `0x7FF4BCBF7840`. **1. Dialog** (Find Func on the instance row) verbatim: *"**200+ function(s)** take this class — scanned 28,644 funcs (**248+ matched**) over 1,154,902 objects in 102ms **[CAP HIT — only the first 200 are listed; more may exist]**"* — and **no deadline clause**, correctly, since none hit; the row only requires one "if one also hit". **2. Batch** (Instance Finder's ⚡ Find Func): the Funcs cell reads **`200+ · SetEyeTrackedP…`**; the status reads *"Find Func done: 1 classes scanned across 1 rows. ⚠ 1 of 1 class(es) reached the 200-result cap — their counts (shown as N+) are lower bounds: only the first 200 are listed, and more may exist"*; and re-running it gave *"Find Func done: **0 classes scanned across 1 rows (1 reused/cached)**"* — the row was **not** re-scanned. ⬜ **Not run: the same batch in Property Search, Interesting Properties and Game Class Filter** — they share this batch path, but sharing code is not evidence and they are not claimed. ⛔ **2026-09-17: I claimed the host was gone. THAT WAS WRONG — corrected by the maintainer the same day.** EVERSPACE 2 is installed, on the **other Steam library**: `C:\Program Files (x86)\Steam\steamapps\common\EVERSPACE™ 2` (note the ™ in the folder name), with `ES2\Binaries\Win64\ES2-Win64-Shipping.exe` present. ⛔⛔ **AND DO NOT WRITE THAT PATH DOWN EITHER — an install location is NOT fixed** (maintainer, 2026-09-17). The durable form of this is a method, not an address: **enumerate the libraries from `steamapps\libraryfolders.vdf`** — its `"path"` keys are authoritative and today list exactly two (`C:\Program Files (x86)\Steam` and `D:\SteamLibrary`) — then walk each one's `steamapps\common`. This repo already learned the same lesson once and wrote it into `tools/verify/tier1_host_survey.py`'s header: *"Walks every `Binaries\Win64` directory rather than globbing a fixed depth — a fixed-depth glob silently skipped installed titles and **an absence claim built on a silent skip is worthless**."* ⚠ **What I actually did wrong**, so it is not repeated: I searched ONE library, saw only `EVERSPACE` (the first game), and concluded "uninstalled" — without enumerating the libraries and **without simply trying to launch it**. A non-ASCII character in the folder name (™) also defeats a plain name match, so a negative from a name search is not an absence. ⭐⭐ **AND THE FIXTURE PROVABLY CANNOT SUBSTITUTE — measured, not assumed.** On DumperTest Shipping (24,508 objects, 9,642 functions scanned): `find_functions_by_class` peaks at **69** xrefs (`Object`), with `Class` 54 and `PlayerController` 37 — all `cap_hit: false`. `Actor`, `Pawn`, `ActorComponent`, `World`, `Level` and `MaterialInterface` return **0**. ⚠ The cap IS reachable there with `game_only = false` (`Object` and `Class` both hit exactly 200, `cap_hit: true`) — but that is **not reachable from the UI**: the batch path hardcodes it, `GameClassFilterViewModel.cs:356` and `InstanceFinderViewModel.cs:994` both call `FindFunctionsByClassAsync(addr, true, 200, ct)`, and no UI option changes either argument. For the other two panels it is worse: **every** property on `Actor`, `SceneComponent`, `PlayerController` and `PrimitiveComponent` returns **0** xrefs, because only **37 of 9,642** functions in this fixture carry script at all — there is almost no Blueprint bytecode to find. ⭐ **A CORRECTION TO THIS ROW'S STEP 2, found while measuring:** the four panels do NOT run one scan. Instance Finder and Game Class Filter call **`find_functions_by_class`** (functions taking a CLASS); Property Search and Interesting Properties call **`FindPropertyXrefsAsync(fieldAddr, true, 200)`** — `find_property_xrefs`, functions touching a FIELD (`PropertySearchViewModel.cs:810`). They share only the reporting helper (`Core/PartialResultNotice.cs:105-113`). So the row's own preamble is the operative one: the run needs a hot **field** for two panels and a hot **class** for the other two, and a host that supplies only one of them can close only half of it. ✅ **RUN 2026-09-17 ON ES2, AND TWO OF THE THREE CLOSE; THE THIRD CLAUSE IS HOST-LIMITED.** EVERSPACE 2 (1,154,307 objects, UE506, injected; the maintainer loaded the save by hand) + the AOT UI. **GAME CLASS FILTER — ✅ ALL THREE CLAUSES, cap included.** Class list loaded with *Game classes only* UNTICKED (the capped classes are engine ones), filtered to `PlayerController`, 5 rows, batch **⬋ Find Func**: the `PlayerController` row's Funcs cell reads **`200+ · SetEyeTrackedPl…`**, the status reads *"Find Func done: 3/5 taken by a function. ⚠ 1 of 5 row(s) reached the 200-result cap — their counts (shown as N+) are lower bounds…"*, and a **re-run gave "Find Func done: 0/5 taken by a function (5 cached)"** — not re-scanned. **PROPERTY SEARCH — ✅ cell, status and cache; ⛔ the cap clause is NOT producible here.** Searched `Health` → 112 rows, batch **⬋ Funcs** → *"Find Funcs done: 55/112 refe…"* with the Funcs column filled (`5 · ExecuteUberg…`, `36 · …`, `18 · …`, `0`), and the **re-run gave 0/112** — every row served from cache. **INTERESTING PROPERTIES — ✅ same three, same limitation.** Load → 4,545 scored rows; four selected and batched → *"Find Funcs done: 1/4 referenced by a function"* with `1 · CheckForItemImpact…`, and the **re-run gave "0/4 referenced by a function (4 cached)"**. ⛔⛔ **WHY THE CAP CANNOT BE SHOWN IN THOSE TWO, measured rather than assumed:** they scan by FIELD (`find_property_xrefs`, cap 200) and **no field on this host gets near it**. Swept every field of ES2's eight function-heaviest game classes (1,578 fields): the hottest is **`BP_Ship_Player_C.Health` at 121**, then `WG_Inventory_Slot_C.ParentInventory` 117, `WG_Inventory_C.GridPanel_Items` 65; engine classes top out at **18** (`SceneComponent.ComponentTags`), and `Actor`/`Pawn`/`PlayerController` fields are 0-27. `cap_hit` was **false everywhere**. The class scan is the opposite — `Object`, `PlayerController` and `Class` all return exactly **200 with `cap_hit: true`** — which is why the class-scanning panel closes and the field-scanning ones cannot. ⭐ **A GUARD THIS ROW NEVER MENTIONED, found by running it:** both field-scanning panels put a **confirmation dialog** in front of a large batch — *"Scan 112 properties? Each runs a FULL game-wide bytecode sweep (hundreds of ms each), so this can take a while. Tip: select fewer rows first (Ctrl/Shift+click) to scope it."* — and on Interesting Properties the unfiltered batch would have been **4,545 properties** (~20 minutes). Game Class Filter showed no such dialog for 5 rows. A future run should scope by selection, not by patience. ⬜ **What is left:** the `200+` cell and the cap clause in Property Search / Interesting Properties, which need a title whose Blueprint bytecode touches one property more than 200 times. Not this host, and measured so — record it as such rather than re-running ES2. ℹ Game and UI killed afterwards; `tasklist` verified clear. ⏸ **Host survey 2026-11-20** `[LIVEPASS-2026-11-20]` (DLL 3776, headless through the pipe, every title at its title screen -- no save loaded): one `find_property_xrefs` per game gives its scripted-function count, and where that was large enough every field of the 40 game classes with the most fields was swept (`game_only`, cap 200). **OCTOPATH TRAVELER** (4.18, 9,374 functions with script): 3,949 fields in 202 s, the hottest **`BattleCharacterBaseBP_C.AnimCharacter` at 53**, then `IsBreak` 46, `IsEnemy` 38 -- no cap. Too small to sweep: EVERSPACE (5,873), DRAGON QUEST XI S (5,067), Avowed's menu (2,710) and The Outer Worlds 2's menu (2,182, no save on this machine). So no installed title reaches 200 before a save is loaded; the likeliest host is still a Blueprint-heavy title in gameplay (ES2 with a save peaked at 121), which needs the maintainer's save. Two gameplay probes the same day, while those saves were loaded for other rows: DRAGON QUEST XI S in the field outside Heliodor has **5,474** scripted functions (5,067 at its title screen) and The Adventures of Elliot at Weizen's west gate **3,771** -- both C++-heavy, neither a host. | a game + UI |
| L33 | `[W4-STRIDE-TENTATIVE]` | A connected game:
1. **Normal game:** `get_pointers` carries `item_detect: "detected"` with a validated count near its `item_detect_probes` (200; 100 when only a deep phase found items). No stride badge appears, and a Dump All meta line reads `"stride_untrusted":false`.
2. **A game on the forced static-stride path** (Obsidian-style UE 5.3): `item_detect` is `"forced"` and there is no badge.
3. A tentative or undetected game is rare. If one turns up, the orange "stride is a guess" badge names its validated count. ✅ **STEP 1 PASSED 2026-09-12** (steps 2-3 need other games — see below). DumperTest Shipping (pid 34812, DLL `1.0.0.3546`) + AOT UI. `get_pointers` returned `item_detect: "detected"` with `item_detect_validated` **200** of `item_detect_probes` **200** — not merely "near" its probe count but equal to it — alongside `item_layout_mode: "classic"`, `item_size: 24`, `item_packed: false`, `item_obj_offset: 0`. **No stride badge:** the top bar carried only Disconnect / *Connected — UE504 (24497 objects)* / Address / AOBMaker / Options / Export / Tools / version, which is correct by construction — `EngineState.IsStrideUntrusted` is `detect is "tentative" or "undetected"`, and `PointerPanelViewModel.ShowStrideGuessBadge` keys on it. **Dump All:** *Export → Dump All Metadata (.jsonl)* wrote `out\DumperTest-Win64-Shipping-dump-20260912-113630.jsonl` (3,872 lines, 9.9 MB) whose `kind: "meta"` first line reads **`"stride_untrusted": false`** beside `"item_detect": "detected"`, `"item_layout": "classic"`, `"object_count": 24497`, `"ue_version": 504`, `"dumper_build": 3546`. ⬜ **Step 2 needs Avowed** (Obsidian-style UE 5.3 forced static-stride) — not this fixture; ⬜ **step 3 is opportunistic** by the row's own wording ("rare. If one turns up") and cannot be staged on demand. ✅ **STEP 2 PASSED 2026-09-24 on Avowed — GREEN through a staging, with a mutant RED, and a CORRECTION to the step's premise. Step 3 stays opportunistic.** ⛔ **CORRECTION: Avowed no longer takes the forced static-stride path, and has not since build 1238.** *Arm A, natural* (HEAD's proxy, `dist\proxy\dxgi.dll` `f8b55ebe`; `git diff 39ccb2a4 264dad57 -- dll/` is empty): `get_pointers` → `gobjects_method: "aob"` (hint `GOBJ_AV1`), **`item_detect: "detected"`**, `item_detect_validated` 200 of `item_detect_probes` 200, `item_size` 20, `object_count` 92008 (`UE504`). `offsets-0.log` reads `P1 stride 20: good=200, named=200, null=0, bad=0` → `FUObjectItem size detected as 20 bytes (200 items with valid names, 200 total valid, 0 bad)` → `ObjectArray: Initialized at 0x7FF7AC44E398, Count=92008, ItemSize=20`, and the top bar shows no stride badge (`163805.091Z_1`). So the Obsidian 20-byte item is detected by content, which is step 1's shape on a non-standard stride. `"forced"` is published only by `Aura::InitWithExtendedLayout`, which runs only in `UE5_Init`'s Count==0 recovery (`Frieren.cpp:273`, `:287`). The AOB hit pre-empts that recovery; `docs/avowed-gobjects-fix.md` (build 1238) says "Avowed no longer triggers it". None of the 69 PEs in this machine's hint cache (`out\l33\hintcache.before.json`) records `static_struct_recovery` (62 `aob`, 2 `symbol`, 1 `data_scan`, 4 `not_found`), so no title scanned here takes the path naturally. It was reached through the recovery's own trigger instead, on the one title whose real layout it exists for. *Arm B, GREEN*: `tools/verify/staging/l33-forced-stride.json`, built as the dxgi proxy (`cc0aad4c`, staged at `264dad57`; its log stamps `39ccb2a4`, because the `dll/` tree is identical). It skips the AOB winner's `Aura::Init`, so Count==0. `init` / `scan` / `offsets-0.log`: `STAGING l33-forced-stride: Aura::Init(0x7FF7AC44E398) skipped` → `produced 0 objects — likely a decoy match; attempting recovery...` → `FindGObjectsStaticStruct: static GObjects at 0x7FF7AC44E398 (clean=64, stride=20)` → `ObjectArray: Initialized (forced UE5-Extended, stride=20) at 0x7FF7AC44E398, Count=92008` → `Recovery SUCCESS (static struct scan) … (Count=92008, stride=20)`. The BSS scan found the same base the AOB did, and the same stride by content. `get_pointers` → `gobjects_method: "static_struct_recovery"`, **`item_detect: "forced"`**, validated/probes 0/0, `item_size` 20, 92008 objects. The UI shows **no badge**, with `Loaded 85,667 named objects (of 92,008 total, 93.1%)` (`164030.420Z_1`). *Arm C, RED*: `l33-forced-red.json` (`11102e4c`) is the same with the `s_itemDetect = "forced";` line removed from `InitWithExtendedLayout`. The recovery chain is identical, with the same 92008 objects at stride 20, but `item_detect: "undetected"`. That is the static initial value, because the staging also skipped the decoy's own `DetectItemSize`. On a real decoy match the leftover would be the decoy's own `DetectItemSize` verdict (reset to `undetected` at `Aura.cpp:1098`, then possibly `detected` with the decoy's counts, and then no badge). So this red shows what the missing line does, not the exact value a real decoy would leave. The top bar shows the red badge **`⚠ Object-array stride not detected — the default is in use; object counts and na…`** (`164310.388Z_1` / `_2`) over a tree that resolves (85,667 named). ⚠ In C the probe's first read (00:42:24) landed before the recovery finished: `object_count` 0, method `aob`, because `ensure_scanned` (`tools/verify/pipe_client.py:155`) returns on the first non-empty method. The quoted values are the re-read at 00:42:38; both reads are in `get_pointers.txt`. ⬜ Step 3 remains opportunistic, by the row's own wording. ⚠ **MACHINE STATE, restored.** Avowed's `dxgi.dll` was a STALE proxy (`efd2273e`: `db9d4480` of 2026-09-16, the same build number 3546; arm A's stamp `39ccb2a4` shows it ran dist's proxy, not this one). The new `tools/verify/proxy_swap.py` (paths as arguments) saved it, installed dist's for A and the two staged builds for B and C, then put the as-found bytes back (`efd2273e`, hash-verified). The hint cache `UE5CEDumper.<COMPUTERNAME>.json`, written by both the DLL and the UI's `AobUsageService`, was changed by all three arms. A re-stamped Avowed's version (503 → 504, rev 5 → 7) and its gWorld (`instance_scan_recovery`). B set gObjects to `static_struct_recovery` with an empty `patternId`, so C scanned GObjects with no hint and still resolved `GOBJ_AV1` as a unique match. At 00:44 the file was restored byte-exact from the copy taken before arm A (`79a79b61`; Avowed back to `aob` / `GOBJ_AV1`); later DumperTest scans have since changed only their own entries. `ui-options.json` hashed `bef499fb` before arm A (00:32) and after arm C (00:43) (`out\l33\uiopts_hash_recovered.txt`, recovered from the session transcript). Evidence: `out\l33\{a_natural,b_forced,c_red}\` (`get_pointers.txt`, `init/scan/offsets/pipe-0.log`, `uiapp-*`), `out\l33\hintcache.{before,after-arms}.json`, `out\l33\dxgi.as-found.*`, `out\staged\l33-forced-*\STAGED.txt`, and screenshots `out\l33\shots\` (UTC names = the end of each capture batch). UI: AOT `7b430c68`, one session per arm. Games and UI closed. | a game + UI |
| L34 | `[A3-B30-STALE-FLAG]` | **CE: announce first.** On a game with the dumper loaded, for BOTH the UI-generated inject record and `scripts/UE5CEDumper.CT`:
1. Tick the inject record and connect the UI.
2. File > Open the same table without merging.
3. Tick the reloaded record. It shows "already loaded and serving" and unticks itself.
4. **The UI must stay connected:** no `UE5_Shutdown` in the DLL log.
5. **Process switch** (review 4): with the record ticked, attach CE to another process and back; CE unticks the record without running `[DISABLE]`. Tick it again: it reads serving and unticks itself, and the UI stays connected. (The `.CT`'s cancelled-picker route is pinned by source. It is hard to reach live while the UI has recorded the DLL's folder.)
**Control:** a fresh CE session with the proxy serving, which gives the same message and no teardown. ✅ **CLOSED 2026-09-16 — BOTH artifacts, all 5 steps, plus the control.** DumperTest Shipping **pid 43376**, DLL `dist\UE5Dumper.dll` (2,977,792 bytes), the AOT UI *Connected — UE504 (24508 objects)*, CE `cheatengine-x86_64.exe`. ⭐ **The discriminator is a log COUNT, not a screenshot.** The pre-fix bug is that the RELOADED record believes it owns the pipe server and runs a real `UE5_Shutdown` on `[DISABLE]`, killing the UI's connection — so "the UI still says Connected" is only half the evidence. `grep -c UE5_Shutdown` over `init-0.log` and `pipe-0.log` read **0 / 0 at every step of the whole session**: before, between and after all three runs below, and after CE was killed outright. **ARTIFACT 1 — `scripts/UE5CEDumper.CT`. Steps 1-2 ✅:** ticked and connected, then `loadTable(<the same path>, false)` (File > Open without merging) → the reloaded record's `Active == false` **while `UE5_StartedByThisRecord` was still `true`**. That is the stale state the row is about, measured rather than assumed: CE dropped the record WITHOUT running its `[DISABLE]`. **Step 3 ✅:** ticking the reloaded record showed *"UE5CEDumper is already loaded and serving in this process as 'UE5Dumper.dll'"*, the record **unticked itself**, and the flag went **true → false**. **Step 4 ✅:** still 0 shutdowns, the pipe up, the UI Connected, and `UE5Dumper-lua.log` carries the positive witness *"This record did not start the pipe server — leaving it alone."* **Step 5 ✅ (process switch):** attached CE to `UE5DumpUI.exe` and back — CE had unticked the record with the flag still `true`, i.e. again no `[DISABLE]`; re-ticking gave the serving message, cleared the flag, and left the count at 0. **ARTIFACT 2 — the UI-generated inject record ✅.** Pushed with *Tools → Add "Inject DLL" Record to Current CE Table* (status *"Inject bootstrap added to the current CE table"*), saved as `l34_ui_record.CT`, ticked → injected (`active: true | flag: true`) and the UI reconnected. `loadTable(…, false)` → `records 11 | flag after reload: true`, `idx 10 … active: false`. Ticking idx 10 from the address list → *"[UE5CEDumper] Already loaded and serving in this process. No injection needed -- just launch UE5DumpUI.exe and click Connect."*, then `desc=UE5CEDumper: Inject DLL + Start Pipe Server / active=false / flag=false / pid=43376 / count=11`, 0 shutdowns, UI Connected. ✅ **CONTROL — a GENUINELY fresh CE process, not the global cleared by hand.** CE was `taskkill /F`-ed (**0 shutdowns afterwards**, so CE dying does not tear the DLL down either) and relaunched. The new session measured **`UE5_StartedByThisRecord = nil`** before anything was ticked — the OPPOSITE precondition to steps 2-5, where the flag was a stale `true`. Opening the shipped `.CT` and ticking gave the **same** message and the **same** self-untick (`child.active=false`, `init.active=true`, `flag=false`), so the refusal keys on the loaded **MODULE**, not on the flag — which is what makes the fix robust rather than lucky. The `[DISABLE]` that the deferred untick triggers logged *"This record did not start the pipe server — leaving it alone."* ⭐ **The pipe was PROVEN alive afterwards, not assumed:** Live Walker → *Start from GWorld* returned `UWorld ThirdPersonMap` with PersistentLevel / DirectionalLight / PlayerStart / SkyAtmosphere, and the DLL logged `FindInstancesDerivedFrom base='Actor': 58 live instance(s) … scanned=24508` at 14:13:13, long after the CE kill. ⚠ **Structure worth knowing before a re-run — the tick target is a HIDDEN CHILD.** `scripts/UE5CEDumper.CT` has `init` (ID 102, `moHideChildren="1" moDeactivateChildrenAsWell="1"`) whose only child is `Inject DLL + Start Pipe Server` (ID 1). Ticking `init` runs the table script and **un-hides** the child WITHOUT activating it; the child is what carries `ue5_inject()` and the deferred untick, so a run that only ticks `init` measures nothing. ⛔ **Not run: the control's "with the proxy serving" half.** This DLL was CE-injected, not proxy-loaded. Reaching that half means relaunching the fixture, which discards this pid and its 24508-object state. What IS shown is the part that discriminates: a CE session that did not inject the DLL still refuses and still leaves it alone. ⚠ **Driver-induced, not a product bug:** ticking the record from inside the Lua Engine window raises `[TCustomForm.SetFocus] frmLuaEngine … Can not focus` — the enable script auto-closes the Lua Engine (CeLuaHygiene) while CE is still returning focus to it. Tick from the address list. | CE + a game + UI |
| L39 | `[A4-USMAP-CONTAINER-ENUM]` | A game with a `TArray<TEnumAsByte<E>>` UPROPERTY. Not on collision components, which declare none (review 5): the Engine's `FPredictProjectilePathParams.ObjectTypes` (GameplayStaticsTypes.h) is one, or a game's own:
1. Export USMAP and load it in FModel.
2. The array's elements show enum NAMES, and the properties after it in the same object stay aligned.
3. **Control:** a plain `TArray<uint8>` stays a byte array. ✅ **CLOSED 2026-09-17** — the 2026-09-16 assessment below is KEPT for L30's reason. 🟡 **PARTIAL 2026-09-16 — step 3 and the NAMES half of step 2 are VERIFIED against the canonical writer; the ALIGNMENT half is demonstrated END TO END on a commercial title's own cooked content; what was NOT observed is the row's literal pairing — our own export rendering a cooked witness's elements as enum names, which this fixture cannot do.** FModel was substituted by a console over **CUE4Parse 1.2.2.202609**, which is FModel's own parsing engine, driven through the same entry points (`DefaultFileProvider` + `FileUsmapTypeMappingsProvider`). Gained: 40,012 exports diffed instead of one eyeballed, and a per-package `PKG_UnversionedProperties` report, so a VERSIONED cook — which never consults a `.usmap` and would make any two mappings "agree" — announces itself instead of faking a pass. Lost, and worth saying: a human eye on the property tree, and the fact that FModel pins its own CUE4Parse revision — *"checked in FModel"* and *"checked under CUE4Parse 1.2.2.202609"* are not the same claim. ⭐⭐ **THE METHOD, because it is what makes this row closable where L30's was not.** Comparing our export against Dumper-7's cannot isolate this fix — the two also disagree on schema indices (`[USMAP-INHERITED-DUPES]`). So instead: take **one writer's own file** and rewrite ONLY the container-inner descriptors, then parse the same assets under both. Every other variable — name table, struct set, schema indices, the inherited-dupes bloat — is identical on both sides and cancels. ⭐ **Guard against the rewriter being the thing that changed:** an `--identity` re-emit is **byte-identical** to the original payload (1,162,610 bytes in and out, compared as bytes), so the tool provably changes nothing on its own. **STEP 2a — the elements show enum NAMES. ✅** Against a genuine pre-fix artifact (`out/DumperTest.usmap`, 2026-08-22) and today's export, over the container properties the two **share** (6,568): **29** inners went `Enum[under=W][None]` → their real enum (`AnimationSettings.AttributeBlendModes` → `ECustomAttributeBlendType`), and **11** went a bare `ByteProperty` → `Enum[under=Byte][E]` (`ParticleModuleCollision.CollisionTypes` → `EObjectTypeQuery`). Enum-carrying container slots 31 → 41, of which 0 are still named `None` against 31 before, over 20 distinct enum names. ⚠ **Attribution is by pickaxe, not by a whole-file delta:** `git log --all -S innerEnumName` returns **exactly one commit**, `53baca47` — which is also the commit that added the DLL half (`Ubel.h` +4 fields, `Fern.cpp` +4 keys), so a name in that file cannot have arrived any other way. The whole-file pre/post delta is NOT a controlled before/after (7,885 vs 7,689 structs; 86,068 vs 83,879 property records; 209 struct names exist only in the pre-fix file, an editor/automation family), so every number above is taken over SHARED keys only. ⭐ **CONFOUND KILLED:** five commits touched `UsmapExportService.cs` in that window, two of them `[P1-ENUMNAMES]`, so *"enum-name resolution simply started working"* is a live alternative explanation for the 29 `[None]` → named. It is not the cause: over the **3,537 TOP-LEVEL enum records the two files share, `None` appears 0 times in the pre-fix file and 0 times in the post-fix one** (and 0 of 3,673 / 0 of 6,256 overall). Enum names already resolved on 2026-08-22 — what did not exist was any path for an INNER's name to reach the file. **STEP 3 — the control. ✅** **60** container inners are a bare `ByteProperty` in BOTH files — real `TArray<uint8>` (`ActorComponentInstanceData.SavedProperties`, `AppleImageUtilsImageConversionResult.ImageData`, `BandwidthTestItem.Kilobyte`) — and **0** slots regressed Enum → Byte. Against the canonical writer the control holds too: all **36** inners Dumper-7 leaves a bare Byte are a bare Byte in ours as well, 0 disagreements. **CROSS-CHECK vs DUMPER-7.** Over the container properties the two share, inner enum slots **AGREE on 37 / DISAGREE on 0 for the NAME**, with **2** differing on the declared UNDERLYING WIDTH; pre-fix the same comparison was **AGREE 0 / DISAGREE 36**. ⚠ "Byte-identical" would be the wrong word — a descriptor ends in a name-table index and the tables are per-file; what matches is the DECODED type tree. ⭐ **The 2 width disagreements are COSMETIC, and that is measured, not argued.** Both are `EBakeMapType` as a TMap key (ours `under=Byte`, Dumper-7 `under=Int`; the enum is declared `enum class EBakeMapType` with **no** underlying-type specifier, which in C++ defaults to `int`, so Dumper-7 is the correct one). This is the residual `UsmapExportService.cs:438-442` already records in a comment (*"an inner carries no size to derive it from… 5.8 serializes container enums as FName"*) — and the walk_class wire really does carry no inner size: `FieldInfo` (`Ubel.h:16-50`) has `innerType` / `keyType` / `elemType` and the four `*EnumName`s but no inner SIZE, and `Fern.cpp:2229-2247` publishes none. **Proof it is cosmetic:** flipping EVERY container-inner enum's declared width to `Int64Property` — 535 slots in the DQ7R mapping, type and enum name untouched — changed **0 of 3,003** exports, over the very same 409 packages where changing the TYPE changed 3. The engine's reason: `EnumProperty.cpp:280-344` `FEnumProperty::SerializeItem` writes `Slot << EnumValueName` — an FName — whenever `Enum != nullptr`, and `PropertyByte.cpp`'s does the same for an enum-carrying byte. **STEP 2b — "the properties AFTER it stay aligned". ✅ DEMONSTRATED.** The mechanism first, from the vendored engine: `PropertyArray.cpp:118-131` `CanBulkSerialize()` returns **false** for an `FByteProperty` that has an `Enum`, so each element goes through `SerializeItem` and is written as an **FName**, while a genuine `TArray<uint8>` IS bulk-serialized as raw bytes. A consumer handed a bare `ByteProperty` inner therefore reads ONE BYTE where the engine wrote an FName. **Measured on DQ7R** (UE4.27 IoStore, 108,671 files; every sampled package carries `PKG_UnversionedProperties`, so the mapping really is consulted — a VERSIONED cook would have made both sides "agree" while measuring nothing): degrading its own mapping's 535 container-enum inners back to bare Byte changed **3 of 40,012 exports across 2,579 packages — 40,009 IDENTICAL**. That ratio is the control: the degrade is surgical, not a global collapse. The worst case is total: `BP_BattleDifficultySettingParameter`'s CDO reads `"PresetSetting":[{"Key":"EBattleDifficultyType::Easy",…}]` under the correct mapping and, under the degraded one, **loses its entire `Properties` object** — every property of the export, not just the ones after the map. The other two are `DA_BattleCameraDataInner::BattleCameraParameter_TargetSelect_0` and `DA_BattleCameraOverride_LSizeMonster::BattleCameraParameter_TargetSelect_2`. ℹ **Honest scope of that demonstration:** those three witnesses are `TMap<enum, …>` keys whose shape in DQ7R's own 2026-08-20 export was `[26][0][None]`, not a bare Byte — so the degrade reproduces the shape a **TEnumAsByte** inner really had, applied to a property whose own pre-fix defect was the nameless variant. The engine writes an FName in both cases, so the consumer's situation is the same one. ⛔ **What could NOT be shown, and why — measured, not assumed.** (a) **The fixture cannot demonstrate step 2b at all:** 835 packages / 2,407 exports, all unversioned, **0 differ**, because all 37 container-enum properties in its mapping belong to editor/tool/settings classes (`AnimCompress_*`, `Bake*Tool*`, `GLTF*`, `Interchange*`, `MaterialX*`, `Rig*`, `*Settings`) that no cooked asset there instantiates. (b) **The pre-fix defect WAS live on a shipped commercial mapping** — in DQ7R's 2026-08-20 export `ParticleModuleCollision.CollisionTypes`, `RadialForceComponent.ObjectTypesToAffect`, `PredictProjectilePathParams.ObjectTypes`, `AnimCompress_PerTrackCompression.Allowed*Formats` and `VirtualTextureSpacePoolConfig.Formats` are all a bare `Array<Byte>` where the post-fix export of the same engine classes says `Array<Enum[under=Byte][E]>` — but **promoting exactly those 9 slots and re-parsing changed 0 of 40,012 exports**, so that title never serializes them non-default. The misread is proven by the degrade, not by those nine. ⛔ (c) **The row's literal step 1-2 — our own export, a cooked witness, elements shown as enum names — was blocked TWICE OVER. ✅ ONE OF THE TWO IS NOW GONE (2026-09-17):** `[USMAP-INHERITED-DUPES]` is fixed and verified (`5e6cb056`), so our export's schema indices are identical to the canonical writer's on **all 27,543 shared properties** and the 79.7% misparse is gone — a witness read under OUR mapping is now read at the right property. **The second block stands and is a fixture gap:** this fixture has no cooked asset carrying a non-default container enum at all (0 of 2,407 exports changed when every container-enum inner was degraded), so there is nothing here to display. The measurements that follow were taken BEFORE the fix and are kept because they are what established the first block. First, `[USMAP-INHERITED-DUPES]`: of the 41 container-enum records in our export, **21 are index-SAFE** against Dumper-7 (chain record-for-record identical, same schema index) and **20 are index-SHIFTED** — and the split falls exactly the wrong way, because all 21 safe ones are `UDeveloperSettings` subclasses, editor-tool settings and super-less USTRUCTs that are never cooked, while every owner a cooked asset plausibly carries (`SkeletalMeshComponent`, `RadialForceComponent`, `MaterialLayersFunctions`, `ParticleModuleCollision`, `PostBufferUpdate`) is in the shifted 20. The scale of that blocker, measured on this fixture: parsing all 2,407 cooked exports under OUR mapping and under Dumper-7's, **1,919 (79.7%) come out different — only 488 agree**. Second, the fixture has no witness asset at all: its own C++ declares **no `TArray<TEnumAsByte<` anywhere** (`grep -rn "TArray<TEnumAsByte" tools/ue-sample/DumperTest/Source/` → nothing). ⚠ **And the obvious shortcut is a false pass:** the fixture's cooked `CR_Mannequin_*.uasset` do render enum names for a `Types` array (`EPropertyBagContainerType::Array`, thousands of occurrences), but `PropertyBagContainerTypes` has **0 property records in our mapping AND in Dumper-7's** — CUE4Parse produced those strings from its own native struct reader, not from any `.usmap` descriptor. Reading them as *"the elements show enum names — PASS"* would have measured CUE4Parse. The same trap by name-collision: `SkinCacheUsage` appears in cooked assets as a **scalar** on `FSkeletalMeshLODInfo`, not as the `SkinnedMeshComponent` array. A witness must be identified by owning class AND container shape, never by property name. ⚠⚠ **SLOT-COVERAGE GAP, the one thing this row leaves genuinely open.** The four container arms share one emitter but NOT one data field (Array and Optional pass `InnerEnumName`, Set passes `ElemEnumName`, Map passes `Key`/`ValueEnumName`). Broken down by slot kind, the enum inners are: **ours post-fix Array 22 / MapKey 18 / MapValue 1 / Set 0 / Optional 0**, Dumper-7 20 / 16 / 1 / 0 / 0. So `elem_enum` has **no artifact-level evidence anywhere**, and `value_enum` rests on a single record — which sharpens the "still unpinned" note this fix already carries. Both are byte-pinned by unit tests only (`UsmapExportServiceTests.cs:341` Set → `[25,26,0,0,0,0,0]`, `:359` Optional, `:377` the plain-byte control; `dll_core_test.cpp:2766` for the DLL's `elemEnumName`). **The Set arm is common in the wild** — DQ7R has 101 Set enum inners (and 290 MapKey, 105 MapValue) — so a post-fix re-export of a commercial title would close it; the **Optional** arm appears in NO artifact we hold (DQ7R has 0 Optional container slots at all). ✅ **The Set arm CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]`: a re-export of DQ7R with 3776 (its version.dll proxy refreshed, `trigger_scan` at the title screen, UE 427, 149,370 objects; Export -> USMAP, 32,754 records, 1,311,310 bytes) gives `usmap_compare.py slots` container slots Inner 2,492 / MapKey 348 / MapValue 348 / **Elem 35**, enum inners Inner 36 / MapKey 117 / MapValue 6 / **Elem 3** -- and all three Set inners carry a NAMED enum that is in the file's enum table: `DOLLGamePlayer.RuraEnableCharacter` and `JobCondition.EnableChangeCharacter` as `Enum[under=Byte][ECharacter]`, `DOLLOddEffectExec.EndExecuteFlagOnPostInterruptAction` as `Enum[under=Byte][EDOLLBattleInterruptActionTiming]`. (Fewer than the 101 quoted above: the title screen loads fewer classes than that export's session.) The **Optional** arm stays open. ⚠ **This row's own named witness is unusable for steps 1-2 and is corrected here:** `FPredictProjectilePathParams` appears in the whole vendored Engine only as a Blueprint function PARAMETER (`GameplayStatics.h:1355/:1366`); no UCLASS declares a UPROPERTY of that type, so it is never cooked into a `.uasset` and FModel has no asset in which to print its elements — the same reflection-is-not-data trap L30 documents. Use instead a witness a cooked asset really carries: `ParticleModuleCollision.CollisionTypes`, `RadialForceComponent.ObjectTypesToAffect` or `SkinnedMeshComponent.SkinCacheUsage` — but note those sit on classes with populated supers, so **an FModel reading of them is shifted by `[USMAP-INHERITED-DUPES]`** (`RadialForceComponent.ObjectTypesToAffect` is index 51 in ours vs 7 in Dumper-7's; `SkinnedMeshComponent.SkinCacheUsage` 157 vs 3). That blocker is exactly why the check above was run as a same-file A/B instead.  📁 **The rig is in the tree now, so every number above is re-derivable:** `tools/verify/usmap_reader.py` (the shared USMAP v4 parser + a census that catches comparing a file with itself), `usmap_compare.py` (`census` / `enums` / `inners` / `slots` / `schema`), `usmap_rewrite.py` (`identity` / `degrade` / `flipwidth` / `promote` — the single-variable rewrites that let a consumer be A/B'd against the SAME file) and `usmap_probe/` (the CUE4Parse console). ⛔ **None of them is a gate and none may become one:** every input is a command-line path, because the files worth pointing them at live outside the repo — the gitignored `out/`, another dumper's export, a game's cooked content — so a gate reaching them would fail CI and rot the moment a game is patched or uninstalled. ℹ Nothing was launched: no game, no injection, no CE. The commercial title was read from disk only. ✅✅ **CLOSED 2026-09-17 — the literal pairing this row said the fixture could not do has now been done: OUR OWN export rendering a COOKED witness's elements as enum names.** Same probe asset, same package, same two mappings as L30 above — see that row for the host, the repackage and the mapping-level agreement.

**STEP 2, both halves, on our own export.** `Default__BP_UsmapProbe_C` reads `"Probe_Lanes":["Lane_Left","Lane_Center","Lane_Right"]` — **enumerator NAMES**, in declaration order but NOT in value order (11, 33, 22), so a wrong-stride read could not have reproduced the sequence — and `"Probe_AfterLanes":1146447479` = `0x44556677`, the constant declared immediately after it. Alignment held. **STEP 3's CONTROL is CO-LOCATED, which is what makes step 2 mean anything:** `"Probe_RawBytes":[11,33,22]` — **numbers**, from a `TArray<uint8>` holding **the same three bytes** as the lanes, in the same object. Identical values, different declared inner type, one export: a consumer that name-rendered every byte array would have printed names for both, and this one does not. At the mapping level the pair is direct, and it is the DESCRIPTORS that say it: `Probe_Lanes` is `Array<Enum[under=Byte][EDumperTestLane]>` and `Probe_RawBytes` is `Array<Byte>` — **in OUR export and in Dumper-7's alike**. ⚠ `usmap_compare.py inners` was also run (pre-probe export → this one: **A1 0, A2 0, ⛔REGRESSED 0**, and **36** inners that are a bare ByteProperty in both) but those buckets carry LESS than they look like here: both files are already POST-fix, so an empty A2 means “nothing moved between two post-fix exports”, not “the fix promoted nothing”. The A2 evidence is the 2026-09-16 measurement above; this row's evidence is the reading.

⭐⭐ **THE RED ARM.** `usmap_rewrite.py degrade` reproduces the pre-fix shape on our own file — every container inner that is `Enum[under=W][E]` becomes a bare ByteProperty, **38 descriptors changed** — and the same cooked bytes then read `"Probe_Lanes":[4,0,0]`, `"Probe_AfterLanes":0`, with `Probe_RawBytes` and `Probe_AfterRawBytes` **gone entirely**. That is the `CanBulkSerialize()` asymmetry made visible: the package holds one FName per element, the degraded mapping reads one BYTE per element, and everything after the array is lost. ⭐ **AND THE CONTROL SEPARATES THE CAUSE FROM THE ACT OF EDITING:** `flipwidth` changes the SAME **38** inner slots — declared width → Int64, enum name and enum-ness untouched — and the consumer reports **5 shared exports, 5 IDENTICAL, 0 DIFFER**. So `degrade`'s damage is attributable to the inner's ENUM-NESS, not to a descriptor having been rewritten at all. The `identity` guard is L30's and applies here unchanged.

⛔ **NOT claimed:** FModel itself was not run (CUE4Parse 1.2.2.202609 driven directly), and the 2 `EBakeMapType` WIDTH disagreements with Dumper-7 on container inners are unchanged and predate this row. | a game + UI + FModel; no CE |
| L64 | `[W1-PIPEBUSY-LOG]` | ✅ **(b) FIXED 2026-10-27, `[L64-TOOLBAR-FIXED-SLOT]`, the maintainer's call: a fixed-width slot** (red `3d1f54e9` / green `b06c747f`): the toolbar status line is `Width="360"`, not a MaxWidth, so a new status no longer moves the AOBMaker ⟳. Left: the ErrorMessage line, Start Scan and the `[AOBM-ATTACH-CHECK]` warning can still move it (filed below). **CE: announce it first.** Two Cheat Engine instances, both with the AOBMaker plugin, and the UI:
1. With the second CE holding the pipe, trigger any AOBMaker action (e.g. open the Interesting Functions tab). `init.log` has a WARN "…AOBMakerCEBridge EXISTS but no instance was free…", not the Debug "Cheat Engine not running".
2. With no CE running, the Debug line still reads "not running". ✅ **PASSED 2026-09-22 — RED → GREEN, on a MANUFACTURED busy pipe, because the row's two-CE staging cannot make one.** ⚠ **The staging is wrong as written:** the AOBMaker server is single-instance, and a second CE's plugin fails `CreateNamedPipe` with 231 and retries. It never connects as a CLIENT, so the first CE's instance stays idle-listening and the UI simply connects. Only a client OCCUPYING the one instance makes `ConnectAsync` wait out its deadline on a pipe that exists. New rig **`tools/verify/aobmaker_pipe_busy.py`**: one server instance at `\\.\pipe\AOBMakerCEBridge`, occupied by the rig's own client, with the name's presence in `\\.\pipe\` printed as an independent witness. No CE running, no game. Each ⟳ (toolbar, `RefreshAobMakerCommand`) was isolated by its line offset in `Logs\UE5DumpUI\init-0.log`. **GREEN, the fixed AOT `dist\UE5DumpUI.exe`** (55.0 MB, sha `9001845c`, build 3546). **(2) absent:** `[DBUG] AOBMaker bridge: no server on \\.\pipe\AOBMakerCEBridge within 2000 ms (Cheat Engine not running, or the AOBMaker plugin is not loaded)`. **(1) busy** (rig holding, name listed): `[WARN] AOBMaker bridge: \\.\pipe\AOBMakerCEBridge EXISTS but no instance was free within 2000 ms — another client holds it (a second Cheat Engine with the AOBMaker plugin, or another tool)`, with NO DBUG line for that click. That is also the first real execution of `PipeExists`, which both unit tests replace through the seam. **Released:** the DBUG line again, so the WARN tracks the pipe's existence and is not a latch. **RED, the pre-fix UI** (`git archive 62f1596b^`, `dotnet build` into `out\`, `UE5DumpUI.dll` sha `1522461a`), installed over the backed-up `dist\` for this arm only. Busy pipe, name listed → `[DBUG] … no server … (Cheat Engine not running, or the AOBMaker plugin is not loaded)`: the misleading line. `dist\` restored and verified: 16 files, 0 mismatches, `UE5DumpUI.exe` sha `9001845c`. `ui-options.json` restored. ⚠ Two observations, neither a defect of the fix. **(a)** The user-facing status reads *"AOBMaker plugin not detected — open Cheat Engine with the AOBMaker plugin loaded"* in BOTH the busy and the absent case (`MainWindowViewModel.cs:3114`); only the log line was fixed, so a user holding a second CE is still told to open CE. ✅ **Fixed 2026-09-22 as `[W1-PIPEBUSY-STATUS]`** (the raised-findings table below). **(b)** When that status text appears, it widens the toolbar and moves ⟳ from about x 444 to x 658 (in the 1389-wide frame). A click aimed at the old spot opened the Address dropdown. One click ON ⟳ (its tooltip was showing) logged no probe at all; the next click did. Not investigated further. | CE ×2 + UI |
| L73 | `[P8-BOOKMARK-TIP]` | A game and the UI, in Live Walker:
1. Bookmark object A into slot 1.
2. Navigate to object B, then ★ and slot 1 again.
3. Hover slot 1. It names B, and a click goes to B. ✅ **PASSED 2026-09-23 — RED → GREEN.** DumperTest **Shipping 5.4**, `dist\UE5Dumper.dll`, PE `87824811081DA000`. No `Bookmarks\bookmarks.87824811081DA000.json` existed beforehand, so step 1's save went into an EMPTY slot and step 2's was the true → true re-save the fix is about. A = `UWorld ThirdPersonMap` (Start from GWorld); B = its `PersistentLevel` (the row's → button). **GREEN** (AOT `dist\UE5DumpUI.exe`, sha `200ac919`, HEAD's `ui/`): (statuses and labels read from screenshots) ★ + slot 1 on A → *"Bookmark 1 saved"*, label `ThirdPersonMap`, and the tooltip read *"Jump to bookmark 1: UWorld :: ThirdPersonMap / 0x261ADA09BA0"*. On B, ★ + slot 1 again → *"Bookmark 1 saved"*, label `PersistentLeve..`. Start from GWorld, then slot 1 → *"Bookmark 1 loaded"*, header `Level PersistentLevel`. A second click on slot 1 (no reflow) then opened the tooltip, which read **"Jump to bookmark 1: Level :: PersistentLevel / 0x261A58C5480 / Click to restore this view (object, selected rows, scroll)."**, i.e. B at B's address. `view-0.log`: `Bookmark saved slot=0 addr=0x261ADA09BA0 name=ThirdPersonMap`, then `Bookmark saved slot=0 addr=0x261A58C5480 name=PersistentLevel`, then two `Bookmark loaded slot=0 addr=0x261A58C5480 … full=True`. That log has one `Bookmarks loaded for pe=` line (08:17:21) and no clear between the re-save (08:18:06) and the reading (08:21:30), so no hydrate or clear raised the tooltip there: only the fix's `RefreshTooltip()` could have. **RED** (the pre-fix UI, `git archive ca825c36^` → `dotnet build`, run from `dist\` via `dist_swap.py` because the grant is by exe path; a fresh game process): the same sequence. A saved (`0x2129FBF9BA0`), tooltip on A. The re-save on B → *"Bookmark 1 saved"*, and the label repainted to `PersistentLeve..`. But the tooltip that opened right after it still read **"Jump to bookmark 1: UWorld :: ThirdPersonMap / 0x2129FBF9BA0"**. After Start from GWorld, slot 1 → *"Bookmark 1 loaded"*, and the header went to `Level PersistentLevel`. The log says `Bookmark loaded slot=0 addr=0x2129FE3BD80` (B). **A click on slot 1 then showed the SAME stale A tooltip. The click goes to B while the hover names A: the recorded defect exactly.** ⚠ **How the tooltip was read, and why that is sound.** In this session, hovering alone never opened a tooltip anywhere in the bookmark bar on the green build, not even ★'s static one. (Hover alone was not re-tried on the red build.) Refresh and Start from GWorld did show theirs on hover. The slot tooltips opened only right after a click landed on the slot. So each reading is the tooltip that opened after a click on slot 1. A LOAD click raises nothing on `TooltipText`, so the text it shows is exactly what the re-save left. It is raised only by a save (the `IsOccupied` flip at `LiveWalkerViewModel.cs:3865` and, since the fix, `RefreshTooltip()` at `:3868`), a clear (`:4350`), and the restore of persisted slots on connect (`:4505`). The cause of the hover-only failure is not identified. It is not position: it persisted with the Object Tree collapsed and the bar moved left. Cleanup: green used ✕ (*"All bookmarks cleared"*), and an `ls` right after showed only the two older bookmark files. Red used right-click → *Clear this bookmark*, which left an empty `bookmarks.87824811081DA000.json` (`"slots": []`) that did not exist before this session; it was removed. `dist\` restored and verified (16 files, 0 mismatches, `UE5DumpUI.exe` `200ac919`); `ui-options.json` restored. Game and UI closed. | a game + UI |
| ✅ L78 | `[A2-CABI-TELEPORT-PARENTREL]` | Done `[LIVEPASS-2026-12-30]`. Was: CE and a game with a vehicle or mount.
1. With the pawn attached, force the world read to fail if possible. `UE5_TeleportGetPoseEx` fills the pose and sets the int32 flag buffer to 1.
2. On foot, the flag reads 0.
3. Save a marker while attached. `UE5_TeleportGetMarkerEx` returns the same flag.
4. The three original getters still return the same values as before. ✅ **STEPS 1-3 PASSED 2026-09-23, RED → GREEN, on a MANUFACTURED attachment** (DumperTest has no vehicle or mount, so this uses L27/L37's recipe). **STEP 4 PASSED for GetPose and GetMarker.** GetLast/GetLastEx were exercised only on their empty-slot path (rc -6). The optional jump step that fills the "last" slot was not run, so GetLastEx's copy of the last slot's flag (`Frieren.cpp:1393`) is not live-verified. Rig: `tools/verify/l78_parentrel_arm.py`. It reads `K2_AttachToActor`'s layout from `walk_functions` on `/Script/Engine.Actor` (`parms_size=21`: `ParentActor@0/8, SocketName@8/8, LocationRule@16/1, RotationRule@17/1, ScaleRule@18/1, bWeldSimulatedBodies@19/1, ReturnValue@20/1`). It attaches the live `BP_ThirdPersonCharacter_C` to a live `StaticMeshActor` with KeepWorld ×3 and weld 0 (`result_hex …0101010001`, **ReturnValue 1**). Then `degrade` sends `set_invoke_timeout {timeout_ms:200, persist:false}` and suspends ONLY the process main thread. CE (UI closed, `openProcess`) calls each getter through `executeCodeEx`. The six pose doubles are pre-filled with -12345 and the flag with `0x7777`. **GREEN** (`dist\UE5Dumper.dll` sha `f0ad99a0`, build 3546; pid 30004; logs `init`/`pipe`/`scan-20260923-151444.log`, `offsets-20260923-151210.log`, `walk-20260923-151431.log`). The degrade was confirmed by effect: `get_diagnostics` read `liveness=stalled responsive=False`, and `hook_fire_count` stayed at 5040 across two reads 2 s apart while the pipe kept answering. *Control A* (attached, thread running): the pipe pose read source `raw` before the attach and `invoke` after it, both at (900.000, 1110.000, 92.013), with no `parent_relative` key. `UE5_TeleportGetPoseEx` → `r=0`, that pose, **flag `0x0`**. **Step 1** (attached + degraded): the pipe said `source raw, parent_relative true, (30.0, 31.714, 284.025)`. `GetPoseEx` → `r=0 pose=[30.000 31.714 284.025 0.000 0.000 0.000] map=[ThirdPersonMap]` **flag `0x1`**, in 203 ms (the 200 ms invoke timeout). walk `:68` logged `Teleport: attached pawn but K2_GetActorLocation failed — falling back to RelativeLocation (parent-relative!)`. **Step 3**: `teleport_save_marker {slot:1}` while degraded replied `parent_relative: true`, and walk `:79` logged `Teleport: marker 1 saved from a PARENT-RELATIVE read -- its pose is not world coordinates`. `GetMarkerEx(1)` → the same pose, **flag `0x1`**. **Step 2**: after `resume-tid` (thread responsive again, still attached), `GetPoseEx` → (900.000, 1110.000, 92.013), **flag `0x0`**, so the flag tracks the degradation, not the attachment. After `K2_DetachFromActor` (KeepWorld ×3), on foot, the flag was `0x0` again. Marker 2, saved on foot, reads flag `0x0`, while `GetMarkerEx(1)` still reads `0x1` (stored). **Step 4**: in green (same build), each original returned what its Ex twin did in every state. Against the pre-fix build, red's `GetPose` and `GetMarker(1)` gave the same relative pose in the degraded state, and `GetLast` the same -6 on an empty slot. The other states rest on the code: `46b0f7b7` only adds `Frieren.cpp:1357-1395` and leaves the original bodies (`:1307`, `:1328`, `:1348`) untouched. `GetLast`/`GetLastEx` both returned `4294967290` (= -6, `TP_ERR_EMPTY_MARKER`, `Wirbel.h:27`) and left the six pose doubles at -12345. `GetLastEx` still wrote its flag to `0x0`, because the Ex getters write the flag on every path (`Frieren.cpp:1393`); the map buffer carried no sentinel. ℹ `executeCodeEx` returned RAX: CE's x64 stub does `mov [result],rax` (`LuaHandler.pas:11804`, `:11867` in the local CE clone). Its low 32 bits are the int32 rc: 0, and `0xFFFFFFFA` = 4294967290 = -6. The upper half was zero here but is not ABI-guaranteed, so a caller must sign-extend the low 32 bits. This contradicts `Frieren.h:189-190` ("executeCodeEx cannot retrieve these return values"), a stale-comment residual. **RED**: `out\staged\l78-no-ex-getters` (spec `tools/verify/staging/l78-no-ex-getters.json`: `46b0f7b7` reversed under `dll/src`, staged at `8fc814a4`; sha `c784c3c2`; pid 24728; logs `init`/`pipe-20260923-151637.log`, `scan`/`offsets-20260923-151539.log`, `walk-20260923-151617.log`). Its build banner is byte-identical to green's (`3546 439c990b-dirty`, since a staged DLL keeps HEAD's build number), so the `Module identity` path and the sha name it. `dll/` is unchanged in git from `439c990b` (the green build) through `8fc814a4` to HEAD. The two export tables differ by exactly `UE5_TeleportGetPoseEx`/`GetMarkerEx`/`GetLastEx`. The same attach (ReturnValue 1, parent `0x1716B9D68C0`) and marker-1 save followed. The degrade was confirmed by the rig's single post-suspend read (`stalled`, `responsive=False`) and by the 200 ms invoke timeouts in red's pipe log; the 2 s frozen-count pair was taken in green only. The pipe still said `parent_relative: true`, and walk logged both WARNs: the DLL knew. In CE, **`UE5_TeleportGetPoseEx`, `GetMarkerEx` and `GetLastEx` were NOT EXPORTED.** `UE5_TeleportGetPose` → **`r=0 pose=[30.000 31.714 284.025 …]`** and `GetMarker(1)` → **`r=0`**, the same relative pose, with nothing marking it as relative. To the three decimals the CE script prints, these are the numbers green's `GetPose` returned in the same state. A C ABI caller therefore saw a successful read of numbers indistinguishable from world coordinates. That is the defect. (Red's `GetPose` took 3,032 ms against green's 203 ms. The red DLL's own part was about 200 ms: walk 15:16:17.656 → .858, the invoke timeout. So the extra ~2.8 s passed on the CE side before the export ran, during this process's first `executeCodeEx`, outside the code under test.) Cleanup: `heal` resumed the thread in both arms. In the green arm, `restore` sent `set_invoke_timeout {timeout_ms:0}`, which clears the override because persist defaults to true (`Fern.cpp:1864`). The reply was `invoke_timeout_ms 5000` (the default) with `persisted true`, and `scan-20260923-151444.log` logged `HintCache: Cleared invoke timeout override for PE=87824811081DA000` (15:14:44.569). The red arm's 200 ms was `persist:false`, which never reaches `Flamme::SaveInvokeTimeout` (`Fern.cpp:1872`), so it needed no restore and died with pid 24728. `87824811081DA000` is the repackaged Shipping exe; the plan's `09FF6E55081C9000` is the old build. It holds no `invokeTimeoutMs`. The clear removed its empty `invokeTimeoutMsAt` key, and a later UI session re-added it as `""` at 15:23:46, which is harmless. The only persisted timeouts in the cache are on other hashes and predate this run: `68FD6FDE09BAD000`=6000 (2026-05-10), `6A7EA60310F17000`=5000 (2026-08-20), `6A8AA8DF10F1F000`=60000 (2026-08-24). Games and CE killed. | CE + a vehicle/mount game |
| L79 | `[W4-HEXSORT]` | A game and the UI:
1. Sort each Address column (Instance Finder's instances, container matches and fields; Live Walker's field Address and Ptr, Find Refs' Owner Addr and Functions' Address; Class / Struct's field Address) on a result set that mixes 12- and 13-character addresses. The order is numeric.
2. The Hex column still sorts as text, which is memory order. 🟡 **2026-09-23 — step 1 RED → GREEN on the two address columns that could be made to invert: Live Walker `[Ptr]` and Live Walker Functions `Address`, both through MANUFACTURED low-address copies. Step 2 GREEN (Hex stays text; the pre-fix build shows the same order on the Live Walker copy). The other six address columns CANNOT FAIL on this machine's data: measured and recorded, not passed.** *Pre-flight* (pipe, UI closed, DumperTest Shipping 5.4): every address was 11 hex digits, with no text-vs-numeric inversion anywhere. On game 1, after `Spawn_Holders(4096)` (28,612 objects), that covered Instances `DumperTestHolder` (4,100), an `Actor` substring search (250), the actor's `[Ptr]` fields (6), `SpawnedHolders` and `Children` element pointers (4,096 each) and the class's 34 UFunctions. On a later un-inflated game (24,516 objects) it covered Find Refs to the actor (4 owners: `DumperTestSubsystem` and 3 `DumperTestHolder`s) and the class's 181 FField addresses (walk_class). The first probe had read the wrong keys for those two surfaces (`references` and `class.fields`), so they were measured again. Games 2-4 were not inflated; the copies need no holders. The inverting shape (a SHORTER address with a LARGER leading digit, e.g. 10 digits `0x7A…` against 11 digits `0x1…`/`0x2…`) never occurs naturally here. *Fixture* (`tools/verify/l79_lowclone.py`; the runs used `7dcf3384` + `31443a71`, and the rig was hardened afterwards in `34f38bc4` and smoke-tested): `make` copies the live DumperTestActor (2,800 bytes) to a fixed 10-digit address, `0x7A00000000`. It points the copy's `Table_Small` at the copy itself, so the `[Ptr]` column holds five 11-digit pointers and one 10-digit pointer. `make --funcs` also copies the UClass to `0x7A00002000` and the head of its `Children` chain (`V8_RemoveOneTableRow`) to `0x7A00003000`, and points the class copy's `Children` and the actor copy's `ClassPrivate` at them. The Functions grid then lists the same 34 functions, one at a 10-digit address. The game never references the copies, and the rig never writes the live actor. `predict` printed each expected order before every UI run, and `release` freed the copy after each. **GREEN** (AOT UI `b1ea2660`). Live Walker → Go `0x7A00000000` (walks as `DumperTestActor_0`, 181 fields). *`[Ptr]`* (game 1): ↑ put the 175 empty cells first (0 numerically, "" as text: first in both orders), then (ctrl+End) `Table_Small 0x7A00000000`, `StealthComp 0x2784291CF40`, `Opt_Obj 0x27856754A80`, `Del_Unicast 0x278671D9A00`, `Table_Big 0x2786C9813C0`, `Payload 0x2786DFB7AE0`. ↓ rows 1-5 were `Payload 0x2786DFB7AE0`, `Table_Big`, `Del_Unicast`, `Opt_Obj`, `StealthComp`. Both are numeric, as predicted. *Functions `Address`* (game 3, `--funcs`): ↑ rows 1-3 were `V8_RemoveOneTableRow 0x7A00003000`, `V8_RebuildBigTable 0x1E4E17790E0`, `V1a_ShrinkContainers 0x1E4E17791C0`; ↓ rows 1-3 were `A9_BuildDeepContainers 0x1E4E177ACE0`, `AD4_GetContestWrites 0x1E4E177AC00`, `AD4_SetDamageContention 0x1E4E177AB20`. Both are numeric, as predicted. *Step 2, Hex* ↓, on both the Live Walker copy and Instance Finder's fields grid for the live actor `0x278671D9A00`: rows 1-2 `InvokeGate_LastArrayData` / `InvokeGate_LastLabelData` (`FFFFFFFFFFFFFFFF`); rows 3-8 the six `FFFFFFFF` int32s (`RayTracingGroupId`, `InvokeGate_LastArrayNum`, `…LastDelegateBound`, `…LastHead`, `…LastTail`, `…LastLabelNum`); then `U8_Max` `FF` (255), `I8_Neg` `FB` (-5), `I64` `F7A6C028989D1F00` (8899001122334455), `bActorEnableCollision` `CB`, `I16` `C7CF` (-12345). That is memory-order text. By value, `I64` would lead the list; by a numeric parse of the hex, it would be row 3. **RED** (the pre-fix UI, `git archive af8f8c0b^` → `dotnet build`, run from `dist\` via `dist_swap.py`; HEAD's DLL injected from a byte copy in `out\`; each red arm had its own fresh game and a fresh copy at `0x7A00000000`). The red UI is a non-trimmed `dotnet build`. Both columns are binding-rooted, so the pre-fix default (culture-aware string) sort is the same as it would be in a trimmed build. *`[Ptr]`* (game 2): ↑ tail `StealthComp 0x1CC93D1D0C0`, `Payload 0x1CCB7B18440`, `Del_Unicast 0x1CCB8709A00`, `Table_Big 0x1CCBA7B0F40`, `Opt_Obj 0x1CCBC6ADC40`, **`Table_Small 0x7A00000000` LAST**. ↓ row 1 was **`Table_Small 0x7A00000000`**, then `Opt_Obj`, `Table_Big`, `Del_Unicast`, `Payload`. *Functions `Address`* (game 4): ↑ rows 1-4 were `V8_RebuildBigTable 0x1954BB690E0`, `V1a_ShrinkContainers`, `V1a_GrowContainers`, `Spawn_RecycleChurn`, with the 10-digit row absent from the top; ↓ row 1 was **`V8_RemoveOneTableRow 0x7A00003000`**, then `A9_BuildDeepContainers 0x1954BB6ACE0`, `AD4_GetContestWrites`, `AD4_SetDamageContention`. That is hex TEXT order, exactly as predicted. *Hex* ↓ on the Live Walker copy was identical to green; the red arms did not open Instance Finder. So Hex is text order before and after the fix, as intended. **Cannot fail on this data (6 of 8 columns):** Instance Finder instances `Address` (real objects only, all 11-digit); Instance Finder container-match `Owner Addr` (owners are GObjects entries, like Instances; a lookup normally returns ≤ 1 row, capped at 16); Instance Finder fields `Address` and Live Walker field `Address` (FieldAddress = base + offset, one length per object; on the copy, all `0x7A00000000`–`0x7A00000AEx`, 10 digits); Find Refs `Owner Addr` (4 owners, all 11-digit); Class / Struct field `Address` (181 FFields, all 11-digit; the tab also has no address entry point for a copied class, so the rig cannot manufacture one). All eight columns wire `DataGridSortComparers.Hex`, and `DataGridSortWiringTests` rule 4 fails if any of them loses its Hex entry. Rule 4 does not check the row type or the accessor inside the lambda (both read by eye and correct), and it does not check that FindControl finds the grid at runtime. `DataGridSortComparersTests` pins each new accessor's parse. The live proof covers two grids (`FieldGrid`, `FunctionGrid`) and two accessors (`PtrAddressValue`, `FunctionInfoModel.AddressValue`). Cleanup after each arm: the copy was released; `dist\` restored (16 files, 0 mismatches, `UE5DumpUI.exe` `b1ea2660`); `ui-options.json` restored (sha `729f2848`); game and UI closed. | a game + UI |
| L85 | `[W5-OFFSETS-MAILBOX]` | **CE:** with the DLL injected into a game whose scan log says `validated=yes`, run `getOffsetsVerdict()` in CE's Lua Engine: `true, ""`. Then on a game whose offsets fall back (or before any scan, in proxy mode): `false` plus the reason, and `probe-not-run` when nothing has probed yet. Against a contract-4 DLL the same call says `dll-too-old`, never `measured`. ✅ **ARM 3 ("offsets fall back") PASSED 2026-09-23, GREEN only for now, in the same launches as L69 step 2.** "A game whose offsets fall back" has no live fixture here, so the elemsize give-up was staged: `out\staged\l69-l85-unmeasured-elemsize`, sha `f55d1745`, pid 39940, named by its `Module identity` line (see L69). The CE-free cross-check came first: `mailbox_poke` as a library with cmd=16 printed `result=0 reason=[unmeasured:elemsize] in 6 ms`, then `5 ms`, at 07:51:14. Then HEAD's helper was loaded by `dofile(scripts\ue5_invoke_helper.lua)` into a FRESH CE. `getOffsetsVerdict` was nil before the dofile, so no older closure survived the `:899` guard. `getOffsetsVerdict()` → **`false [unmeasured:elemsize]`** twice (16 ms, then 0 ms) at 07:51:50. That equals `get_offsets`' `fallback_reason` and the C ABI's reason. `pipe-20260923-075150.log` holds one `Mailbox: OFFSETS_VERDICT -> measured=0 reason='unmeasured:elemsize'` line per call (`:11`/`:13` for the two pokes, `:15`/`:17` for the helper's calls). ℹ In L69's RED process (pid 18664: export removed, CMD 16 intact) the helper still answered `false [unmeasured:elemsize]` (31 / 16 ms; `pipe-0.log:11`/`:13`), so the mailbox half does not depend on the C ABI export. ⬜ **This arm's red is deferred to arm 4.** A DLL without CMD 16 (pre-`389d76bb`, contract 4) behaves like arm 4's build-3262 contract-2 DLL, which, like any pre-5 DLL, lacks that command. Until arm 4 runs, arm 3 is green-only. ⬜ **Arms 1, 2 and 4 remain** (plan S9 #1, S13, S4 #4). ✅ **ARM 4 (the old DLL) PASSED 2026-09-23. It also stands in for arm 3's red.** DumperTest **Shipping 5.4**, fresh process (pid 28108), `inject.py --dll out\oldcontract\UE5Dumper.dll` (sha `f28b3163`). Its own first line proves which DLL answered: `Logger started | build: 1.0.0.3262 05a9af58-dirty (Release, 2026-08-17T12:28:24)`. Its `g_mailboxContract` read magic `43354555`, current **2**, min 1, and it exports no `UE5_GetOffsetsVerdict`. ⚠ **The old DLL did not scan on injection.** It logged `DllMain ProxyStart: proxy DLL mode — starting pipe server only (no scan)`. At `05a9af58` every non-idle mailbox command first runs `EnsureInitialized`, which auto-calls `UE5_Init` and then tests only whether GObjects and GNames were resolved. So a successful first auto-init decides every later answer (`-1`); a failed one is retried on every command. To keep that ~1 s init out of the helper's 10 s budget, a CE-free cmd=16 went first: `mailbox_poke` as a library, with the mailbox resolved from THIS DLL's export RVA, not dist's. It printed `result=-1 err='Unknown command'` in 1095 ms. The DLL logged `Mailbox: auto-initializing (UE5_Init)...`, `UE5_Init: Complete (UE504, … Objects=24516)` and `Mailbox: error=-1 msg='Unknown command'` (`05a9af58:dll/src/Mimic.cpp:336`, its `default:` case). A second poke answered the same in 5 ms. **Then HEAD's helper**, loaded by `dofile(scripts\ue5_invoke_helper.lua)` into a FRESH CE (`getOffsetsVerdict` nil before the dofile): `getOffsetsVerdict()` → **`false [dll-too-old]`** twice, in 15 and 16 ms, never `true`. The DLL logged one `received cmd=16` / `error=-1 msg='Unknown command'` pair per call, and left the mailbox at `status 1, result -1, errorMsg 'Unknown command'`. (A first probe in this CE stopped on an error in my own script before the dofile and sent nothing: `pipe-0.log` holds exactly the two poke pairs and the two helper pairs.) The build-3262 DLL is contract 2, not the row's contract 4. It stands in for any pre-5 DLL, since none of them has CMD 16 (plan note (b)); `389d76bb` is the only commit that adds it. **As arm 3's red, it is a stand-in, not the same fixture.** This process's offsets were MEASURED (`[SUMMARY] DynOff: … validated=yes`), not the staged elemsize give-up. But a pre-5 DLL answers cmd 16 from its `default:` case before reading any offsets state, so no fallback reason can reach CE through the mailbox, whatever the offsets. It can only say `dll-too-old`, as here, or `dll-not-initialised` if its auto-init leaves the globals unresolved; never measured, never a reason. Arm 3's contract-5 DLL answered `false [unmeasured:elemsize]`. ⬜ **Not reached: `dll-not-initialised` (-10).** It needs an auto-init that leaves GObjects or GNames unresolved: a game this DLL cannot scan, or (inferred from source, not attempted) a call that lands before the engine is up. `UE5CEDumper.%COMPUTERNAME%.json` was backed up first, because the old DLL re-stamped this PE's entry (`scanCount` 30 → 31, `lastScanUtc`, and `versionDetectRev` 7 → **5**, its own logic rev). It was restored byte-exact afterwards (sha `6bd17d28` before and after). Game and CE killed. ⬜ **Arms 1 and 2 remain** (plan S9 #1, S13). ✅ **ARM 1 (`validated=yes` → `true, ""`) PASSED 2026-09-23, GREEN, in the same process and CE session as L69 step 1.** It re-records, as its own check, what L88 had observed as a side effect (L88 row, pid 28068: `true` with an empty reason, `measured=1 reason=''`). DumperTest **Shipping 5.4**, pid 55044. `inject.py` injected dist's build 3546 (`439c990b-dirty`; no commit in `439c990b..HEAD` touches `dll/` or `scripts/`) from `out\l60_distcopy` (sha `f0ad99a0`, byte-identical to `dist\UE5Dumper.dll`). `init-20260923-144956.log:18` reads `[SUMMARY] DynOff: … validated=yes`. `getOffsetsVerdict` was nil before `dofile(scripts\ue5_invoke_helper.lua)` and a function after it. The CE state had loaded only `ue5_dissect.lua`, which sets none of the helper's guarded globals, so the `:899` guard could not keep an older closure. `getOffsetsVerdict()` → **`true` and `""`** twice (15 ms, then 16 ms by CE's `getTickCount`, i.e. one tick each; the DLL received the two calls 8 ms apart). `pipe-20260923-145406.log:5`-`:8` (pid 55044's pipe log, archived; the live `pipe-0.log` now belongs to a later process) holds one `Mailbox: received cmd=16` / `Mailbox: OFFSETS_VERDICT -> measured=1 reason=''` pair per call, at 14:51:28.193 and .201. They are the only mailbox traffic before the L69 watcher's first poll (`:9`, 14:51:59). The C ABI agreed (`UE5_GetOffsetsVerdict` → `r=1`). **Red: by source, plus a stand-in for the DLL half.** At `389d76bb^` nothing in the tree mentions `getOffsetsVerdict` (`git grep` → 0 matches; `389d76bb` adds it to `scripts/ue5_invoke_helper.lua`), so the pre-fix call would raise a nil-call error, not answer. This is inferred from source, not run. For the DLL half, arm 4 stands in: HEAD's helper against a DLL with no CMD 16 (build 3262, contract 2, pid 28108; its offsets were also `validated=yes` on Shipping 5.4) got `-1 'Unknown command'` and returned `false [dll-too-old]`, never `true`. It is a stand-in, not `389d76bb^`'s contract-4 DLL. Arm 3 shows that the same helper follows the DLL's verdict rather than defaulting to `true`: on the staged elemsize DLL it returned `false [unmeasured:elemsize]`. ⬜ **Arm 2 remains** (plan S13). ✅ **ARM 2 ("before any scan, in proxy mode" → `probe-not-run`, then `true` after the scan) PASSED 2026-09-23, GREEN.** `b5_mailbox_race.py stage` built `D:\ZZProxyB5\DumperTest`: DumperTest **Development**, 62 files hardlinked, plus a real copy (`shutil.copy2`) of `dist\proxy\version.dll` (2,977,792 bytes, sha `b18b2f6a`, unchanged since 09:08:50). It was launched through that tree with the house args (pid 51604). pid 51604's logs are archived; the live `-0.log` files now belong to a later process. `init-20260923-164213.log:1` reads `build: 1.0.0.3546 439c990b-dirty (Release, 2026-09-23T01:08:46)`, the same build as arm 1 (no commit in `439c990b..HEAD` touches `dll/` or `scripts/`). `:3` reads `Module identity: VERSION.dll \| … path: D:\ZZProxyB5\DumperTest\DumperTest\Binaries\Win64\VERSION.dll`, and `:5` **`DllMain ProxyStart: proxy DLL mode — starting pipe server only (no scan)`**. In a FRESH CE, attached with `openProcess`, `getOffsetsVerdict` was nil before `dofile(scripts\ue5_invoke_helper.lua)` and a function after it. At 16:41:47, `getOffsetsVerdict()` → **`false`, `probe-not-run`** twice (15 and 16 ms by CE's `getTickCount`). `pipe-20260923-164225.log:5-8` logged `Mailbox: received cmd=16` / `Mailbox: OFFSETS_VERDICT -> measured=0 reason='probe-not-run'` per call. The command is init-exempt (`Mimic.h:513-515`): the gate at `Mimic.cpp:343` skips `EnsureInitialized`, whose `Mailbox: auto-initializing (UE5_Init)...` line is `Mimic.cpp:493`. None of pid 51604's four logs has that line, and the only `UE5_Init: Starting initialization...` (`init-20260923-164213.log:10`) is at 16:42:09.702, the same millisecond as the `trigger_scan` below and 22 s after the two queries. Then `pipe_client.py trigger_scan` returned `started: true` (pipe `:13` `trigger_scan: Starting async engine scan...`). `get_object_count` (pipe `:20`, 16:42:13.143) printed 25,250, matching init `:15` `UE5_Init: Complete (UE504, … Objects=25250)`; init `:18` reads `DynOff: … validated=yes`. ℹ That scan was a warm, hint-path scan: `scan-20260923-164211.log:4` loaded hints for PE `6AB277A910F2A000`, `:22`/`:60`/`:68` are hint HITs for all three globals, and `:84` saved the record (scan #7). The hint cache was not backed up or restored. The plan's PE `6AAB48B710F29000` is stale; the Development package was repackaged 2026-09-22 20:42. The same CE state (helper already loaded) then gave `getOffsetsVerdict()` → **`true`, `""`** twice (15 and 16 ms, 16:42:25), and pipe `:23`/`:25` logged `measured=1 reason=''`. No CE-free `mailbox_poke` cross-check was run in this arm: the pipe log holds exactly the helper's four cmd=16 pairs (`:5`-`:8`, `:22`-`:25`). The mailbox's `initState` read 2 (`INIT_READY`) at both samples. In proxy mode `ProxyStart` publishes READY as soon as `UE5_StartPipeServer` returns (`Heiter.cpp:119-125`; `init-20260923-164213.log:7`, 16:40:47.302), with no scan. That contradicts `Mimic.h:289`'s "init finished AND the pipe server is up", and `trigger_scan` never writes the field, so `initState` does not tell the arms apart; the verdict does. **Red: by source plus stand-ins, not a `389d76bb^` run.** At `389d76bb^` nothing in the tree mentions `getOffsetsVerdict` (`git grep` → 0 matches), so the pre-fix call would raise a nil-call error; this is inferred, not run. The DLL half has two parts. (a) The answer: a pre-5 DLL has no CMD 16, so it can only say `dll-too-old` or `dll-not-initialised`, never `probe-not-run` (arm 4: `false [dll-too-old]`). (b) No auto-init: at `389d76bb^`, `CommandRequiresInit` exempts only `CMD_FOREGROUND` (`389d76bb^:dll/src/Mimic.h:498-500`), so in this arm's no-scan state the query itself would run `UE5_Init` first (`389d76bb^:dll/src/Mimic.cpp:333`, `:480`). Arm 4 observed exactly that on its no-scan build-3262 DLL: its first cmd=16 (a CE-free `mailbox_poke`, not the helper) logged `Mailbox: auto-initializing (UE5_Init)...` and `UE5_Init: Complete (... Objects=24516)` before `-1 'Unknown command'` in 1095 ms. The helper's `dll-too-old` came after that auto-init, so it is not itself a before-any-scan red. Both parts are stand-ins: that DLL is contract 2, not 4. Game and CE killed; `b5_mailbox_race.py clean` removed `D:\ZZProxyB5`. ⚠ The hardlinked `Saved\Logs\DumperTest.log` carried the staged game's UE log into the corpus package. It is now `…\Development\Windows\DumperTest\Saved\Logs\DumperTest-backup-2026.09.23-08.41.56.log` (`Log file open, 09/23/26 16:40:47`, `Base Directory: D:/ZZProxyB5/…`), which `clean` does not undo. ✅ **All four arms are done: ROW CLOSED.** Arm 1 is green; its red is by source (no `getOffsetsVerdict` at `389d76bb^`) plus arm 4's stand-in for the DLL half. Arm 2 is green; its reds are the same source fact plus arm 4's first poke (auto-init, then `Unknown command`). Arm 3 is green on a staged verdict, since no live fixture falls back; its red is arm 4's stand-in. Arm 4 is the old-DLL arm, run on a contract-2 stand-in for the row's contract 4. ⬜ No arm reached `dll-not-initialised` (-10). | CE + a game + an old DLL build |
| L88 | `[A1-VERDICT-STALEMB]` | **CE: announce it first.** With the DLL injected, wedge the game thread (a loading screen, or a game that stops ticking unfocused) and call `getOffsetsVerdict()` in CE's Lua Engine until it times out. The NEXT `invokeUFunction(...)` must REFUSE with "the previous mailbox call timed out and the DLL is STILL holding the mailbox", not run. Once the game thread returns, the following call works without a re-inject. ✅ **CLOSED 2026-09-16 — the latch, both refusal branches and the self-clear, with three controls and a CORRECTION to this row's own first sentence.** DumperTest Shipping **pid 28068** (`launch_dumpertest.py shipping`), DLL `dist\UE5Dumper.dll` build **3546** injected by `scripts/UE5CEDumper.CT` — **one `DllMain` attach in the whole session** (14:44:40) and **0 `UE5_Shutdown`**, so nothing below is explained by a re-inject. The helper reached CE the SHIPPED way: UI *Tools → Inject Helper into Current CE Table* (*"Inject helper OK: ue5_invoke_helper.lua embedded"*) and then the generated scripts' own loader (`findTableFile` → `load` → `fn()`, `BakedScriptGenerator.AppendHelperLoader`), after which `invokeUFunction` / `getOffsetsVerdict` / `setDebugCamera` all read `function`. ⭐ **Which helper was loaded is proven BEHAVIOURALLY, and it has to be** — `UE5_INVOKE_HELPER_VERSION` is `'1.3'` in the pre-fix file as well, so the version string cannot tell them apart. The refusal below was raised **from `simpleMailboxCall`, a function that did not exist before `e009ec78`**, and the Lua error carries its own `:812` to say so. ⚠ It also mattered that CE was launched FRESH for this row: the helper defines its globals behind `if not getOffsetsVerdict then` (`:899`) and `if not setDebugCamera then` (`:854`), so loading the fixed file into a warm Lua state would have silently kept pre-fix closures and the run would have measured the old code while looking identical. ℹ **The exact gap this row fills:** `scripts/tests/invoke_helper_test.lua` DOES exercise `simpleMailboxCall` — its AA31 cases drive `setDebugCamera` for a `-1` result, a raise and a success control (`:567`, `:578`, `:589`) — but it has **no timeout/latch case** for it, and no test can run the CE helper's Lua at all. ⛔ **CORRECTION — the row's first step is NOT reproducible, and not by a near miss.** Wedging the game thread cannot make `getOffsetsVerdict()` time out: `HandleOffsetsVerdict` (`Mimic.cpp:1077`) answers out of `DynOff` state on the **mailbox polling thread** (`Mimic.cpp:454`, `PollingThreadProc`) and never reaches `GameThreadDispatch`. **Measured, not deduced:** with the thread demonstrably frozen (`liveness: "stalled"`, `responsive: false`, `hook_fire_count` pinned at 32336) three consecutive `getOffsetsVerdict()` calls returned `true` in **16 / 15 / 16 ms**. (A `setDebugCamera(2)` in the same batch returned `-1` in 31 ms, but ⛔ **that is NOT evidence either way and is recorded only so it is not mistaken for some**: the public wrapper maps any truthy argument to req=1, so it asked for ON rather than the query I had labelled it, and the DLL answered `Mailbox: SET_DEBUG_CAMERA req=1 -> state=-1` in the same millisecond it finished its instance lookups — it never dispatched, so the -1 has a cause of its own that this row does not establish.) The wrapper that CAN hold the mailbox is `invokeUFunction` on a **non-`Native|Static`** UFunction — the only one routed through `GameThreadDispatch` — and that is what was used: `DumperTestActor::Opt_SetObject` / `Opt_ResetObject`, flags `0x04020401` (BlueprintCallable|Public|Native|Final, **no** `FUNC_Static` `0x2000`), 0 params, each with an observable side effect on `Opt_Obj`. ⭐ **A SECOND precondition the row does not state, and it decides whether the latch can arm at all:** the DLL's dispatch timeout must EXCEED the Lua helper's. `ue5_invoke_helper.lua:132` `DEFAULT_TIMEOUT_MS = 10000`; `Stark.h:63` `kDefaultInvokeTimeoutMs = 5000`. **On shipped defaults the latch is unreachable**, which is control B. **CONTROL A — an unwedged invoke works** (and installs the hook): `ok=true ms=156`; DLL: *hook installed … validation OK — hook fired 176 times in 1500ms*, `invoke completed result=0`. **CONTROL B — the anti-vacuity one: at the DEFAULT 5000 ms, a frozen game thread does NOT arm the guard.** Two back-to-back invokes each returned `ok=false ms=5016` with `DumperTestActor::Opt_SetObject -> result=-5 (ProcessEvent returned -5)`, the DLL logged `GameThreadDispatch: invoke timeout (5000ms)` twice, and — the point — **the second call RAN rather than being refused.** So the refusal below is not something the helper emits after any failure. **CONTROL C — the wedge itself is proven by EFFECT, per `suspend.py`'s own header:** `hook_fire_count` frozen at 5368 across two reads with `ms_since_last_fire` climbing 2386 → 5467, **while the pipe kept answering** — i.e. the UE game thread was frozen and Fern/Mimic were not, which is what freezing the wrong thread would have broken. **THE DISCRIMINATOR.** `set_invoke_timeout 60000` over the pipe (`invoke_timeout_ms: 60000, game_thread_stalled: true`), thread still frozen: **(1)** `invokeUFunction(…'Opt_SetObject'…)` → `ok=false ms=10000`, *"Mailbox timeout after 10000ms -- the DLL took the command but did not finish it (**status=255**, no message from the DLL)"*. `status=255` is `STATUS_PROCESSING` — "took it and wedged" — exactly the branch `suspend.py`'s header says the THREAD verbs exist to reach, where a whole-process suspend gives `status=0` ("never picked this up") and measures nothing — and `status=255` is the only branch in which the DLL GENUINELY still holds the mailbox, which is what the refusal claims. ⚠ **Corrected 2026-09-16 by the adversarial review of this run:** an earlier draft of this row said the latch arms only from that branch, and that is FALSE. `simpleMailboxCall` latches on **any** `waitDone` failure (`ue5_invoke_helper.lua:827-834`, `if not ok_w then _ue5_invoke_stale_mb = mb; latched = true`), so the process-gone branch (`:490-493`) and the `STATUS_IDLE` "never picked this up" branch (`:498-501`) arm it too. That breadth is deliberate, not a defect — the code's own comment says *"The DLL MAY still own the mailbox"* and prefers a false refusal to a real overwrite. What this run measured is the `status=255` case; the other two arming paths are NOT claimed here. ℹ The trailing *"no message from the DLL"* is expected rather than a fault: the poller clears `errorMsg[0]='\0'` at pickup (`Mimic.cpp:301`) and only a FAILURE writes it, so `waitDone` substitutes that phrase (`:510`). **(2)** `getOffsetsVerdict()` → raised **in 0 ms**, verbatim: *`[string "--[[..."]:812: [ue5_invoke] the previous mailbox call timed out and the DLL is STILL holding the mailbox -- sending now would overwrite a command that is mid-flight. Wait for the game thread to come back (this clears itself once the DLL reports done), or re-inject.`* ⭐ The raised error carries **its own file:line, `:812`**, which IS `simpleMailboxCall`'s latched branch — so it cannot be mistaken for the plain-busy, dll-not-initialised or contract-mismatch siblings. **(3)** `invokeUFunction(…)` again → `ok=false` **in 0 ms** with the OTHER branch (`:583`): *"the previous invoke timed out and the DLL is STILL holding the mailbox -- sending now would overwrite the class/function/params of a call that is mid-flight…"* — note the row quotes the `:812` wording, but a following **invoke** gets the `:583` wording; both are correct, and a re-run that expects only one of them will misread the other as a failure. ⭐ **Independent DLL-side witness that neither refusal touched the mailbox:** between `GameThreadDispatch: enqueued invoke … waiting...` (14:51:51.332) and `invoke completed result=0` (14:52:30.863) the DLL logged **no `Mailbox: received cmd=` line at all**. The guard did not just print a warning — it sent nothing. **(4) Resume → the next call works, with no re-inject.** `suspend.py resume-tid` → the wedged invoke completed **39.5 s** after being enqueued (inside its 60 s budget); the next `invokeUFunction` returned `ok=true ms=62` and `getOffsetsVerdict()` `true` in 16 ms, i.e. the latch cleared itself by re-reading the mailbox. Clean witness that the call really executed: a FRESH `Opt_ResetObject` with nothing queued behind it flipped `Opt_Obj` from `DumperTestHolder_2147482481 (DumperTestHolder)` to `(unset)` — the earlier `-5` invokes had already drained, so this one is not laundered by the backlog. ⭐ **The pre-fix contrast, from `git show e009ec78^`:** `getOffsetsVerdict` set `_ue5_invoke_busy = false` unconditionally after its pcall and had no `_ue5_invoke_stale_mb` at all, so `invokeUFunction`'s guard (`if _ue5_invoke_busy and _ue5_invoke_stale_mb`) fell straight through, wrote className / funcName / params + `cmd = 4` **on top of the in-flight command**, waited the full 10 s and reported the WRONG diagnosis (*"the DLL never picked this up (stale g_invokeMailbox address? re-inject…)"*). So the measured **0 ms + stale-mailbox text + no DLL log line** discriminates against **~10 s + "never picked this up" + a mailbox overwrite**. ⬜ **Not exercised: the `-10` vs `-1` half of the same commit** — and not because it was skipped. `-10` is "DLL not initialized", and `Mimic.h:514` makes `CMD_OFFSETS_VERDICT` init-EXEMPT (`cmd != CMD_FOREGROUND && cmd != CMD_OFFSETS_VERDICT`), so a contract-5 DLL can never answer it; the branch exists for a **pre-contract-5** DLL and needs an old binary to stage. On this DLL `getOffsetsVerdict()` answered `true` with an empty reason, and the DLL logged `Mailbox: OFFSETS_VERDICT -> measured=1 reason=''`. ⚠ **MACHINE STATE, restored.** `set_invoke_timeout` PERSISTS per game (`Flamme::SaveInvokeTimeout` → `%LOCALAPPDATA%\UE5CEDumper\UE5CEDumper.<machine>.json`). It was cleared with `set_invoke_timeout 0` (→ `invoke_timeout_ms: 5000`) and the file re-read: **no `-Win64-Shipping.exe` row carries an `invokeTimeoutMs`.** Two unrelated `DumperTest.exe` rows (2026-08-20 / 2026-08-24) predate this run and were left alone. | CE + a game |

#### Batch plan — the inventory of 2026-09-11

**Source:** a 7-agent inventory of every open confirmed row: five region readers, a grouper and a
completeness critic.
- **Reconciliation:** every region reconciled EXACTLY with its recorded totals.
- **Total at inventory time:** 96 open rows (33 MED · 63 LOW). The staleness trio has since landed,
  and two residuals were filed. That leaves **95 − 3 = 92 open**, and derive it again before you
  quote it.
- ⚠ **Critic corrections applied:**
  - `[A3-PTR-NAV-REPAINT]` belonged IN the staleness bundle and was missed. It landed as that
    bundle's follow-up.
  - The two FP residuals are now filed (`[W2-POSEATTACH-QUIETPOLL]`, `[W2-TPREL-TRANSPORTS]`).
  - Two stale markers were fixed (`[W1-GATE-JSONDEFAULT]`, and the Order item 3 "A4 next").
- **Grouping:** by shape, with every recorded "land together / fix before" coupling kept. The full
  per-row fields are in the inventory JSON (session scratch); the durable facts are the rows
  themselves.

**MED batches, in fix order** (✅ landed · ⬜ open; CE = its live check needs Cheat Engine):

| batch | rows | CE |
|---|---|---|
| ✅ B01 same-object staleness | `[W1-CONTAINER-STALE]` `[P4-CONTAINER-BASE]` `[P4-PTRCLASS]` `[A3-PTR-NAV-REPAINT]` | |
| ✅ B02 edit pending | `[A4-EDIT-STALE-PENDING]` | |
| ✅ B03 nav stamp | `[A4-NAV-BACKFIRST-GRAFT]` | |
| ✅ B04 Parent crumb | `[A4-PARENT-CRUMB-VTABLE]` | CE |
| ✅ B05 bool mask end to end | `[A3-BOOL-NATIVE-NOWRITE]` `[A3-FIRE-STRUCT-BOOLMASK]` `[A2-STRUCT-PREVIEW-BOOLMASK]` | |
| ✅ B06 invoke Y11 gate | `[P3-INVOKE-Y11-CEFORM]` `[P3-INVOKE-STRUCT-FSTRING]` | CE |
| ✅ B07 UFunction tail 4.x | `[A2-UFUNC-TAIL-4X]` `[A3-CEFORM-4X-STALESLAB]` | CE |
| ✅ B08 TOptional | `[A2-TOPTIONAL-INTRUSIVE]` | |
| ✅ B09 proxy deploy | `[A3-DEPLOY-CANCEL]` `[A3-RADIO-MIDDEPLOY]` | |
| ✅ B10 coord library | `[A1-COORD-RESURRECT]` `[A1-COORD-BACKUP]` | |
| ✅ B11 console re-invoke | `[W3-CONSOLE-REINVOKE]` | |
| ✅ B12 snapshot enum | `[P3-SNAPNUM-ENUM]` then `[W2-GROUPMATCH-ENUM]` | |
| ✅ B13 group width | `[W2-ORDEN-FINDENTRY]` `[W2-GROUPMATCH-WIDTH]` `[A4-AB4-UINT64]` | |
| ✅ B14 Class Pivot session gate | `[W1-PIVOT-SESSION]` + register `check_session_gate` | |
| ✅ B15 SPC join mode | `[W1-SPC-JOINMODE]` | |
| ✅ B16 pivot array fields | `[W1-DISCOVER-ARRAY]` `[W1-ARRAYCOUNT]` | |
| ✅ B17 related race | `[W4-RELATED-RACE]` (before B26) | |
| ✅ B18 lookup filter | `[W4-LOOKUP-FILTER]` | |
| ✅ B19 bookmark DataTable | `[W4-BOOKMARK-DT]` | |
| ✅ B20 batch method | `[W3-BATCH-METHOD]` | |
| ✅ B21 teleport card text | `[W2-GRAVDIR-VERDICT]` `[W2-MS-PROMISE]` | |
| ✅ B22 teleport pose map | `[W2-TPREL-MAP]` | |
| ✅ B22b quiet-poll warning | `[W2-POSEATTACH-QUIETPOLL]` (filed 2026-09-11) | |
| ✅ B23 CE XML FString | `[W5-CEXML-FSTRING]` | CE |
| ✅ B23b string-array elements | `[W5-STRARRAY-ELEMENTS]` (filed 2026-09-11 while fixing B23) | |
| ✅ B24 USMAP enum | `[A4-USMAP-ENUM-UNDERLYING]` | |
| ✅ B25 xref cap | `[W3-XREF-CAP]` | |
| ✅ B26 related stops | `[W4-RELATED-STOPS]` | |
| ✅ B27 stride tentative | `[W4-STRIDE-TENTATIVE]` | |
| ✅ B28 B30 stale flag | `[A3-B30-STALE-FLAG]` | CE |
| ✅ B29 pose parent-relative (B29a pipe + UI; B29b mailbox; the C ABI getters are `[A2-CABI-TELEPORT-PARENTREL]`) | `[W2-MARKER-PARENTREL]` + `[W2-TPREL-TRANSPORTS]` | CE |
| ✅ B30 ST1 super drain | `[A3-ST1-SUPER-DRAIN]` | CE |
| ✅ B31 queued collision | `[W3-DUNSTE-QUEUED]` (filed 2026-09-11 by the review of 3561c93c) | |
| ✅ B32 container enum | `[A4-USMAP-CONTAINER-ENUM]` (filed 2026-09-12 by review 3) | |

**LOW-only batches, after the MEDs** (43):
- ✅ **L01:** `[P1-GENAU-ABORT]` `[A2-GNAMES-PTRSCAN-ABORT]`
- ✅ **L02:** `[P1-ENUMNAMES]`
- ✅ **L03:** `[W5-CSX-DELEGATEPAD]` `[A4-DELEGATE-ARRAY-PAD]` `[A4-PUSHCE-UNPADDED]` (CE), in two batches: L03a and L03b.
- ✅ **L04:** `[P3-SDK-INNERS]` `[P3-SDK-GUESSED]`
- ✅ **L05:** `[P1-SEETHRU-NOPRODUCER]` `[P1-SEETHRU-GIVEUP]`
- ✅ **L06:** `[P1-UPROP-DELEGATE]`
- ✅ **L07:** `[P1-WALK-UNREADABLE]` `[A4-REROOT-STALE-WARNING]`
- ✅ **L08:** `[P1-SPARSEDELEGATE-REFS]`
- ✅ **L09:** `[A2-WALKCLASSEX-UNMAPPED]`
- ✅ **L10:** `[A2-LAZY-LATCH-GUESS]`
- ✅ **L11:** `[A2-CRC-PATH-LS]`
- ✅ **L12:** `[A2-HEAP-ANCHOR-TEXT]`
- ✅ **L13:** `[A2-METHODE-MANUALMAP]` (CE)
- ✅ **L14:** `[A3-MIMIC-INIT-FASTPATH]` (CE)
- ✅ **L15:** `[W5-OFFSETS-UNMEASURED]` (CE). Its mailbox half is L45.
- ✅ **L16:** `[W5-DENKEN-DEADGUARD]`
- ✅ **L17:** `[A4-CDOSCOPE-ANCESTOR]` `[A4-CDOSCOPE-NESTED-PREVIEW]`
- ✅ **L18:** `[A4-PIVOT-CROSSGAME-ID]` `[W1-PIVOT-LOADCTS]`
- ✅ **L19:** `[A4-LW-DISCONNECT-PARENT]` `[A1-DETECT-REPUBLISH]`
- ✅ **L20:** `[A4-STEALTH-PRIME]`
- ✅ **L21:** `[A4-GAMEONLY-ADVICE]` `[P5-GROUP-ADVICE]` `[A3-CONTAINER-4096-ADVICE]`
- ✅ **L22:** `[W1-DT-TRUNC]` `[P5-PIVOT-FETCHCAP]`
- ✅ **L23:** `[W1-GROUP-DENYLIST]`
- ✅ **L24:** `[W5-INSTEXPORT-TRUNC]`
- ✅ **L25:** `[W1-PARTIAL-MARK]`
- ✅ **L26:** `[W1-PIPEBUSY-LOG]` (CE)
- ✅ **L27:** `[W1-WINMM-LOADMODE]`
- ✅ **L28:** `[W2-BETWEEN-PREVIEW]`
- ✅ **L29:** `[W2-DEADSCAN-LOADMORE]`
- ✅ **L30:** `[W3-CAP-NOSAVE]`
- ✅ **L31:** `[W3-DIP-PIXELS]`
- ✅ **L32:** `[W4-HEXSORT]`
- ✅ **L33:** `[P3-SCORING-MCDELEGATE]`
- ✅ **L34:** `[P8-BOOKMARK-TIP]`
- ✅ **L35:** `[A1-LOG-RESUME]`
- ✅ **L36:** `[A1-SLOTSYM-FAILED]` `[A1-LUA-WAIT]` (CE)
- ✅ **L37:** `[W2-CEGEN-MODAL]` (CE)
- ✅ **L38:** `[A3-RECYCLE-GUID-FAILOPEN]`
- ✅ **L39:** `[A3-COORD-NONFINITE]`
- ✅ **L40:** `[A2-TOPTIONAL-STRUCT-DESCENT]` (filed 2026-09-11 by the review of cc430176)
- ✅ **L41:** `[A2-TOPTIONAL-VALUESCAN]` (filed 2026-09-11 by the review of cc430176)
- ✅ **L42:** `[A4-AB4-BETWEEN]` (filed 2026-09-11 by B13)
- ✅ **L43:** `[W3-DEBUGCAM-QUEUED]` (filed 2026-09-11 by the review of 3561c93c) (CE)
- ✅ **L44:** `[A2-CABI-TELEPORT-PARENTREL]` (filed 2026-09-12 by review 5 of 76f93b94) (CE)
- ✅ **L46:** `[A2-SENTINEL-OVERREAD]` (found 2026-09-12 by review 6)
- ✅ **L47:** `[A2-TOPTIONAL-REFINE]` (found 2026-09-12 by review 6)
- ✅ **L48:** `[A1-VERDICT-STALEMB]` (found 2026-09-12 by review 6) (CE)
- ✅ **L49:** `[A1-REVIEW6-PINS]` (found 2026-09-12 by review 6)
- ✅ **L45:** `[W5-OFFSETS-MAILBOX]` (split off 2026-09-12 by L15: the CE mailbox does not carry the offsets verdict, and publishing it is a `MAILBOX_CONTRACT` change) (CE)

⚠ **L18's trap text** ("L18's CTS alone is insufficient") refers to the July row L18 (DetectAsync
has no cancellation), not to the batch L18 above.

#### ⬜ Findings RAISED BY the live round itself — unfixed, not in the ledger above

⚠ These were surfaced while running a live check, not by a sweep, so nothing has been fixed and no
test pins them. Each names its own evidence; the live check that raised it is in brackets.

> 📦 **Archived 2026-09-26:** 8 rows that are FIXED and whose live check passed moved byte-identical
> to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md). What stays is open, withdrawn (kept as
> do-not-re-raise), or fixed with no live check recorded.

> 📦 **Archived 2026-10-28:** 25 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[PARTIAL-MARK-SPC]`, `[CONSOLE-CHEATMGR-HINT]`, `[AXAML-INLINE-STRINGS]`, `[UINT8PROP-DEAD]`, `[AUTOSNAP-STOP-STALE-STATUS]`, `[LW-EDIT-RETYPE-DROP]`, `[KEYWORD-BOX-VIEW-KEEP]`, `[TEXTBOX-HOMEEND-CARET]`, `[SDK-MEMBER-NAMES]`, `[SDK-TYPE-NAMES]`, `[SDK-UDS-MISSING]`, `[SDK-LIVE-VALUE-TYPES]` and 13 more. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-11-20:** 12 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[WALK-NULLCLASS-SILENT]`, `[SNAPDIFF-SHADOWED-PROP]`, `[FINDINSTANCE-SUBSTRING-USERFACING]`, `[STEALTH-RESET-STALE-HELD]`, `[WALK-REFRESH-SCALAR-SHRINK]`, `[LW-DISCONNECT-STALE-STATUS]`, `[FABRICATE-DEFAULT-UNSEEDED]`, `[OBJTREE-SEARCH-TIP]`, `[LW-SEARCH-TIP]`, `[LW-SEARCH-CLEAR-KEEP]`, `[USMAP-UDS-MISSING]`, `[FLY-EXPORT-EXPERIMENTAL]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 17 closed row(s) of the table below moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): USMAP-INHERITED-DUPES, FIXTURE-FRAMECOUNT-DEAD, FTEXT-REFUSAL-OVERCLAIM, INSTEXPORT-TRUNC-ADVICE, DEBUGCAM-QUEUED-OFF-NOESCALATE, WIKI-TIPS-B2, GENCT-ONE-ROW, SNAPSHOT-MANUAL-GATE, LW-BACK-SCROLL, LW-EDIT-UNDER-REFRESH, STRUCTCACHE-ENUM-UNCHECKED, ENUMSLOT-ANY-NAME and 5 more. Grep the tag; tags resolve across files.

| id | sev | what | where |
|---|---|---|---|
| ~~`[PROXY-LEFT-IN-GAME]`~~ | ⛔ ~~MED~~ | **WITHDRAWN 2026-09-17 — NOT A DEFECT, I misread the design.** Proxy Deploy's whole job is to leave a proxy DLL in the game folder so the game loads it at start; that is the feature, not a leak. And the panel already owns the other half: `ProxyDeployViewModel.cs:692` is a *"Leftover ('orphan') proxy cleanup"* section with a **Find leftovers** scan (`:770`), a reveal-in-Explorer step so the user can look before agreeing (`:752`), and a list kept deliberately separate from the deploy list (`:699`). So the state I filed is a supported one with a first-class clean-up path. ⚠ **The lesson, not the finding:** before filing "an artifact was left behind", check whether the feature that put it there has a clean-up path — and whether a PREVIOUS session of mine put it there deliberately, which is what happened here. ~~The original text:~~ Found 2026-09-17 while looking for an L31 host: `D:\SteamLibrary\steamapps\common\DQ7R\DQ7R\Binaries\Win64\version.dll`, **2,977,792 bytes** — byte-for-byte the size of `dist\UE5Dumper.dll` — dated **2026-09-16 12:42**, and it contains the literals `UE5Dumper` and `UE5CEDumper`. The folder otherwise holds only the game's own `DQ7R-Win64-Shipping.exe`, `OpenImageDenoise.dll` and `tbb12.dll`, so it is ours and it is not supposed to be there. ⚠ **NOT removed:** deleting a file from a game install is the maintainer's call, and Proxy Deploy has its own clean-up path that should be the one used. ⚠ It also changes what any future run on that title measures — the DLL is already loaded before an injector gets there. Worth a standing check at the end of a proxy session: the panel deploys, and nothing today proves it undeployed | `ui/UE5DumpUI/ViewModels/ProxyDeployViewModel.cs` (clean-up path) [L31 host hunt] |
| `[ST1RIG-MAXRESULTS-IGNORED]` | ✅ **FIXED 2026-09-17** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-17:** the call passes `limit=400`. ⚠ **Why this is easy to get wrong, recorded so the next person does not repeat it:** the spelling is per COMMAND — `find_instances` reads `limit`, while `find_functions_by_class` and `find_property_xrefs` really do read `max_results`. Copying a neighbouring call is what produces this. Check the handler. ⭐ **Measured before changing the value, on a freshly booted Shipping fixture:** the query returns **250 rows whatever the cap is** (400 / 500 / 2000 all give 250), so the cap has never been the binding constraint here and correcting the name changes nothing about what the rig sees — which is exactly why nobody noticed. It matters anyway: a cap that is silently ignored is a bound nobody has. ℹ Noticed while measuring, and NOT this row's business: that same query currently finds **0** instances whose class is exactly `Actor` on a freshly booted fixture, so the rig's subject (`ChaosDebugDrawActor`) is not present and its own guard would refuse the run. ~~The original report:~~ ⚠ **`st1_queued_drain_sideeffect.py:106` passes `max_results=400` to `find_instances`, a parameter that command does not have.** `Fern.cpp`'s `CMD_FIND_INSTANCES` reads `class_name` / `name_filter` / `exact_match` / `limit` — an unknown key is silently dropped, so the call takes `limit`'s default and the rig's intent is not expressed. Harmless where few instances exist, and a silent truncation where many do (`Spawn_Holders` can create 300+ `DumperTestHolder`s). Same mistake was made in this session's own L36 driver before it was noticed; the parameter is `limit` | `tools/verify/st1_queued_drain_sideeffect.py:106` [L36 session] |
| `[CEFORM-LABEL-CLIP]` | **INFO — lowest priority, maintainer's call 2026-09-16** | The CE invoke form's param label is `AutoSize` at `Left = 10` and the edit box, created after it, sits at `labelW + 20` = 300, so a long caption reads `Values  [Array, 16 B, EM` / `InText  [FText, 16 B, CA` / `Callback  [Delegate, 16` on screen. Hidden: `EMPTY ONLY - leave 0`, `CANNOT BE SENT - FIRE refuses it`, the older `, NOT EDITABLE - sent as zeroes`, `, out`, `: <ObjectClass>`. ⚠ **Not ours to fix cheaply and not a regression:** CE's form is Lazarus, the layout is DPI-dependent, and the same code predates the fix (`d8a7f44f^:288, 338-343`). The acceptance is the emitted script text, which is exact. Unit tests pin the caption string, not its rendering. If ever revisited: size `labelW` to the longest caption, or move the note to its own line | `InvokeScriptGenerator.cs:351, 406-411` [L10] |
| `[CEFORM-LUAENGINE-VANISH]` | LOW | After a successful FIRE from the CE param form, the Lua Engine window was no longer where the next click aimed — **twice**, and the cause is NOT identified: the pushed script emits no `getLuaEngine().Close()` (`CeLuaHygiene.CloseCall` is on the no-param path only), its success path ends at `frm.close()`, and re-opening the window showed its earlier output intact. The hazard is real: the next keystrokes went to CE's **address list**, where `ctrl+a` + `Delete` raised *"Do you want to delete the selected addresses?"* (answered No). Do not claim the form leaves the Lua Engine alone until this is explained | `InvokeScriptGenerator.cs:339`, `CeLuaHygiene.cs:90` [L10] |
| `[INV-TOOLTIP-CLIPBOARD]` | LOW | ✅ **FIXED 2026-10-27** (red `9d7b3c15` / green `98975f21`): the tooltip says the button needs AOBMaker and is greyed out without it; `AobMakerWordingTests` pins it and the IsEnabled binding together. Live check owed. **Decided 2026-10-27 (the maintainer): (b), correct the tooltip text only; the button stays AOBMaker-only.** Live Walker's **INV** tooltip promises *"push it to CE (or clipboard if AOBMaker is off)"*, but the button is `IsEnabled` only while `IsAobMakerAvailable`, so with AOBMaker offline it is greyed out and the clipboard route cannot be reached from it — observed greyed for the whole first half of L10. Either enable the fallback or correct the string | `en.axaml:1445`, `LiveWalkerPanel.axaml:951` [L10] |
| `[CSX-STRCHILD-BYTESIZE]` | ✅ **FIXED 2026-09-16** (the window is the export's String Len, the same option the CE XML path has always used; red 3 → green, UI 5300/5300) — LOW | Every CSX string child is emitted with the literal `Bytesize="18"` (`CsxExportService.cs:411`), i.e. 9 wide characters, whatever the string's real length — so CE's Structure Dissect shows only the first 9 characters of a longer FString. Measured on `Arr_Str`, whose elements are 12, 15 and 22 characters. Related but separate: an element label longer than 20 characters is dropped entirely (`:838`), so `[2]` exports with no text at all | `CsxExportService.cs:411`, `:838` [L29 session] |
| `[PIVOT-ARRAY-LOADID]` | LOW | ✅ **FIXED 2026-10-27** (red `d672f214` / green `01751bd1`): the Snapshot Array field load takes its own load id. Live check owed. **Raised by L59's run, 2026-09-23 (code-read, not measured).** `[W1-PIVOT-LOADCTS]` (`8037bc94`) split the class-list and field-list CancellationTokenSources, so a scalar field load no longer cancels an in-flight class load. In **Snapshot Array** source, though, a class click runs `LoadArrayFieldsAsync`, and its first line is `int id = ++_classLoadId;` (`ClassPivotViewModel.cs:966`). That is the same counter `LoadClassesAsync` takes at `:680` and checks before applying its list at `:714` (`if (id != _classLoadId) return;`). So switching the snapshot and clicking a class in the still-visible old list discards the NEW snapshot's class list, and the old list stays. That is the `[W1-PIVOT-LOADCTS]` symptom by a different counter, and the fix's scalar-only unit test does not cover it. L59's live step 4 ran in Array source and could not show it: B's snapshots share one class set, and `class_counts` is prebuilt, so the window is milliseconds. **Safe fix:** give the array-field load its own id (as the scalar field load has `_fieldLoadId`), so a class click never supersedes the class-list load. Red test: in Array source, start a class-list load for snapshot B, fire `LoadArrayFieldsAsync` for a class before it completes, and B's list must still be applied. | `ui/UE5DumpUI/ViewModels/ClassPivotViewModel.cs` `LoadArrayFieldsAsync` (:966), `LoadClassesAsync` (:680, :714) |
| `[PARTIAL-CAP-COMPLETE]` | LOW | ✅ **FIXED** `07a4b8ac` as `[R7-D-06]`: a capture that fetched every chunk is complete, whatever the size poll said. **Raised by L66's run, 2026-09-23 (status measured on `025dc031^`, whose loop is byte-identical; the persisted half is code-read).** The size cap is checked only after a NON-EMPTY chunk (`SnapshotViewModel.cs:926` skips empty ones before `:943-950`). When every capturable object sits in the LAST chunk (Game objects only ON: DumperTest's 717 objects are indices 19,510-24,515 of 24,516), the cap first trips after the final chunk, when the producer has already scanned everything. Nothing checks `_capOffset < total`: `partialReason` (`:978-981`) and `wasCapped` (`:990`) key on `capReached` alone. So a COMPLETE capture reports `stopped at 1.3 GB cap (partial: first 24,516 of 24,516 objects)` (measured, L66 red, id 11: its counts equal the uncapped ids 2 and 10), and at HEAD it would also persist `partial_reason='cap'` and show `(partial: stopped at the size cap)` on a complete snapshot: a false marker. **Safe fix:** treat the stop as partial only when the producer had not reached the end (`_capOffset < total`) when the cap tripped; otherwise finalise with no reason and no cap note. Red test: a capture whose only non-empty chunk is the last one, with the DB already over `Max size`, persists `partial_reason=''`. | `ui/UE5DumpUI/ViewModels/SnapshotViewModel.cs` (:926, :943-950, :978-981, :990) |
| ✅ `[CABI-EXECCODEEX-RC-COMMENT]` | LOW | ✅ **Done 2026-12-29; in build 3839.** **Raised by L78's run, 2026-09-23 (measured).** `Frieren.h:189-190` says "executeCodeEx cannot retrieve these return values — CE Lua integration goes through the Mimic mailbox". L78 read them: `executeCodeEx(0, 10000, UE5_TeleportGetLast, …)` returned `4294967290` = `0xFFFFFFFA` = -6 (`TP_ERR_EMPTY_MARKER`), and the pose getters returned 0. CE's x64 stub stores RAX (`mov [result],rax`, `LuaHandler.pas:11804`, pushed at `:11867` in the local CE clone), so the int32 rc arrives in the low 32 bits. The upper half is not ABI-defined for an int32 return, so a caller must sign-extend the low 32 bits. **Safe fix:** reword the note: CE's `executeCodeEx` returns RAX; take the low 32 bits and sign-extend them; the mailbox is still the route when remote threads are blocked. Comment-only, no test. | `dll/src/Frieren.h` (:189-190) |
| `[QUERYPTR-LOG-ABSENT-LABEL]` | LOW | ✅ **FIXED 2026-10-27** (red `67467464` / green `93e7ca53`): the log names the branch taken: already pushed / refused / absent. Live check owed. **Raised by L80's run, 2026-09-23 (measured).** A second **Get GWorld** click in one session takes the already-pushed branch: `available = !alreadyPushed && …` (`TeleportViewModel.cs:2040`) is false, so the record is copied to the clipboard, and the status line correctly says it "was already pushed to Cheat Engine this session". But the shared log line at `:2067` prints `Teleport query-ptr -> clipboard XML (AOBMaker {(available ? "refused" : "absent")})`, so it logs `(AOBMaker absent)` while AOBMaker is connected. Measured in both L80 arms (`ui-view-20260923-152434.log` 15:24:34.076 and the red UI's 15:30:12.467), with the toolbar reading `AOBMaker Connected`. A log reader chasing a failed push is sent after a disconnect that did not happen. **Safe fix:** log the branch that was taken: `already pushed`, `refused`, or `absent`. Log text only; a VM test can pin the three strings. | `ui/UE5DumpUI/ViewModels/TeleportViewModel.cs` (:2040, :2067) |
| `[METHODE-STALE-LOGPATH]` | LOW | ✅ **FIXED 2026-10-27** (red `1beb2d96` / green `ed960442`): one `METHODE_LOG_DETAILS` literal names init-0.log under `%LOCALAPPDATA%\UE5CEDumper\Logs\` in Cheat Engine's folder and the game's. Live check owed. **Raised by L53's run, 2026-09-23 (measured).** Every CE-plugin injection dialog in `Methode.cpp` ends `Details: Logs\UE5Dumper-*.log` (`:433`, `:442`), a layout that no longer exists: logs are per process, `Logs\<process>\<category>-0.log` (`Sein.cpp:582-600`). L53 read the string on both the new two-possibility dialog and the pre-fix one; the lines it points at were in `Logs\cheatengine-x86_64\init-0.log` (the CE process, where the `CEPlugin:` lines go) and `Logs\DumperTest-Win64-Shipping\init-0.log` (the game). **Safe fix:** name the two real places, `%LOCALAPPDATA%\UE5CEDumper\Logs\<CE process>\init-0.log` and `…\Logs\<game process>\init-0.log`, in one shared constant. The Methode.cpp source pin can assert the new text. | `dll/src/Methode.cpp` (:433, :442) |
| `[METHODE-MANUALMAP-EXCEPTION-CLAIM]` | LOW | ✅ **FIXED 2026-10-28** (red `98827726` / green `ae5d7cb6`; review round 1 corrected the comment in `d38a327a`: with /EHa a catch(...) also takes SEH, so L53's contained exception is not known to be a C++ one). (2) is done: the dialog reads "A manually mapped UE5Dumper.dll is not supported: CE's mapper may skip the tables its exception handling relies on, so a fault it would normally contain could crash the game", then the same advice to untick. (1), half answered: the published CE source's mapper (`ManualModuleLoader.pas`, the local clone) applies only the export, import and relocation directories, never TLS or .pdata, and the comment now cites that read instead of "measured", and records L53's contrary run. Why the installed CE contained the exception is still unexplained. It is left open on purpose and is not in the census: the mode is unsupported, the dialog says so, and no fix depends on the answer. `InvokeScriptTests.CePluginInject_ManualMapWarning_ClaimsOnlyWhatARunCannotFalsify` pins the source (Methode.cpp reaches no test target). ~~Original:~~ **Raised by L53's run, 2026-09-23 (measured, cause not isolated).** `Methode.cpp:398-400` says CE's manual mapper "processes neither TLS nor .pdata … so no SEH or C++ exception can be dispatched inside the image", and the new force-load dialog tells the user a manually mapped UE5Dumper.dll "cannot handle exceptions". On the installed CE, both manually mapped runs of L53 (green pid 35412, red pid 34728, DumperTest Shipping) logged, 1 s after the inject when DllMain's second `UE5_AutoStart` probed the pipe (`Frieren.cpp:2417`): `Client connected (conns=1)`, `PipeServer: Already running`, then `[ERROR] PipeServer: connection: UNCAUGHT non-standard exception — contained` (`DumperTest-Win64-Shipping\pipe-20260923-153918.log:5-8`, 15:39:18.557; the red run's `pipe-0.log:5-8`, 15:43:24.080). So an exception WAS dispatched to a `catch(...)` inside the manually mapped image, and neither game crashed. No normally loaded run in retention has that line, but none reached the same double start either. Two things to settle: (1) whether the installed CE's mapper registers .pdata (so the comment's "measured" claim is stale for this CE build) and what the "non-standard" exception was (an unprocessed-TLS fault would fit); (2) whether the dialog's "cannot handle exceptions" should become "may not handle". The advice to untick the setting stays right either way. | `dll/src/Methode.cpp` (:398-400, the force-load dialog :424-433), `dll/src/Frieren.cpp` (:2417) |
| `[VM-INLINE-STRINGS]` | ✅ **DECIDED 2026-09-26 — not a defect** (was LOW) | ⚠ **2026-11-04: the maintainer asked what moving the existing literals would take, ahead of UI languages: `[I18N-READINESS-2026-11-04]`. This decision stands until the maintainer changes it.** ✅ **DECIDED by the maintainer, 2026-09-26: NEW view-model status strings go to `en.axaml` (`Res.Get` / `Res.Format`); the EXISTING literals stay as they are** (too little gain for a large round of re-testing). Do not re-raise them. Guarded by `check_vm_status_literals`, a ratchet: the per-file count of `StatusText` literals is frozen in `tools/vm_status_literals_baseline.json` (388 in 19 files when first set; 558 in 22 once `[WIKI-REVIEW-GATES]` counted ternaries, multi-line values and the `…Status` siblings; the 458 below was a rougher count that included `""` clears and comments). A rise fails; a fall fails until `--update` lowers the baseline. Also recorded in `working-lessons.md` §6. **Raised by the Wiki re-translation check, batch 2, 2026-09-26 (confirmed against the source).** Property Search's `FreezeUnavailableTooltip` and its Force / Freeze status texts are C# literals, against the en.axaml rule. **It is not one panel:** 458 `StatusText = "…"` literal assignments sit in 22 view models, against 68 `Res.Get` / `Res.Format` calls, so the practice has been to allow them. Moving them has a cost the axaml sweep did not: `Res.Get` returns `""` with no `Application.Current`, so every unit test that asserts on a status text would need a resource loader first. **Decide:** enforce the rule for VM text (a test-time loader, then a sweep and a gate), or write the exception into CLAUDE.md. Not started. | `ui/UE5DumpUI/ViewModels/*.cs`, `ui/UE5DumpUI/Core/Res.cs` |
| `[WIKI-TIPS-B3]` | ✅ **FIXED IN SOURCE 2026-09-26** (was LOW) | ✅ **FIXED IN SOURCE 2026-09-26**: every item reworded, both comments corrected; the `Dunste.cpp` dead `relLocAddr` is still left alone. `WikiTooltipAccuracyB3Tests` derives the record counts from the four `BuildBatchRows`, the hotkey sections from `TeleportViewModel`'s row lists, the God Mode states from `ApplyProtectState`, and bans `UE5.4+` from the gravity-direction surfaces; it also bans a repo-doc citation or CJK text in ANY en.axaml string (red on the old text). ✅ **Live check CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, sha256 `cab59503ae5050a1`…, DumperTest Shipping, Experimental on). **Hovered and read:** (1) Add action records (*"Ship 17 teleport records … 4 movement toggles … 2 time toggles … and, while Experimental features is on, 4 Fly toggles"*) and Save .CT (*"17 teleport, 4 movement, 2 time and, while Experimental features is on, 4 Fly"*); (2) Gravity Direction's ↻ (*"… CharacterMovement (UE5.3+)"*), its card titled *Gravity Direction (UE5.3+)*; (7) God Mode's ↻ with all six states (ON, ON (pending), ON (contested), ON (not held), OFF, Unknown). **Read on screen:** (4) Super Jump's hint names *Hotkey Settings*, Fly's names *Experimental Hotkeys*; (5) the experimental hotkey hint lists See-through toggle; (8) the Best-effort line cites no doc. **Every item witnessed in the binary**, old text absent and new present (UTF-16 counts): `17 teleport + 3 movement` 0, `UE5.4+` 0, `not yet exposed` 0, `Marker Hotkeys` 0, (6) `…stored by the last BugIt` 0 / `…coordinates in the BugItGo field` 1, `teleport-spec.md` 0, (9) `提前止血` 0 / the reworded MaxDataset 1, (10) `The denylist also filters Snapshot Diff` 0 / `…each keep their own list` 1, (11) Discover's `…server-side; on a large capture` 0 / `local snapshot database; on a large capture` 1, (12) `Substring filter over the property…` 0 / `…ANDed; each may match the property, class or category column` 1. **Raised by the Wiki re-translation check, batch 3, 2026-09-26 (confirmed against the source).** UI text that contradicts the code, Teleport first: (1) `Tip.TP.AddActions` / `Tip.TP.SaveCt` say 17 teleport + 3 movement records; `AddActionsToCeAsync` ships 17 + 4 movement (Gravity Direction) + 2 time + 4 Fly. (2) Gravity Direction is UE5.3+ (`Laufen.h`; stock 5.3 honours it, [R7-X7]) but `Tip.TP.GdRefresh`, the hotkey hint, two VM status texts, the generated Lua's failure message and three comments say 5.4+. (3) `TP.GrHint` says arbitrary gravity direction is *not yet exposed*; the Gravity Direction card exists. (4) `TP.SjHotkeyHint` names a *Marker Hotkeys* section (the header is Hotkey Settings), and `TP.FlyHotkeyHint` sends Fly to Hotkey Settings although its row is under Experimental Hotkeys. (5) `TP.ExpHkHint` omits the See-through row. (6) The Run BugItGo hotkey hint says *the position stored by the last BugIt*; it runs the BugItGo field. (7) `Tip.TP.GmRefresh` describes 3 states; the badge has 6 (`ApplyProtectState`). (8) `TP.BestEffort` cites `docs/teleport-spec.md` to users. Then: (9) `Tip.Snapshot.MaxDataset` has Chinese inside an English string; (10) `Noise.PanelHint` (shown on Snapshot Diff and SPC) says the denylist also filters the other tabs, but `DenylistScope` keeps Diff / Spc / Pivot apart; (11) `Pivot.Discover.Limits` says Discover runs *server-side*; it is a local SQLite query; (12) `Tip.Detect.Filter` says substring; it is space = AND. And two comments: `_flyNoclip` calls noclip a position-drive (`Dunste.h`: the same velocity-drive with collision off), and Super Jump's says 10–1000 % (the slider reaches 3000 %). ⚠ Left alone: `Dunste.cpp` still resolves `RootComponent.RelativeLocation` (`relLocAddr`) every tick for a noclip position-drive that no longer writes it — dead, and its two comments are stale; a DLL cleanup of its own. **Fix:** reword; derive in tests what lives in code (section headers, badge states, record counts). | `ui/UE5DumpUI/Resources/Strings/en.axaml`, `ui/UE5DumpUI/ViewModels/TeleportViewModel.cs`, `ui/UE5DumpUI/Services/MovementScriptGenerator.cs` |
| `[FILTER-RESTORE-LOADED-PRIORITY]` | LOW — **an improvement, NOT a bug** (the maintainer, 2026-09-27: leave it for now) | The keyword boxes' view restore (`Views/FilterViewBinding`) is posted at `DispatcherPriority.Background`, below input: while keys keep arriving the grid can show the detached, unselected frame until the typing stops. The END state is right since `[KEYWORD-BOX-VIEW-KEEP]`'s restore queue (build 3575). Posting at `Loaded` (above input, below layout) would remove the transient frame — suggested by the analysis workflow `wf_1baae452-908`. Not done: it moves the scroll timing `[LW-BACK-SCROLL]` measured, so it needs its own live check of every restore path. | `ui/UE5DumpUI/Views/FilterViewBinding.cs` |
| `[STRUCTPROBE-ANY-NAME]` | ✅ **FIXED 2026-09-28, build 3595; no-regression check PASSED on six fixtures** — no fixture puts a named non-struct in the slot, so the rejection itself is unit-proven (was LOW; review `wf_63e981ac-5e4` (2026-09-27), S2; plausible, not observed); follow-ups build 3597; ✅ Frieren getters live 2026-09-28 (build 3597; red on 3594; EVERSPACE 2 too) | ✅ **FIXED**: `Ubel::IsScriptStructObject` / `Ubel::IsClassObject` — the candidate's class chain reaches `ScriptStruct` / `Class` (so `UserDefinedStruct` and `BlueprintGeneratedClass` pass) — gate every probe the row names: the slot-name reader, split into `ReadStructTypeName` and `ReadPropertyClassName` (it served both kinds), `CorrectSubclassOffsets`, `WalkInstance`'s StructProperty probe, `Wirbel::StructInner` and `Frieren`'s two getters. `UE5_GetFieldPropertyClass` used to delegate to the struct getter; it now probes for a class. A function parameter's struct is walked only when the slot holds a struct. Red first: `dll_core_test` STRUCTPROBE — a StructProperty and an ObjectProperty whose slot holds a NAMED Actor instance were typed `Decoy`, and `WalkInstance`'s probe stopped on it at delta 0 instead of finding the struct one pointer on; a native struct, a `UserDefinedStruct` and a class stay named. FAMILYEPOCH's fixture gave its PropertyClass objects no class at all and now gives them `Class`. ⚠ Not covered by a test: `CorrectSubclassOffsets` (a process-wide latch an earlier block has already set) and `Frieren` (no test target compiles it). ✅ `Wirbel::StructInner` since 2026-11-24: `wirbel_teleport_test` POV.09 puts a class in the slot ahead of the struct, and the raw POV read still finds the struct. ✅ **Live, build 3595:** whole-pool no-regression check (`walk_class_batch` over every class `list_classes` returns, each field's struct / object-class / container metadata compared row by row, build 3594 against 3595, fresh inject each): UE423_Flying 39,071 rows, UE427_3rdPerson 48,057, DumperTest51 56,387, DumperTest58 92,249, NEKOPALIVE 30,824 — **identical**; DQ XI S 178,438 shared rows, **0 changed** (3595 saw 7 more fields in three Blueprint classes, a per-session difference in the loaded classes — the field list comes from the plain chain walk, which neither fix touches). Every struct and object slot typed in 3594 stays typed in 3595. `walk_instance` on ten UE 4.23 actor CDOs resolves 61 of 61 StructProperty fields through the probe, with no `WALK:StructP` correction. ✅ **`Frieren`'s two getters, live 2026-09-28** (`tools/verify/frieren_getters_live.py`): CE, through the AOBMaker bridge, calls `UE5_GetFieldStructClass` and `UE5_GetFieldPropertyClass` with `executeCodeEx(1, ...)` — `ue5_dissect.lua`'s own call, full 64-bit answers — on every StructProperty and object-family field of `DumperTestActor`, `DumperTestSubsystem` and the `/Game/` classes; the expected answer is the slot pointer read with ReadProcessMemory (+0x70), not through the DLL, and the other-kind getter must answer 0. DumperTest 5.4 Shipping, fresh inject each, 81 distinct properties (51 StructProperty, 25 ObjectProperty, 2 WeakObjectProperty, 2 ClassProperty, 1 SoftObjectProperty; `walk_class` lists them in 134 rows, inherited fields once per subclass, so the rig counts each FProperty once). **Red, build 3594:** both getters return the slot's object for every property — the struct getter hands back a UClass, the PropertyClass getter a UScriptStruct — 0 / 81 right. **Green, build 3597:** 81 / 81 — the own-kind getter returns the slot's struct or class, the other answers 0. **EVERSPACE 2** (UE 5.6, main menu, 79,829 objects, build 3597, fresh inject): 826 classes, 7,506 distinct properties, the Blueprint metaclasses included — 6 `UserDefinedStruct`, 125 `BlueprintGeneratedClass`, 1,189 `WidgetBlueprintGeneratedClass`. The own-kind getter is right on 7,506 / 7,506; the other-kind getter answers 0 on 7,499 — the 7 are `[FRIEREN-PROBE-OVERRUN]`, a probe that reads past the end of the FProperty, not the kind check — fixed in build 3598 (7,506 / 7,506). Five DQ XI S Blueprint object properties (`BP_UMGManager_C.HudLoading002Ref`, four `WBP_*_modern_C` members) carry no class in 3594, 3595 and 3596 alike — not caused by this change, not investigated. ✅ **Follow-up, build 3597 (review of build 3596, INFO — a regression of build 3595 on give-up sessions):** the kind checks walked the metaclass's SuperStruct chain even for the engine's own metaclasses, and a give-up session never measures USTRUCT_SUPER (its 0x40 default is wrong on 4.11–4.21), so every UserDefinedStruct, Blueprint class and UserDefinedEnum was dropped there where the name-only check kept them. The engine's metaclass names (`ScriptStruct` / `UserDefinedStruct`, `Aura::IsClassLikeMeta`, `Aura::IsListedEnumClass`) now pass first and the chain is walked only for any other subclass; red first: `dll_core_test` KINDNAMES (all three metaclasses with no SuperStruct). ✅ **Second follow-up, build 3597 (review of build 3596):** a sixth reader the row missed — `WalkFunctions`' UProperty-mode parameters named, and WALKED as a struct, any named object in the slot — takes only a struct / a class now; red first: `dll_core_test` UFUNCWALK (a decoy in the slot typed both params `Decoy`), whose Actor / HitResult got their real metaclasses. **Live, build 3597** (`pool_walk_diff.py`, 3596 against 3597, fresh inject each): UE423_Flying, UE427_3rdPerson, DumperTest51, DumperTest58, NEKOPALIVE — identical; DQ XI S 0 changed of 178,444 fields (one widget-Blueprint field present in one capture only); function parameters (every `walk_functions` param of every class) 0 changed on UE 4.23 (11,207) and DQ XI S (56,833). *Original row:* The struct-slot probes (`Ubel` `ReadSubclassTypeName`, `CorrectSubclassOffsets`, `WalkInstance`'s StructProperty probe; `Wirbel` `StructInner`; `Frieren` `UE5_GetFieldStructClass`) accept any object with a printable name. On a DQ XI S-style shifted layout the default slot is a Blueprint-owned property's `PostConstructLinkNext` — a NAMED UProperty — which passes. Check that the candidate's class chain reaches `ScriptStruct`. | `dll/src/Ubel.cpp`, `dll/src/Wirbel.cpp`, `dll/src/Frieren.cpp` |

#### Live experiments recorded in the finding phase — each joins the backlog when its row is fixed

⚠ Items marked **CE** need Cheat Engine: announce first. Every other row carries its own `experiment`
in its section; copy it into the backlog when the row is fixed.

- `[A3-ST1-SUPER-DRAIN]` — L36 (✅ *PASSED 2026-09-16 by hand over the pipe; the row moved to
  [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md) on 2026-09-26*). The rig cannot do its step 2 yet (review 5); the pipe's `direct_call: true`
  reaches the same branch without CE, and the mailbox route needs CE.
- **CE:** `[A3-B30-STALE-FLAG]` — tick the inject record, reopen the `.CT` without merging, tick
  again. The pipe must survive.
- ~~`[A4-USMAP-ENUM-UNDERLYING]` — parse an asset with a non-uint8 enum using our `.usmap`
  and a Dumper-7 one, in the throwaway CUE4Parse console. The property values must match.~~
  ✅ **DONE 2026-09-17 (L30), together with L39 `[A4-USMAP-CONTAINER-ENUM]`.** Both were
  blocked on the same missing OBJECT, not on any defect — a cooked asset carrying the shape
  under test. `tools/ue-sample/make_usmap_probe.py` authors it; see the L30 row.
- **UNDECIDED:** the Live Walker `IsEditing` latch cleared by an in-flight refresh (next to
  `[A4-EDIT-STALE-PENDING]`). Needs a DumperTest actor with a ticking float, Auto on.
- **UNDECIDED:** `[W4-DEEPWALK-750MS]`, whose row names the experiment.

### Order, and why

1. ✅ **Finish the June sweep** — done 2026-09-10: 50,451 lines, 39 distinct confirmed defects.
2. ✅ **Track A — the pattern sweeps** — done 2026-09-10. All eight shapes were run tree-wide: P1,
   P3, P4 / P7 / P8 and P5 as adjudicated sweeps, P2 and P6 as detectors. **20 new confirmed
   (1 HIGH · 4 MED · 15 LOW)**; P2's and P6's instances were already recorded. The gate-shaped
   detectors (P2, P6) are built and deliberately NOT registered until their instances are repaired.
3. ✅ **Track B A1–A4** — done 2026-09-10. **41 confirmed (0 HIGH · 11 MED · 30 LOW)**, 34 of them
   fix-pass claims not kept; see the close-out under `[TRACKB-A4-2026-09-10]`. **A1 done 2026-09-10**
   (`[TRACKB-A1-2026-09-10]`: 1 MED · 5 LOW, five of them fix-pass claims not kept). **A2 done
   2026-09-10** (`[TRACKB-A2-2026-09-10]`: 2 MED · 7 LOW, settled against vendored engine source).
   **A3 done 2026-09-10** (`[TRACKB-A3-2026-09-10]`: 4 MED · 8 LOW; three of the MEDs break the fix they
   sit in). **A4 done 2026-09-10** (`[TRACKB-A4-2026-09-10]`: 4 MED · 10 LOW).
4. ⬜ **ONE fix pass, LAST** — covering the June blank, Track A and Track B together, grouped **by
   shape, not by file**, so each shape is repaired ONCE with its complete instance list. That is the
   maintainer's stated reason for planning the second blank at all.

⛔ **ORDER CORRECTED 2026-09-10, at the maintainer's direction.** This list first put the fix pass
BEFORE Track B, which contradicted its own rationale: Track B reads the same band and can find more
instances of the very shapes being fixed, which would force a second fix pass per shape. It also
matches the standing instruction for this whole stream -- record now, repair together later.

⚠ **What waiting costs, stated so it is a decision and not an accident.** Two HIGH rows keep their
risk until the fix pass. `[W1-QUOTA-UNLIMITED]` deletes snapshots permanently, and this machine's
`experimental.json` was measured at `5120` -- ONE step below the point where `ApplyAutoQuota` sets
"Unlimited" by itself. ⭐ **No-code mitigation until the fix lands: leave *Auto-adjust quota* off
and do not pick *Unlimited*.** ✅ *Fixed in source 2026-09-10 (the fix pass's first row). The
mitigation still applies to any installed build older than the one that carries the fix.* `[W1-SNAP-FAULT]` stores a faulted chunk as complete, but it needs a
faulting object-decryption stub, which in practice means active reversing work on an encrypted title.
✅ *`[W1-SNAP-FAULT]` fixed in source 2026-09-10 (the fix pass's second row).*

⚠ **Do not start Track B before Track A.** Every instance a gate finds is an instance an agent does
not have to be paid to read for — and on current numbers the gates would have caught **at least
four** of the June sweep's confirmed rows outright.

-----

## Closed work is not here

Three sections used to sit at the top of this file — the Ghidra-free sweep (build 2545), the
2026-07-29 corpus state, and the PE build-identity investigation. All three were **finished**, and
this file's own rule at the top says finished work gets deleted here and written up in
[dev-log.md](dev-log.md). They were also near-verbatim copies of it, which is the failure mode that
matters: two copies agree until one drifts, and one of them had already drifted (it argued from
"five CI gates" after an eighth landed).

Where they live now:
- **Ghidra out of the sweep / `pe_sweep.py` acceptance** — [dev-log.md](dev-log.md), build 2545
  (the 138 s vs 773 s replay, 210/210 byte-identical, 162 ✅ / 59 ⚠ / 2 ❌, 70/70 EXACT).
- **Corpus state + the never-drop set** — [corpus-preservation.md](corpus-preservation.md), which is
  the authority; the copy here was a snapshot of it.
- **PE build-identity (`/Brepro`, `duplicate_copies`)** — [dev-log.md](dev-log.md), and the standing
  rule about `IMAGE_DEBUG_TYPE_REPRO` is stated with it.
-----

> 📦 **Archived 2026-09-26:** `## ✅ DONE 2026-09-05 (build 3374) — TArray<TLazyObjectPtr> no longer
> strides 0x20` moved byte-identical to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md).

## What the 2026-09-05 verification pass found *besides* the four rows it closed

*Produced on the verification PC, 2026-09-05, build 3371: an offline re-derivation of the fifteen
commits against the vendored engine, every finding then handed to an independent agent told to
**refute** it. 51 survived, 13 were killed. The stale citations went straight into
[`verification-register.md`](verification-register.md); what is left below is **code**, and none of
it is a regression — every item is a site the audit's own classification covers and its sweep did
not reach. ⚠ Each entry names the file:line, so **re-derive before acting**; line numbers drift.*

> 📦 **Archived 2026-09-26:** all six items that stood here, each `✅ DONE 2026-09-05/06`
> (`bCasePreservingName`, A6's version table comment, A6's spread tests, `set_ue_version_override`,
> the stale layout comments, A5's no-op argument), moved byte-identical to
> [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md).

-----

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): GNAMES-NONSHIP-LLM54. Grep the tag; tags resolve across files.

## Next self-built oracles: **5.4 and 5.3 are DONE — 5.6 / 5.5 are now OPTIONAL**

*Parent: the 5.3 + 5.4 builds, 2026-07-29. Shipped in [dev-log.md](dev-log.md).*
**Effort M each · Risk low.**

**Both bisection steps are spent, and they answered the question early.** Stock 5.3 and stock
5.4.4 ThirdPerson, each built in all three configs, imported `-noanalysis`, rows in `sweep.sh`:

| | 4.10 | 4.15 | 4.23 | 4.27 | **5.3** | **5.4.4** | 5.5 | 5.6 | 5.7.4 | 5.8.x |
|---|---|---|---|---|---|---|---|---|---|---|
| non-Shipping GNames | ✅ | ✅ | ✅ | ✅ | ✅ 15/15 | ⚠️ **1/6** | – | – | ⚠️ 1/8 | ⚠️ |

**The edge is 5.3 → 5.4.** That was budgeted at two installs (5.4 *and* 5.6) and cost one, because
5.4 collapsed outright rather than landing mid-interval. **5.5 and 5.6 no longer carry a bisection
argument** — judge them purely on coverage now:

- **5.6** — still the more interesting of the two: the `UEnum::Names` → `FNameData` change
  (struct-of-arrays + tagged pointers, the `Neu` module) was thought to be here; it is 5.7's. 5.6 has a game with a
  full PDB (Everspace 2, `UE5.6-Everspace2` in sweep.sh) and DumperTest56 in every configuration.
- **5.5** — the weakest remaining case, and it was already last: three symbolised Shipping oracles
  exist (Everspace 2 ×2, Meltopia). Worth doing only as part of a gameplay-matrix pass.

Neither is on the critical path for anything. **Do them when a reason appears, not on schedule.**

### 5.4 was packaged, not taken from the prebuilt target — deliberately

**UE_5.4 ships prebuilt `UnrealGame{,-Win64-Shipping,-Win64-DebugGame}.exe` with full PDBs** in
`Engine/Binaries/Win64` (so do 4.23 / 4.27 / 5.7 / 5.8; 4.10 / 4.15 ship two of three), and for AOB
truth alone that is free — copy → `pdb_globals.py` → import `-noanalysis`. It is what made 4.10
possible when VS2015 was unavailable.

⚠ **But it does NOT cover the gameplay-feature matrix.** `UnrealGame.exe` is the bare engine
default with no content and no `ACharacter` to possess, so it answers "where are the engine
globals" and nothing else — GodMode/Teleport/Laufen/Hemmung all need a real pawn. That is why 5.4
was packaged as ThirdPerson anyway: **those binaries serve both jobs.** Use the prebuilt shortcut
when you only want AOB rows; package when the version is also a gameplay target.

### THE ENGINE INSTALL IS TRANSIENT — that is what makes the packaged half affordable

5.3 established the pattern: **install → package 3 configs → `-noanalysis` import → DELETE the
engine.** What stays is ~3.2 GB of packages + PDBs (mirror it to `X:` like the rest); the ~114 GB
engine is temporary. Verified on 5.3 before deleting it: the `.rep`s are self-contained, the
packages are runnable standalone (pak + launcher exe), and both D: and X: hold byte-identical
copies. So this is not "which one can I afford" — it is a sequence, each step costing ~3 GB
permanently.

**One template is enough — do NOT package two.** An earlier version of this item said to build
Flying *and* ThirdPerson. Measurement supersedes that: at 4.27, Flying vs 3rdPerson gave
**identical voter sets down to the individual pattern IDs**, so the template does not affect
engine-global resolution at all. Use **ThirdPerson**, because it is also the Character-based target
the gameplay-feature matrix needs (Flying's pawn has no `CharacterMovement`).

### What 5.4 delivered besides the bisection — and it was ordered first for these, not for that

The ordering argument said the exact boundary version was worth *less* than durable corpus value,
so 5.4 went first on coverage grounds and the bisection was treated as a 1-in-4 bonus. Both paid:

1. **Every UE5 version now has a symbolised oracle.** 5.4 was the last one without. Elliot is 5.4
   but PDB-less and disassembly-derived — and the new stock Shipping row **corroborates it**
   (GObjects 8/15 vs 9/15, GNames 13/16 vs 13/17, GWorld 15/16 vs 13/14), the first independent
   check that row has ever had.
2. **MindsEye finally has a stock-5.4 control.** The engine is **5.4.4 — MindsEye's exact patch
   version.** `mindseye-fork-notes.md` is a whole re-derivation playbook whose "the fork changed
   X" claims all rested on inference about stock 5.4; each is now a measurable delta. Same
   evidentiary shape as the Avowed/DropIn gaps closed the same week.
3. The bonus landed too — it pinned the boundary outright.

Remaining, judged on coverage alone:

2. **5.6** — covered: Everspace 2 and DumperTest56 (the `FNameData` change filed here is 5.7's).
3. **5.5** — last, precisely because it is already the **best-covered** version: three symbolised
   Shipping oracles (Everspace 2 ×2, Meltopia). Its non-Shipping row pairs against real data, which
   is nice but is the smallest marginal gain of the three.

### No C++ project needed — the 5.3 lesson, and it generalises

A C++ project on a launcher engine can fail in UBT (*"must be compiled with Visual Studio 2022 17.4
(MSVC 14.34.x) or later … detected 14.29.30159"*). The message blames the VS version and a forced
`VisualStudio2019` setting; **both are wrong**. It is toolset *ranking*: UE ranks families it does
not know as `FamilyRank=4`, so a recognised-but-too-old **14.29 (from VS2026's v142 component)**
ranks 3, outranks a perfectly usable 14.44, and then fails the `>= 14.34` gate. **Nothing needs
fixing** — the launcher ships `UnrealGame{,-Win64-DebugGame,-Win64-Shipping}.exe` **with PDBs**, so
a Blueprint-only project packages all three configs with nothing compiled.

Also extended BACKWARDS: **4.15.3 Development + DebugGame** rows added (the oldest config group in
the corpus). `pdb_globals.py` gained a pre-4.23 GNames route for them — `FName::GetNames`'s load at
+4, **no** `-0x10` — validated by reproducing the 4.15 Shipping row's recorded `GNames=142c92508`.

**5.3's engine can be deleted** (~114 GB) — checked before saying so: its three `.rep`s are
imported and self-contained, its packages run standalone, and D: and X: hold byte-identical copies
(3168 MB / 100 files / 3 PDBs each). The only thing lost is the ability to rebuild a *different*
5.3 sample, and per the note above a second template would add nothing anyway.

-----

## Gameplay-feature regression matrix on the self-built samples (Teleport tab et al.)

*Parent: "can the PDB corpus improve Teleport/GodMode accuracy?", 2026-07-29.* **Effort M · Risk low.**

**Not via offsets — that question resolves to "no", and by design.** `Solitar`, `Laufen`, `Hemmung`
and `Wirbel` contain **zero hardcoded struct offsets** (verified by grep); everything binds through
UE reflection by NAME (`CanBeDamaged`, `CustomTimeDilation`, `CharacterMovement`, `MaxWalkSpeed`,
`GetHitResultUnderCursorByChannel`, …), per the CLAUDE.md rule. Runtime reflection is *more*
authoritative than a PDB — it is the data the game itself uses, so it tracks licensee forks a PDB
cannot. Using a PDB to "correct" an offset would be a step down, not up.

> **▶ THE SAMPLE IS WRITTEN — [`tools/ue-sample/`](../tools/ue-sample/README.md) (2026-08-05).**
> A stock **UE 5.4 Third Person** project plus one `ADumperTestActor` carrying a deliberate property
> zoo, spawned by a `UWorldSubsystem` so **no binary level asset has to be edited**. It exists
> because a large share of the ⬜ register is blocked not on effort but on *finding a game that
> happens to contain the right UPROPERTY*: `TSet`/`TMap` (⬜ since build **927**), `TOptional`
> (**942**), the NumericAll byte family (**796**), **B28** CJK FText, and **B8**, whose blocker was
> *"needs a game that actually goes quiet when backgrounded"* — solved by setting
> `t.IdleWhenNotForeground` **from code** behind a `-DumperTestIdle` switch, which also turns
> Grausam's foreground lock into a **positive** test rather than "it seemed to keep working".
> (Not from an ini: that cvar is `ECVF_Cheat`, and an ini that sets one makes the project
> **impossible to cook** — 22 errors, `ExitCode=25`. Measured, not guessed.) Expected values are written down in that README, so a
> disagreement is a defect rather than a discussion. **Still to do: package it** (Shipping +
> Development, ~20 min in the editor) — the source is versioned, the binaries are not.

**The real win is a reproducible live test target.** Today every one of these features is verified
ad hoc on a commercial title — *"LIVE-VERIFIED P3R"*, *"VERIFIED Tower of Mask + DQ7R"*, *"NO-OP on
FF7R"* — one-shot, unrepeatable, and gated on owning and launching that game. The self-built samples
are runnable, free, symbol-carrying, and exist at six engine versions **with source**. That converts
"someone tested GodMode once" into a matrix, and it is the direct answer to the pile of
*"needs in-game verify"* / *"⏳ in-game verify"* / *"UNVERIFIED"* items in this file.

**Highest-value first cell: reflected-UFunction survival, Shipping vs Development, same project.**
The repo already knows the failure mode ([lessons-learned.md](lessons-learned.md) §UCheatManager):
`UCheatManager::Fly/Ghost/God/Slomo` **invoke successfully and do nothing** in cooked Shipping —
the bodies are `#if !UE_BUILD_SHIPPING`, but the `UFUNCTION(exec)` metadata is generated pre-cook and
survives. A same-project Shipping/Development pair *measures* which reflected functions get hollowed
out instead of discovering it per-game. **This is the DI427 `check()`-gating story one layer up** —
same source, same engine, config the only variable.

**What a PDB genuinely could add, with a caveat that narrows it.** `Schlacht`'s `FHitResult` is the
one non-reflected struct (UE4 `.Actor` weak-ptr vs UE5 `HitObjectHandle`); it currently locates the
field by sub-field NAME and dumps the layout when it fails, which is already fairly robust. PDB type
info could pin the layout per version — except GROUND-TRUTH records that these StackOBot PDBs carry
**only partial merged type info** (`FFieldClass`/`UObjectBase`/`FUObjectItem` have no TPI record at
all). For layout and API-name questions the **installed engine source** is the better oracle.

-----

## AOB specificity index (§6) — MEASURED and feasible, build it. Block library (§4) second.

*Parent: [aob-block-library-eval.md](aob-block-library-eval.md), extended 2026-07-29 with §6.*
**Effort M · Risk low.**

**The problem it solves:** answering *"is this candidate AOB too generic?"* currently needs the full
~156 GB Ghidra corpus + ~53 GB `UE_Analyze_Data`. That makes pattern authoring single-machine,
non-contributable, and dependent on 200 GB surviving.

**§6 is now measured and the licensing question dissolves** — it ships a byte n-gram *frequency
table*, never code. Validated on UE 5.4.4 Shipping against all 151 patterns: **0 upper-bound
violations**, and monotone (bound <10 → max 4 measured hits; bound ≥1000 → max 852). Size ~9.3 MB
per binary at threshold 16, less as a max-count union.

Build in this order — §6 before §4, because §6 needs no legal call, is already validated, and
answers the question that actually blocks authoring:

1. `tools/pe/build_ngram_index.py` — union index over the self-built inventory
   ([reference-builds.md](reference-builds.md)). Offline, corpus machine.
2. Commit the index.
3. `tools/pe/aob_specificity.py` — AOB in; bound + limiting window + the run-<4 verdict out. Stdlib
   only, so it **could** run on the bare second machine and in CI — ⚠️ **but it does not, and nothing
   in the repo calls it** (audited 2026-08-01; zero references from `dll/`, `ui/`, `scripts/`,
   `build.ps1`, both workflows). Advisory tool, human-invoked only.
4. ~~Does a one-version index generalise?~~ **ANSWERED — see §6 of the eval.** Cross-*version* is
   fine (4.27-only index vs the 5.4 binary: 0 violations / 113). Cross-*codebase* is not: on the 58
   binaries the index never saw, `CLEAR` violates at **0.20%** with a real tail (`GNAM_UD2` bounds
   ≤15, takes 932 on FF7R). Cause is code coverage — stock templates contain no game code, and
   licensing means third-party code can never be indexed, so the limit is **structural**. Wording
   in the tool now says "quiet in stock engine code", never "certified".
5. ~~§4's shape blocks + `blocktest.py`~~ **DONE.** 340 blocks / 195 KB from 22 self-built
   oracles; `blocktest.py` is stdlib-only, runs in seconds, and is **wired into CI** — the first
   automated check `Himmel.h`'s patterns have ever had. Asserts *resolution*, not just matching:
   perturbing one pattern's displacement `adj` by 8 still matches but fails 15 blocks.

**4 of 5 steps are complete — step 5 was substituted, not done.** The eval's own build order
([aob-block-library-eval.md](aob-block-library-eval.md) "Build order") ends with
*"5. Gate authoring on it: a candidate clears the pre-filter before it earns a sweep."* The list
above quietly replaced that with the §4 block work (which is genuinely done and genuinely in CI) and
then declared the set complete. **Gating was never built**, which is exactly why nothing reads the
n-gram index. Two honest options, and picking one is the open decision:

* **Wire it up** — add `aob_specificity.py --tsv` to the CI step beside `blocktest.py` and fail on a
  regression in the CLEAR set. Cheap; makes the artifact load-bearing and its accuracy worth tuning.
* **Or retire the claim** — keep the tool as a human-run triage aid and stop describing it as part of
  a completed pipeline. Also legitimate; it is a good tool that simply is not a gate.

Do NOT tune the index's threshold before choosing: a knob nobody reads cannot be evaluated.
Measured 2026-08-01: **every `CLEAR` verdict comes from the threshold FLOOR (limiting window absent),
never from a stored bucket — CLEAR-absent 47 / CLEAR-present 0.** So `CLEAR` means "we have never
seen this window", and a higher CLEAR count indicates a *worse-covered* index, not a quieter pattern
set. (Reductio: AOBMaker's x86 index, which contains zero x64 code, certifies 109 of our x64
patterns CLEAR.)

What remains is optional and should wait for a real need:
* Re-extract blocks whenever a pattern is added/renamed — `blocktest.py` reports `skipped N` when a
  recorded `found_by` no longer exists in `Himmel.h`, so drift is visible rather than silent.
* Rebuild the n-gram index when new self-built Shipping oracles land (it only ever needs to grow).
* Neither tool is an acceptance gate, and that must not erode: **rule 5 still means the sweep.**

⚠ **Neither half is an acceptance gate.** Neither can say a pattern hits the RIGHT address —
`GNAM_XX_1` scores a clean bound of 57 and is `DECOY-ONLY`. `Himmel.h` rule 5 keeps meaning the
sweep; this is a pre-filter so the expensive run only sees plausible candidates.

⚠ **The trap that already bit once, recorded so it does not repeat:** the first scorer indexed only
n=6 and bucketed *"no literal run reaches 6 bytes"* as **rare** — so `GWLD_V3` (852 measured hits)
scored "<8". That is the absence-of-evidence trap `replay_patterns.py` warns about, in a new place.
Index n=4/5/6 and score at the largest n the longest run supports; **never let "unscoreable" fall
into the "rare" bucket.**

-----

## Palworld: re-point the corpus manifest at the D: archive (the live install has patched)

*Parent: same pass.* **Effort S · Risk low.**

Palworld updated 2026-07-29 (md5 `fb10d568…` → `a2dadf69…`, +11,776 bytes), so
`uv run python tools/ghidra/preflight.py Palworld --verify-hash` now correctly reports `id=MISMATCH`
against `H:\SteamLibrary\...`. Nothing is broken — the `.rep` is the artifact of record and
`D:\UE_Analyze_Data\Game Binary backup\Palworld` holds the exact corpus build (verified: its
`SparseDelegates` consensus is `148fb66b0`, the address hardcoded in `Himmel.h`'s `SPARSE_PAL51_1`
note). The backup was taken the day before the patch.

⚠ **DO NOT just re-run `build_corpus_manifest.py` — an earlier version of this item said to, and
that was wrong.** The generator NULLS `steam_buildid`/`size`/`sha256` on a drifted row (correctly:
it must never assert the wrong build), so regenerating would ERASE Palworld's `24181527`, which is
the only pointer to the SteamDB build the `.rep` was made from. **That value is now preserved in
[`tools/ghidra/corpus-provenance.tsv`](../tools/ghidra/corpus-provenance.tsv)** — a hand-made
snapshot that the generator must not overwrite. Regenerate the manifest only after confirming the
provenance snapshot is committed. `corpus-manifest.tsv/json` themselves stay generated — do not
hand-edit those.

The patch itself is now a **settled fact, recorded in GROUND-TRUTH.md**: every global moved
(+0x3300, Sparse +0x3180) and **not one pattern broke** — all six voter sets came back
character-identical. Do not re-measure this per patch.

`GOBJ_DI427_1/2/3` are the only patterns for which `UE4.27-DropIn` is the sole oracle, and what
they encode is the **32-byte `FUObjectItem`** (`shl r,5`). Those 8 bytes are `TStatId`, gated at
4.27 by `#if STATS || ENABLE_STATNAMEDEVENTS_UOBJECT` (`UObjectArray.h` @ `4.27.2-release`).
`STATS` is 0 in Shipping, so a Shipping sample adds nothing — Breeders and Maelstrom already
cover the stock 24-byte item.

Steps: import (one project, `-noanalysis` is fine for the gate) → derive truth from the PDB in
Python (`?GUObjectArray@@3VFUObjectArray@@A`, `?GWorld@@3VUWorldProxy@@A`,
`?GEngine@@3PEAVUEngine@@EA`, the sparse mangled name; GNames via
`FNameDebugVisualizer::GetBlocks` minus 0x10 — verify the 0x10 at 4.27) → add the `sweep.sh` row
and the `GROUND-TRUTH.md` block → full sweep → confirm `GOBJ_DI427_*` now land on it too.

Payoff: converts a sole-oracle dependency on an external store — where a patch can silently
replace the build, as happened to `ES2-0517` — into a locally rebuildable asset, and gives a
second three-config control group after 4.23.

-----

## In-game text: S2T conversion + local-LLM translation — EVALUATED (2026-07-24), mostly NOT BUILT

Full 41-agent evaluation in [text-translation-eval.md](text-translation-eval.md) (all 12 load-bearing
claims refuted or qualified). **In-memory text rewrite = rejected** (three UE-source-level walls: a
ProcessEvent hook can't see `SetText` §3-3; an in-place same-length overwrite doesn't repaint §3-4; and
`FString::Data` can't be repointed without corrupting GMalloc §3-1 — on top of the first-order **font
glyph-coverage** risk). The **offline `.locres` route wins outright** for the S2T half; LLM translation
belongs in an **offline pre-pass** (extract → translate on any GPU incl. a remote box → re-import), never
a live path. Open follow-ons, in priority order:

- **Phase 3 (SHIPPED, build 2368)** — `ReadFTextString` now decodes UTF-8 *and* UTF-16 display strings
  (`Utf8Helpers::DecodeFStringBuffer`) + UE5.4+ pointer-indirection probe; `ReadFString`/`ReadFUtf8String`
  torn-read fixed. ⚠️ **In-game-unverified**: whether STVoyager's UE5.6 ITextData header lands on a probed
  offset — if a re-test returns empty, CE-pointer-scan `2E1097B7000` for the offset chain (risk #3). **M · low**
- **Phase 1 — Locale switcher** (`Lektüre` module: `SetCurrentCulture` invoke + `locale_get`/`locale_set`
  + one UI card). Zero-write, solves "game has zh-Hant but the menu won't let me pick it". Smallest useful
  slice; validate on stock UE5.6 (Satisfactory / STVoyager). **S · low**
- **Phase 2 — Font coverage probe** (`UFont::FontCacheType` + composite-font cmap parse → Offline/covered/
  missing-N). Useful diagnostic even if translation is never built. **M · low**
- **Phase 0 (SHIPPED here)** — the one-page offline S2T/LLM workflow lives in
  [text-translation-eval.md](text-translation-eval.md) §附錄. **done**

-----

## 🔎 Audit #4 fixes (build 2554 — 2026-08-04; full detail in [audit-2026-08-04-findings.md](audit-2026-08-04-findings.md))

Fourth audit, and the first to cover **refactor** alongside bugs/leaks. Scope = the 96 shipped source
files / +15,372 lines changed since the audit #3 baseline (`af2ce50`). Run as two passes: **4a** swept 8
bug areas + 2 refactor areas; a **completeness critic** then mapped what 4a never read, and **4b** closed
those 6 gaps. 48 agents, test baseline 3110 green. **51 items kept** (2 HIGH · 14 MED · 32 LOW · 3 INFO),
**7 refuted** (listed in the findings doc — do not re-raise).

**Do not track individual status here** — that is the mistake audit #3's block made (one sentence said
"awaits in-game verification" for 13 fixes at once, so nothing could be ticked off). The findings doc is
the tracker; delete a row there when it ships and write it up in [dev-log.md](dev-log.md). This block only
records what the audit *is* and the two things that must not be got wrong:

- **✅ DONE (build 2560) — B6 + B27, one commit.** B27 = the Coordinate Library store was constructed and
  never passed (11 positional args into a 12-param ctor), so the whole feature never persisted; B6 =
  Clear-all had no pre-clear backup, harmless *only because* nothing persisted. Wiring now goes through
  `AppComposition.BuildMainWindowViewModel` with **required** parameters (verified: dropping the argument
  is now `CS7036`, not a silent no-op), and a `.preclear.bak` + confirmation guards the wipe. See
  [dev-log.md](dev-log.md) build 2560.
- **✅ DONE (build 2561) — B1 + B30 + B40, one commit.** The live test ran first and inverted the plan:
  `executeCodeEx` returned `nil` without raising, so (a) was real and (b) was *latent* — making "fix the
  arity alone" a certain session brick rather than a suspected one. Both halves shipped together, plus the
  serving-vs-parked split that lets a re-tick revive the DLL instead of tearing down someone else's proxy.
  A deliberate invariant ("no `executeCodeEx` in `[ENABLE]`") was **narrowed with its reasoning stated**,
  not dropped. See [dev-log.md](dev-log.md) build 2561.

**Two root causes, both worth fixing as patterns rather than site-by-site:** 4a's is *the report and the
reality are computed by different code paths* (a success message written by code that never observed
whether the operation ran); 4b's is *a cheap proxy signal substituted for a predicate this codebase
already computes* — filename instead of an export probe, a 1-second sleep instead of an actual signal,
directory mtime instead of the newest file inside — **and in 10 of 22 cases a sibling in this same repo
implements the real check correctly.** A secondary 4b thread, *silent defaults at composition points*
(B27, B31, B38, B45), is why B27's composition-root test is worth more than its one-line production fix.

**`ce-artifacts` is the area to give standing attention.** Three of 4b's five MEDIUMs live there, each can
leave a working setup broken with a confidently wrong message. **Partly closed since this was written**
(build 2747): CI now runs **eight** python gates, and `check_mailbox_contract.py` covers the CE surface
that had none — it hashes the mailbox contract and requires the version baked into every emitted script to
match the DLL. What is still uncovered is the **emitted Lua text itself** and the **CE-plugin entry path**;
`CeMailboxBailoutTests` asserts the generators' bail-out shape, but nothing executes the Lua.
`axaml-strings`, the AOT/dependency surface and the generated-proxy family came back effectively
clean, which is a real result worth recording.

-----

## 🔎 Audit #3 fixes (build 2168) — closed; FOUR subsections still owe something

⚠ **This heading said "CLOSED, archived" while carrying 694 lines.** The rollup did move to
[archive/todo-closed-2026-08-build-2715.md](archive/todo-closed-2026-08-build-2715.md) in 2026-08,
but 2026-08-23 work then accreted under the stub. On 2026-09-03 that was resolved three ways:
20 closure writeups (455 L) → [archive/todo-closed-2026-09-03-build-3369.md](archive/todo-closed-2026-09-03-build-3369.md),
5 subsections describing the FIXTURE (66 L) → `tools/ue-sample/README.md` (they were the only
copy), and the four below **kept here because their own bodies still say work is owed**.

All 23 scheduled items shipped; the rest were refuted or downgraded to optional cleanup.
The rollup moved to [archive/todo-closed-2026-08-build-2715.md](archive/todo-closed-2026-08-build-2715.md);
the per-finding detail was always in [audit-2026-07-14-findings.md](audit-2026-07-14-findings.md).

### ⭐ The conversion silently unrooted the column's sort, and the repo's own guard caught it

`DataGridSortWiringTests.Every_user_sortable_XAML_column_is_binding_rooted_or_has_a_comparer` failed
the moment the XAML changed:

```
LiveWalkerPanel.axaml / FieldGrid : DataGridTemplateColumn SortMemberPath="TypeName" Binding="(none)"
```

Avalonia resolves `SortMemberPath` by **reflection**, and under trimming that metadata survives only
for a property some compiled binding roots. As a `DataGridTextColumn`, `Binding="{Binding TypeName}"`
rooted it and the column was safe *for free*. Converting it to a template column removed that
binding — so the header would have animated and **done nothing in the shipped trimmed build**, while
working perfectly in every JIT test host and every Debug run.

⭐ **The shape worth remembering: making a column PRETTIER can break its SORT, because both ride on
the same attribute.** Nothing about "add a tooltip" suggests "check the sort wiring".

Fixed by rule (2) — an explicit comparer, exactly as the Value column already does:

```csharp
["TypeName"] = DataGridSortComparers.Ordinal<LiveFieldValue>(r => r.TypeName),
```

⚠ Rule (1) was **not** used even though the cell template's `Text="{Binding TypeName}"` is a
compiled binding and plausibly roots the property. The guard only credits the *column's own*
`Binding`, deliberately: it exists because audit #5 found six instances of one defect and a sweep
turned up four more, one of them argued away in a comment. Arguing with it is how the tenth happens.

⭐ **Both directions observed, not reasoned.** Deleting the comparer reproduces the failure above
(1 failed / 4706 succeeded, and it is the only one); restoring gives **4707 / 0**.

⭐ **Verified on the AOT-trimmed publish** (v1.0.0.3334, sha 9d422400, DumperTest Shipping) — which
is the only place the sort claim can be tested at all:

| check | observed |
|---|---|
| tooltip on a clipped cell | cell `ObjectPropert` → tooltip **`ObjectProperty`** |
| tooltip on the case that prompted it | cell/tooltip **`DataTableRows`** |
| sort ascending | header ↑, rows reorder to `BoolProperty ×3 → DataTableRows → ObjectProperty → StrProperty` (was offset order) |
| sort descending | header ↓, exact reverse |

Both sort directions, in the trimmed binary, are what close the risk the conversion introduced.

⚠ **An operational trap worth recording, unrelated to the code**: the address box silently ate a
hex address as Bopomofo (`0x1C607092740` → `0風注音量器度假使出任`) because the Windows IME was in
Chinese mode. `Shift` did not toggle it and `systemKeyCombos` is ungranted, so Win+Space is
unavailable — **clicking the taskbar language indicator does work** and is the route to use.

ℹ️ Two more tests in `LiveFieldValueTooltipTests` — `TypeTooltip` carries the whole name and is
`null` when empty; the XAML binds it on the same `TextBlock` as `Text="{Binding TypeName}"`, and
`SortMemberPath="TypeName"` is still present so the conversion cannot silently drop sorting again.

### ✅ V8 DLL half CLOSED 2026-08-23 `[V8-DLLHALF-2026-08-23]`; the one look is still owed

`tools/verify/v8_datatable_cap.py`. The three UI strings are already pinned by C# tests — but those
assert the **ViewModel's** strings from **synthetic** input, so they say nothing about whether the
DLL hands the ViewModel a correct `N`. It did not: every one of them passed throughout
`[DTROWMAP-2026-08-23]`, while a 100-row table reported 8. This closes the half they structurally
cannot reach.

| # | check | measured |
|---|---|---|
| 1 | truncated case | `Table_Big` → `row_count 100`, **64** rows at the default; `limit=1000` → 100/100; Caption decodes on **all 100** |
| 2 | **negative control** | `Table_Small` → `8/8`, nothing truncated |
| 3 | **N follows the data** | `V8_RebuildBigTable(77)` → new object, `77/77`, and `77` with **64** rows at the default |
| 4 | **N is exact** | `V8_RemoveOneTableRow()` → `76/76` |

⭐ **Checks 3 and 4 are impossible on a commercial game and are what make 1 meaningful.** A constant
that happens to read 100 passes check 1 forever; only changing `N` on demand proves the number is
read from the data. Check 4 then rules out an off-by-one or a capacity-vs-count confusion, which
check 3 alone would not.

⭐ The page size is **derived at runtime** from `Ubel.h` and the `CMD_WALK_DATATABLE_ROWS` handler
rather than hard-coded in the rig. ⚠ The first version of that derivation searched `Fern.cpp`
unscoped and matched **another command's** `request.value("limit", 200)`, reporting a disagreement
that did not exist — a detector has to be right about *where* it reads, not only about what it
matches. Now scoped to the handler block.

⬜ **Still owed, and it is one look:** whether the three strings are actually **painted** — not
clipped, not covered. `[PARAMSSORT-2026-08-22]` is the precedent: a correct VM string in a
`TextBlock` with no `TextWrapping` truncated itself.

-----

### ⚠ One unreproduced anomaly, recorded because it is exactly the shape AA2 is about

On the run with the broken control, **one decoy of eight read `9999`**. Chased rather than filed:

* it was genuinely a decoy — `walk_instance` reported `class=DumperTestHolderDecoy`, and it was not
  in the holder list;
* it held 9999 steadily for 6 s;
* ⭐ **but the freeze was NOT writing it**: `write_mem` of `-1.0f` to `addr+0x290` stuck for 6 s. A
  re-asserting freeze would have restored 9999 within a tick. So it was written **once**, not held;
* **not reproduced in four subsequent attempts** — three replays of the identical
  destroy→decoys→holders sequence (0/8 each, 100/100 holders frozen), plus the forced-recycle run
  above (0/24).

So: one write of the frozen value into a non-derived class, seen once in five runs, un-reproducible,
and not an ongoing hold. **Not filed as a defect** — one observation with no reproduction is not a
finding, and I could not exclude an artifact of the run whose control was broken. Recorded here
because if it ever reappears this is the second sighting, and the reproduction recipe plus the
`write_mem` discriminator are written down.

⚠ ~~Step 4 is closed; step 1 (old-DLL contract refusal) and step 5 (AA3, permanent rescan
failure) remain open.~~ **STALE — all three closed.** Step 4 `[AA2-STEP4-CHURN-2026-08-23]`;
steps 1 and 5 `[AA2-CONTRACT-AA3-STOP-2026-08-23]` (todo.md:1262), whose body states *"AA2/AA3
is closed end to end"*. This sentence sits inside the older step-4 section and was superseded by
the newer one inserted above it — it re-opened the row for two readers before being caught.

### ✅ CLOSED 2026-08-23 `[SEETHRU-DQ7R-2026-08-23]` — the See-through non-regression is now a MEASUREMENT, not an argument

`[SEETHRUNOOP-2026-08-22]` rewrote hit→actor resolution to try `Actor` → `HitObjectHandle` →
**`Component`** and take the first that walks up to an `AActor`. The obvious risk was regressing the
two hosts where See-through already worked, and the entry admits what it had instead of evidence:

> ⭐⭐ **Why this cannot regress the builds where See-through already worked** (Tower of Mask, DQ7R —
> **neither runnable here **when this was written**, so this argument had to carry the weight — ⭐ **DQ7R has since been MEASURED, see `[SEETHRU-DQ7R-2026-08-23]`; Tower of Mask is still untested****)

That blocker expired. DQ7R has been driven repeatedly since 2026-08-20 (four runs on 2026-08-23
alone, `[A6-SPAWN-DQ7R-2026-08-23]`). Run today on **DQ7R, UE 4.27, build 3334**, in-world at
艾斯塔德島, with `tools/verify/seethrough_arms.py run`:

```
enabled            : hidden_count=1  hidden_actors=['0x2203EF5E680']
POSITIVE CONTROL   : 0x2203EF5E680  bHidden=true  (bit 5, mask 0x20)   ok
                     detector (2) can FIRE     : PASS
after disable      : active=False hidden_count=0
  (1) hidden_count == 0        : PASS
  (2) every one restored       : PASS   0x2203EF5E680 bHidden=false
```

⭐ **What it hid is the point, not that it hid something.** The actor resolves to:

```
Landscape_1   class Landscape
super chain   Landscape -> LandscapeProxy -> Actor -> Object
outer         PersistentLevel (Level)
```

A real `AActor` subclass — so `ResolveToActor` produced an actor from the trace hit on the host the
argument was worried about. `hidden_count=1` is expected and not a weak result: `pierce_count=1`, so
only the nearest occluder is hidden by design.

⭐ **Two independent detectors, and the second was shown able to fire before it was trusted.** The
rig refuses a vacuous pass by construction: it FAILS if `hidden_count` never rises, and FAILS if the
DLL names an actor whose own `bHidden` bit is not set while hiding. Both gates were exercised —
`bHidden=true` during, `false` after, read back off the instance rather than taken from the hider's
own tally.

⚠ **Honest scope.** This shows See-through **works on DQ7R with the current resolution code**. It is
not a differential against the pre-fix binary (that build is not deployed anywhere, and the fix is
three builds old). What the row actually feared — that the rewrite broke a host where it used to
work — is answered for one of the two named hosts. **Tower of Mask remains untested.**

ℹ️ **Two things this run had to fix before it could measure anything**, both worth remembering:

* **The deployed proxy was build 3322 while `dist` was 3334**, and a deployed proxy OWNS the pipe —
  `inject.py` refused (`STALE MODULE(S) ALREADY MAPPED`) rather than silently measuring the old
  binary. `uv run python tools/verify/proxy_refresh.py refresh "DQ7R"` fixed it; the deployed file is now
  byte-identical to `dist/proxy/version.dll` (sha `983ade2d`). **10 of the 11 deployed proxies on
  this machine are still stale**, Geri's among them — refresh before any row that uses one.
* **`proxy_refresh.py` printed `(dist 3263)` for every refresh** — a hardcoded literal at `:122`,
  reporting a build it never read. It would have said "3263" while deploying 3334. Now derived from
  `dist/build_number.txt`. A verification tool quoting a number instead of deriving it is the exact
  failure the house rule exists to prevent, and it was inside the tooling.

## 🔎 Audit #3 RE-CHECK — measured 2026-09-08 (build 3423). Verdict: don't re-run it, sweep its blind spot

**Why this exists.** audit #3 is the only audit on this repo not produced by Opus 5, and its own
doc never records that. Measured from the git trailers: `abf1ce09` (the findings doc) through
`e75009b2` (the tracker close) is **24 commits, 22 of them `Co-Authored-By: Claude Fable 5`**,
including **all 12 named fix commits**; the 2 Opus 4.8 commits in the same window (`f66e6025`,
`40817bad`) are unrelated fstruct-invoke feature work carrying no finding id. For contrast:
audit #4 = Opus 5 / 48 agents, audit #5 = Opus 5 / 279 agents (summed from the per-segment counts;
the doc prints no total), audit #6 = Opus 5 / 100 agents. audit #3 states no agent total —
5 finders + a 10-cluster re-verification + 3 HIGH-lens skeptics is what its Method paragraph names.

Re-checked by a 12-agent workflow (4 evidence + 2 miss-hunts + 6 refute-mandated skeptics), every
`file:line` re-read at HEAD because audit-doc line numbers have drifted hard (`Schlacht::SetEnabled`
437 → 667; `TeleportViewModel` gate-off 2909 → 4397).

### ✅ What held — this is why the answer is NOT "re-run audit #3"

- **23 of 23 shipped fixes are still live at HEAD.** 22 `present`, 1 (`L5`) relaxed `>` → `>=`
  **deliberately** by `[CADENCEGAP-2026-08-22]`; its underflow guard is intact. Nothing was silently
  reverted in ~1,250 builds. Three changed shape and stayed correct: `L3`'s prescribed
  `exactMatch=true` became `Aura::FindInstancesDerivedFrom` (A6) with the substring hazard still
  closed by `ClassChainMatchesLower`'s per-level full-string compare; `M4`'s inline
  `MarkBackgroundWorker` moved into the shared `Routine::ReassertLoop`; `L4`'s prune guard was
  re-expressed `results.size() < cap` → `!rset.truncated`.
- **All 9 dropped items re-derived → 0 reopens.** `M6`'s family-uniformity premise still holds (the
  post-audit `Dunste` is *also* absent from both cleanup paths, reinforcing it); `L6`'s Welford
  `m2 >= 0` proof survives even the `gap == 0` samples the `>=` change re-admitted; `L20`/`L21` are
  moot (later fixes plumbed the ct and moved to `ObjectTreeFilter`). ⭐ **Fable 5's adversarial
  judgement was sound — the refutations were right.** The gap is in *coverage*, not in reasoning.

### ⛔ What it missed — 5 confirmed (1 more claim refuted), and they share ONE shape

Each survived a skeptic mandated to refute, checking all five collapse routes (didn't exist at 2168 /
out of scope / later code / audit #3 did raise it / different mechanism).

| sev | miss | found by |
|---|---|---|
| 🔴 | **Schlacht::Tick recorded INTENT, not effect** — `InvokeSetHidden` returns `bool`, both call sites drop it in one line each. See-through was a **no-op on non-Actors** while `hiddenActors`, `hiddenCount`, the pipe's `hidden_count`, the UI status string and `"disabled (N restored)"` all reported success | `d48441e7` 2026-08-22 `[SEETHRUTALLY]` — **6 weeks later** |
| 🔴 | **`SnapshotStore.OpenAsync` ran DROP-based schema init on every open, no mutual exclusion** — a concurrent first-open DROPs a just-captured snapshot | `3c637c56` 2026-07-22 (8 days later) |
| 🔴 | **DumpExplorer live match joins on bare class names, no game-identity gate** — another game's `.jsonl` does not fail, it "matches" | `5389fde4` 2026-08-01 |
| 🟠 | **Solide `Int8Property` written signed, read unsigned** — the drift loop can never converge; rewrites the same byte every 300 ms reporting permanent drift | audit #5 `AF8`, `ec72d7c0` |
| 🟠 | **PipeClient converts an UNEXPECTED pipe death into a token-less OCE** | audit #5 `AC10`, build 3262 |
| ⬜ | *refuted:* "Solide `ApplyToInstance` discarded the write result" — the refusal path it needs was added by `ec72d7c0` **5 weeks after** the audit; at 2168 the discarded bool had no reachable failure | — |

⭐ **The shape, and it is not random.** The first three were **inside functions audit #3 itself
rewrote that day.** `M1`/`M2`/`M3` all reason about the *contents* of `s_state.hiddenActors` and
`0f6f6e07` rewrote that disable path — nobody asked whether the set's contents were ever **true**.
`L11` quotes `InvokeSetHidden`'s false return and treats it as the **safe** outcome. `L21` filed an
INFO-tier helper-reuse nit in `DumpExplorerViewModel` ~60 lines below a bug that gives a confident
wrong answer on every UE title (every game has an `Object`, an `Actor`, a `Pawn`).

⭐ **And the audit's own cross-cutting root cause rested on a false premise.** `H1` states in
writing *"Unexpected pipe DEATH is safe because ReadLoop faults pendings with IOException, not
OCE"* — falsified by the two catch filters 30 lines away in the same method. The shared
`IsUserCancel(ct)` helper it recommended was **never built**, so the same shape was re-found later
as `AC10`.

### 📐 The coverage gap is structural, and no later audit touches it

audit #5's own header says #3 and #4 were both scoped *"files changed since baseline X"*; #4's
baseline **is** #3's endpoint `af2ce50`, and #5's predicate is *authored before 2026-06-01*. So:

- audit #3's window (`88ee170..af2ce50` = **2026-07-03 .. 07-15**, 164 commits, 229 non-doc files,
  +23,814/-958) has **22,853 lines still alive at HEAD, of which 100% have never been re-swept at
  line level by any later audit.** Not an estimate — tautological under `git blame`: a line still
  blamed into that range is a line no post-`af2ce50` commit touched, so #4 covers exactly zero of
  them by construction. Derive it, never quote it:
  `git rev-list 88ee170..af2ce50 | sort > S` then per file
  `git blame --line-porcelain HEAD -- <f> | grep -E '^[0-9a-f]{40} ' | awk '{print $1}' | grep -c -F -x -f S`
  (cross-validated against a second pass classifying by porcelain `author-time`: identical).
- ⛔ **HARD CORE: 80 files / 4,648 lines are unchanged since `af2ce50` AND cited by no later audit
  document at all** — never modified, never re-read, never mentioned. `dll/src/Grausam.cpp` is
  279/279 lines from that window, byte-identical since, and its only audit-#5 appearances are as a
  *precedent* for a Stark fix and inside a refutation.

### ⚠ Verification asymmetry — the audit's only HIGH is its least-verified fix

- **13 of 23 have a real headless rig** (all DLL-side, run on DumperTest 2026-08-21..24 with
  negative controls): `M1`/`M2`/`M3` `[M123-RESTORESET-2026-08-24]`, `M4`, `M5`, `L1`, `L2`,
  `L3`+`L4`, `L5`, and the rest of the DLL LOW batch.
- **10 have a unit test ONLY and appear NOWHERE in `verification-register.md`** — grep of the
  register for these ids is **zero hits**: `H1`, `M7`, `M8`, `M9`, `M10`, `L13`–`L17`, all UI-side.
  `H1` — a truncated snapshot committed as usable — rests on
  `Capture_DisconnectMidStream_DoesNotSaveUsablePartial` and has never met a real pipe. This
  violates the register's own single-owner rule at `:10164`.
- 7 were never fixed (the `L7`/`L9`/`L11`/`L18`/`L19`/`L20`/`L21` downgrades), re-derived above.

### ⬜ Actionable, in priority order

1. **⏳ IN PROGRESS — pattern sweep for the named blind spot, repo-wide**: a function that declares
   `bool`/an error code whose call sites drop it, and any count/status/log reported from *intent*
   rather than from re-reading the effect. Purely static, one screen per site, and **both #3 and #4
   walked past the Schlacht instance**. This is a *pattern* sweep, not an area audit — re-running
   audit #3 is the wrong spend given 23/23 and 0 reopens above.
2. **⬜ Sweep the 4,648-line hard core** (80 files, list derivable with the `git blame` recipe
   above), `Grausam.cpp` first — the lowest-coverage code in the repo.
3. **⬜ Give the 10 UI-side fixes register rows**, `H1` first with a real acceptance test.

### ✅ Two stale register rows found on the way (both corrected; the long-tail bullet on 2026-12-29)

`docs/verification-register.md:10451` still marks **Solide `L3`/`L4` ⬜**, and `:9894`'s long-tail
heading still names them unproven — both superseded by `[SOLIDE-L3L4-2026-08-23]`
(held=130 where substring predicts 108; 12/12 base and 12/12 **derived** forced, 0/8 decoys).

## 🔎 Blind-spot sweep ROUND 1 — 2026-09-08, build 3423. 5 confirmed, and the instrument was 76% blind

Round 1 of action (1) filed by the Audit #3 re-check above: hunt the shape both #3 and #4 walked past —
a discarded `bool`/status return (**shape A**), and a count/log/pipe field/UI string computed from the
ATTEMPT rather than from re-reading the EFFECT (**shape B**). 21 agents: 7 module finders over a
mechanical candidate list → 2 refute-mandated skeptics per group → a completeness critic.

**Raw: 61 defect claims → 13 skepticised (top 2 per group) → 5 confirmed, 8 refuted.**
Kill rate 62%, in line with this file's own "an agent sweep is ~half wrong before refutation".

### ✅ Confirmed (all re-read at HEAD; none is a list row — see the instrument section)

| sev | site | what lies |
|---|---|---|
| 🟠 MED | `dll/src/Dunste.cpp:217` `InvokeSetCollision` drops `UE5_CallProcessEventEx`'s `int32_t` and returns "the setter was **found**" as if it meant "collision **changed**" | `LOG_INFO("Fly: SetActorEnableCollision(%d) invoked")` + the `return true` all three call sites commit `s_state.collisionOff` from. **`-8` is not hypothetical** — ⚠ **but only via ONE of the two threads; corrected by round 2, see below.** The `WorkerLoop` arm (`Dunste.cpp:482` → the `:530` call) stands: `IsResponsiveFromLiveness(Unknown) == true` by contract (`Stark.h:129-133`), so the worker proceeds with the hook *inactive*, and `Frieren.cpp:2146` then returns `-8` for the marked thread. The `PendingRestoreLoop` arm (`:576` → `:612`) is **REFUTED**: that loop only starts from `StartPendingLocked()` at `Dunste.cpp:729`, inside the `else` of `if (Stark::IsGameThreadResponsive())` — i.e. only when `Stalled` — and `ClassifyGameThreadLiveness` (`Stark.h:112-113`) returns `Stalled` only past `if (!hookActive) return Unknown;`. **`Stalled` ⟹ hook active**, and `-8` (`Frieren.cpp:2146`) is only reached when `IsHookActive()` is **false**, because `:2109` dispatches to `EnqueueInvoke` first. Re-verified by hand at HEAD, not taken from the agent |
| 🟡 LOW | `dll/src/Aura.cpp:155` — a scan worker chunk that **throws** is swallowed by `catch(...)` which never sets the shared `deadlineHit` atomic | `Aura.cpp:8078` → `Fern.cpp:3224 data["deadline_hit"]` — the ONLY wire field that tells the UI the result set is truncated. A partial value scan renders as a complete one |
| 🟡 LOW | `dll/src/Ubel.cpp:3362` — `ReadMulticastDelegateArrayElements` drops both InvocationList header `ReadSafe`s | an unreadable element is published as the positive string `"(0 bindings)"` and counted in `readCount`; `Macht::ReadTArray` validates `Count`/`Max` but **never probes `Data`**, so a freed buffer passes the gate |
| 🟡 LOW | `ui/…/ViewModels/MainWindowViewModel.cs:1731` and `TeleportViewModel.cs:2006` — the CE AA-script clipboard fallback drops `CopyToClipboardAsync`'s `Task<bool>` | StatusText says *"copied as CE XML — paste into Cheat Engine's address list"* when nothing reached the clipboard. `IPlatformService.cs:49` states the contract verbatim (*"Returns true only when the text actually reached the clipboard"*) and **`InvokeParamDialog.cs:921-929` already handles it correctly** — the correct model exists in-tree |

⚠ **Two of these are families, not sites.** The clipboard defect has a **third** instance
(`LiveWalkerViewModel.cs:6209`) and the `Dunste` one a second (`Dunste.cpp:612`, PendingRestoreLoop
logging *"pawn collision restored"* off the same unchecked invoke) — both sit in the 30-item
unverified tail, both filed HIGH by their finder, neither yet skepticised. Fix by family.

### ⛔ Refuted (8) — do not re-raise

Both **Schlacht** follow-ups died, which is the useful negative result: `d48441e7`'s fix holds.
`Schlacht.cpp:366` (`Invoke` result dropped) and `:744` (`(N restored)` from the attempt set) were
each killed on ≥4 routes — `:744`'s premise was **factually false at HEAD**, because `d48441e7`
changed `restore` to the *applied* set. Also refuted: `Radar.cpp:1818` (the return **is** bound at
`:1803`), `Aura.cpp:6386` (`Macht::ReadSafe` writes the failure into the out-param before returning —
the result IS consumed), `Macht.h:354`, `Fern.cpp:6424` (documented, comment at `:6421-6423`),
`Frieren.cpp:1209`, `Wirbel.cpp:1128` (the comment at `:1093-1104` **forbids** consuming those
returns — *"Do NOT trust K2_SetActorLocation's return here"* — and the block ends in a re-read).

### ⛔⛔ The instrument was wrong three times, and the negative control caught it every time

⭐ **This is the transferable part.** The scanner was calibrated against the historical Schlacht defect
at `d48441e7^` — *"if it cannot see the bug that motivated the sweep, the list is worthless"*. It
failed that control **three** times, each for a different reason, and the third was found only because
the completeness critic went looking:

| pass | shape it could not see | C++ sites |
|---|---|---|
| 1 | the defect line starts with `for` — leading `if`/`for`/`while` heads were skipped wholesale | 65 |
| 2 | (heads peeled — control PASSES, and this is where the sweep was launched from) | **137** |
| 3 | **qualified calls**: the lookbehind `(?<![A-Za-z0-9_>.:])` rejected `Macht::ReadSafe(…)`, `p->f(…)` | **281**, of which **213 (76%) qualified**, 24 int-kind, 32 multi-line |

C# is worse: **17 → 115** (106 qualified). And pass 3 has its **own** blind spot, found by the same
control: statements inside a **lambda passed as a call argument** are invisible (depth never returns
to 0) — **66 bodies / 3,598 lines** in `dll/src`, of which `Aura.cpp` alone is 2,873, i.e. the entire
parallel-scan machinery. Pass 2 (line-based) sees those; pass 3 (statement-based) sees qualified and
multi-line. **Neither dominates — the UNION is the list.**

⭐ **The lesson, stated plainly: passing ONE negative control validated ONE axis, and was read as
validating the instrument.** The historical call happened to be *unqualified* and in the same
translation unit, so it could never have exercised the qualification rule. This is audit #4's own
lesson 1 (*"a fix verified against the list it was written from is not verified"*) wearing different
clothes. Reusable scanners: `scratchpad/discard_scan{,2,3}.py` (each keeps its calibration in `main`).

⭐ **The deciding measurement for round 2: 0 of the 5 confirmed findings came from a mechanical-list
row.** Only 2 of 13 skepticised candidates were list rows and **both were refuted**. List yield
**0/154**; hand-grep yield **5/5**. More triage of list output buys nothing — the next round must buy
hand-grep in unvisited regions.

### 📐 What round 1 structurally could not reach (measured by the critic, not estimated)

- **22 of 44 DLL modules had zero candidate rows** = 8,803 lines. Among them, four *siblings of the
  historical defect* — the same "hold a flag across a class tree" pattern: **`Edel` 439 + `Grausam`
  307 + `Hemmung` 550 + `Solide` 775 = 2,071 lines**. (`grp_feat` covered Schlacht/Renge/Laufen only,
  so `Grausam` was named in the prompt as *"read it in full"* and still produced nothing — treat it
  as un-swept, not as clean.)
- The **proxy family** `Lugner*` = 1,098 lines, zero rows, and 2 of them do emit log-count lines.
- **C#: 261 of 272 files untouched**, and **zero C# reporting channels were ever collected** — the
  channel loop in `discard_scan.py` is `for p in cpp_files`. Uncollected: **531 `StatusText =` writes**
  (613 counting Message/Summary/Result text), plus 25 `.axaml` files / 10,678 lines never scanned.
- The **CE Lua emission layer never scanned at all**: 18 generators + `CeXmlExportService` +
  `CeLuaHygiene` = 10,308 lines with **101 `showMessage(`/`print(` sites**, plus `scripts/*.lua` 2,762
  lines and `UE5CEDumper.CT` 929 lines.

### ✅ CLOSED — Round 2 — ranked by the critic, and the ranking follows the 0/154 measurement

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Round 2 was run and has its own results section below; round 3 followed it.

1. **CE Lua emission layer + the C# status surface.** Highest value *and* cheapest to adjudicate: a
   hit is a **CLAUDE.md rule violation with a named test file** (`CeMailboxBailoutTests` /
   `CeLuaHygieneTests`), not a judgement call — *"a bail-out that applied NOTHING must untick the
   record"*, *"never report a mailbox failure by guessing"*. Method: diff the other 17 generators
   against `SeeThroughScriptGenerator.cs`, which is the clean reference (re-reads `OffResult` at `:92`,
   gates on `state < 0` at `:94`). These land on a **user-visible claim**, i.e. MEDIUM not LOW.
2. **The 213 qualified-call statements**, split because the halves need different questions:
   (a) non-`ReadSafe` (~54) → ask shape A directly; (b) `ReadSafe` (165) → the discard **is** the
   documented idiom (the identical `ReadPtrAt` body appears verbatim in `Edel.cpp:53`, `Solide.cpp:79`,
   `Solitar.cpp:88`, `Hemmung.cpp:66`), so ask instead *"does the un-set out-param feed a COUNT or a
   published field?"* — which is exactly the confirmed `Ubel.cpp:3362` shape, with `Ubel.cpp:1933/1935`
   the same question unanswered.
3. **The 30-item unverified tail LAST** — but promote the two family duplicates named above now.

### ✅ CLOSED — Proposed gate #17 — `tools/check_effect_result.py` (design only, not built)

*Marker corrected 2026-12-29, nothing here is open. Closed by:* The design is refuted further down and gate #17 is declined in the census's Table D; three narrower gates were built instead.

A blanket "bool results must be consumed" rule is **noise**: 209 of 256 C++ bool discards are
read/query calls (`ReadSafe` 165 alone) and it would open with ~209 waivers. What is maintainable:
an **allowlist of ~25 effect-appliers** (`InvokeSetHidden`, `InvokeSetCollision`, `TeleportPawnTo`,
`SetEnabled`, `SetGodMode`, `SetDilation`, `ApplyToInstance`, …) in `tools/effect-appliers.tsv`,
matched by the union splitter so it sees `Ns::f()`, `p->f()` and multi-line calls, **baselined** like
gate #4's `aob-specificity-baseline.tsv` rather than zero-tolerance. Cost at introduction: **23 sites**;
steady state one baseline line per new site. ⚠ Exclude the param-buffer packers (`WriteVecParam`,
`WriteFloatParam`) — they build a ProcessEvent argument buffer, they are not effects. `[[nodiscard]]`
has better semantics but is unused repo-wide and needs a build-output decision the gate harness avoids.

## 🔎 Blind-spot sweep ROUND 2 — 2026-09-08, build 3423. 10 confirmed, and the proposed gate is refuted

Round 2 went where round 1's 0/154 list yield said to go: **hand-grep in unvisited regions**, not more
triage. 28 agents over the CE Lua emission layer (10,308 lines) + the standalone `.lua`/`.CT` (3,691),
the C# status surface (477 writes / 23 files), the 213 qualified-call sites round 1's scanner could not
express, the four never-swept sibling modules (2,071 lines), and the two promoted families.

**Raw: 112 defect claims → 18 skepticised → 10 confirmed, 8 refuted.** ⭐ **Again 0 of the confirmed
came from a candidate row** — `celua-A` states it outright: the rows are `[ENABLE]`/`[DISABLE]`
literals, while *the defect is the ABSENCE of an untick, which no claim-site list can surface.*

### ✅ Confirmed (10)

| sev | site | what lies |
|---|---|---|
| 🟠 MED | `scripts/UE5CEDumper.CT:879` — the **shipped** `.CT`'s inject record unticks with `memrec.Active = false` **immediately inside `[ENABLE]`** | CE's `TMemoryRecord.setActive` (`memoryrecordunit.pas:2573`) opens `if state=fActive then exit;` and only assigns `fActive` **after** `autoassemble` returns, so the untick **no-ops** and the row stays ticked over an injection that never happened. Then `[DISABLE]` runs a real `UE5_Shutdown` against a proxy this script never injected — which is **audit #4 B30**, named in the file's own comment three lines above |
| 🟡 LOW | `scripts/ue5_freeze_helper.lua:170` — the same immediate untick in **SAMPLE 1**, the block the file sells at `:137` as *"copy this whole thing"* | and its parity claim at `:132-133` (*"the same shape UE5DumpUI's own generated scripts use"*) is **false at HEAD**: `FreezeScriptGenerator.cs` emits `CeLuaHygiene.DeferredUntickLua` at `:93/:106/:243/:256`. A user who copies the sample reproduces `[FREEZESTUCK-2026-08-18]` |
| 🟡 LOW | `ui/…/Services/InvokeScriptGenerator.cs:134` — `AppendIdleWait` called **without `onUnreadable`** | so `CeLuaHygiene.cs:186` folds "mailbox unreadable" into "busy", and a **dead game process** is reported as *"Another CE script or a previous invoke is still mid-command; try again in a moment."* Straight against the MUST-rule *"never report a mailbox failure by guessing"* |
| 🟡 LOW ×2 | `LiveWalkerViewModel.cs:4362` and `:4866` | *"Copied: N objects, M XML lines."* / *"CE AA script copied"* over a discarded clipboard write |
| 🟡 LOW | `Views/PropertyXrefDialog.cs:487` | drops **both** AOBMaker `Task<bool>` results and paints a green success label |
| 🟡 LOW | `dll/src/Aura.cpp:6386` | reports `"(0 bindings, sparse)"` for a delegate whose `bIsBound` byte **read 1**, when the InvocationList header reads faulted |
| 🟡 LOW | `dll/src/Ubel.cpp:3051` | `TArray<TLazyObjectPtr>` publishes a **fabricated all-zero FGuid** and counts it in `readCount` when the element reads fault |
| 🟡 LOW ×2 | `TeleportViewModel.cs:1847` / `:2344` | Stealth *"Reset"* reports a release it never sent when the candidate is null (**the DLL keeps holding**); Time-dilation Apply promises an override *"applies once a pawn exists"* when `SetDilation` stored nothing |

⭐ **One root cause covers three of the CE Lua rows**: `CeLuaHygiene.AppendIdleWait`'s `onUnreadable`
parameter (`CeLuaHygiene.cs:163`, used at `:186` as `onUnreadable ?? onBusy`) is passed by only **2 of
its 5** call sites. The toggle-shaped wrapper `AppendIdleWaitOrBail` (`:540-564`) always distinguishes
correctly, so every generator that goes through it is clean. **The fix is 3 arguments, not 3 rewrites.**

### ⚠ A round-1 claim, corrected — and the correction is re-verified by hand

Round 1's `Dunste.cpp:217` MEDIUM **stands**, but its reachability argument was **half wrong** and the
row above has been edited in place. `-8` needs `IsHookActive() == false` (`Frieren.cpp:2109` dispatches
to `EnqueueInvoke` before the `-8` at `:2146`), and `PendingRestoreLoop` only starts when the thread is
`Stalled`, which **implies hook active** — so the `:576`/`:612` arm cannot reach `-8` at all. The
`WorkerLoop` arm survives *because* `IsResponsiveFromLiveness(Unknown) == true` by documented contract
(`Stark.h:129-133`), so the worker proceeds with the hook inactive. ⭐ **The refuting agent was right
and the round-1 write-up was wrong; this was re-read at HEAD before editing, not taken on trust.**

### ⛔ Refuted (8) — do not re-raise

`Dunste.cpp:530` (a **duplicate** of round 1's own confirmed row — three call sites, all already
enumerated there) · `Dunste.cpp:612` (above) · `Schlacht.cpp:366` and `Wirbel.cpp:1128` — **refuted a
second time, independently**, which is the strongest evidence yet that `d48441e7` and the
*"Do NOT trust K2_SetActorLocation's return here"* comment are both right ·
`Schlacht.cpp:640` · `Wirbel.cpp:619` · `TeleportScriptGenerator.cs:126` ·
`LiveWalkerViewModel.cs:5389`.

### ⛔ A test-coverage hole that let two of these survive two audits

`CeMailboxBailoutTests.cs:317-335` builds its corpus from
`Directory.EnumerateFiles(services, "*ScriptGenerator.cs")` filtered on the literal `"[ENABLE]"`.
`CeXmlExportService.cs` emits `sb.AppendLine("[ENABLE]")` at `:1334`, `:1537` and `:1709` — it passes
the **content** filter and is excluded purely by the **filename glob**. The suite's own guard
`emitters.Count >= 12` still passes, **so the hole is invisible**. Same shape as this file's
`[PROXYDEPS]` lesson: the assertion counts what it collected, not what exists.

### 📐 Coverage after both rounds (derived, not estimated)

- **dll/src is spent.** 237 of the 293-site shape-A population examined (**81%**); the last two DLL
  arms (72 qualified/int-kind sites + 2,071 sibling lines) returned **0 between them**; both DLL
  confirmations are LOW and both are `ReadSafe` siblings. Round 1 got 5 from the DLL, round 2 got 2.
  **A third DLL sweep is not worth an agent.** Residue, if ever wanted: `Fern.cpp` 26, `Wirbel.cpp` 26,
  `Frieren.cpp` 18.
- **Never walked back to their producers by either round:** 536 `LOG_*` sites in `dll/src` (234 carrying
  a count/outcome token) and **50 outcome-shaped pipe fields in `Fern.cpp`**. The canonical Schlacht
  defect lied through exactly one of those 50.
- **The C# dropped-bool population — 104 sites — was never enumerated by either round.** Round 2's C#
  axis was the *status surface*, a different cut. The three C# findings it did produce were incidental.

### ✅ The sibling-module null is REAL this time, and the distinction matters

Unlike round 1's Grausam null, the 0 here is evidence of clean code, proved three ways: the shape-A
density in that family is ~1 site per 115 lines (**denser** than the DLL average — the agent was not
reading empty ground); four of the modules (`Flamme` HintCache, `Linie` fire-counts, `Sense` telemetry,
`Methode` CE menu glue) have **no claim channel to lie through**; and `Dunste`, the one real effect
applier, is written *against* this shape on purpose — `:220` logs *"invoked"*, not *"applied"*, and
`Fern.cpp:6006-6007` discards three `int32_t` returns but publishes `flyStatusJson(st)` built from a
**re-read** of live state. That is the corrected Schlacht pattern already in place.
⚠ What reading genuinely **cannot** settle here belongs in the register, not in a sweep: whether
`Dunste`'s MOVE_Flying re-assert **wins the race** against the engine is observable only on a game.

### ⛔ Gate #17 as proposed in round 1 is REFUTED — do not build it

Scored against the evidence: an allowlist of ~25 **effect-appliers** over `dll/src` catches **0 of
round 2's 10** (the two DLL rows are `Macht::ReadSafe` — a *reader*; six are C#; two are `memrec.Active`
placement in `.lua`/`.CT`) and **0 of round 1's 5**. Worse, the allowlist *is* the failure mode this
repo has already measured: `tools/check_property_family.py`'s own header records that G12 shipped
*"Both writers now go through here"* when **there were three**, and concludes *"a prose invariant plus
a hand-counted writer list is what failed; counting them mechanically is the fix."*

**What the evidence supports instead — three small gates, none needing curation:**

1. **17a — CE Lua untick placement.** Population 17, mechanically separable with **zero curation**:
   flag `memrec.Active = false` lexically inside an `[ENABLE]` block and **not** inside a
   `createTimer`/`OnTimer`/`OnClose` closure. Catches `CT:879`, `freeze_helper.lua:170` **and the
   still-unreported `ue5_invoke_helper.lua:45`**; auto-refutes `TeleportScriptGenerator.cs:220/:281`,
   `BakedScriptGenerator.cs:431` (inside `t.OnTimer`) and `CoordLibraryScriptGenerator.cs:645`
   (`OnClose`, documented). **No baseline needed** — the correct count outside
   `scripts/tests/untick_bailout_test.lua` is **0**. Cheapest of the three and the only one that
   catches a MEDIUM.
2. **17b — C# dropped `bool`/`Task<bool>` with a nearby success claim.** No allowlist: the return type
   is in the declaration. Population 104, ≥24 within reach of a claim.
3. **17c** — the `Fern.cpp` outcome-field cut, if the first two prove maintainable.

### ✅ CLOSED — ROUND 3 — finish two ENUMERATED families, 59 sites. Not another sweep.

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Round 3 was done; its results section follows.

Both first members were **3-for-3**, and both lists already exist:

- **`CopyToClipboardAsync`** — **42** dropped sites in 21 files; **54 of 56 call sites discard the
  `Task<bool>`**; only `InvokeParamDialog.cs:921` and `PropertySearchViewModel.cs:736` check it.
  **≥20 of the 42 sit within 22 lines of a success-shaped status write.** 4 confirmed so far.
  ⚠ Already-visible residue in a file round 2 *opened*: `PropertyXrefDialog.cs:458`, a green
  *"Copied:"* over a dropped write — **the family is not exhausted**.
- **AOBMaker bridge `Task<bool>`** — **17** dropped sites (`NavigateHexViewAsync` 9,
  `NavigateDisassemblerAsync` 4, `CheckAvailabilityAsync` 2, `CreateAAScriptAsync` 1,
  `CreateMemoryRecordAsync` 1), 8 of them in `PointerPanelViewModel` alone. 2 confirmed.
- Plus **one targeted read, not a sweep**: `scripts/ue5_invoke_helper.lua:45`, the third immediate
  `[ENABLE]` untick — in a region round 2 reported 100% swept.

⭐ **A round-3 agent reads 59 sites, not 44,000 lines.** That is the whole argument for doing it, and
against a third sweep.

## 🔎 Blind-spot sweep ROUND 3 — 2026-09-08. Both families CLOSED, and the sweep is FINISHED

Round 3 did no searching — it classified. 20 agents over the two families rounds 1–2 left enumerated
but unfinished. **86 sites reviewed → 36 defect claims → 12 skepticised → 8 confirmed, 4 refuted**
(2 of the 4 refuted purely as **duplicates** of already-confirmed rows, which is the process working).

### ✅ Final counts, re-derived by grep at HEAD — and every earlier count was wrong

| family | sites | CONSUMED | DEFECT | dropped-no-claim |
|---|---|---|---|---|
| `IPlatformService.CopyToClipboardAsync` | **57** (62 raw grep − 5 decl/comment) | **2** | **29** | 26 |
| `IAobMakerBridge` (7 methods) | **55** | **42** | **0** | 13 |

⚠ **Three independent counts, three different answers**: round 2's agent said 56 / 17, this session's
own scanner said 57 / 53, the closing grep says **57 / 55**. Only the clipboard number survived.
That is audit #4's B34 lesson landing again — *a rule applied to an enumeration that counted wrong* —
and it is why round 3's brief ordered agents to re-count from code. They found **10 sites the scanner
missed** (all `CONSUMED`, so no findings were lost, but the enumeration was wrong by 6/10 in one file).

The 2 consumers among 57 clipboard sites are `PropertySearchViewModel.cs:736` and
`InvokeParamDialog.cs:921`. **Everything else drops it**, and the contract
(`Core/IPlatformService.cs:30-49`) says the return is the *only* failure signal — it never throws — so
every `catch (Exception ex) { _log.Error(...) }` around these calls is **dead code for a real
clipboard failure**.

### ⭐ Why the two families diverge 51% → 0%, which is the load-bearing finding

It is **not** code quality, and **not** line count. `IAobMakerBridge`'s callers were written *against a
fallback*: every `CreateAAScriptAsync` site has a clipboard branch to fall to, so the bool **had** to be
tested to pick the branch — 42/55 consumed, **0 defects**. `CopyToClipboardAsync` is the **last link
with nothing to fall back to**, so testing it buys the author only an honest message — 55/57 dropped,
29 defects.

⭐ **The predictor is: a TERMINAL call with no fallback branch, whose documented contract makes the
return the only failure signal.** In all of C# that description fits exactly one interface method.
Recorded as a method lesson in [working-lessons.md](working-lessons.md) §2.x.

### The 29 clipboard defects come in three sub-shapes, and only one is dangerous

- **(a) DELIVERY copy — the clipboard IS the deliverable** (a CE script/XML the user is told to paste
  into Cheat Engine). **14 sites, 14 of them defects, zero dropped-no-claim in this sub-population.**
  Losing one means the user pastes **stale clipboard content into CE and runs it**.
  `InstanceFinder:834/1043` · `LiveWalker:4362/4701/4866/6209/6308` ·
  `MainWindow:1731/1940/1998/3175` · `Teleport:2006/2048/4103`.
- **(b) CROSS-FILE claim through an `Action<string>` event — architecturally unrecoverable.** 4 sites
  (`MainWindowViewModel.cs:1289/1508/1559/1654`) whose claim lives in *another file*
  (`LiveFuncsViewModel.cs:395`, `InterestingPropertiesViewModel.cs:545`, …). The event is
  `Action<string>`, not `Func<string,Task<bool>>`, and the raiser sets its status **synchronously
  before the async handler has run** — so no call-site fix and no single-file gate can reach these.
  Fixing them is an **API change first**.
- **(c) The convenience copies** — an address, a name, a class name. 26 dropped-no-claim, LOW at worst:
  the user re-clicks.

⭐ **A fourth in-tree correct model, and the best one**: `PointerPanelViewModel.cs:1114/:1142`
`ReportSymbolRegistration(success, …)`. Its doc at `:1146-1177` records that **both sites once branched
the bool only to pick `_log.Info` vs `_log.Warn`, "so the panel looked identical whether CE had
registered the symbol or not"** — i.e. the maintainer has already fixed one instance of this exact
family, in this file, and **the fix was a shared reporter helper**, not 14 edits.

### ⛔ Gate 17b as scoped is REFUTED — ship a narrower one

"A discarded `bool`/`Task<bool>` whose success is then claimed" has **no maintainable
implementation**, measured rather than argued:

1. **Naive discard is 47% false positive** — 55 hits, 29 defects, 26 legitimate. Correct count is 26,
   i.e. a **baseline**, which `check_ce_untick_placement.py:28-33` refuses by name.
2. **Adding "…and success is claimed" needs the exact allowlist 17a exists to avoid** — the 29 claims
   land in **9 distinct sinks** (`StatusText`, `LookupStatusText`, `GroupStatusText`, `DiffStatusText`,
   `CoordStatus`, `_statusLabel.Text`, `_resultLabel.Text`, `_log.Info`, and a **colour literal**
   `#4EC9B0`), and a tenth arrives with the next panel. Word-matching is worse: all 26 legitimate sites
   carry `_log.Error("Failed to copy …")` within 6 lines.
3. **It structurally cannot see 4 of 29 (14%)** — sub-shape (b), the only ones not fixable at the call
   site.

**✅ 17b — "no discarded DELIVERY copy".** Match a `CopyToClipboardAsync` whose result is discarded
**and whose argument is a generated script/XML** (`CheatTableBuilder.WrapAaScriptXml`,
`CeXmlExportService.Generate*Xml`, or a local named `xml`/`script`). **Measured: 14 hits, 14 defects,
0 false positives.** The discriminator is real, not lucky — all 26 legitimate sites copy an address, a
name or a class name, and **none** copies a script. Correct count **0** after the 14 are fixed, and it
stays 0 by construction. **No baseline**, for the same reason 17a needs none: *pick a predicate whose
legitimate population is EMPTY, rather than one whose legitimate population must be enumerated.*

⬜ **Optional stronger form — a decision, not a gate proposal**: split the API. Keep
`Task<bool> CopyToClipboardAsync` for delivery, add an explicitly-named fire-and-forget sibling for the
26 convenience copies. 17b then becomes *"no discarded `CopyToClipboardAsync` anywhere"* — correct
count 0, no argument heuristic, and **the sibling's name is its own negative control**. Coverage goes
48% → 100%. It is an API change first.

### ⛔ THE SWEEP IS FINISHED. Do not run a round 4.

Not a judgement — **one grep**. Every `bool`/`Task<bool>`-returning method on every
`ui/UE5DumpUI/Core/I*.cs` interface was enumerated: **17 methods** (`IAobMakerBridge` ×6,
`IPlatformService` ×6, `IProxyDeployService` ×4, `ILogCompressionService` ×1). Two were the families
just closed (112 sites). Every call site of the other nine was checked: `DeployAsync` (×2),
`UndeployAsync`, `MoveToRecycleBin`, `IsOurProxyDll`, `TryAcquireSingleInstance` — **all consumed**;
three have no discarding call site at all. **Outside the two families the entire C# shape-A population
is 1 site and 0 defects** (`App.axaml.cs:49 ActivateExistingInstance`, which shuts the process down two
lines later and has nowhere to make a claim). **There is no third family.**

⭐ **Round 2's "68 Services files / 24,651 lines" framing was the wrong predictor and cost nothing only
because it was checked before being spent.** The two families sit in the *same layer, the same files,
often the same method*, at 51% and 0% defect density. Line count predicted nothing.

**Sweep totals across all three rounds: 23 confirmed** (1 🟠 MED in a shipped artifact, fixed with
gate 17a; the rest LOW), **20 refuted**, one round-1 claim corrected, one gate shipped, one gate
designed and one gate design refuted.

### ✅ FIXED 2026-09-08 — sub-shapes (a) and (b) are closed; gates 17a + 17b hold them

1. ✅ **All 14 delivery copies** (sub-shape (a)), in three batches: `89887dee` (5) · `cb80ae95` (9),
   through `Helpers/ClipboardDelivery` — a shared reporter on the `ReportSymbolRegistration` model,
   not 14 hand-written branches. **Gate 17b `tools/check_clipboard_delivery.py`** now holds the count
   at 0. Red-before proved for all 14 without hand-waving: stashing batch 3 names 9, and running the
   gate's scanner over `git show 89887dee^` names 7 — 9 + 7 − 2 overlap = **exactly the 14 the critic
   predicted, site for site**.
2. ✅ **The API split, sub-shape (b)** — `7de16071`. `RequestCopyText` is now
   `Func<string, Task<bool>>`. ⭐ **The defect there was ORDERING, not a dropped bool**: as an
   `Action<string>` the handler was an async lambda, so `Invoke` returned at its first `await` and the
   VM's `StatusText = "Copied …"` ran **before the clipboard was touched** — even a handler that knew
   it failed had nowhere to put the answer. `MainWindowViewModel`'s own comment said it out loud
   (*"Status text already set by the VM"*). 17 edit points, 7 files, no logic redesign; AXAML bindings
   untouched because CommunityToolkit strips the `Async` suffix. Also removed 5 `async void`-shaped
   handlers.
3. ⬜ **Still open: the round-3 tail** — the ~11 convenience copies that *do* carry a claim
   (`ClassPivot:1201`, `DumpExplorer:309`, `RelatedObjects:177`, `Snapshot.Group:285`,
   `SnapshotViewModel:1536`, `SpcQuery(.Group)`, `InstanceFinder:1020`, `FunctionPropsDialog:386`,
   `PropertyXrefDialog:458`, `TeleportViewModel:1483`). Already classified — they need fixing, not
   more verification. ⚠ These are **deliberately outside gate 17b's predicate**: they copy an address
   or a name, and folding them in is what would turn a 0-baseline check into a 26-line waiver list.
   Their claims should simply stop asserting a copy that was not checked.

⭐ **A gate's own negative control earned its keep three times in one session.** 17a's marker anchor
missed `<AssemblerScript>[ENABLE]` and hid the one LIVE defect; relaxing it then matched a trailing
comment and hid another; 17b's first draft read a leading `if (!sentToCe)` head as consumption —
the exact shape of 5 of its 14 targets — and reported **CHECK OK over a tree that still had them**.
Every one was green before the control said otherwise. See [working-lessons.md](working-lessons.md)
§1.2a.

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): (no own tag) blind-spot sweep round 3: D1-D5 + CE Lua fixes, gates 17a/17b. Grep the tag; tags resolve across files.

### ✅ CLOSED — FILED, not forgotten — the Fly report publishes the WISH, not the FACT

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Fixed as `[FLY-REPORTS-WISH]` (archive/todo-closed-2026-12-29-build-3831.md); fly_get_state now publishes the pawn's own collision flag, checked by tools/verify/census_pass2_pipe_checks.py.

Found by D1's checker alongside the defect, and deliberately **not** folded into the fix
because it is a pipe-contract + UI change rather than a correctness one:

- `Fern.cpp` publishes `data["noclip"]` from `s_state.noclip` — **what was asked for**. The
  fact (`collisionOff`, and now whether the invoke was actually *applied*) reaches **no**
  channel: not the pipe, not `FLY_OP_GET_STATE`.
- ⚠ And `collisionOff` **cannot simply be published as the fact**: B8 gives it *"intended, and
  retrying cannot help"* semantics, so a game whose pawn class has no setter records `true`
  while the pawn is fully colliding. Publishing it would ship a **new** lie. It needs a
  tri-state (`COLL_ON` / `COLL_OFF_APPLIED` / `COLL_NOT_APPLIED`).
- `FlyStatus.Noclip` is **already dead on the C# side**: `ApplyFlyReadout` never reads it, and
  the `✈ Fly ON (noclip)` badge is built from the local checkbox — **it never asks the DLL at
  all**.
- ⭐ The in-tree model is `Solitar.cpp`'s `GetGodMode()`, which resolves `bCanBeDamaged` on the
  live pawn every call and returns the **observed** bit; and `Fern.cpp`'s fly handler already
  discards three `int32_t` returns but publishes `flyStatusJson(st)` from a **re-read** — the
  corrected pattern is next door.

### ⬜ Still open from the sweep

- The **~11 convenience copies that carry a claim** (`ClassPivot:1201`, `DumpExplorer:309`,
  `RelatedObjects:177`, `Snapshot.Group:285`, `SnapshotViewModel:1536`, `SpcQuery(.Group)`,
  `InstanceFinder:1020`, `FunctionPropsDialog:386`, `PropertyXrefDialog:458`,
  `TeleportViewModel:1483`). ⚠ Deliberately outside 17b's predicate — folding them in is what
  turns a 0-baseline check into a waiver list. Their claims should stop asserting an unchecked
  copy; that is a different fix from routing them through `ClipboardDelivery`.
- `TeleportViewModel:1847` / `:2344` (Stealth Reset reports a release it never sent; Time
  dilation promises an override `SetDilation` stored nothing).
- ⚠ **D2's deliberate residual**: a worker fault now reports through `deadline_hit`, so the UI
  says *"DEADLINE HIT, this scan is partial"* for a cause that was not a deadline. The partial
  claim is true and the log names the real cause; a second wire field would mean a protocol
  change plus `PartialResultNotice.DeadlineClause` and its 8 emit sites, and that string is
  pinned by 3 test files.
  ⚠ *Corrected 2026-09-10 (`[PATTERN-P5-2026-09-10]`). `DeadlineClause` has **one** call site
  (`ScanSuffix` → `InstanceFinderViewModel.cs:647`), both then and now. The **eight** are the
  fault-reachable `deadline_hit` renderings at e6360903. They are listed here so that "not through
  `DeadlineClause`" is never again read as "not recorded":*
  - *`ScanSuffix`;*
  - *the four batch cells: `GameClassFilterViewModel.cs:362`, `InstanceFinderViewModel.cs:978`,
    `InterestingPropertiesViewModel.cs:241`, `PropertySearchViewModel.cs:814`;*
  - *`LiveWalkerViewModel.cs:2679`;*
  - *`ValueSearchViewModel.cs:1025`;*
  - *`PropertyXrefDialog.cs:430`.*

  *The group scan's `:1448` is not one of them: that loop is serial and has no fault cause.*
- ⚠ **What no test reaches**: D4's three walker early-returns need a live `FSparseDelegateStorage`
  and the AOB resolver, and every D1 call-site path needs a running game with the PE hook down.
  The pure cores are pinned; the call sites are reviewed, not tested. Live rows for these belong
  in [verification-register.md](verification-register.md), not here.

## ✅ Live verification round 1 — 2026-09-08, DumperTest dev (UE 5.4), DLL 3457

First live pass over the blind-spot sweep's DLL fixes. Engine confirmed really up before
anything was believed: **25,229 objects**, offsets `validated: true` — not the coherent
zeros a dead engine reports.

> 📦 **Archived 2026-10-28:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): D5-LAZYGUID-2026-09-08, D3-DELEGATEARR-2026-09-08. Grep the tag; tags resolve across files.

### ✅ CLOSED — D4 — the fix FIRES, and immediately surfaced a real defect underneath it

*Marker corrected 2026-12-29, nothing here is open. Closed by:* The defect underneath was fixed as `[D4B-DELEGATEPAD-2026-09-09]`, archived 2026-12-29 as closed.

`OnActorHit` (now bound) reads **`(sparse, bound — invocation list unreadable)`**. That is the
new string, replacing what would have been `(0 bindings, sparse)` — so the repair does what it
was written to do: it turned a silent false claim into a visible "I could not read this".

⚠ **But a delegate with one live subscriber should not be unreadable.** The walker found the
entry in `FSparseDelegateStorage` (`ownerFound && nameFound`, or the guard above would have
taken a different branch) and then failed to read its `InvocationList` header. Filed below.

### ⛔ THE FIXTURE HAD NO HOST FOR D3 OR D4 UNTIL TODAY

Asked of the RUNNING game, per `tools/ue-sample/README.md` rule 1 — never answer "does
fixture X exist?" by grepping the mirror:

- **D5** `Arr_LazyPtr` — present, verified above.
- **D4** — 16 `MulticastSparseDelegateProperty`, **all reading `(sparse, unbound)`**. With
  `bIsBound == 0` Ubel rejects before `Aura::WalkSparseDelegateBindings` is ever called, so the
  fixed path was unreachable. A probe over the level found **no bound one anywhere**.
- **D3** — **absent**. 16 `ArrayProperty` on the actor and not one with a `Multicast*` inner,
  so `ReadMulticastDelegateArrayElements` had no host at all.

Added to the fixture (both documented in `tools/ue-sample/README.md`, which
`check_ue_sample_values` gates — it failed the moment the UPROPERTY landed undocumented, which
is the gate doing its job): `Arr_MulticastDelegates` (2 elements, unbound on purpose — the row
under test is the element HEADER read) and `OnActorHit` bound to an empty `D4_OnActorHitProbe`
in `BeginPlay`.

⚠ **Packaging: Development only.** `capture_package_identity.py` then exits 1 **by design** and
names the reason — `Shipping` and `DebugGame` are now STALE, built before the source edit. Do
not read a value from those two until they are repackaged.

-----

> 📦 **Archived 2026-10-28:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): D4B-DELEGATEPAD-2026-09-09, D4B-DELEGATEPAD-2026-09-09 (D3b). Grep the tag; tags resolve across files.

> 📦 **Archived 2026-09-26:** `[RECON-REGISTER-2026-09-09]`, `[RECON-TAIL-2026-09-09]` and
> `[CLAIMS-SLICE-2026-09-09]` (its four slices and the section that closed them) moved byte-identical
> to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md).

## 🔎 Audit #4 ASSESSMENT — measured 2026-09-09 `[A4-ASSESS-2026-09-09]`

**Why this exists.** The maintainer re-read the audit #3 re-check and asked the same question of the
**next** audit: *does audit #4 have an unaudited blank like #3's, and is any of its verification
soft?* — with a named suspicion: **much of it should have been driven by hand, and instead it was
closed by reading logs**, so nobody looked at whether the UI↔DLL wire actually works, whether either
side fails to notify when it should, or whether a field is **sent and never received**.

⛔ **SCOPE — this section is an ASSESSMENT, not findings.** Nothing below is a defect claim. Every
number is derived at HEAD by a script kept in this session's scratchpad and reproduced by the
commands quoted inline. **Derive, never quote.**

The target is unambiguous: audit #5 (`audit-2026-08-13-early-code-findings.md`) is the large
old-code audit, so the one before it is **audit #4** (`audit-2026-08-04-findings.md`, build 2554).
⚠ Its predecessor is dated **2026-07-14**, not June.

### ⛔ 1. The blank is REAL and it is BIGGER than audit #3's

Audit #4's window is `af2ce50..7cc3d5e2` (build 2168 → 2554, 2026-07-15 .. 08-03, **225 commits**).
Same `git blame` recipe as the audit #3 re-check — a line still blamed into a range is a line no
later commit touched, so any audit whose baseline is at or after that range covers **zero** of them
by construction.

| | lines alive at HEAD | files |
|---|---|---|
| whole window | **30,579** | 167 |
| production (`dll/src` + `ui/UE5DumpUI`) | **14,418** | 92 |
| tests / tools / scripts / axaml | 16,161 | 75 |

(audit #3's comparable number was 22,853.)

⛔ **31 PRODUCTION FILES / 3,409 LINES ARE NAMED BY NO LATER AUDIT DOCUMENT AT ALL** — not audit #5,
not #6, not the dxgi audit, not the MED re-derivation, not this file's sweeps. Largest first:

```
489  ui/UE5DumpUI/Services/CoordCsvCodec.cs      204  ui/UE5DumpUI/Services/DiagnosticsProbe.cs
352  ui/UE5DumpUI/Services/CoordLuaParser.cs     196  dll/src/Sense.cpp        <- a whole DLL module
331  ui/UE5DumpUI/Views/TeleportPanel.axaml      180  ui/UE5DumpUI/Services/CeAutorunScriptGenerator.cs
208  ui/UE5DumpUI/Models/CoordinateLibraryFile.cs 177 ui/UE5DumpUI/Views/OrphanCleanupConfirmDialog.cs
154  Services/CeInjectScriptGenerator.cs         151  Models/OrphanScanTypes.cs
123  Models/OrphanProxy.cs                        99  Models/DiagnosticsResult.cs
 94  dll/src/Sense.h                              84  Helpers/LiveWalkerNavShortcuts.cs
 81  Services/PointerQueryScriptGenerator.cs      74  Core/IProxyDeployService.cs
 74  ViewModels/DumpExplorerViewModel.cs          70  Services/JsonNum.cs
 68  Services/SnapshotStore.cs                    57  Services/PipeTransportStats.cs
 (+ 11 more under 40 lines)
```

⚠ **"named at all" is a GENEROUS proxy in both directions** — being mentioned in an audit doc is not
being audited, so 3,409 is a **lower bound** on the blank.

**Why nothing covered it**: audit #5's predicate is *authored before 2026-06-01* and this window is
07-15 onward — **disjoint by construction**, exactly the relation the audit #3 re-check found between
#3 and #4. #6 is the vendor UE 5.8.2 pass. The 2026-09-08 blind-spot sweep was a **pattern** sweep on
one shape (a dropped `bool`), not a line-level re-read.

#### ⭐⭐ And the same measurement, run over the WHOLE tree, found something larger than the question asked

Every surviving production line at HEAD, bucketed by which audit's scope could have contained it:

| band | lines | share | who scoped it |
|---|---|---|---|
| before 2026-06-01 | 48,785 | 30.4% | audit #5 |
| **2026-06-01 .. 07-03** | **50,346** | **31.3%** | ⛔ **NOBODY** |
| 2026-07-03 .. 07-15 | 16,500 | 10.3% | audit #3 (never re-swept) |
| 2026-07-15 .. 08-03 | 13,633 | 8.5% | audit #4 (never re-swept) |
| after 2026-08-03 | 31,407 | 19.5% | ⛔ no area audit — one pattern sweep only |
| **total** | **160,671** | | |

⛔ **50.8% of surviving production code has never been inside any area audit's scope**, and the
single biggest block is a band **nobody has ever named**: 2026-06-01 .. 07-03. Audit #5 stops at
06-01; audit #3's baseline is post-b1872 (07-03). The only pass that could have touched any of it is
the 4-agent build-974 pass of 2026-06-10 — which audit #5's own header dismisses as *"one tenth of
audit #4's 48-agent adversarial effort"*, and which by construction could not see code written after
that date.

### ⛔ 2. The verification softness is real, and the register already recorded it happening

- The audit doc says it in its own words: *"**What is NOT done: the verification.** … **None of it
  has been run on a real game.**"*
- **49 numbered bug findings** in the summary tables. **22 of them are not mentioned anywhere in
  `verification-register.md`** — 45%:
  `B27 B3 B9 B30 B11 B12 B15 B17 B20 B21 B22 B23 B24 B32 B33 B37 B39 B40 B43 B44 B46 B48`.
  This is the same violation of the register's single-owner rule the audit #3 re-check found (10
  UI-side fixes with a unit test only).
- The register's audit #4 section holds **22 bullets: 16 ✅ · 5 ⬜ · 1 🟡**. Of the 16 closed:
  **5 by a scripted rig · 3 by manual operation · 6 by READING LOGS ONLY · 2 state no evidence kind.**

⭐ **And the register itself already documents three log-reading false greens** — the maintainer's
suspicion is not a hypothesis, it is on file:

1. **B47's earlier ✅ was credited to a hand-injected session where the guard was not even compiled
   in**, and had to be re-earned on a real proxy run.
2. **B28 "was NOT tested"** — the rows inspected were `StrProperty`, not FText.
3. One ✅ **was credited to the WRONG SESSION** (register `:8955`).

…plus **B14+R5 needing three attempts**, whose lesson the audit wrote down itself: *a fix verified
against the LIST it was written from is not verified.*

### ✅ CLOSED — 3. The UI↔DLL wire — the loud axis is CLEAN, the silent axes are UNMEASURED

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Phases 2 and 3 measured the silent axes; what they left over has its own rows.

⭐ **Say the good news first, because it is real.** The coarse axis measures perfect in both
directions:

```
99 CMD_* constants declared · Fern dispatches on 99 · the C# UI sends 99
  sent by the UI, handled by no DLL branch : 0
  handled by the DLL, never sent by the UI : 0
  request-parameter keys sent by the UI that no DLL request.value() reads : 0
```

That is expected: a wrong **command name** fails LOUDLY (`unknown command`), so it cannot survive.

⛔ **What has no mechanism at all is the silent half.** The CE Lua ↔ DLL mailbox is version-gated
**and** hash-gated (`tools/check_mailbox_contract.py`). The **named pipe — the primary channel, 99
commands, 358 reply keys — is gated by nothing**, and there is no shared constant table across the
language boundary; the C# side hand-types the strings:

```csharp
var req = new JsonObject { ["cmd"] = "walk_instance", ["addr"] = addr };
```

A wrong key there does not throw. It yields a default, or a null, and the reply says `ok: true`.

⛔⛔ **This shape has landed THREE TIMES IN THE LAST TWO DAYS**, which is what turns it from a
tidiness concern into the highest-value target here:

1. **`[SW7]`** — a scalar `DelegateProperty`'s `delegate_pad` was computed correctly and **never
   serialised**, so every CE path built chains without it.
2. **the `l12` rig** — sent `addr=` where `Fern` reads `instance_addr`: **2,000 requests measured
   nothing and reported cleanly.**
3. **`FlyStatus.Noclip`** — the DLL publishes it, `ApplyFlyReadout` **never reads it**, and the
   `✈ Fly ON (noclip)` badge is built from the local checkbox.

⭐ **And this assessment found two more of exactly that shape, previously unrecorded:**

```
Fern.cpp:6013   data["mode_resolved"] = st.modeResolved;
Fern.cpp:6016   data["cmc_addr"]      = Renge::AddrToStr(st.cmcAddr);
```

`grep -rn 'mode_resolved\|cmc_addr' ui/ tools/ scripts/ dll/tests/` returns **zero** — nothing in the
tree reads either, and `FlyStatus` has no corresponding member. ⚠ They may be deliberate diagnostics;
that is an adjudication, not a verdict. **21 DLL-published reply keys** currently have no in-tree
reader (the `ffield_*` / `ustruct_*` / `fproperty_offset` family among them) and each needs a
hand-read, exactly like the ~166 claims did.

⛔ **And the third class the maintainer named — "should have notified and did not" — is reachable by
NO static probe and by NO log read.** A DLL state change with no push, or a reply the UI parses and
never re-renders, is only visible with the UI running against a live game. That is precisely the half
audit #4 never did.

### ⚠ 4. What this assessment did NOT measure — read before planning off it

- **Whether audit #4's 52 fixes are still live at HEAD.** The audit #3 re-check's headline was
  23/23; the equivalent number for #4 does not exist yet. That is phase 1 below.
- The 21 dead reply keys are **candidates**, not findings — none is adjudicated.
- ⚠ **The key-parity numbers above are GLOBAL, not per-command, so they UNDERSTATE the risk.** A key
  that is valid for command X and a silent no-op for command Y matches in a global comparison. The
  `l12` failure lived in exactly that layer.

### ✅ CLOSED — The plan — four phases, run ONE AT A TIME, fixes deferred to the end

*Marker corrected 2026-12-29, nothing here is open. Closed by:* All four phases have a DONE section.

Ordered by evidence-value per unit cost. ⛔ **Fixes are NOT applied inside a phase** — each phase
records what it found and the next one starts; the repairs are a separate pass with their own
adversarial check, because this repo's history says a verdict is not authority on the repair (AB4).

| # | phase | shape |
|---|---|---|
| **1** | audit #4's 52 fixes re-checked at HEAD + the 22 findings with no register row | static, fan-out |
| **2** | the pipe wire, three axes: per-command key pairing · dead reply keys · reads-that-never-arrive | static, produces populations |
| **3** | ⭐ the **two-sided LIVE arm** — UI *and* DLL on DumperTest **Shipping**, comparing what the DLL sent against what the UI displayed. The only way to reach "should have notified and did not" | live + rig |
| **4** | a `check_pipe_contract.py` gate — **only** on a predicate whose legitimate population is measurably EMPTY (the 17b lesson) | gate design |

⚠ **The rule audit #4 earned applies to this plan too**: *a fix verified against the list it was
written from is not verified.* A wire sweep checked only against the keys a grep produced is not
checked — every phase needs a negative control.

⛔ **Not recommended: re-running audit #4 as an area audit.** The #3 re-check measured 23/23 fixes
still live and 0 reopens, and concluded the value was in *coverage*, not in re-reasoning. Nothing
above contradicts that for #4; the blank and the wire are where the evidence is.

### ✅ PHASE 1 DONE 2026-09-09 — 52/52 re-checked at HEAD; nothing reverted, and two live defects found anyway

25 agents (8 re-check · 13 refute-mandated skeptics · 4 coverage), 0 errors. ⛔ **Fixes deliberately
NOT applied** — this phase records only, per the plan above.

#### The headline is the same as audit #3's, and it is the reassuring one

| verdict | n |
|---|---|
| `present` | 47 |
| `changed-but-correct` | 3 (B15, B30, B37) |
| `WEAKENED` | 2 (B21, R1) |
| **`REVERTED`** | **0** |
| **`not-found`** | **0** |

**Nothing audit #4 shipped has been silently undone in ~950 builds.** So — as with #3 — the answer
is *not* "re-run audit #4"; the value is in coverage and in the wire, which is where phases 2–4 go.

⭐ **THREE LEVELS, AND EACH ONE CORRECTED THE LEVEL ABOVE IT.** The first pass called B30 and R3
fixed; the skeptics refuted both; and my own hand-check then **refuted one of the skeptics** (R1).
Recording that chain rather than only its output, because the audit-agent calibration in
working-lessons §2 is built from exactly this.

#### ⛔⛔ FIX 1 — `[B30-REOPEN]` 🔴 the "already serving" bail-out tears down the pipe it just told the user to connect to

**Verified by hand, all six links, not taken from the agent.**

```
.CT:645-653   SERVING branch  ->  showMessage("No injection needed — just launch
                                  UE5DumpUI.exe and click Connect.")  then  return false
.CT:883-885   [ENABLE]        ->  on false, the DEFERRED untick timer fires memrec.Active = false
              CE semantics    ->  that RUNS [DISABLE]. The repo says so itself, twice:
                                  ue5_freeze_helper.lua:977 "Setting `memrec.Active = false` runs
                                  the record's [DISABLE] block synchronously", and
                                  CeInjectScriptGenerator.cs:232 "[ENABLE]'s early bail-outs untick
                                  the record, which makes CE run this block"
.CT:887-891   [DISABLE]       ->  ue5_shutdown()
.CT:811-812   its ONLY guard  ->  pcall(getAddress, "UE5_StopPipeServer")
ProxyVersion/Dinput8/Dxgi/Winmm.def  ->  ALL FOUR export UE5_StopPipeServer
```

⛔ **So in the one case B30 was filed about, the guard PASSES and the shutdown runs.** The guard's
own comment says it is there for *"nothing was ever injected"*; it does not cover **"something is
loaded that we did not inject"**, which is the whole finding. Net effect: the user ticks the CE
inject row while a proxy is serving, is told to go and connect — and ~50 ms later the pipe is torn
down under them (`Frieren.cpp` `UE5_Shutdown`: `Tot::RequestShutdown`, `Mimic::StopThread`, four
worker joins, `Schlacht`/`Grausam` off, `Stark::Shutdown`, `s_pipeServer.Stop()`).

⛔ **It ships in BOTH artifacts** — the checked-in `scripts/UE5CEDumper.CT` and the script the UI
generates (`CeInjectScriptGenerator.cs:159` the same `pre == INIT_READY or pre == INIT_SKIPPED`
branch, `:162` the same message, `:165` the same deferred untick).

⚠⚠ **AND THE DEFERRAL IS OURS.** The `.CT` comment at :874-881 argues the untick must be deferred
because an immediate `memrec.Active = false` is a CE no-op — `[FREEZEUNTICK-2026-08-20]`, now pinned
by `tools/check_ce_untick_placement.py` (gate 17a, shipped **2026-09-08**). That reasoning is right
about CE and **inverted about B30**: the fix unticks *to prevent* a later user-untick from running
`UE5_Shutdown`, but the untick **is** the thing that runs it. Before the deferral the destructive
path needed a user untick; after it, it fires by itself. ⛔ This is not an argument for removing the
deferral — the freeze row needs it — it is that the SERVING branch must not reach an untick at all,
or `ue5_shutdown` must learn the difference between *our* DLL and *a* DLL.

⚠ **What is NOT claimed**: this has not been reproduced on a running game. It is a code-path
argument with every link read at HEAD, and it belongs in phase 3's live arm.

#### ⛔ FIX 2 — `[R3-SEETHRU]` 🟠 See-through's `[DISABLE]` writes the mailbox with NO idle wait

`SeeThroughScriptGenerator.cs` shares one `EmitBlock` between `[ENABLE]` and `[DISABLE]` (:28-29).
`AppendIdleWaitOrBail` sits at **:78, textually inside the `if (enable)` braces** (`{` :70, `else`
:81) — the comment above it is **outdented to the outer level**, which is what makes it read as
unconditional. The `cmd` store at :88 is emitted for **both** blocks. So unticking See-through
writes operands, clears status and stores `cmd` while another mailbox command may still be in
flight — the exact AA10 hazard, and the comment two lines above says so: *"operands land in the same
mailbox, so writing them corrupts the command in flight just as surely"*.

⭐ **Measured structurally, not by eye** — every `AppendIdleWait*` / `AppendContractCheck` call in
all 14 generators, classified by brace depth:

```
SeeThroughScriptGenerator.cs:78   AppendIdleWaitOrBail   GUARDED by: if (enable)   <== the only one
BakedScriptGenerator.cs:258       AppendContractCheck    GUARDED by: if (verifyReturn)   (legitimate)
CoordLibraryScriptGenerator.cs:227/261                   GUARDED by: if (dll)            (legitimate)
   ...the other 22 call sites: unconditional
```

⭐ **The file refutes itself**: its own `AppendContractCheck` at :63 is unconditional, and
`Movement`/`TimeDilation` carry the **byte-identical comment** while passing
`enable ? UntickAndReturn : SilentReturn` to an **unconditional** call — proving the intended shape.
SeeThrough is a copy that lost one level of indentation.

#### ✅ CLOSED — FIX 3 — `[B33-SPELLING]` two emit sites resolve only the bare `g_invokeMailbox`

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Fixed in 22a95b91 and marked verified.

B33's rule is *"resolve both spellings everywhere you look the mailbox up"*. At HEAD, 17 of 19 sites
obey. The two that do not are both the "already loaded" pre-check that **B30 added**:

```
ui/UE5DumpUI/Services/CeAutorunScriptGenerator.cs:116   pcall(getAddress, 'g_invokeMailbox')
ui/UE5DumpUI/Services/CeInjectScriptGenerator.cs:153    pcall(getAddress, 'g_invokeMailbox')
```

The `.CT`'s counterpart of the same pre-check uses `ue5_findMailbox()`, which tries both — so the
three routes have drifted apart. ⭐ **And it COUPLES WITH FIX 1**: on a miss, `pre` stays nil, the
SERVING branch is skipped, and the script calls `UE5_AutoStart` on an already-serving DLL instead.
Whichever way the spelling lands, one of the two defects fires. Fix them together.

#### ✅ CLOSED — FIX 4 — `[B21-DOCROW]` the summary row strikes three holes; one shipped

*Marker corrected 2026-12-29, nothing here is open. Closed by:* The two remaining parser holes were fixed as `[B21-CSV-QUOTE-HOLES]` (census table A); the document row needs no run.

B21 was three independent import-parser holes. Only **AllowThousands** shipped (and it is properly
pinned — `CoordCsvCodecTests.CoordPrecision_RejectsAnyCommaInANumber`). The quote-state hole is
untouched at HEAD: `CoordCsvCodec.SplitLines` (:352-358) flips `inQuotes` on **any** `"`, while
`SplitCsvLine` (:399) enters quote mode **only at field start**, so one unpaired mid-field quote
still swallows every following record to EOF, with no unterminated-quote diagnostic.

⛔ **The defect to fix here is the DOCUMENT**: `audit-2026-08-04-findings.md:180` strikes all three
as *"FIXED build 2621"*. ⚠ The **dev-log entry is honest** — it describes only the AllowThousands
decision — so the over-claim is in the tracker, and a future reader greps the tracker. Either
re-scope the row to hole 1 or reopen holes 2/3 as work; **do not let a hole-1 green close it.**

#### ⚠ THREE LATENT ENUMERATION HAZARDS — not defects today, recorded so they are not re-derived

- **B10** — the audit's safety precondition (*"node-based map, no erase/clear anywhere in dll/src"*)
  is **no longer true**: audit #5 U5 added `s_walkClassCache.erase(victim)` at `Ubel.cpp:914`. The
  property still holds because eviction went on the **by-value** cache only, and `Ubel.cpp:881-887`
  says exactly that. ⛔ But the argument now rests on a per-cache distinction, and **any future
  eviction on `s_walkClassExCache` turns every `const ClassInfo&` call site into a use-after-free.**
- **B15** — `CeLuaHygieneTests.EveryGeneratedScript()` is a **hand-maintained list of 8** generator
  families; `ls *ScriptGenerator*.cs` has **14**. Six (Freeze, PointerQuery, CoordLibrary, Baked,
  StandaloneTrainer, Invoke) are never fed to it, and `CeMailboxBailoutTests.MailboxScripts()` omits
  Teleport. ⭐ The world is currently clean (`grep -rn "then break end"` → one comment), so this is
  exposure, not a defect. ⚠ **It is also why R3 above survived**: no test feeds a toggle generator's
  `[DISABLE]` block through an idle-wait assertion.
- **B17** — the pose fields are behind one `ClearPoseDisplay()` helper, but the enclosing
  `SetConnected(false)` is still a hand-maintained list of ~14 per-card resets, and it is **still
  growing by hand** (entries tagged `(B26)` and `(L13)` were added after B17).

#### ⚠ AND ONE AGENT CLAIM I REFUTED — R1's `WEAKENED` is WRONG

The skeptic reported the Frieren roster *"no longer covers the world"*, naming `Voll` and
`VersionNeedleScan` as modules that slipped through. Checked by hand, both are wrong:

- `Voll` **is** in the roster — `naming-convention.md:366`, marked 🟢.
- `VersionNeedleScan.h:11-14` says in its own header *"Kept in English and NOT given a Frieren roster
  name: CLAUDE.md's module-naming rule exempts algorithm helpers that live inside an existing
  namespace, the precedent being `GraphPath.h` under `Aura::`. This lives under `Genau::`."* — and
  `:47` confirms `namespace Genau {`.

A sweep of every `dll/src/*.cpp` against the roster returns exactly one absentee, `Lugner_Dinput8`,
which is a proxy flavour of the rostered `Lugner`. **R1 is `present`.** ⚠ The agent's residual point
is fair and is NOT a defect: nothing *gates* roster membership (`check_derived_counts` pins two
numbers in that file, not list membership) — a candidate for phase 4, not a fix.

#### 📐 The verification half — the 25 findings with no register row

| | n | ids |
|---|---|---|
| **no unit test at all** | **12** | B9 B11 B17 B20 B22 B24 B40 B43 B44 B48 R1 R7 |
| test exists but does **not reach the fixed path** | **7** | B15 B23 B27 B32 B33 B37 B46 |
| an acceptance side that **does not exist** | **9** | B20 B21 B24 B40 B44 B46 B48 R1 R7 |
| half: manual-only / log-derivable / neither | 12 / 8 / 5 | |

⛔ **B22 is the sharpest**: no test *could* cover it — neither `Laufen.cpp` nor `Hemmung.cpp` reaches
any test target, the trap CLAUDE.md's `-Target Test` warning documents. Its acceptance is a WALK-log
line plus a UI status string, and it is genuinely log-derivable — it just never had a row.

⭐ **Every one of the 25 now has a concrete two-sided acceptance written by the coverage pass** (the
register's charter requires both sides). ⛔ **Nine of them could not be given a producer-side
observable at all**, and the coverage agents were told to say *"none — and that is itself the
finding"* rather than invent one. Those nine are UI-local fixes whose effect never reaches a log or
the pipe: **that absence is the same family as phase 2's dead reply keys**, and the two should be
adjudicated together rather than separately.

#### ⬜ Carried into the fix pass (NOT done here)

1. `[B30-REOPEN]` 🔴 · 2. `[R3-SEETHRU]` 🟠 · 3. `[B33-SPELLING]` 🟡 (with 1) · 4. `[B21-DOCROW]` 🟡
5. 25 register rows to write · 6. the three latent enumerations, if a gate is cheap (phase 4)

### ✅ PHASE 2 DONE 2026-09-10 — the wire's two comparable axes are CLEAN; the defects are in fields that were never created

29 agents over two workflows (8 adjudicate · 4 no-channel hunt · 17 refute-mandated skeptics), 0
errors. ⛔ **Fixes deliberately NOT applied.**

#### ⭐ The good news first, because it is a real measurement and it answers half the question

| axis | population | result |
|---|---|---|
| **command names** | 99 constants / 99 dispatched / 99 sent | **0 either direction** |
| **A — request params, PER COMMAND** | 101 C# send sites | **0** keys the UI sends that its handler never reads |
| **B — reply keys, PER COMMAND** | **78** (command, key) candidates | **46** read elsewhere · **32** dead-benign · **0 costly** |

⛔ **So "資料送出，另一邊根本不收" does NOT hold for the reply-key axis.** Every key the DLL
publishes is either consumed or harmless. ⭐ And the reason the coarse axes are clean is worth
stating: **a wrong command name fails LOUDLY** (`unknown command`), so it cannot survive — the
silent failures had to be somewhere else, and they were.

⚠ **My extraction's false-positive rate was 59% (46 of 78)** and the misses are instructive: 21 of
the 46 are `teleport_get_pose` keys read in a `ParsePose` helper far from the send site, and 11 are
`get_offsets` keys whose only consumers are the **Python rigs in `tools/verify/`** — which are
first-class pipe clients, not tests. Any future gate on this axis must treat `tools/**` and
`scripts/*.lua` as consumers or it will report the rigs' contract as dead.

#### ⛔ The reverse axis was NOT measured, and the instrument is why — said rather than reported

"Keys the UI reads that the command never publishes" produced **93 sites** with huge key lists. That
is an artifact: the extraction uses a ±line window, and `DumpService.cs` is one ~3,500-line file, so
the window swallows neighbouring methods. **Those 93 are not a population and were not adjudicated.**
The right instrument is a live capture — send each command, keep the actual reply, diff against what
the UI's model consumes — which is **phase 3**, not a regex.

#### 🔎 Axis C — "the DLL knows it and tells no channel". 17 raised, 14 REFUTED, 3 survive

⭐⭐ **The 14 refutations are the more valuable half of this phase**, and two of them cost me
personally: I hand-verified the *code structure* of four findings and confirmed every structural
claim — and was still wrong about all four, because **a discarded return is not a defect until the
consequence survives too.** Written up as working-lessons §1.w4.

**Refuted, with the route that killed each:**

| # | subject | route |
|---|---|---|
| 0 | teleport post-move observation "discarded" | published-elsewhere — it is the same read `teleport_get_pose` returns |
| **3** | **Fly disable `return 0` on a failed collision restore** | **deliberate-and-documented** |
| 2, 14 | live CMC velocity / MovementMode not published | published-elsewhere — both are on the wire already |
| 4, 11 | god-mode observed bit | published-elsewhere / user-can-see-it-anyway |
| 5 | object-null hold "never restored" | published-elsewhere — irreversibility is static and confirmed *before* the act |
| 6 | see-through trace refusals collapsed | published-elsewhere — the game-thread state is its own field |
| **7** | **`Schlacht.cpp:366` `Invoke(...); return true;`** | **deliberate-and-documented — and see below** |
| 8, 15 | cursor input mode / foreground lock | deliberate-and-documented |
| 10, 16 | fly `driftCount` / time-dilation siblings | not-actually-known — the counter is not the fact claimed |
| 13 | god-bits truncation | unreachable |

⛔⛔ **AND #7 IS ON THIS FILE'S OWN "Refuted (8) — do not re-raise" LIST. TWICE.**
`docs/todo.md:1183-1186` and `:1302-1310` both name `Schlacht.cpp:366`, each after ≥4 collapse
routes. **This is §1.w2 happening again — and it extends the lesson: it is not only *mechanical*
scanners that resurface refuted rows. An LLM agent reading the same code reaches the same
plausible-looking conclusion, and it will keep doing so, because the refutation lives in prose and
the code is unchanged by design.** The brief for the no-channel hunt did not tell agents to grep the
refuted list first; the phase-1 brief did, and phase 1 raised no refuted row. **That difference is
the whole lesson.**

⭐ The strongest single refutation, worth keeping: the repo answers *"was the hide applied?"* with
the published **actor addresses** (`Fern.cpp:6062-6069`, consumed by four rigs), not with a dispatch
code — because `Invoke() == 0` means "ProcessEvent dispatched without faulting", **not** that
`bHidden` moved. Gating on the return code would reproduce audit #4's own root cause: the report and
the reality computed by the same code path.

#### ✅ CLOSED — SURVIVOR 1 — `[POSEATTACH]` 🟠 MED: the spec REQUIRES a flag that was never created

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Fixed and verified live 2026-09-16; the reply carries parent_relative.

`docs/teleport-spec.md:218-220`, verbatim: *"If the invoke fails (game-thread idle), return the raw
values anyway with `source = raw` **and a warning flag** — better an approximate display than an
error."*

The fallback shipped; **the flag never did.** `Wirbel.cpp:421` sets `*outSource = 0` once and never
revises it; `:425` computes `bool attached` right there; `:443-444` the sole outlet is a `LOG_WARN`
naming the degradation. So two very different reads arrive as the identical `source = "raw"`:

- a healthy unattached pawn — world-space, correct;
- an **attached** pawn (vehicle / mount / moving platform) whose `K2_GetActorLocation` failed —
  **parent-relative numbers presented as world coordinates**.

⛔ **And the UI's own model documents the wrong inverse**: `TeleportModels.cs:24-26` says `"raw"` =
*"direct property read"* and `"invoke"` = *"used for attached/vehicle pawns"* — i.e. the UI reads
`raw` as **meaning** not-attached. The damage is not only on screen: `SaveMarker` stores the current
map name, so `RecallMarker`'s map guard passes, and those parent-relative numbers are later driven
into the pawn as a **world-space destination**, and exported into BugItGo strings and CE trainer
coords.

⚠ MED not HIGH: it needs an attached *possessed* pawn (a minority configuration) **and** an invoke
failure, and `UE5_CallProcessEventEx` has a direct-call fallback that often succeeds anyway.

#### ⬜ SURVIVOR 2 — `[TPREL-ZEROPOSE]` 🟡 LOW: a failed re-read publishes a landing at the origin

`Wirbel.cpp:1788` calls `GetPoseImpl(outNewPose, nullptr, 0, nullptr)` — *"best-effort re-read of the
landing"* — and discards the return; `:1792` returns `TP_OK` regardless. `GetPoseImpl` leaves `out`
untouched on both failure paths (`:419`, `:446-448`), and all three transports zero-init and gate on
`code == 0`, so a failed re-read is published as a landing at exactly **(0,0,0,0,0,0)**,
indistinguishable from a real arrival at the world origin. The panel then prints *"Teleported N uu
horizontally → (0.0, 0.0, 0.0)"* and overwrites the live X/Y/Z the user can copy or save.

⚠ Contract contradicted rather than merely unimplemented: `Wirbel.h:223-225` and
`teleport-spec.md:1026-1027` both promise the re-read landing. ⚠ LOW because the blast radius is the
display, it self-corrects on the next pose refresh, and the trigger needs the pawn or world to
vanish inside one locked call.

#### ✅ CLOSED — SURVIVOR 3 — `[SOLIDE-REFUSAL]` LOW: a re-arm refused everywhere replies `held:0, code:0`

*Marker corrected 2026-12-29, nothing here is open. Closed by:* Fixed and verified before and after on rebuilt DLLs.

`Solide.cpp:352` recomputes `job.lastRefusal` every 300 ms tick, and `:453` returns it **only when
`newlyAdded`**. Neither `GetState` (`:493-508`, 8 fields) nor `get_forced_fields`
(`Fern.cpp:5958-5975`) carries it. So re-arming an already-armed `class::field` that resolves
instances and is **refused on every one** replies `{held: 0, code: 0}`, and
`PropertySearchViewModel.cs:494-496` prints the positively false *"no live instance of {Class} or any
subclass exists right now … will apply as soon as one spawns."* ⚠ LOW: most refusal triggers are
pre-empted UI-side.

#### ⚠ One narrow residual recorded, NOT filed — and why it is not the defect it looks like

`Dunste.cpp:830`'s `return 0` **does** skip the `modeRestoreFailed → FR_ERR_WRITE` check at `:833`,
so a disable where **both** restores failed reports success. `git blame` makes the shape vivid: the
early return is `8099a4b7` (2026-08-04, **audit #4 B8's own fix**) and the check below it is
`dbed64e4` (**2026-09-09, our slice B fix**) — yesterday's fix appended after an existing early
return, unreachable on that path.

⛔ **It is still not a reportable defect, for two measured reasons.** (1) The collision branch is
**PENDING, not failed**: `StartPendingLocked()` is called and the record is deliberately kept, so
`return 0` means *"fly is off and the restore is in hand"*, which is true — and `Dunste.cpp:604-612`
records that this is the **COMMON** path, because the click that disables Fly is what backgrounds
the game. Escalating would false-alarm on nearly every Noclip disable. (2) The mode fact is **not
off-channel**: `current_mode` is on the same reply (`Fern.cpp:6014`) and `ApplyFlyReadout` renders it
into **`FlyCurrentText`** — a *different* property from the `StatusText` that says "Fly OFF." — so
both strings are on screen and the user sees `MovementMode = 5`.

⚠ What is left is **wording**, not plumbing: "Ready (MovementMode = 5). Toggle Fly ON to take off."
over a pawn still in `MOVE_Flying` is confusing, and that is a UI copy fix at most.
✅ **Done 2026-12-29, red then green; in build 3838.** The card says the pawn already flies, and why that can be.

#### ⬜ Carried into the fix pass (NOT done here)

7. `[POSEATTACH]` 🟠 · 8. `[TPREL-ZEROPOSE]` 🟡 · 9. `[SOLIDE-REFUSAL]` 🟡
10. ⚠ **Before ANY of these is fixed, grep the two "Refuted — do not re-raise" lists** — this phase
    re-raised a twice-refuted row and cost a full skeptic pass to put back down.

### ✅ PHASE 3 DONE 2026-09-10 — the live two-sided arm, on SHIPPING. And the UI half got done after all

DumperTest **Shipping** (pid 46524, UE 5.4, **24,497 objects**), DLL 3508 from `dist/`, injected
headlessly; then `dist\UE5DumpUI.exe` driven on top of the same live DLL. Both killed at the end;
`tasklist` verified clear. ⛔ **Fixes deliberately NOT applied.**

⭐ **The UI half was NOT blocked.** `list_granted_applications` showed `UE5DumpUI` and
`DumperTest Shipping` already granted at tier `full`, so the half audit #4 never did — *is the UI
showing what the DLL sent?* — was actually driven, unattended, rather than deferred again.

#### ⛔⛔ THE FINDING — `[BADGEPRIME]` 🟠 MED: connect primes THREE badges, disconnect resets TWELVE

`TeleportViewModel.SetConnected(true)` (`:857-872`) starts exactly three things —
`RefreshMarkersAsync`, `RefreshHeldTimeStateAsync`, `RefreshHeldProtectStateAsync` — which between
them prime **three** badges: God Mode (via `ApplyProtectState`) and the two time lanes.
`SetConnected(false)` (`:874-905`) walks **twelve** badges back to Unknown — ten distinct
`Apply*State(-1)` calls (Debug Camera, Fly, Foreground Lock, God Mode, Gravity Direction, Gravity,
Mouse Cursor, Move Speed, See-through, Super Jump) plus `ApplyLaneState(…, -1)` twice — and clears
POV and the pose besides.

**So NINE of the twelve are reset on disconnect and primed by nothing on connect.** They sit at
`Unknown` until the user presses a button, while the DLL has a definite answer for every one.

⚠ **DERIVED, and it corrects my own first count.** This section first said *"fourteen reset, eleven
unprimed"* — a hand tally that counted the POV and pose clears as badges. Re-derive rather than
quote either number:
`grep -c 'Apply\w*State(\s*-1' TeleportViewModel.cs` inside `SetConnected`, against the badges the
three prime calls actually reach.

⭐ **OBSERVED LIVE, WITH A BUILT-IN CONTROL** — UI and pipe read at the same moment, same process:

| card | the UI showed | the pipe answered |
|---|---|---|
| Keep Foreground | **State: Unknown** | `get_foreground_lock` → `state: 0` |
| Move Speed | **State: Unavailable** | `get_movement_params` → `code: 0, has_cmc: true, cmc_addr: 0x1D8775730D0` |
| Debug Camera | **State: Unknown** | `get_debug_camera_state` → `state: 0` |
| Gravity | **State: Unavailable** | (same family) |
| Super Jump | **State: Unavailable** | (same family) |
| Fly | **State: Unavailable** | `fly_get_state` → `active: false, has_cmc: true, current_mode: 1, mode_resolved: true` |
| **God Mode** | **State: OFF** ✅ | `get_god_mode` → `state: 0` |
| **Time Dilation** | **State: OFF** ✅ | `get_time_state` → `code: 0` |

⚠ **CORRECTED 2026-09-10 while fixing this row.** The table first quoted *"State: Unknown"*
for all six — read off a 0.55-scale screenshot. The badges do **not** share a word:
`Apply*State(-1)` renders **"Unknown"** for Debug Camera, God Mode, Foreground Lock and
Mouse Cursor, and **"Unavailable"** for Move Speed, Gravity, Super Jump, Fly, See-through
and Gravity Direction. Derive it, never read it off a screenshot:
`awk '/private void Apply<X>State\(int state\)/,/};/' TeleportViewModel.cs`.
⛔ **The finding is unaffected** — both words mean *this card was never asked* — but four of
the six labels were wrong, and a wrong quoted string is how a later reader "fails to
reproduce" a real defect. It was caught by a unit test asserting the reset literal, which
is the argument for pinning the literal per card rather than accepting either word.

⭐⭐ **The two that render correctly are EXACTLY the two that are primed.** That is not a coincidence
to be argued about — it is the control that says the instrument (me reading badges off a screenshot)
works, and that the other six are a real gap rather than a misreading.

⛔ **WHY IT IS A DEFECT AND NOT MERELY COSMETIC, IN THE REPO'S OWN WORDS.** `SetConnected`'s comment
at `:860-870` states the model: *"Reflect any dilation the DLL is already holding (prior session / CE
record) — **it survives a UI reconnect as long as the game lives**"*, and for God Mode: *"`want`
survives a UI reconnect, so the badge must reflect it without the user pressing ↻ (**audit #5 AD4 —
nothing queried it on connect**, and AutoTick polls only pose + markers)"*.

**AD4 fixed this shape once, for one card.** The other nine were never done — so after a UI restart
against a live game, a still-active **Fly**, **Move Speed**, **Gravity** or **See-through** hold
reads `Unknown`, and the user has no indication the game is still modified. For Fly that means a
pawn that may still be in `MOVE_Flying` behind a badge that declines to say so.

⭐ **AND THIS IS THE AUDIT-UNDER-REVIEW'S OWN SHAPE, TWICE OVER.** Audit #4 **B9** is
*"Wrong-game warning **never runs on connect**, never clears on disconnect"* — same asymmetry, one
card, fixed. Phase 1 flagged **B17**'s `SetConnected(false)` as a hand-maintained list *"still
growing by hand"* with *"nothing structural forcing a new card to add its own row"*. **This is the
mirror image nobody wrote down: the list that must grow on the OTHER side has three entries and
should have twelve.** Neither audit #4 nor any later pass caught it, and it took a running UI next
to a running DLL to see — precisely the check the maintainer said was missing.

#### ✅ What the live capture measured that no static pass could

`tools/verify/pipe_reply_capture.py` (new) sent **56 of 99** commands and captured the real reply
key set. ⛔ **43 commands are on a documented SKIP list and were never sent** — every one that
writes game memory, arms a hold, moves the pawn, starts a worker or persists a setting, each with
its reason inline. That list is part of the result: *"we measured 56 of 99"* must never be read as
*"we measured the wire"*.

- ⭐ **The static pass had a real blind spot, now sized**: **4 commands publish their ENTIRE reply
  through a helper** — `fly_get_state`, `get_pointers`, `seethrough_get_state`, `walk_instance` —
  so `pipe_command_contract.py` saw **zero** keys for them and **phase 2's axis B never adjudicated
  them**. `get_pointers` alone carries **46** keys.
- **5 commands carry a key no consumer reads**, confirmed against live data:
  `fly_get_state` → `cmc_addr`, `mode_resolved` · `get_movement_params` → `cmc_addr` ·
  `get_diagnostics` → `class_cache`, `approx_bytes` · `get_offsets` → the `ffield_*` / `ustruct_*` /
  `fproperty_*` family · `init` → `build_git/hash/info/time`. All are diagnostics or raw offset
  detail — consistent with phase 2's *dead-benign*, and now measured rather than inferred.
- **The reverse axis converged but did not reach zero: 170 → 134 → 97** hits as the capture got
  richer (top-level keys → nested keys → type-rich instances). The residue is bounded by the 43
  unsent commands and by branches this fixture did not provoke, **so it is a shortlist, not a
  finding list**, and it is left as such.

#### ⛔⛔ AND A CONSEQUENCE OF THE SHIPPING-FIRST RULE, MEASURED — `delegate_pad` CANNOT be seen on Shipping

`tools/verify/d4b_delegate_pad.py` re-run on this Shipping fixture: **PASS**, all four delegate
shapes read correctly — and its first line is the point:

```
elem_size : 16  ->  access-detector pad = 0  (Shipping/Test, or UE <= 5.2 build)
```

The access detector only exists in non-Shipping builds, so the pad is **0**, and `Fern.cpp:1509`
emits the key only `if (fv.delegatePad > 0)`. ⛔ **On a Shipping fixture the field is absent by
design, and no Shipping run can ever verify it.** `[SW7]`'s wire fix and the whole `[D4B-...]`
family therefore **require** the `dev` arm — this is a concrete case where the Shipping-first rule's
own *"Development is a check in the other direction"* caveat is **load-bearing, not optional**, and
it should be cited whenever a delegate-pad row is scoped.

⭐ Separately worth keeping: **D4b/D3b now has a Shipping measurement** (it was closed on
Development on 2026-09-09), and the four shapes — sparse, multicast-inline, scalar, array — all read
correctly with the array's bound element reported at `[1]`, not swallowed by `[0]`.

#### ⚠ §1.w3 FIRED A SECOND TIME, IN A SECOND TOOL, WITHIN HOURS

The capture's first orphan check asked *"does this key appear anywhere in the tree?"* and reported
`mode_resolved` and `cmc_addr` as **consumed**. Their only occurrence in the whole repo was a
**docstring line in `tools/verify/pipe_wire_parity.py`, written earlier the same night, naming them
as examples of unread keys.** The report of the orphan erased the orphan — exactly §1.w3, in a tool
written *after* that lesson was recorded.

⭐ **The fix generalises better than a tag list**: the predicate is now **consumption SHAPE**, not
presence — a literal index, a `.get("k")`, or the PascalCase property — so prose, comments and
docstrings no longer count. That is both the self-reference fix and a stricter question. ⚠ §1.w3's
tag-based guard in `audit_coverage.py` stays, because a coverage report legitimately lists filenames
in prose; the two tools need different guards for the same hazard.

#### ⬜ Carried into the fix pass (NOT done here)

11. `[BADGEPRIME]` 🟠 — prime the eleven unprimed badges on connect, or make the two lists one
    structure so they cannot diverge again (B17's point, from the other side).
12. ⚠ **Phase 2's axis B must be re-run for the 4 helper-delegating commands** — they were never
    adjudicated, and `get_pointers` (46 keys) is the biggest single un-checked reply in the tree.

### ✅ PHASE 4 DONE 2026-09-10 — five gate predicates MEASURED; two ship now, two later, one REFUSED

⛔ **Design + measurement only. No gate file was created and `check_all.py` is untouched** — the
fixes are a separate pass, and a gate belongs with the fix it holds.

The rule this repo paid for twice — gate #17 refuted in round 1, gate 17b refuted as first scoped —
is: **pick a predicate whose LEGITIMATE population is EMPTY, never one whose legitimate population
must be enumerated.** So every candidate below was measured before being proposed, not after.

| # | predicate | violations today | verdict |
|---|---|---|---|
| **A** | every `cmd` the UI sends is dispatched by `Fern` | **0** (99 sent / 99 dispatched) | ✅ **BUILD NOW** |
| **B** | every request param the UI sends is read by some handler | **0** (60 sent / 100 read) | ✅ **BUILD NOW** |
| **C** | no `AppendIdleWait*` is guarded by an `enable` condition | **1** — and it is `[R3-SEETHRU]` | ✅ **BUILD WITH THE FIX** |
| **E** | every badge reset on disconnect is primed on connect | **9** — and they are `[BADGEPRIME]` | 🟡 **BUILD AFTER THE FIX** |
| **D** | every reply key the DLL publishes has a consumer | **many, and legitimately** | ⛔ **REFUSED — do not build** |

#### ✅ A + B — the two that are green today, and worth having precisely because they are

They pin the **loud** axis so it stays loud. A wrong command name currently fails with
`unknown command`; a wrong param currently reads a default. Both are clean at HEAD, so a gate here
never has to be argued with — it simply stops the first regression. ⭐ A is the cheaper and the more
valuable: there is **no shared constant table across the language boundary**, the C# side hand-types
`["cmd"] = "walk_instance"`, and nothing but this would catch a rename that lands on one side only.

⚠ **One design note that must survive into the implementation**: `tools/**/*.py` and `scripts/*.lua`
are **first-class pipe clients**, not tests. Phase 2 measured 11 of 46 false positives coming from
`get_offsets` keys whose only consumers are the Python rigs. A gate that treats the rigs' contract as
dead code will fail on day one.

#### ✅ C — the narrow predicate the R3 defect hands us for free

Not *"every idle wait must be unconditional"* — that has a legitimate population
(`CoordLibraryScriptGenerator.cs:261` guards on `if (dll)`, and `BakedScriptGenerator` on
`if (verifyReturn)`; both are correct). The predicate that qualifies is the **narrow** one:

> an `AppendIdleWait*` call must not sit inside a branch conditioned on `enable`

**Legitimate population: EMPTY**, by construction — a `[DISABLE]` block writes the mailbox exactly
as `[ENABLE]` does, so an idle wait that only one of them gets is always wrong. Measured at HEAD:
**one** violation, `SeeThroughScriptGenerator.cs:78`, which is `[R3-SEETHRU]` itself. ⛔ **Ship it in
the same commit as that fix** — a gate that lands red is worse than no gate.
`tools/verify/ce_emitter_guard_scope.py` (phase 1) already does the brace-depth analysis; the gate
is that tool with an exit code and a negative control.

#### ✅ CLOSED — E — real, but it must follow `[BADGEPRIME]`, not lead it

*Marker corrected 2026-12-29, nothing here is open. Closed by:* `[BADGEPRIME]` is fixed and the gate exists: tools/check_badge_prime_symmetry.py.

> every `Apply*State(-1)` in `SetConnected(false)` has a corresponding prime in `SetConnected(true)`

Nine violations today, and they ARE the finding. ⚠ The better fix may make the gate unnecessary:
if the reset and prime lists become **one structure** (a table of cards, each with its reset and its
refresh), they cannot diverge and there is nothing left to check. **Prefer the structure; keep the
gate only if the structure is rejected.** That is B17's point applied to its own mirror.

#### ⛔ D — REFUSED, with the measurement, so it is not proposed again

*"Every reply key the DLL publishes must have a consumer."* It fails the rule outright:

- phase 2 adjudicated **32 pairs as dead-benign** — build stamps, duplicated values, diagnostics;
- phase 3's live capture found **5 commands** carrying a key no consumer reads, all of the same kind
  (`init`'s build stamps, `get_offsets`' raw `ffield_*`/`ustruct_*` detail, `get_diagnostics`'
  `class_cache`);
- and **11 of phase 2's 46 false positives were keys consumed only by the Python rigs**, which a
  naive gate would also call dead.

So its legitimate population is large, heterogeneous, and would have to be enumerated as an
allowlist — **the exact failure mode that refuted gate #17 and re-scoped 17b**. ⛔ Do not build it.
The right instrument for that question is not a gate but `pipe_reply_capture.py` run occasionally
against a live game, whose output is a shortlist for a human.

#### ⬜ Carried into the fix pass (NOT done here)

13. Build gate **A** (command-name parity) and **B** (request-param parity) — green today.
14. Build gate **C** with the `[R3-SEETHRU]` fix, never before it.
15. Decide `[BADGEPRIME]`'s shape first (one table vs two lists); gate **E** only if two lists survive.

### ⬜ THE FIX LIST — all four phases closed 2026-09-10, nothing repaired yet, by instruction

The maintainer asked for one phase at a time, each recording what needs fixing before the next
starts, with the repairs done together afterwards. All four are closed. **This is the single list
the fix pass works from**; each row links to the phase section that measured it.

⛔ **BEFORE FIXING ANY ROW, GREP THE TWO "Refuted — do not re-raise" LISTS.** Phase 2 re-raised
`Schlacht.cpp:366`, which is on that list **twice**, and it cost a 17-agent skeptic pass to put back
down. Phase 1's brief carried that instruction and re-raised nothing. → working-lessons §1.w4.

| # | row | sev | phase | what it is |
|---|---|---|---|---|
| 1 | `[B30-REOPEN]` | 🔴 | 1 | the CE "already serving" bail-out unticks the record, which **runs `[DISABLE]` → `UE5_Shutdown`** against the serving proxy ~50 ms after telling the user to connect to it. Both the `.CT` and the UI-generated script. |
| 2 | `[R3-SEETHRU]` | 🟠 | 1 | `SeeThroughScriptGenerator.cs:78` — the idle wait sits inside `if (enable)`, so `[DISABLE]` writes the mailbox unguarded. The only enable-guarded one in 14 generators. |
| 3 | `[BADGEPRIME]` | 🟠 | 3 | connect primes 3 badges, disconnect resets 12 — **nine** cards read `Unknown` while the DLL holds the answer. Observed live on Shipping, with the two primed cards as the control. |
| 4 | `[POSEATTACH]` | 🟠 | 2 | `teleport-spec.md:218-220` **requires** a warning flag on the attached-pawn fallback; it was never created, so parent-relative coordinates are shown, saved and later replayed as world-space. |
| 5 | `[B33-SPELLING]` | 🟡 | 1 | two emit sites resolve only the bare `g_invokeMailbox`; **fix with row 1** — they are the same pre-check and either way one of the two defects fires. |
| 6 | `[B21-DOCROW]` | 🟡 | 1 | the tracker strikes three parser holes as fixed; one shipped. Re-scope the row or reopen holes 2/3 — **a document fix, not a code fix.** |
| 7 | `[TPREL-ZEROPOSE]` | 🟡 | 2 | a failed post-move re-read publishes a landing at exactly `(0,0,0,0,0,0)`. |
| 8 | `[SOLIDE-REFUSAL]` | 🟡 | 2 | a re-arm refused on every instance replies `held:0, code:0`, and the UI says "no live instance … exists right now". |
| 9 | register rows | — | 1 | **25** audit #4 findings have none. 12 have no unit test at all; 7 have a test that does not reach the fixed path; 9 have an acceptance side that does not exist. Each now has a two-sided acceptance written for it. |
| 10 | gates **A** + **B** | — | 4 | command-name and request-param parity — **0 violations today**, so they can ship on their own. |
| 11 | gate **C** | — | 4 | the narrow enable-guard predicate — **ship in the same commit as row 2**, never before. |
| 12 | gate **E** | — | 4 | badge prime/reset symmetry — only if row 3's fix keeps two lists instead of one table. |
| 13 | phase 2 re-run | — | 3 | axis B never adjudicated the **4 commands whose whole reply comes from a helper**; `get_pointers` (46 keys) is the largest unchecked reply in the tree. |

⚠ **Three latent enumeration hazards** are recorded in phase 1 and are **not** on this list, because
none is a defect today: `B10` (the enriched class cache's safety now rests on a per-cache
distinction), `B15` (`EveryGeneratedScript()` is a hand list of 8 of 14 generators — and is *why*
row 2 survived), `B17` (the `SetConnected(false)` list, whose mirror is row 3).

#### 📐 What the four phases actually answered

- **"Is there an unaudited blank like June's?"** — Yes, and bigger: **30,579 lines** of audit #4's
  window alive at HEAD, **31 production files / 3,409 lines** named by no later audit document. And
  a larger one nobody had named: **50.8% of surviving production code has never been inside any area
  audit's scope**, the biggest block being 2026-06-01 .. 07-03.
- **"Was the verification unsound?"** — Partly, and the register already recorded it: 22 of 49
  findings never got a row, 6 of 16 closures were **log-reading only**, and three log-reading false
  greens are on file.
- **"Did anyone check the UI↔DLL wire?"** — Nobody had. Now measured: the **comparable axes are
  clean** (99/99 commands, 0 unread params, 0 costly unread reply keys), and the defects are where
  no key comparison could reach — **fields never created** (`[POSEATTACH]`) and **a consumer that
  never asks** (`[BADGEPRIME]`).
- **"Were the fixes silently reverted?"** — No. **52/52 still live, 0 reverted**, across ~950
  builds. As with audit #3, the answer is *don't re-run the audit* — the value was in coverage and
  in the wire.

#### ✅ FIX PASS ROUND 1 — 2026-09-10, builds 3513 → 3527. Rows 1, 2, 3, 5 + gates C and E

| # | row | commit | what shipped |
|---|---|---|---|
| **1** | `[B30-REOPEN]` 🔴 | `22a95b91` | ownership flag `UE5_StartedByThisRecord` — the disable tears down only what this record started |
| **5** | `[B33-SPELLING]` 🟡 | `22a95b91` | both mailbox spellings at the last two holdout emitters |
| **2** | `[R3-SEETHRU]` 🟠 | `0fac36e9` | the idle wait moved out of `if (enable)`; **gate 17c** holds it |
| **3** | `[BADGEPRIME]` 🟠 | `b388e925` | `PrimeHeldBadgesAsync` — 12 badges primed on connect; **gate 17d** holds it |

`check_all.py` runs **20**. All C# tests pass. `dist/` republished AOT-trimmed:
`UE5DumpUI.exe` 54.8 MB `D68849EF` · `UE5Dumper.dll` 2.8 MB `BCC68DC8` · `UE5CEDumper.CT`
44.8 KB `C1239550`, build 3527.

⭐ **THE B30 GUARD ASKED THE WRONG QUESTION, AND THAT IS THE WHOLE FIX.** *"Is a DLL
loaded"* is not *"did we load it"* — all four proxy `.def` files export
`UE5_StopPipeServer`, so in the exact case B30 was filed about the probe SUCCEEDED. The
untick is kept (an un-owned record should not stay ticked) and is now harmless, because a
flag decides the teardown rather than a symbol.

⛔ **AND A HAZARD THE FIX ITSELF COULD HAVE CREATED, pinned in the autorun generator**: the
flag is a CE Lua **global**, shared by every chunk. Had the autorun set it, the inject
record would find the DLL serving, untick itself, and its disable would read a flag set by
somebody else — B30 back through the side door. The autorun deliberately does not set it,
and its own `ue5_shutdown()` keeps the plain probe because it is reached from the CE menu,
i.e. with the user's consent rather than from an untick CE fired for them.

⭐ **R3'S TEST CLOSES THE HOLE THAT LET IT SURVIVE.** Phase 1 measured that no test fed ANY
toggle generator's `[DISABLE]` block through an idle-wait assertion. The new check is a
Theory over the whole shared roster, green for all 11 generators — fixing one generator
and leaving the hole open is how the class recurs.

#### ⚠ Two checker bugs and one test bug, caught by their own controls

Recorded because they are the reason to write controls at all:

1. **Gate 17d walked exactly two levels** and reported EVERY badge unprimed. ⛔ **A checker
   wrong in the RED direction is the dangerous kind — it looks like a finding.** It now
   closes transitively to a fixpoint.
2. **Its pattern required `(`** and so missed the primes passed to `PrimeOneAsync` as
   **method groups**, losing God Mode and the time lanes.
3. **The BADGEPRIME test first asserted badge TEXT** and failed on three cards that were
   fake defaults, not defects — badge text conflates *"the VM never asked"* with *"the fake
   had nothing to say"*. It asserts the call counters now, which separates them.

#### ⚠ CORRECTION to phase 3, made before anyone acted on it

That section quoted **"State: Unknown"** for all six cards, read off a 0.55-scale
screenshot. `Apply*State(-1)` renders **"Unknown"** for Debug Camera, God Mode, Foreground
Lock and Mouse Cursor, and **"Unavailable"** for Move Speed, Gravity, Super Jump, Fly,
See-through and Gravity Direction. The finding is unaffected — both mean *never asked* —
but four labels were wrong, and a wrong quoted string is how a later reader "fails to
reproduce" a real defect. Caught by a unit test pinning the reset literal per card.

⚠ **A counting note, so the gate and this file do not look like they disagree**: gate 17d
reports **11**, because it counts `Apply*State` SYMBOLS and `ApplyLaneState` drives both
time lanes. As CARDS it is twelve.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[A4-ASSESS-2026-09-09] fix pass ROUND 2 (rows 4, 6, 7, 8)`. Grep the tag; tags resolve across files.

#### ✅ LIVE VERIFICATION 2026-09-10 — DumperTest **Shipping**, DLL + UI + real Cheat Engine

Shipping fixture, UE 5.4, **24,497 objects**, builds 3534 → 3544. Game, CE and UI all killed
afterwards; `tasklist` verified clear. ⭐ **Three of the eight rows now have a genuine
red-before-green on a running game** — not a green test, a measured difference.

| row | verdict | how |
|---|---|---|
| **`[B30-REOPEN]`** 🔴 | ✅ **VERIFIED, before/after** | real CE tick on a serving pipe |
| **`[SOLIDE-REFUSAL]`** 🟡 | ✅ **VERIFIED, before/after** | rebuilt DLLs, pre-fix vs post-fix |
| **`[BADGEPRIME]`** 🟠 | ✅ **VERIFIED** | six badges, against phase 3's own before |
| `[R3-SEETHRU]` 🟠 | ✅ **VERIFIED 2026-09-10** (was 🟡 regression only) — corrected here 2026-09-17 | `567b9afc` (both arms measured) **+ `50003946` (the untick through a REAL pushed CE record)**; `verification-register.md`'s **FP3** has said CLOSED since that day and only THIS file was stale |
| `[POSEATTACH]` 🟠 | ✅ **VERIFIED 2026-09-16** (was 🟡 control only) | the two conditions were MANUFACTURED, not waited for — see L27, L37 and L38 |
| `[TPREL-ZEROPOSE]` 🟡 | ⬜ not reachable | needs the pawn/world to vanish mid-call |
| `[B33-SPELLING]` 🟡 | ✅ implied | the serving branch resolved and fired (below) |
| `[B21-DOCROW]` 🟡 | — | a document fix; nothing to run |

#### ⭐⭐ `[B30-REOPEN]` — the pipe dies on the old table and survives on the new one

Setup: DumperTest Shipping running, `UE5Dumper.dll` injected and **serving** (`get_object_count`
= 24,497) — the exact precondition. Cheat Engine attached to the game, the table loaded, and
`Inject DLL + Start Pipe Server` ticked by hand. Both runs produced the identical dialog:

> *UE5CEDumper is already loaded and serving in this process as 'UE5Dumper.dll'.*
> *No injection needed — just launch UE5DumpUI.exe and click Connect.*

Then the record unticks itself, which is what runs `[DISABLE]`:

| table | after dismissing the dialog |
|---|---|
| **PRE-FIX** — `git show 22a95b91^:scripts/UE5CEDumper.CT` (guard absent, `grep -c` = 0) | ⛔ **`\\.\pipe\UE5DumpBfx` GONE** — `PipeError: could not open` |
| **POST-FIX** — the shipped `dist/UE5CEDumper.CT` | ✅ **pipe alive, 24,497 objects** |

⭐ **The game process survived BOTH runs** — only the pipe died, which is precisely the defect:
the user is told to go and connect, and the thing they were told to connect to is destroyed
about 50 ms later. ⭐ And `[B33-SPELLING]` rides along: the serving branch could only fire
because the pre-check resolved the mailbox symbol at all.

#### ⭐ `[SOLIDE-REFUSAL]` — and the first reproducer was WRONG, which the before/after caught

Measured on **rebuilt DLLs**, pre-fix and post-fix, each relaunched and re-injected:

```
PRE-FIX   arm #2 (RE-ARM): {'code': 0,   'held': 0}   <- the defect
POST-FIX  arm #2 (RE-ARM): {'code': -12, 'held': 0}   <- FR_ERR_WEAK_PTR reported
```

⛔ **The obvious reproducer does not reach the fix at all.** Arming a permanently-refused field
twice *looks* like a re-arm and is not one: arm #1 is refused and the job is **erased** (it never
persisted), so arm #2 is another `newlyAdded`. Both pre- and post-fix returned −12 — no
difference. **Only a before/after could have shown that**, and without it this row would have
been "verified" on a path the fix never touches.

The real sequence needs a hold that SUCCEEDS first: force `CharacterMovementComponent::MaxWalkSpeed`
as `numeric` → **held 7** on the live components, so the job persists; then re-arm the same field
as `object_null` → refused, `newlyAdded` false. ⚠ That really writes MaxWalkSpeed on 7 components,
so the arm restores it in a `finally` and asserts nothing is left armed.

#### ⭐ `[BADGEPRIME]` — six cards, against phase 3's own measurement

UI connected to the same live DLL. Every card that read its reset label before now carries a real
state **and a live value**:

| card | phase 3 (before) | now |
|---|---|---|
| Debug Camera | Unknown | **OFF** |
| Keep Foreground | Unknown | **OFF** |
| Move Speed | Unavailable | **Off**, `Current: 600 cm/s` |
| Gravity | Unavailable | **OFF**, `Current: 1.75× GravityScale` |
| Super Jump | Unavailable | **OFF**, `Current: 700 cm/s JumpZVelocity` |
| Fly | Unavailable | **OFF**, `Ready (MovementMode = 1)` |
| *God Mode / Time Dilation* | *OFF (already primed)* | *OFF — the unchanged control* |

⚠ Labels read from a **zoomed** capture this time, not a 0.55-scale one — that is what produced
the wrong "Unknown" quotes in phase 3.

#### ⚠ THREE HARNESS BUGS CAUGHT DURING THIS RUN, each by its own guard

1. ⛔ **The game holds `dist/UE5Dumper.dll`**, so `-Target DLL` FAILS while it is running — and the
   first before/after printed "FAILED", carried on, and measured the **same already-fixed binary
   twice**, reporting it as a pre-fix result. The harness now kills the game first and aborts
   unless BOTH the build summary says SUCCESS **and** the DLL's mtime moved. The stale-build trap
   CLAUDE.md names, walked into and then closed.
2. **`search_properties` names the property `prop_name`, not `name`.** Reading the wrong key found
   no host — and the anti-vacuity guard reported the row **UNDECIDED** instead of passing it, which
   is the only reason it was noticed.
3. **The pipe takes `kind` as a STRING** (`"object_null"`), not the C++ enum's int.

⚠ And a fourth, in my own editing rather than the rigs: a heredoc collapsed `\n` inside a Python
string into a real newline for the **third time tonight**. Prose and code with escapes go through
the Write tool, never a heredoc — that is now a habit to keep, not a lesson to re-learn.

#### ⬜ What is still NOT verified live, and why

- ~~**`[POSEATTACH]`** — needs an **attached possessed pawn** whose `K2_GetActorLocation` invoke
  fails; two coincident conditions this fixture cannot stage.~~ ✅ **SUPERSEDED 2026-09-16 — both
  conditions were MANUFACTURED and the row is verified live three times over** (L27, then L37 and
  L38 in one session). *"This fixture cannot stage"* was the wrong conclusion: the fixture cannot
  **find** an attached pawn, but it can be **made** to have one — `K2_AttachToActor` with KeepWorld
  rules onto a live `StaticMeshActor` (a parent with a root component; `DumperTestActor` has none
  and returns false), plus `set_invoke_timeout 200` and a freeze of the UE game thread ALONE so the
  world-space invoke times out while the pipe keeps answering. Measured on the same pawn minutes
  apart: healthy `source: invoke`, `(900.000, 1110.000, 92.013)`, no `parent_relative`; degraded
  `source: raw`, `parent_relative: true`, `(30.000, 31.714, 284.025)`. The anti-over-shout control
  (a healthy pose does **not** claim parent-relative) still holds and is now one half of a measured
  pair rather than the only thing that ran.
  ⚠ **And the second sentence is stale too:** the CE mailbox CAN express the flag since batch
  B29b — pose-block `paramsData[178]` bit0, contract 4 (now 5, MIN 1), filed as
  `[W2-TPREL-TRANSPORTS]` + `[W2-MARKER-PARENTREL]` (mailbox half) and verified live in L38, where
  the Save / BugIt / Get-current-coords records each printed the PARENT-RELATIVE warning.
- **`[TPREL-ZEROPOSE]`** — needs the pawn or world to vanish **inside one locked call**.
- ~~**`[R3-SEETHRU]`** — the hazard needs another command in flight at the instant of the untick.~~ ✅ **SUPERSEDED — it was verified on 2026-09-10, `567b9afc` (`[FP3-SEETHRU-UNTICK-2026-09-10]`), and `docs/verification-register.md`'s FP3 row has said CLOSED ever since. Only this file was never updated; found 2026-09-17 while preparing to re-run it.** ⭐ **The vacuity trap shaped that rig, which is why it is worth reading before designing anything similar:** unticking against an IDLE mailbox proves nothing — the wait exits on its first read and looks exactly like having no wait at all — so the busy state was MANUFACTURED (write a sentinel `cmd`, then SUSPEND the game so Mimic's poller cannot clear it) rather than raced. Measured on both arms with the shipped emitter's own text: **pre-fix (0fac36e9^, rebuilt) wrote `cmd = 14` straight over the command in flight and cleared status too; post-fix left the sentinel `cmd = 999` and `status = 255` UNTOUCHED** and the Lua said *"the mailbox is busy"*. Three independent signals agreed on each side, and the read-back showed `status = 255 = STATUS_PROCESSING` — so the mailbox was genuinely MID-DISPATCH, not merely non-zero. ✅✅ **AND THE LAST INCH WAS CLOSED THE SAME DAY, by `50003946` — so this file's first 2026-09-17 note, that one half was *“still open”* and needed the AOBMaker bridge brought online, was MY OWN MISREADING and is retracted here.** The first run's caveat paragraph (*Add to CE needs the AOBMaker plugin, so the chunk was pasted into CE's Lua Engine, where `memrec` is nil and the deferred-untick tail is inert*) is followed **immediately** by `##### ✅ FP3's LAST INCH CLOSED 2026-09-10 — the REAL untick, through a pushed CE record` (`docs/verification-register.md:1282`) — and I stopped reading at the caveat. ⭐ **In that run the push itself is the evidence the record was the shipped artifact:** the UI's **Add to CE** on the See-through card made the plugin log `CreateAAScript: desc='See-through occluders (toggle)', scriptLen=17543, success (verified)`, and **17,543 bytes is byte-for-byte the generator's own output**. Ticked → `seethrough_get_state` `active: true, has_target: true, hidden_count: 1`; mailbox armed busy; then the **real record unticked by hand**: `cmd` = **999, the sentinel, UNTOUCHED**, `status` = **1, unchanged** (the block's own `writeInteger(mb + 0x04, 0)` never ran), and `seethrough_get_state` **still `active: true, hidden_count: 1`**. ⭐ **That third signal is the one the Lua-Engine run could not give:** the DLL never received the OFF at all, which is exactly what a refusal-rather-than-clobber looks like — four independent signals now agree. ⛔ **“The AOBMaker plugin was offline” was ALSO retracted in that same section and is a blocker for nothing:** the plugin is installed at `C:\Program Files\Cheat Engine\plugins\AOBMaker_CEPlugin.dll` and **enabled**; the UI header read *AOBMaker Offline* only because **Cheat Engine was not running**, and the follow-up pipe probe's `err 3` came from a shell eating a backslash inside `py -c` (it probed `\.\pipe\…`). ⚠ **So NOTHING on this row is re-runnable, and the lesson is about reading, not about See-through:** a register section can close its own caveat in the very next heading — read to the end of the section before planning a run off a paragraph inside it. Cost: one planned live run, and a wrong “still open” line in this file.

⭐ **FILED 2026-09-10 as `verification-register.md`'s FP1 / FP2 / FP3** — a new `### ⬜` batch
(open batch headings 8 → 9, both pinned copies updated from the tree). Each row names the
producer-side observable as well as the screen, per the register's charter, and each says what
would make it VACUOUS: FP1's pairing (`source: "raw"` **with** `parent_relative: true`, the
combination that used to be indistinguishable), FP2's absence assertion (no `x`/`y`/`z` keys at
all, not a zero in them) and FP3's entry proof (the idle wait must be shown to have SPUN — an
idle mailbox at the moment of the untick makes the run decide nothing).

⭐ **FP3 first**, and not for severity: it is the only one whose staging needs no special game —
a long command on this same fixture and a well-timed untick.

#### ⬜ STILL OPEN from the fix list

⚠ *(as of round 1; rows 4, 6, 7 and 8 were closed in round 2 above)* — **9** the 25
register rows · **10** gates A + B (command-name and request-param parity, both measured
green today) · **13** phase 2's axis B re-run for the 4 helper-delegating commands.

⛔ **None of the three fixes above has been re-verified on a running game.** They are held
by unit tests, two new gates and code reading. `[B30-REOPEN]` in particular is a CE
interaction — its acceptance needs a proxy-served game plus a real Cheat Engine tick, which
is a manual row, and it belongs in the register rather than being assumed from green tests.

## ⬜ The bounded class cache sits BEHIND an unbounded one `[CLASSCACHE-FRONTED-2026-09-09]`

Measured while building `sw6_stride_refusal.py`, on a COLD DumperTest 5.4 process:

```
at start                                entries=0     fields=0
after walk_instance (DumperTestActor)   entries=10    fields=194
after walk_class_batch x600             entries=2048  fields=29251
after walk_class_batch ALL (3,946)      entries=2048  fields=29251   <- IDENTICAL
```

Walking 3,346 further classes changed **neither number**. `walk_class_batch` →
`Aura::WalkClassesBatch` → `Ubel::WalkClassEx`, which consults the separate and deliberately
**UNBOUNDED** `s_walkClassExCache` (`Ubel.cpp:1200`) and only falls through to `WalkClass` on a
MISS (`Ubel.cpp:1211-1214`). Six hundred classes are enough to warm it — each walk pulls in super
chains and struct types — after which **no later class walk reaches `WalkClass` at all**, so the
2048-entry LRU (`Ubel.cpp:879`, audit #5 U5) stops taking inserts and therefore stops evicting.

⚠ **Both caches' own comments are individually correct; what is undocumented is the interaction.**
`Ubel.cpp:881-887` explains why the enriched cache is unbounded (it returns `const ClassInfo&`, so
eviction could dangle a reference) and why the LRU is safe to bound (it returns by value). Neither
says that the unbounded one is *in front of* the bounded one for the highest-volume caller.

**Two consequences worth deciding on, neither of which is a bug today:**

1. **The LRU's memory bound is not the system's memory bound.** U5 capped `s_walkClassCache` at
   2048 entries. `s_walkClassExCache` — described in that same comment as "the more widely
   consulted of the two" — has no cap, so the actual ceiling on cached class metadata is the
   number of classes the title loads, not 2048. On DumperTest that is ~4k classes / ~29k fields;
   on a large title it is larger. Nobody has measured it.
2. **There is no way to invalidate a class's cached layout.** ⭐ **CONFIRMED A SECOND TIME,
   2026-09-09**, by an experiment with nothing to do with delegates: patching `FPROPERTY_OFFSET`
   on `CharacterMovementComponent.MovementMode` was invisible to both `Dunste` and the walker,
   because `FindField` → `WalkClass` had already cached the class
   (`tools/verify/sliceb_fly_fail_probe.py`). The count of arms this blocks is now **four**, not
   two — add `[SLICEB-FLY-2026-09-09]`'s `FR_ERR_WRITE` arm and a live `ByteProperty` refusal
   arm for `[UNREADVAL-2026-09-09]`. Not a defect for the shipping
   product — reflected layout genuinely does not change at runtime — but it makes the two SCALAR
   delegate-refusal arms unreachable by manufacture-and-restore, which is why
   `[SW6-STRIDEREFUSAL-2026-09-09]` closed on the array arms only. A `--force` on `walk_class`, or
   a debug-only `invalidate_class_cache` command, would make that whole family of layout
   experiments reachable.

⛔ **Do not "fix" this by bounding `s_walkClassExCache`** without solving the reference-return
first — that is exactly the dangling-reference hazard `Ubel.cpp:881-887` was written to prevent.

> 📦 **Archived 2026-09-26:** `[CEPATHS-UNPADDED-2026-09-09]`, `[CLIPELLIPSIS-2026-09-09]` and
> `[TMAPGEOM-TWIN-2026-09-09]` moved byte-identical to [archive/todo-closed-2026-09-26-build-3559.md](archive/todo-closed-2026-09-26-build-3559.md).
> The 2026-09-09 sections below each still hold something open.

## ✅ TMap geometry — the fixture that looked impossible `[TMAPGEOM-2026-09-09]`

`GetMapPairLayout` dropped both `FStructProperty::Struct` reads. On a faulted read the addr stays
0, `ResolveElementAlignment` is asked to align a struct it cannot see, and whatever it guesses
flows into `pairAlign` → `pairStride` — while the comment two lines below says out loud that *"the
stride must be a multiple of it, or every element after index 0 lands at a wrong address"*. The
sweep filed this site as *"the same question unanswered"* in round 2 and never answered it. It was
repaired 2026-09-09 and recorded as **not live-verifiable**. It is now verified.

### ⛔ WHY THE OBVIOUS FIXTURE PROVES NOTHING — and why the row was nearly closed wrongly

Every other fault fixture here points a pointer at `0x1000`, so the whole target is unreadable.
**That does not reach this arm.** A wholly-unreadable property makes `GetFieldTypeName` return
`"Unknown"`, the `keyTn == "StructProperty"` test fails, and the function returns false *before*
the struct read — the same outcome as the fix, for a different reason. A rig built that way would
have gone green while measuring nothing.

The repair only matters for a **partial** failure: the property readable at `+0x08` (FFieldClass)
and `+0x3C` (ElementSize), unreadable at `+0x78` (Struct). Nothing in a live game hands you that,
and the pipe has no way to unmap a page inside the target.

### ⭐ Manufactured with a page edge, in our own process

`dll_core_test` compiles `Ubel.cpp` and `Macht::ReadSafe` reads **this** process — so the fixture
is built where `VirtualAlloc` is available:

* **two pages RESERVED, one COMMITTED**, and the synthetic `FStructProperty` laid at
  `page + 0x1000 - 0x40`. `+0x08` and `+0x3C` are then the last readable bytes (ElementSize ends
  exactly at the page edge) and `+0x78` lands in the uncommitted page;
* a fake **UE4 name pool** (`Serie::InitUE4`, chunks → chunk → entry → string at `+0x10`) so
  `GetFieldTypeName` answers `"StructProperty"` — without it the walk never enters the branch;
* `ElementSize = 12`, because `ResolveInnerSize` tries ElementSize **first** and returns before
  ever touching `FSTRUCTPROP_STRUCT` — which is what makes the struct read the *only* faulting
  read in the straddled case.

⚠ **The block must stay LAST in `dll_core_test`.** `Serie`'s pool state lives in file-statics no
header exposes, so `InitUE4` cannot be undone; anything appended after it would run against a fake
UE4 name pool.

### ⭐⭐ The control, and the number the mutation produced

The **same fake, wholly inside the committed page**, must lay out and produce a stride. Without
that control a refusal would only prove the fake was broken.

Mutation — disable the refusal and the fixture's two ⭐ checks go red:

```
FAIL  TMAPGEOM ⭐: a faulted FStructProperty::Struct REFUSES the layout
FAIL  TMAPGEOM ⭐: and no stride was published from an unread struct pointer   got: 36
```

**`got: 36`** is the defect stated as a number: a pair stride fabricated from a struct pointer
nobody could read, published as fact. `Ubel.cpp` restored byte-identically and rebuilt green
(62 checks in `dll_core_test`, was 55).

### ⬜ Still open

* **This is an OFFLINE fixture, not a live one**, and deliberately: the partial-read condition
  cannot be produced inside a game from the pipe surface. It drives the real `GetMapPairLayout`
  against real `Macht::ReadSafe`, so it is not a double — but it is not a running UE title either.
* **The refusal is now `return false` for the whole probe loop**, not `continue` to the next
  candidate offset. That is deliberate — `GetFieldTypeName` already agreed this is the right
  property, so the fault is real rather than a wrong guess — but it does mean a build where the
  struct offset itself is misprobed now yields no layout instead of a wrong one. No title has
  shown that.

## ✅ `(stale)` — all FIVE sites, one definition `[STALE-NONE-2026-09-09]`

The seventh defect was repaired in one reader; the ask was "fix the other two". ⭐ **There were
FIVE**, and finding that out first is the point — this sweep's enumerations have already been
wrong twice ("five readers" missed the CE exporter, then missed a sixth DLL site).

```
grep -n '"(stale)' dll/src/Ubel.cpp   ->  ReadDelegateArrayElements
                                          ReadMulticastDelegateArrayElements' preview
                                          the single-field DelegateProperty handler
                                          the sparse-binding elements
                                          the multicast inline element loop
```

A sixth hit is a **weak pointer**, not a delegate — `(stale)` is correct there and it was left
alone.

### The defect

`"(stale)"` is an **affirmative claim**: a target *was* bound and has since been collected. An
untouched `FScriptDelegate` has `Object = {0,0}` and `FunctionName = NAME_None`, and
`Ubel::ReadFName` resolves index 0 to the **string `"None"`** — which is not empty. So every
`!funcName.empty()` test called an untouched slot stale.

### The repair — `Ubel::DescribeScriptDelegate`

One pure, header-inline definition; all five sites call it. ⚠ `hasTarget` is a separate argument
from `targetName` because a resolved object whose name could not be read is **not** stale — it
renders `?::Func`, which is what the call sites did before and what a naive
`targetName.empty()` test would have silently changed.

`IsNamedDelegateBinding` keeps the preview builders' "which bindings are worth listing" test on
the same definition of *named*, instead of a second `!empty()` beside the first.

### Coverage

11 checks in `dll_helpers_test`, and the ⭐ **controls are what make it a narrowing rather than a
deletion**: a real name with no live target must STILL say `(stale)::OnFire`, and an object index
with no name must still say `(stale)`.

Mutation-tested — reverting `named` to the pre-fix `!funcName.empty()` fails exactly **3**:

```
FAIL: stale: an untouched slot is UNBOUND, not stale
FAIL: stale control: an object index with no name is still stale
FAIL: stale: serial set without an index is not called unbound
```

while every bound/stale control stays green. `Ubel.h` restored byte-identically.

### Re-verified live after the refactor — five sites moved, so all four rigs re-ran

| rig | Development | Shipping |
|---|---|---|
| `d4b_delegate_pad` | ✅ pad 8, `Arr_Deleg` `['(unbound)', 'DumperTestActor_0::D4b_OnPingProbe']` | ✅ pad 0, identical |
| `d3_delegate_array_unread` | ✅ three-state, baseline `['(0 bindings)', '(1 binding) [...]']` | — |
| `d5_lazyguid_unread` | ✅ | — |
| `d1_collision_refusal` | ✅ both arms still naming different causes | — |

A refactor that touches five rendering sites is exactly the change where "the tests pass" is not
enough — the live strings are the acceptance, and they are unchanged except where they were
wrong.

### ✅ CLOSED — Still open

*Marker corrected 2026-12-29, nothing here is open. Closed by:* `serie_names_test` NUMBER.02 pins `None` for name index 0, and `ubel_walk_test`'s delegate rows pin unbound against stale.

* **The `"None"` string itself is a Serie-level convention**, not a checked constant. If
  `ReadFName` ever returned something else for index 0 — a localisation, a different pool
  reading — the narrowing would silently stop firing and every untouched slot would read stale
  again. No gate pins it.

> 📦 **Archived 2026-11-20:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-11-20-build-3776.md](archive/todo-closed-2026-11-20-build-3776.md): `[D4B-SITE6-2026-09-09]`. Grep the tag; tags resolve across files.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[D4B-UE4-2026-09-09]`. Grep the tag; tags resolve across files.

## ✅ The reconciliation's actionable half, fixed `[D4B-TAIL-2026-09-09]`

A 9-agent reconciliation of this whole work stream (four readers over four independent sources,
then four adversarial lenses) answered "is everything in scope verified?" with **no** — six items
live-verified out of roughly fifty — and, more usefully, found **defects of this stream's own
shapes surviving inside the blocks the stream had just edited**. Verified by hand before fixing;
these are the ones that were real.

### ⛔ Three in the DLL, all in code `2c1d54ff` had touched hours earlier

| site | what it still did |
|---|---|
| `Ubel.cpp` `DelegateProperty` handler | both `Macht::ReadSafe` returns dropped — **four lines below the `dPad` line that same commit added**. A faulted read left objIdx/serial at 0 and published the affirmative `"(unbound)"`. D3/D5 verbatim. |
| `Ubel.cpp` `ReadMulticastDelegateArrayElements` | `if (innerCount > 4096) innerCount = 0;` → `"(0 bindings)"`. **This is D4's defect spelled again**: the identical `invNum = 0` clamp was deleted from `Aura.cpp` on 2026-09-08 *with a ⛔ comment saying never restore it*, while two copies survived in Ubel. ⚠ D4b's own fingerprint went straight through it — Num read at the wrong offset was **322437056**, over the ceiling, so this line would have swallowed the symptom. |
| `Ubel.cpp` MulticastInline element loop | third copy of the dropped pair, and the one that reaches a LIST: an unread binding fell to the final `else` and rendered `"(unbound)"` for an entry the invocation list says EXISTS. |

Both bare `4096`s are gone — they now use `Aura::kMaxPlausibleInvocationListNum`, the constant
this stream had already moved to `Aura.h` for exactly this reason.

### ⛔⛔ And one OUTSIDE the DLL — the artefact the user actually pastes into Cheat Engine

**`[D4B-DELEGATEPAD]`'s enumeration said "five readers assumed the unpadded layout" and was
DLL-only.** `CeXmlExportService` emitted `Offsets=[0]` at a delegate field's *raw* offset, whose
first 8 bytes on a checked build are the zeroed access detector — so the pasted CE record pointed
at **address 0**. Its comment asserted *"the field's first 8 bytes are the InvocationList::Data
pointer"* unconditionally; that was true only on the Shipping half. `scripts/ue5_dissect.lua`
baked `size = 16` the same way.

The pad now travels on the wire as `delegate_pad` — `LiveFieldValue::delegatePad` (DLL) →
`Fern.cpp` (emitted only when non-zero, so a Shipping wire is unchanged and an older UI never
sees the key) → `DumpService` → `LiveFieldValue.DelegatePad` (C#) → a single `CeOffset(field)`
helper used at all 21 address-emit sites. ⭐ **Sent, not re-derived**: the DLL already computed it
from the engine's own ElementSize, and a second implementation of the rule in C# or Lua is a
second thing to get wrong — which is precisely what the reconciliation caught in
`d4b_pad_survey.py`, a Python re-implementation that therefore verified the copy rather than the
shipped rule.

⚠ **The first attempt at this fix was wrong and the tests are what said so.** The pad was applied
at the exporter's field *projection*, which turned out to serve nested structs only — the
`GenerateInstanceXml` path never passes through it, so the emitted address stayed `+2C0`. Worse,
had both been changed the pad would have been added **twice**, because the projected record
copies `DelegatePad` forward. Red-before-green is the only reason that surfaced.

`ue5_dissect.lua` now prefers the engine's ElementSize for the delegate family — guarded to the
two widths the layout can actually have, so a garbage ElementSize falls back to the baked size
instead of widening a CE row arbitrarily — exactly as its own `EnumProperty` branch already did.

### ⛔ And a rig this stream broke the same day

`d3_delegate_array_unread.py` asserted `all(v == "(0 bindings)")` for its baseline. D4b's fixture
work then **bound element [1]** (to make the stride observable) without touching the rig, so a
passing verification was silently turned into a failing one. **No gate reads these rigs**; a rig
is only run when someone remembers the row. Now asserts the shape the fixture guarantees —
`[0]` empty, `[1]` naming its probe — which also makes it a D3b check rather than only a D3 one.

### Coverage

`CeXmlDelegatePadTests` (4 cases) and a D4b block in `dissect_test.lua` (10 checks). Both
mutation-tested:

* reverting `CeOffset` to `field.Offset` fails **3** — and the **Shipping control stays green**,
  which is the point: the old code was right on the side every real title is built with, so a fix
  that moved the offset unconditionally would have broken every real export;
* removing the Lua delegate branch fails exactly the **2** checked-build checks, controls green.

Sources restored byte-identically after each. 18 gates green — `check_derived_counts` caught the
new C# test file and both docs were corrected **from the tree**, 187 → 188.

### ⬜ Found while fixing, deliberately NOT fixed

* **A scalar `DelegateProperty` produces NO CE entry at all** (`[CEXML-SCALAR-DELEGATE]`) — the multicast path emits, the
  single-cast one is silently absent from the exported table. Found while writing the tests
  (the unicast assertion could never pass because nothing is emitted); it is a missing feature,
  not a wrong value, and unrelated to the pad.
* ✅ **FIXED 2026-11-02 as `[DISSECT-SPARSE-DELEGATE-WIDTH]`** (the row is `vtByte`, one byte; see the census). As found:
  **`ue5_dissect.lua` gives `MulticastSparseDelegateProperty` `size = 16`, and an
  `FSparseDelegate` is ONE byte** (`bIsBound`), so that row has always overrun into the following
  fields. Pre-existing and independent of the pad; correcting it changes the rendered width of
  every sparse delegate on every title, which needs CE in front of a human rather than being a
  side effect of a layout fix. Marked ⛔ in the table.
* **None of this is live-verified.** The DLL arms need a faulted read or an implausible Num, and
  the CE half needs a table pasted into Cheat Engine on a *checked* build. Offline only.

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[D4B-PADSURVEY-2026-09-09] (with [D4B-PADSURVEY-TQ2-2026-09-09])`. Grep the tag; tags resolve across files.

## ✅ D1 — the refused-restore call site, live `[D1-COLLREFUSE-2026-09-09]`

The last of the sweep's DLL fixes that no test could reach. `todo.md` recorded the blocker as
*"every D1 call-site path needs a running game with the PE hook down"* — the pure core
(`ShouldCommitCollision`) was pinned, the call sites were **reviewed, not executed**.

### ⛔ Why the obvious rig would have proved nothing

The restore site short-circuits:

```cpp
const bool responsive = Stark::IsGameThreadResponsive();
const bool restored   = responsive && ShouldCommitCollision(InvokeSetCollision(pawn, true));
```

Freeze the game and `responsive` goes false, so `InvokeSetCollision` is **never called** and the
record survives for B8's 2026-07 reason rather than D1's 2026-09 one. A rig that froze the game,
saw the record kept and called it a pass would have re-measured the wrong repair.

### ⭐ The window that separates them — two different clocks

`Stark::kStallThresholdMs` is **500** (time since the hook last fired); `kMinInvokeTimeoutMs` is
**100** (how long one dispatch waits). Freeze the UE game thread and issue the restore *inside*
that gap and both conditions hold at once: the thread still counts as responsive because it
fired a few ms ago, while the dispatch times out and returns non-zero. That is D1's condition
exactly — **responsive, and refused anyway**. `set_invoke_timeout {timeout_ms: 100}` and
`suspend.py suspend-tid` are the whole apparatus; no purpose-built DLL was needed, unlike the
route PEHOOK 3b documents.

### The result — `tools/verify/d1_collision_refusal.py`, DumperTest dev (UE 5.4)

| arm | frozen | cause the DLL named | record | restore |
|---|---|---|---|---|
| **1 — D1** (issue immediately) | 265 ms | `(the dispatcher REFUSED the restore)` | kept | landed on its own |
| **2 — control** (issue after 1 s frozen) | 1161 ms | `(game thread unresponsive)` | kept | landed on its own |

⚠ **Superseded for arm 1 by B31** (`[W3-DUNSTE-QUEUED]`, 2026-09-12). A -5 timeout is now QUEUED and commits, so
arm 1 reads "QUEUED" with no kept record. The rig asserts that since review 5, and the refused arm has no live
trigger left. Arm 2 is unchanged.

⭐ **The rig runs both and requires them to DIFFER.** With only arm 1 it would pass just as
happily while matching any "keeping the record" line, on either path — the discriminator would
itself be unmeasured. And the ⭐⭐ acceptance is behavioural, not textual: after the thread
resumes, `PendingRestoreLoop` re-enables collision **with no further command**. That can only
happen because the record survived; pre-fix there was nothing left to poll for and the pawn
stayed ghosted for the session.

### ⚠ The control caught a defect in the control

The first draft slept *after* issuing the restore. `IsGameThreadResponsive()` is evaluated the
moment the command is handled, so the extra second changed nothing being measured: arm 2 froze
for **1459 ms and still reported the dispatcher refusal**. A control that cannot fail is not a
control — and this one only revealed itself because arm 1 and arm 2 were required to disagree.

### ⛔ AND A HOUSE-RULE VIOLATION THIS ROW WALKED INTO — two games at once

The first three attempts measured nothing because **`taskkill /IM DumperTest.exe` matches the
Development image only**. Shipping is `DumperTest-Win64-Shipping.exe` and survived every "kill",
so a freshly launched Development fixture could not create `\\.\pipe\UE5DumpBfx` — and every
command went to the *Shipping* process still holding it. The tells: `offsets-0.log` at 122 bytes
for a session that should write thousands of lines, and `find_instances` returning the **exact
addresses** seen in the earlier Shipping run.

`launch_dumpertest.py` now **refuses to launch** when any fixture image is alive (`--allow-second`
to override), listing what it found. The image names are enumerated in `FIXTURE_IMAGES` there,
because the exe name is not derivable from the flavour: only Development is plain
`DumperTest.exe`.

### ✅ CLOSED — Still open

*Marker corrected 2026-12-29, nothing here is open. Closed by:* D2 was proven live by register row SW1 (`[SW1-WORKERFAULT-2026-09-09]`); the collision flag is now read back on the pawn by fly_get_state and tools/verify/census_pass2_pipe_checks.py.

* **D2 is the one sweep fix still unverified live.** It needs a scan worker to actually THROW,
  which nothing in the pipe surface can induce — no fault-injection hook exists. Its pure core is
  pinned by tests and its deliberate residual (a worker fault reports through `deadline_hit`) is
  recorded above. A live row would need either a fault-injection build or a real OOM.
* The `arm()` helper leaves Fly enabled between arms only briefly, but it does **not** assert the
  pawn is physically colliding again — only that the DLL says it re-enabled it. Reading the
  pawn's collision flag back would close the last gap between "the setter was invoked" and "the
  collision changed", which is the very distinction D1 is about.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[D4B-DELEGATEPAD-2026-09-09]`. Grep the tag; tags resolve across files.

## ✅ DumperTest fixture extension — SOURCE WRITTEN 2026-08-23, PACKAGED 2026-08-24

**Why this exists.** Four verification rows were parked on *"go find a commercial game that happens
to contain X"*: `AD4` (God Mode `ON (contested)`), `MG2` step 1+2 (`TSet<FName>` / `TSet<UObject*>` /
a `UDataTable`, and an un-capped container that loses an element), `V1a` step 1 (a container that
**reallocates** between two scans), and `V8` (a `UDataTable` with **>64 rows**). Manufacturing the
fixture is strictly cheaper than searching for it, and it is the same move that closed the missing
`FName` row on 2026-08-22 — see working-lessons §1.aa.

⚠ **The source lives OUTSIDE this repo** (`D:\Unreal Projects\DumperTest\Source\DumperTest`), so git
does not carry it and the other PC cannot see it. That is why the change is described here in full.

### ⚠ The CheatManager question, answered correctly (first answer was too broad)

The natural idea — expose the knobs as console commands and type them in-game — **works in two of
the three flavours and not the third**:

```
CheatManagerDefines.h:  #define UE_WITH_CHEAT_MANAGER (1 && !UE_BUILD_SHIPPING)
PlayerController.cpp:1107-1110  APlayerController::AddCheats  <- whole body inside that gate
```

So a `UCheatManager` is live in **Development** and **DebugGame**, and compiles to nothing in
**Shipping**.

⚠ **The first answer given was a flat "no", on the premise that DumperTest is exercised as a
Shipping package. The maintainer corrected it 2026-08-23: much of the past testing actually ran the
DEVELOPMENT exe.** The premise was wrong; the gate quoted above is right. Recorded because the
mistake is the reusable part — *"which build flavour is this claim about"* is a question this repo
has now got wrong twice (the other was the Shipping log-verbosity comment in the same file).

**The design choice is unchanged, and for reasons that survive the correction.** The knobs are plain
`UFUNCTION(BlueprintCallable)` driven through our own `invoke_function` pipe command, because that:

* works in **all three** flavours, so a row's evidence is not silently flavour-scoped;
* needs **no keyboard and no console UI**, so Auto + Computer Use can drive it unattended — a
  console command cannot be typed by a headless pipe rig;
* exercises **our own invoke path**, which is a thing under test, rather than the engine's.

A cheat manager would have been the weaker instrument even where it exists.

### What was added

| file | addition |
|---|---|
| `DumperTestTypes.h` | `#include "Engine/DataTable.h"`; `USTRUCT() FDumperTestTableRow : FTableRowBase` — `int32 Index` / `FName Label` / `float Value` / `FText Caption` (the caption carries the B28 CJK trigger, `\uXXXX`-escaped per the file's own rule). |
| `DumperTestActor.h` | `TSet<FName> Set_Name`, `TSet<TObjectPtr<UObject>> Set_Object`, `TObjectPtr<UDataTable> Table_Small` (8 rows) / `Table_Big` (**100** rows), `TMap<int32,int32> Map_Churn`, `TArray<int32> Arr_Churn`; non-UPROPERTY knobs `bContestDamage` / `ContestWrites` / `TableSerial`; 8 `BlueprintCallable` mutators + `private UDataTable* BuildTable(const TCHAR*, int32)`. |
| `DumperTestActor.cpp` | container seeds + runtime table construction in `BeginPlay`; the AD4 contention writer in `Tick`; the 8 mutator bodies + `BuildTable`. |

**The mutators** (all `Category = "DumperTest|<row>"`):
`MG2_RemoveOneMapEntry` · `MG2_RemoveOneSetEntry` · `V1a_GrowContainers(int32 Count = 64)` ·
`V1a_ShrinkContainers` · `V8_RebuildBigTable(int32 Rows = 100)` · `V8_RemoveOneTableRow` ·
`AD4_SetDamageContention(bool)` · `AD4_GetContestWrites()`.

⭐ **Every row gets its negative control from the same fixture**, which is the point of building it
rather than finding it: `Table_Small` (8) is the un-capped case that must render **no** ">64"
banner; `AD4_SetDamageContention(false)` is the un-contested session that must settle to plain green
`ON`, without which the amber `ON (contested)` reading means nothing; `Map_Churn` starts **under**
the 128 array limit so header-count and row-count are required to agree exactly.

⭐ **`AD4_GetContestWrites` exists so the contest can be shown live rather than assumed** — the same
role `FrameCount` plays in separating "no timer" from "no actor". A badge reading `ON (contested)`
while the counter is flat would be the badge lying, and there would be no way to tell otherwise.

### Two defects found in this code by review, before it ever compiled

Both are recorded because each is a shape worth recognising, not because they survived:

1. **Self-aliasing set removal.** `for (const FName& N : Set_Name) { Set_Name.Remove(N); break; }`
   hands `Remove` a reference **into the element it is about to destroy**. It happens to work today.
   Fixed by copying the `FName` out and removing after the loop.
2. **`NewObject` reusing an explicit name.** `V8_RebuildBigTable` re-created the table as
   `DumperTestTable_Big` under the same Outer, which tears the **old** object down while `Table_Big`
   still points at it. Fixed with a `TableSerial` suffix — which also makes a rebuild *visible* in
   the object list.

### Engine facts verified against UE 5.4 source before relying on them

- `UDataTable::AddRow` / `RemoveRow` / `GetRowNames` are at `DataTable.h:319/316/313`, i.e. **above**
  the `WITH_EDITOR` fence at 321 — runtime table building is real, no cooked asset needed.
- `RowStruct` (line 85) is reachable: `GENERATED_UCLASS_BODY()` leaves the section `public:`.
- `UCLASS(MinimalAPI)` is not a blocker — `StaticClass` is exported and all three methods carry
  `ENGINE_API`, so nothing here becomes a link error at package time.
- `TSet<FName>` and `TSet<TObjectPtr<UObject>>` both have engine UPROPERTY precedent
  (`MetaDataTagsForAssetRegistry`, `TemporarilyReferencedObjects`).

### ✅ The package build is DONE — closed 2026-09-03

Three configs are on disk at `D:\UE_Analyze_Data\For Testing\DumperTest`, all built
**2026-08-24**: `Development` (279,267,328 B), `DebugGame`, `Shipping`. `uv run python tools/ue-sample/capture_package_identity.py <pkg> --project <proj> --check` reports
**"package matches the stored identity"**, i.e. what is on disk is the package this repo
recorded. A live run against it happened 2026-09-03 (build 3369, UE504, 25,213 objects).

⚠⚠ **This closes "was it built", and NOTHING ELSE. Two limits, both load-bearing:**

1. **The four rows' closures were measured against the 2026-08-23 package, and what is on
   disk is a 2026-08-24 re-cook.** No rig has been re-run against it. Their numbers are
   RUNTIME measurements, not constants — `MG2`'s 6/6→5/5, `V8`'s 100 / 77 / 76, `V1a`'s
   `Data 0x18B9D96BC40→0x18BA77009A0`. Symbol presence on the 08-24 build was confirmed;
   behaviour was not.
2. **The 2026-09-03 sessions are inert as evidence for this fixture.** Both were browse-only —
   `get_object_list` / `walk_instance` / `walk_functions` / `walk_world`, and **zero
   `invoke_function`**, which is the only route to the mutators. Every fixture symbol greps to
   0 across all of that day's logs. Do not cite those runs for any fixture row.

⛔ And before re-packaging, read `tools/ue-sample/README.md` rule 3: the live project at
`D:\Unreal Projects\DumperTest` is **weeks behind this repo's mirror** and carries none of the
spawner, so a naive rebuild from it destroys the fixture.

*Superseded text:* Nothing here has been compiled. Build the **Shipping** package to
`D:\UE_Analyze_Data\For Testing\DumperTest`, then the four rows run headless through
`invoke_function`. ⚠ Re-check the escaped caption survives the round trip: it is the one string in
the fixture whose corruption would look like a *B28 defect* rather than like a build problem.

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): Log-audit findings P3R 2026-08-26 (children [SANEPROPS-2026-08-26] / [FUNCDENOM-2026-08-26] / [STALLDEFAULT-2026-08-26]). Grep the tag; tags resolve across files.

## ▶ Next up (genuinely actionable now)

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): dxgi proxy pre-CRT crash and loader self-deadlock (builds 3363 + 3365). Grep the tag; tags resolve across files.


- **✅ DONE 2026-08-27 — the doc defects the CLAUDE.md audit surfaced** —
  All five fixed, plus two more found while fixing them. One was **refuted**.
  1. ✅ **`pending-verification_zh-TW.md` header duplicated 6×** (313 → 198 lines). ⭐ The cause was
     `tools/verify/zhtw_rebuild_buckets.py` **inserting the charter unconditionally** — every
     `--apply` added another copy. Worse, its `CHARTER` and its `BUCKETS` blurbs were **stale**
     against the hand-corrected doc, so re-running would have re-introduced the old wording and
     deleted the `**目前 0 項。**` notes. Fixed all three: insertion is idempotent (and self-heals a
     duplicated file), and both the charter and the blurbs were back-ported. **Proven**: `--apply`
     on a copy now reproduces the doc byte-for-byte, and three consecutive runs leave the hash
     unchanged.
  2. ✅ `aob-block-library-eval.md` §6 step 3 said the specificity tool is not CI-run. It is.
  3. ✅ `dev-log.md`'s header said the archive boundary was ≤2168; the real one is ≤2747.
  4. ✅ `archive/README.md` was missing a row for `todo-closed-2026-08-25-build-3356.md`, and said
     *five* defects where `handover-2026-08-20.md` §3 says **seven**. ⭐ Fixing it exposed **two
     more unindexed archive files** (`dev-log-2026-05-pre-build-700.md`,
     `dev-log-2026-06-pre-build-1180.md`) — an inventory taken from the README alone had been
     under-reporting the archive. All three rows added; the folder now indexes cleanly.
  5. ✅ `teleport-coord-library-spec.md`'s status said "not yet verified in-game" long after the
     DLL flavour was verified; todo.md owns the status and the spec now points at it.
  ❌ **REFUTED — `corpus-preservation.md` has no internal contradiction.** Its `### Never drop`
  section is about **sole-landing AOB patterns**, not about recoverability, so it does not conflict
  with `### Recoverability — Nothing is unrecoverable`. The stale claim was only ever in CLAUDE.md's
  index row, and that row is gone.
  ⭐ **The pattern worth naming: three stale generators in one day.** `gen_proxy_forwarders.py`
  (winmm), `zhtw_rebuild_buckets.py` (twice — charter and blurbs). Each time a generated file was
  hand-corrected and the generator was not, so re-running it would silently revert the fix. **After
  hand-editing a generated file, back-port or the next `--apply` is a regression.**

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[MULTIPIPE-CANCEL-2026-09-07] Phase 1 checklist (with [MULTIPIPE-WATCH-2026-09-06])`. Grep the tag; tags resolve across files.


- **✅ DONE 2026-09-07 for pipe handlers (`bea9009c`) — narrowing the UNBOUND population is what
  remains** — `[MULTIPIPE-CANCEL-2026-09-07]`
  The measured defect (`6d674989`) is fixed: 5,157-of-5,264 truncated replies → **0 of ~113 across
  three consecutive runs**, each with `client gone mid-command = 1` so the monitor genuinely
  observed the foreign death. `Connection` owns a `cancel` flag, `HandleConnection` binds it to its
  serving thread (`Tot::ConnectionCancelScope`), `MonitorLoop` sets it on the connection that broke.
  ⛔ **The obvious design was WRONG and is documented as rejected in `Tot.h` — do not re-propose it.**
  `return (t_connCancel && t_connCancel->load()) || g_shutdown` makes *unbound* identical to
  *cancel-immune*, inverting the default from **fail-safe to fail-silent**: every thread that does
  not bind silently stops being cancellable, and `t_cancelImmune` goes semantically dead (M4 and B4
  erased without a line of them deleted). So the unbound case deliberately falls back to the global
  flag, and `MonitorLoop` still trips it.
  **Still owed, in rough priority order:**
  1. **Narrow the unbound population — HALF DONE (`257878a3`).**
     ✅ **Aura's parallel workers and its `cancelWatcher` now inherit the caller's context**
     (`Tot::CaptureCancelContext` / `CancelContextScope`). That was the half that mattered most:
     `ScanThreadCount` (`Aura.cpp:129`) picks the parallel path at ≥8192 objects — **every real
     game** — for all seven heavy scans, so until this landed the measured defect was still live
     for exactly the commands worth cancelling, and the `cancelWatcher` was flipping `deadlineHit`
     on *any* client's disconnect.
     ⭐ **Why a raw pointer is safe there and not elsewhere** — the distinction the design review
     did not draw. `ParallelIndexRanges` **joins** its pool (`Aura.cpp:190`) and
     `ParallelGObjectsScan` joins the watcher (`Aura.cpp:258`), so the caller's binding strictly
     outlives both.
     ✅ **VERIFIED END-TO-END ON A REAL GAME 2026-09-07 (`0ee59c97`)** — Octopath Traveler, UE 4.18,
     406,060 objects, victim `begin_value_scan` (→ `ScanForValue` → `ParallelGObjectsScan`). The
     game already carried a **build-3380** proxy from an older session, so this is a true
     before/after on one host, not fixture-vs-game:
     **before 10 of 125 replies truncated to 238 bytes; after 0 of 115, three consecutive runs**,
     with `client gone mid-command` logged exactly once in *both* directions — so the AFTER is a
     real negative, not a missed trigger.
     ⛔ **Still owed, and here the review's use-after-free warning DOES apply:**
     `Fern::RunScan`/`RunRescan` (`Fern.cpp:5276`/`5114`), Frieren's `UE5_AutoStart`, and the CE
     remote thread. Those outlive the command that started them, so binding them to
     `&conn->cancel` would dangle exactly in the disconnect case the binding exists for. They need
     an **owning** handle — a `shared_ptr` to a small cancel object that the `Connection` also
     holds — not a borrowed pointer.
     ⭐ **THE OWNERSHIP QUESTION IS ANSWERED (2026-09-07), AND IT RULES OUT THE OBVIOUS MECHANISM.**
     A scan is a **shared, process-wide product**, not the requester's work: `trigger_scan` is
     gated by `m_scan.running` (`Fern.cpp:5273`), so a second client gets *"Scan already in
     progress"* and then polls `scan_status` — B is genuinely waiting on A's scan. Its results land
     in the global `EnginePointers` and the hint cache that every later client reads. So binding
     `RunScan` to its requester would be **wrong regardless of lifetime**: A leaving would abort a
     scan B is still waiting for. ⛔ Do not give it an owning token to "fix" this — the token is a
     mechanism for a question whose answer is no.
     The right predicate is *"does any client still need this work"*, which is exactly
     `Tot::PerCommandStillOwed` — the thing the review said is **not** subsumed by per-connection
     flags. And it is already wired: `ReevaluatePerCommandCancel` (`Fern.cpp:788`, called at `:970`
     and `:1213`) clears the latch once no raiser is live, so once A's connection is erased, B's
     dependence is respected.
     **What actually remains is a narrow window**, not a missing mechanism: between A's pipe
     breaking and A's connection being erased, `g_perCommand` is set, so a running `RunScan` can
     abort even though B is still connected.
     ⛔ **Judged NOT worth fixing yet, deliberately.** Harm is low — MA1 means a cancelled scan does
     not latch, so the next `trigger_scan` simply re-scans; the cost is one wasted scan. Risk is
     high — the candidate fix ("abort only once the registry has gone empty *after* being
     non-empty") has to stay correct for the CE-only case, where the registry is *always* empty and
     `UE5_AutoStart` scans before the pipe server exists. Get that predicate wrong in one direction
     and the DLL never initialises; wrong in the other and `Fern::Stop` joins a scan that never
     aborts — the "game won't close" freeze `Tot.h` was written for. A one-wasted-scan bug does not
     justify that exposure. Revisit if the window is ever observed to bite.
  2. ~~**`ScanReport::cancelled` is still a process-global non-atomic file static.**~~
     **✅ CHECKED 2026-09-07 — the finding does not apply, and the check found an older bug
     instead (`55be6f9b`).** The review raised this as fatal, but it was written against design v1
     (where every non-connection thread became immune). In the shipped version `cancelled` is
     consumed **locally** — the no-latch branch (`Genau.cpp:2594`) reads it in the same function,
     immediately after the scan that wrote it — so it is not a persisted cross-connection verdict.
     The other three reports are written only from `Genau::FindAll` on unbound scan threads.
     ⭐ What the check *did* find: `FindSparseDelegateStorage` is the one scan reachable from **pipe
     command** threads (`Aura.cpp:3742`, `Aura.cpp:6284`), so two clients could enter its slow path
     before the one-shot latch and both write the same file-static `ScanReport` — which owns a
     `std::vector`. A plain data race, older than the cancel work. Now serialised with a mutex plus
     a latch re-check. ⛔ Not `std::call_once`: MA1 deliberately does not latch a cancelled scan, and
     `call_once` would burn the one-shot on it.
  3. ~~**The CE case is arguably a fix, not a regression.**~~ **⛔ DECIDED 2026-09-07: leave it, and
     do NOT apply the obvious partial fix.** The observation stands — a pipe client's disconnect
     does cancel a CE user's export call (`Aura.cpp:1410` via `UE5_FindObject`/`UE5_FindClass`),
     which is the same class of bug B4 fixed for the Mimic poller and never for the direct exports.
     The tempting fix is `Tot::MarkCancelImmune()` at the top of the CE-facing lookup exports.
     ⛔ **That is unsafe, and specifically so.** `t_cancelImmune` is set-once with no restore, and
     CE runs a whole Lua block on ONE `CreateRemoteThread` thread — `scripts/ue5_dissect.lua` calls
     several exports per block (`callDLL("UE5_FindObject", …)` at :567/:595, `UE5_FindClass` at
     :605). So a block that calls a marked lookup export and *then* `UE5_Init` would run that
     initialisation **cancel-immune**, making the DLL's longest scan unabortable — resurrecting
     failure mode #1 from `Tot.h`'s own header ("game won't close": `Fern::Stop` joins a thread
     that is mid-scan). A partial marking also leaves an inconsistent mental model, which is worse
     than the current uniform one.
     ⭐ The CE path needs the same proper cancellation-context that item 1 needs, not a scattering
     of immunity calls. Fold it into item 1 rather than doing it separately.
  ✅ **Overtaken 2026-12-29 (build 3839), `[MCP-DROP-GLOBAL-CANCEL]`:** nothing raises the process-wide flag any more, so
  there is nothing to work out as still owed, and the three are gone.
  ⛔ `Tot::PerCommandStillOwed` / `m_cancelOwners` / `ReevaluatePerCommandCancel` are **NOT**
  subsumed by per-connection flags and must not be deleted — that predicate is the only expression
  in the tree of *"does any client still need this work"*.
  ⚠ Also unresolved: whether a cancelled reply should flip `ok` to false. More correct, but the UI
  and every `tools/verify` rig branch on `ok`, so it risks trading silent truncation for a spurious
  failure. `truncated: true` (`c4e270e9`) is the additive half.
  ⭐ **The rig reproduces on demand**: `tools/verify/multipipe_cancel_isolation.py`, host at
  `-DumperTestMaxFPS=1`. ⚠ 2 FPS silently measures nothing and 1 FPS is flaky run-to-run — a run
  with `observed == 0` is INCONCLUSIVE, never a pass; re-run until the monitor fires.
  *Parent: multipipe-eval §9.3/§9.6 item 5.*

- **ℹ️ MEASURED AND DELIBERATELY NOT FIXED — `peHash` degenerates when `TimeDateStamp` is 0** —
  `Genau.cpp:54` builds the per-game key as `TimeDateStamp` + `SizeOfImage`. A deterministic /
  reproducible link stamps `TimeDateStamp = 0`, and the key then collapses to `SizeOfImage` alone —
  which is page-granular, so two builds of the same project that differ by under a page would
  **collide and silently reuse each other's cache entry** (cached UE version, GObjects/GNames
  pattern hints). Real instance seen: DumperTest58 Development links with `TimeDateStamp=0`
  (`peHash=000000001424C000`, and its stale sibling `0000000014252000` — only 0x6000 apart).
  ⛔ **Not worth fixing.** Swept every UE game exe on this machine: **1 of 40** has
  `TimeDateStamp == 0`, and it is our own 5.8 fixture. Changing `peHash` would invalidate every
  cached hint and orphan every `Snapshots\` / `Bookmarks\` / `TeleportCoords\` folder keyed by it —
  a real migration cost to fix a 2%-of-one-machine, same-image-size-required hazard. Recorded so
  the next person who notices the collapse does not pay for the change either. Re-measure if a
  future UE default makes deterministic linking common.

- **✅ Tier 2 ceilings DONE 2026-09-07 (`2b9ffac9`); Tier 3 still deferred** —
  The row asked to split `0x100000` into "container-element-COUNT vs PropertiesSize-BYTES". It
  conflated **more than two**, and the axis that matters is not the one proposed. 21 sites
  classified by tracing each value's producing read and consuming arithmetic, then checked
  adversarially: `SANITY_MAX_STRUCT_BYTES` (3) · `SANITY_MAX_CONTAINER_NUM` (4, the +0x08
  field) · `SANITY_MAX_CONTAINER_CAPACITY` (9, the +0x0C field) · `SANITY_MAX_SPARSE_BITS` (1)
  · `SANITY_MAX_UOBJECTS` (4, the `0x800000` family). All in `Grimoire.h` with their reasoning.
  ⭐ **The axis came out of a disagreement.** Two independent traces of the same `+0x08` int32
  reached opposite verdicts — "live COUNT" (UE's `GetMaxIndex()` is literally
  `{ return Data.Num(); }`) versus "slot EXTENT including freed" (this codebase spells the live
  count `MaxIndex - NumFreeIndices` six times, and `ReadTMapHeader` never subtracts it). Both
  hold, so count-vs-index is **not a distinction this code sustains** and gets one name; the
  real split is +0x08 vs +0x0C, where `Max >= Num` always.
  ⚠ Behaviour identical and **checked**, not assumed: every constant equals the literal it
  replaced, and the diff removes exactly 21 lines, all 21 containing that literal.
  **Tier 3 (single-use knobs) remains deferred** — unchanged from below, and still low priority.
  *Superseded row kept below for the Tier-1 history and the Tier-3 list.*

- ~~**Magic-number centralization — Tier 2 remainder + Tier 3 (deferred; low priority)**~~ —
  Effort: **M** · Risk: med. Tier 1 (dup/tunable literals) + the Tier 2 `IsUserspacePointer` paired-
  bounds helper SHIPPED (dev-log 2026-07-03). LEFT because each carries genuine per-site multi-meaning
  nuance: object-count/size ceilings — `0x800000` (8M UObject count), `0x100000` (1M, but needs
  SPLITTING into container-element-COUNT vs PropertiesSize-BYTES — one const would conflate them),
  `[0x1000..0x400000]` NumElements window; and `MAX_CLASS_HIERARCHY_DEPTH=64` (`64` is high-collision —
  buffers / bit-counts — needs per-site verification). Tier 3 = single-use knobs (Heiter startup
  delays, Fern watch/monitor poll, Mimic caps, Solitar caps, Wirbel eps/channel, movement/debug-cam
  protocol-id enums). Same careful methodology: pair/meaning-gated, never blind-sweep a literal.
  *Parent: magic-number centralization (dev-log 2026-07-03).*

- **CE responsiveness under heavy scans — pick a NON-priority approach if it ever bites** —
  Effort: **S-M** · Risk: med. Phase 0 (drop scan threads to `BELOW_NORMAL`) was **REVERTED** —
  with the game saturating cores it starved scans ~20× (Snapshot 1–2 min → ~1 h). The
  pre-existing `cores − 2` count cap (`ScanThreadCount`, Aura.cpp:105) is the right throttle and
  is restored. CE `.CT` invoke is already off-pipe (Mimic mailbox); if a real starvation case
  appears, prefer: yield points inside the scan loop, a smaller worker cap while a CE invoke is
  pending, or `Stark`-queue priority for mailbox invokes — **not** a blanket thread-priority drop.
  *Parent: reverted Phase 0 build 1834 (dev-log 2026-06-28).*

- **Class Pivot discovery (build 1742) — deeper capture-memory fix** —
  Effort: **M** (memory) · Risk: low. The bounded N-snapshot discovery + shape ranking +
  Locate-in-GWorld/GameEngine + resizable/filterable results shipped build 1742; the class
  picker freeze was fixed + in-game verified build 1764 (filter TextBox + ListBox — see
  dev-log). The **change-driven discovery ("Suggest targets" → 🔍 Discover) HAS run live** —
  corrected 2026-09-27; this row used to call it unverified. `docs/verification-register.md`
  `[AOTSORT-4-2026-08-20]` records Discover over two DumperTest captures (4½ h and a game restart
  apart, AOT build) returning **17 changed targets** — the sample's genuinely ticking fields,
  `TickCount`, `F32_Ticking`, `F64_Ticking`, `Health.CurrentValue` — and its grid sorting. That
  record is DumperTest only, and it does not cover **Use →** pivoting a result. Separately: the
  post-capture compacting `GC.Collect` (build 1742) is a
  **mitigation** for the multi-snapshot working-set bloat — the *deeper* fix is to stop the
  transient allocation at the source by replacing the capture's JSON-DOM parse with a streaming
  `Utf8JsonReader` (`SnapshotChunkAsync` / the chunk parse). Only pursue the streaming rewrite if
  the GC reclaim proves insufficient on huge (Avowed-scale, 266K-object) games. *Parent: dev-log build 1742.*

- **Class Pivot — rounding-mode + "can't-find-data"/GAS-capture follow-ups (deferred from build 1672)** —
  Effort: **S-M** · Risk: low. The per-panel **RoundingMode {Round/Trunc/Ceil}** (build 1672) was rolled out to Value Search, Snapshot, and SPC but **NOT Class Pivot**. Two distinct gaps:
  (1) **Rounding mode** — Pivot does **no numeric value MATCHING** today: it groups by the *rendered* key string (`PivotEngine` uses `SnapshotNumeric.Render`) and `PivotDiscoveryEngine.Direction()` compares raw `double`s with no reduce. So a rounding-mode switch is largely **N/A** — but if Pivot ever grows a value-target filter, it should reuse `SnapshotNumeric.ExactMatch/OrderedMatch/BetweenMatch(...,FloatRoundMode)` like the other panels. Lower priority: optionally apply the reduce to the grouping KEY so float GAS values bucket by displayed integer (e.g. 513.36/513.4 group as "513").
  (2) **"Can't find data" / GAS-capture** — the recent snapshot fixes (nested-`StructProperty` GAS capture `Aura::CaptureDirectStructFields`, build 1648; rounded-float matching) flowed into Snapshot/SPC/Group. Pivot reads the **same captured corpus**, so the GAS `Health.BaseValue`-style fields *should* now appear in Pivot automatically — ~~**but this is UNVERIFIED**~~ ✅ **VERIFIED 2026-09-06 `[PIVOTGAS-2026-09-06]`** — see below. Verify in-game that a GAS attribute captured post-1648 actually shows up as a pivotable field/key in Class Pivot; if Pivot has its own field-selection or numeric-only filter that drops nested-struct leaves, fix it. *Parent: rounding-mode switch build 1672; snapshot GAS-capture build 1648 (project-snapshot-nested-struct-gas).*

  > ### ✅ CLOSED 2026-09-06 `[PIVOTGAS-2026-09-06]` — nested-struct leaves reach Pivot, and they are USABLE as keys
  >
  > DumperTest dev, **build 3401**, AOT `dist\UE5DumpUI.exe` 54.7 MB, connected `UE504 (25,215
  > objects)`. Snapshot scope `NumericNoByte`, 652 objects / 12,327 fields; Class Pivot →
  > `DumperTestActor` (2 instances).
  >
  > **The Key field list contains `Health.BaseValue` AND `Health.CurrentValue`**, alongside the
  > flat fields (`F64_Ticking`, `FixedArr`, `FrozenInt`, `I16/I32/I64`, …). So nothing in Pivot's
  > field selection drops nested-struct leaves — no fix needed.
  >
  > ⭐ **Listed is not the same as usable, so the key was exercised, and it DISCRIMINATES:**
  >
  > | key | result |
  > |---|---|
  > | `RayTracingGroupId` (default) | **1 group** from 2 instances |
  > | `Health.CurrentValue` | **2 groups** from 2 instances, keys **100** and **99** |
  >
  > The nested leaf partitions the instances where the flat default does not, so it is genuinely
  > applied rather than merely offered. 100/99 is the CDO against the live actor mid-tick, which is
  > the expected shape for a field that falls 1/sec.
  >
  > ℹ️ Two more nested leaves corroborate that this is general, not special-cased for GAS:
  > `PrimaryActorTick.TickInterval` is a key, and `AttachmentReplication.LocationOffset.X/.Y/.Z` +
  > `.RelativeScale3D.*` + `.RotationOffset.*` all appear as pivotable fields.
  >
  > ⚠ **UI note, not filed as a defect because one witness is not enough:** selecting the class row
  > in the picker needed a **double-click**; single clicks left `Run Pivot` disabled. It selected on
  > a single click earlier in the same session, right after the list was first populated — so the
  > difference may be freshly-populated vs re-populated (the snapshot was changed in between).
  > Worth a second look if anyone sees it again; `[project-class-pivot-field-load-freeze]` is the
  > related trail.

- **Flatten GAS attributes — optional extensions (deferred by user, build 1698)** —
  Effort: **S** · Risk: low. The "Flatten GAS attributes" Options toggle (build 1698) collapses a
  `GameplayAttributeData` StructProperty one level in **Copy CE XML / Copy CE Field** only. Two
  follow-ups the user explicitly scoped out of that change:
  (1) ~~**Export CSX** — apply the same flatten to the CE Structure Dissect (`.csx`) export
  (`CsxExportService.EmitElement`).~~ ⛔ **WON'T DO — maintainer's decision 2026-09-07.** CSX simply
  does not have this feature, does not need it, and **must not even be passed the flag**. The 2026-09-07
  todo audit reported this as a gap ("the Options toggle is a strict no-op for Export CSX"), which
  read the *absence* of a feature as a *missing* feature. It is not: `.csx` is CE's Structure Dissect
  format, a different emitter with a different job, and CSX already flattens every StructProperty by
  its own rules.
  ⚠ Nothing misleads the user here either — `str.Tip.LiveWalker.FlattenGas` already scopes itself in
  its first sentence, "one level in **Copy CE XML / Copy CE Field**", and never mentions CSX. So there
  is no plumbing to add and no wording to fix. Do not re-open this by grepping for
  `flattenGasAttributes` and noticing CsxExportService has no parameter — that absence is the design.
  (2) **Other single-field / wrapper structs** — keep flatten GAS-only "for now"; a general
  "flatten any single-/two-scalar-field struct one level" option would need a careful detection rule
  to avoid surprising collapses ("various cases"). *Parent: Flatten GAS attributes build 1698
  (project-gas-attr-flatten-ce-export).*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): dxgi early-load fragility, closed 2026-09-07. Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): dxgi early-load fragility, superseded original. Grep the tag; tags resolve across files.


- **UE5.7+ packed FUObjectItem — live-verify + calibrate when a packed game appears** —
  Effort: **S** (mostly verify) · Risk: low (gated, last-resort only). Packed parsing shipped
  build 1108 but is **UNVERIFIED** (no `UE_ENABLE_FUOBJECT_ITEM_PACKING` game exists yet). When
  one does: attach, watch for the `*** UNVERIFIED ... PACKED ... ACTIVATED ***` WARN (or force via
  `set_packed_consts {force:true}`), then tune `align_bits`/`ptr_mask_bits`/`serial_off` against the
  echoed `GObjects[0..7]` samples until names resolve; confirm the object walk + a CE XML/CSX export
  are correct; then promote out of UNVERIFIED (drop the badge gate, pin the constants).
  Open sub-question: the packed **SerialNumber** offset (currently best-effort `0x0C`) is unpinned.
  *Parent: PackedItem.h + Aura packed mode + set_packed_consts shipped build 1108 (dev-log 2026-06-14).*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Guess? static C-array phantom rows (11748702). Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Guess? missing mid-object data, superseded original. Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Native-C Value Scan P0-P3 (SPC arm closed 2026-09-07, 2b8aad04). Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[NATIVEC-P3-2026-09-06]`. Grep the tag; tags resolve across files.


- **[✅ IMPROVED — parked unless it bites again] Snapshot capture too slow on huge games** —
  User re-tested 2026-07-23 **on a smaller title rather than FF7 Rebirth and confirms the four
  changes below improved it**, so the item is parked. What that does NOT settle is the original
  433K-object case — keep the notes below for when it recurs; the untried levers are class-scoped
  capture (only a chosen class's instances) and a clearer "X% captured" progress.
  **Native-C P3 verification is no longer blocked by this.**
  Effort: **M-L** · Risk: med (touches the hot capture path). FF7 Rebirth snapshot with
  Native-C ON ran **16+ min and left >50% of objects uncaptured**, so P3 couldn't be verified
  there. Likely causes, in order: (1) **Native-C `AppendRawHoleFields` calls `Ubel::GuessGapTypes`,
  which reads memory BYTE-BY-BYTE** (the zero-run probe does one `Macht::ReadSafe<uint8_t>` per
  byte) — over every hole of every object that's very slow. **FIX SHIPPED (this session):** `Ubel::GuessGapTypes` now reads the whole gap
  ONCE into a reused `thread_local` buffer and guesses in-buffer — the per-position AND
  per-byte (zero-run probe) SEH reads are eliminated; output is byte-identical; an SEH
  fallback is kept for a faulting / over-large gap. Also speeds up LiveWalker "Guess What".
  (still 10+ min after this fix, so the round-trip overhead below dominates too.) (2)
  ~~one pipe round-trip per 200 objects~~ **CHUNK RAISED 200 → 1000 (this session, 待測 /
  in-game re-test pending):** `Constants.SnapshotChunkSize` — ~2166 chunks → ~433 for 433K
  objects, also cutting the per-chunk SQLite write-transaction count. Safe (byte-mode pipe +
  `StreamReader.ReadLineAsync` accumulate any size; DLL 15s per-chunk deadline re-chunks slow
  chunks). **NEEDS in-game re-test on FF7 Rebirth — if still too slow, the bottleneck is the
  single-threaded DLL walk → do (3).** Could raise further / batch SQLite inserts if needed.
  (3) ~~DLL `CaptureSnapshotChunk` is single-threaded~~ **PARALLELIZED (this session, 待測 /
  in-game re-test pending):** the per-object capture loop now runs across worker threads via
  `ParallelGObjectsScan` (each worker fills its own `SnapshotObject` vector, merged after; whole
  chunk processed → `scanned` stays contiguous for the pager; Tot-cancel only, no wall-clock
  early return). Chunk size raised to **8192** so each full chunk clears `ScanThreadCount`'s
  >=8192 worker-thread threshold + amortizes the per-chunk cancel watcher. Verified by an
  adversarial 3-lens race/correctness audit (capture-helper statics, GuessGapTypes/WalkClassEx
  copy-out, pager contiguity) — no crash/corruption/mis-paging; the worker stride-check was
  fixed to range-relative for prompt cancel. **NEEDS in-game re-test on FF7 Rebirth** (combined
  with the GuessGapTypes + chunk wins, this is the big one). (4) **Source-level noise skip
  SHIPPED (builds 1484-1486, dev, in-game verify pending):** the "Auto detect Engine/System
  noise" option (default ON) `continue`s past pure engine/system classes (UI widgets, textures,
  sounds, Niagara, anim instances, `/Script` engine packages) in the capture loop BEFORE the
  per-field walk — cutting the dominant per-object cost for the many noise objects a big game
  carries + shrinking the DB, with a gameplay guardrail that force-keeps Actor/Pawn/Character/
  component-derived classes. Complements (1)-(3); especially helps games heavy in engine UI/FX
  objects. Still open if needed: class-scoped capture (only a chosen class's instances) + a
  clearer "X% captured" progress.
  *Parent: Native-C P3 in-game test (FF7 Rebirth), this session.*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): DynOff property-family third writer (5d1a6bfe). Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): DynOff non-atomic offsets, superseded original. Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[MHPOISON-STARVE-2026-09-07]`. Grep the tag; tags resolve across files.


> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): MH_CreateHook failure poisons the session, superseded original (build 2358). Grep the tag; tags resolve across files.


-----

## Bookmarks + Options persistence + CE-export filter — follow-ups (shipped PR #359, builds 1652-1663)

The three persistence features (CE-export system-component filter, global panel-options persistence, per-game bookmark persistence) shipped + in-game verified (dev-log 2026-06-24). Deferred refinements, none blocking:

- **#3 — snapshot capture options: GLOBAL → per-game (peHash)** — Effort: **M** · Risk: med.
  The snapshot capture block (`GameOnly` / `AutoSkipNoise` / `IncludeNativeFields` / `SelectedScope` / `SelectedFamily` / `SelectedMaxDataset`) is persisted as a single GLOBAL default in `ui-options.json` to avoid a connect-time load race. Making it per-game (a `snapshots.{peHash}.options.json` sibling of the denylist, or a section in the bookmark/per-game store) lets `SelectedMaxDataset` track each game's size (the Avowed-6.7 GB driver). **Load it inside `SnapshotViewModel.SetEngineState` AFTER `_store.SetActiveGame(peHash)` and BEFORE `RefreshAsync`, under its own suppression flag** — NOT in `ApplyEngineState` (the original adversarial-review C2 finding: wrong-game bleed + save-storm if loaded at the wrong point). *Parent: #3 Options persistence, PR #359 (dev-log 2026-06-24).*

- **#3 — opt-in "resume where I left off" (view-state persistence)** — Effort: **S** · Risk: low.
  `SelectedTabIndex` + panel-collapse toggles (`CaptureSectionOpen` / `CompareSectionOpen` / `NoisePanelOpen` / `IsFunctionsExpanded` / Object Tree `IsCollapsed`) were deliberately EXCLUDED as transient view state. Some users want them restored. Add as an OPT-IN (a "remember tab + panels" preference) so the default stays clean. Lives in the existing `UiOptionsStore` (a `View` sub-object). *Parent: #3 Options persistence, PR #359.*

- **#3 — "Reset options to defaults" button** — Effort: **S** · Risk: low.
  Delete `ui-options.json` + re-apply model defaults to every VM (reuse `ApplyOptions(new UiOptionsSettings())`). One en.axaml string + a menu item (System tab or a small ⚙ on the toolbar). *Parent: #3 Options persistence, PR #359.*

- **#2 — CE-export filter: also skip system-component CONTAINER elements** — Effort: **S** · Risk: low.
  The "Skip system components" filter currently only covers pointer/struct fields (`PtrClassName`); array/map/set ELEMENTS whose element class is an engine asset (`KeyPtrClassName` / `ValuePtrClassName`, `LiveFieldValue.cs:60/66`) slip through because the container emitters don't route through the `EmitFields` depth gate. Add the per-element check in `EmitMapProperty` / `EmitSetProperty` / `EmitArrayProperty` (depth>1 only). The tooltip already states elements are not filtered, so this is additive, not a bug. *Parent: #2 CE-export noise filter, PR #359.*

- **~~#1 — bookmarks across a game RESTART (deeper-than-GWorld-root paths)~~ — DONE (build 1690, MERGED main PR #365 `2e54d86`, in-game VERIFIED).**
  Bookmarks now SPINE-re-walk on every load: `LiveWalkerViewModel.TryReresolveBookmarkSpineAsync` re-resolves the saved breadcrumb chain (stable field name+offset+deref/container kind) from a live anchor — GWorld (`WalkWorldAsync`) or GameEngine (`ResolveGameEngineAsync`) — rebuilding each crumb with a fresh address (`BreadcrumbItem` is init-only → `CloneCrumbWithAddress`). Container element hops (`[N]`) re-resolve via the same element-address math as the `Populate*ContainerFields` helpers. Any unmatched hop / null ptr / DataTable view / non-anchor root → return null → fall back to saved addresses (same-process fast path) + the existing `SavedClassName` staleness guard. **v1 safety property kept: never silently shows the wrong object** (name+offset match + class guard). `BuildBreadcrumbSpineFromPath` now threads `rootKind` so Locate-in-GameEngine bookmarks persist the right `"GameEngine"` anchor marker (adversarial-review finding). Remaining game-PATCH case (offsets shifted across builds): the **"import bookmarks from a previous build"** affordance (pick an older `bookmarks.{oldHash}.json`, re-resolve against the new build) is still open if users ask. *Parent: #1 bookmark persistence, PR #359.*

- **~~#1 — orphaned per-game bookmark files accumulate~~ — PARTLY DONE (build 2726); the age sweep is REJECTED, not pending.**
  The clutter half is fixed: `bookmarks.*.json` now lives in `%LOCALAPPDATA%\UE5CEDumper\Bookmarks\` (snapshot DBs moved to `Snapshots\` in the same change), with a one-time migration from the old flat root in the `BookmarkStore` constructor — so a patch-per-hash pile no longer buries `dll-path.txt` / `ui-options.json` / `experimental.json` at the root.
  **The "delete older than N days" half was considered and turned down** (maintainer call, 2026-08-05): `BookmarkStore` passes `maxAgeDays: 0`, which disables `AppDataFolderMaintenance`'s sweep outright. A snapshot DB is a regenerable multi-GB capture, which is what makes a disk-reclaiming sweep worth its risk; a bookmark file is a few KB of hand-placed navigation nobody can replay their way back to, so the two live in the same folder scheme with deliberately different retention. **Do not "finish" this by enabling the sweep.** A "clear bookmarks for all games" ACTION (explicit, user-initiated) is still open if anyone asks. *Parent: #1 bookmark persistence, PR #359.*

-----

## Related Objects panel — Phase 2 + follow-ups (Phase 1 shipped builds 1323-1327)

Phase 1 (the "Related" tab: given an actor, list Self/Class/Outer + Controller↔Pawn + owned components/ASC/AttributeSet via a depth-3 owned walk; 🌍 GWorld / Live Walker / finder / copy per row; 🔗 Related handoff from Instance Finder / Value Search / Live Walker) + the Instance Finder **"Newest first"** opt-in shipped builds 1323-1326. **In-game VERIFIED on TQ2:** `bp_ai_default_character_C` → Related lists 58 objects incl. `TQ2AIController`, `GrimAbilitySystemComponent` (ASC), `bp_tq2_character_stats_component_C` (AttributesComponent) → `AttributeSetHealth.CurrentHealth` = live HP (73.57). **Phase 2 (`Edel` current-target auto-detect) SHIPPED build 1400** (dev-log 2026-06-20) — `🎯 Detect target` button resolves GWorld→PC→Pawn, scores the player's outgoing object-ptr fields (structural is-Actor gate + keyword boost), auto-loads the top candidate; the `Edel` roster name is now 🟢. Remaining follow-ups, in order:

- **Phase 2 Edel — HALF VERIFIED (graceful fallback, Elliot 2026-07-23); the positive case is what's left** —
  Effort: **0** (verify only) · Risk: low. **The fallback works exactly as designed.** Two 🎯 Detect
  target runs on The Adventures of Elliot both returned `resolved=False candidates=8`: nothing was
  auto-loaded, and the ranked list was surfaced instead. The ranking is also sane — top candidate
  `BP_SupportFairy_C` (score 45, reason `is-Pawn`, reached via `BP_PlayerCharacter_C.SupportCharacter`),
  then `DefaultPhysicsVolume` (30, `is-Actor`), then a gameplay-cue actor. That top hit is the player's
  COMPANION, not a target — i.e. precisely the plausible-but-wrong pick that auto-loading would have
  gotten wrong, and the confidence bar correctly refused it. **Still open: the positive case** — a
  lock-on / soft-target action title where the target really does live in a `UPROPERTY`, to confirm the
  top candidate IS the focused enemy and its AttributeSet/HP loads. Tune the score constants only if
  such a game motivates it. *Original note:* Built + unit-tested + AOT-green but unproven live. Verify on a **lock-on / soft-target action title** (the target lives in a `UPROPERTY` object field): click 🎯 Detect target → confirm the top candidate IS the focused enemy and its AttributeSet/HP shows in the grid; confirm the 🌍 Locate-in-GWorld now resolves for that target (it should — the player references it). On the named JP/CN test games (TQ2/SEED/DQ7R, mostly no target `UPROPERTY`) confirm the **graceful fallback** fires (note = "no clear target / weak guesses", nothing auto-loaded) rather than feeding a wrong actor. Tune the score constants / keyword tables only if a real game motivates it. *Parent: Edel shipped build 1400, dev-log 2026-06-20.*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Locate in GWorld ok_via_level drill to HP, closed 2026-11-20 [LIVEPASS-2026-11-20]. Grep the tag; tags resolve across files.


- **Locate from GEngine — alternate root for UI-widget / GameInstance-owned objects** — ✅ **DONE (builds 1542-1544, MERGED main PR #345 `f488592`; in-game VERIFIED)** — shipped as **Locate in GameEngine** (⚙ icon on all 10 🌍 surfaces). The existing `find_path_from_gworld` handler gained a `root_kind` field (`engine` → `rootObj = Genau::FindGameEngine().engineAddr`, `no_engine` when absent); `FindObjectGraphPath` was already root-agnostic so it was untouched. Reaches engine-layer objects (GameInstance / LocalPlayer / GameViewport / UMG widgets — the Octopath `PartyCharacterPanel_C` case) that no GWorld chain reaches; a deliberate complement to 🌍 (weaker for world actors, since `RecoverViaWorldLevel`/`ok_via_level` is World-root-gated). See dev-log 2026-06-22. *Residual: `deadline_ms` still hardcoded 20000ms in `FindObjectGraphPath` — optional follow-up.*

-----

## Multiple Values Group Scan — remaining phases (P1 shipped build 1276)

P1 (object-aware group scan, direct numeric leaves + one-level struct descent, exact-per-slot, mode toggle + master-detail UI) shipped builds 1276-1278 — new `Orden` SDR matcher. Follow-ups, in order:

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Group Scan P1 in-game verification. Grep the tag; tags resolve across files.


- ~~**P2 — prev-value per slot + offset-table**~~ **DONE (builds 1295-1302)** — per-slot scan type now on `Orden::SlotTarget` (`st`+`tolerance`+`targets2`, routed through `ComparePredicate`) + `RefineGroupCandidates`: First Scan takes Exact/Bigger/Smaller/**Between** per slot (Between = bounded-unknown entry, e.g. HP in [1,100]), Next Scan also takes the prev-value four (Changed/Unchanged/Increased/Decreased — compare each leaf vs its own previous round). Locked-offset table (`🔒 Class — Str@0x20, Def@0x24`) shows once all slots lock. **"Copy CE Script" / export is a deliberate WON'T-DO (not pending work)** — the owner exports the resolved chain from Live Walker (which already does it); do not re-add a group-side CE/export button. **prev-value group refine in-game VERIFIED on SEED** (Unchanged/Unchanged/Increased ran clean); Between first-scan live-verify still nice-to-have. *(dev-log 2026-06-18.)*

- **P3 — numeric containers as blocks — DONE (opt-in Deep, builds 1283-1285; scalar maps builds 1561-1562)**. The "Deep" toggle treats each numeric `TArray/TSet` + each struct-array/map element as its own block via the recursive `WalkContainerLeaves`, matching the group WITHIN one array (finds the SEED `Tunes[N]` case); single-value Deep forces the existing deep pass on all classes. The scalar-map follow-up added **scalar-valued + scalar-keyed maps** (`TMap<Name,int>` → value block `<map>.Value`, key block `<map>.Key`) by extending `ContainerCacheEntry` with `keyLeafType`/`valueLeafType` — closes the walker TODO **and** the Value Search "Proper scalar-map value/key capture" item (one shared fix); struct sides byte-identical, adversarial 4-lens review 0-confirmed. *Remaining (verify only):* in-game verify of the Deep path + a scalar-map (`Map<Name,int>`) game on SEED. *Parent: dev-log 2026-06-18 deep entry + 2026-06-22 scalar-map entry.*

- **Snapshot Group Match follow-ups — feature S1-S5 SHIPPED + MERGED main PR #348, in-game VERIFIED on SEED** (spec: [snapshot-group-match-spec.md](snapshot-group-match-spec.md); dev-log 2026-06-23). Remaining optional work, same `Orden` matcher: ~~**(1)** SPC Query "N-field intersection"~~ **DONE — SPC Group** (Single/Group toggle in the SPC tab; the N-snapshot, per-slot predicate-CHAIN generalisation of Snapshot Group Mode B; builds 1575-1584, in-game VERIFIED on SEED, dev-log 2026-06-23). Still open: **(2)** Class Pivot "co-varying tuples" (spec §3.1 row 3); **(3)** array-AS-BLOCK deep (each nested array its own block, like the live deep — both snapshot reuses shipped object-flat: array elements as the owner's leaves); **(4)** the snapshot-wide >2^53 double-precision limitation (carry exact target bytes per width like the DLL's `NumericTargetSet` — affects SPC/Diff/Pivot too, not just group match). All low priority — pick up if a real case motivates it.

-----

## Locate-in-GWorld — `IsGWorldAvailable` gate decouple (Value Search done, others pending)

- **Decouple the other panels' 🌍 from `IsGWorldAvailable`** — Effort: **S** · Risk: low. Value Search's per-row/per-slot "Locate in GWorld" was gated `IsEnabled="{Binding IsGWorldAvailable}"` (and the command short-circuited on it); on TQ2 (proxy mode) the flag read false even though GWorld was resolved, so the button was silently disabled (no `find_path` sent, no feedback). Fixed for Value Search (build 1311) by decoupling — the button is always clickable and the DLL's `find_path_from_gworld` (which returns `invalid`/`no path` with no live UWorld) is the source of truth. **The same gate still exists on Instance Finder / Snapshot / SPC 🌍 buttons** — apply the same decouple if a user hits it there. Open question worth a quick check: *why* did `IsGWorldAvailable` (an `[ObservableProperty]` fed from `state.HasGWorld`, which was true) evaluate false in the button binding on TQ2 — a binding-resolution quirk in the group RowDetails template vs a real state-propagation timing bug. *(dev-log 2026-06-18.)*

-----

## CE export drilldown — remaining gaps (Phase A/B/C shipped)

Phase A (CE XML/Field container-value expansion, build 1085), Phase B (CSX parity,
build 1098), Phase C (depth-from-current-view tests + CSX truncation note, build
1098) all shipped. Spec: [ce-export-drilldown-spec.md](ce-export-drilldown-spec.md).
Open follow-ups (low priority):

- **CSX struct-array element full re-walk** — Effort: **S** · Risk: low. CSX struct
  arrays still flatten the shallow Phase-F `StructFields` preview, so nested
  structs/maps *inside* an array element stay shallow. CE XML's
  `EmitStructArrayProperty` already re-walks each element via `resolvedStructs`
  (build 1076); mirror that in `ConvertArrayStructElementsToFields` (stamp
  `StructDataAddr` per element + route to `EmitStructPropertyFlattened`). The unified
  resolver already populates `resolvedStructs` for array struct elements — only the
  CSX emit path ignores it.
> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[CEXPORT-NESTED-TRUNC-NOTE]`. Grep the tag; tags resolve across files.

- **FName → live readable string in CE via a "UE FName to String" custom type** —
  Effort: **M-L** · Risk: med (CE-Lua + per-game GNames config). Highest-value of the
  remaining sample.CSX gaps. Today FName is shown statically: **CSX** emits a raw
  8-byte qword (`MapCsxType` `NameProperty`→`8 Bytes` — no name at all); **Copy CE XML /
  Field** emit the 4-byte `ComparisonIndex` + a static `DropDownList` snapshot (index→string
  captured at export time, arrays only; single scalar FNames mostly show the raw index).
  sample.CSX instead uses `Vartype="Custom" Customtype="UE FName to String"` — a CE custom
  type (Lua, registered via `registerCustomTypeLua`) that resolves the FName index against
  GNames **live, inside CE, at runtime**, so any FName value updates to its current string.
  The exporter change is the easy 10% (emit `Custom`/`Customtype` for `NameProperty`, opt-in,
  keep DropDownList as fallback); the real work is **shipping + auto-configuring a GNames-aware
  FName custom-type Lua**: parse the pool block layout (UE4 `TNameEntry` vs UE5 `FNamePool`,
  stride/casing — knowledge already in the DLL's `Serie` module) and feed it the live GNames
  address. GNames must be **ASLR/restart-stable** → reuse the AOB / GWorld-anchor recovery from
  the Copy CE AA Script work (dev-log 2026-06-21). Benefits all three exporters (CSX gains names
  at all; CE XML/Field gain live resolution vs the frozen snapshot + single-scalar coverage).
  Decide: keep DropDownList as a no-setup fallback when the custom type isn't installed.
  **Constraints found 2026-10-01 (`[AOBM-CUSTOMTYPE]`, split out to here):**
  - CE calls a custom type's bytes-to-value function through an UNPROTECTED `lua_call` on its main Lua
    state, on every value refresh of every record of that type (CE 7.5 `CustomTypeHandler.pas` 521-527,
    `MemoryRecordUnit.pas` 3094-3096). Anything that raises in it can take CE down: wrap the body in `pcall`.
  - `registerCustomTypeLua(name, bytecount, bytestovalue, valuetobytes, isFloat, isString)` is CE 7.7's form
    (celua.txt 3605); 7.5 reads only up to `isFloat`, so set `ct.scriptUsesString = true` on the returned
    object instead. Guard re-registration with `getCustomType(name)` (re-registering adds a duplicate).
  - `executeCodeEx` into `UE5_ResolveFName` per value is out: a remote thread per call, blocked by some
    games, and CE's GUI waits up to the timeout (lessons-learned; working-lessons). The two candidate designs:
    a new mailbox command (a `Mimic` contract bump; short timeout + a per-session cache, the FName's 8 bytes
    as the key), or the DLL publishing the name-pool layout over the pipe so CE Lua reads names from game
    memory itself (works while the game is paused; needs the UE4/UE5 pool layouts in Lua).
  - On the record side (AOBMaker reply §2.15, rule 19): never push `hex` with `customType`, and never read
    `NumericalValue` from a record whose type is not registered yet (crashes CE past `pcall`; `.Value` is safe).
  *Parent: CSX 7.7+ Binary format + sample.CSX audit (dev-log 2026-06-21, PR #335); FNamePool =
  `Serie` module; GNames anchor = `project-aa-script-gworld-walk`.*

-----

## Teleport Coordinate Library — P1-P5 SHIPPED (builds 2257-2267), needs in-game verification

Design contract: **[teleport-coord-library-spec.md](teleport-coord-library-spec.md)**.
Write-up: [dev-log.md](dev-log.md) 2026-07-23. All five phases are on `dev`, 2777 tests green,
**zero DLL/pipe change**. What remains is verification that unit tests structurally cannot do.

> **User verification pass 2026-07-23:** the **DLL-flavour** emitted Lua **WORKS in CE** (picker
> opens, list + filter + teleport), **CSV export/import was exercised**, and the group/label round
> trip was driven from the Lua picker UI. Two results came out of it — the DLL flavour is verified,
> and the **no-DLL (standalone) flavour does NOT work on the tested title**. The remaining VERIFY
> rows are the ones that pass was not aimed at. *(Which title the standalone failed on still needs
> filling in here.)*

- **✅ VERIFIED — CSV export/import (2026-07-23).** Round trip exercised. NOT separately confirmed:
  the two deliberate hostile cases (a group named `1-2` that Excel mangles into a date; a label
  starting `=` surviving the formula armouring). Retry those only if a real library corrupts.

- **BUG / LIMIT — the no-DLL (standalone) flavour does not teleport on the tested title** —
  Effort: **M** · Risk: med. Confirmed by the user 2026-07-23. The spec already carries the caveat
  ("needs *UE5 Trainer: Setup* enabled first; may not visibly move"), so this is that caveat firing
  rather than a surprise: the standalone flavour writes the pawn's location RAW, and a game that
  re-asserts its own transform every tick simply overwrites it. **Decide between** (a) documenting it
  as a hard limitation of the no-DLL flavour (cheap, honest), or (b) having the standalone picker
  DETECT the snap-back — read the location back N ms after the write and, if it drifted back, say so
  in the status line instead of silently doing nothing. (b) is what stops the next user concluding
  the feature is broken. *Parent: P5; teleport-coord-library-spec.md §10.*

- ✅ **the teleport itself, from the APP (not the CE picker)** — done `[LIVEPASS-2026-12-30]`.
  Was open: save current pos → move → Teleport selected → land back, then the **map guard** (save on
  map A, load map B; plain Teleport must refuse and Force must be the only way through). Watch for
  `Tier == 2` (raw-write fallback) in the status line. *Parent: P1.*

- ✅ **DataGrid behaviour at scale** (done `[LIVEPASS-B-2026-12-30]`) — Effort: **S** · Risk: med.
  The grid carries `MaxHeight="260"` precisely because `ContentRoot` is a vertically unbounded
  ScrollViewer and an unconstrained DataGrid would not virtualize. Load ~4 000 entries (import a
  generated CSV) and confirm scrolling and filtering stay responsive. Also measure where CE's
  ListView actually stutters — the picker's 2 000-row display cap is inherited from the reference
  table as an unverified guess. *Parent: P1 + P3.*

- ✅ **experimental gating** (DECIDED + implemented, build 2269) — seen `[LIVEPASS-2026-12-30]`.
  The card is now gated on `ExperimentalEnabled` like the other five. Confirm the whole card
  appears/disappears with the System-tab checkbox, that it is absent from the tab's right-click
  quick-jump menu while hidden (the code-behind skips a card that is not `IsEffectivelyVisible`),
  and that toggling the gate off mid-preview clears a pending CSV/Lua import. *Parent: user call
  2026-07-23; spec §10.4.*

> 📦 **Archived 2026-12-29:** 2 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): `[AOBM-SEND-PREFLIGHT]`, `[AOBM-SEND-PREFLIGHT] original text`. Grep the tag; tags resolve across files.


-----

## Teleport — follow-ups (deferred / future research)

Teleport shipped (Wirbel, build 1027-1043). Works where the possessed pawn is
the visible character (SEED) and, via the deep-force, even on hard-cooked HD-2D
titles (Octopath — character moves). Open items, all per-game / research-grade:

- **Camera/POV doesn't follow on hard-cooked games (Octopath / SE HD-2D)** —
  Effort: **M-L** · Risk: med. **Read-only camera-POV display DONE + LIVE-VERIFIED
  builds 1110-1112** (Teleport tab → "Camera POV" → Get POV; `Wirbel::GetPov` +
  `teleport_get_pov` + a "Get camera POV" mailbox AA record). POV now **reads on
  all four tested titles** — getters on SEED / DQ III, and a fully-reflected
  `CameraCachePrivate.POV` raw fallback on TQ2 / Octopath (getters present but
  `ProcessEvent` returns nothing) — so you can *measure* the camera↔pawn delta.
  **That's the READ; the actual camera-FOLLOW-after-teleport fix below is still
  open** (POV read confirms the divergence but doesn't move the camera). Phase 2 ideas: FOV set/reset (`SetFOV`/`LockedFOV` is the only
  persistently-settable POV component); a "re-anchor camera" nudge after teleport
  (`SetViewTargetWithBlend(pawn,0)` + `SetGameCameraCutThisFrame()`). There is no
  universal Set POV — `UpdateCamera` overwrites it every tick. See
  [teleport-spec.md](teleport-spec.md) §15.
  The deep-force moves the pawn's root
  `ComponentToWorld`, but the camera tracks a separate child component
  (SpringArm / CameraComponent) or follow-camera actor whose world transform we
  never refresh — so the view stays put and can get **stuck unrecoverably**
  (no in-game event re-syncs the view-target chain; a save reload / area
  transition fixes it). Options, in order of cheapness: (1) invoke
  `APlayerController::SetViewTargetWithBlend(pawn, 0)` to re-anchor (likely also
  cooked out on these titles); (2) `APlayerCameraManager::SetGameCameraCutThisFrame()`
  for an instant cut; (3) deep-force the follow-camera component's
  `ComponentToWorld` too (need to *find* it — game-specific); (4) recompute
  child world transforms (manual `UpdateChildTransforms` — native, no
  reflection, hard). **Deferred**: no universal solution; a failed camera nudge
  risks making the stuck-camera worse. In-app disclaimer covers it.
- **TQ2 teleport — FIXED (build 1113); two minor caveats remain.** The old
  "separate visible actor" theory was **disproven** (build 1113 ViewTarget
  diagnostic): TQ2's pawn IS the camera view-target and owns the mesh + CMC. The
  failure was `K2_SetActorLocation` reporting success but not moving + a stale
  cached transform; fixed by always running `K2_SetWorldLocation` + deep-force in
  the CMC-freeze path. Marker teleport now works. Remaining: **(a) cursor teleport
  blocked** — TQ2 strips `GetMousePosition` (returns 0,0 / virtual cursor),
  `GetViewportSize`, and `KismetSystemLibrary`, so there's no generic way to read
  the cursor target (per-game RE only — low value, deferred); **(b) minor visual
  lag** — the mesh snaps over on the next move after a marker teleport (CMC network
  smoothing; a CMC smoothing-offset reset would fix it, Effort S, deferred). See
  [lessons-learned.md](lessons-learned.md) "TQ2 verdict".
- **Gamepad / mouse-extra-button hotkeys** — Effort: **M** · Risk: low.
  Marker hotkey capture is keyboard-only (`RegisterHotKey`). Mouse extra buttons
  + gamepad need low-level hooks / XInput polling ("record on all-released" per
  the user's spec). Deferred until requested.

-----

## Value Search — coverage + memory (build 923 plan)

Dependency order was **V3-A → V3-B → V1a → V3-C → V2**; **all shipped** (V3-C build 949:
DLL owns the set, UI is a server-side-filtered/sorted window; V2 build 954: ceiling
raised to 1M, sort/filter verified sub-second). Remaining open: **V1b** (container
prev-value refine) and **V1c live-verify**.

- **Deep Value-Search candidate → multi-level 🌍 drill** — ✅ **DONE build 1208.**
  Generalised `TryParseStructArrayInner`/`DrillToStructArrayInnerAsync` into
  `TryParseContainerPath` + `DrillDisplayPathAsync` (parse the full multi-`[N]`
  display path into ordered `(name,index)` segments; drill each as a container
  hop or direct-struct field; land on the final leaf). Wired into BOTH the VS/SPC
  `LocateInGWorldAsync` reach branch AND `NavigateToInstanceFieldAsync`
  (Open-in-Live-Walker — also fixes the offset-0 mis-select for deep candidates).
  Verified by a 4-agent audit (drill-sites + scan/capture correctness); the value
  was always FOUND — this was the land-ON-it polish. ⚠ in-game live-verify pending
  (multi-`[N]` 🌍 should land exactly on the SEED `...Tunes[N]` value).

- **Top-level `TSet<FStruct>` / `TMap<K,FStruct>` depth-1 inner leaves (Value Search)** —
  Effort: **S/M** · Risk: low. The static depth-1 collector (`collectStructArrayInner`)
  only covers `TArray<FStruct>`; the recursive `deepEmit` skips `depth<2` to avoid
  double-counting it. So the DIRECT fields of a struct element in a *top-level*
  Set/Map are scanned by neither path. (Nested ones — the SEED `MsTunes` case — are
  depth≥2 and ARE caught.) Fix: add a Set/Map analogue to `collectStructArrayInner`,
  or relax `deepEmit` to `depth>=1` for the Set/Map element side only. Audit #2.

- ✅ **SPC Strict-join `prop_offset` migration edge** — Effort: **S** · Risk: low. **Fixed 2026-12-29:** an array item's
  row joins without its stored offset, in the Strict and In-session keys, the snapshot diff and the pivot's discovery.
  1-level struct-array element rows now store `prop_offset=0` (build 1205, was
  `nf.Offset`); a Strict-mode SPC query that mixes a pre-1205 and a post-1205
  snapshot keys the same logical field differently. Either zero `prop_offset` for
  array-element rows in the Strict key, or bump the schema to force recapture.
  Audit #4. *Cosmetic unless mixing snapshots across the 1205 boundary.*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Interesting Props Locate in GWorld (PR #344). Grep the tag; tags resolve across files.


- **V1b — container prev-value refine (stable key)** — Effort: **M** · Risk: **high**.
  `Candidate.addr` stores a raw element address; TArray realloc already makes it stale,
  and TSparseArray is worse — freed slots get reused, so `c.addr` on refine may point at
  a different logical entry → Changed/Unchanged semantics silently lie. Store
  `container addr + slot index` as a stable key and re-walk the sparse array on refine
  (same idea as snapshot's `SelectArrayInnerKey`). **Do only if refine-on-container is
  actually requested.**
  *Parent: V1a TSet/TMap key|value scan shipped First-Scan-only, build 927 (dev-log
  2026-06-06).*

-----

## Experimental: Snapshot / SPC / Class Pivot

Gated behind the System-tab opt-in (`IExperimentalGate`). Design of record:
[experimental-snapshot-spc-pivot.md](experimental-snapshot-spc-pivot.md). Phases
0/A/B/C (C1+C3-lite+C4+C5+C6) + N1 noise picker all shipped; the engine rework
(in-memory hash-joins), heavy-query cancellation, persisted pivot index, and
Windows-only AOT backend all shipped (dev-log builds 805–923).

- **C2 — find-by-value locator + pivot handoff** — Effort: **M** · Risk: **med**.
  Closes the loop: locate which class/field holds a known value, then hand off into
  Class Pivot.
  *Parent: Pivot Phase C (C1/C3-lite/C4/C5/C6) shipped builds 830-877 (dev-log).*

- **A3c — CE .CT freeze-export from a diff/SPC/pivot hit** — Effort: **M** · Risk: low.
  Copy Address already covers the manual path; this is the full automated freeze export.
  *Parent: A3 diff engine + Copy Address shipped build 817.*

- **Heavier C3 scorer** — Effort: **M** · Risk: med. Jaccard stability + greedy compound
  key + class shortlist / volatility ranking (the "29i-3" scorer).
  *Parent: C3-lite key scorer shipped build 830.*

- **N1 v2 — per-`(class, prop)` deny granularity** — Effort: **M** · Risk: low. v1 is
  by-class; some classes (`ACharacter`, `APawn`) carry both gameplay fields (`Health`)
  and noise (`Velocity`, `LastRenderTime`). v2 would chevron-expand each Top-N row to its
  Top-K noisiest props. **Defer until v1 proves the bulk case is solved.**
  *Parent: N1 per-tab class denylist shipped builds 908-910 (dev-log 2026-06-05).*

- *(optional)* **`discrete`-style gzip blob storage** — Effort: M · Risk: low. Only if
  snapshot DB size becomes a real concern.

-----

## Bytecode cross-reference: property ↔ function — deferred follow-ups

Path 1 (BP Kismet bytecode) core + v2a, and Path 2 (native via Zydis/Denken) forward
direction, both shipped (dev-log builds 838-872).

- **Path 1 v2b — CFG-precise attribution** — Effort: **L** · Risk: **med-high**. v2a's
  "nearest entry offset" mis-attributes a sub-graph reached from multiple events via
  jumps; the `EX_Let*` write detector misses wrapped LHS (`Other.Field` / `Struct.Member`
  / `Arr[i] = x`). A real variable-length decoder (follow `EX_Jump` / `EX_JumpIfNot` /
  `EX_ComputedJump`, parse the LHS expression tree) fixes both. Reference:
  `vendor/RE-UE4SS/.../KismetDebugger.cpp` (`render_expr`) + `EExprToken`. **Only when a
  real mis-attribution motivates the cost.**
  *Parent: Path 1 + v2a shipped builds 838-861.*

- **Path 2 follow-ups** — (a) **reverse direction** (property → native funcs; needs
  disassembling every native function per query — expensive); (b) **SIB-indexed**
  `[reg+idx*scale+disp]` accesses (currently skipped); (c) ~~CFG-aware branch following~~ done, build 3825 `[DENKEN-BRANCHES-2026-12-23]`; what is left: calls through a
  vtable (8.6 to 10.5% of the exec thunks of Everspace 2 end in one) and switch tables; (d) live tuning of the
  `this`-tracking + Func-offset detector across more games.
  *Parent: Path 2 native UFunction analysis shipped builds 862-872.*

-----

## Call-UE-function / invoke

- **#2 Live ProcessEvent Call Profiler** — ✅ **SHIPPED build 2109** (new `Linie` module +
  "Live Funcs" tab). Ranks UFunctions by **observed behaviour** (Start → perform action →
  Stop → see what fired), the root-cause answer for game-specific functions (OpenShop/Dash)
  name heuristics can't find. Hot-path gate is one relaxed `atomic<bool>` load when off (the
  map + mutex are only touched while recording — the recording-window mutex was accepted over
  a lockless counter per the plan; escalate to a sharded table only if an in-game benchmark
  shows contention). `pe_profile_start` forces the PE hook via `UE5_EnsureGameThreadHook`.
  **Remaining:** in-game acceptance test (shop/dash on a live UE title) + confirm nil overhead
  with recording off. See [dev-log.md](dev-log.md) build 2109.

- **#7 View Snap Hotkey (Property → snap-to-step)** — Effort: **S-M** · Risk: **low**.
  Bind a CE hotkey that snaps a Float/Double property to the next N° step (rotation
  snap) — generalises to MoveSpeed multipliers, zoom levels, time-dilation cycling.
  New row action + `SnapHotkeyDialog` + `scripts/ue5_snap_helper.lua` +
  `SnapHotkeyScriptGenerator.cs`. **95% mirrors the build-719 freeze Route B.**

- **Add-on: AA(Baked) "Auto-tick every N ms"** — Effort: **S** · Risk: low. Wrap the
  generated `invokeUFunction` call in a `createTimer(N, callback)` block ([DISABLE] tears
  it down); same per-script keyed handle table as FreezeScript. Lands as a 1-day add-on
  after #7 (both touch the script generator + dialog).

- **#5 v2 — ObjectProperty return resolution + recursive struct expansion** —
  Effort: **S + S**. (a) Resolve ObjectProperty/ClassProperty returns to "Name (Class)"
  via a DLL pipe round-trip (`resolve_object_name(addr)` or extend the invoke response).
  (b) Recursively expand nested structs (`FHitResult.Location` → its own FVector rows).
  *Parent: #5 structured-return DataGrid shipped build 775, PR #211.*

- **#0c FTransform Translation offset** — Effort: **S** · Risk: low. `VectorStructNames
  (FTransform)` returns empty → zero hits. Needs per-version Translation offset detection
  (UE4 / UE5-non-LWC at +16, UE5 LWC at +32).
  *Parent: Value Search Phase 2 vectors shipped build 757, PR #208.*

- **FString / FText / TArray input in baked AA Script** — Effort: **M** · Risk: **med**.
  Functions like `KismetSystemLibrary::PrintString` are observable side-effect verify
  targets but unreachable — the helper's `writeBakedParams` only handles scalar inputs.
  Needs CE-side buffer alloc + FString header write (ptr/count/max) + keep-alive + free
  in the cleanup timer. Same pattern for FText + TArray-of-scalars. (Open since the build
  643-644 ES2 live test.)

- **LiveWalker batch generator (v2 of the CT batch)** — Effort: **S-M**. Heterogeneous
  rows (functions + fields + struct sub-fields + array elements) + drilldown state — needs
  its own UX pass.
  *Parent: #3 multi-row → one .CT batch (Interesting Funcs/Props) shipped build 760.*

- **Dual-connection pipe (eliminate head-of-line blocking)** — Effort: **M** · Risk:
  **high** (in-process DLL concurrency). **POSTPONED 2026-06-01.** Full design:
  [multi-connection-pipe-proposal.md](archive/multi-connection-pipe-proposal.md) *(archived — superseded by [multipipe-eval.md](multipipe-eval.md))*. Engine-side
  concurrency is already safe (builds 792/793 + SessionManager); residual risk is Fern's
  accept/shutdown rewrite. Benefit is moderate (parallel scans already shrank the blocking
  window) — revisit only if "UI freezes during a big scan" becomes a real pain.

- **KismetMathLibrary stub-pattern UX hint** — Effort: **S** · Risk: low. On UE 5.5+
  cooked Shipping, `KismetMathLibrary::Add_IntInt` etc. consistently return 0 (cooker
  strips the `execXxx` thunk). Add a "Recommended verification targets" footer hint when
  the selected class is `KismetMathLibrary` / `KismetSystemLibrary`, and update
  lessons-learned / test-games. (Not a feature to enable calling them — a UX redirect.)

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Mimic ReturnValue slot zeroed (build 3349). Grep the tag; tags resolve across files.


- **CE Lua AA Script activation hang — UX hardening** — Effort: **M** (mitigation) ·
  Risk: low. AA Script sometimes never reaches the mailbox (CE Lua froze or hid an error).
  Mitigations: re-arm helper-injected check on UI Connect; mailbox heartbeat `print()`
  before the write; early-exit `if not g_invokeMailbox then showMessage(...) end` in the
  helper. (UX hardening, not a correctness bug — we can't distinguish AA-error from CE
  freeze from the DLL side.)

-----

## Time / Timer control (Hemmung) — L1 + E SHIPPED and live-verified (builds 2151/2158); L2/L3 deferred

Eval memo: memory `project-timer-feature-eval`. Multi-agent + adversarially verified.
User ask = auto/manual-assisted discovery of game **time/timer components**, list the
**methods** handling them, real-time **lock/reset/adjust + multi-select**, and a
**cross-session persistence** path (Copy-CE-Field-like). Confirmed the DLL has ZERO
`TimeDilation`/`WorldSettings`/`TimerManager`/`CustomTimeDilation` refs today — new
capability, but every building block already ships. **Verdict: build in layers; the L2/L3
native-RE parts are exactly the reflection-invisible ones — cut them from v1.** Order below.

- **L0 — timer discovery docs recipe (ships today, ~0 code)** — Effort: **S** · Risk: low.
  BP-authored `Cooldown`/`RemainingTime`/`RespawnTime`/`Duration` floats are reflected
  UPROPERTYs → already found by Property Search (by name) + Value Search (by value; a
  ticking countdown survives repeated **Decreased** refines, count-up via Increased, paused
  via Unchanged). Lock via class-wide **Freeze** (`FreezeScriptGenerator`+`ue5_freeze_helper.lua`,
  restart+respawn-safe by class+offset re-enum); multi-select via **CheatTableBuilder** (a
  `List<CtPropertyRow>`, no builder change). Deliverable = a `docs/tips.md` recipe + a Group
  Scan example ({Elapsed↑, Remaining↓} in one object). *Parent: this eval.*

- **L1 — global game-speed control + Timing discovery category — DISCOVERY + DLL SHIPPED (build 2148); UI Time card (Part C) REMAINING** —
  Effort remaining: **M** · Risk: low. **DONE (build 2148, dev):** the `Hemmung` DLL module +
  `PropertyCategory.Timing` discovery category shipped and green (all 2453 C# tests + C++ self-tests).
  `Hemmung.cpp/.h` (roster 🟢) = absolute-value `Laufen` sibling: DIL_GLOBAL `AWorldSettings::TimeDilation`
  (GWorld→PersistentLevel→WorldSettings reflected chain + `Aura::FindInstancesByClass("WorldSettings")`
  fallback) + DIL_PAWN pawn `AActor::CustomTimeDilation`, write-on-drift re-assert worker, clamp
  [0.0,100.0]; exports `UE5_Set/ResetTimeDilation`, Mimic `CMD_TIME=15` (`TimeOp` SET/RESET, ufuncAddr =
  target), pipe `set/reset_time_dilation` + `get_time_state`. Discovery: `PropertyScoringTable.Timing`
  (append LAST → BuffDuration stays Combat) + `TimeStructTypes` (Timespan/DateTime/QualifiedFrameTime/
  FrameTime/Timecode) + `SeedQueries` timer terms + `ClassLocationScorer` GameplayEffect/GameplayAbility/
  WorldSettings +2 + function-side `UtilityKeywords` widen (Cooldown/Dilation/Delay/Interval/Elapsed/
  Recharge). Dev-log 2026-07-13; memory `project-timer-feature-eval`.
  **Part C UI Time card — DONE (build 2149; UI SUPERSEDED at build 2207 by the dual-row World+Player
  card — see dev-log 2026-07-15).** A "Time Dilation" card in the Teleport panel beside
  Move-Speed/Gravity: *as first shipped,* a "Player only" toggle (global `TimeDilation` vs pawn
  `CustomTimeDilation`), 0–3×
  slider + % + presets (Freeze/¼×/½×/1×/2×) + Apply/Reset/↻ + badge/readout; new `IDumpService`
  `Get/Set/ResetTimeDilation` (+ `TimeDilationKnob`/`TimeDilationSetResult`/`TimeState` models) + VM
  commands + en.axaml strings + 6 VM tests (2459 C# green).
  **CE Lua/.CT generation — DONE (build 2150).** `TimeDilationScriptGenerator` (mirrors
  `MovementScriptGenerator`): stateful `[ENABLE]`/`[DISABLE]` records poking `CMD_TIME=15` (op SET on tick, op
  RESET on untick); `CeLuaHygiene`-compliant; wired into the Teleport panel's "Add to CE" (2 records: World +
  Player) + "Save .CT" batch; 6 generator tests. So the dilation lock now works from a standalone CE table
  without the UI.
  **Persistence — DONE (build 2151).** (1) live read-back: `SetConnected` reflects the DLL's held dilation on
  connect + on target-switch (syncs the slider to the engaged value; `RefreshHeldTimeStateAsync`), disconnect
  resets the badge — the "state lives in the DLL, survives a UI reconnect" markers model. (2) disk preference:
  `TeleportUiOptions.TimeDilation`/`TimeTargetIsPawn` in `ui-options.json` pre-fill the last value+target
  across UI restarts (NOT auto-applied; live read-back wins). +2 VM tests + options round-trip.
  *(Those two keys were renamed `WorldTimeDilation`/`PawnTimeDilation` at build 2207 with no migration.)*
  **L1 COMPLETE + LIVE-VERIFIED on Elliot (UE4.27, build 2151)** — log confirms `set_time_dilation target=pawn
  value=0.5` → `hold 0.5000 (rc=0)`, held 0.5/1.0/2.0/1.4688×, reset clean, `get_time_state` polled on connect.
  Per-pawn `CustomTimeDilation` exercised; global `WorldSettings::TimeDilation` ✅ live
  2026-12-30 (DumperTest Shipping, build 3847: at 0.25 the fixture's per-tick counter ran at a quarter of its rate,
  -2.55 against -10.21 a second, and back to -10.21 after the reset). Also NOT built (deferred):
  `SetGlobalTimeDilation`/`GetTimeSeconds` invoke wrappers, and a dedicated opt-in function-side
  `FunctionCategory.Timing` bucket (timer methods currently land in Utility at weight 3 — below threshold
  without a class bonus / Show-All).
  **DON'T over-promise (adversarial corrections):** (a) locating the ACTIVE WorldSettings is
  NOT one line — `Aura::FindInstancesByClass` matches immediate class FName only (no `IsA`,
  `Aura.cpp:1365`), misses BP subclasses + can't disambiguate streaming/PIE sub-worlds →
  prefer INVOKING `SetGlobalTimeDilation` (calls `GetWorldSettings()` internally, price = its
  `[Min,Max]` clamp; a direct write bypasses the clamp but needs the right instance);
  (b) `Ubel` only READS today — a generic "write reflected float by name on object" surface is
  new; (c) paused worlds can't be stepped via dilation + active Sequencer flickers within the
  250ms drift window; (d) cross-game parity is CONDITIONAL — L1 inherits the tool's GObjects
  baseline burden on hard-cooked/SE-fork/encrypted titles, and bespoke non-UE time multipliers
  won't respond at all. Persistence (Copy-CE-Field-like), best→worst: class-wide **Freeze** >
  **GWorld-anchored AA Script** (`CeXmlExportService.GenerateGWorldWalkedSymbolXml`, `useAob`;
  registers a SYMBOL only → add a CE freeze or route TimeDilation through FreezeScriptGenerator
  with className=WorldSettings) > **StandaloneTrainer**; NONE survive a game PATCH; multi-select
  → CheatTableBuilder verbatim. *Parent: this eval; reuses movement-tuning-laufen + godmode-spec
  + autodetect-stats + standalone-trainer + aa-script-gworld-walk.*

- **L2 — GAS effect cooldowns (DEFER; feasible-with-caveats)** — Effort: **L** · Risk: high.
  Deep `UAbilitySystemComponent::ActiveGameplayEffects` walk: partly non-UPROPERTY
  (FastArraySerializer), remaining time is COMPUTED (`Duration-(Now-StartWorldTime)`, needs
  world time), version-fragile. Current ASC folding (P4 cross-object) reaches
  SpawnedAttributes/AttributeSets VALUES, NOT ActiveGameplayEffects. Only if a GAS title
  motivates it. *Parent: this eval.*

- **L3 — live `FTimerManager` timer enumeration (DEFER; research-grade native RE)** —
  Effort: **XL** · Risk: high. `FTimerManager` is NOT a UObject (FNoncopyable via native
  `UWorld::GetTimerManager()`); its `FTimerData` timers live in a TSparseArray+heap with
  handle indirection, none reflected. Per-version native layout (ExpireTime widened float→double
  in UE5; internals refactored across 4.x) + often-unresolvable C++/lambda callbacks =
  Avowed-packed-FUObjectItem-tier. A reflected BP `FTimerHandle` var is opaque (just an index)
  → does NOT yield remaining time. Recommend NOT in v1. *Parent: this eval.*

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): Hemmung E, Linie cadence flag (build 2158). Grep the tag; tags resolve across files.


-----

## MindsEye licensee fork — follow-ups (GObjects + GNames SHIPPED builds 2220/2238)

> ⏳ **The maintainer, 2026-10-27: MindsEye is not owned here** (it was a weekend free play), so every row below is scheduled LAST and its live check is pending until the title is on hand again.

Both halves are live-verified end-to-end, but **on game version 7.3.1 only** (PE hash
`0863E3B90C993000`). Everything below was identified while shipping and deliberately not blocked on;
full context + the re-derivation playbook is in [mindseye-fork-notes.md](mindseye-fork-notes.md).
**Before touching any of these, check the PE hash** — if it moved, the constants come first.

- **Wide `FNameEntry` payloads are not de-obfuscated** — Effort: **S-M** · Risk: low.
  `Serie::GetString` applies the XOR only in the **ANSI** branch; the wide branch reads and
  `EncodeUtf16`s the raw ciphertext, which `IsImplausibleWideName` then rejects → empty name.
  `Genau::ObfChainOk` likewise bails on the first wide entry ("stop, do not judge"). The fork ships a
  wide twin de-obfuscator (RVA `0x0178B540` on the solved build, `add r8,r8` — i.e. the same key,
  applied over 2-byte units), so wide names **are** obfuscated and the key lookup already works for
  them. Low practical impact (most FNames are ANSI) but it is a real hole: any wide name silently
  resolves empty rather than wrong. Fix = mirror the ANSI XOR into the wide branch (per-byte over the
  UTF-16 payload) + let `ObfChainOk` corroborate on wide entries instead of aborting.
  *Parent: MindsEye GNames, dev-log 2026-07-19 (build 2238).*

- ✅ **Process-lifetime caches that no rescan clears** — done 2026-12-23, red then green (`genau_scan_test`
  ENCRYPTED.02–04, `dll_core_test` EXPERIMENTAL.06): a new scan forgets the fork's name-key table and
  reads the UI's experimental switch again, so switching it on needs a rescan and no re-inject.
  *Parent: MindsEye GNames, dev-log 2026-07-19 (build 2238).*

- ✅ **`find_anchors.py` from the re-derivation playbook is not committed** — **done 2026-12-29:** `tools/pe/find_anchors.py`
  lists the engine files a PE names and the functions that refer to each. As found:
  [mindseye-fork-notes.md](mindseye-fork-notes.md) step 0 tells the reader to run
  `uv run python find_anchors.py <exe>`, but `tools/pe/` only has `disasm_function.py` (which takes explicit
  VAs — it neither parses `.pdata` nor searches for `__FILE__` anchors), `minidump_triage.py` and
  `pe_imports_exports.py`. So the playbook's first two steps have to be re-scripted ad hoc, which is
  exactly the friction the playbook exists to remove. Either commit the script under `tools/pe/` (with
  a line in [tools/README.md](../tools/README.md)) or rewrite steps 0–2 against what is actually
  committed. *Parent: MindsEye docs, commit `8ef4a9f`.*

- **`GAP = 2` is hardcoded, so a second fork needs a code change** — Effort: **S** · Risk: low.
  The obfuscated-payload gap is a `constexpr int GAP = 2` inside `TryObfuscatedPool` ("the only forked
  geometry seen so far"). That is the honest call today — inventing a search over gaps would weaken
  acceptance for zero known benefit — but note it as the first thing to generalise if a second
  licensee fork with a different `FNameEntry` shape appears. Do **not** pre-emptively loosen it.
  *Parent: MindsEye GNames, dev-log 2026-07-19 (build 2238).*

-----

## Property scoring / discovery

- **Class Family Browser (Proposal C)** — Effort: **L** · Risk: **med**. New "Class
  Family" tab bucketing game classes by inferred role (Character / Pawn / Inventory /
  Stats / Save / Components / DataAssets / DataTables / GameMode) — the "I have no idea
  where to start in a new game" entry point. **NOT a jump-in-and-code task** — the
  classification heuristic + UI design needs its own planning round (cluster the dump
  corpus's BPGCs by property-name similarity first).

- **Proposal B — per-row "similar BP-added properties"** — Effort: **M** · Risk: low.
  **DEFERRED indefinitely.** When the user lands on `bCanBeDamaged @ AActor`, surface a
  side-panel of fuzzy-matched game-specific bools (`bIsImmortal @ BP_PlayerCharacter_C`).
  B' (the broad-sweep Interesting Properties) already covers the workflow — revisit only
  if a real user reports the specific gap B fills.

- **Runtime `keywords.json` override** — Effort: **M** · Risk: **med**. Let users tune
  the scoring tables without recompiling (source-gen JSON for AOT; hardcoded fallback;
  additive vs replace mode; "Export current tables to JSON" seed button). **Only if a
  user actually asks.**

- **More-genre dump coverage (calibration)** — Effort: **S** (mostly user-side). The
  corpus is heavy on JRPG/sim/ARPG/FPS/racing/sandbox; missing MMO/fighting/horror/RTS/
  sports-sim. Dump 3-5 games per genre → re-run `scripts/analysis/analyze_dumps.py` → PR
  keyword adds with evidence attached.

-----

## Carryover capability gaps

Pick up when the active plan finishes or when blocked.

- ~~**MulticastSparseDelegateProperty UE 4.23-4.27**~~ — **DONE for 4.27 (build 2399)**, and
  the plan that used to sit here was based on a false premise. It said UE4 needed a separate
  AOB plus a walker branch for an `FObjectKey {FWeakObjectPtr; int32}` (16B) outer key with
  stride `0x60 → 0x68`. The DropIn 4.27.2 PDB shows the outer key is a **raw `UObjectBase*`**
  exactly as on UE5, and `FObjectKey` is **8** bytes, not 16. No new stride, no key
  reconstruction: deleting the `UEVersion < 500` gate was the entire fix, and `SPARSE_ES2_1`
  already resolved correctly on 4.27 (2 extra 4.27-verified patterns added anyway).
  **Remaining — narrowed 2026-07-29.** 4.23 is no longer unsampled: the self-built
  `UE4.23-Flying` oracle PDB-confirms the outer key is a raw `UObjectBase const*` at the very
  version sparse delegates were INTRODUCED, character-identical to 4.24, and `SPARSE_DI427_1`
  resolves it live. Combined with 4.24/4.25/4.27 that leaves **only 4.26** without a symbolised
  monolithic sample of its own (the 4.26 Satisfactory rows are modular DLLs and do carry the
  symbol). The key shape is now measured at every version the feature has ever had, so this is
  redundancy rather than a gap; the walker's runtime key-shape probe remains the real mitigation
  and is what covers licensee forks no sample can.

- ✅ **Find Refs v4 — TMap / TSet weak-like inner sides** `[REFS-HANDLE-IN-BAG-2026-12-29]` — **done 2026-12-29, red
  then green.** Weak, soft and lazy pointers, interfaces and delegates are read as the key or value of a map and as the
  element of a set, by Find References and by every search that follows outgoing pointers (Locate in GWorld, Related
  Objects, current-target detection). Not checked on a running game. What was filed:
  Currently Object/Class only; weak/soft pointer collections (`TMap<UObject*,
  FWeakObjectPtr>` etc.) silently miss target hits. Reuse the v3 weak-resolve helper
  inside the existing TMap/TSet walkers in `Aura::FindReferencesToUObject`.

- **FieldPathProperty drill-down + Find Refs** — Effort: **M** · Risk: **low**. Last
  remaining no-handler property type. Rare in shipping games (only Editor-derived
  classes) — genuinely low priority.

- **GWorld coverage** — Effort: **S each** · Risk: low. Two remaining titles:
  - **Star Wars Jedi: Survivor** (UE 4.26, per its RE-UE4SS config) — untested; needs an AOB sweep + result triage.
  - **Satisfactory** (UE 5.3, modular DLL build) — (1) proxy DLL injection fails (loader
    bypasses normal proxy hooking; workaround = CE manual injection); (2) GWorld pattern
    likely lives in `CoreUObject-Win64-Shipping.dll` — adapt `Genau::FindAll` to scan
    multiple modules when the primary scan fails.

- **`kPublishers[]` table additions** — Effort: **S each** · Risk: **high** (if added
  casually — wrong publisher bias overrides correct detection). Only add a publisher with
  ≥3 misdetected titles AND a clear pattern. Wait for real misdetection reports.

- **UE 6.0 readiness — version-string map entry + remote-object watch (do only with a real UE6 binary)** —
  Effort: **S** · Risk: low. UE 6.0 is **layout-identical to UE 5.8** across every structure the dumper
  reads (verified `origin/5.8..origin/ue6-main`, 2026-06-30 — see [technical-notes.md](technical-notes.md));
  the core walk + AOBs are already UE6-ready, nothing to implement now. Two small, deferred items:
  (1) **Version-string map** — `kVersionNeedles` tops out at `{"5.9.",509}` (build 3772); no `6.0.`→600 entry, so UE6
  games fall to the bias fallback (dynamic detection still works, so this is detection-clarity only).
  Adding `{"6.0.",600}` needs a `kVersionDetectLogicRev` bump (forces a one-time re-detect of all cached
  games) **and** care vs game-version strings like "6.0" (mirror the "15.6.0" guard at `Genau.cpp:2221`).
  (2) **UE6 AOBs** — add UE6-specific AOBs only against a real binary; our AOBs wildcard displacements and
  resolve the pointer, so the 5.8/6.0 reordered fields are handled post-resolve by the existing "UE5.8"
  preset. `StaticAllocateObject` gained a `UObject*` param (body changed) but the GObjects AOBs target the
  `mov reg,[rip+GUObjectArray]` sites, not that prologue. **Watch-item (far future, not shipping-default):**
  `UE_WITH_REMOTE_OBJECT_HANDLE` (experimental multi-server / UEFN remote objects, OFF in normal shipping)
  inserts `FRemoteObjectId` into `UObjectBase` (between `InternalIndex` and `ClassPrivate`) and `FUObjectItem`;
  if a UE6 game ships it ON, the hardcoded `OFF_UOBJECT_*` offsets shift by `sizeof(FRemoteObjectId)` and
  FUObjectItem packing is forced off — a real handler branch would then be needed.
  *Parent: UE6-vs-5.8 parity audit (2026-06-30); per-structure detail in technical-notes.md.*

-----

## CE Lua — two Teleport-row defects left open by the build-2743 sweep

Both were found by the audit behind [dev-log.md](dev-log.md) 2026-08-06 (build 2743) and
deliberately NOT fixed in it: each needs a product decision, not a mechanical change.

- **`Get camera POV` and `Get current coords` display nothing by default.** Effort **S** · Risk low.
  Both format their numbers only through `dbg(...)`
  ([`TeleportScriptGenerator.cs`](../ui/UE5DumpUI/Services/TeleportScriptGenerator.cs), the `op == 11`
  and `op == 0` blocks), which is silent at the shipped `DEBUG == 0` — so the two rows whose ENTIRE
  purpose is to show a number show nothing and then auto-close the window. **The decision:** a bare
  `print()` reopens the Lua Engine window this project works hard to keep shut; `showMessage` is
  modal and awkward to copy from; writing the value into a CE memory record is the most CE-native
  but needs a record to write to. Pick one before coding.

- ✅ `[CE-CLEARALL-3DIALOGS]` **FIXED 2026-10-27** (red `12fd75ee` / green `959b5b21`), designed from the 2026-09-10 amendment below: `if hadError then break end` right after BOTH the idle wait and the mailbox wait, leaving the slot loop (never a return), so the deferred untick still runs; run on CE's Lua VM against a fake mailbox: a wedged slot 0 gives one dialog (was 3) and a busy-then-drained one clears nothing after it (was 3). Live check owed. Was:
- **`Clear all markers` can raise three dialogs for one click.** Effort **S** · Risk low. The
  busy/timeout `break` lands inside the idle-wait / status `while`, not the `for slot = 0, 2` loop,
  so after a wedged mailbox on slot 0 the loop still runs slots 1 and 2. `hadError` does correctly
  suppress the false "all markers cleared" line and the auto-close, so this is UX cost rather than a
  correctness lie — which is why it was left. Fix = a flag checked at the top of the slot loop.
  ⚠ *Amended 2026-09-10 by wave A4 (`[TRACKB-A4-2026-09-10]`, refuted A4-5-2).*
  - *That fix is INSUFFICIENT. A top-of-loop flag cannot stop slot 0's own clear in the same
    iteration. The DLL drains the mailbox on its own thread while CE sits in the modal "busy"
    dialog, so after OK the `readInteger(cmd) == 0` re-read at `:266` can pass and clear slot 0
    anyway. The user then reads "markers not cleared" over cleared markers.*
  - *The misreport is in the benign direction, so this stays LOW / UX.*
  - *Safe repair: `if hadError then break end` immediately after BOTH the idle wait and the mailbox
    wait, which leaves the `for` loop with the deferred untick still reachable.*
  - *Never change onBusy to `return`: that strands the momentary record ticked.*

-----

## CE Lua — `executeCodeEx` follow-up (CE source audit 2026-08-11)

The two defects this section opened — `ue5_dissect.lua`'s infinite timeout and every call site
discarding CE's reason string — **shipped**; see [dev-log.md](dev-log.md). CE-side detail lives in
[ce-plugin-sdk-notes.md](ce-plugin-sdk-notes.md) §13. One judgement call is left:

- **Decide whether 5 s is the right freeze ceiling.** Effort **S** · Risk low — INFO, not a bug.
  `DllCallTimeoutMs = 5000` is not merely a timeout: because the wait cannot be pumped, it is a
  **hard ceiling on how long CE's GUI can be frozen**, and its XML doc previously implied only the
  infinite case hangs the UI. The doc comment is now corrected; the *value* is still unexamined.
  Nothing measured says 5 s is wrong — this is a "we now know what the number means" item.

-----

### 🔴 NEW 2026-08-14 — DumperTest cannot currently detect ANY of the audit #5 cluster ① fixes

**Checked, not assumed.** The sample's four containers are `TSet<int32>`, `TMap<FName,int32>`,
`TMap<int32,float>`, `TArray<FDumperTestStat>`. Working the arithmetic for each:

| Sample container | pairAlign | unpadded pair | old stride | new stride | discriminates? |
|---|--:|--:|--:|--:|---|
| `TMap<FName,int32>` (non-CPN) | 4 | 12 | 20 | 20 | ❌ identical |
| `TMap<int32,float>` | 4 | 8 | 16 | 16 | ❌ identical |
| `TSet<int32>` | — | — | 12 | 12 | ❌ TSet is unaffected by design |
| `TArray<FDumperTestStat>` | — | — | — | — | ❌ not a sparse container |

**The sample has exactly the blind spot the unit tests had** — every pair is either 4-aligned or
already a multiple of 8, so nothing discriminates. It also cannot reach MG2/A2: the containers hold
**3 entries each** and nothing is ever removed, while A2 needs **>128** entries (the `TBitArray` heap
spill) and MG2 needs a removal.

`FDumperTestStat` does not help either: it carries an `FText` (a `TSharedRef`, so 8-aligned), which
is exactly the case the size guess gets *right*.

**Add these five properties** (the arithmetic each one is chosen to expose):

- `TMap<int64,int32> Map_I64ToI32;` — pairAlign 8, unpadded 12 → **old 20 vs new 24**. The core MG1
  witness. `int64` key rather than `UObject*` so there is no lifetime/GC variable in the test.
- `TMap<FString,int32> Map_StrToInt;` — unpadded 20 → **old 28 vs new 32**. A second MG1 witness with
  different arithmetic, so one wrong assumption cannot pass both.
- A deliberately **4-aligned POD** struct (`USTRUCT FDumperTestVec3f { float X, Y, Z; }` — no FText,
  no pointer, no double) + `TMap<int32,FDumperTestVec3f> Map_IntToVec3f;` — **MG3**: the size guess
  says "≥8 ⇒ align 8" and puts the value at +8 where it really sits at **+4**, so *even element 0* is
  wrong. This is the only shape that exercises the `UScriptStruct::MinAlignment` read. It doubles as
  **A4**'s target (a scalar leaf inside a map's struct side).
- `TSet<int32> Set_Big;` populated with **200** entries, then `Remove()` of a **low** index (< 128)
  at BeginPlay — **A2** (post-spill stale inline bits: the freed low slot must not appear) and **MG2**
  (header count must equal the rows rendered).
- `TSet<FDumperTestVec3f> Set_Struct;` — **A4**'s set side.

**U2 cannot be covered this way.** `WITH_CASE_PRESERVING_NAME` is an engine build flag, not a project
property — it needs either a custom engine build or a real CPN title (Titan Quest II, UE 5.7).

**Where to edit.** `tools/ue-sample/DumperTest` is the source of record and holds **only** the
`DumperTest*` actor/types sources; the live project `D:\Unreal Projects\DumperTest` additionally has
the project scaffolding the repo does not track (`.uproject`, `Config/`, `Content/`, `Plugins/`,
`DumperTest.Build.cs`, the module `DumperTest.cpp/.h`, `DumperTestCharacter.*`). So syncing is a
**file-level copy of the tracked sources**, never a directory overwrite — the latter would drop the
scaffolding. Edit the repo copy first, then copy those files across and rebuild.

*(Checked 2026-08-14: the two copies differ by **line endings only** — `diff --strip-trailing-cr`
reports them identical. Nothing has desynced.)*

-----

> 📦 **Archived 2026-12-29:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-12-29-build-3831.md](archive/todo-closed-2026-12-29-build-3831.md): pending-verification_zh-TW.md rewrite (2026-08-17). Grep the tag; tags resolve across files.

## Live-game verification — moved to its own file

**→ [verification-register.md](verification-register.md)** — everything shipped but not yet proven
against a running game.

It lived here until 2026-09-03 and had reached **10,506 of this file's 13,143 lines (80%)**, which is
why todo.md stopped reading like a todo. It is a different kind of record: the work is already
written and the proof is what is owed, so it has its own lifecycle and does not belong in a list of
what to build next. Its charter — including *why* a manual UI play-test cannot replace it — is at the
top of that file.

-----

## See-through (Schlacht) — "pass light/shadow through too?" — EVALUATED (mostly WON'T-DO)

**Question:** can See-through also let the occluder's **light/shadow** effects pass through, not just
its mesh? **Verdict: split by lighting type — dynamic is already handled; baked is infeasible from an
injected DLL.** (36-agent adversarial verify against UE engine source, 2026-07-09.)

- **Dynamic / real-time light (movable lights, Lumen GI+reflections, DF shadows/DFAO, HW ray tracing)
  — ALREADY passes through, no code change.** `AActor::SetActorHiddenInGame(true)` sets `bHidden` →
  `UPrimitiveComponent::ShouldRender()` false → `ShouldComponentAddToScene()` false (default flags) →
  the primitive is dropped from the render scene entirely, so it is absent from the **shadow-depth
  pass** too — the dynamic shadow vanishes with the mesh (community's `bCastHiddenShadow=true` recipe
  exists only because default hiding drops the shadow). UE5 does the same for the mesh distance-field /
  Lumen scene: `PrimitiveNeedsDistanceFieldSceneData()` has `IsDrawnInGame()` as a required OR-term,
  and `FScene::UpdatePrimitivesIsDrawn_RenderThread()` calls `DistanceFieldSceneData.RemovePrimitive()`
  + `LumenRemovePrimitive()` on the hide branch by default; the HW-RT gather also skips `!bDrawInGame`
  primitives. So on a Lumen/movable-light game, hiding the wall already removes its shadow, GI
  occlusion, and RT contribution.

- **Exception (fixable): a game that sets `bCastHiddenShadow=true` (or `bAffectIndirectLightingWhileHidden`)
  on world meshes** keeps the shadow/GI after hide (that flag's whole purpose is cast-while-hidden).
  **Only actionable enhancement:** alongside `SetActorHiddenInGame`, also invoke
  `UPrimitiveComponent::SetCastShadow(false)` / `SetCastHiddenShadow(false)` (and
  `SetAffectDistanceFieldLighting(false)` for Lumen/DF) on each of the hit actor's primitive components,
  restoring on un-hide. All are `BlueprintCallable` UFUNCTIONs reachable via the existing
  `UE5_CallProcessEventEx` ProcessEvent path; component enumeration already exists (`GetRelatedObjects`).
  Effort: **S** · Risk: low. **Do only if a real game shows a lingering shadow after See-through hides
  the mesh** (LIVE-VERIFY first, per the module's ethos). Won't help baked lighting.

- **Baked / static light (Static or Stationary mobility — the common case for UE4 & perf-sensitive UE5
  world geometry: locked-60fps, mobile, VR) — INFEASIBLE, WON'T-DO.** The wall's shadow is baked by
  Lightmass into the **receiving** surface's (floor / neighbouring wall) lightmap texture (and per-object
  distance-field shadow maps for Stationary), stored per-mesh in the `MapBuildDataRegistry` — it lives
  on the receiver, not the caster. `SetActorHiddenInGame` only toggles the caster's own primitive
  visibility; it cannot touch another mesh's lightmap, so a **"ghost shadow"** stays exactly where the
  wall was. Removing a baked shadow needs an editor-time **Build Lighting** (Lightmass is editor-only,
  stripped from shipping/cooked builds); no runtime API recomputes lightmaps. The only external "fix"
  is forcing the whole level to unlit/dynamic (`r.AllowStaticLighting 0` + restart — global, breaks all
  level lighting), which isn't worth it. This is why many games show a residual shadow after See-through
  hides the mesh — nothing we can do about it from a DLL.

*Parent: Schlacht Stage 1 (dev-log 2026-07-08 build ~1989; project-seethrough-occluders-schlacht).*

-----

## 4th proxy DLL — winmm.dll — ✅ SHIPPED build 2317, **archived**

Shipped as a free *slot* (dxgi/version are taken by ReShade and ASI loaders), not for coverage.
The census and rationale moved to
[archive/todo-closed-2026-08-build-2715.md](archive/todo-closed-2026-08-build-2715.md).

-----

## Speculative — pick if the active plan finishes ahead of schedule

Not yet committed to:

- **Invoke history / favorites panel** — auto-record (target, args, result) per
  invocation; one-click re-fire.
- **Dry-run-first invoke** — for never-called functions, invoke with zero/sentinel params
  first to detect a crash before committing real args.
- **CE table builder** — bundle selected pointer entries + AA scripts into a single `.ct`,
  auto-grouped by category (broader than the build-760 Interesting Funcs/Props batch).
- **Global hotkey binding** for shortlisted functions ("give 1000 gold" on Ctrl+G).
- **Property freeze — Route A (docs only)** — reuse CE XML/CSX export to land a pointer
  chain, user manually ticks Freeze in CE. Works today, no code; tradeoff is the chain
  binds to one resolved instance (breaks on respawn). Keep for one-shot static-singleton
  freezes so users don't have to wait for Route B.

-----
## Evaluations that used to live here

Two finished evaluations were moved out on 2026-08-25 — they are decisions with verdicts, not open
tasks, and this repo already keeps evaluations as their own files:

* [output-monitor-pin-eval.md](output-monitor-pin-eval.md) — can a game with no monitor-select UI
  be pinned to one screen? (EVALUATED 2026-07-23, **NOT BUILT**)
* [ue-perf-counters-eval.md](ue-perf-counters-eval.md) — UE performance counters in the UI
  (EVALUATED 2026-07-23, tiered; Tier 0 **WON'T DO**)

Nothing was edited, only moved.

-----

> 📦 **Archived 2026-10-28:** 1 closed unit(s) moved byte-identical to [archive/todo-closed-2026-10-28-build-3661.md](archive/todo-closed-2026-10-28-build-3661.md): `[A7-FINDBYADDR-2026-09-06] (with [A7-CORETEST-2026-08-25], [B18-CORETEST-2026-08-25])`. Grep the tag; tags resolve across files.

