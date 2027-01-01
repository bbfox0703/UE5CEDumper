# Pipe Protocol — JSON IPC Specification

Named pipe: `\\.\pipe\UE5DumpBfx_<pid>`, one per game process (the pid is the game's, in decimal). The fixed `\\.\pipe\UE5DumpBfx` of older builds is no longer served, and the UI refuses it ([PIPE-PER-PROCESS-2026-11-06]).
Format: JSON, newline-delimited (one message per `\n`)

> **The reference that ships is [pipe-commands.md](pipe-commands.md)** (`dist\Pipe-Commands.md`), written for an AI
> client. This file is the internal spec, with history and rationale. A change to a command goes into both;
> `check_pipe_reference` holds the shipped one to the source.

Direction: bidirectional — Request/Response + push Events (a watch's events go out with the watching connection's
next reply since [PIPE-PER-PROCESS-2026-11-06] Stage C; see Push Events)
Total commands: **109** — a DERIVED number, regenerate it, never hand-edit:
`grep -c 'constexpr const char\* CMD' dll/src/Renge.h`. (It read 31 from build ~547 until
2026-08-05, i.e. it was wrong by a factor of three for most of this project's life.)

-----

## General Rules

- Every request carries an `"id"` (integer, caller-assigned).
- Every response echoes the same `"id"` and includes `"ok": true|false`.
- On failure: `"ok": false, "error": "message"`.
- On partial success: `"ok": true, "error": "message"` — check for `"error"` even when `ok` is true.
- Addresses are hex strings. **Requests** accept them with or without `0x` (`"0x7FF600A12340"` or
  `"7FF600A12340"`). **Responses** send `"0x"` + uppercase hex (`Renge::AddrToStr`, e.g. `"0x7FF600A12340"`; a null
  pointer is `"0x0"`) unless noted. Echo keys such as `query_addr` and `get_function_code_addr`'s `func_addr` return
  the request string as it was sent. Some request examples below still show bare hex, which the DLL accepts.
- Pagination advances by `"scanned"` (indices iterated), **not** by `objects.length` — null slots are skipped but still counted.
- **`"game_thread_stalled"` (bool) is OPTIONAL, and its absence is meaningful.** It rides every
  **success** envelope, but only when the DLL can actually measure it — i.e. once a ProcessEvent
  hook is installed. **Present ⇒ a measurement.** Absent ⇒ either the DLL cannot tell (no hook
  yet, which is the normal state of a fresh connection because the hook installs lazily on the
  first invoke) or an older DLL that predates this. Error envelopes and push events have never
  carried it. ⚠ A client must treat absence on a success envelope as **withdrawing** any standing
  claim, not as "no news": the hook can go back down mid-session, and a banner raised by a real
  stall would otherwise stay up forever. It used to be stamped unconditionally as
  `!IsGameThreadResponsive()` — a *gate* predicate that maps "unknown" to "responsive" — so the
  wire asserted a healthy game thread nobody had measured. (STALLDEFAULT-2026-08-26)
  `get_diagnostics.game_thread.liveness` carries the same fact in three states
  (`"responsive"` / `"stalled"` / `"unknown"`); `game_thread.responsive` beside it is the legacy
  gate predicate and is kept unchanged for older clients.
- **`"background": true` (bool, optional, any command)** marks work a client runs in the background
  (`[PIPE-PER-PROCESS-2026-11-06]` Stage D; the MCP server, `UE5DumpUI.exe --mcp`, sends it on every
  request). A GObjects walk the command starts then takes at most half of the worker threads that
  are free, rounded down (`Aura::BackgroundWalkScope`), so a walk the user starts in the UI meanwhile
  still gets the other half; without it, a long walk held every worker and the UI's value scan or
  snapshot ran on one thread into its deadline. Absent or false: the walk takes all that is free, as
  before. A DLL older than the key ignores it. The DLL log says when a walk ran on fewer threads, and
  why ("a background walk takes at most half of what is free").
  It also marks the client process as a **background owner** (D2-1, below): what it holds is released
  when it leaves, and `pipe_clients` shows `"background": true` for its connections.
- **Holds and their owners (D2-1, build 3704+).** God mode, the three movement knobs, gravity direction,
  the two time lanes, fly, the foreground lock, the debug camera and each force-field job are one
  process-wide state each. The DLL records who holds each (`Voll::HoldLedger`): a client process, CE's
  mailbox, or none. After a command that changes a hold, an active hold is the caller's and one that is
  off is nobody's. An `invoke_function` of `ToggleDebugCamera`, `EnableDebugCamera` or
  `DisableDebugCamera` (any case) from a client that is not background changes the debug camera too
  (build 3716+), as the UI's Console panel runs it, and names its caller even when the camera is off
  after it: its toggle may still be queued behind a stalled game thread and turn the camera on later.
  A background client's is refused before it runs and changes no hold. CE's mailbox `INVOKE` and
  `INVOKE_BY_NAME` of those functions name CE, as its `SET_DEBUG_CAMERA` does, unless another writer
  holds the camera's lock at that moment: the invoke then runs unrecorded rather than wait. A toggle in
  the game's own console reaches no ledger.
  - **`"if_free": true`** (bool, optional, on any of those commands): refuse when the hold is active and
    anyone else holds it -- an active hold with no recorded owner counts as someone else's. The answer is
    `ok: true` with `"code": -20`, `"hold"` (its name) and `"holder"` (below); nothing changes. The check
    and the change run under the hold's own lock, which the mailbox takes too, so no other writer slips
    between them.
  - **What a background client holds ends with it:** when its process's last connection closes, the DLL
    releases each hold the ledger still names it for (god mode off, a knob or lane reset, fly off, the
    lock off, the debug camera off, the force-field job removed). A foreground client's holds outlive it.
  - `get_holds` (below) lists them all.

-----

## Commands (UI → DLL)

### Initialization & Info

```jsonc
// Initialize — returns UE version; DLL runs AOB scans internally on startup
{ "id": 1, "cmd": "init" }

// Get global pointer addresses
{ "id": 2, "cmd": "get_pointers" }

// Force the engine version (411..509; 0 = back to Auto); persist (default true) saves it per game build.
{ "id": 2, "cmd": "set_ue_version_override", "version": 427, "persist": true }

// Game-thread call timeout, 100..600000 ms (0 = the 5000 ms default); persist as above.
{ "id": 2, "cmd": "set_invoke_timeout", "timeout_ms": 15000, "persist": false }

// The live engine object (UGameEngine or a subclass): found, addr, class, game_viewport_ok, game_instance_ok.
{ "id": 2, "cmd": "resolve_game_engine" }

// Get total object count
{ "id": 3, "cmd": "get_object_count" }

// Get dynamically-detected DynOff values (diagnostics)
{ "id": 4, "cmd": "get_offsets" }
```

Full contracts: [set_ue_version_override](pipe-commands.md#set_ue_version_override) ·
[set_invoke_timeout](pipe-commands.md#set_invoke_timeout) · [resolve_game_engine](pipe-commands.md#resolve_game_engine).

### Object Enumeration

```jsonc
// Paginated object list — advance by "scanned", not objects.length
{ "id": 5, "cmd": "get_object_list", "offset": 0, "limit": 200 }

// Single object detail: addr, name, full_name, class, class_addr, outer, outer_addr, and (build 3718+) template --
// "" for a world object, "class_default" or "template" (a class default's subobject, a Blueprint component template),
// Aura::TemplateOf's verdict; the MCP server's write_field refuses an instance with either.
{ "id": 6, "cmd": "get_object", "addr": "7FF123456789" }

// Find object by full path
{ "id": 7, "cmd": "find_object", "path": "/Game/BP_Player.BP_Player_C" }

// Reverse address lookup: given any address, find the containing UObject
{ "id": 8, "cmd": "find_by_address", "addr": "7FF123456789" }

// Reverse reference scan (Find Refs v3): who holds a UObject* pointing at addr?
// Covers direct Object/Class/Interface, Weak/Soft/Lazy, OptionalProperty<pointer>,
// Delegate / MulticastInline / MulticastDelegate, TArray of all of those,
// TMap<UObject*, V> / TMap<K, UObject*>, TSet<UObject*>. Excludes
// MulticastSparseDelegate (storage is external to the field).
{ "id": 30, "cmd": "find_refs_to_uobject", "addr": "7FF123456789", "max_results": 32 }

// Forward path search ("Locate in GWorld"): shortest pointer chain GWorld → target.
{ "id": 31, "cmd": "find_path_from_gworld", "target": "7FF123456789", "object_addr": "7FF123456789", "max_depth": 5 }

// Related-object graph ("Related Objects" panel): an object's class/outer, its
// Controller<->Pawn counterpart, and the sub-objects it OWNS (components, GAS
// AbilitySystemComponent → AttributeSets). Forward owned walk up to depth 3.
{ "id": 32, "cmd": "get_related_objects", "addr": "7FF123456789", "max_results": 128 }

// Current-target auto-detect ("Related Objects" Phase 2, Edel): resolve
// GWorld → PlayerController → Pawn and return a ranked list of candidate
// "current target" actors (best-first; top is the auto-pick).
{ "id": 33, "cmd": "get_current_target", "max_candidates": 8 }
```

### Class & Instance Walking

```jsonc
// Walk all FFields of a UClass (static schema, no instance required)
{ "id": 9, "cmd": "walk_class", "addr": "7FF123456789" }

// Many walk_class calls in one round trip: "classes", one walk_class "class" object per addr, in order.
{ "id": 9, "cmd": "walk_class_batch", "addrs": ["0x7FF6A0012340", "0x7FF6A0056780"] }

// Walk all UFunctions of a UClass (returns signatures + struct sub-field layouts)
{ "id": 20, "cmd": "walk_functions", "addr": "7FF123456789" }

// Every UFunction of every class, flat, without parameters.
{ "id": 20, "cmd": "list_all_functions", "game_only": true, "limit": 100000 }

// The properties one UFunction reads or writes: from its bytecode (script function) or by disassembling its
// native code (heuristic).
{ "id": 20, "cmd": "walk_function_props", "func_addr": "0x1B2C3D40" }

// A Blueprint function's bytecode, one statement a line: its text, its jump target, the functions it calls, and in an
// event graph the events it can be reached from.
{ "id": 20, "cmd": "walk_function_script", "func_addr": "0x1B2C3D40", "first": 0, "limit": 5000 }

// A native UFunction's code entry (UFunction::Func), for CE's disassembler; func_addr is echoed as sent.
{ "id": 20, "cmd": "get_function_code_addr", "func_addr": "0x1B2C3D40" }

// The UFunctions whose script bytecode references a property (native functions are never found).
{ "id": 20, "cmd": "find_property_xrefs", "prop_addr": "0x1F2A3B4C5D0", "game_only": true }

// The UFunctions that take a class or struct as a direct parameter or return value (reflection: natives included).
{ "id": 20, "cmd": "find_functions_by_class", "class_addr": "0x1F2A3B4C000" }

// Walk live field values of a UObject instance
// class_addr is optional (auto-resolved from UObject::ClassPrivate)
// array_limit: max inline elements per array, map and set (default 64, clamped 1..16384)
// preview_limit: max struct members in a struct field's preview `value` text (0=none, default 2, clamped 0..6)
{ "id": 10, "cmd": "walk_instance", "addr": "7FF123456789" }
{ "id": 10, "cmd": "walk_instance", "addr": "7FF123456789", "class_addr": "7FF...", "preview_limit": 2 }

// Walk GWorld → PersistentLevel → Actors. Optional: addr (a UWorld to walk instead of GWorld's),
// limit (most actors listed, default 200).
{ "id": 11, "cmd": "walk_world" }

// Find all instances of a class by name. `limit` (default 500, clamped 1..50000)
// caps the RETURNED list; the GObjects scan is always exhaustive. `name_filter` (optional)
// also matches the object name (case-insensitive substring; with class_name, both must match;
// one of the two is required). `exclude_classes`
// (optional) skips those classes server-side BEFORE the cap (the class-noise
// filter), so a wanted instance that today sits past the cap survives once the
// noise classes ahead of it are excluded.
{ "id": 12, "cmd": "find_instances", "class_name": "BP_Player_C", "limit": 5000, "exact_match": false, "newest_first": false, "exclude_classes": ["StaticMeshActor", "NiagaraActor"] }

// One LIVE object of a class or of a subclass -- never a template -- or none: the object to open
// or to search a path from. [MAINWINDOW-NAVIGATE-EXACT-NAME]
{ "id": 12, "cmd": "find_live_instance", "class_name": "PlayerController" }

// Every object whose Outer is this one: what it owns, whether or not a field points there. [LW-OWNED-OBJECTS]
{ "id": 12, "cmd": "find_objects_with_outer", "addr": "0x7FEDFBFB6C00", "limit": 1000 }
```

Full contracts of the commands with no section of their own below: [walk_class_batch](pipe-commands.md#walk_class_batch) ·
[list_all_functions](pipe-commands.md#list_all_functions) · [walk_function_props](pipe-commands.md#walk_function_props) ·
[get_function_code_addr](pipe-commands.md#get_function_code_addr) · [find_property_xrefs](pipe-commands.md#find_property_xrefs) ·
[find_functions_by_class](pipe-commands.md#find_functions_by_class).

### Array Reading

```jsonc
// Read array elements (paginated) — Phase B+ for scalar/pointer/struct arrays
{
  "id": 13, "cmd": "read_array_elements",
  "addr": "7FF6BB123000",         // UObject instance address
  "field_offset": 256,             // byte offset of the TArray field within the instance
  "inner_addr": "7FF601234560",   // FProperty* of the inner element type
  "inner_type": "FloatProperty",
  "elem_size": 4,
  "offset": 0,                    // pagination start
  "limit": 64                     // max elements to return
}
```

### Memory Access

```jsonc
// Read raw memory (returns continuous uppercase hex, no spaces; size 1..65536, default 256)
{ "id": 14, "cmd": "read_mem", "addr": "7FF123456789", "size": 256 }

// Write raw memory
{ "id": 15, "cmd": "write_mem", "addr": "7FF123456789", "bytes": "3F800000" }

// Subscribe to address for periodic push (Live Watch). Reply data: { "interval_ms": N } (the interval in force,
// floor 50). Errors: at most 32 watches per connection and 64 in all.
{ "id": 16, "cmd": "watch", "addr": "7FF123456789", "size": 4, "interval_ms": 500 }

// Unsubscribe. Reply data: { "stopped": bool } -- false when THIS connection watches nothing there.
{ "id": 17, "cmd": "unwatch", "addr": "7FF123456789" }
```

A watch is the **connection's that asked** ([PIPE-PER-PROCESS-2026-11-06] Stage C): two connections watching one
address each get their own, another connection's `unwatch` cannot stop it, and a connection's watches end when it
disconnects. A second `watch` of the same address on the same connection replaces the first (new size and interval).

### Search & Enumeration

```jsonc
// Global keyword object search. "query" is space=AND — each whitespace-separated
// term must match the object name OR the class name (case-insensitive). Optional
// "instances_only": true (default false) hides the reflection/type layer (UClass,
// UFunction, UScriptStruct, UEnum, UPackage, UE4 FooProperty) so only live instances
// return. Response adds "truncated": true when the "limit" cap was hit.
{ "id": 19, "cmd": "search_objects", "query": "BP_ Enemy", "limit": 5000, "instances_only": true }

// Search properties by name across all classes.
// Optional "deep": true (default false) also descends into nested struct members
// + struct-typed container elements (TArray/TSet<FStruct>, TMap<K,FStruct>); such
// matches set "is_nested": true and carry a dotted path in "prop_name"
// (e.g. SaveSlotList[].MsTuneData.GP).
//
// Each match may carry "bool_mask" (uint8): the FBoolProperty FieldMask, i.e. the
// single bit this bool owns inside the byte at "prop_offset". EMITTED ONLY when
// non-zero, and the DLL only sets it after reading FieldSize == 1 with a
// single-bit mask — so its PRESENCE means "packed bitfield (`uint8 bFoo:1`, up to
// 8 per byte)" and its ABSENCE means "native bool, owns its whole byte". Because
// it is only reported for a FieldSize == 1 property, the bit is always in the byte
// at "prop_offset"; there is no ByteOffset to accompany it. Populated during the
// class field walk, so it is present on the batch (no-preview) path too.
// A client that writes a bool MUST do a masked read-modify-write when this is
// present — stamping the whole byte clobbers up to 7 sibling bools and, unless the
// mask is 0x01, never sets the intended one. (audit #5 AA1)
{ "id": 20, "cmd": "search_properties", "query": "Health", "limit": 100, "deep": false }

// The same search for several names in one class walk, results grouped per query in "per_query"
// (no previews, no deep). Its `limit` (default 200) is PER QUERY and not clamped. Reply: per_query[] =
// { query, results, match_count, truncated }, plus query_count, total, scanned_classes, scanned_objects, aborted.
{ "id": 20, "cmd": "search_properties_batch", "queries": ["Health", "Gold", "Ammo"], "limit": 200 }

// List all classes (UClass objects). Response adds "truncated": true when more qualifying
// classes exist than "limit" — the list is then a PAGE, not the pool. The walk itself runs
// to the end of GObjects either way; "limit" bounds only the rows built. Callers that
// resolve a class BY NAME out of it must surface this: a class past the cap is otherwise
// indistinguishable from one that does not exist, which is what made the UI report
// "Class X not found" about a class it was displaying (audit #5 X2).
// "total_classes" counts every qualifying class in the whole array, those past "limit"
// included, so on a truncated walk it is larger than "total".
{ "id": 21, "cmd": "list_classes", "limit": 500 }

// List all enum definitions: every native UEnum AND every Blueprint UserDefinedEnum (a
// Blueprint struct's member can be typed by one), never a class-default object such as
// Default__Enum / Default__UserDefinedEnum. [USMAP-UDE-MISSING]
{ "id": 22, "cmd": "list_enums" }
```

`search_properties_batch` in full: [pipe-commands.md](pipe-commands.md#search_properties_batch).

### DataTable

```jsonc
// Walk DataTable rows (RowMap probe, returns row keys + addresses). Optional: offset (first row,
// default 0) and limit (rows, default 64, not clamped).
{ "id": 23, "cmd": "walk_datatable_rows", "addr": "7FF123456789", "offset": 0, "limit": 64 }
// → { "row_count", "row_map_offset", "row_struct_addr", "row_struct_name", "fname_size", "stride",
//      "rows": [ { ..., "fields": [ ... ] } ],
//      "enum_names_failed"? }   // from build 3673: true when UEnum::Names was never found, so the rows' enum
//                               // fields carry no entries -- as a walk reply says it. [CEXPORT-ENUMNAMES-NOTE]
```

### Rescan & Scan Control

```jsonc
// Trigger background rescan of global pointers (non-blocking)
{ "id": 24, "cmd": "rescan" }

// Query rescan progress
{ "id": 25, "cmd": "rescan_status" }

// Apply rescanned pointers (fills a GObjects / GWorld of 0, or replaces a GObjects that reads no objects)
{ "id": 26, "cmd": "apply_rescan" }

// Trigger full re-initialization (proxy DLL deferred scan)
{ "id": 27, "cmd": "trigger_scan" }

// Query scan progress feedback
{ "id": 28, "cmd": "scan_status" }
```

`trigger_scan` and `rescan` each start **one background job at a time** ([PIPE-PER-PROCESS-2026-11-06] Stage C):
- The reply carries `started`. When another client's job is already running, it is `ok` with `"started": false,
  "in_progress": true` (and `rescan` echoes what that job looks for in `scanning_gobjects` / `scanning_gworld`) --
  not an error: the job's result is the process's, and `scan_status` / `rescan_status` report it to every client.
- The job keeps running when the client that started it disconnects, and another client's death no longer cancels
  it; only Stop / shutdown does.
- `scan_status` sets `scanned: true` only when the scan initialized the engine; a scan Stop cancelled is not scanned.
  It adds `applying` (additive, [MCP-READY-DURING-APPLY]): true while an init or an `apply_rescan` settles the pool
  outside a scan job, when `get_pointers`' object count may be a candidate's. The MCP server reads it as still running.
- `rescan` refuses while a scan or an init is still running, since what it looks for is decided from the pointers that
  scan has not finished publishing.
- `rescan_status` adds `cancelled` (additive) once the run is over: true when Stop cut the sweep short, so its
  "not found" is unknown rather than a result.

**What `rescan` looks for** ([RESCAN-DECOY-REINIT], `Genau::PlanRescan`): a GObjects of 0 (the first .data hit, as
before); a GObjects that is published but reads no objects (0 or negative count), when GNames is up -- reply
`"replacing": true`; a GWorld of 0, only over a pool that reads objects. Nothing to look for answers
`"message": "All scannable pointers already found"`. The decision and the job's start take the init lock: `rescan`
refuses while a scan or an apply runs ("A scan is still running -- wait for it to finish"), and while another
command holds the lock for a moment ("The engine state is being settled by another command -- try again").

- A **replace** sweep never offers the published GObjects (inline or through a pointer) and collects up to 64
  distinct addresses instead of stopping at the first. `rescan_status` adds `gobjects_candidates` (how many) and
  `replacing`; `gobjects_addr` stays the first hit, which a replace need not keep.
- **`apply_rescan`** finishes once begun (a client that drops mid-apply does not cut it short; shutdown does). Under the
  init fence it scores the published pointer and the candidates -- the largest array whose first slots resolve at
  least two names, densely (at most two non-null slots read per name: a master's head is its CoreUObject core) -- and,
  when one qualifies, re-runs what the decoy's session derived from
  an empty pool, in UE5_Init's order: the offsets probe (from the version before init's structural climb), the GEngine
  second pass, the version ladder, with the pool-sampled detections reset (FunctionFlags vote, UFunction::Func, UEnum
  names, the validated layout probes, compact sets, the soft / lazy envelopes, UClass::Interfaces). After the fence it
  runs init's GWorld check -- also after a fill that made the pool readable, which init skipped the same way -- and,
  after a replacement, points the hint cache's GObjects method at `data_heuristic`. A fill resets UFunction::Func and
  UEnum names too (an empty pool latched them). A job's candidates are used once. The apply can hold the CE mailbox
  for the scoring and the probe.
- Reply keys added (additive): `gobjects_outcome` -- `filled`, `replaced`, `reinit_in_place` (the published pointer
  reads objects now), `none_qualified`, `aborted` (shutdown), `already_applied`, `changed` (GObjects moved or reads
  objects since the job), `cancelled` (a cut-short sweep), `not_sought`; `gobjects_method`, `gworld_method`,
  `gobjects_candidates_scored` (replace only: how many candidates' names were sampled), `gworld_recovered`.
- `set_ue_version_override` also refuses while an init or an apply holds the init lock ("A scan is still running --
  wait for it to finish", or the "being settled" text when another command holds it for a moment).

### CE Export

```jsonc
// Get a CE pointer chain for an instance; field_offset (default 0) is the field's offset in the object
// (the "field" entry of ce_offsets below)
{ "id": 18, "cmd": "get_ce_pointer_info", "addr": "7FF123456789", "field_offset": 64 }
```

### UFunction Invocation

```jsonc
// Invoke ProcessEvent via pipe (bypasses CE executeCodeEx)
{ "id": 42, "cmd": "invoke_function", "func_name": "Attack", "instance_addr": "0x7FF...", "parms_size": 16, "params_hex": "3F800000" }
```

### Debug Camera (robust force on/off)

Shared by the Console panel (here) and CE Lua (`setDebugCamera` export). All logic — two-hop state read, ToggleDebugCamera invoke, and controller-swap fallback for Shipping builds that strip `DisableDebugCamera` — lives in the DLL (`UE5_GetDebugCameraState` / `UE5_SetDebugCamera`). `state`: `1` = ON, `0` = OFF, `-1` = unknown/error
(a state that did not read, or a toggle that failed). With no live CheatManager (the Debug Camera's own never counts)
the read lands on its class default object and answers `0` or `1`, never `-1`: OFF, unless a Debug Camera controller
is already active, which reads ON. `set_debug_camera` only:

- `-5`: the toggle timed out on the game thread and stays QUEUED. A queued ON will still run, so do not re-send it; a
  queued OFF does not turn the camera off on stock UE 4.18-5.7, so send OFF again once the game responds.
  `[W3-DEBUGCAM-QUEUED]`
- `-6`: NOT SENT, because an earlier toggle of the other direction is still queued; send again once the game responds.
  `[DBGCAM-OFF-OVER-QUEUED-ON]`
- `[D2-3-INVOKE]` (build 3706+): a `-5` for the same direction tells a client the queued toggle is its own -- and a
  foreground client (the UI, CE) that joins another client's queued toggle that way takes it over: it holds the camera,
  and the first sender's session end does not drop it. Only an `if_free` request (the MCP server's) can also get, as
  `ok:true` replies: `state` `-25` with `code` `-20`, `hold: "invoke_queue"` and the `holder` (another client's
  game-thread call is outstanding; nothing sent), or `state` and `code` `-27` (the ProcessEvent hook is down; nothing
  sent).
- `-17` (from build 3682): an ON NOT SENT, because no CheatManager is live (UE 5 compiles it out of Shipping by
  default) and ToggleDebugCamera does nothing on its class default object (4.20+; undefined behaviour on 4.18/4.19).
  Answered at once, with no game-thread call.
  An OFF is never refused: with no live CheatManager it switches the controller back by hand. `[DEBUGCAM-FORCEON-CDO]`

```jsonc
// Read live state
{ "id": 50, "cmd": "get_debug_camera_state" }
// → { "ok": true, "state": 1 }

// Force ON (enable:true) / OFF (enable:false); idempotent
{ "id": 51, "cmd": "set_debug_camera", "enable": false }
// → { "ok": true, "state": 0 }
```

`nonstatic_on_template` (builds 3676-3681 only) was a WARNING beside `state`: the toggle targets the CheatManager's class
default object -- no live CheatManager, usual in a Shipping build -- where it does nothing. It was set only when the
toggle THIS call sent ran or was queued to run; a re-send answered by a toggle already queued was false. From build
3682 that toggle is never sent (`-17` above), and the key is absent; absent also means a DLL older than 3676. Those
builds' mailbox CMD_SET_DEBUG_CAMERA published the same thing as `INV_OUT_NONSTATIC_ON_TEMPLATE` in cmdOutFlags
(contract 7); a newer one leaves the word 0. `[INVOKE-NONSTATIC-ON-CDO]`

### Value Search (build 738 + Phase 2 build 757)

CE-style First Scan / Next Scan workflow over UPROPERTY fields. Three commands form a session: `begin_value_scan` opens, `refine_value_scan` narrows, `end_value_scan` closes. Sessions auto-expire after 5 min idle.

A session is the **connection's that began it** ([PIPE-PER-PROCESS-2026-11-06] Stage C, value and group scans alike): to any other connection its `session_id` names nothing, and every command on it answers `session_not_found`. The 5-minute idle sweep runs on that connection's own activity and reaps only its sessions; the connection's disconnect drops them; and a connection keeps at most 8 sessions of each kind, a Begin past that dropping its least recently used. Keep a session's commands on one connection (the UI keeps them all on its bulk lane).

```jsonc
// First Scan — open a new session, return enriched candidates.
// data_type: Int8/Int16/Int32/Int64/UInt8/UInt16/UInt32/UInt64/Float/Double/Bool
//          | FString/FName/FText           (Phase 2A — case-insensitive default)
//          | FVector/FRotator/FTransform   (Phase 2B — FTransform reserved, 0 hits; an FVector scan finds <Field>.Translation)
// scan_type for numeric/vector: Exact/Bigger/Smaller/Between
// scan_type for string:         Exact/Contains/StartsWith/EndsWith
// value:    string-encoded target (e.g. "100", "3.14", "true", "Engine", "100,200,300" CSV for vectors)
// value2:   second target for Between (numeric/vector only)
// rounding_mode: "Round"(default)/"Trunc"/"Ceil" — how a float/double value is reduced
//          to the integer the game DISPLAYS before compare (Round=half-away, Trunc=toward
//          zero, Ceil=up); also coerces a FRACTIONAL target/bound on an integer field.
//          Omitted when "Round". Replaced the old float ± "tolerance" (build 1672).
// case_sensitive: string types only — omitted unless true (CE-style default is insensitive)
// parallel: omitted unless false. false forces a single-threaded GObjects walk
//           (slower, but avoids the burst of concurrent cross-thread reads some
//           games' anti-tamper flags). First Scan only — refine is always serial.
// batch_read: omitted unless false. false forces one SEH read per field instead
//           of one per-object body read (the DLL default, which is faster — fewer
//           reads + better locality, with automatic per-field fallback).
{
  "id": 50, "cmd": "begin_value_scan",
  "data_type": "FString",
  "scan_type": "Contains",
  "value":     "Engine",
  "game_only": true,
  "max_results": 50000,
  "case_sensitive": false,      // optional, string types only
  "parallel": false,            // optional, default true (omitted when parallel)
  "batch_read": false,          // optional, default true (omitted when batching)
  "native_c": true,             // optional (P1), default false; see below
  "native_align": 4,            // optional (P1), stride 1/2/4/8, default 4
  "newest_first": true,         // optional (P1), default false; see below
  "deadline_ms": 30000          // optional, default 15000; see below
}

// Next Scan — refine candidates in an open session.
// scan_type may switch between targeted (Exact/Contains/...) and prev-value
// (Changed/Unchanged/Increased/Decreased). value/value2 omitted for prev-value types.
{
  "id": 51, "cmd": "refine_value_scan",
  "session_id": 1234,
  "scan_type":  "Decreased"
}

// Window query — one page of the session, filtered and sorted server-side; reads no game memory.
{ "id": 53, "cmd": "query_candidates", "session_id": 1234, "offset": 0, "limit": 100,
  "filter": "health", "sort_key": "value", "sort_desc": true }

// End — drop the session. Idempotent (returns ok=true even when already expired).
{ "id": 52, "cmd": "end_value_scan", "session_id": 1234 }
```

`query_candidates` in full (keys, sort keys, reply): [pipe-commands.md](pipe-commands.md#query_candidates).

**Wire-shape contract** (locked by tests):
- `rounding_mode` is attached only when **not** `"Round"` (the default). When absent the DLL applies Round, so pre-build-1672 clients (no field) keep the historical half-away behavior. Per-slot on group scans; top-level on single. The old float `tolerance` field is gone — value/group scans no longer carry it.
- `case_sensitive` is attached only when true AND the data type is FString/FName/FText.
- `parallel` is attached only when **false** (the DLL default is true / full parallel). `false` caps the GObjects walk to one worker thread; the UI exposes it as the default-ON "Parallel scan" toggle for anti-tamper-sensitive games.
- `batch_read` is attached only when **false** (DLL default true). `false` forces one SEH read per field; default batches each object's fixed-width leaf fields into a single body read (per-thread reused buffer, span-capped, with per-field fallback on fault). Strings + container data are always read directly. UI = default-ON "Batch read" toggle.
- `(data_type, scan_type)` combinations are validated server-side by `IsScanTypeValidFor` — `FString + Bigger` or `Int32 + Contains` return an explicit error rather than running with garbage semantics.
- `deep` (build 1283) is attached only when **true** (default off). It forces the recursive deep-container leaf pass on every class — reaching values buried inside deeply-nested containers (struct arrays, struct-valued maps, nested `TArray`/`TSet`) that the auto `needsDeepWalk` heuristic doesn't flag. Heavier per object; the UI exposes it as the default-OFF "Deep" toggle.
- `native_c` (P1, Native-C value scan) is attached only when **true** (default off). It additionally scans each object's **unmanaged holes** — the byte ranges within `[UObject header, class PropertiesSize)` that no UPROPERTY covers — for the requested value at the user's width, so native (non-UPROPERTY) C++ members (HP/MP) are findable. Numeric/multi-numeric data types only (a no-op for string/vector/bool). `native_align` (default 4, values 1/2/4/8) is the stride for sliding within each hole. Matching candidates carry `is_native_c: true` + `guessed_type` (the interpreted width, e.g. `"Int32"`). Intentionally noisy on first scan — pair with `newest_first` + Next-Scan refine. See [native-c-value-scan-spec.md](native-c-value-scan-spec.md).
- `newest_first` (P1) is attached only when **true** (default off). It walks GObjects high-index-first so that when results hit `max_results` the survivors are the most-recently-allocated instances (a just-spawned pawn) rather than low-index CDOs/templates. Applies to the whole scan (reflected + native); affects only which matches survive truncation. The UI auto-checks it when `native_c` is enabled (the user can uncheck it).
- `deadline_ms` (scan wall-clock budget) is attached only when **≠ 15000** (the DLL default). When the GObjects walk exceeds it the scan bails early, sets `deadline_hit: true`, and returns whatever matched so far. The DLL clamps the value to **[1000, 300000]** ms. The UI exposes it as the Value Search "Timeout" slider (10–60 s); raise it for huge games (400K+ objects) that keep hitting the deadline. Applies to `begin_value_scan` and `begin_group_scan`; refine re-reads only the existing candidates and is unaffected. Older DLLs that don't read the field simply use the fixed 15 s.
- **Class-noise filter (P2, server-side).** Because the candidate set is windowed (the DLL owns it, the UI sees one page), the class-distinct "noise picker" runs server-side:
  - `begin_value_scan` / `refine_value_scan` / `begin_group_scan` / `refine_group_scan` responses carry **`class_histogram`** — a Top-40 array `[{ "class_name": "...", "count": N }, …]` tallied over the **FULL session** (pre-filter, pre-exclude; sorted count-desc, name-asc) — plus **`class_distinct`** (the true distinct-class count, ≥ the array length when capped). For group scans the bucket is the candidate's **object-level class** (the first non-empty slot's match class — NOT per-slot `owner_class`). Refine recomputes it over the pruned survivor set. The UI's "Class filter" picker is built from this; older DLLs that omit it just show no picker.
  - `query_candidates` / `query_group_candidates` accept **`exclude_classes`** — a string array of class names to hide. Attached only when **non-empty** (omitted = no exclusion, so the common page stays byte-identical for the view cache). The DLL skips candidates whose owning class (group: object-level class) is in the set when building the ordered view, so `filtered_total` reflects post-filter **and** post-exclude. The exclusion is reversible (it never prunes the session) and folds into the per-session view cache key, so toggling re-windows without a re-scan.

#### `detect_noise_classes` (P3, opt-in safe auto-detect)

Classifies a set of class names as engine/system "noise" so the class-noise picker's **Auto-detect** button can pre-tick them. Shared by every panel that hosts the picker (Instance / Interesting Funcs+Props / Property Search / Value Search). Pre-tick only — the UI never auto-prunes, and the picks are reversible.

```jsonc
{ "id": 70, "cmd": "detect_noise_classes",
  "class_names": ["WBP_HUD_C", "BP_Enemy_C", "SoundCue", "Texture2D"] }
// → { "ok": true, "classes": [
//      { "class_name": "WBP_HUD_C",  "is_noise": true,  "reason": "engine base class" },
//      { "class_name": "BP_Enemy_C", "is_noise": false, "reason": "" },
//      { "class_name": "SoundCue",   "is_noise": true,  "reason": "engine base class" },
//      { "class_name": "Texture2D",  "is_noise": true,  "reason": "engine package" } ] }
```

A class is `is_noise: true` **only** by safe-by-construction rules: (a) it lives in an engine package (`Aura::IsEnginePackage` on the class full path — `/Script/Engine`, `/UMG`, `/Slate`, `/Niagara`, `/AudioMixer`, …), or (b) its super-chain reaches a pure-engine **leaf base** that structurally cannot hold gameplay save data — `Widget`/`UserWidget`, `SoundBase`, `Texture`, `MaterialInterface`, `ParticleSystem`, `NiagaraSystem`, `AnimInstance`. It **never** uses class-name substrings and **never** flags `ActorComponent` descendants (gameplay HP/MP lives there) — both documented hard bans. One GObjects pass resolves the names to UClasses (metaclass-gated, de-duped); unresolved names come back `is_noise:false`. An empty or missing `class_names` returns `classes: []`; the C# client omits the call entirely in that case.

### Multiple Values Group Scan (build 1276)

Object-aware "group scan": find objects (blocks) that **simultaneously** hold ALL of N values (2..4) at **distinct** numeric-property offsets, in any order (the object/schema-aware analogue of Cheat Engine's Group Scan). Far more selective than N separate single-value scans — matching e.g. Str + Def + Dex narrows thousands of hits to a handful. A separate session family (`GroupSessionManager`, same 5-min idle expiry). Each slot is a `NumericNoByte`/`NumericAll` match over direct numeric properties (+ one-level StructProperty descent; deep containers via `deep`). P2 (build 1296): each slot carries its own `scan_type` — see below. Numeric containers + GAS attribute-component cross-object reach are later phases.

```jsonc
// First Scan — open a group session. `values` carries 2..4 slots; each slot's
// data_type defaults to "NumericNoByte" (fans out over int16/int32/int64/float/
// double widths) and may be "NumericAll" (adds 1-byte). scan_type (P2, default
// "Exact") is a first-scan targeted predicate: Exact / Bigger / Smaller / Between.
// Between carries an upper bound in `value2` (the bounded-unknown entry point —
// e.g. an HP bar you know is in [1,100] but whose exact value you don't).
{
  "id": 60, "cmd": "begin_group_scan",
  "game_only": true, "max_results": 50000, "page_size": 1000,
  "deadline_ms": 30000,                                 // optional, default 15000 (clamp 1000..300000); see begin_value_scan
  "deep": false,                                        // optional (build 1283); see below
  "cross_object": false,                                // optional (P4, build 1303); see below
  "native_c": false,                                    // optional (P2): fold each object's
                                                        //   unmanaged-hole leaves into its block —
                                                        //   object block only, <=64 raw leaves/obj,
                                                        //   stride 4, slot-width union. Matching slots
                                                        //   carry is_native_c + guessed_type. Noisy on
                                                        //   first scan; prefer distinctive values.
  "values": [
    { "value": "24", "data_type": "NumericNoByte" },
    { "value": "10", "scan_type": "Bigger" },           // scan_type optional -> "Exact"
    { "value": "1",  "scan_type": "Between", "value2": "100" },  // 1 <= leaf <= 100
    { "value": "8"  }
  ]
}
// `deep` (default off): also treat each numeric CONTAINER as its own block — a
// numeric TArray/TSet's elements, or each struct-array/map element's inner numeric
// fields — and match the group WITHIN one array/element. Finds groups hidden in
// deeply-nested containers (e.g. SaveSlotList[1].MsTuneData.MsTunes[0].
// WeaponTuneList[0].Tunes[N]). Attached only when true. A deep candidate's slot
// `field_name` is the fully-indexed path and `addr` is the absolute element address.
//
// `cross_object` (P4, default off): also fold the numeric leaves of the sub-objects
// each actor OWNS into the actor's block (a bounded 2-level owned BFS: depth 1 =
// components, depth 2 = a GAS ASC's SpawnedAttributes -> UAttributeSet), so a group
// whose values are split across {actor, components, attribute sets} is found.
// Ownership-gated (the sub-object's Outer must chain back to the actor); selectivity
// is the value AND, not a class-name filter. A cross-object slot's `field_name` is
// the path (e.g. "HealthComp.CurrentHealth"), `owner_addr` is the owning sub-object,
// and `owner_class` (P4 inc 2) is that sub-object's class (drives the Pivot handoff).

// Next Scan — re-target every slot (count MUST match the first scan). Survivors
// are objects where every slot still matches at a distinct offset; the per-slot
// matched-offset list narrows toward a single "locked" offset. P2: each slot's
// scan_type may be a targeted type (Exact/Bigger/Smaller, with a new value, or
// Between with value+value2) OR a prev-value type (Changed/Unchanged/Increased/
// Decreased) — those compare each located leaf against ITS value from the previous
// round and need no value. Substring predicates are rejected. (data_type is fixed.)
{ "id": 61, "cmd": "refine_group_scan", "session_id": 99,
  "values": [ {"value":"24"}, {"scan_type":"Increased"}, {"value":"1","scan_type":"Between","value2":"100"}, {"scan_type":"Unchanged"} ] }

// Window query (server-side filter/sort/page over the OBJECT-level rows).
// sort_key: "" / "scan" / "class" / "instance" / "index" / "value" (first slot) / "offset" (first slot).
// "addr" / "address", "field" and "type" are accepted too (query_candidates' keys) but keep scan order here.
// `filter` is SPACE = AND (build 2719): whitespace-separated terms are ANDed, each may
// match a different field (class / instance / field name / value). This is also how a
// caller asks for a SPECIFIC pairing — "tickcount frozenint" both keeps the candidate
// AND puts one named field in each slot's displayed witness. Before it, the filter was
// one substring, so a two-field request could not be expressed at all.
{ "id": 62, "cmd": "query_group_candidates", "session_id": 99,
  "offset": 0, "limit": 1000, "filter": "", "sort_key": "class", "sort_desc": false }

// End — drop the session (idempotent).
{ "id": 63, "cmd": "end_group_scan", "session_id": 99 }
```

**`per_slot_cap_hit` / `per_slot_cap` (build 3266)** — on the responses to **all three** of
`begin_group_scan`, `refine_group_scan` and `query_group_candidates`.

- `per_slot_cap_hit` (bool): at least one block had MORE leaves satisfying a slot than the cap
  kept, so that slot's witness list — the `(+N)` annotation, the `query_group_slot_leaves`
  answer, and what a later prev-value refine can re-read — is a **page**, not the whole match.
- `per_slot_cap` (int): the cap the DLL actually applied, **after** its own 8–4096 clamp. The
  client cannot derive it: `per_slot_cap` is omitted from the request when it equals the UI
  default, so the request does not name the number the server used.

Both are **inherited by the session**, not recomputed: a refine prunes the stored pool and never
re-runs the matcher, and a window query is a pure projection, so a truncation that happened at
`begin` is invisible to either unless it is carried. Absent on an older DLL ⇒ parse as `false`/`0`
("no evidence of truncation"), which is the only claim a missing key supports.

*Why it exists:* this is a different fact from `deadline_hit`, and it is the one that explains the
report class this area keeps producing. `deadline_hit` bounds how many **objects** were examined;
`per_slot_cap_hit` bounds how many **witnesses** an examined object kept — so the result set is
complete while a slot's field list is not. `Orden::MatchGroup` has always computed it and
`ScanForValueGroup` only ever wrote it to `LOG_WARN`, where no user could see it (audit #5 AE13).

#### `query_group_slot_leaves` (build 2719) — name the fields a row cannot show

A candidate usually satisfies the group in **many** ways at once, and a row displays exactly **one** assignment (see `match_count` below). Every other matching field existed on the wire only as a raw integer inside `matched_offsets`, and an integer cannot tell anyone that offset `1308` is `FrozenInt` — so correctly-matched fields were repeatedly read as misses. This names them.

```jsonc
{ "id": 64, "cmd": "query_group_slot_leaves", "session_id": 99,
  "instance_addr": "0x112FBCB4600",  // the candidate's owning UObject
  "slot_index": 1,                   // 0-based; which value's kept fields to name
  "leaf_addr": "0x112FBCB4B04",      // optional tie-breaker — SEND IT (see below)
  "offset": 0, "limit": 4096 }       // optional; server ceiling 4096
// → { "ok": true, "session_id": 99, "instance_addr": "0x112FBCB4600", "slot_index": 1,
//     "total": 36, "offset": 0, "count": 36,
//     "leaves": [ { "field_name": "FrozenInt", "field_offset": 1308,
//                   "field_type": "IntProperty", "bool_field_mask": 255,
//                   "leaf_value": "424242", "addr": "0x112FBCB4B1C",
//                   "owner_addr": "0x112FBCB4600", "owner_class": "DumperTestActor" }, … ] }
```

- Each element is emitted by the **same encoder** as the row's representative leaf inside `candidates[].slots[]`, so the two can never disagree about a field's name, value or address.
- **Ordered: the object's OWN declared fields first**, inherited/struct-nested after (`Radar::OrderGroupSlotLeaves`, stable within each tier so scan order survives). Leaves are collected base-class-first, so without this an actor's list opens with `PrimaryActorTick.*` / `InitialLifeSpan` / `CustomTimeDilation` / `AttachmentReplication.*` and the field the user came for sits thirty rows down.
- **On demand only.** A page carries up to `limit` (default 1000) candidates × N slots × `per_slot_cap` (up to 4096) leaves; inlining them is a non-starter. Because the request ceiling equals `per_slot_cap`'s maximum, a slot's whole list always fits in one response — `offset` / `limit` are a server-side bound, not a paging protocol the client must loop.
- **`leaf_addr` matters with `deep`.** One UObject owns one candidate *per container block* and they share an instance address, so `instance_addr` alone is ambiguous and the server would answer with whichever block it met first. Send the displayed leaf's `addr`; a leaf address belongs to exactly one block. (A candidate *index* would not work — `refine_group_scan` rebuilds the candidate vector.) Omitted ⇒ first match wins. If the hint matches nothing the row is stale (a refine dropped that leaf): with a single candidate at that address the fallback is exact, but where several share it the server returns **`stale_leaf_addr`** rather than guessing — re-query the row and retry.
- Errors: `session_not_found`, `candidate_not_found`, `stale_leaf_addr`, `slot_index out of range`, plus the malformed-argument cases.
- No game memory is read: every field is already resident in the session. The query does not rebuild or invalidate the cached ordered view.
- UI: the **All fields** button in the group row's expanded details (Value Search → Group mode).

A group candidate is **object-level** with nested per-slot matches:

```jsonc
{
  "instance_addr": "7FF6..A0", "instance_index": 12345, "instance_name": "BP_PlayerStats_C_0",
  "class_name": "BP_PlayerStats_C", "defining_class_name": "...",
  "slots": [
    { "slot_index": 0, "value": "24", "scan_type": "Exact",
      "field_name": "Str", "field_offset": 32, "field_type": "IntProperty",
      "bool_field_mask": 255, "leaf_value": "24", "addr": "7FF6..C0",
      "owner_addr": "7FF6..A0",                         // own-block leaf -> owner == the candidate actor
      "owner_class": "BP_PlayerStats_C",               // ...so owner_class == class_name here
      "matched_offsets": [32], "locked": true,        // locked once a single offset remains
      "match_count": 1 },                              // (2690) how many fields this slot really kept
    { "slot_index": 1, "value": "10", "scan_type": "Exact",
      "field_name": "HealthComp.CurrentHealth",        // cross_object leaf: path from the actor
      "field_offset": 64, "field_type": "FloatProperty",
      "leaf_value": "10", "addr": "1AD0..40",
      "owner_addr": "1AD0..00",                         // the OWNED sub-object holding the leaf (handoffs open it)
      "owner_class": "UHealthComponent",               // (P4 inc 2) the sub-object's class -> drives the Pivot handoff
      "matched_offsets": [64], "locked": true }
  ]
}
```

**`field_name` / `leaf_value` on a slot are ONE WITNESS, not the whole match.** A slot keeps every field that satisfied it (up to `per_slot_cap`, default 256, clamp 8–4096 on `begin_group_scan` — that kept list is also what a later prev-value refine re-reads). The row picks one leaf per slot such that no two slots show the same one, preferring a field from the same struct and, when a filter is active, the field that matched it (`Radar::PickGroupWitnessAssignment` — deliberately in `Radar`, beside the filter it must agree with). **`match_count` (build 2690) says how many that one field is standing in for**, and `query_group_slot_leaves` (above) names the rest. `leaf_value` is the last-scanned snapshot of the leaf, not a live read.

`scan_type` echoes each slot's stored predicate (`Radar::NameOf(ScanType)`); a prev-value slot's `value` echoes what the client sent for that slot (usually nothing, so `""`) and its `leaf_value` is the current bytes; a Between slot additionally echoes `value2` (the upper bound). `addr` / `field_offset` / `field_name` on each slot drive the same Live Walker / Locate-in-GWorld / Copy handoffs as a single-value candidate. `owner_addr` (P4) is the object directly holding the leaf — the candidate actor for an own-block leaf, or an owned sub-object for a cross-object leaf; the per-slot handoffs target it. `owner_class` (P4 inc 2) is that owning object's class (== `class_name` for an own-block leaf, the owned sub-object's class for a cross-object leaf) and drives the per-slot **Pivot** handoff so it lands on the class that declares the field, not the actor. The object's `class_name` drives Instance Finder / Class Pivot at the candidate level. Once every slot's `locked` is true the UI shows the **locked-offset table** (class + each value's offset).

### Snapshot Capture (experimental — Phase A)

Type-agnostic streamed capture of every numeric UPROPERTY of every (scoped) UObject, for the experimental Snapshot / SPC / Pivot tabs. **Stateless cursor pagination** (mirrors `get_object_list`): no server-side session. `begin_snapshot` returns the total object count for a progress bar; `snapshot_chunk` streams `[offset, offset+limit)` objects. Advance `offset` by the returned `scanned` (indices iterated), NOT by `objects.length` (objects with zero numeric fields are skipped). Phase A1a captures scalar numeric fields only; array elements arrive in A1b.

```jsonc
// Begin — validate scope, return total object count.
// data_type: NumericNoByte (default) | NumericAll. Must be a multi-numeric
//            meta type; the structured walk compares each field by its own
//            declared width (no byte-reinterpret). NumericNoByte excludes
//            1-byte families to avoid flooding.
{ "id": 60, "cmd": "begin_snapshot", "data_type": "NumericNoByte" }

// Chunk — stream the next window of objects.
// array_cap bounds struct-array elements captured per array (default 256).
{ "id": 61, "cmd": "snapshot_chunk",
  "data_type": "NumericNoByte",
  "game_only": true,
  "offset":    0,
  "limit":     100,
  "array_cap": 256,
  "native_c":  false,    // optional (P3): also capture each object's unmanaged-hole
                         //   guesses as synthetic "<raw@0xNN>" fields (Guess-What +
                         //   normalize to canonical type; pointer/padding dropped),
                         //   so SPC Query / Class Pivot can track native values.
  "auto_skip_noise": true }  // optional, DLL default false (UI sends true by default):
                         //   skip pure engine/system classes (UI widgets, textures,
                         //   sounds, Niagara, anim instances, /Script engine packages)
                         //   at CAPTURE time so they never enter the snapshot — faster
                         //   capture + smaller DB. A gameplay guardrail force-keeps
                         //   Actor/Pawn/Character/component-derived classes (a player
                         //   Pawn's X/Y/Z is never dropped). Mirrors ClassifyNoiseClasses.
```

Each chunk object may also carry an `arrays` field (Phase A1b) — struct-array
inner-key capture for cargo/inventory cases. Each element has an inner key
(`key_name`/`key_value`, e.g. `ItemID`=`Fuel`) so the same logical slot joins
across snapshots regardless of reordering, plus its numeric inner fields:

```jsonc
"arrays": [
  { "field": "Cargo",
    "elements": [
      { "i": 0, "key_name": "ItemID", "key_value": "Fuel",
        "fields": [ { "name": "Quantity", "off": 8, "type": "IntProperty", "hex": "64000000" } ] }
    ] }
]
```

### Live ProcessEvent Profiler (Linie — build 2103)

Behaviour-based UFunction discovery: record which UFunctions the game dispatches through `ProcessEvent` during a Start/Stop window, then rank by fire count. Pipe-only (no Mimic/CE-Lua mailbox). Counting is gated by an atomic in the Stark hook, so the not-recording path is free; the recording table + mutex live in the `Linie` module. State is dropped on client disconnect.

```jsonc
// Start — force the game-thread PE hook to install (so the game's own PE calls
// are counted without first issuing an invoke), then begin recording. Clears any
// prior table. Response: recording:true, hook_active (false ⇒ PE-vtable detection
// failed on this game → counts will stay 0; still ok:true, a domain state not an error).
{ "id": 70, "cmd": "pe_profile_start" }

// Stop — freeze the table (idempotent). Counts are retained for pe_profile_get.
{ "id": 71, "cmd": "pe_profile_stop" }

// Get — snapshot + rank by fire count desc, cap to `limit` (default 200), resolve
// each UFunction* to its name/class at query time. Safe to call while recording
// (live peek). A function no longer at its address -- unloaded, or its address
// taken by another function -- is left out unless include_unloaded (below) asks
// for it; one with no name at all is always left out. Both are counted.
// skip_per_frame (optional, default false; build 3629+) leaves out the functions that
// fire every frame through the recording (Linie::IsPerFrame: a mean gap <= 40 ms over
// 3+ gaps, kept up -- gaps of 100 ms or less -- for at least half the time the table was
// recorded over, its earliest fire to its latest) BEFORE the cap, so `limit` rows go to
// the rest. [LIVEFUNCS-HIDE-PERFRAME]
// include_unloaded (optional, default false; build 3634+): also send the functions
// unloaded since they fired, named from what the recording read at each one's first
// call and marked "unloaded": true. Opt-in so an older UI never gets a row whose
// func_addr is dead. [TRACE-UNLOADED-NAMES]
{ "id": 72, "cmd": "pe_profile_get", "limit": 200, "skip_per_frame": true, "include_unloaded": true }
```

Response for `pe_profile_get`:

```jsonc
{ "id": 72, "ok": true,
  "recording":      false,   // still recording?
  "distinct_funcs": 214,     // distinct UFunctions seen (pre-cap)
  "total_calls":    98213,   // sum of all fire counts
  "per_frame_hidden": 37,    // only when skip_per_frame was asked: how many distinct
                             // functions were left out (still counted in distinct_funcs
                             // and total_calls). Absent = a DLL older than the option,
                             // which left nothing out.
  "per_frame_funcs": ["0x1B2C3D80", ...],  // with per_frame_hidden (build 3630+): their
                             // func_addr, so a diff can tell "left out of the baseline"
                             // from "did not fire while idle".
  "functions": [
    { "class_name": "AShopVendor", "func_name": "OpenShop",
      "func_addr": "0x1B2C3D40", "num_parms": 1, "parms_size": 8, "count": 3,
      "first_seq": 40,   // call-stream position of the FIRST fire (1-based). Causal
                         // signal: an entry point fires before the reactions it triggers,
                         // so sorting NEW rows by first_seq asc floats the true opener up.
      "function_flags": 67108864,  // UFunction::FunctionFlags — UI tags Event/Delegate
                                   // (a reaction) vs Call (an imperative entry point).
      "is_widget": false,    // owning class derives from UUserWidget/UWidget — the
                             // transient UI created BY the action, not its opener; the
                             // UI can hide these so the persistent opener surfaces.
      "unloaded": true,      // build 3634+, only when include_unloaded and only when true:
                             // the address no longer holds this function. Every field above
                             // is what was read at its FIRST call (is_widget too: a dead
                             // class cannot be asked); func_addr is dead -- never send it
                             // back (a trace tick, a disassembly).
      "recycled": true,      // with unloaded: another function took the address since
      "reused": true }       // build 3634+, only when true: another function took this address DURING the
                             // recording -- the count is both functions', the names the latest one's
    // ... ranked by count desc, capped at `limit`
  ],
  // build 3634+, always sent; absent = an older DLL. Over the whole table, not the page.
  "unloaded_funcs": 125, "unloaded_calls": 5387,   // no longer at their address (recycled included)
  "unnamed_funcs": 0,    "unnamed_calls": 0 }      // gone and never read: no name to send
```

`window_ms` (build 3633+): the window the counts cover, the table's earliest fire to its latest. With `total_calls`
it gives the call rate the Live Funcs trace slider estimates its seconds from. `[LIVEFUNCS-TIMELINE-2026-10-04]`

#### The call trace (build 3633+) `[LIVEFUNCS-TIMELINE-2026-10-04]`

One record when a call enters `ProcessEvent` and one when it returns, into a ring the user sized, so Stop keeps the
calls just before it. It rides on the recording above: `pe_profile_start` arms it, `pe_profile_stop` stops it, and
the three `pe_trace_*` commands read it afterwards. The plan and its decisions: [live-funcs-timeline-plan.md](live-funcs-timeline-plan.md).

```jsonc
// Start with a trace. bytes: a power of two from 32 MB to 512 MB (anything else is an error). ticked (optional):
// UFunction addresses; when given, only their calls and what those call are traced, per thread. exclude_per_frame
// (optional): leave out the functions the PREVIOUS recording's table found firing every frame (read before this
// Start clears it). The ring is allocated before the recording starts; a failed allocation is an error and nothing
// records. A Start without `trace` frees an earlier trace's buffer.
{ "id": 73, "cmd": "pe_profile_start",
  "trace": { "bytes": 67108864, "ticked": ["0x1B2C3D40"], "exclude_per_frame": true } }
// Reply adds "trace": {...the trace object below...}. pe_profile_stop's reply adds it too, after the hook has left
// its last write: from then on the ring does not change.
// Build 3634+: each ticked address is checked against the previous recording's table; one whose function is no
// longer there (unloaded, or its address taken by another) is left out, and the trace object carries
// "ticked_dropped": N. When none is left the Start is an error -- never a trace of every call. [TRACE-UNLOADED-NAMES]

// One page of the stopped ring. from: a sequence number (start at first_valid); max: records, 1..262144, default
// 65536. Reply: the trace object, plus count, next (where the following page starts; paging ends at written) and
// data, the records base64 (RFC 4648). count 0 with data "" while recording, with no trace, or when quiesced is false.
// The trace object is the state the copy saw, under the same lock: check its gen on every page (a Start between two
// pages is a different recording). count can be less than next - from: a slot overwritten out of turn is left
// out, so read each record's own sequence number (seqKind & 0x7FFFFFFFFFFFFFFF) rather than counting.
{ "id": 74, "cmd": "pe_trace_get", "from": 0, "max": 65536 }

// Names of the kept window's distinct functions (kind "funcs") or calling objects (kind "objs"), paged
// (limit 1..20000, default 2000). gen (optional): the recording the names are for; when the DLL holds another one the
// reply is "stale": true with no items. The reply always carries the gen it answered for. Resolved now, so a name is what is at that address NOW: an object whose own index
// no longer leads back to it is live:false and not read. funcs items: addr, live, class_name, func_name,
// function_flags, num_parms, parms_size. objs items: addr, live, name, class_name. Reply: kind, total, offset,
// count, items, truncated (only when cut by a cancel).
// A function is live while its address still holds it under the name the recording read at its first call. One
// that does not (build 3634+) is live:false with "unloaded": true ("recycled": true as well when another function
// took the address) and the names and flags read at that first call. live:false with no names: never read (traced
// before the table started or after it stopped) and gone. "reused": true (either state): another function used the
// address during the recording, so the calls at it are both functions', named after the one read last.
// [TRACE-UNLOADED-NAMES]
{ "id": 75, "cmd": "pe_trace_names", "kind": "objs", "gen": 3, "offset": 0, "limit": 2000 }

// Release the ring now (the UI has read it, or turned the experimental features off over it) instead of at the next
// Start or when the client process that started the recording leaves (Stage C). gen
// (optional): free only that recording, and only once it has stopped, so a reader never frees a newer recording.
// Without gen it stops and frees whatever trace there is, a running one included.
// Reply: released (bool) -- with gen, true when that recording was freed; without gen, true when no trace buffer
// remains, which includes when there was none to free.
{ "id": 76, "cmd": "pe_trace_release", "gen": 3 }
```

The trace object:

```jsonc
{ "allocated": true, "tracing": false,
  "quiesced": true,          // false: a hook never left its write within Stop's wait; the ring is not read
  "gen": 3,                  // one per traced Start
  "bytes": 67108864, "capacity": 1677721,   // capacity in records
  "written": 2400311,        // records ever written; the ring keeps [first_valid, written)
  "first_valid": 722590,
  "qpc_freq": 10000000,      // QueryPerformanceCounter ticks per second
  "record_size": 40, "ticked": 1, "excluded": 0 }
```

A record, 40 bytes, little-endian (`Linie::TraceRecord`):

| Offset | Field | Entry record | Return record |
|---|---|---|---|
| 0 | `seqKind` u64 | its sequence number | its sequence number, bit 63 set |
| 8 | `ticks` u64 | QueryPerformanceCounter | QueryPerformanceCounter |
| 16 | `a` u64 | the UFunction | the sequence number of the call's entry record |
| 24 | `b` u64 | the object it was called on | 0 |
| 32 | `tid` u32 | the thread | the thread |
| 36 | `flags` u32 | 1 = this call opened a ticked scope | 0 |

A return whose entry is older than `first_valid` belongs to a call that began before the kept window. An entry with
no return either still ran at Stop or was unwound by an exception.

What the trace does not hold: the tool's own invokes (`invoke_function`, the CE mailbox) call the original
`ProcessEvent` through the hook's trampoline, so the invoked call has no records of its own; the calls it makes come
back through the hook and are recorded. A per-frame function left out by `exclude_per_frame` writes no records
either, and the calls it makes nest under the nearest traced caller, as if that caller had made them.

#### Following functions by name, and parameter snapshots (step 2) `[LIVEFUNCS-STEP2]`

A tick or a snapshot choice is a NAME -- the function's FName and its class's, as the name pool's ints -- not an
address: a widget's functions unload when it closes and come back at new addresses (plan T10). Every key travels with
the strings the UI showed; the Start renders both halves and refuses a key that does not match. The design and its
decisions: [live-funcs-timeline-plan.md](live-funcs-timeline-plan.md), "Step 2 design".

```jsonc
// pe_profile_get rows gain (always sent):
//   "fname_key": [fnIdx, fnNum, clsIdx, clsNum]   the ints the row's func_name / class_name are rendered from
//   "per_frame": true                            only when true: the function fired every frame (IsPerFrame)

// Start by name. ticked_names: each item a function to tick; its calls open the scope. snapshots.funcs: each item a
// function whose parameter block is copied on its calls; parms_size sizes its ring (RingCapFor: rounded to 8, at most
// 2048, 256 when 0). snapshots.bytes: a power of two from 8 MB to 128 MB (else an error). per_ring_per_s /
// total_per_s: the budget, clamped to 1..16777215 (defaults 1000 / 10000). With ticked_names, `ticked` (addresses)
// is ignored. The previous trace is freed first, whatever the reply. Refused: every item refused, or every tick
// refused when ticks were asked -- never a trace of every call, never a quiet snapshots-only trace. A buffer that
// keeps fewer than 8 calls per chosen function is refused and names the count.
{ "id": 77, "cmd": "pe_profile_start",
  "trace": { "bytes": 67108864,
             "ticked_names": [ { "class": "DumperTest58Actor", "func": "SnapNest_Outer", "keys": [[812, 0, 811, 0]] } ],
             "snapshots": { "funcs": [ { "class": "DumperTest58Actor", "func": "SnapProbe_Call",
                                         "keys": [[815, 0, 811, 0]], "parms_size": 152 } ],
                            "bytes": 33554432, "per_ring_per_s": 1000, "total_per_s": 10000 } } }
// The trace object gains: scoped, ticked_names (count), snap_only, and -- when a snapshot buffer exists -- "snap":
//   { allocated, bytes, slots_per_ring (K: the calls each ring keeps), rings, per_ring_per_s, total_per_s,
//     skipped_budget (in-scope calls recorded without parameters), dropped_budget (lone and excluded-but-chosen calls over the budget) }
// The Start reply's trace also carries "names": { ticks, chosen, refused: [{ class, func, why }] }.
// The Stop reply adds trace.snap_rings: [{ ring, cap, written, first_valid, skipped_budget, dropped_budget }] and a
// top-level "names": [{ class, func, key, tick, chosen, addresses, arms, arms_full, not_called }] -- built before an
// empty trace is released, so a name never called is reported even then. Stop stops the trace before the table,
// reads the layouts still pending (2 s at most), then seals the rest raw-only.

// Every arm of the stopped trace (one load of a chosen function), with its layout; paged by arms (offset, limit
// 1..4096, default 1024, and ~1 MB a page), layouts shared by several arms sent once per page. gen as pe_trace_names.
{ "id": 78, "cmd": "pe_snap_layouts", "gen": 3, "offset": 0 }
// Reply: the trace object, rings (as snap_rings), total, count, next, arms, layouts.
//   arms[i]: index, ring, addr, class_name, func_name, function_flags ("0x..."), parms_size, num_parms, arm_ms,
//            state ("read" | "doubtful" | "failed" | "unloaded_before_read" | "replaced_before_read" |
//            "not_read_before_stop" | "pending"), why, read_ms, layout (index into this page's layouts)
//   layouts[j]: class_name, func_name, function_flags, parms_size, num_parms, layout_end, params:
//            [{ name, type, offset, size, array_dim, flags ("0x..." 64-bit), kind ("in" | "const_ref" | "out" |
//               "in_out" | "return"), bool_mask, bool_native, struct, obj_class, enum, opt_*, sub: [...] }]
//            Enum tables are not sent: the DLL decodes.

// One page of one ring (from: a slot number; max 1..4096, default 1024; ~1 MB a page), each slot decoded with ITS
// arm's layout. Copied under the trace's lock, decoded after. count 0 while tracing, unquiesced, released, or stale.
{ "id": 79, "cmd": "pe_snap_get", "gen": 3, "ring": 0, "from": 0, "max": 1024 }
// Reply: the trace object, ring, count, next, orphans (slots whose call's entry record the ring no longer keeps:
// left out), items: [{ index, entry_seq, phase ("entry" | "return"), len, flags, arm, data (base64), values }]
//   values[i] lines up with the arm's layout params[i]: [text, mark] or [text, mark, [sub...]]. raw_only (the arm's
//   state) instead of values when the arm has no layout.
//   mark: 0 exact (from the copy alone), 1 now (an object named as it is NOW), 2 gone (no live object there now),
//         3 missing (past the copy's end, or not a value this copy carries: an In parameter after the call, the
//         return value at the call), 4 header (a string's or container's header only), 5 raw (hex)
//   slot flags: 1 the call had no parameter block, 2 the copy faulted (nothing copied), 4 truncated (the block is
//               larger than the ring's slot)

// pe_trace_names funcs items gain code_addr (live functions only): the native code entry, for a CE address; "" for
// a script function (its entry is the interpreter) or when none was found.
```

Entry-record flags (the record table above), from step 2:

| Value | Meaning |
|---|---|
| 1 | the call opened a ticked scope (its root) |
| 2 | a snapshot ring holds this call's parameters |
| 4 | lone: a chosen call outside every scope, recorded only for its snapshot; it opened no scope |
| 8 | excluded but chosen: a per-frame function left out by exclude_per_frame, recorded for its snapshot |
| 16 | chosen for its parameters, over their budget: recorded without them (in scope; or lone / excluded with its stack taken) |
| 32 | `[LIVEFUNCS-STEP3]` a stack ring holds this call's native return addresses (step 3) |
| 64 | chosen for its stack, over the stack budget: recorded without it |

A snapshot slot is 24 bytes of header (`Linie::SnapSlotHeader`: the slot's number with bit 63 on the copy after the
call, the call's entry sequence, len, flags, the arm) and the copy. The copy after the call is taken for functions
with `FUNC_HasOutParms`, or whose flags could not be read; it is a slot of its own, never written over the entry's.

What the snapshots do not hold: a call between the Start's trace and its table (microseconds) carries no name and
takes none; a name whose class or function reloads under another Number is another key ("not called"); calls that
skip ProcessEvent; an arm whose layout was never read (gone first, replaced, sealed at Stop) keeps raw bytes only;
struct members are read with the function, not checked again; the per-frame exclusion stays by address.

#### Native stack snapshots (step 3) `[LIVEFUNCS-STEP3]`

A function can be chosen for its native stack: at the entry of each of its calls the DLL takes the return addresses
above the hook, the game's caller first. Stacks ride in the snapshot buffer (the same K) with a budget of their own.
The design: [live-funcs-step3-design.md](live-funcs-step3-design.md); the build:
[live-funcs-step3-items.md](live-funcs-step3-items.md). No command is added: `pe_snap_get` takes `"kind":"stack"`.

```jsonc
// Start: trace.snapshots gains "stacks" (funcs may then be []: stacks only). depth: frames, 1..62 (default 16);
// per_ring_per_s / total_per_s: the stack budget, clamped to 1..16777215 (defaults 25 / 50). A function in both
// lists gets a parameter ring and a stack ring. Refused as in step 2, stacks counted: nothing left of ticks, choices
// and stacks together, or every tick refused when ticks were asked.
{ "id": 80, "cmd": "pe_profile_start",
  "trace": { "bytes": 67108864,
             "snapshots": { "bytes": 33554432, "funcs": [],
                            "stacks": { "funcs": [ { "class": "DumperTest58Actor", "func": "SnapProbe_Call",
                                                     "keys": [[815, 0, 811, 0]] } ],
                                        "depth": 16, "per_ring_per_s": 100, "total_per_s": 200 } } } }
// Every trace object gains, only when stacks were chosen (its absence: a DLL that predates them):
//   "stack": { rings, depth, per_ring_per_s, total_per_s, captures, skipped_budget, dropped_budget, spent_ticks,
//              max_ticks }       -- the mean capture is spent_ticks / captures / qpc_freq seconds
// "snap" is sent whenever the buffer exists, a stacks-only Start included; its rings counts the parameter rings only.
// The Start reply's names gains "stacks" (the stack choices still named) ONLY when stacks were asked for: absent
// means a DLL that ignores them. The Stop reply's names[] items gain "stack" (bool).

// One page of one stack ring (0..stack.rings-1), with pe_snap_get's gen / from / max and refusals.
{ "id": 81, "cmd": "pe_snap_get", "kind": "stack", "gen": 3, "ring": 0, "from": 0, "max": 1024 }
// Reply: the trace object, ring, kind "stack", rings (always: [{ ring, cap, depth, written, first_valid,
// skipped_budget, dropped_budget, spent_ticks }]), count, next, orphans,
//   items: [{ index, entry_seq, flags, ticks (what the capture cost), len (bytes of frames), frames: [site index] }]
//   sites: [{ addr, module ("" outside any), module_base, rva, unwind, fn, fn_rva, own, known,
//            ufunc, class, func, shared, script }] -- once per distinct
//          address of the page. module_base / rva only inside a module; fn / fn_rva only with unwind data (fn: the
//          start of the function holding ret-1, from .pdata); own only when true (this DLL, by base address);
//          known "process_event" when fn is the hooked ProcessEvent. The UI owns the text for both.
//          ufunc / class / func: the UFunction whose native entry (UFunction::Func) fn is, from one pass over the
//          object array per stopped recording (S3-A1); shared: how many functions enter there, when more than one
//          (a script function's Func is the interpreter, so every Blueprint function shares it). script: true when
//          that entry's functions are script functions ([A1-INTERP-LABEL]): the frame is in the interpreter, and the
//          function named is only the lowest-addressed of those entering there, not the one running.
//   stack slot flags: 1 Partial (the game's return address was not among the walked frames: the caller only),
//          2 Fault (the walk faulted: nothing), 4 More (deeper than the depth), 8 BadSp (the hook's return slot is not
//          on this thread's stack: nothing read), 16 LowStack (under 32 KB of stack left: no walk), 0x8000 no capturer
```

What the stacks do not hold: exec thunks reached without ProcessEvent are not named by the trace's own natives; a
thunk that tail-jumps leaves no frame; inlined functions have none; a PGO / hot-cold fragment reports its fragment's
start (chained unwind is not followed yet); code without unwind data unwinds as a leaf, so the frames below it may be
wrong; frames past the depth are cut (flag 4); an absolute address belongs to one run (the `"module"+RVA` form
survives a relaunch); registers and Blueprint's script stack are not captured. Frames outside any image send the walk
through the dynamic function tables, which may run a registered callback: the same exposure as any C++ exception the
game throws on that thread.

-----

### Force-field hold + stealth meter (Solide — build 2168)

Hold a *discovered* reflected field at a value across **all live instances** of a
class via a write-on-drift re-assert worker (the honest subset of "enemies can't
detect you" — there is no universal detection bool). Pipe-only.

**`class_name` means that class AND every subclass of it** (build 3036, audit #5 A6).
It has to: a Property Search row for an *inherited* field is keyed to the class that
DECLARES the field, so an exact-name pool for e.g. `"Actor"` resolved essentially
nothing and the hold silently held nothing. This is a **derivation** test on the UClass
super chain, NOT a name-substring match — `"Enemy"` does not capture `"EnemyProjectile"`
unless that class genuinely derives from `Enemy`.

Two consequences worth planning for: templates are excluded — class-default objects, their
default subobjects and Blueprint component templates (`Aura::TemplateOf`; build 3682,
`[LISTINSTANCES-KEEPS-TEMPLATES]`: every later spawn copies what a template holds), so
`held` counts live objects only — and the pool is
capped (`SOLIDE_MAX_INSTANCES` = 256), which a broad base class reaches easily —
`get_forced_fields` / the `force_field` reply carry `truncated` for exactly that, and
`held` is then a floor rather than a total. Two holds may cover one field (`Enemy` and
`BP_Enemy_C`): the later one's value stands, and the original comes back when the last of
them goes.

```jsonc
// Force a field on every live instance of a class (and its subclasses) and hold it.
// kind = "bool" (uses `on`) | "object_null" (value ignored — a strong ObjectProperty is
//        held at nullptr, an 8-byte WeakObjectProperty at UE's own reset value {0|-1, 0};
//        soft/lazy and 16-byte remote-handle weak refused, code -12) | "numeric" (uses `value`, absolute).
{ "cmd": "force_field", "class_name": "BP_Enemy_C", "field_name": "bInvincible",
  "kind": "bool", "on": true }
// → { "held": 3, "resolved": true, "code": 0 }   // held = live "N held" count (0 = matched nothing)
//   `"truncated": bool` is present when held > 0: true = the instance pool hit its cap.
//   `"templates_skipped": n` (from build 3682): templates of the class the pool passed over, never written
//   (class default objects, their subobjects, Blueprint component templates). With held 0 it says only templates
//   exist. Absent = an older DLL. `[LISTINSTANCES-KEEPS-TEMPLATES]`

// Release one hold (puts back the value captured before it; object-null is not reversible).
{ "cmd": "reset_field", "class_name": "BP_Enemy_C", "field_name": "bInvincible" }
// → { "code": 0 }

{ "cmd": "reset_all_fields" }                      // → { "code": 0 }

// Snapshot the active holds + their live counts.
{ "cmd": "get_forced_fields" }
// → { "code": 0, "fields": [ { "class_name", "field_name", "kind", "value",
//        "held", "truncated", "templates_skipped", "owner_addr"?, "field_offset"? } ] }

// Auto-find the player's stealth/noise/visibility/detection meter (read-only).
{ "cmd": "find_stealth_meter", "max": 8 }
// → { "code": 0, "candidates": [ { "class_name", "class_addr", "field_name",
//        "prop_type", "owner_addr", "current", "score" } ],   // ranked, best first
//      "stops": { ... } }   // from build 3672: the shape get_related_objects carries (see that section). The
//                           // search scores the pawn and the objects it owns (the Related Objects walk), so a
//                           // meter past where that walk stopped is not found. [SOLIDE-RELATED-STOPS]

// Fly (Dunste). Every key of fly_set is optional; the reply is the state read after the change.
{ "cmd": "fly_set", "enable": true, "speed": 1200.0, "preset": 0, "noclip": true }
{ "cmd": "fly_get_state" }
// → { "code": 0, "active", "noclip", "has_cmc", "preset", "speed", "mode_resolved",
//      "current_mode",           // the live MovementMode (5 = flying)
//      "collision",              // from build 3672: bActorEnableCollision read on the pawn, 1 on / 0 off /
//                                // -1 not read. `noclip` is the REQUEST; this is what the pawn does.
//                                // ⚠ A fly_set reply is read before the worker's next tick applies a noclip
//                                // change, so it shows the collision from before (measured ~100 ms on
//                                // DumperTest): poll fly_get_state for the result. [FLY-REPORTS-WISH]
//      "cmc_addr"?,
//      "state" }                 // fly_set only: 1 on, 0 off, negative = Dunste::FlyResult
```

### Other gameplay commands (GodMode, foreground lock, gravity direction, time, see-through, trainer offsets)

Short entries; each request/response contract is in [pipe-commands.md](pipe-commands.md). Those that change a hold
take part in "Holds and their owners" (General Rules) and accept `if_free`.

```jsonc
// GodMode (Solitar): ON forces the local pawn's bCanBeDamaged false (plus known invincibility bools) and re-asserts it;
// OFF writes the normal values back.
{ "cmd": "set_god_mode", "enable": true }
// The observed GodMode state on the live pawn.
{ "cmd": "get_god_mode" }
// The GodMode toggle the DLL wants and the state observed, in one call (works with no pawn).
{ "cmd": "get_protect_state" }

// Foreground lock (Grausam): the game always sees itself as the foreground window.
{ "cmd": "set_foreground_lock", "enable": true }
{ "cmd": "get_foreground_lock" }

// Gravity direction (Laufen, UE 5.3+): hold CharacterMovement.GravityDirection at a vector (normalized by the DLL;
// (0,0,0) = off); reset writes the captured original back. get_movement_params reports it as "gravity_direction".
{ "cmd": "set_gravity_direction", "x": 0.0, "y": 0.0, "z": 1.0 }
{ "cmd": "reset_gravity_direction" }

// Time dilation (Hemmung): hold "global" (AWorldSettings::TimeDilation) or "pawn" (the pawn's CustomTimeDilation)
// at an absolute value; reset releases one target; get_time_state reads both.
{ "cmd": "set_time_dilation", "target": "global", "value": 0.5 }
{ "cmd": "reset_time_dilation", "target": "global" }
{ "cmd": "get_time_state" }

// See-through (Schlacht): hide the nearest actors blocking the camera's view. Not a hold.
{ "cmd": "seethrough_set", "enable": true, "count": 2 }
{ "cmd": "seethrough_get_state" }

// Plain offsets a standalone CE Lua trainer needs (pointer chain GWorld -> pawn, location, movement knobs, ...).
// Needs a live pawn.
{ "cmd": "get_trainer_offsets" }
```

Full contracts: [set_god_mode](pipe-commands.md#set_god_mode) · [get_god_mode](pipe-commands.md#get_god_mode) ·
[get_protect_state](pipe-commands.md#get_protect_state) · [set_foreground_lock](pipe-commands.md#set_foreground_lock) ·
[get_foreground_lock](pipe-commands.md#get_foreground_lock) · [set_gravity_direction](pipe-commands.md#set_gravity_direction) ·
[reset_gravity_direction](pipe-commands.md#reset_gravity_direction) · [set_time_dilation](pipe-commands.md#set_time_dilation) ·
[reset_time_dilation](pipe-commands.md#reset_time_dilation) · [get_time_state](pipe-commands.md#get_time_state) ·
[seethrough_set](pipe-commands.md#seethrough_set) · [seethrough_get_state](pipe-commands.md#seethrough_get_state) ·
[get_trainer_offsets](pipe-commands.md#get_trainer_offsets).

-----

## Responses (DLL → UI)

### init

```jsonc
{ "id": 1, "ok": true, "ue_version": 507,
  "version_detected": true, "is_user_override": false, "is_low_confidence": false,
  "publisher_thumbprint": "",
  "build_number": 3802, "build_info": "...", "build_git": "abc1234", "build_hash": "...", "build_time": "..." }
// ue_version: 507=UE5.7, 505=UE5.5, 427=UE4.27, 422=UE4.22, etc.
```

What each key means: [pipe-commands.md](pipe-commands.md#init). A client compares `build_number` with its own to
detect a DLL that was not redeployed.

### get_pointers

```jsonc
{
  "id": 2, "ok": true,
  "gobjects":     "0x7FF600A12340",
  "gnames":       "0x7FF600B56780",
  "gworld":       "0x7FF600C89ABC",   // "0x0" if not found
  "object_count": 58432,
  "module_name":  "MyGame-Win64-Shipping.exe",
  "module_base":  "0x7FF600000000",
  "process_creation_time": "01D9ABCDEF012345",  // per-launch token (FILETIME hi:lo hex); folded into the UI's GameSessionId for stale-session gating
  "ue_version":   504,
  "gobjects_method": "aob",         // "aob", "data_scan", "string_ref", "pointer_scan", "not_found"
  "gnames_method":   "string_ref",
  "gworld_method":   "not_found",
  // AOB Usage Tracking (added v1.1)
  "pe_hash":              "5F3A1B2CCDD40000",  // TimeDateStamp(8hex) + SizeOfImage(8hex)
  "gobjects_pattern_id":  "GOBJ_V1",           // winning pattern ID, "" if not AOB
  "gnames_pattern_id":    "",
  "gworld_pattern_id":    "",
  "scan_stats": {
    "gobjects_tried": 40,    // patterns evaluated
    "gobjects_hit":   3,     // patterns with >=1 match
    "gnames_tried":   27,
    "gnames_hit":     0,
    "gworld_tried":   37,
    "gworld_hit":     0
  }
  // ... more keys, see below
}
```

⚠ **The example is a subset.** The reply also carries, among others: `gengine` / `gengine_method` /
`gengine_pattern_id` / `gengine_scan_addr` / `gengine_aob*` / `gengine_export`, `sparse_delegates*`, the version flags
of `init` plus `auto_pending`, `override_contradicted`, `is_version_too_old` and `is_uobject_head_shifted`,
`build_number`, `publisher_thumbprint`, the object-item layout (`item_packed`, `item_obj_offset`, `item_size`,
`item_layout_mode`, `item_detect*`), `gobjects_adjustment` / `gnames_adjustment`, the `*_scan_addr`, `gworld_aob*` and
`*_export` AOB metadata, `invoke_timeout_ms`, `pid` and `load_mode`. The full key list:
[pipe-commands.md](pipe-commands.md#get_pointers).

### get_object_list

```jsonc
{
  "id": 5, "ok": true,
  "total":   58432,
  "scanned": 200,      // ← indices iterated; advance offset by this, NOT by objects.length
  "objects": [
    {
      "addr":  "0x7FF123456000",
      "name":  "BP_Player_C_0",
      "class": "BlueprintGeneratedClass",
      "outer": "0x7FF123400000"
    }
  ]
}
```

Optional request flags, both off by default so the hot Object Tree paginate stays lean:

- **`include_path`** — each object also carries `full_path` (`Ubel::GetFullName`).
- **`include_index`** (build 3625 on) — `[EXTPR-539-540-2026-10-02]` D4: each object also carries `index`, the
  GObjects slot the handler read it from (the key `snapshot_chunk` uses). The handler skips null and unnamed slots,
  so a row's position in the page is NOT its slot; a reader without `index` (an older DLL) must not compute one.
  Dump All's object index asks for both.

### begin_snapshot / snapshot_chunk

```jsonc
// begin_snapshot
{ "id": 60, "ok": true, "total": 58432 }

// snapshot_chunk — one entry per object with >=1 numeric field.
// "index" is the GObjects index (stable in-session join key). "path" is the
// full object path (cross-session identity; UI normalises the FName suffix).
// "off" is the field byte offset; "hex" is the little-endian raw bytes.
{
  "id": 61, "ok": true,
  "total":   58432,
  "scanned": 100,          // ← advance offset by this, NOT objects.length
  "worker_faulted": false, // true = a DLL scan worker FAULTED on this chunk, so part of the
                           //   window was never captured although `scanned` reports all of
                           //   it. The UI finalises the snapshot UNUSABLE. Its own key: a
                           //   fault is not a deadline. Absent on older DLLs = false.
                           //   [W1-SNAP-FAULT]
  "objects": [
    {
      "index":       12345,
      "addr":        "0x7FF123456000",
      "name":        "BP_Player_C_0",
      "class":       "BP_Player_C",
      "outer_class": "World",
      "path":        "/Game/Maps/Map.Map:PersistentLevel.BP_Player_C_0",
      "fields": [
        { "name": "Health", "off": 720, "type": "FloatProperty", "hex": "0000C842" },
        { "name": "Ammo",   "off": 728, "type": "IntProperty",   "hex": "1E000000" }
      ]
    }
  ]
}
```

### walk_class

```jsonc
{
  "id": 9, "ok": true,
  "class": {
    "name":       "BP_Player_C",
    "full_path":  "/Game/BP_Player.BP_Player_C",
    "super_addr": "0x7FF123450000",
    "super_name": "Character",
    "props_size": 1024,
    "super_props_size": 880,   // the super's PropertiesSize: where this class's own properties begin
    "own_props_start":  880,   // lower floor for the own/inherited split (an empty super struct reports
                               // size 1 while the first member sits at 0); -1 = no own properties / not measured
    "fields": [
      {
        "addr":   "0x7FF601234000",
        "name":   "Health",
        "type":   "FloatProperty",
        "offset": 720,
        "size":   4,
        "prop_flags": "0x0040000000000001"
      },
      {
        "addr":   "0x7FF601234020",
        "name":   "Inventory",
        "type":   "ArrayProperty",
        "offset": 728,
        "size":   16
      }
    ]
  }
}
```

`class` carries no `addr` of its own: the class's address is the `addr` the request sent.

Extended per-field keys are emitted **only when non-default**: `struct_type`,
`obj_class`, `inner_type`, `inner_struct_type`, `inner_obj_class`,
`key_obj_class` / `value_obj_class` / `elem_obj_class` (the class of an object-family Map key / value / Set
element `[SDK-CONTAINER-OBJCLASS]`),
`key_type`/`key_struct_type`, `value_type`/`value_struct_type`,
`elem_type`/`elem_struct_type`, `enum_name`, `enum_underlying` (an EnumProperty's UnderlyingProp type, e.g.
`Int8Property` — the signedness its `size` cannot say; sent only when the Enum slot validated and the slot names an
integer property `[USMAP-ENUM-SIGNEDNESS]`), `inner_enum` / `elem_enum` / `key_enum` / `value_enum` (a container
slot's own UEnum `[A4-USMAP-CONTAINER-ENUM]`), `inner_of` / `elem_of` / `key_of` / `value_of` (a slot that is a
container itself, or an enum wider than a byte, as a nested field `[USMAP-NESTED-CONTAINER-2026-12-30]`), `bool_mask`, the **MetaClass** of a
class-valued property — `meta_class` on the field itself, `inner_meta_class` /
`key_meta_class` / `value_meta_class` / `elem_meta_class` on a container slot — plus **`prop_flags`**
(uint64 `CPF_*` reflection flags — `SaveGame`/`BlueprintVisible`/`Net`/
`Transient`/`EditConst`/… — as an `"0x…"` hex string, omitted when 0) and
**`array_dim`** (static C-array dimension `Type Foo[N]`, omitted when 1). The
full field footprint is `size * array_dim`. `walk_class_batch` emits each class
object through the same serialiser, so these keys appear identically there and
in the `Dump All Metadata` JSONL. `search_properties` / `search_properties_batch`
match rows also carry **`prop_flags`** (same `"0x…"` hex form, omitted when 0) so
the Interesting Properties scorer can gate on `SaveGame`/`BlueprintVisible`/`EditorOnly`.

**`obj_class` vs `meta_class` on a `ClassProperty` / `SoftClassProperty`** (and 4.11-4.17's
`AssetClassProperty`, the soft class property before 4.18 renamed it) `[SDK-METACLASS]`:
`obj_class` is the PropertyClass — the class of the *value*, which for a class-valued property
is `Class` (or a UClass subclass such as `BlueprintGeneratedClass`). `meta_class` is the class
it holds a *subclass of*: `TSubclassOf<APawn>` arrives as `obj_class: "Class"`,
`meta_class: "Pawn"`. It is read right after PropertyClass and published only when both
pointers validate (PropertyClass's chain reaches `Class`, and the MetaClass is a UClass), so an
absent `meta_class` means "unknown", never "Object". `TObjectPtr<UBlueprintGeneratedClass>` is
also a `ClassProperty` — PropertyClass `BlueprintGeneratedClass`, MetaClass `Object`.

### walk_instance

Field objects include all `walk_class` fields **plus** live typed values and array element data.

```jsonc
{
  "id": 10, "ok": true,
  "addr":        "0x7FF6AA000000",
  "name":        "BP_Player_C_0",
  "class":       "BP_Player_C",
  "class_addr":  "0x7FF123456000",
  "outer":       "0x7FF6BB000000",
  "outer_name":  "ThirdPersonMap",
  "outer_class": "World",
  // "stale": true,   // present only when the class pointer looks recycled/garbage
                      // (PropertiesSize negative, or beyond
                      // kMaxPlausiblePropertiesSize = 64 MB). Returned with no fields +
                      // props_size omitted; the client must NOT retry fill_gaps (a
                      // bogus multi-hundred-MB size would wedge the pipe).
  // "gap_fill_skipped": true,
                      // present only when true, and only on a non-lean walk that
                      // ASKED for fill_gaps. The class is real and the fields above are
                      // complete — it is merely larger than kMaxGapFillBytes = 1 MB, so
                      // the Guess-What raw-byte pass was skipped. NOT staleness: the two
                      // used to share one bound, which is how a live 3.6 MB USaveGame
                      // was reported to the user as freed. (SANEPROPS-2026-08-26)
  // "enum_names_failed": true,
                      // present only when true, lean or not (from build 3671): UEnum::Names
                      // was never located on this build, so every enum field's entries
                      // are empty. The same process-wide latch list_enums reports.
                      // [CEXPORT-ENUMNAMES-NOTE]
  "fields": [
    // --- Scalar field ---
    {
      "name":   "Health",
      "type":   "FloatProperty",
      "offset": 720,
      "size":   4,
      "hex":    "0000C842",
      "value":  "100.0000000000"
    },
    // --- BoolProperty (bit field) ---
    {
      "name":          "bIsDead",
      "type":          "BoolProperty",
      "offset":        724,
      "size":          1,
      "hex":           "00",
      "value":         "false",
      "bool_mask":     4,
      "bool_byte_offset": 0,
      "bool_bit":      2
    },
    // --- BoolProperty, NATIVE (a whole byte: FieldSize 1, ByteOffset 0, ByteMask 0x01, FieldMask 0xFF,
    //     which is what every engine's SetBoolSize writes: `ByteMask = true; FieldMask = 255;`) ---
    // [A3-BOOL-NATIVE-NOWRITE] "bool_native": true is emitted ONLY when the DLL read UE's native
    // layout — every Blueprint bool, a plain `UPROPERTY() bool bFoo;`. Absent means PACKED (it then
    // carries bool_mask) or UNRESOLVED (no bool_mask: the probe missed) — NEVER native. The UI writes
    // 0x01 / 0x00 only for bool_native, read-modify-writes a bool_mask, and refuses otherwise.
    // Additive and pipe-only (kept in lean mode too): older UIs and CSX ignore it; no contract bump.
    {
      "name":          "bIsActive",
      "type":          "BoolProperty",
      "offset":        345,
      "size":          1,
      "hex":           "01",
      "value":         "true",
      "bool_native":   true
    },
    // --- ObjectProperty (pointer) ---
    {
      "name":      "WeaponComponent",
      "type":      "ObjectProperty",
      "offset":    728,
      "size":      8,
      "hex":       "0050AA6F0C020000",
      "value":     "...",                 // display text
      "ptr":       "0x20C6FAA5000",       // the target address
      "ptr_name":  "BP_Weapon_C_3",
      "ptr_class": "BP_Weapon_C",
      "ptr_class_addr": "0x7FF6CC000000"
    },
    // --- EnumProperty ---
    {
      "name":       "MovementMode",
      "type":       "EnumProperty",
      "offset":     736,
      "size":       4,
      "hex":        "02000000",
      "value":      "2",
      "enum_name":  "EMovementMode::Walking"
    },
    // --- StrProperty (FString) ---
    {
      "name":       "PlayerTag",
      "type":       "StrProperty",
      "offset":     740,
      "size":       16,
      "hex":        "...",
      "str_value":  "Hero_01"
    },
    // --- ArrayProperty: scalar inner type (Phase B inline elements) ---
    {
      "name":             "DamageMultipliers",
      "type":             "ArrayProperty",
      "offset":           756,
      "size":             16,
      "hex":              "0000C0B4A00100000500000005000000",   // continuous hex, no spaces
      "array_data_addr":  "0x1A0B4C00000",
      "count":            5,
      "array_inner_type": "FloatProperty",
      "array_elem_size":  4,
      "array_inner_addr": "0x7FF601234560",
      "elements": [
        { "i": 0, "v": "1.5000000000", "h": "0000C03F" },
        { "i": 1, "v": "2",            "h": "00000040" },
        { "i": 2, "v": "0.5000000000", "h": "0000003F" }
      ]
      // "elements" holds at most array_limit (default 64) elements, for readable element types
      // For enum inner type, each element also has "en": "EnumName::Value"
    },
    // --- ArrayProperty: NameProperty inner (Phase B) ---
    {
      "name":             "MissionIDs",
      "type":             "ArrayProperty",
      "offset":           772,
      "size":             16,
      "count":            30,
      "array_inner_type": "NameProperty",
      "array_elem_size":  8,
      "array_inner_addr": "0x7FF601234580",
      "elements": [
        { "i": 0, "v": "S001", "h": "..." },
        { "i": 1, "v": "S002", "h": "..." }
      ]
    },
    // --- ArrayProperty: struct inner type ---
    {
      "name":                    "LevelCollections",
      "type":                    "ArrayProperty",
      "offset":                  788,
      "size":                    16,
      "count":                   3,
      "array_inner_type":        "StructProperty",
      "array_struct_type":       "LevelCollection",
      "array_elem_size":         120,
      "array_inner_addr":        "0x7FF6012345A0",
      "array_struct_class_addr": "0x7FF601234600",
      "elements": [
        { "i": 0, "v": "...", "sf": [ { "n": "CollectionType", "t": "ByteProperty", "o": 0, "s": 1, "v": "0" }, ... ] }
      ]
      // each struct element lists its members in "sf": n / t / o / s / v, plus pa / pn / pc / pca for a
      // non-null object member
    },
    // --- An owner's subsystem map: SYNTHETIC (no UPROPERTY declares it) [LW-SUBSYSTEM-COLLECTION] ---
    // "synthetic": true is sent only when true, lean or not. The row is an FSubsystemCollection's
    // TMap<UClass*, USubsystem*>, found by its shape (see find_path_from_gworld, "Subsystem
    // collection steps"); its name is the Locate step's field_name without ".Value", at the same
    // offset, so a breadcrumb built from that step finds it. Shown for a World / GameInstance /
    // LocalPlayer / Engine (or subclass), and for any other class once a Locate has found its map.
    // NOT `guessed`: the row is navigable and a CE XML export keeps it as a raw offset; a CSX or
    // SDK export, which lists reflected members, leaves it out. Guess? lays no row over its bytes.
    {
      "name":             "(SubsystemCollection)",
      "type":             "MapProperty",
      "offset":           2544,               // placeholder: found per build, never baked
      "size":             80,
      "synthetic":        true,
      "hex":              "...",
      "map_count":        41,
      "map_key_type":     "ClassProperty",
      "map_value_type":   "ObjectProperty",
      "map_key_size":     8,
      "map_value_size":   8,
      "map_value_offset": 8,
      "map_stride":       24,
      "map_data_addr":    "0x1A0B4C80000",
      "map_elements": [ /* one per allocated slot: key = the subsystem's class, value = the subsystem */ ]
    }
  ]
}
```

#### Request options

| key | default | meaning |
|---|---|---|
| `class_addr` | resolved from the object | walk as this UClass/UScriptStruct |
| `array_limit` | 64 | max inline elements per array, map and set (clamped 1..16384) |
| `preview_limit` | 2 | max members a struct field's preview `value` text shows (clamped 0..6; 0 = no preview) |
| `fill_gaps` | false | "Guess What" — synthesise leaves for unreflected holes |
| `lean` | false | **omit the keys a CE XML export never reads** (see below) |

#### `lean: true` — the export payload shape (build 2351)

Measured ([multipipe-eval.md](multipipe-eval.md) §10.6): of a real Copy CE XML's
`walk_instance` bytes, the per-instance header is **99% dead** and per-field keys are
**16.7% unused / 18.6% CSX-only**, with inline array elements **44.6% unused** —
`elements[].h` alone is ~9% of the whole payload. `lean` drops exactly those, which
attacks the payload-proportional IPC *and* the UI-side JSON parse that batching
cannot touch.

It is **subtractive only** — a lean object is the full object minus keys, never a
different encoding. Consequences that matter: a client needs no new parsing branch
(a missing key already falls back to its default), and an **older DLL that does not
know the flag simply returns the full shape**, which is still correct.

Dropped when `lean` is set:

| level | keys |
|---|---|
| instance | `name`, `class`, `class_addr`, `outer`, `outer_name`, `outer_class`, `props_size`, `gap_fill_skipped` (kept: `addr`, `stale`, `unreadable`, `no_header`, `enum_names_failed`, and `is_definition`, without which an exporter lays a type's member layout out as the pointee's data -- `[CEXML-DEFINITION-VIEW-AS-DATA]`) |
| field | `hex`, `value`, `str_value`, `enum_name`, `enum_value`, `ptr_name`, `bool_mask`, `bool_byte_offset`, `array_inner_addr` |
| `elements[]` | `h`, `pn` |
| `elements[].sf[]` | `v` (**`pn` is kept** here, unlike in `elements[]`) |
| `map_elements[]` / `set_elements[]` | `kh` (**`vh` is kept** — the exporter parses it as a little-endian int for the value DropDownList) |

**Who may ask for it.** The CE XML export path only. CSX (Structure Dissect) and the
Live Walker grid genuinely read `hex` / `value` / `bool_mask` / `bool_byte_offset`, so
the shared resolver defaults to the full shape and only the CE XML callers opt in.
`WalkInstanceLeanTests` pins the contract by running the same export over full and
lean payloads and demanding byte-identical XML.

### walk_world

```jsonc
{
  "id": 11, "ok": true,
  "world_addr": "0x7FF6CC000000",
  "world_name": "ThirdPersonMap",
  "level_addr": "0x7FF6DD000000",
  "level_name": "PersistentLevel",
  "level_offset": 304,          // PersistentLevel's offset in the UWorld class, found by reflection
  "actors": [
    { "addr": "0x7FF6AA000000", "name": "BP_Player_C_0", "index": 344179, "class": "BP_Player_C",
      "components": [ { "addr": "0x7FF6AA100000", "name": "CharacterMesh0", "class": "SkeletalMeshComponent" } ] },
    { "addr": "0x7FF6AB000000", "name": "BP_Enemy_C_0",  "index": 344200, "class": "BP_Enemy_C", "components": [] }
  ],
  "actor_count": 2,             // actors in this reply (at most `limit`)
  "actor_total": 2,             // actors in the whole level; -1 when the pass did not finish
  "truncated":   false          // more actors exist than `limit`
}

// No world at all (GWorld reads 0 and GObjects holds no UWorld other than its CDO):
{ "id": 11, "ok": false, "error": "GWorld not found — no UWorld instance in GObjects" }

// PersistentLevel could not be reached: ok:true, world_addr / world_name and an error, no actors key:
{ "id": 11, "ok": true, "world_addr": "0x...", "world_name": "...",
  "error": "PersistentLevel is null (CDO or uninitialized world instance)" }
// or "PersistentLevel field not found in UWorld class (WalkClass returned N fields)"
```

When GWorld reads 0, the DLL walks the first UWorld in GObjects that is not a class default object, and says nothing
about it in the reply. The actor list is derived from the objects derived from `AActor` whose Outer is the level (not
read from `ULevel::Actors`, which carries no `UPROPERTY`); `components` are each actor's `ActorComponent`s outered to
it (at most 64). Two more `ok:true` cases carry an `error` with the actors found: a cancelled pass (the list is
partial, `actor_total` -1) and a level with no actor outered to it (`actor_total` -1).

### find_instances

```jsonc
{
  "id": 12, "ok": true,
  "total":     308,            // returned instance count (== instances.length, <= limit)
  "scanned":   58432,          // GObjects indices walked (full array)
  "non_null":  41020,
  "named":     40998,
  "truncated": true,           // more NON-EXCLUDED matches exist than the cap returned
  "instances": [
    {
      "addr":  "0x7FF6AA000000",
      "name":  "BP_Player_C_0",
      "class": "BP_Player_C",
      "class_addr": "0x7FF123456000",  // the UClass ("" when unknown); key for find_functions_by_class
      "index": 344179,         // InternalIndex (client-side sort)
      "outer": "0x7FF6BB000000"
    }
  ],
  // Class-noise picker: full-pool histogram (Top-40, count desc) tallied over the
  // whole matched set PRE-exclude — so an excluded class (or one whose instances
  // all sit past the cap) still appears here and can be unticked to restore it.
  "class_histogram": [ { "class_name": "StaticMeshActor", "count": 8046 }, ... ],
  "class_distinct":  279        // true distinct matched-class count (>= histogram length)
  // "derived": true            // only when the request had it: found by class derivation, not by name
}
```

Request params: `exact_match` (substring vs exact class-name match),
`name_filter` (object-name substring; see the request above) and
`newest_first` (default `false`). The pipe path walks the whole array (it does not stop
at `limit`), but rows are taken in walk order, ascending, until `limit` is reached,
so the default returns the **lowest** indices — the class-default object
/ template / earliest instances (good for finding a Blueprint's defaults), and
for a high-population class the **newest** instances are truncated off the end.
`newest_first: true` walks from the high (most-recently-allocated) end instead,
so the just-spawned instances survive the cap (e.g. catch an enemy that just
appeared). `index` (InternalIndex) is returned per instance for client-side sort.

`exclude_classes` (optional string array) is the **server-side class-noise
filter**: matched rows whose class is in the set are skipped BEFORE they consume a
`limit` slot (comparison is EXACT + case-sensitive — names come from
`class_histogram`, correctly cased). Because the histogram is tallied over the full
matched pool *pre-exclude* and *independently of the cap*, the picker can still show
— and untick — a class whose instances were all excluded or pushed past the cap.
The DLL scans the whole array for this path (the cheap internal callers that don't
need the histogram keep the old early-exit at `limit`). `truncated` now means "more
non-excluded matches exist than were returned" — narrow the query, exclude more
noise, or raise `limit`.

### find_live_instance

```jsonc
{ "id": 12, "ok": true, "pick": "live", "scanned": 24530,
  "addr": "0x7FF6AA000000", "name": "BP_PlayerController_C_0", "class": "BP_PlayerController_C",
  "class_addr": "0x7FF6CC000000" }

// Nothing of the class is live (only its class default object and templates, or nothing at all):
{ "id": 12, "ok": true, "pick": "none", "scanned": 24530 }
```

`[MAINWINDOW-NAVIGATE-EXACT-NAME]` The object a UI opens in Live Walker or searches a path from
(`Aura::FindLiveInstanceOf`). It walks the object array as the resolver `invoke_function` uses for a `class_name`
does (`Aura::ResolveUserInstance`):

* class **derivation**, so a class whose live objects are all of a subclass answers one of them (`class` names the
  object's own class);
* **never a template** -- a class default object, one of its default subobjects or a Blueprint component template
  (`TemplateOf`);
* **never a destroyed** object that garbage collection has not taken yet (`[INVOKE-PICK-GARBAGE]`: it has left its
  level, so no path search from it, nor an invoke on it, does what was asked). An object that a collection in progress
  has only marked Unreachable is not destroyed, and is still picked (from build 3686);
* an object a Debug Camera controller is or owns only when nothing else is live (`pick: "debug_camera_owned"`).

It differs from that resolver in two ways:

* an object of the named class **itself** comes before a subclass's met first, because a function's row names the
  class that declares it and Live Walker lists an object's own class's functions, not its superclasses';
* there is **no partial-name fallback**, and its class-default pick (an invoke's fallback: a static function runs
  on a class default object) answers `none`.

`addr`, `name`, `class` and `class_addr` are present only with an object. `scanned` is the size of the object array
when the walk began, not the number of entries it looked at: it stops at the first object of the class itself. A
walk cut short (the client went away) is an error, not `none`. Not `find_instances`, whose class gate is a name
test -- `exact_match` is name equality -- and which lists templates on purpose. Runs on the bulk lane. A DLL older
than this command answers `Unknown command`; the UI then falls back to `find_instances` (`exact_match`, the first
object not named `Default__*`) and marks the answer `legacy`.

### find_objects_with_outer

```jsonc
{ "id": 12, "ok": true, "total": 2, "scanned": 46289, "truncated": false, "aborted": false,
  "objects": [
    { "addr": "0x7FEFBBFBB000", "index": 33672, "name": "BCS_PlayerProgressSubsystem_2147482475",
      "class": "BCS_PlayerProgressSubsystem", "class_addr": "0x7FE8DC10CE80" },
    { "addr": "0x7FEFBBFC1000", "index": 33680, "name": "SomeOtherSubsystem_0",
      "class": "SomeOtherSubsystem", "class_addr": "0x7FE8DC10D100" } ] }
```

`[LW-OWNED-OBJECTS]` The objects whose `OuterPrivate` is `addr`, in object-array order (`Aura::FindObjectsWithOuter`):
direct children only, like UE's `GetObjectsWithOuter(..., bIncludeNestedObjects=false)`. It answers the ownership a
reflected field need not show: a GameInstance keeps its subsystems in a C++ map no property describes, so neither
`walk_instance` nor `find_refs_to_uobject` sees that link, yet each subsystem's Outer is the GameInstance.

`limit` defaults to 1000 and is clamped to 1..50000. The walk reads every entry either way, so `truncated` is exact.
`aborted` is true when the client went away mid-walk: the list is then partial. `scanned` is the size of the object
array when the walk began. A missing, unparsable or null `addr` is an error: packages have a null Outer, and a list
of every root package is a different question. `class_addr` is empty when the class could not be read. Runs on the
bulk lane. A DLL older than this command answers `Unknown command`.

### find_by_address

```jsonc
// Exact match (query addr == UObject base)
{
  "id": 8, "ok": true, "found": true, "match_type": "exact", "match_kind": "exact",
  "addr":            "0x7FF123456000",
  "index":           12345,
  "name":            "BP_Player_C_0",
  "class":           "BP_Player_C",
  "outer":           "0x7FF6BB000000",
  "offset_from_base": 0,
  "query_addr":      "7FF123456000"    // echoes the request string as sent
}

// Contains match (query addr is inside a UObject)
{
  "id": 8, "ok": true, "found": true, "match_type": "contains", "match_kind": "contains",
  "addr":            "0x7FF123456000",
  "index":           12345,
  "name":            "BP_Player_C_0",
  "class":           "BP_Player_C",
  "outer":           "0x7FF6BB000000",
  "offset_from_base": 1929,
  "query_addr":      "7FF123456789"
}

// Not found: the container scan always runs on a miss, so a miss still carries
// container_scan and container_matches (empty when nothing matched)
{ "id": 8, "ok": true, "found": false, "container_scan": { ... }, "container_matches": [] }
```

`match_type` is the legacy two-value form (`exact` / `contains`). `match_kind` is the precise one: `exact`,
`contains`, `backward` or `nearest` -- `nearest` is a low-confidence fallback (the address lies past the object's
PropertiesSize), not containment. `query_addr` is sent only with `found: true`.

**Container-aware lookup.** Request may set `"scan_containers": true` to also
attribute addresses that fall inside a UObject's heap-allocated container buffer
(TArray/TSet/TMap data — these don't fall within any UObject's PropertiesSize).
`"container_depth": N` (default 1 = shallow only) opts into a **recursive deep
descent**: when the fast shallow scan finds nothing, the DLL descends struct-array
/ map-value / set elements up to depth N to locate values in *separately-allocated*
nested containers (e.g. a `TArray<int>` whose header is inline in a struct element
but whose data lives elsewhere). `"container_elem_cap": M` (default 256) caps how
many elements are probed per container during that descent (UI-configurable via the
Options flyout). The deep scan runs only on a shallow miss (common case stays
fast), is bounded by the element cap + the 15s deadline, and early-outs on the
first match.

```jsonc
// Container match(es). Shallow 1-level hit has no "nested_chain"; a deeply-nested
// value carries the full chain (outermost stays in the match fields, each deeper
// hop in nested_chain; the last hop's intra_offset locates the value).
{
  "id": 8, "ok": true, "found": false,
  // container_scan describes the pass that produced the answer. When "deep_scan" is
  // true BOTH passes ran and their stats are FOLDED: counters + classes_primed from the
  // deep pass (the one that answered), duration_ms SUMMED (the caller waited for both),
  // deadline_hit the OR of the two. Until audit #5 Z12 the deep stats replaced the
  // shallow ones only when the deep pass found NOTHING — so a deep SUCCESS reported
  // counters describing a pass unrelated to the answer and dropped the deep pass's own
  // deadline flag. ⚠ "deep_scan": true also means a SECOND bound applied that no counter
  // here expresses: the per-container element probe cap (request "container_elem_cap",
  // default 256). A deep miss is therefore not proof of absence.
  "container_scan": {
    "objects_scanned": 28116, "objects_total": 28116,
    "classes_primed": 4382, "duration_ms": 51,
    "deadline_hit": false, "deep_scan": true
  },
  "container_matches": [
    {
      "owner_addr": "0x2294EDBE830", "owner_index": 17231,
      "owner_name": "BP_LifeSaveData_C", "owner_class": "BP_LifeSaveData_C",
      "field_offset": 1240, "field_name": "SaveSlotList", "field_type": "ArrayProperty",
      "inner_type": "StructProperty", "element_index": 1, "element_size": 1280,
      "intra_offset": 0, "data_addr": "0x226CD6A5000", "count": 4,
      "map_value_side": false,   // a Map only: the value of the pair (true) or its key (false)
      "nested_chain": [
        { "field_name": "MsTuneData.MsTunes", "field_type": "MapProperty",
          "element_index": 0, "element_size": 96, "intra_offset": 0,
          "data_addr": "...", "map_value_side": true },
        { "field_name": "WeaponTuneList", "field_type": "ArrayProperty",
          "element_index": 0, "element_size": 64, "intra_offset": 0, "data_addr": "..." },
        { "field_name": "Tunes", "field_type": "ArrayProperty", "inner_type": "IntProperty",
          "element_index": 42, "element_size": 4, "intra_offset": 0, "data_addr": "0x228F1251B40" }
      ]
    }
  ]
}
```

### find_refs_to_uobject

Reverse reference scan. `references[]` lists each UObject that holds a pointer
to the target via a reflected field (or a container slot). Map matches set
`field_name` to `<owningField>.Key` or `.Value`; array/set element matches
populate `element_index` (otherwise `-1`).

```jsonc
{
  "id": 30, "ok": true,
  "query_addr": "7FF6AA000000",
  "scan": {
    "objects_scanned": 1180536,
    "objects_total":   1180536,
    "classes_primed":  6234,
    "duration_ms":     224,
    "deadline_hit":    false,
    "sparse_unlocated": 0,    // sparse delegates found but unreadable: their bindings are MISSING
    "sparse_skipped":  false  // [R7-A-01] [R7-S2] [R7-X2] the sparse-delegate pass did not run: compact sets, a
                              // storage key that is not a raw pointer, a refused header, or a storage that was
                              // never located. The pass runs from UE 4.23.
  },
  "references": [
    {
      "owner_addr":   "0x7FF6BB100000",
      "owner_index":  98231,
      "owner_name":   "BP_PlayerState_C_0",
      "owner_class":  "BP_PlayerState_C",
      "field_offset": 0x2A8,
      "field_name":   "ActiveAbilities",
      "field_type":   "ArrayProperty",
      "inner_type":   "ObjectProperty",
      "element_index": 3
    }
  ]
}
```

Cache is per-class and persists for DLL lifetime — a cold scan on a 1.18M-object
game is typically ~200-300ms; warm scans are ~70ms. Hard deadline is 30s
(`deadline_hit: true` indicates the scan was truncated and the UI should offer
a re-run after warm-up).

### get_related_objects

Forward owned-object graph for one UObject ("Related Objects" panel). `related[]`
lists, in this order: the object itself (`relation: "Self"`), its `Class` and
`Outer`, its `Controller`/`Pawn` counterpart (reflected by field name), then the
sub-objects it OWNS, discovered by a bounded owned walk up to depth 3 over
outgoing object pointers gated by an Outer-chain ownership test (the same
mechanism the cross-object group scan uses):

- **depth 1** — direct owned sub-objects (`UActorComponent`s, custom
  Health/Stats components, the GAS `AbilitySystemComponent`);
- **depth 2-3** — each sub-object's owned objects (the ASC's `UAttributeSet`s),
  so a GAS AttributeSet is reached even when nested behind a stats/ability layer:
  pawn → stats component → ASC → AttributeSet (some games — e.g. TQ2 — don't hang
  the ASC directly off the actor, so depth 2 reached only the ASC from the pawn).

`relation` is one of `Self` / `Class` / `Outer` / `Controller` / `Pawn` /
`AbilitySystem (ASC)` / `AttributeSet` / `Owned Component` / `Owned Object` (the
ASC/AttributeSet/Component labels are a class-name convenience on top of the
structural walk, not the discovery filter). `field_name` is the field/path on
`parent_addr` that points here (empty for Self/Class/Outer); `field_offset` is
the offset within the parent (-1 when N/A). Fast and bounded — no full GObjects
scan; the reverse "who points AT this object" view is `find_refs_to_uobject`.

```jsonc
{
  "id": 32, "ok": true,
  "query_addr": "7FF6AA000000",
  "related": [
    { "addr": "0x7FF6AA000000", "index": 100, "name": "BP_Enemy_C_0",
      "class": "BP_Enemy_C", "relation": "Self",
      "field_name": "", "field_offset": -1, "depth": 0, "parent_addr": "0x0" },
    { "addr": "0x7FF6BB000000", "index": 200, "name": "AbilitySystem_0",
      "class": "AbilitySystemComponent", "relation": "AbilitySystem (ASC)",
      "field_name": "AbilitySystem", "field_offset": 0x2A8, "depth": 1,
      "parent_addr": "0x7FF6AA000000" },
    { "addr": "0x7FF6CC000000", "index": 300, "name": "HealthSet_0",
      "class": "MyHealthAttributeSet", "relation": "AttributeSet",
      "field_name": "SpawnedAttributes[0]", "field_offset": 0x1B0, "depth": 2,
      "parent_addr": "0x7FF6BB000000" }
  ],
  "stops": {                                   // [W4-RELATED-STOPS] absent from older DLLs
    "result_cap_hit": false, "max_results": 128,     // related[] is full and more exist
    "owned_cap_hit": false,  "max_owned": 128,       // the owned walk stopped after max_owned sub-objects
    "visit_cap_hit": false,  "max_visited": 200000,  // it stopped after following max_visited pointers
    "deadline_hit": false,   "deadline_ms": 8000,    // it ran out of its time budget
    "cancelled": false                               // the command was cancelled
  }
}
```

`stops` says why the walk stopped short, one boolean per cause, with the limit each one ran under. The same shape,
from the same encoder, rides `find_stealth_meter`, whose search runs over this walk's list.

### get_current_target

Auto-detect the actor the local player is currently targeting / focused on
("Related Objects" Phase 2, the `Edel` module). Resolves the player chain
(GWorld → `OwningGameInstance` → `LocalPlayers[0]` → `PlayerController` → `Pawn`,
with the same instance-scan + DebugCamera-hop fallbacks as teleport), enumerates
the outgoing object pointers of {PC, Pawn, their depth-1 owned `ActorComponent`s},
and **scores** each candidate: kept only if it walks like an `AActor` (a bounded
super-class FName walk), excludes the player's own PC/Pawn, and ranks by a
structural-gate-then-keyword formula (+50 positive-keyword, +30 is-Pawn / +15
is-Actor, −40 infra-negative like `ViewTarget`/`Owner`/`camera`, −60 not-Actor,
+10 near-combat source, +5 real GObjects index). The English keyword table is a
scoring boost, not a gate, so the detector degrades to a ranked guess-list on
non-English / obfuscated games instead of returning nothing.

The chain diagnostics (`resolved`/`world`/`player_controller`/`player_pawn`/`note`)
are ALWAYS present so the UI can say exactly where detection stopped.
`resolved` is true only when the chain reached a Pawn AND the top candidate has a
positive `score` that clears the runner-up by a ≥20 margin (the confident
auto-pick — a guard against arbitrarily picking one of several equally-plausible
actors); otherwise candidates may still be returned as weak guesses the user
picks from manually. Read-only, fast, bounded (no full
GObjects scan except the PC instance-scan fallback).

```jsonc
{
  "id": 33, "ok": true,
  "resolved": true,
  "world": "0x1AD00000000",
  "player_controller": "0x7FF6AA000000",
  "player_pawn": "0x7FF6BB000000",
  "note": "Detected target: Enemy_0 (BP_Enemy_C) — score 95 via CurrentTarget.",
  "candidates": [
    { "addr": "0x7FF6CC000000", "index": 500, "name": "Enemy_0",
      "class": "BP_Enemy_C", "score": 95,
      "source_addr": "0x7FF6AA000000", "source_class": "BP_PlayerController_C",
      "field_name": "CurrentTarget", "field_offset": 0x3C0,
      "reason": "field 'CurrentTarget', is-Pawn" },
    { "addr": "0x7FF6DD000000", "index": 600, "name": "Ally_0",
      "class": "BP_Ally_C", "score": 45,
      "source_addr": "0x7FF6BB000000", "source_class": "BP_Pawn_C",
      "field_name": "FocusActor", "field_offset": -1,
      "reason": "field 'FocusActor', is-Pawn" }
  ]
}
```

### find_path_from_gworld

Forward object-graph path search ("Locate in GWorld") — the inverse of
`find_refs_to_uobject`. Computes the SHORTEST (fewest-hop) pointer chain from the
live `UWorld` (GWorld) down to a target, by breadth-first walking the same
outgoing object-pointer edges the reverse search uses (direct Object/Class/
Interface, Weak/Soft/Lazy, TArray/TMap/TSet of objects, and fields nested in
StructProperty to depth 3). Reuses the per-class reference-metadata cache.

Request:

```jsonc
{
  "id": 31, "cmd": "find_path_from_gworld",
  "target": "0x7FF6BB100000",     // address to locate (a UObject, or a value inside one)
  "object_addr": "0x7FF6BB100000",// OPTIONAL — the owning UObject if the caller already
                                  //   knows it (Value Search / Instance Finder); skips the
                                  //   FindByAddress resolution scan
  "max_depth": 5,                 // max pointer hops from GWorld (default 5; the search clamps it to 1..32,
                                  //   a value of 0 or less meaning 5; the reply echoes the raw request value)
  "root_kind": "gworld",          // OPTIONAL — "gworld" (default) or "engine" (root at UGameEngine)
  "deep": false,                  // OPTIONAL — opt-in deep BFS (default off): ALSO follow object
                                  //   pointers inside ONE struct-element container level
                                  //   (TArray<FStruct>/TSet<FStruct>/TMap<*,FStruct> whose element
                                  //   struct holds a UObject*) — reaches objects referenced ONLY
                                  //   from a struct-array element. The graph analogue of Value
                                  //   Search "Deep". Heavier (reads each struct-array's elements
                                  //   per visited node); each edge is one CE-splittable hop
                                  //   (elem_stride + elem_value_offset point at the pointer).
  "container_depth": 1,           // OPTIONAL — >1 attributes a BARE value address inside a deeply-
                                  //   nested heap container to its owning UObject via the deep
                                  //   container scan (FindInContainersDeep), instead of returning
                                  //   invalid_target. Ignored when object_addr parses to a non-zero
                                  //   address (an object_addr of 0 or unparsable falls back to the lookup).
  "container_elem_cap": 256       // OPTIONAL — elements probed per container in that deep scan (default 256)
}
```

Response (`steps` is the path `root → steps[0].to → … → target_obj`; empty when
the target IS the root). When no path exists within the depth budget, `found` is
false and `status` explains why:

```jsonc
{
  "id": 31, "ok": true,
  "found": true,
  "status": "ok",               // ok / ok_via_level / not_reachable / visited_cap / deadline / cancelled / invalid /
                                //   reconstruct_error, or the early answers no_gworld / no_engine (root_kind "engine")
                                //   / invalid_target. no_gworld / no_engine send only found, status and root_kind;
                                //   invalid_target only found and status.
  "root_kind": "gworld",
  "root_addr":  "0x7FF6AA000000",
  "root_name":  "World_0",
  "target_obj": "0x7FF6BB100000",
  "target_name":  "BP_PlayerState_C_0",
  "target_class": "BP_PlayerState_C",
  "target_intra_offset": 0,      // (value addr - target_obj); >0 when target was a value inside the object
  "max_depth": 5,                // the request value as sent (before the 1..32 clamp)
  "deep":      false,
  "depth":     4,                // hop count (== steps.length)
  "visited":   18342,            // distinct objects discovered (both passes when raw_pass is present)
  "duration_ms": 120,
  "raw_pass": "replaced",        // OPTIONAL — present only when the shortest path went through a handle
                                 //   (via_handle) and a raw-only second pass ran: "replaced" = a raw path
                                 //   within max_depth replaced it; else why the handle path stayed:
                                 //   "not_reachable" / "visited_cap" / "aborted" (the deadline is shared)
  "skipped_handle_hops": 2,      // OPTIONAL — with raw_pass "replaced": hops of the handle path skipped
  "steps": [
    // ⚠ Addresses AND field_offsets below are PLACEHOLDERS — do not mine them, the
    // layout is per-build and every offset here is resolved at runtime. What IS real
    // is the shape: both fields are reflected UPROPERTYs (UWorld::GameState,
    // AGameStateBase::PlayerArray), and this is a logged path — Elliot 2026-07-23,
    // GWorld > GameState > PlayerArray[0] > PawnPrivate > … (see docs/todo.md).
    { "from": "0x7FF6AA000000", "to": "0x7FF6AA001000",
      "field_offset": 0x1D8, "field_name": "GameState",
      "field_type": "ObjectProperty", "element_index": -1,
      "to_name": "BP_GameState_C_0", "to_class": "BP_GameState_C" },
    { "from": "0x7FF6AA001000", "to": "0x7FF6AA002000",
      "field_offset": 0x2A8, "field_name": "PlayerArray",
      "field_type": "ArrayProperty", "inner_type": "ObjectProperty", "element_index": 0,
      "to_name": "BP_PlayerState_C_0", "to_class": "BP_PlayerState_C" }
    // … → target_obj
  ]
}
```

⚠ **Every step the forward BFS emits is a REFLECTED property hop, with one exception:
the subsystem collection step below** — it enumerates `GetClassRefMeta`, so any other
field with no `UPROPERTY` can never appear. In particular
`ULevel::Actors` is a plain C++ member (`Engine/Classes/Engine/Level.h:429`,
`TArray<TObjectPtr<AActor>> Actors;`, no `UPROPERTY` — contrast
`DestroyedReplicatedStaticActors` at `:886`, which has one), so **there is no
`GWorld → PersistentLevel → Actors[k]` step and never was**; audit #5 F8/F9. The
only way a level actor enters a path is the synthetic `ok_via_level` recovery below.

The UI replaces the Live Walker breadcrumb spine with this path. For a property
VALUE it lands on `target_obj` and scrolls to the value field; for an OBJECT /
class instance it stops at the parent (drops the final node) and highlights the
pointer field, without drilling into the target. BFS first-hit == shortest hops.

[LOCATE-PREFER-RAW-PATH] When that shortest path goes through a handle (`via_handle`: a weak pointer
or a delegate binding, which no CE pointer chain can follow), the DLL searches again over raw edges only,
within the same `max_depth` and deadline, and answers that path when one exists: the fewest hops among
raw paths. It never turns a found path into a failure; `raw_pass` says which way it went.

**`ok_via_level` recovery (streaming / World-Partition actors).** When the plain
BFS returns `not_reachable` and the target is (or is owned by) an actor whose
`ULevel` isn't forward-reachable from the world, the DLL recovers the chain
through the world's level list: it reaches the owning `ULevel` by its
`OwningWorld` back-reference (an actor's Outer IS its level) and returns
`found: true` with `status: "ok_via_level"`.

⚠ **The FIRST TWO steps are both SYNTHETIC** — neither is a pointer deref, and a
CE chain must not be built through either:

| step | `field_name` | `field_type` | `field_offset` | `element_index` |
|---|---|---|---|---|
| `world → level` | `Levels` | `WorldLevel` | `-1` | `-1` |
| `level → actor` | `Actors` | `LevelActor` | `-1` | `-1` |

Both are back-references, not forward static pointers (`dll/src/Aura.cpp:4085-4105`).
There is **no membership lookup and no array index**: `ULevel::Actors` carries no
`UPROPERTY`, so audit #5 F8 deleted the lookup outright — the Outer climb exits only
with `level = GetOuter(actor)`, so membership is guaranteed by construction and `-1`
is the honest answer for both the offset and the index. Only the TAIL steps
(`actor → … → target`, empty when the target IS the actor) are real reflected edges.

So the chain is for in-tool reachability / Live Walker navigation, **not** a clean CE
pointer chain — the UI renders an offset-less hop as a navigation anchor
(`IsPointerDeref=false`) and the CE exporter re-roots at the deepest such hop rather
than fabricating an offset for it. A truly unreferenced actor not in any world level
still returns `not_reachable`.
20s deadline; also bails on `Cancel::Requested()` (pipe disconnect / shutdown).
MulticastSparseDelegateProperty edges are intentionally NOT followed (their
bindings live in a CoreUObject-global TMap — a per-node global walk would be
prohibitively expensive).

**Deep traversal (`deep: true`).** The forward BFS additionally follows object
pointers stored inside ONE struct-element container level — a `UObject*` held by
a `TArray<FStruct>` / `TSet<FStruct>` / `TMap<*,FStruct>` element struct (incl.
nested in an inline sub-struct, which the metadata flattens to a fixed
element-relative offset). The emitted step carries `field_type` =
`ArrayProperty`/`SetProperty`/`MapProperty`, `inner_type` = `StructProperty`,
`element_index`, `elem_stride` (the element/pair stride) and `elem_value_offset`
(the pointer's offset within the element), so the UI splits it into a container
deref + an element-pointer deref at `element_index*elem_stride +
elem_value_offset` — a faithful CE pointer chain. Object containers nested INSIDE
the element struct (two container levels) are deliberately NOT followed: they
cannot be expressed as a single splittable hop. Bounded by a per-container
element cap plus the deadline / visited cap. Default off (heavier).

**Subsystem collection steps** `[LW-SUBSYSTEM-COLLECTION]`. A `UWorld`,
`UGameInstance`, `ULocalPlayer` or `UEngine` -- or any object that embeds an
`FObjectSubsystemCollection` -- holds its subsystems in a C++
`TMap<UClass*, USubsystem*>` with no `UPROPERTY`, so no reflected edge reaches them.
The search indexes the live subsystems by their Outer once, and for each owner it
meets finds that map **by its shape**: the one sparse array in the owner class's
unreflected bytes whose every allocated slot holds a subsystem keyed by its own class
and outered to the owner (and holding a subsystem the index saw). The step it emits
has the shape of a reflected TMap value step:

| key | value |
|---|---|
| `field_name` | `(SubsystemCollection).Value` (parenthesised: no reflected name can collide) |
| `field_type` / `inner_type` | `MapProperty` / `ClassProperty → ObjectProperty` |
| `field_offset` | the map's offset in the owner -- found per process, never a baked constant |
| `element_index` | the subsystem's sparse index in the map |
| `elem_stride` / `elem_value_offset` | the pair stride (0x18) and the value's offset in it (8), both computed |
| `via_handle` | absent: the step is a raw pointer chain, `[[owner]+field_offset]+element_index*elem_stride+elem_value_offset` |

These edges are taken **before** the owner's reflected ones, so a raw map pointer wins
over a weak field to the same subsystem. No new key: the UI splits the step as it
splits any TMap value step, and walk_instance shows the map as a `synthetic` row of
the same name (minus `.Value`) at the same offset.

⚠ Known limits -- each one refuses (no step), never guesses an offset:
- **The index is baked.** A CE chain through the step carries `element_index`, as
  every reflected TMap hop does; a subsystem that lands in another slot after a
  restart breaks that chain. The UI's bookmark re-resolve checks the element's class.
- **Two shape-valid maps in one owner** refuse, as does none. That includes an owner
  that really embeds two `FObjectSubsystemCollection`s whose subsystems are all live
  and pooled: both maps qualify, so that owner gets no subsystem step and Locate falls
  back to its reflected or handle paths -- never a chain through a guessed map.
- **UE 4.27 / 5.0 `UEngine`** holds its collection behind a heap pointer, which the
  inline scan does not follow: an engine subsystem is not reached through it.
- **Compact-set builds** (the 5.7+ opt-in) have no sparse array to read: no step.
- **UE < 4.22** has no `USubsystem`: no step.

### get_offsets

⚠ **The payload is FLAT, not nested.** `Renge::ApplyPayload` splices each key straight into the
response envelope (`for (it : data) res[it.key()] = ...`), so there is no `"offsets"` object to
index into. This section previously showed one, along with two key names the DLL has never
emitted (`case_preserving_name` → `case_preserving`, `offsets_validated` → `validated`) — a client
written from the old text parsed nothing at all. Keys below are the emitted set, verbatim from
`Fern.cpp`'s `CMD_GET_OFFSETS` handler.

```jsonc
{
  "id": 4, "ok": true,

  // --- always present ---
  "build_info":         "3369 ...",   // BuildStamp::VersionString()
  "validated":          true,          // DynOff::bOffsetsValidated — the probe agreed with itself
  "probe_ran":          true,          // the probe ran at all (false = defaults, untouched)
  "fallback_reason":    "",            // non-empty names WHICH probe gave up, e.g. "childprops-probe-failed"
  "use_fproperty":      true,          // false = UE4 <4.25 UProperty mode; selects the branch below
  "case_preserving":    false,         // WITH_CASE_PRESERVING_NAME. ⚠ the Name->Outer SLOT becomes
                                       // 0x10; sizeof(FName) is 0xC. See DynOff::bCasePreservingName.
  "fname_size":         8,             // DynOff::SizeofFName(): a measured 4 / 8 / 12, else 8 or 12
                                       // from case_preserving. Added 2026-10-27 ([DELEGATE-PAD-ALIGN]).
  "uobject_outer":      32,            // 0x20 standard, 0x28 case-preserving
  "ffieldclass_name":   0,             // FFieldClass::Name — 0x00 up to UE 5.7, 0x08 from 5.8, 0x30 on Phantom Blade Zero's layout
                                       // (5.8 made ~FFieldClass() virtual). ⚠ 0x00 is FOUR-WAY
                                       // ambiguous: <=5.7, probe gave up, probe gave up earlier,
                                       // or UProperty mode. Read `fallback_reason` before it.

  // --- UStruct spine (always present) ---
  "ustruct_super":      64,
  "ustruct_children":   72,
  "ustruct_childprops": 80,            // FField* chain; absent as a CHAIN in UProperty mode
  "ustruct_propssize":  88,
  "ustruct_script":     96,            // == propssize + 8 on every measured layout

  // --- FUObjectItem layout (always present; see Lineal.h) ---
  "item_packed":        false,
  "item_obj_offset":    0,             // 0x08 on the UE5.7+ reordered item
  "item_size":          24,            // 16 / 20 / 24 / 32 / 40 — 40 is a UE5.7+ Test build
  "item_layout_mode":   "classic",     // "classic" | "unpacked57" | "packed57"

  // --- ONE of these two blocks, chosen by use_fproperty ---

  // use_fproperty == true  (UE 4.25+ / UE5)
  "ffield_class":       8,
  "ffield_next":        32,
  "ffield_name":        40,
  "fproperty_elemsize": 60,            // 0x3C. ⚠ NOT 0x38 — that is ArrayDim (Grimoire.h)
  "fproperty_flags":    64,
  "fproperty_offset":   76,

  // use_fproperty == false (UE4 <4.25)
  "ufield_next":        40,
  "uproperty_elemsize": 52,
  "uproperty_flags":    56,
  "uproperty_offset":   68
}
```

### read_array_elements

```jsonc
{
  "id": 13, "ok": true,
  "total":      128,
  "read":       64,
  "inner_type": "FloatProperty",
  "elem_size":  4,
  "elements": [
    { "i": 0, "v": "100.5000000000", "h": "0000C842" },
    { "i": 1, "v": "200",            "h": "00004843" }
  ]
}
```

### get_ce_pointer_info

Builds a CE pointer chain (`ce_base` + `ce_offsets`) for a GObjects instance. Under the
UE5.7+ packed FUObjectItem layout a native CE chain cannot reconstruct the bit-packed
object pointer, so the response degrades to the absolute object address and sets
`packed_layout:true` + a `warning` (the chain won't survive a restart / ASLR rebase). A flat
(non-chunked) array degrades the same way, with `flat_layout:true`.

On the chunked direct layouts, `ce_base` is the array's **Objects field**: `gobjects_rva` plus
`objects_offset`, the latched preset row's offset of that field (0 for a stock array published at
ObjObjects, 0x10 for UE5-Extended at the FUObjectArray base, 0x28 for MindsEye-Extended, ...).
Cheat Engine reads `[base]` before it adds the first offset (N offsets are N reads), so the
Objects offset cannot be one of the offsets; three follow — the chunk in the table, the item's
UObject* in the chunk (`Aura::GetItemObjOffset()`: +0x00 classic, +0x08 UE5.7+ unpacked), and the
field. `[CEPTR-OBJECTS-2026-11-19]`; built by `Aura::BuildCeChunkedChain`.

```jsonc
// Direct (classic / unpacked57): Objects field → chunk → item → field
{ "id": 18, "ok": true, "packed_layout": false,
  "gobjects_rva": "0x1BA1820", "objects_offset": 16,
  "ce_base": "\"Game.exe\"+1BA1830",             // gobjects_rva + objects_offset
  "ce_offsets": [64, 264, 24] }                // [field, withinChunk*itemSize+objOff, chunkIndex*8]

// Packed57 (UNVERIFIED): degraded to the absolute object address
{ "id": 18, "ok": true, "packed_layout": true,
  "warning": "UE5.7+ packed FUObjectItem layout (UNVERIFIED): ... absolute address only ...",
  "ce_base": "0x1F809E08FB0", "ce_offsets": [64] }
```

### set_packed_consts

Runtime calibration / force-enable for the UE5.7+ **UNVERIFIED** packed FUObjectItem
reconstruction (no DLL rebuild). Leave a field unchanged with `align_bits<=0` /
`ptr_mask_bits=="0x0"` / `serial_off<0`. `force:true` switches the live layout to packed
unconditionally. Echoes the resulting mode + reconstructed `GObjects[0..7]` samples for
eyeball calibration (tweak constants until names look like real UObjects).

```jsonc
// Request
{ "id": 60, "cmd": "set_packed_consts",
  "align_bits": 3, "ptr_mask_bits": "0x3FFF", "force": true, "serial_off": 12 }

// Response
{ "id": 60, "ok": true,
  "item_packed": true, "item_layout_mode": "packed57", "item_obj_offset": 0, "item_size": 24,
  "samples": [ { "index": 0, "addr": "0x1F800000000", "name": "CoreUObject" }, ... ] }
```

> `get_pointers` (and `get_offsets`) additionally carry `item_layout_mode` /
> `item_packed` / `item_obj_offset` / `item_size` so the UI can flag the unverified
> packed mode (badge + export notes).

### read_mem / write_mem

```jsonc
// read_mem response
{ "id": 14, "ok": true, "bytes": "488B05ABCDEF12..." }   // continuous uppercase hex, no spaces

// write_mem request: expect (optional, build 3706+) is the bytes the caller read there, as many as bytes
{ "id": 15, "cmd": "write_mem", "addr": "7FF123456789", "bytes": "3F800000", "expect": "00000000" }
// write_mem response (build 3706+: the bytes it replaced)
{ "id": 15, "ok": true, "before": "00000000" }
// refused: nothing was written
{ "id": 15, "ok": false, "error": "Not written: ... is in executable memory (code); ...", "code": -21 }
{ "id": 15, "ok": false, "error": "Not written: the memory at ... changed since it was read", "code": -23,
  "current": "01000000" }
```

`[D2-3-WRITEMEM]` (build 3706+, every client): `write_mem` writes data that is writable as it stands. Code (`-21`),
read-only, guard, no-access and uncommitted pages (`-22`) are refused, and no page's protection is changed: before,
any page was made READWRITE for the write, which patched code and read-only data and restored the first page's
protection on every page of a multi-page write. With `expect`, a range that no longer holds those bytes is refused
(`-23`, with what is there now in `current`). `[WRITEMEM-OWN-IMAGE]` (build 3713+): a client whose requests are
marked `background` (the MCP server) is refused a range inside the DLL's own image (`-25`): its globals include the
Cheat Engine mailbox, and a write there would hand an invoke to the CE-owned poller, past the background deny list.
The codes are Grimoire.h's `WRITE_MEM_*`.

### walk_functions

Walk all UFunctions of a UClass. Returns each function with its property chain (`params`):
its parameters and, on a Blueprint function, its locals after them; `parm` tells them apart.
StructProperty entries include the sub-field layouts discovered by walking the UScriptStruct.

`"include_interfaces": true` ([VND584-04], added 2026-10-27) appends the functions the class gets
only through an interface its chain implements -- the names an invoke by name reaches through the
interfaces -- each with `"interface": "<InterfaceClassName>"`, the interface that declares it.
Without the flag the reply is the class's own functions, as before.

```jsonc
// Request
{ "id": 20, "cmd": "walk_functions", "addr": "7FF123456789" }

// Response
{
  "id": 20, "ok": true,
  "count": 1,
  "functions": [
    {
      "name": "SetAttribute",
      "full": "Function /Script/Game.Character.SetAttribute",
      "addr": "0x7FF601234500",
      "flags": 67109120,
      "num_parms": 1,
      "parms_size": 8,
      "ret_offset": 65535,
      "ret": "",
      "params": [
        {
          "name": "NewValue",
          "type": "StructProperty",
          "size": 8,
          "offset": 0,
          "out": false,
          "ret": false,
          "parm": true,
          "struct_type": "GameplayAttributeData",
          "struct_fields": [
            { "name": "BaseValue", "type": "FloatProperty", "offset": 0, "size": 4 },
            { "name": "CurrentValue", "type": "FloatProperty", "offset": 4, "size": 4 }
          ]
        }
      ]
    }
  ]
}
```

**`parm`** (bool, always sent from build 3622) — `[EXTPR-539-540-2026-10-02]`: CPF_Parm, read from the
same PropertyFlags word as `out` / `ret`. `true` for a parameter, the return value included; `false` for
a Blueprint function's locals (`CallFunc_*_ReturnValue`, `K2Node_*`, `Temp_*`), which follow the
parameters in the same chain at offsets past `parms_size`. An absent key means a DLL older than 3622,
which cannot tell the two apart; a reader then takes the leading `num_parms` entries, UE's own
definition of the parameter block. Measured on build 3622 with `tools/verify/d3_parm_flags.py`: on
Avowed, 15,820 locals in 1,126 Blueprint functions all came back `false`, and on every function with
parameters the `true` count equalled `num_parms`.

**`struct_fields[].bool_mask`** (optional, uint8) — [A3-FIRE-STRUCT-BOOLMASK]: a
`BoolProperty` sub-field PACKED into a byte it shares with sibling bools (`FHitResult`'s
`bBlockingHit` / `bStartPenetrating`) carries its single-bit FieldMask, and FIRE and Copy AA
Script read-modify-write that bit instead of stamping the whole byte. Absent = native or
unresolved: the whole-byte write. On UE5 the mask now comes from the FField walk itself
(`WalkFFieldChain`), which never collected it before.

**`struct_fields`** (optional): Present only for `StructProperty` params where the DLL
successfully walked the UScriptStruct's FField chain. Used by the UI as fallback when
`KnownStructLayouts` has no hardcoded definition for the struct type. Each sub-field
includes name, type, byte offset within the struct, and size. Nested StructProperty
sub-fields are not recursively expanded (Phase B scope).

### invoke_function

Invoke a UFunction via ProcessEvent. The DLL executes in-process, bypassing CE's
`executeCodeEx` (which uses `CreateRemoteThread` and is blocked by some games).

**Game-thread dispatch:** When available, the DLL hooks ProcessEvent with MinHook
and dispatches invocations to the game thread via a queue. This ensures correct
thread context for state-changing functions (UI, rendering, spawning). If the hook
is not available and the request has no `if_free`, the DLL falls back to a direct call from
the pipe handler thread (risky for state-changing operations but works for simple getters);
that path reports 0..-4 like a queued call. An `if_free` request never takes it (`code` -27).

```jsonc
// Request
{
  "id": 42,
  "cmd": "invoke_function",
  "func_name": "Attack",           // required
  "instance_addr": "0x7FF6AA000",  // optional (one of instance_addr / class_name required)
  "class_name": "BP_Player_C",     // optional: the first LIVE object of this class or a subclass
                                   // (one a Debug Camera controller is or owns only when no other
                                   // is live), else this class's own default object; a name no
                                   // class has is matched as part of a class name. Case-insensitive.
                                   // The same resolver as UE5_FindInstanceOfClass and the
                                   // mailbox's FIND_INSTANCE. [FINDINSTANCE-SUBSTRING-USERFACING]
  "class_path": "/Game/A.BP_Player_C", // optional, with class_name (from build 3853): the class's full path as
                                   // list_all_functions gives it. The object is then of the class at that
                                   // path or a subclass, never of another class of the same name, and no
                                   // partial name is tried. No class there: ok:false, "No class is loaded
                                   // at …", nothing invoked. [INVOKE-CLASS-PATH-2027-01-01]
  "parms_size": 16,                // optional -- the DLL reads UFunction::ParmsSize
                                   // itself and uses the LARGER of the two. Omitting it
                                   // is safe as of build 3350; before that it defaulted
                                   // to 0, and a zero-length buffer handed to
                                   // ProcessEvent overflowed the game's heap and came
                                   // back only as "-4 (exception during call)".
  "params_hex": "3F800000",        // optional: bytes copied to the start of the zero-filled parameter buffer, any
                                   // parameter type (lay them out at the offsets walk_function_props reports);
                                   // bytes past the buffer are dropped silently. Weak / soft object and class
                                   // slots take the plain address of a live object and interface slots the object
                                   // address: the DLL converts them before the call. A slot it cannot convert is
                                   // refused (ok:false, "Not invoked: <why>", no code).
  "expect_class_addr": "0x7FF6CC00", // optional: the class the caller's function list was read
                                   // from. When the class pointer at instance_addr reads another
                                   // non-zero value (the object was freed and its memory reused
                                   // while a dialog stayed open), nothing is invoked: ok:false,
                                   // "Not invoked: the object at … is no longer the <class> this
                                   // was opened on …". A freed slot still holding the old class
                                   // pointer passes; one reading 0 or unreadable answers "Failed
                                   // to read class …" first. Absent = no check. Also applied
                                   // to an object picked by class_name, as class EQUALITY (not
                                   // derivation): a caller sending class_name should not send it.
  // optional: string INPUT params. An FString is passed by value as
  // { Data*, Num, Max } (16 bytes) inline in the params buffer, and its Data
  // pointer must be a valid GAME-process address — which the UI can't allocate.
  // The DLL (injected) mallocs a char buffer, patches the struct at `off`, runs
  // ProcessEvent, then frees it (LEAKS on a -5 game-thread timeout to stay
  // crash-safe). Leave the corresponding 16-byte slots zeroed in params_hex.
  // Only send INPUT strings; an OUT FString must stay a zeroed/empty struct.
  "str_params": [
    { "off": 0, "wide": true,  "text": "Hero" },   // wide=true  -> UTF-16 FString
    { "off": 16, "wide": false, "text": "tag" }     // wide=false -> FUtf8String/FAnsiString bytes
  ]
}

// Response (success)
{
  "id": 42, "ok": true,
  "result": 0,
  "instance_addr": "0x7FF6AA000",
  "instance_class_addr": "0x7FF6CC00", // the class pointer read at instance_addr (from build
                                   // 3671; on every reply that has instance_addr). A caller that
                                   // keeps the address sends it back as expect_class_addr.
  "instance_pick": "live",         // how the object was chosen (from build 3675; on every reply
                                   // that has instance_addr): "address" (the caller sent one),
                                   // "live", "debug_camera_owned", "class_default", "partial_name",
                                   // "partial_name_default". The Console pins only "live" / "address".
                                   // A destroyed object GC has not collected yet is never picked
                                   // (from build 3685; at every step, a partial name's included,
                                   // from 3686). [INVOKE-PICK-GARBAGE]
  "instance_name": "CheatManager_0",       // the object's and its class's names, read before
  "instance_class_name": "CheatManager",   // the call (which may destroy the object)
  "instance_template": "",         // from build 3676: "" (a live object), "class_default", or "template" (a
                                   // class default object's default subobject, or another archetype)
  "template_owner_name": "Default__Character", // with "template": the class default object above it, or, for
                                   // an archetype with none, its own outer (e.g. a Blueprint class)
  "nonstatic_on_template": false,  // the WARNING verdict: the function is not static (by the flags the DLL
                                   // read, never direct_call) and the object is a template, where it may do
                                   // nothing or fault. Never a refusal. A static function on a class default
                                   // object (a function library) is false. Absent = an older DLL.
                                   // [INVOKE-NONSTATIC-ON-CDO]
  "func_addr": "0x7FF123ABC",
  "parms_size": 16,
  "result_hex": "3F80000000000000...",  // post-call buffer (out-params)
  "str_results": [                // from build 3687, after a call that returned 0 and only when the function has
                                   // one: each RETURN or OUT parameter of type StrProperty / Utf8StrProperty /
                                   // AnsiStrProperty, read here because its bytes in result_hex are only a
                                   // { Data, Num, Max } header pointing into the game's heap. Never a slot sent in
                                   // str_params (that buffer is freed after the call). read:false = the header names
                                   // text that did not read. The engine's allocation is never freed. [VND9-03]
    { "off": 16, "name": "ReturnValue", "text": "42", "read": true }
  ],
  "message": "ProcessEvent OK"
}

// Errors before anything is invoked (ok:false), for a class_name lookup:
//   "No instance found for class: X"          -- nothing usable (the UI's Self-Test matches this opening)
//   "Instance lookup for class X was cut short (...) -- nothing was invoked"
//                                             -- cancelled or shutting down; NOT "no instance"
//   "Function not found: F on OBJ (class C)"  -- names what the class name resolved to

// Response (ProcessEvent error): the success reply's other keys too (instance_*, func_addr, func_full,
// parms_size, and result_hex whenever the buffer is non-empty), with "error" in place of "message"
{
  "id": 42, "ok": true,
  "result": -2,
  "instance_addr": "0x7FF6AA000",
  "result_hex": "...",
  "error": "ProcessEvent error code -2 (vtable read failed)"
}
```

Error codes (`result`, on an `ok:true` reply):
- `0` = success
- `-1` = invalid args
- `-2` = vtable read failed
- `-3` = no usable ProcessEvent slot: none was found, or the one found was rejected because the game never called it
- `-4` = SEH exception during call
- `-5` = game-thread dispatch timeout (the invoke timeout, 5 s by default; see `set_invoke_timeout`) — game may be
  paused or unresponsive. The call stays queued and runs later: do not resend it.
- `-7` = the game-thread hook is down: the call was **never dispatched** (the queue refused it, or shutdown drained
  it). It is not the direct-call fallback, which reports 0..-4.
- `-8` = a repeating worker's invoke refused while the hook is down; not expected for a pipe call.

Refusals with `code` (`ok:false`, nothing ran) are below; `-26` is one of them: "Not invoked: dropped from the queue
before it ran -- its client left".

`[D2-3-INVOKE]` (build 3706+). Each queued call records the client that sent it (`if_free` and the owner come from the
request; CE's mailbox calls are CE's). Refusals, each `ok:false` with nothing queued or run:
- `if_free` while another client's call is still queued or running (a -5 one included): `code` `-20`,
  `hold: "invoke_queue"`, and the `holder`, as a hold's refusal. The UI sends no `if_free`, so its calls always queue.
  The rule covers every game-thread call an `if_free` command makes on its way: `set_debug_camera` answers (`ok:true`)
  `state` -25 with the same `code` / `hold` / `holder`, or `state` / `code` -27 with the hook down -- see "Debug
  Camera" -- and a pending ON counts as the debug camera held by the client that sent it.
- `if_free` while the ProcessEvent hook is down: `code` `-27`; such a call never runs off the game thread.
- From a client that marks its requests `background` (the MCP server), `code` `-24`: `direct_call`, a function whose
  flags cannot be read, a network RPC (`FUNC_Net`), or a name on the deny list (console commands and key binds, quit /
  level travel / streaming-level load and unload / restart, actor destruction, save-slot write / delete, timers,
  property setters and events that take a name, `ExecuteUbergraph_*`, achievement / leaderboard / in-app purchase
  writes, the debug-camera toggles -- see `set_debug_camera`), or an async action's `Activate` by its resolved full
  name (build 3717+). Voll.h's `InvokeRefusedForBackground`.
- A background client's call still queued when its process leaves is dropped and never runs (`code` `-26` to a caller
  still waiting).
- A background client's call of a latent function (a `LatentActionInfo` parameter, which names the function the engine
  calls when it finishes) is refused with `code` `-24` (build 3717+), when its parameters can be read; one whose
  parameters cannot be read is not refused for this outside a grant.
- **Under an invoke grant** (`[MCP-WRITE-GRANTS-2026-11-14]` Phase 1b, build 3717+): a background client sends
  `"grant": true` and `"expect_func_full"`, the full name of the function the grant names (`walk_functions`' `full`,
  e.g. `//Script/Engine/Actor.SetActorHiddenInGame`). Refused with `code` `-28` (`func_full` names the function
  resolved) when the function resolved is another one, ordinally; when it is a Blueprint event graph
  (`FUNC_UbergraphFunction`); when its parameters cannot be read whole; when a parameter reaches functions or
  properties by name (a delegate, a property path, a UFunction, or a name or string parameter named for a function,
  event, property, command, delegate or callback); and when the function is not static and the object is a class
  default or a template (warned, never refused, otherwise). A client that is not background has `grant` ignored.
- The reply of a call that ran or was queued, and a `-28` refusal, name the function resolved by full name
  (`func_full`, build 3717+); the other refusals do not.

### walk_instance_batch

N instance walks in ONE round-trip. **Measured justification** ([multipipe-eval.md](multipipe-eval.md)
§10.4): a Copy CE XML issued **20,357** single `walk_instance` calls, splitting as
dll 30% / **ipc 59-73%** / ui ~0%. Per call the round-trip overhead (0.16-0.21 ms) is roughly
**twice** the actual walk (0.08 ms) — so collapsing the calls, not changing the dispatch model, is
the lever. Chunk at ~200 (what the UI does).

The DLL implementation is a **trivial loop over the single-call path**, and both share one
serialiser, so each element is byte-identical to a `walk_instance` response.

```jsonc
// Request — per-item class_addr optional; array_limit / preview_limit / fill_gaps /
// lean may be set per batch (defaults) and overridden per item.
{ "id": 7, "cmd": "walk_instance_batch",
  "items": [ { "addr": "1F2A3B40", "class_addr": "1C0DE000" },
             { "addr": "1F2A3C80" } ],
  "array_limit": 64 }

// Response — "instances" is positionally aligned with "items".
{ "id": 7, "ok": true, "count": 2,
  "instances": [ { /* exactly a walk_instance payload */ }, { ... } ] }
```

A malformed item yields an empty object in its slot rather than aborting the batch, and the loop
honours the same cooperative cancel as every other bulk command. **The UI replays a chunk as single
calls** whenever the batch fails *or* returns the wrong number of rows — a short reply would
otherwise mis-pair results with addresses, which in a CE export is a wrong pointer chain that looks
perfectly valid.

### pipe_clients

Who holds this game's pipe connections ([PIPE-PER-PROCESS-2026-11-06] Stage C). The maintainer's policy: no client is
disconnected for idling, but who holds the connections can be seen. Read-only, answers before a scan.

```jsonc
{ "id": 1, "cmd": "pipe_clients" }
// → { "pipe": "\\\\.\\pipe\\UE5DumpBfx_668", "cap_in_force": 6, "build_cap": 6,
//     "clients": [ { "seq": 3, "pid": 4321, "exe": "python.exe", "connected_ms": 5000,
//                    "last_cmd": "get_pointers", "last_cmd_age_ms": 20, "in_flight": true,
//                    "phase": "Dispatching", "self": true, "background": false }, ... ] }
```

`background` (build 3704+) marks a connection whose requests carry `"background": true` (the MCP server): the exe
name cannot, since the MCP server is `UE5DumpUI.exe` too.

`cap_in_force` is the limit the pipe really has (a name an older copy of the DLL created keeps that copy's limit);
`build_cap` is this build's. `last_cmd` is empty and `last_cmd_age_ms` is -1 before a client's first command.
`phase` is one of `Reading`, `Dispatching`, `Writing`, `StoppingWatches`, `Unregistering`, `Done`.

**When every connection is taken**, no client can connect to ask, so the DLL writes the same list on its at-capacity
line in its pipe log, `%LOCALAPPDATA%\UE5CEDumper\Logs\<game>\pipe-0.log`:

```
PipeServer: all 6 pipe instances in use, waiting for a free slot -- \\.\pipe\UE5DumpBfx_668 holders=[{...},...] more=2
```

`more=N` counts the holders that did not fit one log line. The next `a pipe slot freed, resuming accept --
\\.\pipe\UE5DumpBfx_668` line supersedes it. The UI's Connect and `tools/verify/pipe_client.py` read it when a
connect finds every connection taken; the words are Grimoire.h's `PIPE_AT_CAPACITY_TEXT` / `PIPE_HOLDERS_TOKEN` /
`PIPE_HOLDERS_MORE_TOKEN` / `PIPE_SLOT_FREED_TEXT`.

### get_holds

Every hold whose owner the DLL records ([PIPE-PER-PROCESS-2026-11-06] Stage D2-1, build 3704+; General Rules, "Holds
and their owners"), whether it is in force now, and who holds it. Read-only, answers before a scan.

```jsonc
{ "id": 1, "cmd": "get_holds" }
// → { "holds": [
//      { "hold": "god_mode", "active": true,
//        "holder": { "kind": "client", "pid": 4321, "background": false, "you": false } },
//      { "hold": "time:global", "active": true,
//        "holder": { "kind": "client", "pid": 5555, "background": true, "you": true } },
//      { "hold": "fly", "active": false, "holder": { "kind": "none", "you": false } },
//      { "hold": "force_field:BP_Hero_C::bGodMode", "active": true, "holder": { "kind": "ce", "you": false } },
//      ... ],
//    "invokes": [                                   // build 3706+
//      { "holder": { "kind": "client", "pid": 4321, "background": false, "you": false }, "outstanding": 1 } ] }
```

`invokes` (`[D2-3-INVOKE]`, build 3706+): each client's game-thread calls still queued or running, a timed-out (-5)
one included, counted until the game thread answers it (a dropIfAbandoned conversion stops counting when its waiter
gives it up: it never runs); the DLL's own workers are left out. An `if_free` `invoke_function` is refused while
another client has one outstanding. A hold may carry `"pending": true`: a debug-camera ON on its way, which an
`if_free` request already counts as held by its sender.

`debug_camera` may carry `"release_owed": true` (`[DBGCAM-RELEASE-STALLED]`, build 3707+). It means a background
client's session ended while the game thread was stalled, so its release's OFF timed out and stays queued. On stock
UE 4.18-5.7 a queued OFF does not turn the camera off, so the DLL sends the OFF again once the queued one has run and
the game thread is running. It abandons the release instead when the camera has become someone's meanwhile (a client's
ON, CE's record, or an ON on its way). A stop of the pipe server (a CE Disable) drops a release still owed rather than
carrying it to the next start: nobody can be named the camera's holder until the clients reconnect, so the camera may
then stay on. The DLL's pipe log records each step.

The holds, always listed: `god_mode`, `foreground_lock`, `gravity_direction`, `fly`, `debug_camera`,
`movement:walk_speed`, `movement:gravity`, `movement:jump`, `time:global`, `time:pawn`; then one
`force_field:<class>::<field>` per force-field job there is. `active` is read from the module each time. `holder.kind`:
`client` (a pipe client's process; `pid` absent when it could not be read), `ce` (the mailbox), or `none` (nobody
recorded -- a hold that is active with no owner was set by a C ABI call or before the DLL recorded owners). `you` marks
the asker's own; `background`, a client whose holds end when it leaves. The names are Grimoire.h's `HOLD_*`.

### get_diagnostics / reset_diagnostics

Self-health telemetry (`Sense`). Read-only and safe to poll. Exists to answer the
question [multipipe-eval.md](multipipe-eval.md) leaves open: that doc names DLL-side
**serial-dispatch head-of-line blocking** as the root cause of UI lag and game-thread
CPU starvation as the CE-mailbox risk, but nothing measured either — so Phase 1
(non-blocking dispatch) was a blind decision. `busy_percent` plus the per-command
ranking is the evidence.

Timing is taken around Fern's `inFlight` window, i.e. exactly the CPU-bound,
pipe-free stretch during which that connection's dispatcher is unavailable.

```jsonc
// Request
{ "id": 1, "cmd": "get_diagnostics", "limit": 25 }   // limit = top-N commands, 0 = all

// Response
{
  "id": 1, "ok": true,
  "uptime_ms": 61234,            // since DLL start / last reset
  "total_dispatches": 842,
  "total_busy_ms": 9310,
  "busy_percent": 15.2,          // ← the headline: fraction of wall-clock a dispatcher was busy
  "gobjects_count": 486231,      // pool size over time = cheap GC / leak signal
  "commands": [                  // heaviest TOTAL first (who OWNS the dispatcher)
    { "cmd": "value_scan_begin", "count": 3, "total_ms": 8100,
      "max_ms": 4200,            // ← worst single dispatch = the spike a user feels
      "last_ms": 1900, "avg_ms": 2700.0 }
  ],
  "process": {                   // Tier 2 — Win32 only, no UE dependency
    "working_set_bytes": 734003200, "private_bytes": 812345678,
    "peak_working_set": 900000000, "handle_count": 1204, "thread_count": 61,
    "cpu_percent": 3.4           // -1 until a SECOND sample exists to difference against
  },
  "class_cache": {               // the class-walk cache
    "entries": 1382, "max_entries": 2048, "fields": 61234, "approx_bytes": 9000000,
    "parked_walks": 0, "stopped_addresses": 0
  },
  "game_thread": {               // from Stark's ProcessEvent hook
    "hook_active": true, "hook_fire_count": 918273,
    "ms_since_last_fire": 16,    // -1 = never fired
    "responsive": true,          // the legacy gate predicate: also true when unknown
    "liveness": "responsive",    // "responsive" / "stalled" / "unknown" (see General Rules)
    "invoke_timeout_ms": 5000
  }
}
```

```jsonc
// Clear the counters and restart the uptime clock, to scope a measurement to one
// deliberate action. Also happens automatically when the last client disconnects.
{ "id": 2, "cmd": "reset_diagnostics" }   →   { "id": 2, "ok": true, "ok": true }
```

**UI:** System tab → *Diagnostics — DLL dispatch cost*, directly above the Pipe
Activity card (that one shows *what* crossed the pipe; this shows what it *cost*).

### Error response (any command)

```jsonc
{ "id": 5, "ok": false, "error": "Object not found at address 7FF123456789" }
```

-----

## Push Events (DLL → UI, no id)

```jsonc
// Live watch push (triggered by "watch" command)
{
  "event":     "watch",
  "addr":      "0x7FF123456789",
  "bytes":     "0000803F",
  "timestamp": 1234567890,   // when it was READ (ms since the epoch)
  "samples":   3             // how many reads this event stands for (additive)
}
```

**When a watch event arrives** (Stage C): the watch thread only reads memory; the connection's own handler sends the
latest read of each of its watches **after each command it handles, ahead of that command's reply**. A client
therefore receives watch events while it is sending commands -- one per watch per command at most, carrying the latest
read and how many reads it stands for -- and none while it sends nothing. A synchronous pipe could not deliver to an
idle client before either: the watch thread's write waited behind the client's parked read, and wedged every stop of
that watch with it.

-----

## Teleport (Wirbel) — marker save/recall + cursor teleport

The nine `teleport_*` commands below, plus the mouse-cursor and movement-tuning commands that share this section
(first built in build 1027; full contract in [teleport-spec.md](teleport-spec.md) §7, the current keys in
[pipe-commands.md](pipe-commands.md#59-teleport)). Non-zero `code` is still an
`ok:true` response — the UI maps codes to user hints; `MakeError` is reserved
for malformed requests. `tier`: 1 = engine invoke (clean), 2 = raw-write
fallback (game may snap back), 0 with code 0 = the game put the pawn back. Codes (§8): 0 OK, -1 not-init, -2 no controller,
-3 no pawn, -4 reflection, -5 invoke-timeout, -6 empty marker, -7 map mismatch,
-8 no hit, -9 no cursor, -10 write failed, -16 refused: the stored marker or the
current pose (TP facing) came from a parent-relative read, nothing moved
`[TELEPORT-RECALL-PARENTREL]`.

```jsonc
{ "cmd": "teleport_get_pose" }
→ { "x":…,"y":…,"z":…,"pitch":…,"yaw":…,"roll":…,"map":"Map","source":"raw|invoke","code":0,
//   pawn_addr = the resolved pawn (hex str, "0x0" if none) for the "Locate in GWorld" handoff.
//   loc_owner_addr / loc_field_offset / loc_field_name = owner (RootComponent) + offset of the
//     position FVector (RelativeLocation) — the "Locate position vector in GWorld" handoff lands
//     the path on this exact field. Present whenever the pose resolved.
//   has_movement = pawn has a CharacterMovement; when true, the live vel_/acc_/speed fields are
//   present (velocity cm/s, acceleration cm/s²). Absent on vehicle / custom-framework pawns.
//   vel_owner_addr / vel_field_offset / vel_field_name = owner (CharacterMovement) + offset of the
//     velocity FVector — the "Locate velocity vector in GWorld" handoff. Present only when has_movement.
//   acc_owner_addr / acc_field_offset / acc_field_name = the same for CharacterMovement.Acceleration
//     (has_movement only). rot_owner_addr / rot_field_offset / rot_field_name = the controller's
//     ControlRotation. Each trio is present only when it resolved.
//   parent_relative = true (present only when true): x/y/z came from a parent-relative read (the pawn
//     is attached), so they are NOT world coordinates.
    "pawn_addr":"0x…",
    "loc_owner_addr":"0x…","loc_field_offset":0x140,"loc_field_name":"RelativeLocation",
    "rot_owner_addr":"0x…","rot_field_offset":…,"rot_field_name":"ControlRotation",
    "has_movement":true,
    "vel_x":…,"vel_y":…,"vel_z":…, "acc_x":…,"acc_y":…,"acc_z":…, "speed":…,
    "vel_owner_addr":"0x…","vel_field_offset":0x16C,"vel_field_name":"Velocity",
    "acc_owner_addr":"0x…","acc_field_offset":…,"acc_field_name":"Acceleration" }

{ "cmd": "teleport_save_marker", "slot": 0 }
→ { "slot":0,"x":…,…,"map":"…","code":0,"parent_relative":false }
// parent_relative is always sent when code is 0 (true: the saved pose is not world coordinates).

{ "cmd": "teleport_recall_marker", "slot": 0, "force": false }
→ { "code":0, "tier":1 }   |   { "code":-7,"map":"Map_B","markerMap":"Map_A" }
  |   { "code":-16, "tier":0 }   // a marker saved from a parent-relative read; force too
// Explicit-pose variant (BugItGo): pass x/y/z (+optional pitch/yaw/roll)
// instead of slot — bypasses the marker store and the map check.
// keep_undo (build 3705+, default false): leave the process-wide "last" slot as
// it is, so teleport_recall_last still returns where the user last was. The MCP
// server's write_teleport always sends it; an older DLL ignores the key.
{ "cmd": "teleport_recall_marker", "x":…, "y":…, "z":…, "pitch":…, "yaw":…, "roll":…, "keep_undo":false }

{ "cmd": "teleport_to_cursor", "zOffset":100.0, "channel":0, "fallbackCenter":true }
→ { "code":0,"tier":1,"usedCenter":false,"hitX":…,"hitY":…,"hitZ":… }

{ "cmd": "teleport_get_markers" }
→ { "markers":[ { "slot":0,"valid":true,"x":…,…,"map":"…" }, { "slot":1,"valid":false }, { "slot":2,… },
                { "slot":-1,"valid":true,"x":…,…,"map":"…" } ] }
// The user slots, then a last entry with slot -1: the system "last" slot that teleport_recall_last returns to
// (saved automatically before each jump; never saved or cleared by a client). A valid entry carries
// "parent_relative": true when its pose came from a parent-relative read.

// Return to the system "last" slot (the pose saved before the most recent jump). No map check.
{ "cmd": "teleport_recall_last" }
→ { "code":0, "tier":1 }        // code -6: nothing saved yet

{ "cmd": "teleport_clear_marker", "slot": 0 } → { "slot":0,"code":0 }

// Camera POV (read-only) — distinct from the pawn pose. There is no Set POV.
{ "cmd": "teleport_get_pov" }
→ { "code":0, "camX":…,"camY":…,"camZ":…, "pitch":…,"yaw":…,"roll":…,
    "fov":…, "hasPawn":true, "pawnX":…,"pawnY":…,"pawnZ":…, "source":"invoke",
    "cam_owner_addr":"0x…",                       // the camera manager, when found
    "cam_loc_field_offset":…, "cam_loc_field_name":"CameraCachePrivate.POV.Location",
    "cam_rot_field_offset":…, "cam_rot_field_name":"CameraCachePrivate.POV.Rotation",
    "cam_fov_field_offset":…, "cam_fov_field_name":"CameraCachePrivate.POV.FOV" }
// The cam_* keys are the "Locate in GWorld" handoff for the cached POV fields; each offset / name pair is present
// only when it resolved.

// Teleport along the pawn's facing by `distance` uu (negative = backward).
// horizontal=true keeps Z (ground-plane); false = full 3D forward (incl. pitch).
// Returns the resulting pose. Undoable via teleport_recall_last. Code -16 when
// the current pose came from a parent-relative read (nothing moved).
{ "cmd": "teleport_relative", "distance":100.0, "horizontal":true }
→ { "code":0, "tier":1, "x":…,"y":…,"z":…, "pitch":…,"yaw":…,"roll":… }
  |   { "code":0, "tier":1, "landing_unknown":true }
// The pawn moved but its pose could not be read afterwards: x/y/z/pitch/yaw/roll are absent, never (0,0,0).

// Force the mouse cursor on/off (writes APlayerController.bShowMouseCursor).
{ "cmd": "set_mouse_cursor", "show": true } → { "code":0, "state":true }
{ "cmd": "get_mouse_cursor" }              → { "code":0, "state":true }
// (Explicit-coordinate teleport reuses teleport_recall_marker with x/y/z above.)

// Movement tuning (Laufen) — per-pawn UCharacterMovementComponent float knobs
// forced to base × multiplier and held by a re-assert worker. `knob` ∈
// { "walk_speed" (MaxWalkSpeed), "gravity" (GravityScale), "jump" (JumpZVelocity) }.
// Each knob surfaces (owner_addr,field_offset,field_name) for the Locate-in-GWorld
// handoff (object_addr=owner, target=owner+offset → find_path_from_gworld).
{ "cmd": "get_movement_params" }
→ { "code":0, "has_cmc":true, "cmc_addr":"0x…",
    "knobs": { "walk_speed": { "resolved":true,"current":600.0,"base":600.0,
                               "multiplier":1.0,"active":false,
                               "owner_addr":"0x…","field_offset":316,"field_name":"MaxWalkSpeed" },
               "gravity": { … }, "jump": { … } },
    "gravity_direction": { "resolved":true, "x":0.0,"y":0.0,"z":-1.0, "active":false,
                           "owner_addr":"0x…","field_offset":…,"field_name":"GravityDirection" } }
// gravity_direction: the UE 5.3+ CharacterMovement.GravityDirection (see set_gravity_direction above).
// resolved:false before UE 5.3 or where the field is not reflected; owner_addr / field_offset / field_name
// only when resolved.
// State: 1 = override active, 0 = inactive, negative = no pawn / no CMC / reflect.
{ "cmd": "set_movement_multiplier", "knob":"walk_speed", "multiplier":2.0 }
→ { "state":1,"code":0,"current":1200.0,"base":600.0,"multiplier":2.0,"active":true,
    "resolved":true,"owner_addr":"0x…","field_offset":316,"field_name":"MaxWalkSpeed" }
{ "cmd": "reset_movement", "knob":"walk_speed" }
→ { "code":0,"current":600.0,"base":600.0,"multiplier":1.0,"active":false,"resolved":true }
```

`teleport_recall_last` in full: [pipe-commands.md](pipe-commands.md#teleport_recall_last).

The CE Lua path uses the Mimic mailbox `CMD_MOVEMENT=10` (instanceAddr = knobId
0/1/2, paramsData[0..7] = double percent; **100% = OFF**, knob 2 = jump HEIGHT %),
driven by the `UE5_SetMovementPercent(knobId, percent)` export — `executeCodeEx`
can't read export return values. The Teleport tab's "Add action records to CE" /
"Save .CT" emit stateful movement toggles that poke this mailbox.

The CE Lua path uses the Mimic mailbox `CMD_TELEPORT=8` instead (see
[teleport-spec.md](teleport-spec.md) §8) — `executeCodeEx` can't read export
return values.

-----

## Pagination Pattern

```
UI loop:
  offset = 0
  while allNodes.Count < target:
      send: { "cmd": "get_object_list", "offset": offset, "limit": 200 }
      recv: { "scanned": N, "objects": [...] }
      append objects to tree
      offset += scanned          ← MUST use "scanned", not objects.length
      if scanned == 0: break     ← end of array
```

**Why:** The DLL silently skips null/unnamed slots. `scanned` reports how many indices were actually iterated, ensuring the next request starts from the correct position even when many consecutive slots are empty (common in UE4).
