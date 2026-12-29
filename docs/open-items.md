# Open items — the one index

**Everything that is still open, one line each.** Read this page to answer "what is left?" or to pick the next item. Do
not scan [todo.md](todo.md) or [verification-register.md](verification-register.md) for open markers: they hold the
detail, thousands of lines of it, and this page says where to look.

**How to read a row.** *key* is the text to `grep` for in the file that *in* names (`todo` or `register`). *needs* is what
the work takes: `nothing` means it can start now, `no host known` that no game or program here can show it.

**How to keep it true.** A commit that finds, closes or re-scopes an item changes its row here in the same commit.
Delete the row of a closed item; the detail file and the dev-log keep the history. `tools/check_open_index.py` (run by
`check_all.py` and by CI) fails when a heading or a census row is marked open and has no row here, and when a row's key
is gone from its file. It cannot see an open item written into a paragraph: that one depends on the author.

## Tidy log

When the files were last read in full. Do that again only when the maintainer asks; between two rows, this page is kept
true commit by commit.

| date | build | what was read and changed |
|---|---|---|
| 2026-12-29 | 3831 | Both files, in six regions: one reader each, and three checkers against the archive, the dev-log and the code. This page was made. 228 closed units left `todo.md` and 8 left the register ([archive/README.md](archive/README.md)), and 58 headings still marked open for finished work were corrected. |
| 2026-10-28 | 3661 | `todo.md`, the audit #5 register and the register's pending rows, into `todo.md`'s census `[OPEN-CENSUS-2026-10-28]`. |

## 1. Defects

Something is wrong and not fixed. Rows that need nothing come first within a severity.

