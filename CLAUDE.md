# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

> For detailed specs, implementation history, and debugging notes, see the **[docs/](docs/)** directory.

-----

## Build & Deploy
- Before testing a change, confirm the binary under test was rebuilt from it (its timestamp or SHA): a failed build leaves the old DLL or `dist\` in place, and a stale binary passes silently.
- **Hand over an AOT-TRIMMED build, not the plain one.** `build.ps1` with no `-Mode` produces a
  self-contained **non-trimmed** exe (~107 MB); `-Mode Publish` produces the Native-AOT **trimmed**
  binary that ships (~64 MB; each build's exact size is in its dev-log entry). They are not the same program: reflection-shaped code — JSON without a
  source-generated context, MVVM bindings, `ComboBox.SelectedItem` bound to a boxed value, the
  reflection-based DataGrid column sort — compiles and runs fine untrimmed and fails **only** after
  trimming. **Every AOT bug in this repo's history was found by the maintainer re-compiling with AOT
  after being handed a non-trimmed build**, which costs a round trip every time.
  Use plain `build.ps1` / `-Target DLL` / `-Target Test` for fast iteration, then run
  `-Mode Publish` **before saying a UI change is ready to test**. It enters the VS DevShell itself
  (Native AOT links with MSVC's `link.exe`; without it ILCompiler dies with `exited with code 9009`,
  which reads like a broken toolchain rather than a missing environment).
  ⚠⚠ **ANY run that reaches the publish step overwrites `dist\UE5DumpUI.exe` with the
  non-trimmed exe** — `-Target UI`, `-Target Test` and a plain `build.ps1` alike; only
  `-Mode Publish` leaves an AOT-trimmed `dist\` (~64 MB against ~107 MB non-trimmed). The
  safest-looking command is the cheapest way to destroy the shippable binary.
  **After ANY build that touches the UI, re-run `-Mode Publish` and check the size/SHA before
  handing `dist\` over.** Let it bump the build number: the build number is the release number.

-----

## Code Changes
- When asked to refactor or rename modules/files, make actual code changes (move files, update imports, rename classes) — not just documentation updates. Confirm structural changes before proceeding to docs.
- ⚠ **A patch script is a FILE, never a heredoc.** Write it with the file-writing tool and run it. A
  shell heredoc collapses backslash escapes before Python sees them, so the script writes the character
  the escape names: a `\v` in a path sat in a test as a vertical tab from 2026-07-30 to 2026-10-01 with
  every test green. In the script: turn CRLF into LF before matching and put it back after, and assert
  each anchor matches exactly once. `check_text_integrity` catches a stray control byte; nothing catches
  a patch that matched nothing.
- ⛔ **No new PowerShell: every helper is Python** (`build.ps1` is the one exception). Bitdefender
  quarantined six files when a new `.ps1` ran. **Commit before executing anything newly written.**
  The rest of the session rules: [handover §4](docs/handover.md).
- ⛔ **Python runs through uv: `uv run python <script>`, never `py`, `python`, `python3` or `pip`** (maintainer,
  2026-11-29; the PC has no system Python). A one-off package is `uv run --with <pkg> python <script>`, one a tracked
  script imports is `uv add <pkg>`. A `py X` in an older document is `uv run python X`. A child process whose PID
  matters starts with `host_python()`, not `sys.executable`. Lua is CE's own 5.3 VM (`out/ce_lua53/lua53ce.exe`), never
  a system Lua. Reasons and the other traps: [toolchain §3](docs/toolchain.md).
- ⛔ **Everything testable is tested.** No file is out of reach because no test target compiles it
  yet: a change that needs a test adds the `.cpp` to a target (an existing one or a new one), or moves
  the decision into a header a target compiles and has the `.cpp` call it. A C# test that reads C++
  source as text checks the text, not the behaviour: use one only where a behaviour test cannot be
  built, and say why ([working-lessons §7.3 #6](docs/working-lessons.md)).

-----

## Debugging
- When fixing bugs, verify the fix against the actual memory layout or data structure rather than assuming. If the first fix doesn't work, re-examine fundamental assumptions about the data format before iterating.
- Read a command's OWN exit code: `cmd | tee log` reports `tee`'s, and a failed build behind it reads as
  success. A test run that executed zero tests is a failure, not a pass.

-----

## Git Operations
- When creating PRs, check for branch divergence and resolve merge conflicts before attempting `gh pr create`. Run `git status` and `git log --oneline -5` first.
- Before saying what is pushed, merged or on a branch: `git fetch`, then compare with `origin/<branch>`.
  The other PC and peer sessions push to `dev`; a statement from memory has been wrong. The whole
  push-and-merge routine is the `ship` skill.
- **Standing instructions** ([working-lessons §7.3](docs/working-lessons.md)): a release is left as a
  DRAFT and the maintainer publishes it · in a verification pass, commit after every closed item ·
  keep agent fan-out small (about 3–6) and ask before launching more than 10.
- ⚠ **Line endings are pinned by `.gitattributes` (`* text=auto eol=lf`), NOT by your git config
  — never "fix" them with `core.autocrlf`, which is machine-local (`true` at `--system` here) and
  does not travel between the two PCs.** Before the pin, `git checkout` silently rewrote an
  `i/lf w/lf` file to CRLF and left `git status` **CLEAN**, so `git checkout -- <file>` could not
  be trusted to revert a staged experiment byte-for-byte. `.gitattributes`' own header comments
  carry the rationale, the 2026-08-23 measurements and the `text=auto`-never-bare-`text` reason
  — read it before editing it.
- ⚠ **A whole-file diff on a small edit means the file was CORRUPTED, not reformatted.** Twice on
  2026-08-23 a patch script run through a shell heredoc had its `\\0` collapsed to `\0`, so Python
  wrote a **literal NUL byte** into a source file (`Mimic.cpp`) and then into `docs/todo.md`. Git
  and grep treat a NUL-bearing file as **binary**: the tells are `1483 insertions / 1470 deletions`
  on a 13-line edit, and `grep` answering `Binary file docs/todo.md matches`. **Check for NUL before
  blaming line endings**, and build a backslash numerically (`bytes([92])`) when patching through a
  heredoc.

-----

## Cheat Engine
- When working with CE Lua APIs, verify that functions/methods actually exist in the Cheat Engine Lua API before using them. Do not invent API calls.

-----

## Build & Dev Commands

### Unified Build Script

`build.ps1` handles VS DevShell setup, CMake configure, dotnet, and test execution, and it is the only builder that configures the tree or publishes `dist\`; bare `cmake` / `dotnet build` fail without the VS DevShell environment. For a verification-only DLL or C++ test build, use `uv run python tools/verify/build_dll.py --targets <target...>`: it loads MSVC itself, never configures, and neither bumps `build_number.txt` nor touches `dist\`.

```bash
# Build everything (DLL + UI + Tests) — Release
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1"

