# Architecture & Build Environment

> For build commands, see [CLAUDE.md](../CLAUDE.md). For DLL/UI interface details, see [dll-spec.md](dll-spec.md) and [ui-spec.md](ui-spec.md). For the rationale behind the Frieren-themed C++ file/namespace names, see [naming-convention.md](naming-convention.md).

-----

## Directory Structure

```
UE5CEDumper/
├── CLAUDE.md                       ← Dev rules + build commands + docs index
├── CMakeLists.txt                  ← Root CMake (delegates to dll/)
├── build_number.txt                ← Auto-incremented build counter
├── build.cmd / build.ps1           ← Full clean-build scripts (DLL + UI)
├── global.json                     ← .NET 10 + Microsoft.Testing.Platform opt-in (build 771)
├── .gitmodules
│
├── dll/                            ← C++ DLL (injected into game process)
│   ├── CMakeLists.txt              ← DLL build config (versioning, git hash, deps)
│   └── src/                        ← 34 .cpp + 47 .h (newest: Phrase, the Blueprint bytecode decoder; Frieren-themed; see naming-convention.md)
│       ├── Heiter.cpp              ← dllmain — DLL_PROCESS_ATTACH, AutoStartThreadProc
│       ├── Methode.cpp             ← CEPlugin — CE plugin Type 5 main menu
│       ├── Methode.h               ← CEPlugin pure helpers (NarrowForAnsiLoad), tested by dll_helpers_test
│       ├── BuildStamp.cpp / .h     ← build/version metadata accessors (only TU that includes generated BuildInfo.h), build 1817
│       ├── Grimoire.h              ← Constants — magic strings, pipe name, UObject offsets, DynOff namespace
│       ├── Himmel.h                ← Signatures — 153 AOB + 1 CallFollow + 6 symbol exports = 160 (33 sources)
│       ├── BuildInfo.h.in          ← Template → BuildInfo.h (version, git hash)
│       ├── version.rc              ← Win32 PE VERSIONINFO resource
│       │
│       ├── Macht.cpp / .h          ← Memory — AOBScanAll, ResolveRIP, ReadSafe (SEH), TArrayView
│       ├── Sein.cpp / .h           ← Logger — category-routed logging (5 files: init/scan/offsets/pipe/walk)
│       ├── Genau.cpp / .h          ← OffsetFinder — GObjects/GNames/GWorld scan, DynOff detection, FindGameEngine
│       ├── Aura.cpp / .h           ← ObjectArray — chunked + flat UObject array, stride detection,
│       │                              FindByAddress / FindInContainers / FindReferencesToUObject (Find Refs v3),
│       │                              ScanForValue / FindObjectGraphPath / GetRelatedObjects
│       ├── Serie.cpp / .h          ← FNamePool — UE5 FNamePool + UE4 TNameEntryArray + hash-prefixed mode
│       ├── Neu.h                   ← UE5.7+ enum FNameData (UEnum::Names struct-of-arrays)
│       ├── Ubel.cpp / .h           ← UStructWalker — FField/UProperty chain, WalkInstance, array Phases B-K,
│       │                              OptionalProperty (intrusive + non-intrusive)
│       ├── Scharf.h                ← Alignment/validation helpers for the walker
│       ├── Lineal.h                ← Packed FUObjectItem (20-byte) support
│       ├── GraphPath.h             ← Forward-BFS shortest pointer chain (Locate in GWorld), under Aura::
│       ├── GraphPathJson.h         ← One path step as the pipe sends it (the UI's GWorldPathStep keys)
│       ├── ObjectListJson.h        ← find_objects_with_outer's reply (the UI's OwnedObjectsResult keys)
│       ├── Utf8Helpers.h           ← UTF-8 conversion leaf utilities
│       ├── Stark.cpp / .h          ← GameThreadDispatch — MinHook ProcessEvent hook, game-thread queue
│       ├── Lager.h                 ← TrampolineDepot — pure model of MinHook's trampoline-block search (buffer.c) + PE layout, for the MH_ERROR_MEMORY_ALLOC map
│       ├── Falsch.cpp / .h         ← TrampolinePreflight — replays MinHook's trampoline build against Zydis and refuses a hook it would copy wrongly; reads targets the way MinHook will
│       ├── Wirbel.cpp / .h         ← Teleport — marker save/recall + cursor/POV/coord teleport (BugIt-style), build 1027+
│       ├── Solitar.cpp / .h        ← GodMode — force AActor::bCanBeDamaged + re-assert worker (build 1251)
│       ├── Laufen.cpp / .h         ← MovementTuning — CMC float knobs ×multiplier + re-assert worker (build ~1799)
│       ├── Dunste.cpp / .h         ← Fly/Noclip — MOVE_Flying + VIEW-relative velocity drive (2026-07-05)
│       ├── Grausam.cpp / .h        ← ForegroundLock — GetForegroundWindow hook + WndProc subclass + cursor-clip release (build ~1955)
│       ├── Schlacht.cpp / .h       ← SeeThrough — hide N nearest camera-blocking non-Pawn occluders (builds 2006-2011)
│       ├── Edel.cpp / .h           ← CurrentTarget — auto-detect the player's current target (build 1400)
│       ├── Solide.cpp / .h         ← ForceField — hold a discovered field (bool/object-null/numeric) across all live instances of a class via a write-on-drift worker + player stealth-meter finder (build 2168)
│       ├── Linie.cpp / .h          ← LivePEProfiler — per-UFunction fire-count recording window (build 2109)
│       ├── Denken.cpp / .h         ← NativeDisasm — Zydis x64 decoder, native UFunction → property xref (build 862)
│       ├── Phrase.cpp / .h         ← ScriptDecoder — Blueprint bytecode → statements, property reads/writes, control flow
│       ├── Radar.cpp / .h          ← ValueScan — Value Search session manager + DataType / ScanType /
│       │                              Compare predicates (738/757); lean Candidate pools (V3-A 926);
│       │                              TSet/TMap scan (V1a 927); GroupSessionManager (1276)
│       ├── Orden.h                 ← GroupMatch — source-agnostic SDR matcher for multi-value group scan (1276)
│       ├── Kanne.h                 ← WatchSample — a pipe watch's key (connection + address) and the slot its thread
│       │                              leaves samples in; the connection's handler sends them ([PIPE-PER-PROCESS] Stage C)
│       ├── Tot.h                   ← Cancellation — Tot::Requested() (per-command disconnect flag |
│       │                              sticky shutdown flag) polled by long loops (936)
│       ├── Mimic.cpp / .h          ← Mailbox — shared memory mailbox for CE Lua invocation (CMD_* 0-15; derive the max from the Cmd enum, contract version lives beside it)
│       ├── Flamme.cpp / .h         ← HintCache — per-game cache (AOB pattern IDs + UE version, keyed by peHash) for faster repeat scans
│       ├── Lugner.cpp              ← ProxyVersion — version.dll proxy DLL forwarding
│       ├── Lugner_Dinput8.cpp      ← dinput8.dll proxy variant
│       ├── Lugner_Dxgi.cpp / .asm  ← dxgi.dll proxy variant (lazy-forward stubs; loader-lock-safe early load)
│       ├── ProxyVersion.def        ← version.dll export forwarding
│       ├── ProxyDinput8.def        ← dinput8.dll export forwarding
│       ├── ProxyDxgi.def           ← dxgi.dll export forwarding
│       │
│       ├── Frieren.cpp / .h        ← ExportAPI — 66 C ABI exports for CE Lua bridge
│       ├── Land.cpp / .h           ← SecondCopy — two copies of the dumper in one process: the later one shuts the
│       │                             earlier down, takes the pipe and serves its CE mailbox; a copy that handed over
│       │                             passes its export calls on
│       ├── Fern.cpp / .h           ← PipeServer — Named pipe IPC server, JSON dispatch (109 commands)
│       └── Renge.h                 ← PipeProtocol — shared JSON command/field name constants
│
├── docs/                           ← Documentation
│   ├── architecture.md             ← This file
│   ├── dev-log.md                  ← Running milestone log + capability matrix + gaps (read first)
│   ├── dll-spec.md                 ← C++ header definitions, offset tables, CE Lua bridge
│   ├── pipe-protocol.md            ← Named Pipe JSON IPC protocol (109 commands)
│   ├── ui-spec.md                  ← Avalonia UI tech stack, component skeletons
│   ├── export-formats.md           ← CE XML, CSX, SDK Header, USMAP export rules
│   ├── technical-notes.md          ← UE version diffs, FField vs UProperty, FNamePool internals,
│   │                                  Property Type Layouts (Phases B-K), Address Finder layered lookup
│   ├── lessons-learned.md          ← Hard-won debugging lessons (20+ games)
│   ├── test-games.md               ← 30+ test games with UE version + status
│   ├── naming-convention.md        ← Frieren-themed file / namespace mapping
│   ├── aobmaker-integration.md     ← AOBMaker CE Plugin pipe bridge spec
│   ├── CE-Bugs-Minesweeper.md      ← CE-specific bug notes (evergreen)
│   ├── archive/                    ← Outdated design docs preserved for history
│   └── private/                    ← Private/scratch notes (gitignored if listed in .gitignore)
│
├── ui/                             ← C# Avalonia UI App
│   ├── UE5DumpUI.sln
│   ├── UE5DumpUI.Tests/            ← xUnit test project (301 .cs test files; runs under Microsoft.Testing.Platform via global.json opt-in)
│   ├── UE5DumpUI.HeadlessTests/    ← real Avalonia controls on the headless platform (Avalonia.Headless, same version as the app); its OWN process because a headless session replaces the global UI Dispatcher the view-model tests must not share
│   └── UE5DumpUI/
│       ├── UE5DumpUI.csproj        ← .NET 10 windows, Avalonia 12.1.0, Native AOT
│       ├── Program.cs              ← Avalonia entry point
│       ├── App.axaml / .cs         ← Service creation + DI (incl. AobMakerBridgeService)
│       ├── app.manifest
│       ├── ViewLocator.cs
│       ├── Constants.cs            ← UI magic strings
│       │
│       ├── Models/                 ← IPC response models + UI data models (~68 files; abridged list below)
│       │   ├── UObjectNode.cs
│       │   ├── LiveFieldValue.cs   ← Rich field value (typed, hex, arrays, enums, struct sub-fields)
│       │   ├── InstanceWalkResult.cs
│       │   ├── ClassInfoModel.cs, ClassListResult.cs
│       │   ├── FieldInfoModel.cs, FunctionInfoModel.cs
│       │   ├── ObjectListResult.cs, ObjectDetail.cs
│       │   ├── FindInstancesResult.cs, InstanceResult.cs
│       │   ├── WorldWalkResult.cs, DataTableWalkResult.cs
│       │   ├── AddressLookupResult.cs, PropertySearchResult.cs
│       │   ├── CePointerInfo.cs, EngineState.cs
│       │   ├── DetectedGame.cs     ← Proxy DLL deploy model + status enum
│       │   ├── InvokeFunctionResult.cs
│       │   ├── RescanModels.cs, ScanStatusResult.cs
│       │   ├── AobMakerMessage.cs, AobUsageRecord.cs
│       │   ├── EnumDefinition.cs, SymbolEntry.cs
│       │   └── ...
│       │
│       ├── Services/               ← Business logic + IPC (~68 files; abridged list below)
│       │   ├── PipeClient.cs       ← Async named pipe client
│       │   ├── DumpService.cs      ← All pipe request/response helpers (incl. find_refs_to_uobject)
│       │   ├── CeXmlExportService.cs ← CE XML generation (Phase A–F arrays)
│       │   ├── CsxExportService.cs  ← CE Structure Dissect export
│       │   ├── SdkExportService.cs  ← SDK C++ header export
│       │   ├── SymbolExportService.cs ← x64dbg/Ghidra/IDA symbol export
│       │   ├── UsmapExportService.cs ← USMAP export
│       │   ├── ExportFile.cs       ← an export replaces its file only when complete
│       │   ├── LoggingService.cs   ← Serilog setup (3 loggers: init/pipe/view)
│       │   ├── WindowsPlatformService.cs ← Registry, env vars (platform abstraction)
│       │   ├── VdfParser.cs         ← Valve VDF format parser (Steam library detection)
│       │   ├── ProxyDeployService.cs ← Proxy DLL deploy/undeploy/detect
│       │   ├── AobMakerBridgeService.cs ← CE AOBMaker plugin bridge
│       │   ├── AobMakerUiClient.cs  ← AOBMaker.UI's own pipe (GenerateAob, for the GObjects / GNames symbols)
│       │   ├── DissectScriptGenerator.cs ← CE record that switches ue5_dissect.lua's auto mode
│       │   ├── AobUsageService.cs   ← AOB pattern usage tracking
│       │   ├── KnownStructLayouts.cs ← Hardcoded UE struct layouts for invoke dialog
│       │   ├── InvokeScriptGenerator.cs ← CE Lua invoke script generation
│       │   └── ParamBufferBuilder.cs ← ProcessEvent param buffer hex builder
│       │
│       ├── ViewModels/             ← ReactiveUI ViewModels (~24 files — one per panel/tab; abridged list below. Newer panels: Teleport, ValueSearch, Snapshot/SPC/ClassPivot, RelatedObjects, DetectStats, DumpExplorer, LiveFuncs, Console, InterestingFunctions/Properties)
│       │   ├── ViewModelBase.cs
│       │   ├── MainWindowViewModel.cs
│       │   ├── ObjectTreeViewModel.cs
│       │   ├── LiveWalkerViewModel.cs   ← Find Refs reverse Open auto-scroll
│       │   ├── InstanceFinderViewModel.cs
│       │   ├── ClassStructViewModel.cs  ← class-like routing + null-fire dedupe
│       │   ├── PointerPanelViewModel.cs
│       │   ├── ProxyDeployViewModel.cs
│       │   ├── PropertySearchViewModel.cs ← Type filter + autocomplete + client-side result filter
│       │   └── GameClassFilterViewModel.cs ← Package column + auto-run Find Instances
│       │
│       ├── Views/                  ← Avalonia AXAML + code-behind (~56 files; abridged list below — every ViewModel above has a matching panel)
│       │   ├── MainWindow.axaml / .cs
│       │   ├── LiveWalkerPanel.axaml / .cs
│       │   ├── ObjectTreePanel.axaml / .cs
│       │   ├── InstanceFinderPanel.axaml / .cs
│       │   ├── ClassStructPanel.axaml / .cs
│       │   ├── PointerPanel.axaml / .cs
│       │   ├── ProxyDeployPanel.axaml / .cs
│       │   ├── PropertySearchPanel.axaml / .cs
│       │   ├── GameClassFilterPanel.axaml / .cs
│       │   └── InvokeParamDialog.cs  ← Parameter input dialog for UFunction invoke (no .axaml — code-only)
│       │
│       ├── Core/                   ← Platform abstraction interfaces (incl. IAobMakerBridge)
│       ├── Mcp/                    ← `UE5DumpUI.exe --mcp`: a stdio MCP server for an AI client, one more
│       │                              client of the game's pipe, no window (docs/mcp.md). McpHost (entry,
│       │                              branched in Program.Main before the single-instance mutex), McpServer
│       │                              (JSON-RPC), McpTools (the read_* tools), McpWriteTools / McpRawTools
│       │                              (the write_* tools), McpGrants (which client writes, the grants, the
│       │                              gate every send passes) and McpGrantTools (grant_*, read_grants,
│       │                              revoke_grants), McpGameLink (the connection)
│       ├── Converters/             ← Avalonia value converters
│       ├── Assets/
│       └── Resources/
│           └── Strings/
│               └── en.axaml       ← All UI strings (English only)
│
├── scripts/
│   ├── UE5CEDumper.CT              ← Cheat Engine table (injectDLL + init); copied to dist/
│   ├── ue5_dissect.lua             ← CE Structure Dissect builder; copied to dist/
│   ├── ue5_invoke_helper.lua       ← AA Script invoke shim; embedded in UE5DumpUI.exe
│   │                                  via <EmbeddedResource>; injected into open .CT by
│   │                                  Tools → Inject Helper (or Export... + Add File...)
│   ├── DEPLOY_README.html          ← End-user readme; copied to dist/README.html
│   ├── Feature-Guide.html          ← End-user feature walkthrough; copied to dist/
│   ├── MCP-Setup.html              ← End-user guide to `UE5DumpUI.exe --mcp`; copied to dist/
│   └── test_pipe.ps1               ← Dev-only pipe test client (not deployed)
│
└── vendor/                         ← 2 submodules + 1 committed header + 3 gitignored reference clones
    ├── Dumper-7/                   ← Gitignored clone (sync_tools.ps1) — reference: AOB patterns, offset detection
    ├── RE-UE4SS/                   ← Gitignored clone (sync_tools.ps1) — reference: CustomGameConfigs, UE4 patterns;
    │                                 its own submodules deps/first/{Unreal (UEPseudo), patternsleuth} are pulled
    │                                 too, and are likewise unpinned by us and compiled into nothing
    ├── minhook/                    ← Submodule, pinned by our index — MinHook inline hooking library (built)
    ├── zydis/                      ← Submodule, pinned by our index — Zydis v5.0 x64 decoder + nested zycore (built static, decoder-only; Denken/Path 2)
    ├── nlohmann/                   ← Committed header copy — nlohmann/json (json.hpp is TRACKED CONTENT, not a submodule)
    └── UnrealEngine/               ← Gitignored clone (sync_tools.ps1, --filter=blob:none) — UE source reference headers
```