| key | severity | what is left | needs | in |
|---|---|---|---|---|
| `[LAND-UI-RECONNECT]` | LOW | When a second dumper copy takes over a game, the UI shows Disconnected and never redials, though the same pipe name is served again. | nothing | todo |
| `[LAND-MCP-FLOOR-AT-SEND]` | LOW | The MCP server checks a write's minimum DLL build before sending, not at the send, so an older copy taking over in between can receive it. | nothing | todo |
| `[GRAUSAM-SUBCLASS-PROP-SHARED]` | LOW | After a second dumper copy takes over, its Keep Foreground skips windows the first copy already hooked, so half of the feature does nothing. | nothing | todo |
| `[SHUTDOWN-HOOK-REARM]` | LOW | During shutdown, releasing the MCP server's holds can switch the ProcessEvent hook back on in a copy that is shutting down. | nothing | todo |
| `[CLASSPIVOT-DT-CONNECT-RACE]` | LOW | In Class Pivot, a class reload that lands while the DataTable source is shown clears the table's field list. | nothing | todo |
| `[UE58-ADJ14-PREALLOC]` | LOW | On UE 5.8 with a preallocated object array, two GObjects patterns hand over an address 8 bytes off with a frozen object count. | nothing | todo |
| `[MCP-DROP-GLOBAL-CANCEL]` | LOW | A dropped pipe connection briefly cancels work of every thread not tied to a connection, so a Cheat Engine call then returns cut short. | nothing | todo |
| `[SENSE-COUNTERS-PROCESS-WIDE]` | LOW | The UI's PERF line for an operation also counts commands the MCP server ran in the meantime. | nothing | todo |
| `[LW-REFRESH-STATUS-DUP]` | LOW | Overlapping refreshes of a container in Live Walker repeat the same 'Showing the first N' sentence in the status line. | nothing | todo |
| `[GNAMES-STRINGREF-FINDS-NOTHING]` | LOW | The fallback that looks for GNames through a known string found nothing on any Everspace 2 build; fix it or remove it. | nothing | todo |
| `[POINTERS-DISCONNECT-STALE-ERROR]` | LOW | The System tab keeps showing the previous game's red DLL error after that game closes and a new one connects. | nothing | todo |
| `[RADAR-REFINE-HOLDS-MU]` | LOW | While one client refines a value scan, every other client's scan command waits, because the refine holds the shared lock. | nothing | todo |
| `[NAMECACHE-LONG-CLIENT-UNBOUNDED]` | LOW | The object name cache grows without limit while a long-lived client such as the MCP server stays connected. | nothing | todo |
| `[PIPE-HOLDERS-PARTIAL-UNSAID]` | LOW | The 'pipe is busy' list can miss a client held by another dumper copy, and does not say that the list is incomplete. | nothing | todo |
| `[FIXED-ARRAY-REST-2026-12-23]` | LOW | Fixed-size C arrays still show only the first value in the SDK header, Dump Explorer, DataTable rows, dissect, Freeze and Force. | nothing | todo |
| `[CEXML-SET-OBJECT-FLAT]` | LOW | In a CE table export, a set of object pointers lists its items as flat values that cannot be opened. | nothing | todo |
| `[CEXML-DROPDOWN-SELF-LINK]` | LOW | Two exports pasted into one CE table can repeat each other's names and mix up their enum lists; at Drill Depth 0 struct array enums show numbers. | nothing | todo |
| `[CALLEXPORT-PROCESS-NAME]` | LOW | The call_export rig does not find a Shipping process by its short name and dies on the localized empty tasklist reply. | nothing | todo |
| `[EXPOFF-ROUND3-PAUSED]` | LOW | An Apply or Hold in flight when the experimental features are unticked can land after the teardown, and the fly_toggle hotkey path has no test. | nothing | todo |
| `[HOTKEY-REBIND-DEAD]` | LOW | The startup hotkey conflict banner says to reconnect, but a reconnect registers no hotkey again. | nothing | todo |
| `` Residual, not this row: any other refusal (`MR_ERR_WRITE` `` | LOW | A gravity direction write or read failure is reported as no pawn or no CharacterMovement. | nothing | todo |
| `**DataTable objects.** The RowMap row` | LOW | Each refresh of a DataTable in Live Walker rebuilds the grid and scrolls it to the top, because the added RowMap row never matches the fresh field list. | nothing | todo |
| `` **The mailbox gate pins only `ContractVersion` `` | LOW | No gate compares the C# mailbox offsets and command ids, or Teleport's inline ones, with Mimic.h. | nothing | todo |
| `An unreadable mailbox (the game has exited)` | LOW | Scripts report a wedged scan when the game has exited, and their wait freezes Cheat Engine for up to 25 s. | nothing | todo |
| `**SDK / USMAP exports** write straight` | LOW | SDK and USMAP exports write to the final file name, so an interrupted write leaves a truncated file. | nothing | todo |
| `**Live Funcs' Diff baseline survives a reconnect` | LOW | A Live Funcs baseline taken on one game stays in use after connecting to another. | nothing | todo |
| `` **`Sein` rotation:** `` | LOW | When a log rename fails because another program holds the file, the reopen erases the previous 8 MB. | nothing | todo |
| `**Two-lane stall banner can stick ON:**` | LOW | The stall banner is raised outside its lock with a stale value, so it can stay on after the stall ends. | nothing | todo |
| `**The router's reconnect-both teardown** cancels` | LOW | A game exit can read as a user cancel, for example First Scan cancelled, on the pipe lane that survived. | nothing | todo |
| `` `FREEZE_KEY` is shared by two freeze records `` | LOW | Two freeze records on one field share a key, so enabling the second silently stops the first. | nothing | todo |
| `` TimeDilation's `[DISABLE]` uses SilentReturn `` | LOW | Unticking a time dilation record while the mailbox is busy leaves the cheat running and says nothing. | nothing | todo |
| `` **`RecycleBinPolicy` leads:** `` | LOW | A file larger than the Recycle Bin is deleted for good without a warning. | nothing | todo |
| `**Float Exact twin:**` | LOW | An exact fractional value typed in Snapshot Group Match or SPC never matches a float field; Value Search does. | nothing | todo |
| `` **`UsmapExportService.GenerateUsmapAsync`** drops classes `` | LOW | A USMAP export leaves out classes whose walk failed and does not report how many. | nothing | todo |
| `WideGrade` | LOW | A 4-byte enum is captured and scanned as its low byte only, so 24000 reads as 192. | nothing | todo |
| `[CABI-EXECCODEEX-RC-COMMENT]` | LOW | Four comments in Frieren.h still say executeCodeEx cannot read a return value, which was measured false. | nothing | todo |
| `migration edge` | LOW | A Strict SPC query that mixes a snapshot from before build 1205 with a newer one gives the same struct-array field two different keys, so the rows do not join. | nothing | todo |
| `from the re-derivation playbook is not committed` | LOW | The MindsEye playbook tells the reader to run find_anchors.py, which is not in the repo; commit it or rewrite steps 0 to 2. | nothing | todo |
| `` **`PointerQueryScriptGenerator.cs:161-162`** `` | LOW | Unmeasured: enabling a pointer record may free the buffer of another live record that uses the same symbol. | Cheat Engine | todo |
| `**Snapshot auto loop.**` | LOW | Unmeasured: once the database file is over the cap, each later auto capture may stop after one chunk and still count. | DumperTest 5.4 | todo |
| `the fallback answered correctly` | LOW | If every GObjects pattern fails, the fallback scan can accept a wrong table and init still reports Complete with no warning (seen on a staged DLL only). | DumperTest 5.4 with a staged DLL | register |
| `[SEETHRU-PIERCE-LAST-WRITER]` | LOW | When Cheat Engine and the UI both hold See-through, whoever wrote last sets the depth for both; keep one depth each, or record it as intended. | maintainer's decision | todo |
| `payloads are not de-obfuscated` | LOW | On the MindsEye fork a wide name resolves to empty, because only the narrow branch removes the obfuscation. | MindsEye | todo |
| `[AOBM-LISTING-FLAKE]` | INFO | A C# test that lists a live pipe within 150 ms failed once under the full suite; measure how often, and give it a budget it does not race. | nothing | todo |
| `Frieren retries a refused ProcessEvent up to 8 times` | INFO | A refused ProcessEvent hook is retried and logged up to 8 times, and bytes patched between the vet and the hook go unvetted. | nothing | todo |
| `[HIMMEL-PAL51-OFFSETS]` | INFO | The PAL51 note in Himmel.h names offsets that ValidateSparseDelegates does not read. | nothing | todo |
| `[SEIN-UNROUTED-CATS]` | INFO | The PROXY and SEETHRU log categories have no route and land in init.log only by the fallback. | nothing | todo |
| `[VND583-07]` | INFO | On a case-preserving build, names use the comparison spelling where UE shows the display spelling. | nothing | todo |
| `Two stale comments` | INFO | A Genau comment says a re-scan flips the validated line from NO to YES, which it does not do. | nothing | todo |
| `` **Pointer panel.** `ResetDiagnosticsAsync` `` | INFO | The Reset done message in the Pointer panel is erased at once by the refresh that follows it. | nothing | todo |
| `**A comment contradicts the code**` | INFO | Unverified lead: the Find Refs sparse-delegate comment names a gate the code does not test. | nothing | todo |
| `` `:429` says the Self-Test `` | INFO | The Self-Test hint claims it confirms the ProcessEvent slot, which the test cannot establish. | nothing | todo |
| `**Game Class Filter:** a disconnect cancels the batch` | INFO | A disconnect during Find Func leaves a cancelled at N of M message over an emptied grid. | nothing | todo |
| `**Detect Stats' ✓ column** sorts on a two-state bool` | INFO | The Detect Stats tick column sorts on two states while its badge shows three. | nothing | todo |
| `**Smaller doc and code mismatches:**` | INFO | Small mismatches: the PropertyScoringTable comment on Max against ChannelMaxIndex, and leads on the proxy analyzer, retention and a non-ASCII DLL folder. | nothing | todo |
| `` `ReadEnumRawValue` picks signedness from width `` | INFO | An enum's raw value takes its sign from its width, not from the underlying property. | nothing | todo |
| `` **Gate gap:** `check_all.py` does not run `` | INFO | No gate checks that the generated winmm forwarder files match their generator. | nothing | todo |
| `**Invoke error texts:**` | INFO | Error -3 is shown as ProcessEvent offset not found when it can also mean the offset is distrusted. | nothing | todo |
| `` **`AddressHelper.TryNormalizeAddress`** (out of band) `` | INFO | A base that starts with a hex letter is taken as a module name and never compared with the game's module. | nothing | todo |
| `supersede an in-flight Task.Run scoring pass` | INFO | Unverified: a scoring pass running at a disconnect can fill the cleared grid again. | nothing | todo |
| `` **Serie off-by-one** at `maxChunks` `` | INFO | The UE5 name lookup accepts one chunk index past the maximum of 8192 (Serie.cpp tests with > instead of >=); almost no effect. | nothing | todo |
| `the test pins substring ORDER, not the ownership gate` | INFO | The test for releasing a shared CE symbol checks only text order, so a script that skips the ownership check would still pass. | nothing | todo |
| `ErrorMessage line, Start Scan` | INFO | The error line, Start Scan and the attach warning can still move the AOBMaker refresh button on the toolbar. | nothing | todo |
| `is confusing, and that is a UI copy fix` | INFO | The Fly card says Ready and Toggle Fly ON to take off over a pawn that is already in flying mode. | nothing | todo |
| `` **`Genau` Step 6.5:** `` | INFO | Field name offset 0x28 can be marked as measured after Step 5 disproved it; no known title reaches this. | no host known | todo |

## 2. Live checks owed

Shipped and tested offline, not yet seen on a running game. Sorted by what they need, so one session can take a group.

| key | severity | what is left | needs | in |
|---|---|---|---|---|
| `[FTEXT-DISPLAYED-2026-12-23]` | MED | Check that a translated text shows as displayed on UE 5.0 to 5.4 and UE4, and that a string-table text does on any version. | a translated UE4 or UE 5.0-5.4 game | todo |
| `[BOOL-NATIVE-SEARCH]` | MED | Freeze a whole-byte bool and a packed bool from Property Search; only the packed one's script may carry a bit mask. | AOBMaker | register |
| `[CEPTR-OBJECTS-2026-11-19]` | MED | A Cheat Engine pointer record made from the tool's object pointer reply must land on the object's field and show its value. | Cheat Engine | register |
| `[RESCAN-SPARSE-TABLE-2026-11-24]` | MED | Confirm the stricter object-list check changes nothing on normal games: same layout and object count on UE 5.4, UE 5.8 and one UE4 title. | DumperTest 5.4, 5.8 and a UE4 game | register |
| `[STARK-DRAIN-OFF-GAME-THREAD]` | MED | See one queued request left for the game thread when a worker thread calls ProcessEvent first; stark_drain_suspend.py can force it. | DumperTest 5.8 Development | todo |
| `[VND9-01]` | MED | Check that a real soft reference to an actor on UE 5.6 or later shows the actor's path, not only its level. | DumperTest 5.8 with a new field | todo |
| `[VND10-A1]` | MED | Phantom Blade Zero's own object layout was only tested on made-up memory; run it on the game once, including map, set and enum fields. | Phantom Blade Zero | register |
| `[CEXML-HANDLE-HOP]` | MED | Locate an object reachable only through a weak pointer or delegate, Copy CE XML, and check the table starts at that object with a warning. | PUKEY GODDESS SHOT TRICK + Cheat Engine | todo |
| `[AC13-STEP4-2026-08-23]` | INFO | No test or screen shows that a pipe request failing while it is sent still counts in the transport time; add an in-process pipe test or show the figure in the UI. | nothing | register |
| `W3-XREF-CAP` | LOW | See a '200+' reference count in Property Search, on a field that more than 200 functions touch. | a Blueprint-heavy game in gameplay | todo |
| `[USMAP-ENUM-SIGNEDNESS]` | LOW | Parse a cooked asset that holds a signed enum with our .usmap, to prove the enum type we now write is right. | a cooked asset with a signed enum | todo |
| `LW-CRUMB-UNDERSCORE` | LOW | Check that Proxy Deploy's drive boxes keep the underscore in a volume label. | a drive with an underscore in its label | todo |
| `the same variable name on a SIBLING Blueprint class` | INFO | A write grant for one Blueprint class's variable must refuse the same variable name on a sibling Blueprint class; seen live on native classes only. | a fixture with two such Blueprint classes | register |
| `[DATATABLE-SUBCLASS-2026-12-23]` | LOW | Open the rows of a CompositeDataTable or MirrorDataTable on a running game. | a game or fixture with such a table | todo |
| `FindGObjectsStaticStruct` | INFO | Of the three scan steps that stop when the DLL shuts down, the search for a static object array has never been seen to log its 'aborted' line. | a game or staged DLL that reaches that fallback | register |
| `Phase 2 Edel — HALF VERIFIED` | LOW | Detect target has never been seen picking the enemy the player is locked on to and loading its attributes. | a lock-on action game (Jedi Fallen Order) | todo |
| `was not run; the rig starts` | INFO | Set up the MCP server in Claude Code with ssh as its command and see that it connects and works; only the test rig started ssh so far. | a second PC or a local ssh server | register |
| `[AB12-SCREEN-2026-08-23]` | LOW | Prove that Inject & Connect still recognises our DLL in a process that has loaded more than 1,024 modules. | a test program that loads over 1,024 modules | register |
| `UE4-USTRUCT-GIVEUP` | LOW | Run a DLL staged to skip FindStructByName on a Shipping UE 4.x build and check the struct offsets and walk sizes. | a UE 4.11-4.24 Shipping build + a staged DLL | todo |
| `Not run live: a proxy-loaded DLL` | LOW | Check that a proxy-loaded DLL and the elevated combinations also refuse remote pipe clients. | any game with a proxy deployed | todo |
| `INV-TOOLTIP-CLIPBOARD` | LOW | See on screen that the INV button is greyed out, and its tooltip says AOBMaker is needed, when AOBMaker is off. | AOBMaker | todo |
| `QUERYPTR-LOG-ABSENT-LABEL` | LOW | Check that the UI log says why a pointer record went to the clipboard: already pushed, refused, or AOBMaker absent. | AOBMaker | todo |
| `[DENKEN-WRITE-SITES]` | LOW | Press "Write site in CE" in the Props dialog and see Cheat Engine's disassembler land on the instruction that writes the field. | AOBMaker | register |
| `[AOBMAKER-A1-A9-LIVE]` | LOW | Press the ASM button on a native function in Live Funcs and see Cheat Engine open at that function. | AOBMaker | register |
| `[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS]` | LOW | The INV button on a container view, and a Locate that ends inside a non-empty container, were never tried on a running game. | AOBMaker + Cheat Engine + DumperTest 5.4 | todo |
| `[LIVEFUNCS-STEP3]` | LOW | Record a frame-time trace while Live Funcs captures call stacks; there must be no once-a-second hitch. | Avowed | register |
| `METHODE-STALE-LOGPATH` | LOW | Read the CE plugin's injection failure dialog and check that it points at the log folder that exists today. | Cheat Engine | todo |
| `[CEXML-PAD-ROWS]` | LOW | Paste a Copy CE Field with live-count padding into Cheat Engine: the row count must match, and a freed map slot must show the next item put there. | Cheat Engine | register |
| `[DUMPER-SECOND-COPY-AUTOSTART]` | LOW | With two DLL copies in one game, a Cheat Engine call to the copy that stepped aside must be passed on to the active one. | Cheat Engine | register |
| `[AOBM-DISSECT-INJECT]` | INFO | Compare the injected structure side by side with Cheat Engine's own CSX import. | Cheat Engine | todo |
| `[W5-OFFSETS-MAILBOX]` | LOW | See getOffsetsVerdict answer dll-not-initialised (-10) on a game whose scan fails. | Cheat Engine | todo |
| `DataGrid behaviour at scale` | LOW | Import about 4,000 coordinates and check scrolling and filtering in the app, and where the CE picker's list starts to stutter. | Cheat Engine | todo |
| `[CE-CLEARALL-3DIALOGS]` | LOW | See in Cheat Engine that Clear all markers raises one dialog, not three, when the mailbox is stuck. | Cheat Engine | todo |
| `[EXECCODEEX-NEGCTL-2026-08-24]` | INFO | Not measured: that Cheat Engine gives up after 5 seconds on a DLL call that has started and then blocks; both ways tried to stage it failed. | Cheat Engine + a slow DumperTest function | register |
| `[SEETHRU-HANDOFF-LEFTOVER]` | LOW | Check on a game that actors hidden by See-through reappear after a second dumper copy takes over from the first. | Cheat Engine + DumperTest 5.4 | todo |
| `[VND9-02]` | LOW | Check that CE's Structure Dissect shows a UE 5.5+ Utf8 or Ansi string field as a pointer row. | Cheat Engine + DumperTest 5.8 with a new field | todo |
| `Step 6 — DQ III HD-2D (A1 falsification probe)` | INFO | Optional: log which soft-pointer layout DQ III HD-2D reports, since its engine badge and its real layout may disagree. | DQ III HD-2D | register |
| `[LEAD-USMAP-UDS-SHADOW]` | LOW | Export a .usmap and check that no AnimBlueprintGeneratedConstantData struct names itself as its own parent. | DumperTest 5.1 | todo |
| `Other holds' releases under a stall` | LOW | Only the debug camera was released while the game thread was frozen; try the other gameplay holds the same way when their client exits. | DumperTest 5.4 | register |
| `that the occluders stay hidden` | INFO | With something between camera and pawn, an AI session turning See-through off must leave it hidden while the UI still holds See-through. | DumperTest 5.4 | register |
| `[SOLIDE-NATIVE-BOOL]` | LOW | Force a Blueprint bool from the UI, force a packed actor bit, and run God Mode on a Blueprint bool. | DumperTest 5.4 | todo |
| `[A3-PTR-NAV-REPAINT]` | LOW | See a pointer that gains a target after a refresh show its arrow button. | DumperTest 5.4 | todo |
| `[W2-MS-PROMISE]` | LOW | See the refusal message of the world time lever on a real game. | DumperTest 5.4 | todo |
| `[A2-CABI-TELEPORT-PARENTREL]` | LOW | Check that GetLastEx reports the parent-relative flag of the last slot after a jump. | DumperTest 5.4 | todo |
| `Give the 10 UI-side fixes register rows` | LOW | Ten UI fixes of audit 3 (H1 first, a truncated snapshot kept as usable) have unit tests but no register row and no live run. | DumperTest 5.4 | todo |
| `25 register rows` | LOW | About 25 audit 4 fixes rest on unit tests or code reading alone; write their register rows and run them. | DumperTest 5.4 | todo |
| `two deliberate hostile cases` | INFO | Round-trip a group named 1-2 and a label starting with = through Excel; only if a real library is ever corrupted. | DumperTest 5.4 | todo |
| `the teleport itself, from the APP` | LOW | Save a position, walk away, teleport back from the app, then check that another map is refused unless Force is used. | DumperTest 5.4 | todo |
| `VERIFY — experimental gating` | LOW | The coordinate card must hide and show with the experimental switch, leave the quick-jump menu, and drop a pending import. | DumperTest 5.4 | todo |
| `live-exercised (verify opportunistically)` | LOW | Set the whole-world time dilation on a running game; only the player's own lever was ever seen working. | DumperTest 5.4 | todo |
| `[UBEL-ASCII-FIRSTCHAR]` | LOW | Check on a game that a property or struct whose name starts with a Chinese or Japanese character is listed. | DumperTest 5.4 with a new CJK-named property | todo |
| `INT8-PREVIEW` | LOW | Check that a negative Int8 inside a struct preview shows as negative; no fixture struct has an Int8 member yet. | DumperTest 5.4 with a new struct member | todo |
| `[TRACE-UI-READ-SPEED]` | LOW | Time the load of a 512 MB call trace in the UI; it took about 38 s before the pipe reader's buffer was enlarged. | DumperTest 5.8 | todo |
| `LIVEFUNCS-TIMELINE` | LOW | Load a large call trace while little memory is free and check that the UI collects memory more often and does not fail. | DumperTest 5.8 | todo |
| `[VND9-04]` | LOW | Check a UE 5.5+ Utf8 or Ansi string in an optional, in a struct array and in a value search. | DumperTest 5.8 with new fields | todo |
| `[VND9-05]` | LOW | Dump All with game-only on must leave out the engine's /Script/CascadeRuntime package on a UE 5.9 game. | DumperTest 5.9 | register |
| `[LIVE-3646]` | LOW | Exercise stack-frame naming and the Cheat Engine mailbox invoke on a UE 4.15 game. | Extinction | todo |
| `Snapshot capture too slow on huge games` | LOW | Time a snapshot capture on the original 433,000-object case after the parallel capture, larger chunk and noise-skip changes. | FINAL FANTASY VII REBIRTH | todo |
| `[PEHOOK-2026-08-17]` | LOW | The table of ProcessEvent slots has no live witness for UE 5.2 and for its 4.11-4.14, 4.16, 4.21-4.22 and 4.26 rows; note the slot when such a game runs. | games on UE 5.2, 4.11-4.14, 4.16, 4.21, 4.22, 4.26 | register |
| `Property freeze (Route B)` | - | Run a property freeze while enemies die, respawn and the level changes: watch frame rate, re-scan timing and that no stale object is written. | Geri (UE 4.27) or a game with respawns; Cheat Engine | register |
| `[VER-410-GATE]` | LOW | Run the two version marker programs, check that a UE 4.11 game still scans, and re-run tier1_host_survey over both Steam libraries. | NEKOPALIVE | todo |
| `[UE-OVERRIDE-411]` | LOW | Check the -13 reply past 1 KB of parameters and which version overrides a UE 4.x title accepts or refuses. | NEKOPALIVE | todo |
| `A second, FREE readout this run did NOT take` | INFO | Read a void function's ret_offset on a UE 4.11-4.17 title; it should be 65535. | NEKOPALIVE | todo |
| `[UE-OVERRIDE-HINT-AUTO]` | LOW | Check the Auto version choice on a UE4 title, the pending note when nothing is detected, and the fallback climbing back. | NEKOPALIVE or Extinction, and Elliot | todo |
| `[CT-UE4-MULTICAST-SPELLING]` | LOW | See a multicast delegate parameter decoded in Call Trace on UE 4.18-4.22. | OCTOPATH or DQ XI S | todo |
| `[FINDINST-FNAME-NUMBER]` | LOW | Check that Instance Finder shows BCS_PlayerProgressSubsystem with its number, and that find_object accepts that full name. | PUKEY GODDESS SHOT TRICK | todo |
| `Between first-scan live-verify` | LOW | Run a group scan whose first round uses Between on a slot, on a running game. | SEED BATTLE DESTINY REMASTERED | todo |
| `in-game verify of the Deep path` | LOW | Run the Deep group scan live on a nested numeric array and on a scalar map. | SEED BATTLE DESTINY REMASTERED | todo |
| `multi-level 🌍 drill` | LOW | Locate in GWorld on a deep Tunes[N] hit must land on the value itself, not on a parent struct. | SEED BATTLE DESTINY REMASTERED | todo |
| `Star Wars Jedi: Survivor` | LOW | Global pointer discovery was never tried on this UE 4.26 title. | Star Wars Jedi: Survivor | todo |
| `Tower of Mask remains untested` | LOW | The rewritten path was confirmed on one of its two named hosts; Tower of Mask was never run. | Tower of Mask | todo |
| `[UE4-USTRUCT-GIVEUP-STATS]` | LOW | Run a DLL staged to skip FindStructByName on a Development UE 4.x build and check that struct walks keep the right offsets. | UE423_Flying Development + a staged DLL | todo |
| `[CEXPORT-ENUMNAMES-NOTE]` | LOW | The export note that enum dropdowns are missing was never seen on a game, because no host fails to find the enum names. | no host known | todo |
| `[DEBUGCAM-FORCEON-CDO]` | INFO | The refusal to force the Debug Camera on with no live CheatManager was never seen on a UE4 game. | no host known | todo |
| `AOB-SKIP-OWN-DLL` | LOW | See the scan skip our own proxy DLL on a game whose pattern scan has to fall back to the other modules. | no host known | todo |
| `UE4-ASSETPTR-EXPORTS` | LOW | Check the exports of a map or set of TAssetPtr (UE 4.17 and older), and the label of a loaded array element. | no host known | todo |
| `[PIPE-PER-PROCESS-2026-11-06]` | LOW | The number of worker threads a memory walk uses was only seen on one 16-core PC; look at it on a hybrid-core or non-hyperthreaded CPU. | no host known | register |
| `An array published at ObjObjects` | LOW | The same Cheat Engine pointer check on a game whose scan log says objects_offset 0, the other place the object array can start. | no host known | register |
| `[SCAN-LINKER-LOG-2026-11-19]` | INFO | When a game runs under Proton on Linux, the scan log must name the Wine version. | no host known | register |
| `[UE4-WIDE-FNAME-CLEANCHECK]` | LOW | Check that find_by_address on a sub-object whose class name is a wide string finds its owner backward. | no host known | todo |
| `[LIVEFUNCS-STEP2]` | LOW | Weigh the default snapshot budgets (10,000 copies a second in total) again on a game busier than Avowed. | no host known | register |
| `MOVE-TIME-WRITEFAIL-LEAVES-ACTIVE` | INFO | See the write-failure (-10) branch of a held movement or time override on a real game. | no host known | todo |
| `[VND583-11]` | INFO | Check the shifted property family offsets on a case-preserving game. | no host known | todo |
| `TPREL-ZEROPOSE` | LOW | A relative teleport whose landing cannot be read back must say the position is unknown and keep the old coordinates, not show 0,0,0. | no host known | register |
| `AC17` | LOW | Leftover-proxy cleanup on a drive mounted inside a folder must use that drive's own Recycle Bin rules, and refuse if it is removable. | no host known | register |
| `[W5-CEXML-FSTRING]` | LOW | Check a string map key inside a flattened record, and the code page of a UE 5.5+ FUtf8String record. | no host known | todo |
| `[A4-USMAP-CONTAINER-ENUM]` | LOW | See a named enum inside an optional and as a map value in a real USMAP export. | no host known | todo |
| `[W4-HEXSORT]` | LOW | Six other address columns were never seen with addresses of different length, so their numeric sort is unproven live. | no host known | todo |
| `[GENAURIP-RECOVERY-2026-08-22]` | LOW | Check that the stricter instruction decode still finds the right object table (GObjects) when only the fallback scan can find it; GNames and GWorld are proven. | no host known | register |
| `UE5.7+ packed FUObjectItem` | LOW | Packed object items are parsed but never met on a real game; verify and calibrate when one appears. | no host known | todo |

## 3. Ideas

Wanted, not built.

| key | severity | what is left | needs | in |
|---|---|---|---|---|
| `[COMMENT-NO-HISTORY-2026-11-18]` | LOW | Comments in .csproj, CMake and .md files beside the code were never swept for history; no gate covers them. | nothing | todo |
| `[MAINWINDOW-INVOKE-LIMIT1-CDO]` | LOW | Invoking by short class name can hit the wrong one of two classes with the same name; a class_path key on invoke_function would close it. | nothing | todo |
| `[COMMENT-INTEGRITY-2026-09-26]` | LOW | A per-module pass that checks comments against the code, and version tags on the 79 engine and CE line references. | nothing | todo |
| `hand-maintained list of 8` | LOW | The CE Lua hygiene test feeds a hand-kept list of script generators, so Freeze, Invoke, Baked and others are not checked by it. | nothing | todo |
| `[CLASSCACHE-FRONTED-2026-09-09]` | LOW | The bounded class cache sits behind an unbounded one, and no command forces a class layout to be read again. | nothing | todo |
| `container prev-value refine (stable key)` | LOW | Changed / Unchanged on container items follows a raw address that can go stale; build a stable key only if someone asks. | nothing | todo |
| `Find Refs v4` | LOW | Find References misses weak and soft pointers held in a map or a set. | nothing | todo |
| `FieldPathProperty drill-down + Find Refs` | LOW | A single FieldPath field cannot be drilled into or found by Find References; array elements already show. | nothing | todo |
| `CE Lua AA Script activation hang` | LOW | Make a script that never reaches the mailbox show itself, for example by checking the injected helper again on connect. | Cheat Engine | todo |
| `Camera/POV doesn't follow on hard-cooked games` | LOW | After a teleport on HD-2D titles the camera stays behind; no universal fix is known and a failed nudge can make it worse. | OCTOPATH TRAVELER | todo |
| `two minor caveats remain` | LOW | On Titan Quest II cursor teleport cannot read the cursor, and the mesh snaps over only on the next move; both deferred. | Titan Quest II | todo |
| `Edel.cpp had one round` | INFO | Hunt for more untested behaviour in Edel.cpp (target detection); it had one review round where Wirbel.cpp needed six. | nothing | todo |
| `` Later, add a `code` to `MakeError` `` | INFO | Give the DLL error replies that the UI branches on a code field, so the UI no longer matches English text. | nothing | todo |
| `re-point the corpus manifest at the D: archive` | INFO | The Palworld row of the corpus manifest still names the patched Steam copy instead of the archived binary. | nothing | todo |
| `helper-delegating commands` | INFO | Four commands whose reply is built by a helper, get_pointers the largest, were never compared key by key with what the UI reads. | nothing | todo |
| `request-param parity` | INFO | Build the two gates: every command and every request key the UI sends is read by the DLL; the rig needs its reader pattern widened first. | nothing | todo |
| `only 4.26` | INFO | UE 4.26 is the one version without a symbolised monolithic sample for sparse delegates; redundancy, not a gap. | no host known | todo |
| `[PDB-ORACLE-IDEAS-2026-12-24]` | - | Use the Everspace 2 PDB to check reflection offline, native analysis and Guess? types, and add a string-table text to DumperTest58. | nothing | todo |
| `[CEXML-SCALAR-DELEGATE]` | - | A CE table export leaves out single-cast delegate fields; only multicast delegates appear. | nothing | todo |
| `[W4-BOOKMARK-DT]` | - | After a game restart, a bookmark on a DataTable row says the table is gone instead of finding it again. | nothing | todo |
| `CSX array-of-struct elements are not re-walked` | - | In a CSX export, structs and maps nested inside a struct array's elements stay shallow; CE XML already opens them. | nothing | todo |
| `Snapshot capture of one chosen class's instances` | - | Let a snapshot capture only one chosen class, for games too large to capture whole, and show a clearer percent captured. | nothing | todo |
| `[PIPE-CLIENT-SCRIPT-NAME]` | - | Let a pipe client send its own name, so test scripts stop all appearing as python.exe in the client list. | nothing | todo |
| `Exports the UI makes (CE XML, CT, CSX, SDK)` | - | Let the MCP server produce the exports the UI makes (CE XML, CT, CSX, SDK). | nothing | todo |
| `Phase 2 — Font coverage probe` | - | A diagnostic that says whether a game's font covers a given set of characters. | nothing | todo |
| `Sweep the 4,648-line hard core` | - | Read the production files that no audit after July has covered; derive the current list again first, since many have changed. | nothing | todo |
| `50 outcome-shaped pipe fields` | - | Check that the outcome fields of pipe replies and the log lines with a count report the effect, not the attempt. | nothing | todo |
| `Tier 3 (single-use knobs) remains deferred` | - | Name the remaining single-use numeric knobs in the DLL (startup delays, poll intervals, caps); deferred. | nothing | todo |
| `deeper capture-memory fix` | - | Parse snapshot capture chunks with a streaming JSON reader if memory proves too high on very large games. | nothing | todo |
| `rounding-mode` | - | Class Pivot has no rounding mode; it only matters if Pivot ever matches numeric values. | nothing | todo |
| `Other single-field / wrapper structs` | - | Offer to flatten other one- or two-field wrapper structs in exports, as GAS attributes already are; needs a careful rule. | nothing | todo |
| `GLOBAL → per-game (peHash)` | - | Keep the snapshot capture options per game instead of one global default. | nothing | todo |
| `resume where I left off` | - | An opt-in that restores the selected tab and the open or collapsed panels at start. | nothing | todo |
| `Reset options to defaults` | - | A button that puts every saved UI option back to its default. | nothing | todo |
| `also skip system-component CONTAINER elements` | - | Skip system components drops map and set items but still drills engine assets held in an object array. | nothing | todo |
| `import bookmarks from a previous build` | - | After a game patch, let the user pick the older bookmark file and resolve it against the new build. | nothing | todo |
| `orphaned per-game bookmark files accumulate` | - | A manual clear of bookmarks for all games; an automatic age sweep was rejected. | nothing | todo |
| `still hardcoded 20000ms` | - | Let the user set the search time limit of Locate in GWorld and Locate in GameEngine; it is fixed at 20 seconds in the DLL. | nothing | todo |
| `co-varying tuples` | - | Three snapshot group match extras: co-varying tuples in Class Pivot, each nested array as its own block, exact matching above 2^53. | nothing | todo |
| `Gamepad / mouse-extra-button hotkeys` | - | Teleport hotkeys accept the keyboard only; gamepad and extra mouse buttons wait for a request. | nothing | todo |
| `C2 — find-by-value locator + pivot handoff` | - | Find which class and field of a saved snapshot holds a known value, without a live scan, and hand it to Class Pivot; the live Value Search handoff already exists. | nothing | todo |
| `CE .CT freeze-export from a diff/SPC/pivot hit` | - | Export a CE freeze table straight from a snapshot diff, SPC or pivot hit; today only the address can be copied. | nothing | todo |
| `Heavier C3 scorer` | - | A stronger key scorer for Class Pivot: stability, compound keys and a ranked class shortlist. | nothing | todo |
| `deny granularity` | - | Let the snapshot noise list deny one property of a class instead of the whole class. | nothing | todo |
| `-style gzip blob storage` | - | Compress snapshot blobs, only if the database size becomes a problem. | nothing | todo |
| `CFG-precise attribution` | - | A real Blueprint bytecode decoder for exact event attribution and wrapped writes, only when a wrong attribution is met. | nothing | todo |
| `Path 2 follow-ups` | - | Native cross-reference still lacks property to function lookup, indexed accesses, vtable calls and switch tables. | nothing | todo |
| `ObjectProperty return resolution` | - | Show an invoke's returned object as name and class, and expand structs nested inside a returned struct. | nothing | todo |
| `FTransform Translation offset` | - | Value Search finds no vector inside an FTransform; the translation offset has to be chosen per engine version. | nothing | todo |
| `LiveWalker batch generator` | - | Export several mixed Live Walker rows as one CE table; needs its own UX design first. | nothing | todo |
| `FunctionCategory.Timing` | - | A Timing category for functions, plus invoke wrappers for the engine's own global time dilation and game time. | nothing | todo |
| `GAS effect cooldowns` | - | Read active GAS effects and their remaining time; deferred until a GAS title needs it. | nothing | todo |
| `timer enumeration (DEFER` | - | List the engine's live timers; research-grade native work, deferred. | nothing | todo |
| `Class Family Browser` | - | A tab that groups game classes by role as a starting point in a new game; needs its own planning round. | nothing | todo |
| `similar BP-added properties` | - | Show game-specific properties similar to the selected one; deferred until a user reports the gap. | nothing | todo |
| `keywords.json` | - | Let users change the scoring keywords from a file; only if someone asks. | nothing | todo |
| `Invoke history / favorites panel` | - | Record each invoke with its arguments and result, and fire one again with a click. | nothing | todo |
| `Dry-run-first invoke` | - | Try a never-called function with zero parameters before the real ones. | nothing | todo |
| `CE table builder` | - | Bundle chosen pointers and scripts from several panels into one grouped CE table. | nothing | todo |
| `Global hotkey binding` | - | Bind a global hotkey to a shortlisted function call. | nothing | todo |
| `walk_functions_batch` | - | Dump All still asks for functions one class at a time; a batch command would save round trips. Build it only if profiling shows it matters. | nothing | register |
| `"UE FName to String" CE custom type` | - | A Cheat Engine custom type that shows an FName as live text instead of a number. | Cheat Engine | todo |
| `View Snap Hotkey` | - | A CE hotkey that moves a float property to its next step, for example a view angle or a speed. | Cheat Engine | todo |
| `Auto-tick every` | - | An option that makes a baked invoke script repeat its call on a timer; planned after the snap hotkey. | Cheat Engine | todo |
| `FString / FText / TArray input in baked AA Script` | - | Baked invoke scripts still cannot pass an FText or an array as input; FString works. | Cheat Engine | todo |
| `[MCP-PLAYER2-2026-11-15]` | - | Let an AI drive a second player through the MCP server; next is a proof of concept without code. | DumperTest 5.4 | todo |
| `reflected-UFunction survival` | - | Measure which reflected UFunctions are hollowed out in Shipping by comparing the Shipping and Development builds of one project. | DumperTest 5.4 | todo |
| `[I18N-READINESS-2026-11-04]` | - | Before the UI can be translated, separate option labels from the values they stand for (P2), then retire the copied English fallbacks. | maintainer's decision | todo |
| `[MODLOADER-2026-11-30]` | - | Optional add-on DLL, loaded by our proxy, that loads the user's own .asi mods; feasible, not started, no mod is shipped. | maintainer's decision | todo |
| `More-genre dump coverage` | - | Dump three to five games each of the missing genres and re-run the keyword analysis. | MMO, fighting, horror, RTS, sports titles | todo |
| `Phase 1 — Locale switcher` | - | A card that lists the game's cultures and switches to one the game's own menu does not offer. | Satisfactory | todo |
| `bCastHiddenShadow=true` | - | Also turn off hidden-shadow casting on objects See-through hides; only if a real game shows the shadow staying. | no host known | todo |

## 4. Left open by a decision

⛔ Do not raise these again without new evidence; the reason is at the key.

| key | severity | what is left | needs | in |
|---|---|---|---|---|
| `[AOBM-CEXML-PUSH]` | MED | Push CE XML records to Cheat Engine through AOBMaker; unblocked, but on hold by the maintainer. | maintainer's decision | todo |
| `flavour does not teleport on the tested title` | MED | The coordinate script without the DLL can move nothing and say nothing; document the limit, or read the position back and report it. | maintainer's decision | todo |
| `[MSVC-GUARD-2026-11-19]` | LOW | build.ps1 still reuses an inherited developer prompt that belongs to a different Visual Studio install. | nothing | todo |
| `[LAND-HANDOFF-GAPS-2026-12-22]` | LOW | With three dumper copies, the middle one does not pick up the oldest one's mailbox when the newest is unticked; starting it again does. | nothing | todo |
| `` `RescoreAsync` check-then-act lead `` | LOW | A theoretical race when two re-scorings of the Interesting lists overlap stays as it is; the UI thread runs them one by one. | nothing | todo |
| `` `AppendRawHoleLeaves` keeps `Find` `` | LOW | A group scan over raw memory gaps keeps its first-match pre-filter on purpose, to hold noise down. | nothing | todo |
| `[P1-SEETHRU-NOPRODUCER]` | LOW | See-through warns only once when a hit cannot be matched to an actor; kept that way. | nothing | todo |
| `[A2-UFUNC-TAIL-4X]` | LOW | The invoke buffer does not also take the largest parameter end as a safety margin; optional, since the size it reads is now right. | nothing | todo |
| `the invokeUFunction duplicate guard` | LOW | invokeUFunction in the CE helper keeps its own copy of the busy check instead of the shared one. | nothing | todo |
| `[AOBM-GWORLD-GENAOB]` | LOW | Decided 2026-10-27: the GWorld hand-over without an adjusted signature will not be built, because no game here needs it. | nothing | todo |
| `the CPN +8 dispute` | LOW | Whether case-preserving builds of UE 4.11 to 4.17 shift property fields by 8 bytes is unsettled; the code assumes they do. | a case-preserving UE 4.11-4.17 build | todo |
| `[B21-CSV-QUOTE-HOLES]` | LOW | The Lua coordinate import still accepts a missing comma, so one stray-quote shape cannot be told apart and imports a cut label. | maintainer's decision | todo |
| `[CADENCEBAND-2026-08-22]` | LOW | Below 25 FPS, Live Funcs labels per-frame functions as a periodic timer, because the band is a fixed 40 ms; maybe not worth fixing. | maintainer's decision | todo |
| `VND10-A3` | LOW | Six caches keyed by address have no check that the address still holds the same object; fixing them reopens audit #5 A10. | maintainer's decision | todo |
| `[CE-WEAKPTR-SYMBOL-LUA]` | LOW | Parked: a CE Lua block that resolves a weak pointer by itself, so a table through one survives a game restart. | maintainer's decision | todo |
| `[A10-SCOPE-2026-08-24]` | LOW | Audit #5 A10 (class layout and name caches keyed by a reusable address), AA39 (first-pass GWorld check) and AB23 (a string per scan leaf) stay, with reasons. | maintainer's decision | todo |
| `[FILTER-RESTORE-LOADED-PRIORITY]` | LOW | While you type in a filter box the list can briefly lose its selection; left alone because a fix moves measured scroll timing. | maintainer's decision | todo |
| `Detect Player Stats has no cancel` | LOW | Detect Player Stats cannot be cancelled once started (July audit L18). | maintainer's decision | todo |
| `[AOBM-CT-PUSH]` | LOW | Push a whole cheat table to Cheat Engine through AOBMaker; unblocked, but on hold by the maintainer. | maintainer's decision | todo |
| `display nothing by default` | LOW | The CE rows Get camera POV and Get current coords show no numbers unless debug is on; choose print, a message box or a record. | maintainer's decision | todo |
| `the default (Manual) mode with and without the documented` | LOW | How Claude Code prompts for the MCP write tools in Manual mode, with and without the allow rule, was put off; it needs the maintainer's own settings changed. | maintainer's decision | register |
| `[SCANIDENTITY-2026-08-19]` | LOW | A value scan's next scan re-reads addresses without checking that the same kind of object still lives there. | maintainer's decision + a game that churns objects | todo |
| `three-call GUObjectArray AOB` | LOW | An upstream GObjects pattern for Phantom Blade Zero is not added, because it changes which pattern wins on stock games. | Phantom Blade Zero | todo |
| `where Call Trace cannot run yet` | INFO | Call Trace cannot run in an Unreal editor process, because the ProcessEvent slot table does not cover editor builds; the register says not to extend it. | nothing | todo |
| `[GRIMOIRE-507-GUARD]` | INFO | The step that raises a detected version to UE 5.7 has no 'is UE5' check; whether any UE4 build could trip it is unanswered. | maintainer's decision | todo |
| `[CEFORM-LABEL-CLIP]` | INFO | Long parameter labels are cut off in the Cheat Engine invoke form; lowest priority. | maintainer's decision | todo |
| `` `peHash` with `TimeDateStamp` 0 `` | INFO | Games linked without a timestamp are told apart by image size only; fixing it would invalidate every saved per-game record. | maintainer's decision | todo |
| `detecting afresh in-process` | INFO | Choosing Auto for the UE version with no detection on record waits for the next game start instead of detecting at once; the maintainer chose this. | maintainer's decision | todo |
| `[W2-BETWEEN-PREVIEW]` | INFO | Decide whether SPC should accept (5) as a number. | maintainer's decision | todo |
| `[METHODE-MANUALMAP-EXCEPTION-CLAIM]` | INFO | Decide on what remains of the claim about exceptions under manual mapping. | maintainer's decision | todo |
| `Optional stronger form` | INFO | Whether to split the clipboard call into a checked one for scripts and a named fire-and-forget one for convenience copies. | maintainer's decision | todo |
| `D2's deliberate residual` | INFO | A scan worker that crashes is shown as DEADLINE HIT, which is the wrong cause; a second wire field was declined. | maintainer's decision | todo |
| `whether a cancelled reply should flip` | INFO | Whether a cancelled pipe reply should report failure; today it reports success and only marks itself truncated. | maintainer's decision | todo |
| `Decide whether 5 s is the right freeze ceiling` | INFO | A DLL call from CE Lua can freeze CE's window for up to 5 seconds; nothing measured says the value is right or wrong. | maintainer's decision | todo |
| `KNOWN RESIDUE, bounded and deliberate` | INFO | A number box emptied and left without retyping stays blank until the panel redraws, though the value in force is right; accepted for now. | maintainer's decision | register |
| `gate #17` | - | A gate that forces every result of an effect call to be used was designed, then refuted; do not build it. | nothing | todo |
| `[RESCAN-INIT-THIRD-RECOVERY]` | - | Running the slow GObjects data search automatically at start when no objects are found is put off until a game needs it. | maintainer's decision | todo |
| `the 4.15 / 4.18 fixtures` | - | No own test fixtures for UE 4.15 and 4.18 will be built. | maintainer's decision | todo |
| `LIVEFUNCS-STEP3 B1/E1/P1/O1` | - | Deferred call stack extras: a raw stack view, stack export, preloading unwind data, and measuring our own frames. | maintainer's decision | todo |
| `rust-rewrite-eval.md` | - | No part of the DLL will be rewritten in Rust; judged not worth it. | maintainer's decision | todo |
| `Not in CI yet` | - | Decide whether the AddressSanitizer test build becomes a parallel CI job. | maintainer's decision | todo |
| `M2-M5 (permission-mode switches)` | - | Three groups of MCP permission checks (M2-M5, M7, and M9's idle lifetime) stay unmeasured; the maintainer said not for now. | maintainer's decision | todo |
| `**Phase 3 (optional)**` | - | Decide after real use whether the UI gets an AI sessions card. | maintainer's decision | todo |
| `[VND584-05]` | - | Decide whether to install LLVM and build a clang DumperTest for the clang layout. | maintainer's decision | todo |
| `Not backfilled, by choice` | - | Old snapshots keep no enum number, so numeric queries miss those rows; recapturing is the accepted answer. | maintainer's decision | todo |
| `[VM-INLINE-STRINGS]` | - | Inline view model strings stay as they are unless UI translation starts. | maintainer's decision | todo |
| `Neither is on the critical path for anything` | - | No self-built UE 5.5 oracle exists; it is to be packaged only when a reason appears. | maintainer's decision | todo |

## 5. Waiting

Nothing to do until something outside happens or a thing seen once comes back.

| key | severity | what is left | needs | in |
|---|---|---|---|---|
| `[LEAD-PUBLISH-FAILED-BUT-BUILT]` | LOW | One build.ps1 publish run said FAILED although it had produced the binaries; probably a file lock, never seen again. | nothing | todo |
| `CE responsiveness under heavy scans` | LOW | If a heavy scan ever starves CE, use yield points or a smaller worker cap, never a lower thread priority. | nothing | todo |
| `[CEFORM-LUAENGINE-VANISH]` | LOW | After FIRE in the CE parameter form the Lua Engine window can lose its place and the next keys reach CE's address list; seen twice, cause unknown. | Cheat Engine + DumperTest 5.4 | todo |
| `[W4-DEEPWALK-750MS]` | LOW | Compare a snapshot of very large containers taken on an idle PC with one taken under load: the 750 ms limit per object may cut one short. | DumperTest 5.4 | todo |
| `GroupMatch_MissingValue_ShowsErrorNoCandidates` | LOW | This snapshot test failed once in a full run and not in 21 later runs; close the row, or capture the cause if it fails again. | maintainer's decision | register |
| `[VND584-03-FLOOR-HIGH-HEAP]` | LOW | A game whose object table lists chunk counts first and whose heap sits above 16 TB must be read with its own layout; only a unit test shows it so far. | Mistfall Hunter | register |
| `[RESCAN-SPARSE-TABLE-2026-11-24]` | LOW | Two sparse object array shapes can still be read with a wrong layout: a nameless first pass, and stray heap pointers that resolve names. | no host known | todo |
| `PIVOT-ARRAY-LOADID` | LOW | A race of milliseconds in Class Pivot's array source is fixed but proven only by a unit test; it could not be staged live. | no host known | todo |
| `W4-STRIDE-TENTATIVE` | LOW | If a game turns up whose object item size is only a guess, check that the orange 'stride is a guess' badge names its count. | no host known | todo |
| `UE 6.0 readiness` | LOW | Add the 6.0 version string and any new patterns once a real UE 6 binary exists; watch for remote object handles. | no host known | todo |
| `[RESCAN-DECOY-REINIT]` | LOW | Extra Scan replacing an object list that reads no objects was only staged; confirm it on a real game that ends up in that state. | no host known | register |
| `A title that logs the refusal` | LOW | When a user's log shows an object-list reading refused because it names nothing, check that the reading taken instead was the right one. | no host known | register |
| `not producible on a stock 5.4 host` | LOW | On a game where a bool's bit mask cannot be read, Freeze from a search row must refuse and not write the whole byte. | no host known | register |
| `[VND583-15]` | INFO | FWeakObjectPtr grows if a UE release turns on remote object handles; re-check at each new engine version. | nothing | todo |
| `logged no probe at all` | INFO | One AOBMaker refresh click logged no probe; look into it if it happens again. | nothing | todo |
| `one witness is not enough` | INFO | Selecting a class row in Class Pivot once needed a double-click before Run Pivot became enabled; seen once, never reproduced. | nothing | todo |
| `the fixture died twice while I` | INFO | The DumperTest fixture exited twice while windows were being switched, and the cause was never found; note it if it happens again. | nothing | register |
| `[AOBM-FIND-ACCESS]` | INFO | Find what accesses an address from the UI waits for the rest of AOBMaker request R9. | AOBMaker | todo |
| `[AOBM-RECORD-HOTKEYS]` | INFO | Hotkeys on pushed records wait for AOBMaker to accept request R10. | AOBMaker | todo |
| `decoy recovery was not exercised live` | INFO | Avowed sometimes gives a false object list; confirm the recovery on a launch where that happens, since the checked launch found the real one. | Avowed | register |
| `[STRUCTPROBE-ANY-NAME]` | INFO | Five DQ XI S Blueprint object properties show no class; not investigated. | DQ XI S | todo |
| `one decoy of eight read` | INFO | One decoy actor once held the forced value and it was never reproduced; watch for it in later Solide runs. | DumperTest 5.4 | todo |
| `[LUSHFOIL-VERSION-PROXY-IGNORED]` | INFO | Lushfoil no longer loads our version.dll proxy; find which module loads VERSION.dll first and whether dxgi or winmm still works there. | Lushfoil Photography Sim | todo |
| `The PC bug-checked at about 13:02:40` | INFO | Read the 2026-10-28 minidump elevated to name the failing driver, if the crash comes back. | maintainer's decision | todo |
| `why version.dll loses` | INFO | OCTOPATH TRAVELER ignores our version.dll proxy but loads the winmm.dll one, and the cause is unknown; use winmm there. | OCTOPATH TRAVELER | register |
| `struct offset itself is misprobed` | INFO | A build whose struct offset is misprobed now gets no map layout at all instead of a wrong one; no title has shown it. | no host known | todo |
| `The DLL arms need a faulted read or an implausible Num` | INFO | The delegate reader's texts for an unreadable or implausible binding count rest on unit tests; no running game has shown them. | no host known | todo |
| `is hardcoded, so a second fork needs a code change` | INFO | The obfuscated name gap is fixed at 2; generalise it only when a second fork with another shape appears. | no host known | todo |
| `table additions` | INFO | Add a publisher to the version bias table only after three misdetected titles with a clear pattern. | no host known | todo |
| `[L3-AD10-2026-08-20]` | INFO | Watch scan logs for "replaying its published AOB triple does not reproduce it"; on such a game the Cheat Engine export must offer no AOB. | no host known | register |
| `[G11-TIERS-2026-08-22]` | INFO | The engine version detector's last two fallbacks (Tier 2 and Tier 3) have never run on a real game; record it if a scan log ever shows one. | no host known | register |