# Build DLL + all 4 proxy DLLs (version/dinput8/dxgi/winmm — the injected artifacts)
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1" -Target DLL

# Build UI only
# ⚠⚠ ALSO republishes dist\ NON-TRIMMED — see ## Build & Deploy.
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1" -Target UI

# Run tests only
# ⚠ -Target Test does NOT compile the whole DLL. It builds 28 test executables, and
#   **34 of the 34** dll/src .cpp files reach a test target: dll_core_test #includes
#   Aura / Genau / Macht / Radar / Serie / Ubel / Denken / Flamme / Linie / Solitar into one TU,
#   dll_helpers_test compiles Falsch, and grausam_window_test / sein_retention_test /
#   methode_plugin_test / mimic_mailbox_test / stark_dispatch_test / schlacht_seethrough_test /
#   wirbel_teleport_test / edel_target_test / serie_names_test / genau_scan_test / ubel_walk_test / aura_search_test /
#   land_handoff_test / heiter_entry_test take one each, proxy_forward_test the four Lugner files, sense_stats_test Sense and BuildStamp, phrase_script_test Phrase, fern_pipe_test Fern, and solitar_god_test / dunste_fly_test / hemmung_time_test /
#   laufen_movement_test / solide_force_test and frieren_export_test compile Solitar / Dunste / Hemmung / Laufen / Solide / Frieren against ue5_testcore
#   (those core files as a library). Reached is not covered (todo.md `[CPP-TEST-TARGET-GAP-2026-11-23]` has what is
#   left), and no test links the DLL itself. Build the
#   DLL target (build_dll.py --targets UE5Dumper, or -Target DLL) before claiming a C++ change
#   builds. Both counts are pinned by `check_derived_counts`; do not hand-edit them.
# ⚠⚠ It is ALSO NOT READ-ONLY: the C++ narrowness above is about the C++ side ONLY —
#   it republishes dist\ NON-TRIMMED too. See ## Build & Deploy.
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1" -Target Test

# Debug build
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1" -Mode Debug