-----

## Build Environment

The C++ build is **incremental** — Ninja, one `build/` directory, and a shared
`UE5DumperCommon` object library that compiles the proxy-agnostic sources **once** for all four
proxy flavours. ⚠ Header edits retrigger a rebuild **only in a tree configured through
`build.ps1`** — configure from a stock shell and CMake bakes the wrong `msvc_deps_prefix`, after
which a `.h` edit silently stops triggering a rebuild (CLAUDE.md carries the full warning and the
`--deps-check` recipe). `build.ps1 -Clean` forces a full rebuild; CI always passes `-Clean`.

### DLL (C++)

| Property | Value |
|----------|-------|
| IDE | Visual Studio 2026 (v18, MSVC 19.50) |
| C++ Standard | C++23 (`/std:c++latest`) |
| Target | x64 Release DLL, static CRT (`/MT` release, `/MTd` debug) |
| Compiler flags | `/utf-8 /W4 /permissive- /EHa` |
| Build system | CMake 3.25+ with Ninja generator |
| Toolchain discovery | `vswhere -latest` — never hardcoded paths |
| Dependencies | `nlohmann/json` (header-only), `MinHook` (inline hooking), `ws2_32`, `Shlwapi`, `Psapi`, `Version` |

**Versioning:** Version `1.0.0.x` where `x` is auto-incremented per build and stored in `build_number.txt` (a moving number — read the file rather than this line). Git commit hash and dirty-state are embedded via `BuildInfo.h` (generated from `BuildInfo.h.in` at CMake configure time).

### UI App (C# Avalonia)

| Property | Value |
|----------|-------|
| .NET | 10.0 (windows) |
| Avalonia | 12.1.0 (Themes.Fluent + Controls.DataGrid 12.0.0) |
| UI pattern | ReactiveUI + CommunityToolkit.Mvvm 8.* (source generators) |
| Logging | Serilog 4.3.1 (file + console sinks) |
| Publish | Single-file self-contained / Native AOT trimmed (`PublishSingleFile=true`) |
| Runtime | `win-x64` |

-----

## Component Interaction

```
Game Process
  └── UE5Dumper.dll (injected via CE Lua injectDLL(), version/dinput8/dxgi proxy, or CreateRemoteThread inject)
        ├── AutoStartThreadProc — 1s delay, detects CE plugin vs game
        ├── Genau (OffsetFinder)    — 160 signature entries, GObjects / GNames / GWorld / SparseDelegates / GEngine
        ├── Serie (FNamePool)       — string resolution (3 modes; + Neu UE5.7+ enum FNameData)
        ├── Aura (ObjectArray)      — UObject enumeration (chunked + flat + packed) + Find Refs / FindInContainers /
        │                             FindByAddress / ScanForValue (Radar/Orden) / FindObjectGraphPath / GetRelatedObjects (Edel)
        ├── Ubel (UStructWalker)    — FField chain traversal + live reads (Phases B-K, OptionalProperty, MulticastDelegate)
        ├── Stark (GameThreadDispatch) — MinHook ProcessEvent hook, game-thread queue (+ Linie PE call profiler)
        ├── Wirbel / Solitar / Laufen / Dunste — teleport · god-mode · movement-tuning · fly workers (Mimic mailbox for CE)
        ├── Grausam / Schlacht      — keep-foreground lock · see-through occluders (experimental)
        ├── Denken (NativeDisasm)   — Zydis x64 native-UFunction → property xref
        ├── Phrase (ScriptDecoder)  — Blueprint bytecode → statements
        ├── Flamme (HintCache)      — scan hint caching for repeat scans
        └── Fern (PipeServer)       — ~87 JSON commands on \\.\pipe\UE5DumpBfx_<pid> (one pipe per game process)
                                        ↕ Named pipe (JSON newline-delimited)
CE Lua (UE5CEDumper.CT)               UE5DumpUI.exe (Avalonia)
  ├── injectDLL()                      ├── PipeClient       — async connect/send/recv
  └── ue5_dissect.lua (optional)       ├── DumpService      — request helpers
                                       ├── AobMakerBridgeService — \\.\pipe\AOBMakerCEBridge (optional)
                                       ├── AobMakerUiClient — \\.\pipe\AOBMaker, AOBMaker.UI's own (optional)
                                       ├── CeXmlExportService / CsxExportService
                                       ├── SdkExportService / SymbolExportService
                                       ├── UsmapExportService / CheatTableBuilder / DumpAllService
                                       └── ViewModels → Views (MVVM)
```