# Clean + publish (distribution)
powershell -NoProfile -ExecutionPolicy Bypass -File "D:\Github\UE5CEDumper\build.ps1" -Mode Publish -Clean
```

> **Why not bare cmake/dotnet?** The C++ DLL requires MSVC x64 environment (include paths, linker). `build.ps1` loads this via `Enter-VsDevShell` automatically. Running `cmake --build` without it causes `fatal error C1083: No such file or directory` for standard headers.

> ⚠ **CONFIGURE through `build.ps1` too, not bare `cmake`.** On a localized MSVC the `/showIncludes` prefix is localized, and CMake bakes whatever bytes it observed **at configure time** into `build/CMakeFiles/rules.ninja` as `msvc_deps_prefix`. Configure from a stock cmd/Git Bash shell and the bytes differ, Ninja matches nothing, and **a `.h` edit silently stops triggering a rebuild** — header-pinned tests then go green against objects that were never recompiled. `build.ps1` pins the console codepage before configuring and re-configures a mismatched tree itself; its `Repair-NinjaHeaderDeps` header carries the full explanation. To check by hand: `uv run python tools/verify/build_dll.py --deps-check`. ⚠ **`#deps 0` alone is NOT the bad state** — `.rc.res`, `.asm.obj` and an **empty translation unit** legitimately have none, and mistaking that cost a whole spurious finding (`[PROXYDEPS]`). The discriminator is the object's CONTENT; `deps_health` in `build_dll.py` explains why and classifies on exactly that.

-----

## Rules

- **Language**: Code comments and UI strings in English
- **Log output**: all logs go to `%LOCALAPPDATA%\UE5CEDumper\Logs\<Process>\`, split by category — DLL 5 (init, scan, offsets, pipe, walk), UI 3 (init, pipe, view). Root `Logs\` has no loose files, only subfolders. **Retention is by AGE (21 days), not generation count** — `Grimoire::LOG_RETENTION_DAYS` / `Constants.LogMaxAgeDays`; the 8 MB per-file cap still rotates mid-session. Archive naming, folder staleness, and why a generation count could not express this: [docs/architecture.md](docs/architecture.md) § Logging
- **Magic words management**: All magic strings kept in one file per project with proper comments
- **Code comments** ([working-lessons §8](docs/working-lessons.md)): say WHY; never enumerate callers / fields / keys, claim "only" / "both" without an assert, keep plan-phase wording, or cite an in-repo line number (`check_comment_refs` gates the last). ⛔ **No history** (maintainer, 2026-11-18): no fix narrative, review id, measurement or bug cause -- at most a `[TAG]` and its date; the dev-log holds the rest. A function's header says what it does, not how it got there (`check_comment_history` ratchets the count). Before committing a change that adds or removes a caller, field, pipe key or enum value, run `uv run python tools/verify/comment_impact.py --staged` and fix the starred comments it lists.
- **CE Lua output hygiene**: every CE Lua script we emit — the C# generators (`*ScriptGenerator.cs`, `CeXmlExportService`), the standalone `scripts/*.lua`, `scripts/UE5CEDumper.CT` — MUST be quiet by default so the CE Lua Engine window never covers Cheat Engine.
  - **Gate every diagnostic/progress `print()`** behind `local DEBUG = UE5_DEBUG or 0` and a `dbg()` wrapper (standalone `.lua`/`.CT` gate inline on `(UE5_DEBUG or 0) ~= 0`); **real failures, and warnings that flag a genuine problem, stay ungated**.
  - **Auto-close on clean success ONLY** — `CeLuaHygiene.CloseCall` when `DEBUG == 0` and nothing failed. On ANY error path, **a timeout included**, the close MUST be unreachable.
  - **A bail-out that applied NOTHING must untick the record**, and the two script shapes are **not interchangeable** — *stateful toggles* untick-and-return, *momentary actions* (Teleport) flag and break so their **deferred** untick still runs. Pass the right `MailboxTimeout`. **Never report a mailbox failure by guessing**: `status` already says which failure it is, and a timeout must be a real `getTickCount()` deadline (`sleep(1)` is nowhere near 1 ms).
  - ⛔ **Never hand-roll any of this** — call the `CeLuaHygiene.Append*` emitters, in every `{$lua}` block (locals don't cross `[ENABLE]`/`[DISABLE]`). Every rule above, with the measurement that produced it and the build-2743 story: the `Services/CeLuaHygiene.cs` header + its `MailboxTimeout` enum doc; `CeMailboxBailoutTests` / `CeLuaHygieneTests` assert them.
- **CE Lua ↔ DLL contract version**: versioned on the **CONTRACT**, never the build number — a `.CT` saved months ago stays valid against a newer DLL until something it depends on moves. `Mimic::MAILBOX_CONTRACT` + `MAILBOX_CONTRACT_MIN` publish a **range** via the exported `g_mailboxContract`; scripts bake `CeMailboxLayout.ContractVersion` and check `MIN ≤ script ≤ CONTRACT` **before the first write**. Bump rules, what counts as the contract, and the rationale for every version so far live in [`dll/src/Mimic.h`](dll/src/Mimic.h); `tools/check_mailbox_contract.py` hashes that surface and fails CI on a forgotten bump, which is **worse than no versioning**. ⚠ **The hash covers field LAYOUT, not field MEANING** — a command that starts using a field it never touched is a real contract change the hash cannot see, so its "bumped but surface unchanged" branch refuses the bump until you record WHY.
- **Folder rules**: the rules that apply to one folder only live beside it and load when you work there — [ui/CLAUDE.md](ui/CLAUDE.md) (single instance, async, platform abstraction, app-data layout, UI strings, keyword search boxes, AOT) and [dll/CLAUDE.md](dll/CLAUDE.md) (UE offsets, Frieren module naming). Read the one for the folder before changing code in it.

-----

## Project Goal

Develop a **C++ DLL + Cheat Engine Lua Bridge** Unreal Engine Dumper.
Target: Support UE4 (4.11+) and UE5 (5.0 ~ 5.9+), find global pointers (GObjects / GNames / GWorld), build complete object/struct hierarchy, integrate with CE. Despite the "UE5" name, UE4 games are a priority target — many popular games use UE4, and RE-UE4SS demonstrates broad UE4 support is achievable.

-----

## Architecture Overview

A **C++ DLL injected into the game** + a **Cheat Engine Lua bridge** + a **standalone Avalonia UI**
that talks to the DLL over a named pipe.

⚠ **This is a map, not a specification.** One line per module, and deliberately no detail: every
module's own header comment carries its contract, [docs/architecture.md](docs/architecture.md) has
the file tree, [docs/dll-spec.md](docs/dll-spec.md) the interface, and
[docs/naming-convention.md](docs/naming-convention.md) the Frieren-name roster. **Counts drift —
derive them, never hand-edit** (`tools/check_derived_counts.py` pins the ones written here).

```
+------------------------------------------------------+
|  Game Process
|
|  CE Lua:  UE5CEDumper.CT  ue5_dissect.lua
|           ue5_invoke_helper.lua
|      |  loadLibrary / callFunction (66 C ABI exports)
|      v
|  UE5Dumper.dll  [injected, or one of 4 proxy DLLs]
|
|   -- core ------------------------------------------
|      +-- Macht    (Memory)        AOB scan, SEH r/w
|      +-- Himmel   (Signatures)    the AOB tables
|      +-- Genau    (OffsetFinder)  GObjects/GNames/GWorld/GEngine
|      +-- Aura     (ObjectArray)   object pool, refs, graph paths
|      +-- Serie    (FNamePool)     UE5 pool / UE4 TNameEntry
|      +-- Ubel     (UStructWalker) FField + UProperty walk
|      +-- Denken   (NativeDisasm)  Zydis property xref
|      +-- Phrase   (ScriptDecoder) Blueprint bytecode
|      +-- Sein     (Logger)        5 categories, per process
|      +-- Tot      (Cancellation)  cooperative abort flag
|
|   -- interfaces ------------------------------------
|      +-- Frieren  (ExportAPI)     C ABI for CE Lua
|      +-- Fern     (PipeServer)    JSON over named pipe; the live count is **109** commands
|      +-- Mimic    (Mailbox)       shared-memory command channel for CE Lua
|      +-- Stark    (GameThreadDispatch)  MinHook ProcessEvent hook
|      +-- Lugner   (Proxy)         version/dinput8/dxgi/winmm forwarders
|
|   -- scanning --------------------------------------
|      +-- Radar    (ValueScan)     CE-style value scan + group scan
|      +-- Orden    (GroupMatch)    source-agnostic multi-value matcher
|
|   -- gameplay features -----------------------------
|      +-- Wirbel   (Teleport)      markers, coords, POV, cursor
|      +-- Solitar  (GodMode)       force AActor::bCanBeDamaged
|      +-- Laufen   (MovementTuning) speed / gravity / jump knobs
|      +-- Hemmung  (TimeDilation)  world + pawn time levers
|      +-- Solide   (ForceField)    hold a field across a class tree
|      +-- Edel     (CurrentTarget) auto-detect the player's target
|      +-- Grausam  (ForegroundLock) keep the game "foreground"
|      +-- Schlacht (SeeThrough)    hide occluders in the view
|      +-- Linie    (LivePEProfiler) which UFunctions actually fired
+----------------------+-------------------------------+
                       | \\.\pipe\UE5DumpBfx_<pid>  (one per game; newline-delimited JSON)
+----------------------v-------------------------------+
|  UE5DumpUI  (Avalonia + ReactiveUI, standalone exe)
|
|   -- browse ----------------------------------------
|      +-- ObjectTreePanel        UObject hierarchy
|      +-- ClassStructPanel       property grid
|      +-- PointerPanel           global pointers
|      +-- LiveWalkerPanel        instance drill-down
|      +-- InstanceFinderPanel    find by class
|      +-- RelatedObjectsPanel    an actor's neighbours
|      +-- DumpExplorerPanel      offline .jsonl browser
|
|   -- search ----------------------------------------
|      +-- PropertySearchPanel    by name, + Force
|      +-- ValueSearchPanel       by value, single/group
|      +-- InterestingFunctionsPanel / InterestingPropertiesPanel  scored
|      +-- ConsolePanel           UFUNCTION(exec) discovery
|      +-- LiveFuncsPanel         ProcessEvent call profiler
|
|   -- act / export ----------------------------------
|      +-- TeleportPanel          teleport + the gameplay cards
|      +-- ProxyDeployPanel       deploy + clean up proxy DLLs
|      +-- CeXmlExport / CsxExport / CheatTableBuilder / StructReturnDecoder
|
|      +-- PipeClient             async pipe mgmt, two lanes
+------------------------------------------------------+
```
## Documentation Index

⭐ **[docs/README.md](docs/README.md) is the FULL index** — every other document, one row each.
Only the few below live here, because CLAUDE.md is loaded on **every turn** and a row nobody needs
yet costs bytes on all of them. **A new document gets its row in `docs/README.md`.**
⚠ The **bold counts** below are pinned by `tools/check_derived_counts.py` — leave them exactly as
written, or update the registry with them.
⛔ **The WHOLE FILE stays ≤ 40 KB (40,960 bytes)** — `ls -l CLAUDE.md` before committing; over the
line, trim a row, do not grow.

| Document | Contents |
|----------|----------|
| [docs/handover.md](docs/handover.md) | 🤝 **START HERE — the runbook.** Open it first in a fresh session, and again whenever you grant an app, launch a fixture or a game, run a rig, drive CE or need a session rule. Procedures only; what is open is in `docs/todo.md`. |
| [docs/open-items.md](docs/open-items.md) | ⭐ **What is still open** — every open item, one line each, and when it was last tidied. Read it instead of scanning the next two files; a commit that opens, closes or re-scopes an item edits its row (`tools/check_open_index.py` gates it). |
| [docs/todo.md](docs/todo.md) | The detail of each open item, with effort/risk tags. |
| [docs/verification-register.md](docs/verification-register.md) | **What is shipped but not yet proven on a running game** — one row per check, each naming its acceptance test. ⛔ Read its charter before proposing to delete a row. |
| [docs/dev-log.md](docs/dev-log.md) | **What shipped** — append-only, newest-first milestone history per build number. Read when investigating when or why X was added. |
| [docs/architecture.md](docs/architecture.md) | Directory structure (**34 .cpp + 47 .h** DLL files, **302** test files, and what each does), git submodules, build environment, component interaction + startup sequence, log layout + retention. |
| [docs/dll-spec.md](docs/dll-spec.md) | C++ DLL interface — C ABI exports (**66** — derive it, never hand-edit), the public headers, DynOff runtime offset tables, the CE Lua inject-only bridge. ⚠ The headers are ground truth; this doc trails them. |
| [docs/working-lessons.md](docs/working-lessons.md) | ⭐ **How to work here.** Long — read the section the task needs: §1 before a verification claim, §2 before an audit, §3 before an Avalonia / CE / SQLite / build change, §4 for UE and CE facts, §6 before proposing an architecture or UX change (settled decisions), §8 before writing a code comment. Write new lessons here. |
| [docs/naming-convention.md](docs/naming-convention.md) | Frieren-themed C++ file / namespace mapping (Macht/Genau/Aura/Serie/Ubel/Frieren/Fern/...) |
| [docs/README.md](docs/README.md) | **Everything else** — the full per-document index: specs, audits, evals, CE/Ghidra references, the archive. Open it whenever the answer is not in the rows above. |