### Startup Sequence

1. User opens game → opens CT in CE → CE Lua calls `injectDLL(DLL_PATH)` (or proxy `version.dll` auto-loads)
2. `DLL_PROCESS_ATTACH` (Heiter.cpp) → spawns `AutoStartThreadProc` (1 second delay)
3. `AutoStartThreadProc` → checks `g_isCEPlugin` (suppresses if loaded into CE.exe)
4. `UE5_Init()`: `Genau::FindGObjects()` → `Genau::FindGNames()` → `Genau::DetectVersion()` → `Serie::Init()` → `Aura::Init()` → `Genau::ValidateAndFixOffsets()`
5. `Fern::PipeServer::Start()` → listens on `\\.\pipe\UE5DumpBfx_<pid>`, this game process's own name (`Voll::OwnPipeName`, [PIPE-PER-PROCESS-2026-11-06])
6. User launches `UE5DumpUI.exe` → Connect lists `\\.\pipe\`: one game connects at once, several open a list, the legacy name alone (an old DLL) is refused → `PipeClient` connects → UI populated

### Logging

All logs written to `%LOCALAPPDATA%\UE5CEDumper\Logs\<ProcessName>\`:

| File prefix | Category | Content |
|-------------|----------|---------|
| `init-*.log` | Init | DLL attach, version detection |
| `scan-*.log` | Scan | GObjects/GNames AOB scan results |
| `offsets-*.log` | Offsets | DynOff detection, ValidateAndFixOffsets |
| `pipe-*.log` | Pipe | JSON command dispatch, responses |
| `walk-*.log` | Walk | UStructWalker field reads |

8 MB max per file. UI mirrors to `ui-init`, `ui-pipe`, `ui-view` prefixed files.

**A second writer logs beside the first** ([DUMPER-SECOND-COPY-AUTOSTART]): each live `-0.log` is held
open deny-write, so while one copy of the DLL logs into `<ProcessName>\`, a second one -- a copy
injected beside a proxy, or another instance of the same game -- writes `<ProcessName>.<module>.<pid>\`
instead (`init-0.log` says why). After a take-over, the copy that serves the process is usually that
second one. The UI's folder lookup does not follow it.

**Retention is age-based (21 days), not a generation count.** `<cat>-0.log` is where the current
run writes (after the last run's lines, if a program held that file at the start and it could not be
renamed); at startup the previous one is renamed `<cat>-YYYYMMDD-HHMMSS.log` — stamped from the file's
*own* last-write time, never "now", or archiving would reset a stale log's clock and it would
survive another full window. Archives past `Grimoire::LOG_RETENTION_DAYS` (DLL) /
`Constants.LogMaxAgeDays` (UI), and whole per-process folders whose newest file is that old, are
deleted at startup. The 8 MB cap still archives mid-session.

The old fixed shuffle (`-0` → `-1` → … → `-N`, oldest deleted) is gone because it could not express
an age at all: it ran on **every process start**, so four launches of one game in an afternoon
discarded everything earlier no matter how recent. Folder staleness is judged by the newest file
*inside* the folder, not the folder's own mtime — Windows does not bump a directory timestamp when
an existing child is written, so the latter would delete a live game's folder out from under it.
