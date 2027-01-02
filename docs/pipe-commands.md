# UE5CEDumper Pipe Commands -- Reference

This document describes every JSON command that `UE5Dumper.dll` serves on its named pipe. It is
written for an AI agent or a program that drives the DLL directly: a client that reads only this
file should be able to connect, ask for anything below, and parse every answer.

Commands served: **109**

- The DLL lives inside the game process. It gets there through the bundled Cheat Engine table
  (`UE5CEDumper.CT`), `inject-ue.ps1`, or a proxy DLL (`version.dll` and others) in the game's
  `Binaries\Win64` folder. `UE5DumpUI.exe` is one client of this pipe; you can be another, beside it.
- If you are an AI client that supports MCP, `UE5DumpUI.exe --mcp` already wraps most of these
  commands as tools, with the user's approval flow for writes (see `MCP-Setup.html`). Use this
  document when you need a command the MCP server does not expose, or when you write your own client.
- Commands that change the game are marked in their section. Read-only commands never write game
  memory. Ask the user before you send a command that changes the game.

-----

## 1. Connecting

| Item | Value |
|---|---|
| Pipe name | `\\.\pipe\UE5DumpBfx_<pid>`, where `<pid>` is the game process id in decimal. One pipe per game process. |
| Transport | Windows named pipe, byte mode, duplex. Local clients only (remote clients are refused). |
| Framing | One JSON object per line, UTF-8, terminated by `\n` (a trailing `\r` is stripped). Responses use the same framing. |
| Request size | A request line longer than 65,536 bytes is dropped **and the connection is closed**. Responses can be much larger (megabytes); read until `\n`. |
| Connections | At most 6 clients at once across all programs (the UI normally uses 2). When all are in use, opening the pipe fails with `ERROR_PIPE_BUSY`; retry later. `pipe_clients` lists who is connected. |
| Ordering | Each connection is served by its own thread, strictly one request at a time: the DLL reads a line, runs it, writes the reply, then reads the next line. Replies come back in request order. For parallel work, open a second connection. |

How to find the pid: the game's main process (the `*-Win64-Shipping.exe` or similar). If no pipe
with that name exists, the DLL is not loaded in that process.

A Python client, minimal and complete:

```python
import json, os

def open_pipe(pid):
    return open(rf"\\.\pipe\UE5DumpBfx_{pid}", "r+b", buffering=0)

class Pipe:
    def __init__(self, pid):
        self.f, self.buf, self.next_id = open_pipe(pid), b"", 1
    def call(self, cmd, **keys):
        req = {"id": self.next_id, "cmd": cmd, **keys}
        self.next_id += 1
        self.f.write((json.dumps(req) + "\n").encode("utf-8"))
        while True:                                   # watch events may arrive before the reply
            while b"\n" not in self.buf:
                self.buf += self.f.read(65536)
            line, self.buf = self.buf.split(b"\n", 1)
            msg = json.loads(line)
            if "event" in msg:                        # a push event, no id
                self.on_event(msg); continue
            return msg
    def on_event(self, msg):
        pass
```

A typical session:

1. `init` -- confirms the DLL is ready and reports the UE version it detected.
2. `scan_status` -- if the global-pointer scan has not run (proxy DLL loads can defer it),
   `trigger_scan`, then poll `scan_status` until it is done.
3. `get_pointers` -- GObjects / GNames / GWorld addresses and the object count. An object count of
   0 means the engine has not booted yet (or the scan failed); nothing else will find anything.
4. Browse: `search_objects`, `find_instances`, `walk_class`, `walk_instance`, ... as below.

-----

## 2. Requests and responses

### Request

```json
{"id": 7, "cmd": "walk_class", "addr": "0x7FF6A0012340"}
```

| Key | Type | Meaning |
|---|---|---|
| `id` | int | Required. Any integer you choose; the reply echoes it. Must be a JSON integer (a string id is an error). |
| `cmd` | string | Required. The command name, one of the `###` headings below. |
| `background` | bool | Optional, any command. Marks this client as a background client (see below). |
| `if_free` | bool | Optional, on commands that change a hold (see section 4). |
| other keys | | The command's own keys, at the top level, as listed in its section. |

Unknown keys are ignored. A key listed as `int` takes a whole number that fits 32 bits: another one is refused, and the
command does nothing.

### Success

```json
{"id": 7, "ok": true, "game_thread_stalled": false, "class": {"name": "PlayerController", "...": "..."}}
```

The command's result keys are merged **into the top level of the response**, beside `id` and `ok`.
There is no `data` wrapper (a few commands have a result key that happens to be named `data`).

- `ok: true` with an `error` string present means partial success: the command ran but something
  was missing or cut short. Always check for `error`, even when `ok` is true.
- Many gameplay commands report their own outcome as `code` (an int): `0` or a positive value is
  success, a negative value is a refusal or failure the section explains. These replies still carry
  `ok: true`, because the command itself was understood and ran.
- `game_thread_stalled` (bool) is **optional**. It is present only when the DLL can measure the game
  thread (after the ProcessEvent hook is installed, which happens on the first game-thread command).
  `true` means the game thread has stopped making progress (a loading screen, a pause, a breakpoint):
  commands that run on the game thread will time out until it moves again. When the key is absent
  on a success reply, the DLL cannot tell: treat any earlier `true` as withdrawn, not as still true.
  Error replies and push events never carry it.

### Failure

```json
{"id": 7, "ok": false, "error": "Missing or non-array 'addrs'"}
```

| `error` text | Meaning |
|---|---|
| `Invalid JSON` | The line did not parse. The reply's `id` is `0`, since the DLL could not read yours. |
| `Unknown command: <cmd>` | No such command in this DLL (it may be older than this document). |
| `Internal error: <what>` | The command threw, for example on a key with the wrong JSON type (a string where a number is read). The command did not run to completion. |
| anything else | The command's own message, listed in its section where it matters. |

A failure reply may carry more keys beside `error` when the command's section says so: for example
`write_mem` adds an integer `code` to each refusal, and `current` (the bytes there now) when the
memory changed since it was read.

### Value formats

- **Addresses in requests** are hex strings, with or without `0x` (`"0x7FF6A0012340"` or
  `"7FF6A0012340"`). A malformed address reads as 0, which read commands answer with "not found";
  commands that write refuse a malformed address with their own error.
- **Addresses in responses** are `"0x"` + uppercase hex (`"0x7FF6A0012340"`), unless a section says
  otherwise. A null pointer is `"0x0"`.
- **Bytes** are uppercase hex strings with no separators (`"DEADBEEF"`), two characters per byte.
- **Names** (objects, classes, properties, functions) are UE's own names as UTF-8 strings.
- **Offsets and sizes** are JSON integers in bytes, unless a section says hex.

### Pagination

Commands that list objects page with `offset` and `limit`. **Advance `offset` by the reply's
`scanned` (or the field the section names), not by the number of items returned**: empty and
filtered-out slots are skipped but still counted. Stop when the next `offset` reaches `total`.

-----

## 3. Push events

A push event is a line with an `event` key and **no `id`**:

```json
{"event": "watch", "addr": "0x1F2A3B4C5D0", "bytes": "0000803F", "timestamp": 123456789, "samples": 4}
```

Events go out on the connection that asked for them (today only `watch` produces events, see its
section), and only **just before that connection's next reply**. A client that wants a stream of
watch samples keeps sending cheap requests (for example `get_object_count`) and collects the events
that arrive ahead of each reply. Your reader must accept event lines at any point while it waits for
a reply.

-----

## 4. Holds, owners and background clients

Several gameplay features keep one process-wide state each, a **hold**: god mode, the foreground
lock, the debug camera, fly, gravity direction, each movement knob (`movement:walk_speed`,
`movement:gravity`, `movement:jump`), each time lane (`time:global`, `time:pawn`), and each
force-field job (`force_field:<class>::<field>`). The DLL records who
holds each one: a client process, Cheat Engine (through its own shared-memory mailbox), or nobody.
After a command that changes a hold, an active hold belongs to the caller and an inactive one to
nobody.

The commands that change a hold: `set_god_mode`, `set_foreground_lock`, `set_debug_camera`,
`fly_set`, `set_gravity_direction`, `reset_gravity_direction`, `set_movement_multiplier`,
`reset_movement`, `set_time_dilation`, `reset_time_dilation`, `force_field`, `reset_field`,
`reset_all_fields`, and an `invoke_function` of the debug camera's own toggle functions from a
foreground client. See-through and the mouse cursor are not holds.

- **`"if_free": true`** on a command that changes a hold: refuse if the hold is active and held by
  someone else (an active hold with no recorded owner counts as someone else's). The refusal is a
  success reply that changes nothing:

  ```json
  {"id": 9, "ok": true, "code": -20, "hold": "god_mode",
   "holder": {"kind": "client", "pid": 12345, "background": false, "you": false}}
  ```

  `holder.kind` is `"client"`, `"ce"` or `"none"`; `pid` (client only) is the owning process id;
  `background` (client only) says whether that client is a background client; `you` is true when the
  holder is the caller's own process. The check and the change run under the hold's lock, so no
  other writer can slip in between. On `invoke_function`, `if_free` also refuses while another
  client's game-thread call is still outstanding.
- **`"background": true`** on any request marks the calling process as a background client (an
  agent that works without the user watching). Two effects: an object walk the command starts uses
  at most half of the free worker threads, so the user's own UI stays responsive; and **everything a
  background client holds is released when its last connection closes** (god mode off, knobs and
  lanes reset, fly off, the lock off, the debug camera off, its force-field jobs removed). A
  foreground client's holds outlive its connection. A background client may not `invoke_function`
  the debug camera's toggle functions, and some functions are refused to it outright (see
  `invoke_function`).
- `get_holds` lists every hold, its state and its holder.
- Closing a connection also ends that connection's value-scan and group-scan sessions and its watches.

AI clients should send `"background": true` and `"if_free": true`: you then never take over or end
something the user is holding, and what you turn on ends when you disconnect.

-----

## 5. Commands

Index:

- **5.1 Startup, scan state and diagnostics**: `init`, `scan_status`, `trigger_scan`, `rescan`, `rescan_status`, `apply_rescan`, `set_ue_version_override`, `set_invoke_timeout`, `get_pointers`, `get_offsets`, `set_packed_consts`, `resolve_game_engine`, `get_diagnostics`, `reset_diagnostics`, `pipe_clients`, `get_holds`
- **5.2 Finding objects**: `get_object_count`, `get_object_list`, `get_object`, `find_object`, `search_objects`, `find_by_address`, `find_instances`, `find_live_instance`, `find_objects_with_outer`, `find_refs_to_uobject`, `get_related_objects`, `get_current_target`, `find_path_from_gworld`, `get_ce_pointer_info`, `begin_snapshot`, `snapshot_chunk`
- **5.3 Classes, properties and functions**: `walk_class`, `walk_class_batch`, `list_classes`, `list_enums`, `walk_functions`, `list_all_functions`, `walk_function_props`, `walk_function_script`, `get_function_code_addr`, `find_property_xrefs`, `find_functions_by_class`, `search_properties`, `search_properties_batch`, `detect_noise_classes`
- **5.4 Instances and memory**: `walk_instance`, `walk_instance_batch`, `walk_world`, `read_array_elements`, `walk_datatable_rows`, `read_mem`, `write_mem`, `watch`, `unwatch`
- **5.5 Value scans and group scans**: `begin_value_scan`, `refine_value_scan`, `query_candidates`, `end_value_scan`, `begin_group_scan`, `refine_group_scan`, `query_group_candidates`, `query_group_slot_leaves`, `end_group_scan`
- **5.6 Calling game functions**: `invoke_function`
- **5.7 Live ProcessEvent profiler**: `pe_profile_start`, `pe_profile_stop`, `pe_profile_get`, `pe_trace_get`, `pe_trace_names`, `pe_trace_release`, `pe_snap_layouts`, `pe_snap_get`
- **5.8 Gameplay features**: `set_god_mode`, `get_god_mode`, `get_protect_state`, `set_foreground_lock`, `get_foreground_lock`, `get_debug_camera_state`, `set_debug_camera`, `get_movement_params`, `set_movement_multiplier`, `reset_movement`, `set_gravity_direction`, `reset_gravity_direction`, `set_time_dilation`, `reset_time_dilation`, `get_time_state`, `force_field`, `reset_field`, `reset_all_fields`, `get_forced_fields`, `find_stealth_meter`, `fly_set`, `fly_get_state`, `seethrough_set`, `seethrough_get_state`, `get_trainer_offsets`, `set_mouse_cursor`, `get_mouse_cursor`
- **5.9 Teleport**: `teleport_get_pose`, `teleport_get_pov`, `teleport_save_marker`, `teleport_recall_marker`, `teleport_recall_last`, `teleport_clear_marker`, `teleport_get_markers`, `teleport_to_cursor`, `teleport_relative`

-----

## 5.1 Startup, scan state and diagnostics

Readiness, the global-pointer scan, engine offsets, and the DLL's own state.

### `init`

Returns the engine version the DLL settled on and the DLL's own build identity. Read-only and cheap: it does not start
or repeat a scan, it reports the cached state. A client usually sends it first after connecting, and compares
`build_number` with its own to detect a stale DLL.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `ue_version` | int | Engine version in force, as `major*100 + minor` (`427` = UE 4.27, `505` = UE 5.5). `0` before any detection. |
| `version_detected` | bool | `true` when the version came from detection (or a user override), `false` when it is a fallback default. |
| `is_user_override` | bool | `true` when the version in force was set by `set_ue_version_override`. |
| `is_low_confidence` | bool | `true` when the detection was weak (a guess the client should flag). |
| `publisher_thumbprint` | string | A publisher tag matched from the game binary (for example `"SQUARE_ENIX"`), `""` when none matched. |
| `build_number` | int | The DLL's build number (4th version digit). |
| `build_info` | string | Full version string, e.g. `"1.0.0.3802 abc1234 (Release, ...)"`. |
| `build_git` | string | Short git hash of the DLL source; may end in `-dirty`. |
| `build_hash` | string | Full 40-character git commit hash. |
| `build_time` | string | ISO-8601 build timestamp. |

**Errors and notes**
- No command-specific errors.
- `get_pointers` returns the same version fields plus the scan results; use it for anything beyond the version.

**Example**
```json
{"id": 1, "cmd": "init"}
```

### `scan_status`

Reports the progress of the `trigger_scan` job and, once it has finished, the full engine-pointer snapshot. Read-only and fast.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `running` | bool | The scan job is running now. |
| `phase` | int | Progress of the latest initialisation in this process: 0 = never started; 1 = detecting the UE version; 2 = scanning GObjects; 3 = scanning GNames; 4 = scanning GEngine / GWorld / sparse delegates; 5 = initialising subsystems; 6 = validating offsets; 7 = complete. It keeps the last value after a scan ends. |
| `status_text` | string | Human-readable text for the phase, for example `"Scanning GObjects..."` or `"Complete"`. |
| `applying` | bool | `true` while no scan job runs but an init or an `apply_rescan` is settling the object pool. Treat it as "still running": object counts read now may be a candidate's. |
| `scanned` | bool | Present (`true`) only when the job is not running and its last run completed the initialisation. A scan cut short by shutdown, or a process where `trigger_scan` was never sent (the DLL initialised itself), has no `scanned` key. |
| (pointer snapshot) | | Present only with `scanned`: every key `get_pointers` returns (`gobjects`, `gnames`, `gworld`, `gengine`, `object_count`, `ue_version`, the `*_method` / `*_pattern_id` / `*_scan_addr` / AOB keys, `module_name`, `module_base`, `pe_hash`, `pid`, `invoke_timeout_ms`, ...). See `get_pointers` for their meaning. |

**Errors and notes**
- No command-specific errors.
- Completion test: `running` is `false` and `scanned` is `true`. If `running` is `false` and `applying` is `true`, keep polling.

**Example**
```json
{"id": 7, "cmd": "scan_status"}
```

### `trigger_scan`

Starts the full engine scan (version detection, GObjects, GNames, GEngine, GWorld, offset validation) as a background job and returns at once. Used when the DLL was loaded as a proxy DLL, which starts the pipe without scanning, once the game has reached a loaded world. Read-only with respect to the game. If the engine is already initialised, the job finishes at once without scanning again. Poll `scan_status`.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `started` | bool | `true` when this request started the job; `false` when a scan was already running. |
| `in_progress` | bool | Present (`true`) only when a scan another client started is already running. Not a failure: `scan_status` reports its result to every client. |

**Errors and notes**
- `"the pipe server is stopping"`.
- Starting a scan clears the DLL's cache of object names.
- Only one scan runs at a time. It keeps running if the starting client disconnects; only DLL shutdown stops it. While it runs, `rescan` is refused.

**Example**
```json
{"id": 6, "cmd": "trigger_scan"}
```

### `rescan`

Starts "Extra Scan": a background job that searches the game's data sections harder for a GObjects and/or GWorld pointer the initial scan did not find (or, for GObjects, one that was found but reads no objects). Read-only with respect to the game; it changes nothing until `apply_rescan`. It returns at once; the job can take several seconds to tens of seconds. Poll `rescan_status`.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `started` | bool | `true` when this request started the job; `false` when a rescan was already running. Absent when there was nothing to look for (see `message`). |
| `in_progress` | bool | Present (`true`) only when a rescan another client started is already running. That is not a failure: its result is shared, and `rescan_status` reports it to every client. |
| `scanning_gobjects` | bool | The job looks for GObjects: it is 0, or it is published but reads no objects while GNames is known. |
| `scanning_gworld` | bool | The job looks for GWorld: it is 0 while GObjects and GNames are known and GObjects reads objects. |
| `replacing` | bool | `true` when the GObjects sought would replace a published GObjects that reads no objects. Then the job collects up to 64 candidate addresses (never the published one) instead of stopping at the first. Absent when there was nothing to look for. |
| `message` | string | Present only when there is nothing to look for: `"All scannable pointers already found"`. Then `scanning_gobjects` and `scanning_gworld` are both `false` and no job starts. |

**Errors and notes**
- `"Unsupported engine — the scan was skipped by design; Extra Scan cannot find UE4/UE5 structures that do not exist in this binary"` (the engine was found too old for this tool).
- `"A scan is still running -- wait for it to finish"`: the initial scan (`trigger_scan`), an init, or an `apply_rescan` is running. Retry after it ends.
- `"The engine state is being settled by another command -- try again"`: another command holds the init lock for a moment. Retry.
- `"the pipe server is stopping"`.
- Only one rescan runs at a time in the game. It keeps running if the client that started it disconnects; only DLL shutdown stops it.
- Next: poll `rescan_status` until `running` is `false` and `phase` is 3, then call `apply_rescan` to use the result.

**Example**
```json
{"id": 3, "cmd": "rescan"}
```

### `rescan_status`

Reports the progress and, once finished, the result of the `rescan` job. Read-only and fast.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `running` | bool | The job is running now. |
| `phase` | int | 0 = no rescan has run yet, or one is just starting; 1 = searching GObjects; 2 = searching GWorld; 3 = finished. |
| `status_text` | string | Human-readable progress: `""` before any rescan, `"Starting..."`, `"Scanning GObjects (.data heuristic)..."`, `"Scanning GWorld (instance scan)..."`, `"Complete"`, or `"Cancelled"`. |
| `found_gobjects` | bool | Present only when `running` is `false` and `phase` is 3 (this applies to every key below). A GObjects candidate was found. |
| `found_gworld` | bool | A GWorld was found. |
| `gobjects_addr` | hex string | The first GObjects candidate, `"0x0"` when none. When `replacing` is `true`, `apply_rescan` may choose another candidate. |
| `gworld_addr` | hex string | The GWorld found, `"0x0"` when none. |
| `gobjects_method` | string | `"data_heuristic"` when a GObjects was found, else `"not_found"`. |
| `gworld_method` | string | `"instance_scan"` when a GWorld was found, else `"not_found"`. |
| `cancelled` | bool | `true` when DLL shutdown cut the search short; then "not found" means "unknown", not "absent". |
| `gobjects_candidates` | int | How many GObjects candidates `apply_rescan` will choose among (at most 1 for a fill, at most 64 for a replace). |
| `replacing` | bool | The job was a replace (see `rescan`). |

**Errors and notes**
- No command-specific errors.
- The result stays available until the next `rescan` starts, which clears it.

**Example**
```json
{"id": 4, "cmd": "rescan_status"}
```

### `apply_rescan`

Publishes the finished `rescan` result as the DLL's engine pointers, and re-runs the setup that depends on them (object pool, offset detection, GEngine resolution, version correction, GWorld check). It changes the DLL's own state, not game memory. It can take a few seconds (it may score up to 64 GObjects candidates and probe offsets); while it runs, the Cheat Engine mailbox and an initial scan wait for it. Once begun it finishes even if the client disconnects.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `applied` | bool | Something new was published (GObjects, GWorld or GEngine). |
| `gobjects` | hex string | The GObjects in force after the call. |
| `gnames` | hex string | The GNames in force (never changed by this command). |
| `gworld` | hex string | The GWorld in force after the call. |
| `object_count` | int | Objects the published GObjects reads now. |
| `gobjects_outcome` | string | What happened to GObjects: `"filled"` (it was 0 and the job's hit is now published), `"replaced"` (a candidate replaced a GObjects that read no objects), `"reinit_in_place"` (the published GObjects reads objects now and was re-initialised), `"none_qualified"` (no candidate looked like a real object array; nothing changed), `"aborted"` (DLL shutdown cut the choice short), `"already_applied"` (an earlier `apply_rescan` used this job's candidates; run `rescan` again), `"changed"` (GObjects moved, or started reading objects, after the job ran), `"cancelled"` (the job's search was cut short, its list is partial), `"not_sought"` (the job looked for no GObjects or found none). |
| `gobjects_method` | string | How the GObjects in force was found (`"data_heuristic"` after a fill or replace), `""` when unknown. |
| `gworld_method` | string | How the GWorld in force was found (`"instance_scan"` when it came from the rescan), `""` when unknown. |
| `gobjects_candidates_scored` | int | Present only for a replace: how many candidates were scored. |
| `gworld_recovered` | bool | After a fill that made the pool readable, or a replace, the DLL's GWorld check ran and recovered a GWorld. |

**Errors and notes**
- `"Rescan still running"`: wait for `rescan_status` to report `phase` 3.
- `"Unsupported engine — nothing to apply; the scan was skipped by design"`.
- A GWorld is applied only when the published GWorld is still 0. A job's GObjects candidates are used once.
- Calling it with no finished rescan is not an error: it answers with `applied: false` and `gobjects_outcome: "not_sought"` (or another non-acting outcome).
- After a successful apply, addresses and lists a client read before (objects, classes, offsets) may be stale; re-read them. `get_pointers` reports the new state.

**Example**
```json
{"id": 5, "cmd": "apply_rescan"}
```

### `set_ue_version_override`

Forces the engine version the DLL uses for version-dependent layouts, or (with `0`) clears the override and returns to
the detected version. CHANGES DLL state: the new version applies to the next request with no re-scan, and by default it
is saved to disk for this game build (keyed by the game's PE hash) so it re-applies on the next launch. It does not
write game memory. Measured offsets (GObjects, GNames, the runtime field offsets) are kept; only what derives from the
version number follows it.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `version` | int | no (default `0`) | `major*100 + minor`, accepted range `411`..`509`; `0` clears the override ("Auto"). |
| `persist` | bool | no (default `true`) | `true` saves the override (or its removal) to the per-game cache on disk; `false` changes only the running session. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `ue_version` | int | Version now in force. |
| `version_detected` | bool | As in `init`. |
| `is_user_override` | bool | `true` when an override is now in force. |
| `is_low_confidence` | bool | As in `init`. |
| `auto_pending` | bool | `true` when `version: 0` was asked but there was no detection to hand back: the override's version stays in force until the next game launch, which detects afresh. |
| `persisted` | bool | `true` only when the disk write actually happened (not merely asked for). `false` when `persist` was `false` or the write failed. |
| `auto_restore` | string | Present only when `version` was `0`. One of `"restored"` (the recorded detection is in force again), `"not_overridden"` (no override was in force; nothing changed), `"no_detection"` (every launch so far ran under the override), `"stale_detection"` (the recorded detection predates the current detection logic), `"too_old"` (the recorded detection is one the DLL refuses). Only `"restored"` changes the version now; the others leave it until the next launch. |

**Errors and notes**
- `"version out of supported range (411..509 or 0 to clear)"` for any other value.
- `"A scan is still running -- wait for it to finish"` while the startup scan runs; `"The engine state is being settled by another command -- try again"` while another command (for example `apply_rescan`) holds the engine state. Retry later.
- A non-zero version whose UFunction layout contradicts what the scan measured in this game is refused with an error that starts `"UE <major>.<minor> does not fit this game: ..."` and ends `"The override was not applied."`. Nothing is saved or changed. (The 4.11-4.17 versus 4.18+ boundary is the case this catches.) When nothing has been measured yet, the override is applied as asked.
- `get_pointers` reports the same flags afterwards (`auto_pending`, `override_contradicted`).

**Example**
```json
{"id": 2, "cmd": "set_ue_version_override", "version": 427, "persist": true}
```

### `set_invoke_timeout`

Sets how long a game-thread function call (`invoke_function` and other commands that run on the game thread) waits
before it times out. CHANGES DLL state, not game memory. By default the value is saved to the per-game cache on disk
and re-applied on the next launch. Calls already waiting keep the timeout they started with.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `timeout_ms` | int | no (default `0`) | Timeout in milliseconds, `100`..`600000`; `0` reverts to the default (5000 ms). |
| `persist` | bool | no (default `true`) | `true` saves the value to disk for this game build; `false` changes only the running session. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `invoke_timeout_ms` | int | The timeout now in force (5000 after a `0`). |
| `persisted` | bool | `true` only when the disk write actually happened. |

**Errors and notes**
- `"timeout_ms out of supported range (100..600000 or 0 to clear)"` for any other non-zero value.
- `get_pointers` also reports `invoke_timeout_ms`.

**Example**
```json
{"id": 3, "cmd": "set_invoke_timeout", "timeout_ms": 15000, "persist": false}
```

### `get_pointers`

Returns everything the startup scan found: the engine globals (GObjects, GNames, GWorld, GEngine), how each was found,
the AOB metadata a Cheat Engine symbol script needs, the version state, the object-array layout, and the identity of the
game process. Read-only and cheap (cached values; `object_count` is read live). The `scan_status` command returns the
same keys when a scan completes.

**Request**

No keys beyond `id` and `cmd`.

**Response**

All addresses are hex strings (`"0x..."`); `"0x0"` means not found.

| Key | Type | Meaning |
|---|---|---|
| `gobjects` | hex string | Address of the global object array (GUObjectArray). |
| `gnames` | hex string | Address of the global name pool (GNames / FNamePool). |
| `gworld` | hex string | Address of the `GWorld` global variable (the slot; read 8 bytes there to get the current `UWorld*`). |
| `gengine` | hex string | Address of the `GEngine` global variable (the slot, not the engine object). |
| `sparse_delegates` | hex string | Address of the engine's sparse-delegate storage global. |
| `object_count` | int | Current number of slots in the object array (same as `get_object_count`). |
| `ue_version` | int | Engine version in force, `major*100 + minor`. |
| `version_detected` | bool | As in `init`. |
| `is_user_override` | bool | As in `init`. |
| `is_low_confidence` | bool | As in `init`. |
| `auto_pending` | bool | As in `set_ue_version_override`. |
| `override_contradicted` | bool | `true` when a user override is in force and the measured UFunction layout contradicts it. |
| `is_version_too_old` | bool | `true` when the engine predates UE 4.11; the scan was skipped. |
| `is_uobject_head_shifted` | bool | `true` when GObjects was refused because the game uses a modified (shifted) UObject header. |
| `build_number` | int | DLL build number, as in `init`. |
| `publisher_thumbprint` | string | As in `init`. |
| `item_packed` | bool | `true` for the UE 5.7+ packed object-item layout. |
| `item_obj_offset` | int | Byte offset of the object pointer inside one object-array item (`0` classic, `8` UE 5.7+ unpacked). |
| `item_size` | int | Object-array item stride in bytes (16 or 24). |
| `item_layout_mode` | string | `"classic"`, `"unpacked57"` or `"packed57"`. |
| `item_detect` | string | How the item stride was decided: `"detected"`, `"tentative"` (weak; counts and names may be wrong), `"undetected"` (default stride; untrustworthy) or `"forced"`. |
| `item_detect_validated` | int | Items the winning probe pass validated (`0` when undetected or forced). |
| `item_detect_probes` | int | Items that pass probed (`0` when undetected or forced). |
| `gobjects_method` / `gnames_method` / `gworld_method` / `sparse_delegates_method` | string | How each global was found, e.g. `"aob"`, `"data_scan"`, `"string_ref"`, `"pointer_scan"`, or a recovery method name; `"not_found"` when it was not found. |
| `gengine_method` | string | Same, for GEngine. |
| `pe_hash` | string | 16 hex characters identifying the game build (PE TimeDateStamp + SizeOfImage). Per-game settings are keyed on it. |
| `gobjects_pattern_id` / `gnames_pattern_id` / `gworld_pattern_id` / `sparse_delegates_pattern_id` / `gengine_pattern_id` | string | Id of the winning AOB signature; `""` when the global was not found by AOB. |
| `gobjects_adjustment` / `gnames_adjustment` | int | The winning signature's adjustment, to add back when resolving the RIP-relative address in a symbol script. |
| `scan_stats.gobjects_tried` / `scan_stats.gnames_tried` / `scan_stats.gworld_tried` | int | AOB signatures evaluated per global. |
| `scan_stats.gobjects_hit` / `scan_stats.gnames_hit` / `scan_stats.gworld_hit` | int | Signatures that matched at least once. |
| `gobjects_scan_addr` / `gnames_scan_addr` / `gworld_scan_addr` / `sparse_delegates_scan_addr` / `gengine_scan_addr` | hex string | Instruction address where the winning AOB matched; `"0x0"` when none. |
| `gworld_aob` / `gengine_aob` | string | The winning AOB pattern text (e.g. `"48 8B 1D ?? ?? ?? ??"`); `""` when the global was not found by AOB. |
| `gworld_aob_pos` / `gengine_aob_pos` | int | Byte position of the RIP displacement inside the match. |
| `gworld_aob_len` / `gengine_aob_len` | int | Byte position of the instruction end inside the match (RIP base for the displacement). |
| `gworld_export` / `gobjects_export` / `gengine_export` | string | Decorated export symbol name when the global was found through a module export; `""` otherwise. |
| `invoke_timeout_ms` | int | Game-thread call timeout in force (see `set_invoke_timeout`). |
| `module_base` | hex string | Base address of the game's main module. |
| `module_name` | string | File name of the game's main module, UTF-8. |
| `pid` | int | Process id of the game that answered. |
| `load_mode` | string | How the DLL was loaded: `"proxy:version.dll"`, `"proxy:dinput8.dll"`, `"proxy:dxgi.dll"`, `"proxy:winmm.dll"`, `"injected"`, `"loaded:<file name>"` or `"unknown"`. |
| `process_creation_time` | string | Game process creation time as a hex FILETIME (no `0x`); unique per launch. `"0"` if unavailable. |

**Errors and notes**
- No command-specific errors.
- To read the current world, read the pointer stored at `gworld` (for example with `read_mem`, 8 bytes, little-endian).

**Example**
```json
{"id": 4, "cmd": "get_pointers"}
```

### `get_offsets`

Returns the engine-structure offsets the DLL detected at runtime (all in bytes, as decimal ints). The response is
flat. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `build_info` | string | DLL version string. |
| `validated` | bool | The offset probe agreed with itself. |
| `probe_ran` | bool | The probe ran (false = defaults). |
| `fallback_reason` | string | `""`, or which probe gave up. |
| `ffieldclass_name` | int | FFieldClass::Name offset. 0 is ambiguous; read `fallback_reason`. |
| `case_preserving` | bool | Engine built with case-preserving FNames. |
| `fname_size` | int | sizeof(FName): 4, 8 or 12. |
| `use_fproperty` | bool | FProperty mode (UE 4.25+) vs UProperty mode; selects which block below is sent. |
| `uobject_outer` | int | UObject::Outer. |
| `ustruct_super`, `ustruct_children`, `ustruct_childprops`, `ustruct_propssize`, `ustruct_script` | int | UStruct members. |
| `item_packed`, `item_obj_offset`, `item_size`, `item_layout_mode`, `item_detect`, `item_detect_validated`, `item_detect_probes` | | Object-item layout, as in `set_packed_consts`. |
| `ffield_class`, `ffield_next`, `ffield_name`, `fproperty_elemsize`, `fproperty_flags`, `fproperty_offset` | int | Present only when `use_fproperty` is true. |
| `ufield_next`, `uproperty_elemsize`, `uproperty_flags`, `uproperty_offset` | int | Present only when `use_fproperty` is false. |

**Errors and notes**
- Never fails.

**Example**
```json
{"id": 25, "cmd": "get_offsets"}
```

### `set_packed_consts`

Calibrates, or forces on, the decoder for the packed object-item layout (unverified on real games). CHANGES how the
DLL decodes the object array, which every later command uses; it writes nothing into game memory. Echoes the first 8
objects as decoded now so names can be checked.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `align_bits` | int | no (default 0) | Pointer alignment bits; 0 or less leaves it unchanged. |
| `ptr_mask_bits` | hex string or int | no | Pointer mask; 0 leaves it unchanged. A string must be hex (`0x` optional). Other JSON types are ignored. |
| `serial_off` | int | no (default -1) | Serial-number offset; below 0 leaves it unchanged. |
| `force` | bool | no (default false) | Switch the live layout to packed unconditionally. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `item_packed` | bool | Packed layout in force. |
| `item_obj_offset` | int | Offset of the object pointer in an item. |
| `item_size` | int | Item stride. |
| `item_layout_mode` | string | `"packed57"`, `"unpacked57"` or `"classic"`. |
| `item_detect` | string | How the stride was found: `"detected"`, `"tentative"`, `"undetected"`, `"forced"`. |
| `item_detect_validated` | int | Items the winning probe validated. |
| `item_detect_probes` | int | Items it probed. |
| `samples` | array of object | Objects 0-7: `{index (int), addr (hex string), name (string, "" when the address is 0)}`. |

**Errors and notes**
- `"Invalid ptr_mask_bits (need hex, optional 0x prefix): <value>"`.

**Example**
```json
{"id": 24, "cmd": "set_packed_consts", "align_bits": 3, "ptr_mask_bits": "0x3FFF", "force": true, "serial_off": 12}
```

### `resolve_game_engine`

Finds the live engine object (UGameEngine or a game subclass), a root for walking engine-level objects. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `found` | bool | A live engine object was found. |
| `addr` | hex string | When found: engine address. |
| `class` | string | When found: its class name. |
| `game_viewport_ok` | bool | When found: its GameViewport member is present and non-null. |
| `game_instance_ok` | bool | When found: its GameInstance member is present and non-null. |

**Errors and notes**
- Never fails; `found` false when no engine was found.

**Example**
```json
{"id": 17, "cmd": "resolve_game_engine"}
```

### `get_diagnostics`

Returns the DLL's own health telemetry: how much time the pipe dispatchers spent busy, per command, plus process and
game-thread facts. Read-only; safe to poll.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `limit` | int | no (default 25; negative becomes 0) | Most entries in `commands`; 0 = all. |
| `own_commands` | bool | no (default false) | `commands` lists only what the asking process sent, on any of its connections. The totals stay every client's. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `uptime_ms` | int | Since DLL start or the last reset. |
| `total_dispatches` | int | Commands dispatched. |
| `total_busy_ms` | number | Total dispatch time (fractional ms). |
| `busy_percent` | number | `total_busy_ms * 100 / uptime_ms`. |
| `commands` | array of object | Heaviest total time first: `{cmd, count, total_ms, max_ms, last_ms, avg_ms}` (numbers in fractional ms). |
| `process` | object | `working_set_bytes`, `private_bytes`, `peak_working_set`, `handle_count`, `thread_count` (ints), `cpu_percent` (number; -1 until a second sample exists). |
| `class_cache` | object | Class-walk cache: `entries`, `max_entries`, `fields`, `approx_bytes`, `parked_walks`, `stopped_addresses` (ints). |
| `game_thread` | object | `hook_active` (bool), `hook_fire_count` (int), `ms_since_last_fire` (int, -1 = never fired), `responsive` (bool; also true when unknown), `liveness` (`"responsive"`, `"stalled"` or `"unknown"`), `invoke_timeout_ms` (int). |
| `gobjects_count` | int | Objects in the object array now. |

**Errors and notes**
- Never fails. The counters reset with `reset_diagnostics` and when the last client disconnects.

**Example**
```json
{"id": 11, "cmd": "get_diagnostics", "limit": 25}
```

### `reset_diagnostics`

Clears the `get_diagnostics` counters and restarts its uptime clock, to scope a measurement to one action. Changes
only DLL-side counters.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `ok` | bool | Always true (same as the envelope's `ok`). |

**Errors and notes**
- Never fails.

**Example**
```json
{"id": 12, "cmd": "reset_diagnostics"}
```

### `pipe_clients`

Lists the connections currently open on this game's pipe. Read-only; answers before a scan.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `pipe` | string | Full pipe name, `\\.\pipe\UE5DumpBfx_<game pid>`. |
| `cap_in_force` | int | Most simultaneous connections the pipe really accepts. |
| `build_cap` | int | This DLL build's limit (6). Differs from `cap_in_force` when an older DLL copy created the pipe name first. |
| `clients` | array of object | One per open connection, the asking one included. |
| `clients[].seq` | int | Connection sequence number. |
| `clients[].pid` | int | Client process id; 0 when unreadable. |
| `clients[].exe` | string | Client exe file name (UTF-8, at most 64 bytes); `"?"` when unread. |
| `clients[].connected_ms` | int | Time since it connected. |
| `clients[].last_cmd` | string | Its last or current command; `""` before its first. |
| `clients[].last_cmd_age_ms` | int | Time since that command began; -1 before its first. |
| `clients[].in_flight` | bool | A command is running now. |
| `clients[].phase` | string | `Reading`, `Dispatching`, `Writing`, `StoppingWatches`, `Unregistering` or `Done`. |
| `clients[].self` | bool | This is the asking connection. |
| `clients[].background` | bool | The connection marks its requests background. |

**Errors and notes**
- Never fails. No client is disconnected for being idle. When all connections are taken, a new client cannot connect to ask; the DLL's pipe log then lists the holders.

**Example**
```json
{"id": 10, "cmd": "pipe_clients"}
```

### `get_holds`

Lists every hold (a game state a feature keeps forcing, such as god mode) with whether it is in force and who holds
it, plus each client's game-thread invokes still outstanding. Read-only; answers before a scan.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `holds` | array of object | One per hold, always in this order: `god_mode`, `foreground_lock`, `gravity_direction`, `fly`, `debug_camera`, `movement:walk_speed`, `movement:gravity`, `movement:jump`, `time:global`, `time:pawn`, then one `force_field:<class>::<field>` per force-field job. |
| `holds[].hold` | string | Hold name. |
| `holds[].active` | bool | In force now (read from the feature each time). |
| `holds[].holder` | object | Who holds it (shape below). |
| `holds[].pending` | bool | Present (true) when a turn-on for this hold is queued and not yet applied; `if_free` already counts it as held. |
| `holds[].release_owed` | bool | `debug_camera` only, present (true) when a departed background client's camera release is still to be sent. |
| `invokes` | array of object | Per client with game-thread calls queued or running (timed-out ones included): `{holder, outstanding (int)}`. The DLL's own workers are not listed. |

Holder object: `kind` (`"client"` a pipe client process, `"ce"` the Cheat Engine mailbox, `"none"` nobody
recorded), `pid` (int, `client` only, absent when the pid could not be read), `background` (bool, `client` only:
that client marks its requests background), `you` (bool: the asking client's process holds it).

**Errors and notes**
- Never fails. A hold that is `active` with holder `none` was set by a C ABI call or by nobody the DLL recorded.

**Example**
```json
{"id": 9, "cmd": "get_holds"}
```

-----

## 5.2 Finding objects

The global object array (GObjects): listing, searching, and locating objects and paths to them.

### `get_object_count`

Returns the number of slots in the global object array. Read-only and cheap. Use it as the upper bound for paging
`get_object_list` and `snapshot_chunk`.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `count` | int | Number of object-array slots (including empty ones). |

**Errors and notes**
- The count changes while the game creates and destroys objects.

**Example**
```json
{"id": 5, "cmd": "get_object_count"}
```

### `get_object_list`

Lists the objects in a window of object-array slots. Read-only. Use it to page through every object.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `offset` | int | no (default `0`) | First object-array slot to read. |
| `limit` | int | no (default `200`) | Number of slots to read. Not clamped; large values make one long call. |
| `include_path` | bool | no (default `false`) | Add each object's `full_path`. |
| `include_index` | bool | no (default `false`) | Add each object's object-array slot `index`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `total` | int | Current object-array slot count. |
| `scanned` | int | Slots read in this call (`min(offset+limit, total) - offset`). |
| `objects[].addr` | hex string | Object address. |
| `objects[].name` | string | Object name, with its FName number (e.g. `"BP_Player_C_0"`). |
| `objects[].class` | string | Class name; `""` when the class could not be read. |
| `objects[].outer` | hex string | Address of the outer object; `""` when the object has no outer. |
| `objects[].full_path` | string | Present only with `include_path`: the full object path. |
| `objects[].index` | int | Present only with `include_index`: the object-array slot this row came from. |

**Errors and notes**
- No command-specific errors.
- Empty slots and unnamed objects are skipped, so `objects` can be shorter than `scanned`. Advance `offset` by `scanned`, never by the length of `objects`. A row's position in the page is not its slot; use `include_index` when the slot matters.
- Stop when `offset >= total`.

**Example**
```json
{"id": 6, "cmd": "get_object_list", "offset": 0, "limit": 200, "include_index": true}
```

### `get_object`

Describes one object: name, full path, class, outer, and whether it is a template. Read-only. Works on any address; an
address that is not an object yields empty names.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Object address. A malformed value is read as address `0`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `addr` | string | The request's `addr`, echoed as sent. |
| `name` | string | Object name. |
| `full_name` | string | Full object path. |
| `class` | string | Class name; `""` when none. |
| `class_addr` | hex string | Class address; `"0x0"` when none. |
| `outer` | string | NAME of the outer object (not its address); `""` when none. |
| `outer_addr` | hex string | Address of the outer object; `"0x0"` when none. |
| `template` | string | `""` for a live (world) object, `"class_default"` for a class default object or something inside one, `"template"` for an archetype (for example a Blueprint component template). Values written to a template reach objects spawned later. |

**Errors and notes**
- `"Missing addr"` when `addr` is absent or empty.

**Example**
```json
{"id": 9, "cmd": "get_object", "addr": "0x1F2A3B40000"}
```

### `find_object`

Finds one object by name or by path. Read-only; a linear scan of the object array, so it can take a moment on large
games.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `path` | string | yes | A full object path (`"/Script/Engine.Actor"`, `"/Game/BP_Player.BP_Player_C"`, also with a class prefix such as `"Class /Script/Engine.Actor"`) or a bare object name (`"Actor"`, `"BP_Player_C_0"`). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `addr` | hex string | Address of the first match. |
| `name` | string | Its object name. |

**Errors and notes**
- `"Missing path"`; `"Object not found"`; `"The lookup of <path> was cut short (...)"` when the search did not finish, which is not "not found".
- A path-shaped query is matched as a full path first, then as a bare name. A bare name is matched with its FName number first (`"Foo_2"`), then without it. With several matches, the first in object-array order wins.

**Example**
```json
{"id": 10, "cmd": "find_object", "path": "/Script/Engine.PlayerController"}
```

### `search_objects`

Keyword search over every object's name and class name. Read-only; a scan of the object array that stops at `limit`
matches.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `query` | string | yes | Whitespace-separated terms, ANDed. Each term must be a case-insensitive substring of the object name OR the class name. |
| `limit` | int | no (default `200`) | Most results returned. Not clamped; `0` or less returns nothing. |
| `instances_only` | bool | no (default `false`) | Skip the reflection/type layer (classes, functions, structs, enums, packages, UE4 property objects) so only instances are returned. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `total` | int | Number of results returned (the length of `objects`, not a pool size). |
| `scanned` | int | Object-array slot count at the time of the search. |
| `truncated` | bool | `true` when the result cap was reached: more matches may exist. |
| `aborted` | bool | `true` when the search was cut short (the DLL is shutting down): a match may lie past what was read. |
| `objects[].addr` | hex string | Object address. |
| `objects[].name` | string | Object name, with its FName number. |
| `objects[].class` | string | Class name. |
| `objects[].outer` | hex string | Outer object address (`"0x0"` when none). |

**Errors and notes**
- `"Missing query"` when `query` is absent or empty.
- Results are in object-array order. To see more, raise `limit` or narrow the query.

**Example**
```json
{"id": 11, "cmd": "search_objects", "query": "BP_ Enemy", "limit": 500, "instances_only": true}
```

### `find_by_address`

Finds the UObject an arbitrary address belongs to: the object itself, an object containing it, or a container
(TArray/TSet/TMap) buffer owned by an object. Read-only. The container scan walks every object (15 s deadline per
pass) and can take seconds on a cold cache.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Address to look up. An unparsable value is looked up as 0. |
| `scan_containers` | bool | no (default false) | Also scan container buffers when the direct lookup found something. The scan always runs when it found nothing. |
| `container_depth` | int | no (default 1) | Above 1: when the shallow container scan finds nothing, descend nested containers up to this depth. |
| `container_elem_cap` | int | no (default 256; below 1 becomes 256) | Elements probed per container during the deep descent. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `found` | bool | The direct lookup found an owning object. |
| `match_type` | string | When found: `"exact"` (addr is an object) or `"contains"`. |
| `match_kind` | string | When found, more precise: `"exact"`, `"contains"` (inside the object's property data), `"backward"` (a backward memory scan found an object header; medium confidence), `"nearest"` (closest object below, addr past its size; a low-confidence guess). |
| `addr` | hex string | When found: object address. |
| `index` | int | When found: object index. |
| `name` / `class` | string | When found: object and class name. |
| `outer` | hex string | When found: Outer address. |
| `offset_from_base` | int | When found: `addr - object`. |
| `query_addr` | string | When found: the request's `addr`, as sent. |
| `container_scan` | object | When the container scan ran: `objects_scanned`, `objects_total`, `classes_primed`, `duration_ms` (ints), `deadline_hit`, `deep_scan` (bools). With `deep_scan`, the counters are the deep pass's, `duration_ms` the sum, `deadline_hit` the OR. |
| `container_matches` | array of object | When the container scan ran (shallow: at most 16; deep: at most 8). |
| `container_matches[].owner_addr` | hex string | Owning object. |
| `container_matches[].owner_index` / `owner_name` / `owner_class` | int / string / string | Owner identity. |
| `container_matches[].field_offset` / `field_name` / `field_type` / `inner_type` | int / string / string / string | The container field (`field_type` is `ArrayProperty`, `SetProperty` or `MapProperty`; Map `inner_type` is `"K → V"`). |
| `container_matches[].element_index` | int | Element (sparse index for Map/Set). |
| `container_matches[].element_size` | int | Element or pair stride. |
| `container_matches[].intra_offset` | int | `addr - element start`. |
| `container_matches[].data_addr` | hex string | Container data buffer. |
| `container_matches[].count` | int | Element count. |
| `container_matches[].map_value_side` | bool | Map only: `true` when the address (with `nested_chain`: the next container) is in the value of the pair, `false` when it is in the key. `intra_offset` counts from the start of the pair either way. |
| `container_matches[].note` | string | Present when not a solid hit: `"slack"` (array index past Count) or `"freed"` (Map/Set free slot). |
| `container_matches[].nested_chain` | array of object | Deep matches only: each deeper hop `{field_offset, field_name, field_type, inner_type, element_index, element_size, intra_offset, data_addr, map_value_side (bool), note (when not solid)}`; the last hop's `intra_offset` locates `addr`. |

**Errors and notes**
- `"Missing addr"` when `addr` is absent or empty.
- A deep miss is not proof of absence: the element cap bounds it. `deadline_hit` true means the scan was cut short.

**Example**
```json
{"id": 13, "cmd": "find_by_address", "addr": "0x228F1251BE8", "scan_containers": true, "container_depth": 4}
```

### `find_instances`

Finds objects whose class name and/or object name match a query, walking the whole object array (it does not stop at `limit`). Read-only; can take a few seconds on a large game. It lists class-default objects and templates too, and the class test is a name test, not class derivation. With `derived` it lists the live objects that are of `class_name` or of a class derived from it instead; use `find_live_instance` for one of them.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_name` | string | one of `class_name` / `name_filter` | Class name to match against each object's own class. Case-insensitive substring, or case-insensitive equality with `exact_match`. Empty = any class. |
| `name_filter` | string | one of `class_name` / `name_filter` | Case-insensitive substring of the object name (FName number included, e.g. `Foo_2`). Empty = no name test. Both given = AND. |
| `exact_match` | bool | no (default false) | Class name must equal `class_name` (case-insensitive) instead of containing it. |
| `limit` | int | no (default 500, clamped 1-50000) | Most rows returned. |
| `newest_first` | bool | no (default false) | Walk from the highest object index down, so the newest objects survive the cap. Default order keeps the lowest indices (class defaults, templates, earliest objects). |
| `exclude_classes` | array of string | no | Class names to skip before they take a `limit` slot. Exact, case-sensitive class-name comparison. |
| `derived` | bool | no (default false) | Find by derivation: every live object of the class named `class_name` (required, case-insensitive) or of one derived from it. Class defaults and templates are left out. Of the other keys only `limit` is read. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `instances` | array of object | The matches, in walk order. |
| `instances[].addr` | hex string | Object address. |
| `instances[].index` | int | Object-array index. |
| `instances[].name` | string | Object name. |
| `instances[].class` | string | The object's class name. |
| `instances[].class_addr` | hex string | The `UClass` address, or `""` when unknown. |
| `instances[].outer` | hex string | The object's Outer. |
| `total` | int | Length of `instances`. |
| `scanned` | int | Object-array size walked. |
| `non_null` | int | Non-null entries seen. |
| `named` | int | Entries whose class name resolved. |
| `truncated` | bool | More non-excluded matches exist than were returned. |
| `aborted` | bool | The walk was cancelled; the list and the counts are incomplete. |
| `class_histogram` | array of object | Up to 40 rows `{class_name: string, count: int}`, count descending then name ascending, over every match before `exclude_classes` and independent of `limit`. |
| `class_distinct` | int | Number of distinct matched classes (can exceed the 40 histogram rows). |
| `derived` | bool | Only on a `derived` search, and then true. A DLL that does not know the key answers the name test and leaves this out. Such a search has an empty `class_histogram`, and `named` counts the objects of the class, templates included. |

**Errors and notes**
- `"Missing class_name or name_filter"` when both are empty; `"Missing class_name"` on a `derived` search without one.
- A cancelled walk (client gone, or the DLL is shutting down) returns the partial list with `aborted` true.

**Example**
```json
{"id": 2, "cmd": "find_instances", "class_name": "BP_Enemy", "limit": 1000, "newest_first": true, "exclude_classes": ["StaticMeshActor"]}
```

### `find_live_instance`

Returns one live object of a class or of a subclass (by class derivation), or none. Never a class-default object, a template, or a destroyed-but-not-collected object; an object owned by (or being) a Debug Camera controller only when nothing else is live. An object of the named class itself is preferred over a subclass object. Read-only; walks the object array.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_name` | string | yes | Exact class name (no partial-name fallback). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `pick` | string | `"live"`, `"debug_camera_owned"` (the only live one belongs to a Debug Camera controller), or `"none"`. |
| `scanned` | int | Object-array size when the walk began (not the number of entries examined). |
| `addr` | hex string | The object. Present only when `pick` is not `"none"`. |
| `name` | string | Its object name. Present only with `addr`. |
| `class` | string | Its own class name (may be a subclass of `class_name`). Present only with `addr`. |
| `class_addr` | hex string | Its `UClass`. Present only with `addr`. |

**Errors and notes**
- `"Missing class_name"`.
- A cancelled walk is an error, not `"none"`: `"The lookup of a live <class_name> was cut short (the command was cancelled, or the DLL is shutting down); it may have one -- ask again"`.
- `"none"` covers "only templates / class-default objects exist" and "no such class".

**Example**
```json
{"id": 4, "cmd": "find_live_instance", "class_name": "PlayerController"}
```

### `find_objects_with_outer`

Lists the objects whose Outer is the given object (direct children only), in object-array index order. This shows ownership that no reflected field expresses, for example a GameInstance's subsystems. Read-only; walks the whole object array.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | The owner object. Must be a JSON string and non-zero. |
| `limit` | int | no (default 1000, clamped 1-50000) | Most rows returned. A non-integer value is ignored (default used), not refused. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `objects` | array of object | The children. |
| `objects[].addr` | hex string | Object address. |
| `objects[].index` | int | Object-array index. |
| `objects[].name` | string | Object name. |
| `objects[].class` | string | Class name. |
| `objects[].class_addr` | hex string | `UClass` address, or `""`. |
| `total` | int | Length of `objects`. |
| `scanned` | int | Object-array entries walked. |
| `truncated` | bool | More children exist than `limit`. |
| `aborted` | bool | The walk was cancelled; the list is incomplete. |

**Errors and notes**
- `"Missing or invalid addr"` when `addr` is absent, not a string, unparsable, or zero.

**Example**
```json
{"id": 3, "cmd": "find_objects_with_outer", "addr": "0x7FEDFBFB6C00", "limit": 1000}
```

### `find_refs_to_uobject`

Finds every UObject that holds a pointer to the given object (object/class/interface fields, weak/soft/lazy and
optional pointers, delegates, and arrays, maps and sets of these, including inside structs up to depth 3). Answers
"who owns this" when Outer does not. Read-only; scans the whole object array (30 s deadline).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Target object. An unparsable value gives no results. |
| `max_results` | int | no (default 32; 0 or less becomes 32) | Most references. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `addr`, as sent. |
| `scan` | object | `objects_scanned`, `objects_total`, `classes_primed`, `duration_ms` (ints), `deadline_hit` (bool), `sparse_unlocated` (int: sparse delegates whose bindings could not be read and are missing), `sparse_skipped` (bool: the sparse-delegate pass did not run, so "none found" is not a negative for them), `cap` (int: the most references, as applied) and `cap_hit` (bool: the search stopped there, so there may be more). |
| `references` | array of object | One per pointer found. |
| `references[].owner_addr` | hex string | Object holding the pointer. |
| `references[].owner_index` / `owner_name` / `owner_class` | int / string / string | Its identity. |
| `references[].field_offset` | int | Field offset within the owner. |
| `references[].field_name` | string | Dotted field path; map hits end in `.Key` or `.Value`. |
| `references[].field_type` | string | Property type, e.g. `ObjectProperty`, `ArrayProperty`, `MapProperty`, `MulticastSparseDelegateProperty`. |
| `references[].inner_type` | string | Present for containers: element type (Map: `"<key> → <value>"`). |
| `references[].element_index` | int | -1 for a direct field, else element (sparse index for Map/Set). |

**Errors and notes**
- `"Missing addr"`.
- `deadline_hit` true: truncated; a re-run is faster once the per-class cache is warm.

**Example**
```json
{"id": 14, "cmd": "find_refs_to_uobject", "addr": "0x7FF6AA000000", "max_results": 64}
```

### `get_related_objects`

Lists the objects around one UObject: itself, its class and Outer, its Controller/Pawn counterpart, and the
sub-objects it owns (components, ability system, attribute sets) up to depth 3. Read-only, bounded (8 s deadline,
200000 pointers followed, 128 owned sub-objects).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | The object. |
| `max_results` | int | no (default 128; 0 or less becomes 128) | Most entries in `related`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `addr`, as sent. |
| `related[].addr` | hex string | Object address. |
| `related[].index` | int | Object index; -1 when unreadable. |
| `related[].name` / `class` | string | Names. |
| `related[].relation` | string | `Self`, `Class`, `Outer`, `Controller`, `Pawn`, `AbilitySystem (ASC)`, `AttributeSet`, `Owned Component`, `Owned Object`. |
| `related[].field_name` | string | Field/path on `parent_addr` that points here; `""` for Self/Class/Outer. Container elements carry `[i]` in the name. |
| `related[].field_offset` | int | Offset in the parent; -1 when not applicable (also for container elements). |
| `related[].depth` | int | 0 for hierarchy/counterpart, 1-3 for owned objects. |
| `related[].parent_addr` | hex string | Object holding the pointer (`"0x0"` when none). |
| `stops` | object | Why the list may be short: `result_cap_hit`, `owned_cap_hit`, `visit_cap_hit`, `deadline_hit`, `cancelled` (bools), and the limits used: `max_results`, `max_owned`, `max_visited`, `deadline_ms` (ints). |

**Errors and notes**
- `"Missing addr"`; `"Invalid addr"` when `addr` is not strict hex (optional `0x`, no sign, no trailing text) or is 0.
- Order: Self, then Class/Outer/counterpart, then owned objects in breadth-first order.

**Example**
```json
{"id": 15, "cmd": "get_related_objects", "addr": "0x7FF6AA000000"}
```

### `get_current_target`

Guesses the actor the local player is targeting: resolves GWorld, the local PlayerController and its Pawn, scores
the actors their (and their components') object pointers point to, and returns them best first. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `max_candidates` | int | no (default 8; 0 or less becomes 8; above 64 becomes 64) | Most candidates. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `resolved` | bool | True when a Pawn was reached and the top candidate's score is positive and at least 20 above the runner-up (or it is the only one). |
| `world` | hex string | UWorld; `"0x0"` when none. |
| `player_controller` | hex string | `"0x0"` when no local PlayerController. |
| `player_pawn` | hex string | `"0x0"` when the controller has no pawn. |
| `note` | string | Human-readable status or where detection stopped. |
| `candidates` | array of object | Best first; `candidates[0]` is the auto-pick when `resolved`. |
| `candidates[].addr` | hex string | Candidate actor. |
| `candidates[].index` | int | Object index; -1 when unreadable. |
| `candidates[].name` / `class` | string | Names. |
| `candidates[].score` | int | Higher = more likely. |
| `candidates[].source_addr` / `source_class` | hex string / string | The object the pointer was read from. |
| `candidates[].field_name` | string | Field or path that pointed to it. |
| `candidates[].field_offset` | int | Offset in the source; -1 for container/path edges. |
| `candidates[].reason` | string | Which signals matched. |

**Errors and notes**
- Never fails; the chain fields are always present so a client can tell where it stopped. Candidates may be returned with `resolved` false as weak guesses.

**Example**
```json
{"id": 16, "cmd": "get_current_target", "max_candidates": 8}
```

### `find_path_from_gworld`

Finds the shortest pointer chain from the live UWorld (or the game engine) to a target object or a value inside one,
by breadth-first search over reflected object-pointer fields. Read-only; can take up to 20 s.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `target` | hex string | yes | Address to reach: an object, or a value inside one. |
| `object_addr` | hex string | no | The owning object when the caller already knows it; skips the address lookup. |
| `max_depth` | int | no (default 5; 0 or less becomes 5; above 32 becomes 32) | Most hops. |
| `root_kind` | string | no (default `"gworld"`) | `"engine"` roots the search at the game engine; any other value uses GWorld. |
| `deep` | bool | no (default false) | Also follow object pointers inside one level of struct-element containers. Heavier. |
| `container_depth` | int | no (default 1) | Above 1: when `target` is in no object and no shallow container, attribute it through the deep container scan. |
| `container_elem_cap` | int | no (default 256) | Elements probed per container in that deep scan. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `found` | bool | A path was found. |
| `status` | string | `ok`, `ok_via_level`, `not_reachable`, `visited_cap`, `deadline`, `cancelled`, `invalid`, `reconstruct_error`, or the early answers `no_engine`, `no_gworld`, `invalid_target` (no object holds the address) and `owner_deadline` (the search for the object that holds it ran out of time). `cancelled` also when the search for the world or for that object was cut short. |
| `root_kind` | string | Echo (absent when the owner was not found). |
| `root_addr` / `root_name` | hex string / string | The search root. |
| `target_obj` | hex string | The object searched for. |
| `target_name` / `target_class` | string | Its names. |
| `target_intra_offset` | int | `target - target_obj` (0 when the value is in a heap container). |
| `max_depth` | int | Echo of the request value (before the 1-32 clamp). |
| `deep` | bool | Echo. |
| `depth` | int | Hops in the path. |
| `visited` | int | Objects discovered (both passes when `raw_pass` is present). |
| `duration_ms` | int | Search time. |
| `raw_pass` | string | Present only when the shortest path went through a handle (weak pointer, delegate) and a raw-pointer-only pass ran: `"replaced"` (a raw path replaced it) or why not (`not_reachable`, `visited_cap`, `aborted`, `reconstruct_error`). |
| `skipped_handle_hops` | int | Present with `raw_pass` `"replaced"`: hops of the handle path. |
| `steps` | array of object | Root to target (`root -> steps[0].to -> ... -> target_obj`), empty when the target is the root or no path was found. |
| `steps[].from` / `to` | hex string | Hop endpoints. |
| `steps[].field_offset` | int | Field offset in `from` (container header offset for element hops; -1 on synthetic steps). |
| `steps[].field_name` / `field_type` | string | The field. |
| `steps[].inner_type` | string | Present for containers. |
| `steps[].element_index` | int | -1 for a direct field. |
| `steps[].elem_stride` | int | Present when > 0: element stride in the container data. |
| `steps[].elem_value_offset` | int | Present when > 0: the pointer's offset inside the element. |
| `steps[].via_handle` | bool | Present (true) when the hop is through a handle, not a raw pointer: no CE pointer chain can follow it. |
| `steps[].to_name` / `to_class` | string | Names of `to`. |

**Errors and notes**
- `"Missing target"`; `"Invalid target address"` (not strict hex, or 0).
- On `no_engine` / `no_gworld` only `found`, `status`, `root_kind` are sent; when the owner was not found (`invalid_target`, `owner_deadline`, or `cancelled` that early) only `found` and `status`.
- `ok_via_level`: the actor's level is not forward-reachable; the first two steps are synthetic (`field_type` `WorldLevel` then `LevelActor`, `field_offset` -1, `element_index` -1) and are not pointer dereferences. Do not build a CE chain through them.
- Element address of a container hop = `*(from + field_offset)` data + `element_index * elem_stride + elem_value_offset`.

**Example**
```json
{"id": 18, "cmd": "find_path_from_gworld", "target": "0x7FF6BB100040", "object_addr": "0x7FF6BB100000", "max_depth": 6}
```

### `get_ce_pointer_info`

Builds a Cheat Engine pointer (base + offsets) that reaches a field of an object through the object array, so a CE
record survives a game restart. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | The object. |
| `field_offset` | int | no (default 0) | Byte offset of the field inside the object. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `module` | string | Main module file name without extension (UTF-8). |
| `module_base` | hex string | Main module base. |
| `gobjects_rva` | hex string | Object array address minus `module_base`. |
| `internal_index` | int | The object's index. |
| `chunk_index` / `within_chunk` | int | `index / 65536` and `index % 65536`. |
| `field_offset` | int | Echo. |
| `packed_layout` | bool | True on the packed object-item layout: `ce_base` is then the absolute object address. |
| `flat_layout` | bool | Present (true) on a flat (non-chunked) array: `ce_base` is then the absolute object address. |
| `warning` | string | Present on packed or flat layouts: the pointer is absolute and does not survive a restart or ASLR rebase. |
| `objects_offset` | int | Chunked layouts only: offset of the Objects field inside the array. |
| `ce_offsets` | array of int | CE offsets in CE's order (the first is added last). Chunked: `[field_offset, within_chunk * item_size + item_obj_offset, chunk_index * 8]`. Packed/flat: `[field_offset]`. |
| `ce_base` | string | Chunked: `"<module file name with extension>"+<RVA in uppercase hex, no 0x>`, the RVA of the Objects field (`gobjects_rva + objects_offset`), quotes included. Packed/flat: absolute object address as a hex string. |

**Errors and notes**
- `"Missing addr"`; `"Cannot read InternalIndex"` (not an object, or an unparsable address); `"Not an object in the object array: ..."` (the slot at its index holds another object).
- Chunked chain, as CE evaluates it: read `[ce_base]` (the chunk table), add `ce_offsets[2]` and read (the chunk), add `ce_offsets[1]` and read (the object), add `ce_offsets[0]` (the field). Enter the offsets into a CE pointer record in the order given.

**Example**
```json
{"id": 23, "cmd": "get_ce_pointer_info", "addr": "0x1F809E08FB0", "field_offset": 64}
```

### `begin_snapshot`

Starts a snapshot capture: validates the numeric scope and returns the object count for progress. Read-only. There is no
server-side session; the capture itself is `snapshot_chunk`, called repeatedly, and there is no end command. It clears
the DLL's object-name cache so names in the capture are fresh.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `data_type` | string | no (default `"NumericNoByte"`) | `"NumericNoByte"` (every numeric property except 1-byte ones) or `"NumericAll"`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `total` | int | Current object-array slot count. |

**Errors and notes**
- `"snapshot data_type must be NumericNoByte or NumericAll"` for any other value.

**Example**
```json
{"id": 7, "cmd": "begin_snapshot", "data_type": "NumericNoByte"}
```

### `snapshot_chunk`

Captures the numeric property values of every object in a window of object-array slots, as raw little-endian bytes.
Read-only. Stateless paging, like `get_object_list`. One chunk walks its whole window with no time limit, across several
worker threads, so a big `limit` is a long call.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `offset` | int | no (default `0`) | First object-array slot. Negative is treated as `0`. |
| `limit` | int | no (default `100`) | Number of slots. Negative is treated as `0`. |
| `data_type` | string | no (default `"NumericNoByte"`) | Numeric scope: `"NumericNoByte"` or `"NumericAll"`. |
| `game_only` | bool | no (default `true`) | Skip objects whose class lives in an engine package. |
| `array_cap` | int | no (default `256`) | How many places of each array, map or set are read, from the first; a removed element of a map or set still takes one. What is past them is counted in `arrays_capped`. |
| `native_c` | bool | no (default `false`) | Also capture guesses for the unreflected bytes of each object as synthetic fields named `"<raw@0xNN>"`. |
| `auto_skip_noise` | bool | no (default `false`) | Skip pure engine/system classes (UI widgets, textures, sounds, effects, animation instances, `/Script` engine packages). Actor, Pawn, Character and component classes are always kept. |
| `numeric_family` | string | no (default `"Any"`) | `"Any"`, `"IntegersOnly"` (drop float/double) or `"FloatsOnly"` (drop every integer). Unknown values mean `"Any"`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `total` | int | Object-array slot count. |
| `scanned` | int | Slots covered by this chunk. Advance `offset` by this. |
| `walk_ms` | int | Time spent walking objects, in ms. |
| `serialize_ms` | int | Time spent building the reply, in ms. |
| `worker_faulted` | bool | `true` when a worker thread faulted: part of this window was not captured even though `scanned` covers it. Treat the whole capture as unusable. |
| `arrays_cut` | int | How many of this chunk's objects hold more container elements than the capture reads from one object (50,000 elements, or 750 ms). |
| `objects[].arrays_cut` | bool | Present (`true`) only on such an object: elements past that limit are not in `arrays`. |
| `arrays_capped` | int | How many of this chunk's objects have an array, map or set of numbers with elements past its first `array_cap` places. |
| `objects[].arrays_capped` | bool | Present (`true`) only on such an object: the elements past those places are not in `arrays`, which may be empty. |
| `objects[].index` | int | Object-array slot (stable within the session). |
| `objects[].addr` | hex string | Object address. |
| `objects[].name` | string | Object name. |
| `objects[].class` | string | Class name. |
| `objects[].outer_class` | string | Class name of the object's immediate outer. |
| `objects[].path` | string | Full object path (identity across sessions). |
| `objects[].fields[].name` | string | Property name (or `"<raw@0xNN>"` for a `native_c` guess). |
| `objects[].fields[].off` | int | Byte offset in the object. |
| `objects[].fields[].type` | string | Property type, e.g. `"FloatProperty"`, `"IntProperty"`. |
| `objects[].fields[].hex` | string | The value's raw bytes, little-endian, uppercase hex, no `0x`. |
| `objects[].arrays[].field` | string | Present only when the object has captured struct arrays: the array property's name. |
| `objects[].arrays[].elements[].i` | int | Element index. |
| `objects[].arrays[].elements[].key_name` | string | Present only when a key field was found: the inner field that identifies the element (e.g. `"ItemID"`). |
| `objects[].arrays[].elements[].key_value` | string | Present with `key_name`: that field's rendered value. |
| `objects[].arrays[].elements[].fields[]` | array | The element's numeric fields, same shape as `fields[]` (`off` is relative to the element). |

**Errors and notes**
- `"snapshot data_type must be NumericNoByte or NumericAll"`.
- Only objects with at least one captured numeric field are returned, so `objects` is usually shorter than `scanned`.
- Stop when `offset >= total`. The object array can grow during a capture; re-read `total` from each reply.

**Example**
```json
{"id": 8, "cmd": "snapshot_chunk", "offset": 0, "limit": 8192, "data_type": "NumericNoByte", "game_only": true, "auto_skip_noise": true}
```

-----

## 5.3 Classes, properties and functions

Reflection data: class layouts, enums, UFunctions and where native code touches a property.

### `walk_class`

Returns the reflected layout of a class, struct or function: its size, super class and every property (inherited ones
included), with types and offsets. Read-only. The result is cached per address.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Address of a live UClass, UScriptStruct or UFunction. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `class.name` | string | Class / struct name. |
| `class.full_path` | string | Full object path. |
| `class.super_addr` | hex string | Super class / struct address; `"0x0"` when none. |
| `class.super_name` | string | Super class / struct name. |
| `class.props_size` | int | Total size of the class's properties in bytes (UStruct PropertiesSize). |
| `class.super_props_size` | int | The super's PropertiesSize: where the class's own properties normally begin. |
| `class.own_props_start` | int | Lowest offset of the class's own (not inherited) properties; `-1` when it has none or it was not measured. Prefer it over `super_props_size` as the own/inherited boundary (an empty super struct reports size 1). |
| `class.fields[]` | array | Every property along the whole super chain. |
| `class.fields[].addr` | hex string | Address of the property object (FProperty / UProperty). |
| `class.fields[].name` | string | Property name. |
| `class.fields[].type` | string | Property type, e.g. `"FloatProperty"`, `"ArrayProperty"`, `"StructProperty"`. |
| `class.fields[].offset` | int | Byte offset in an instance. |
| `class.fields[].size` | int | Element size in bytes; the full footprint is `size * array_dim`. |
| `class.fields[].prop_flags` | hex string | Property flags (`CPF_*`, 64-bit) as `"0x..."`. Omitted when 0. |
| `class.fields[].array_dim` | int | Static array dimension (`Type Foo[N]`). Omitted when 1. |
| `class.fields[].struct_type` | string | StructProperty: the struct name. |
| `class.fields[].obj_class` | string | Object-family property: the class of the value (for a class-valued property this is `"Class"`). |
| `class.fields[].meta_class` | string | ClassProperty / SoftClassProperty: the class it holds a subclass of (`TSubclassOf<APawn>` gives `"Pawn"`). Absent means unknown. |
| `class.fields[].enum_name` | string | Enum-typed property: the UEnum name. |
| `class.fields[].enum_underlying` | string | EnumProperty: the underlying integer property type (e.g. `"Int8Property"`), which carries the signedness. |
| `class.fields[].bool_mask` | int | BoolProperty packed into a shared byte: its single-bit mask. Absent for a whole-byte bool or when unresolved. |
| `class.fields[].inner_type` / `inner_struct_type` / `inner_obj_class` / `inner_meta_class` / `inner_enum` | string | ArrayProperty (or other single-inner container): the element's type, struct name, object class, meta class, enum. |
| `class.fields[].key_type` / `key_struct_type` / `key_obj_class` / `key_meta_class` / `key_enum` | string | MapProperty: the same for the key. |
| `class.fields[].value_type` / `value_struct_type` / `value_obj_class` / `value_meta_class` / `value_enum` | string | MapProperty: the same for the value. |
| `class.fields[].elem_type` / `elem_struct_type` / `elem_obj_class` / `elem_meta_class` / `elem_enum` | string | SetProperty: the same for the element. |
| `class.fields[].inner_of` / `key_of` / `value_of` / `elem_of` | object | A side that is a container itself, or an enum wider than a byte: that side as a field of its own, with `type`, `size` and any of the extended keys in this table, these included. Absent for every other side. |

Every optional field key is present only when it has a non-empty / non-default value.

**Errors and notes**
- `"Missing addr"`.
- `"Not a live class at <addr> -- freed (a level travel?) or never a UObject"`: the address is not an object in the object array now (a malformed `addr` lands here too).
- `"Not a class or struct at <addr> -- it holds <name> (<class>); walk_class reads a class, a struct or a function"`: the address is an object of another kind. To get a class from an instance, use the instance's `class_addr` from `get_object`.
- `walk_class_batch` returns the same `class` objects for many addresses in one call.

**Example**
```json
{"id": 12, "cmd": "walk_class", "addr": "0x7FF6A0012340"}
```

### `walk_class_batch`

Walks many classes in one round trip; each element has exactly the shape of `walk_class`'s `class`. Read-only. Can be
long for a big list.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addrs` | array of hex string | yes | Class / struct / function addresses. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `classes[]` | array of object | One class object per accepted address, in order, shaped like `walk_class`'s `class`. |
| `count` | int | Length of `classes`. |

**Errors and notes**
- `"Missing or non-array 'addrs'"`.
- Unlike `walk_class`, there is no live-object check: an address that is not a class yields an element with empty `name` and empty `fields`, not an error.
- Elements of `addrs` that are not strings, or are empty strings, are DROPPED (no placeholder), which shifts the positions of later results. Send only non-empty strings, or check `count` against what you sent.
- If the client disconnects or the DLL shuts down mid-batch, the list is cut short with no flag; compare `count` with the number sent.

**Example**
```json
{"id": 13, "cmd": "walk_class_batch", "addrs": ["0x7FF6A0012340", "0x7FF6A0056780"]}
```

### `list_classes`

Lists class objects (`UClass` and Blueprint-generated classes) with a heuristic "interest" score. Read-only; walks the whole object array to count, and builds rows for at most `limit` classes.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `game_only` | bool | no (default true) | Skip classes in engine packages. |
| `limit` | int | no (default 5000, clamped 1-50000) | Most rows. Rows are the first `limit` qualifying classes in object-array order, then sorted. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `classes` | array of object | Sorted by `score` descending, then `class_name` ascending. |
| `classes[].class_name` | string | Class name. |
| `classes[].class_addr` | hex string | `UClass` address. |
| `classes[].class_path` | string | Full path. |
| `classes[].super_name` | string | Super class name. |
| `classes[].property_count` | int | Number of reflected properties the class walk returned. |
| `classes[].properties_size` | int | The class's `PropertiesSize` (instance size in bytes). |
| `classes[].score` | int | Heuristic score, 0 or more; higher = more likely interesting game data. |
| `total` | int | Length of `classes`. |
| `total_classes` | int | Every qualifying class in the object array, also those past `limit`. |
| `scanned_objects` | int | Object-array size. |
| `truncated` | bool | `limit` was reached: the list is a page. A class missing from it may still exist. |

**Errors and notes**
- A cancelled walk returns partial counts without a flag.

**Example**
```json
{"id": 17, "cmd": "list_classes", "game_only": true, "limit": 5000}
```

### `list_enums`

Lists every enum (native UEnum and Blueprint UserDefinedEnum) with its entries. Read-only; a full scan of the object
array, so it can take seconds on large games. Class default objects are not listed.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `enums[].addr` | hex string | UEnum address. |
| `enums[].name` | string | Enum name. |
| `enums[].full_path` | string | Full object path. |
| `enums[].entries[].n` | string | Entry name (as stored by the engine, e.g. `"EMovementMode::MOVE_Walking"` or `"MOVE_Walking"`). |
| `enums[].entries[].v` | int | Entry value (64-bit). |
| `count` | int | Length of `enums`. |
| `truncated` | bool | Present (and `true`) only when the scan was aborted (client gone or DLL shutting down); the list is partial. |
| `enum_names_failed` | bool | Present (and `true`) only when the DLL never located the enum-names table on this game: every `entries` array is then empty. |

**Errors and notes**
- No command-specific errors.

**Example**
```json
{"id": 14, "cmd": "list_enums"}
```

### `walk_functions`

Lists the UFunctions of a class with their signatures: flags, parameter block size and each parameter (and, on a
Blueprint function, its locals). Read-only. Use it before `invoke_function`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Class address. |
| `include_interfaces` | bool | no (default `false`) | Also list the functions the class has only through an interface it implements; each such entry carries `interface`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `count` | int | Length of `functions`. |
| `functions[].name` | string | Function name. |
| `functions[].interface` | string | Present only for a function reached through an interface: the interface class name. |
| `functions[].full` | string | Full object path of the function. |
| `functions[].addr` | hex string | UFunction address. |
| `functions[].flags` | int | `EFunctionFlags` bit set (unsigned 32-bit). |
| `functions[].num_parms` | int | Number of parameters, the return value included. |
| `functions[].parms_size` | int | Size of the parameter block in bytes. |
| `functions[].ret_offset` | int | Offset of the return value in the parameter block (`65535` when there is none). |
| `functions[].ret` | string | Return type name; `""` for none. |
| `functions[].params[].name` | string | Parameter (or local) name. |
| `functions[].params[].type` | string | Property type. |
| `functions[].params[].size` | int | Size in bytes. |
| `functions[].params[].offset` | int | Offset in the parameter block. |
| `functions[].params[].out` | bool | Out parameter (`CPF_OutParm`). |
| `functions[].params[].ret` | bool | The return value (`CPF_ReturnParm`). |
| `functions[].params[].parm` | bool | `true` for a parameter (return value included), `false` for a Blueprint local that follows the parameters. |
| `functions[].params[].struct_type` | string | Present for a StructProperty: the struct name. |
| `functions[].params[].obj_class` | string | Present for an object-family parameter: the expected class. |
| `functions[].params[].struct_fields[]` | array | Present for a StructProperty whose layout was walked: its direct members (not recursive). |
| `functions[].params[].struct_fields[].name` / `.type` / `.offset` / `.size` | string / string / int / int | Member name, type, offset inside the struct, size. |
| `functions[].params[].struct_fields[].bool_mask` | int | Present only for a bool packed into a shared byte: its single-bit mask. |

**Errors and notes**
- `"Missing addr"`.
- An address that is not a class returns `count: 0` (no error).

**Example**
```json
{"id": 15, "cmd": "walk_functions", "addr": "0x7FF6A0012340", "include_interfaces": true}
```

### `list_all_functions`

Lists every function (`UFunction`) of every class in one flat list, without parameters (use `walk_functions` on a class for those). Read-only; can take several seconds.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `game_only` | bool | no (default true) | Skip classes in engine packages. |
| `limit` | int | no (default 100000, not clamped) | Most functions returned. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `functions` | array of object | The functions. |
| `functions[].class_name` | string | Owning class. |
| `functions[].class_addr` | hex string | Its `UClass`. |
| `functions[].super_name` | string | The class's super class. |
| `functions[].class_path` | string | The class's full path. |
| `functions[].func_name` | string | Function name. |
| `functions[].func_addr` | hex string | The `UFunction` object. |
| `functions[].function_flags` | int | `EFunctionFlags` bit set (unsigned 32-bit). |
| `functions[].num_parms` | int | Parameter count (return value included). |
| `functions[].parms_size` | int | `ParmsSize` read from the function. |
| `functions[].buffer_bytes` | int | Size of the parameter buffer, measured from the end of the parameter chain. Use this, not `parms_size`, to size a call buffer. |
| `total` | int | Length of `functions`. |
| `total_functions` | int | Same as `total` (not a pool size). |
| `scanned_objects` | int | Object-array entries walked. |
| `scanned_classes` | int | Classes examined (not all of them contributed a row). |
| `truncated` | bool | `limit` was reached; more functions exist. |
| `aborted` | bool | The walk was cancelled; the list is incomplete. |
| `limit` | int | The limit used. |

**Errors and notes**
- No error cases of its own. Check `truncated` / `aborted` before concluding that a function does not exist.

**Example**
```json
{"id": 18, "cmd": "list_all_functions", "game_only": true, "limit": 100000}
```

### `walk_function_props`

Lists the properties one UFunction reads or writes: exactly from its bytecode for a script function, or by
disassembling native x64 code (heuristic) for a native one. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `func_addr` | hex string | yes | UFunction address. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `func_addr`, as sent. |
| `script_bytes` | int | Bytecode size (0 = native or empty). |
| `method` | string | `"bytecode"` (exact), `"disasm"` (native, heuristic), `"none"` (native but analysis unavailable), `"blueprint_no_script"` (script function with no usable bytecode: nothing analysed), `"bytecode_unreadable"` (bytecode did not read: nothing scanned). The last two are refusals, not "touches nothing". |
| `unmapped` | int | Disasm: `[reg+off]` accesses matching no property. |
| `budget_hit` | bool | Disasm: the instruction budget ran out; `props` is a prefix. |
| `decoded` | bool | With `"bytecode"`: every statement was understood, so each read and write is exact, apart from the calls named below. `false`: the bytes were scanned for the access opcodes instead. An older DLL does not send it. |
| `props[].prop_addr` | hex string | Property. |
| `props[].name` / `type` | string | Name and type, e.g. `FloatProperty`. |
| `props[].occurrences` | int | Accesses. |
| `props[].write_count` | int | Of those, writes: assignments, and arguments that the called function assigns. |
| `props[].scope` | string | `instance`, `local`, `default`, `sparse`, `struct`, `frame`, `constant` (the property itself as a value). |
| `props[].offset` | int | Disasm: member offset; -1 otherwise. |
| `props[].confidence` | string | Disasm: `"high"` (base proven `this`) or `"low"`; `""` for bytecode. |
| `props[].write_sites` | array of hex string | Disasm, present when there are writes: the instructions that write the field. |
| `props[].write_sites_via_this` | int | With `write_sites`: the first this-many write through `this`. |
| `props[].write_sites_truncated` | bool | Present (true) when there were more write sites than listed. |
| `props[].shared_offset` | int | Present when > 1: properties sharing this offset (packed bools); an access may be to any of them. |

**Errors and notes**
- `"Missing func_addr"`. Assigning a struct's member or an array's element writes the struct or the array too.
- A property passed by reference to a function that assigns it is written: `Array_Add(self.List, x)` writes `List` and
  reads `x`. A native function's declaration says what it assigns; a Blueprint function's own bytecode is followed. It
  counts as a read when that cannot be found out: a call by name on an object of no known class, a Blueprint interface's
  function, a function whose bytecode is not understood, and an override that assigns what the function it replaces does not.
- With `decoded` false, a write whose left side is wrapped (`Other.Field = x`) and one by a called function count as reads.

**Example**
```json
{"id": 22, "cmd": "walk_function_props", "func_addr": "0x1B2C3D40"}
```

### `walk_function_script`

Lists a Blueprint function's bytecode as text, one statement a line. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `func_addr` | hex string | yes | UFunction address. |
| `first` | int | no (0) | Index of the first line to send. |
| `limit` | int | no (5000) | Most lines to send (1 to 20000). |
| `inline_temps` | bool | no (`false`) | Write a compiler temporary (`CallFunc_*`, `K2Node_*`, `Temp_*`) that is set once and read once at the place that reads it, where the text still means the same. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `func_addr`, as sent. |
| `func_name` / `owner_class` | string | The function, and the class it is declared in. |
| `method` | string | `"bytecode"`, or why there is none: `"native"` (its code is machine code), `"blueprint_no_script"` (a script function with no body), `"bytecode_unreadable"` (its bytecode, or the header that says where it is, does not read), `"none"` (its flags do not read). |
| `script_bytes` | int | Bytecode size. |
| `complete` | bool | Decoded to its end. |
| `stop` / `stop_at` | string / int | Present when not complete: why it stopped and at which offset, e.g. `unknown byte 0xEE at 0x01F4`. The statements before it are sent. |
| `odd_jumps` | int | Jumps that lead to no statement. Not 0: the bytecode was misread, and the text is not to be relied on. |
| `total` / `first` / `truncated` | int / int / bool | How many lines there are: one a statement, less `inlined`; the index of `lines[0]`; whether more follow the last line. |
| `inlined` | int | Present with `inline_temps`: statements that have no line, because they are written into another. |
| `entries[].at` / `name` | int / string | An event graph (`ExecuteUbergraph_*`): where each event starts. |
| `lines` | array | The statements, in the order they are stored. |
| `lines[].statement` | int | Present with `inline_temps` when it is not `at`: the statement's own offset. `at` is then the offset of a statement right before it that has no line, and that a jump or an event leads to, so that what led there still finds a line. |
| `lines[].at` / `op` / `text` | int / string / string | Offset of the statement (with `inline_temps`, see `statement`), opcode name without its `EX_`, and the statement, e.g. `self.Health = KismetMathLibrary.Subtract_FloatFloat(self.Health, Damage)`. |
| `lines[].target` | int | Present for a jump or a push: the offset it names. |
| `lines[].calls[]` | array | Present when it calls: `name`; `func_addr`: the called function. For a call by name on the object itself it is the one of the function's own class or the nearest base; a derived class may override it. Absent for a call by name on another object, where the object decides; `entry` when the first argument is an integer constant (an event's start in the event graph). |
| `lines[].events` | array of int | Present in an event graph, on a statement that an event reaches: those events, as indices into `entries`. When `complete` is `false`, what reaches a statement is not known, and no line has the key. |

**Errors and notes**
- `"Missing func_addr"`. A byte that is no known opcode stops the listing; nothing after it is guessed.

**Example**
```json
{"id": 22, "cmd": "walk_function_script", "func_addr": "0x1B2C3D40"}
```

### `get_function_code_addr`

Returns a native UFunction's code entry point (UFunction::Func), the address to disassemble in CE. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `func_addr` | hex string | yes | UFunction address. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `func_addr` | string | The request's `func_addr`, as sent. |
| `code_addr` | hex string | Native entry; `""` for a script/Blueprint function (its Func is the shared interpreter), when the Func offset is not detected, or when the slot is not a code pointer. |

**Errors and notes**
- `"Missing func_addr"`.

**Example**
```json
{"id": 21, "cmd": "get_function_code_addr", "func_addr": "0x1B2C3D40"}
```

### `find_property_xrefs`

Finds the UFunctions whose Blueprint/script bytecode references a given property. Native (C++) functions have no
bytecode and are never found here. Read-only; scans every function (30 s deadline).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `prop_addr` | hex string | yes | The FProperty/UProperty address. Unparsable gives no results. |
| `game_only` | bool | no (default true) | Skip functions owned by engine packages. |
| `max_results` | int | no (default 200; 0 or less becomes 200) | Most results. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `prop_addr`, as sent. |
| `scan` | object | `functions_scanned`, `functions_with_script`, `objects_total`, `duration_ms` (ints), `deadline_hit` (bool), `cap_hit` (bool: stopped at `cap`, the list is a prefix), `cap` (int, effective `max_results`). |
| `xrefs` | array of object | One per referencing function. |
| `xrefs[].func_addr` | hex string | Function. |
| `xrefs[].func_name` / `func_full` | string | Short and full name. |
| `xrefs[].owner_class` / `owner_class_addr` | string / hex string | Owning class. |
| `xrefs[].occurrences` | int | Accesses in the bytecode. An assignment and a context name their property once more ahead of the access; that is not counted. |
| `xrefs[].write_count` | int | Of those, writes (reads = occurrences - write_count), by the rules of `walk_function_props`: assignments, those of a struct's member or an array's element, and arguments that the called function assigns. |
| `xrefs[].kind` | string | `"instance"`, `"local"` or `"ref"`. |
| `xrefs[].event` | string | Present for ubergraph functions: the Blueprint event(s) from whose start the reference can be reached, comma-separated. |

**Errors and notes**
- `"Missing prop_addr"`. A function whose bytecode is not understood to its end is scanned byte by byte instead: a wrapped
  assignment (`Other.Field = x`) and a write by a called function then count as reads, and `event` is the event that starts nearest before the reference.

**Example**
```json
{"id": 19, "cmd": "find_property_xrefs", "prop_addr": "0x1F2A3B4C5D0", "game_only": true}
```

### `find_functions_by_class`

Finds the UFunctions that take a given class or struct as a direct parameter or return value, by reflection, so
native functions are included. Same response shape as `find_property_xrefs`. Read-only; scans every function.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_addr` | hex string | yes | UClass or UScriptStruct address. |
| `game_only` | bool | no (default true) | Skip functions owned by engine packages. |
| `max_results` | int | no (default 200; 0 or less becomes 200) | Most results. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `query_addr` | string | The request's `class_addr`, as sent. |
| `scan` | object | As in `find_property_xrefs`; here `functions_with_script` counts matched functions. |
| `xrefs` | array of object | One per matching function. |
| `xrefs[].func_addr`, `func_name`, `func_full`, `owner_class`, `owner_class_addr` | | As in `find_property_xrefs`. |
| `xrefs[].occurrences` | int | Matching parameters. |
| `xrefs[].write_count` | int | Always 0. |
| `xrefs[].kind` | string | `"param"` or `"return"`. |

**Errors and notes**
- `"Missing class_addr"`. Array/map element types are not inspected.

**Example**
```json
{"id": 20, "cmd": "find_functions_by_class", "class_addr": "0x1F2A3B4C000"}
```

### `search_properties`

Searches the reflected properties of every class by property name and/or property type. Results are deduplicated per defining class, so an inherited field appears once. Read-only; walks every class and, for previews, reads one representative instance per class. Can be slow.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `query` | string | one of `query` / `types` | Case-insensitive substring of the property name. |
| `types` | array of string | one of `query` / `types` | Property type names to keep, e.g. `"FloatProperty"`, `"IntProperty"` (case-insensitive equality). Non-string elements are ignored. Empty or absent = all types. |
| `game_only` | bool | no (default true) | Skip classes in engine packages (`/Script/Engine`, `/Script/CoreUObject`, ...). |
| `limit` | int | no (default 200, clamped 1-50000) | Most rows returned. |
| `deep` | bool | no (default false) | Also descend into struct members and struct-typed container elements; such rows have `is_nested: true` and a dotted path in `prop_name` (e.g. `SaveSlotList[].MsTuneData.GP`). Works with `types` alone too. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `results` | array of object | The matches. |
| `results[].class_name` | string | Class the row is reported on (same as `defining_class_name`). |
| `results[].class_addr` | hex string | That class's `UClass`. |
| `results[].class_path` | string | Full path of the class. |
| `results[].super_name` | string | Super class name. |
| `results[].prop_name` | string | Property name (a dotted path when `is_nested`; `Stats[2]` for one value of a fixed-length array). |
| `results[].prop_type` | string | Property type, e.g. `FloatProperty`. |
| `results[].prop_offset` | int | Byte offset in the object. Informational only for nested rows. |
| `results[].prop_size` | int | Element size in bytes. |
| `results[].array_dim` | int | How many values the property holds, for a property of a fixed-length array (`int Stats[4]`). Absent otherwise. |
| `results[].struct_type` | string | Struct name for a `StructProperty`, else `""`. |
| `results[].inner_type` | string | Element type for a container, else `""`. |
| `results[].prop_flags` | hex string | The property's `CPF_*` flags (64-bit). Absent when 0. |
| `results[].defining_class_name` | string | Class that declares the property. |
| `results[].defining_class_addr` | hex string | Its `UClass`. |
| `results[].defining_class_path` | string | Its full path. |
| `results[].inherited_by_count` | int | How many other classes inherit this same field. |
| `results[].field_addr` | hex string | The property object (`FProperty*`/`UProperty*`); the key for `find_property_xrefs`. |
| `results[].bool_mask` | int | For a packed bitfield bool: the single bit it owns in the byte at `prop_offset`. Absent otherwise. |
| `results[].bool_native` | bool | `true` for a bool that owns its whole byte. Absent otherwise. A bool with neither key has an unresolved layout: do not write a whole byte to it. |
| `results[].is_nested` | bool | `true` for a `deep` row. Absent otherwise. Such a row has no class-absolute address. |
| `results[].preview` | string | The value read from a representative instance. Absent when none was read. Ends with `" (subclass instance)"` when read from a subclass object, `" (CDO default)"` when only the class-default object exists in the whole hierarchy. |
| `total` | int | Length of `results`. |
| `scanned_classes` | int | Classes examined. |
| `scanned_objects` | int | Objects actually walked. |
| `truncated` | bool | The `limit` was reached; more matches exist. |
| `aborted` | bool | The walk was cancelled; results are incomplete. |

**Errors and notes**
- `"Missing query or type filter"` when `query` is empty and `types` is empty or absent.
- A property that is a fixed-length array has a row for each of its values, at the value's own `prop_offset`, up to 32 of them. A later one is found by its own name (`Stats[70]`), as is a single one. Each row counts towards `limit`. A `deep` row names such an array once, at its first value.

**Example**
```json
{"id": 5, "cmd": "search_properties", "query": "Health", "types": ["FloatProperty"], "limit": 500, "deep": false}
```

### `search_properties_batch`

The same search as `search_properties` for several name queries in one walk, with results grouped per query. No previews, no `deep`. Read-only; one class walk for all queries, much faster than separate calls.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `queries` | array of string | yes | Property-name substrings (case-insensitive). Non-string and empty elements are dropped. |
| `types` | array of string | no | Type filter applied to every query, as in `search_properties`. |
| `game_only` | bool | no (default true) | Skip classes in engine packages. |
| `limit` | int | no (default 200, not clamped) | Most rows PER QUERY. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `per_query` | array of object | One entry per kept query, in request order. |
| `per_query[].query` | string | The query. |
| `per_query[].results` | array of object | Rows with the same keys as `search_properties` `results[]`, except `preview` and `is_nested`, which never appear. A fixed-length array is ONE row here, under its plain name and at its first value, with `array_dim`. |
| `per_query[].match_count` | int | Length of that `results`. |
| `per_query[].truncated` | bool | This query hit `limit`. |
| `query_count` | int | Number of kept queries. |
| `total` | int | Sum of all `match_count`. |
| `scanned_classes` | int | Classes examined. |
| `scanned_objects` | int | Objects walked. |
| `aborted` | bool | The walk was cancelled; results are incomplete. |

**Errors and notes**
- `"Missing or empty 'queries' array"`; `"All queries empty after filtering"` when no non-empty string remains.

**Example**
```json
{"id": 6, "cmd": "search_properties_batch", "queries": ["Health", "Gold", "Ammo"], "limit": 200}
```

### `detect_noise_classes`

Classifies class names as engine/system "noise" (classes that cannot hold gameplay data) so a client can pre-select them for exclusion. Read-only; one walk over the object array.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_names` | array of string | no | Class names (exact). Non-string elements are ignored; duplicates are removed. Absent or empty gives an empty answer. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `classes` | array of object | One entry per distinct input name, in input order. |
| `classes[].class_name` | string | The name. |
| `classes[].is_noise` | bool | `true` only if every class of that name lives in an engine package or derives from `Widget`/`UserWidget`, `SoundBase`, `Texture`, `MaterialInterface`, `ParticleSystem`, `NiagaraSystem` or `AnimInstance`. Never for `ActorComponent` subclasses. An unresolved name is `false`. |
| `classes[].reason` | string | `"engine package"`, `"engine base class"`, or `""` when not noise. |

**Errors and notes**
- No error cases of its own.

**Example**
```json
{"id": 16, "cmd": "detect_noise_classes", "class_names": ["WBP_HUD_C", "BP_Enemy_C", "Texture2D"]}
```

-----

## 5.4 Instances and memory

Live values of one object, the world's actors, containers, DataTables, and raw memory.

### `walk_instance`

Reads a live object's properties with their current values: every reflected field of its class, decoded, plus inline
array / map / set elements. Read-only. The main command for inspecting an object's state.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Object address (or the address of raw struct data, with `class_addr`). Parsed strictly. |
| `class_addr` | hex string | no (default: the object's own class) | Walk the memory as this UClass / UScriptStruct instead. Use it for a struct inside a container or an object whose header you do not trust. Parsed strictly. |
| `array_limit` | int | no (default `64`, clamped `1`..`16384`) | Most inline elements read per array, map or set. |
| `preview_limit` | int | no (default `2`, clamped `0`..`6`) | Most members shown in a struct field's preview `value` text; `0` gives no preview. |
| `fill_gaps` | bool | no (default `false`) | Also add rows that guess the type of unreflected byte ranges ("guessed" rows). Skipped for classes larger than 1 MB. |
| `lean` | bool | no (default `false`) | Return the lean shape (see below): the full shape minus display-only keys. |

**Response**

Top level (the walk result is merged at the top of the response):

| Key | Type | Meaning |
|---|---|---|
| `addr` | hex string | The walked address. Always present. |
| `name` | string | Object name (for raw struct data: the struct name; for a definition: the class name). Not in lean. |
| `class` | string | Class (or struct) name used for the walk. Not in lean. |
| `class_addr` | hex string | Its address. Not in lean. |
| `outer` | hex string | Outer object address (`"0x0"` when none or raw struct data). Not in lean. |
| `outer_name` | string | Outer object name. Not in lean. |
| `outer_class` | string | Outer object's class name. Not in lean. |
| `props_size` | int | Class PropertiesSize in bytes. Present only when > 0, not in lean. |
| `is_definition` | bool | Present (`true`) only when `addr` is itself a class or struct definition (its class is `Class`, `ScriptStruct`, `BlueprintGeneratedClass` or `WidgetBlueprintGeneratedClass`). `fields` then lists the type's layout with no values: `value` holds the struct name, `"→ <Class>"` or the enum name. |
| `stale` | bool | Present (`true`) only when the class pointer is implausible (freed or recycled object). `fields` is empty; do not retry with `fill_gaps`. |
| `unreadable` | bool | Present (`true`) only when the object header could not be read at all (freed). `fields` is empty. |
| `no_header` | bool | Present (`true`) only when the address has no readable class pointer (freed, or not an object). `fields` is empty. |
| `enum_names_failed` | bool | Present (`true`) only when the DLL never located the enum-names table; enum fields then carry no entries. |
| `gap_fill_skipped` | bool | Present (`true`) only when `fill_gaps` was skipped because the class is larger than 1 MB; the reflected fields are complete. Not in lean. |
| `fields[]` | array | One object per property (layout below). |

Each `fields[]` element. Keys marked "full only" are omitted when `lean` is `true`; every other key is identical in
both shapes and present only under the stated condition:

| Key | Type | Meaning |
|---|---|---|
| `name` | string | Property name (a guessed row has a synthetic name). |
| `type` | string | Property type. |
| `offset` | int | Byte offset in the object. |
| `size` | int | Size in bytes. |
| `hex` | string | Full only, when readable: raw bytes, uppercase hex. |
| `value` | string | Full only, when non-empty: decoded value text (number, `"true"`/`"false"`, enum name, struct preview, address...). |
| `guessed` | bool | Present (`true`) for a row from `fill_gaps` (bytes interpreted, not reflected). |
| `synthetic` | bool | Present (`true`) for a native member the DLL knows but no property declares (for example an owner's subsystem map). |
| `fixed_count` | int | Present when > 1: a property declared as an array (`int32 Stats[3]`), whose values lie side by side in the object. The row's own keys are the FIRST value's, and `size` is one value's. |
| `fixed_elements[]` | array | With `fixed_count`: a complete `fields[]` element for each value, up to `array_limit`, named `Stats[0]`, `Stats[1]`, ... at its own `offset`. In the lean shape too. |
| `ptr` | hex string | Pointer-valued field that points somewhere: the target address. |
| `ptr_name` | string | Full only, with `ptr`: the target object's name. |
| `ptr_class` | string | With `ptr`: the target's class name. |
| `ptr_class_addr` | hex string | With `ptr`, when known: the target's class address. |
| `ptr_via_handle` | bool | Present (`true`) when `ptr` was resolved through a handle the type does not name (an optional wrapping a weak/soft/lazy pointer). |
| `bool_bit` | int | BoolProperty: bit index 0-7 in its byte. |
| `bool_mask` | int | Full only, BoolProperty: the field mask byte. |
| `bool_byte_offset` | int | Full only, BoolProperty: byte offset added to `offset`. |
| `bool_native` | bool | Present (`true`) for a whole-byte bool (write `01`/`00`). Absent means packed (use `bool_mask` read-modify-write) or unresolved (do not write). |
| `delegate_pad` | int | Present when > 0: bytes to add to `offset` before dereferencing a delegate's payload (checked builds of UE 5.3+). |
| `count` | int | ArrayProperty (also a multicast delegate's invocation list): element count. |
| `array_data_addr` | hex string | ArrayProperty, non-null: address of element 0. |
| `array_inner_type` | string | ArrayProperty: element type. |
| `array_elem_size` | int | With `array_inner_type`, when known: element size. |
| `array_elem_delegate_pad` | int | Array of delegates, when > 0: the per-element pad. |
| `array_struct_type` | string | Array of structs: the struct name. |
| `array_struct_class_addr` | hex string | Array of structs: the UScriptStruct address. |
| `soft_fname_size` / `soft_top_level_asset_path` / `soft_path_offset` | int / bool / int | Array of soft pointers: FName size, whether the path is the UE 5.1+ top-level-asset-path layout, and the path's offset inside one element. |
| `array_inner_addr` | hex string | Full only: the inner property address, for `read_array_elements`'s `inner_addr`. |
| `elements[]` | array | Inline array elements (up to `array_limit`, for readable element types). |
| `elements[].i` | int | Element index. |
| `elements[].v` | string | Element value text. |
| `elements[].h` | string | Full only: element raw bytes, hex. |
| `elements[].en` | string | Enum element: the entry name. |
| `elements[].rv` | int | Raw integer (enum value or FName index), present when non-zero or when `en` is present. |
| `elements[].pa` / `elements[].pc` | hex string / string | Pointer element, non-null: target address and class name. |
| `elements[].pn` | string | Full only, pointer element: target name. |
| `elements[].sf[]` | array | Struct element: its members, each `n` (name), `t` (type), `o` (offset in the element), `s` (size), `v` (value text; full only), and for a non-null object member `pa`, `pn`, `pc`, `pca` (target address, name, class, class address); an enum member has `ea` (its UEnum address). |
| `member_enums[]` | array | Array of structs with enum members whose names could be read: each enum once, `addr` (an `ea`) and `entries[]` (`{v: int, n: string}`). |
| `enum_addr` | hex string | Enum-typed field or array of enums: the UEnum address. |
| `enum_entries[]` | array | With `enum_addr`, when the entries could be read: each `{v: int, n: string}`. |
| `enum_name` / `enum_value` | string / int | Full only, enum-typed field: the current entry name and raw value. |
| `map_count` / `map_key_type` / `map_value_type` / `map_key_size` / `map_value_size` | int / string / string / int / int | MapProperty: entry count, key and value types and sizes. |
| `map_value_offset` | int | MapProperty, when non-zero: offset of the value inside one pair. |
| `map_stride` | int | MapProperty, when known: the slot stride used to read the elements. |
| `map_data_addr` | hex string | MapProperty, non-null: address of the element data. |
| `map_key_struct_addr` / `map_key_struct_type`, `map_value_struct_addr` / `map_value_struct_type` | hex string / string | MapProperty with struct key / value. |
| `map_elements[]` | array | Inline entries (up to `array_limit`): `i` (the sparse-array slot index, not a dense position), `k` (key text), `v` (value text), `vh` (value hex), `kh` (key hex; full only), and for pointer keys/values `kn`/`ka`/`kc`, `vn`/`va`/`vc` (name, address, class). |
| `set_count` / `set_elem_type` / `set_elem_size` | int / string / int | SetProperty: element count, type and size. |
| `set_stride` / `set_data_addr` / `set_elem_struct_addr` / `set_elem_struct_type` | int / hex string / hex string / string | SetProperty, when known / non-null / struct element. |
| `set_elements[]` | array | Inline elements (up to `array_limit`): `i` (sparse slot index), `k` (element text), `kh` (full only), `kn`/`ka`/`kc` for pointer elements. |
| `struct_data_addr` / `struct_class_addr` / `struct_type` | hex string / hex string / string | StructProperty: the struct's address in the object, its UScriptStruct address, its name. Walk it with `walk_instance` `addr` = `struct_data_addr`, `class_addr` = `struct_class_addr`. |
| `str_value` | string | Full only, string property: the decoded text. |

**Lean shape (`lean: true`).** A strict subset of the full shape; no key changes meaning. Removed: at the top level
`name`, `class`, `class_addr`, `outer`, `outer_name`, `outer_class`, `props_size`, `gap_fill_skipped`; per field `hex`,
`value`, `ptr_name`, `bool_mask`, `bool_byte_offset`, `array_inner_addr`, `enum_name`, `enum_value`, `str_value`; in
`elements[]` `h` and `pn`; in `elements[].sf[]` `v`; in `map_elements[]` / `set_elements[]` `kh`. Kept at the top
level: `addr`, `fields`, and the conditional `is_definition`, `stale`, `unreadable`, `no_header`, `enum_names_failed`.

**Errors and notes**
- `"Missing addr"`; `"Invalid addr (not a hex number): <addr>"`; `"Invalid class_addr (not a hex number): <class_addr>"`.
- A freed or invalid object is NOT an error: the reply is `ok` with `stale`, `unreadable` or `no_header` and no fields.
- To read array elements past `array_limit`, page with `read_array_elements` using `array_inner_type`, `array_elem_size` and `array_inner_addr`.

**Example**
```json
{"id": 18, "cmd": "walk_instance", "addr": "0x1F2A3B40000", "array_limit": 64}
```

### `walk_instance_batch`

Runs `walk_instance` for many objects in one round trip. Read-only. Each element of `instances` is exactly what a
single `walk_instance` would return for that item.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `items` | array of object | yes | One object per walk: `addr` (hex string, required), and optionally `class_addr`, `array_limit`, `preview_limit`, `fill_gaps`, `lean`, which override the batch defaults for that item. |
| `array_limit` | int | no (default `64`, clamped `1`..`16384`) | Batch default, as in `walk_instance`. |
| `preview_limit` | int | no (default `2`, clamped `0`..`6`) | Batch default. |
| `fill_gaps` | bool | no (default `false`) | Batch default. |
| `lean` | bool | no (default `false`) | Batch default. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `instances[]` | array of object | One element per item, in the same order: a `walk_instance` payload (top-level keys of that command, without `id`/`ok`). |
| `count` | int | Length of `instances`. |
| `truncated` | bool | Present (`true`) only when the batch stopped early (client gone or DLL shutting down); `instances` then covers only the first items. |

**Errors and notes**
- `"Missing or non-array 'items'"`.
- An item `walk_instance` would refuse gives an empty object `{}` in its slot, and the batch continues: one that is not an object, has a missing / malformed `addr` or a malformed `class_addr`, or holds a value of the wrong type.
- Results are positional: check `count` against the number of items before pairing them.

**Example**
```json
{"id": 19, "cmd": "walk_instance_batch", "lean": true, "items": [{"addr": "0x1F2A3B40000"}, {"addr": "0x1F2A3C80000", "class_addr": "0x7FF6A0012340"}]}
```

### `walk_world`

Lists the actors of the current world's persistent level, each with the actor components it owns. Read-only. It walks the whole object array once, so it can take a while on a large game.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | no | A `UWorld` address to walk instead of the game's world. Not validated: an address that is not a `UWorld` gives an error or meaningless output. |
| `limit` | int | no (default 200) | Most actors returned. Below 1 it is 1. |

When `addr` is absent the DLL reads the global `GWorld` pointer. If that pointer is null it takes the first object whose class is named exactly `World` and whose name does not start with `Default__`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `world_addr` | hex string | The `UWorld` walked. |
| `world_name` | string | Its object name (usually the map name). |
| `level_addr` | hex string | `UWorld::PersistentLevel`. Absent when the level could not be read (see `error`). |
| `level_name` | string | The level's object name. Absent with `level_addr`. |
| `level_offset` | int | Byte offset of the `PersistentLevel` field inside `UWorld`. Absent with `level_addr`. |
| `actors` | array of object | Up to `limit` actors, in object-array index order. Absent when the level could not be read. |
| `actors[].addr` | hex string | Actor address. |
| `actors[].name` | string | Actor object name. |
| `actors[].index` | int | Object-array index. |
| `actors[].class` | string | The actor's own (most derived) class name. |
| `actors[].components` | array of object | Up to 64 components: objects derived from `ActorComponent` that this actor points to and whose Outer is this actor. |
| `actors[].components[].addr` | hex string | Component address. |
| `actors[].components[].name` | string | Component object name. |
| `actors[].components[].class` | string | Component class name. |
| `actor_count` | int | Length of `actors` (the page). |
| `actor_total` | int | Actors in the whole level, or -1 when it is unknown (see `error`). |
| `truncated` | bool | More actors exist than `limit` returned. |
| `error` | string | Present only when something went wrong. Note: these cases still answer `ok: true`. |

**Errors and notes**
- Answered with `ok: false`: `"GWorld not found — no UWorld instance in GObjects"` (no world), `"The lookup of the world was cut short (...)"` (the search for one did not finish), `"Invalid addr (not a hex number): ..."` and `"Cannot read UWorld class"`.
- Answered with `ok: true` plus `error`, and only `world_addr`, `world_name` and `error`: the `UWorld` class has no `PersistentLevel` field (`error` starts with `"PersistentLevel field not found in UWorld class"`), or the field is null (`"PersistentLevel is null (CDO or uninitialized world instance)"`).
- Answered with `ok: true` plus `error` and the full key set, `actor_total` = -1: the walk was cancelled (client disconnected, DLL shutting down) so `actors` is partial; or no live actor is outered to the level.
- The actor list is rebuilt from each actor's Outer, not read from the engine's actor array: it may include actors already destroyed but not yet garbage-collected, and its order is not the engine's order.

**Example**
```json
{"id": 1, "cmd": "walk_world", "limit": 500}
```

### `read_array_elements`

Reads a page of elements of a TArray field: scalar, enum, name and string elements, decoded. Read-only. Use it to read
past the inline `elements` of `walk_instance`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Address of the object (or struct) that holds the array. |
| `field_offset` | int | no (default `0`) | Byte offset of the TArray field from `addr`. |
| `inner_type` | string | yes | Element property type, e.g. `"FloatProperty"`, `"IntProperty"`, `"EnumProperty"`, `"ByteProperty"`, `"NameProperty"`, `"StrProperty"`, `"Utf8StrProperty"`, `"AnsiStrProperty"`, `"FieldPathProperty"`. |
| `elem_size` | int | yes, except for string types | Element size in bytes, `1`..`256`. For string types it is ignored (the stride is fixed at 16). For `FieldPathProperty` it must be at least 24 and may exceed 256. |
| `inner_addr` | hex string | no | The inner property address (`array_inner_addr` from `walk_instance`). Needed to resolve enum names. |
| `offset` | int | no (default `0`) | First element index; negative is treated as `0`. |
| `limit` | int | no (default `64`) | Most elements to return; at most 4096 per call. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `total` | int | Element count of the array. |
| `read` | int | Elements returned. |
| `inner_type` | string | Echo of the request. |
| `elem_size` | int | Echo of the request (not the stride used for string types). |
| `elements[].i` | int | Element index. |
| `elements[].v` | string | Value text (`"???"` when the element could not be read; for an enum, the entry name or the number). |
| `elements[].h` | string | Raw bytes, uppercase hex (`"??"` when unreadable). |
| `elements[].en` | string | Present for an enum element with a known name. |
| `elements[].rv` | int | Raw integer: enum value, or the FName index of a `NameProperty` element. Present when non-zero or when `en` is present. |

**Errors and notes**
- `"missing 'addr'"`; `"missing inner_type or invalid elem_size"` (no `inner_type`, or `elem_size <= 0` for a non-string type); `"elem_size too large (max 256)"`.
- From the reader: `"Invalid element size"`, `"TArray read failed"` (the array header is unreadable), `"FieldPath ElementSize <n> is too small to hold a path"`.
- An empty array, or `offset` past the end, returns `ok` with `read: 0`.
- Object, struct and other non-scalar inner types are not decoded here (their `v` is the raw interpretation); use `walk_instance` on the element instead.

**Example**
```json
{"id": 20, "cmd": "read_array_elements", "addr": "0x1F2A3B40000", "field_offset": 728, "inner_type": "FloatProperty", "elem_size": 4, "offset": 64, "limit": 64}
```

### `walk_datatable_rows`

Reads the rows of a `UDataTable`: finds its RowMap, then returns a page of rows with each row's fields decoded by the table's row struct. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Address of the DataTable object. Its class must be `DataTable` or derive from it (`CompositeDataTable`, `MirrorDataTable`). |
| `offset` | int | no (default 0) | Number of allocated rows to skip (pagination). A negative value acts as 0. |
| `limit` | int | no (default 64, not clamped) | Maximum rows to return. 0 or negative returns no rows. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `row_count` | int | Total rows in the RowMap (allocated entries), independent of `offset` / `limit`. |
| `row_map_offset` | int | Byte offset of the RowMap inside the DataTable object, found by probing. |
| `row_struct_addr` | hex string | The row struct (`UScriptStruct`). |
| `row_struct_name` | string | The row struct's name. |
| `fname_size` | int | FName size in bytes as stored in a RowMap pair (8 or 16). |
| `stride` | int | Byte size of one RowMap element (pair of FName key and row pointer), for building pointer chains. |
| `rows` | array of object | The rows of this page, in RowMap order. |
| `rows[].sparse_index` | int | The row's index in the RowMap's sparse array. |
| `rows[].row_name` | string | The row's FName key; `"(unnamed)"` when it did not resolve. A row whose data pointer is null or unreadable has `" (null)"` appended, `data_addr` `"0x0"` and no fields. |
| `rows[].data_addr` | hex string | Address of the row's data. |
| `rows[].fields` | array of object | One entry per field of the row struct. |
| `rows[].fields[].name` | string | Field name. |
| `rows[].fields[].type` | string | Property type, e.g. `IntProperty`, `FloatProperty`, `ObjectProperty`, `StructProperty`. |
| `rows[].fields[].offset` | int | Byte offset in the row data. |
| `rows[].fields[].size` | int | Field size in bytes. |
| `rows[].fields[].hex` | string | Raw bytes, uppercase hex. Present when the field was read (the field lies inside the bytes read for the row). |
| `rows[].fields[].value` | string | Decoded value as text. Present when it could be decoded. A `TextProperty` reads `"(empty)"` when empty. |
| `rows[].fields[].ptr` | hex string | Present for a non-null `ObjectProperty` / `ClassProperty`: the object pointed to. |
| `rows[].fields[].ptr_name` | string | With `ptr`: that object's name. |
| `rows[].fields[].ptr_class` | string | With `ptr`: its class name. |
| `rows[].fields[].ptr_class_addr` | hex string | With `ptr`, when the class was read: its class address. |
| `rows[].fields[].struct_data_addr` | hex string | Present for a `StructProperty`: address of the nested struct's data. |
| `rows[].fields[].struct_class_addr` | hex string | With `struct_data_addr`: the `UScriptStruct`, `"0x0"` when not read. |
| `rows[].fields[].struct_type` | string | With `struct_data_addr`: the struct type name. |
| `rows[].fields[].enum_name` | string | Present for an `EnumProperty` or an enum-typed `ByteProperty` when the value's name resolved. |
| `rows[].fields[].enum_value` | int | With `enum_name`: the raw value. |
| `rows[].fields[].enum_addr` | hex string | Present when the field's `UEnum` was found. |
| `rows[].fields[].str_value` | string | Present for a non-empty `StrProperty`, `Utf8StrProperty`, `AnsiStrProperty` or `TextProperty`: the decoded text. |
| `rows[].fields[].fixed_count`, `rows[].fields[].fixed_elements[]` | | As in `walk_instance`: a column declared as an array, up to 64 of its values. |
| `enum_names_failed` | bool | Present (`true`) only when the DLL could not locate enum name tables in this game, so enum fields carry no names. |

**Errors and notes**
- `"Missing addr"`; `"null address"` (address 0 or malformed); `"not a DataTable (class=<name>)"`; `"DataTable class has no reflected fields"`; `"RowStruct not found or null"`; `"RowStruct has no fields (name=<name>)"`; `"RowMap not found by probing"`; `"Failed to read TSparseArray at RowMap offset"`.
- Containers inside a row (arrays, maps, sets) are not expanded: they appear with name, type, offset, size and raw bytes only.
- At most 4096 bytes are read per row; a row struct larger than that, or one with an unknown size, is read as 256 bytes, and fields beyond the bytes read have no `hex` / `value`.
- Pagination: request `offset` 0, `limit` N, then `offset` N, ... until `offset` reaches `row_count`.

**Example**
```json
{"id": 8, "cmd": "walk_datatable_rows", "addr": "0x2A4B1C80000", "offset": 0, "limit": 64}
```

### `read_mem`

Reads raw bytes from game memory. Read-only; faults are caught, never crash the game.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Start address. A malformed value is read as address `0` (and fails). |
| `size` | int | no (default `256`) | Bytes to read, `1`..`65536`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `bytes` | string | The bytes as uppercase hex, two characters per byte, no separators, no `0x` (e.g. `"0000C842"`). |

**Errors and notes**
- `"Missing addr"`; `"Invalid size"` (outside 1..65536); `"Read failed"` when any part of the range is unreadable (all or nothing).

**Example**
```json
{"id": 16, "cmd": "read_mem", "addr": "0x1F2A3B402D0", "size": 4}
```

### `write_mem`

Writes raw bytes into game memory. CHANGES THE GAME. Writes only data memory that is writable as it stands: it never
changes page protection and never writes code. Returns the bytes it replaced so the client can undo.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Start address. Parsed strictly: hex digits with an optional `0x`, nothing else. |
| `bytes` | string | yes | Bytes to write as hex, even length, no separators (`"0000803F"`), 1..65536 bytes. |
| `expect` | string | no | The bytes the client last read at `addr`, same length as `bytes`. When given and memory no longer holds them, nothing is written. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `before` | string | The bytes that were at `addr` before the write, uppercase hex. |

**Errors and notes**
- `"Missing addr or bytes"`.
- `"Invalid addr (need hex, optional 0x prefix): <addr>"`.
- `"Invalid bytes (need an even-length hex string, no separators): <bytes>"`.
- `"Invalid write size (max 65536)"`.
- `"Invalid expect (need the same number of hex bytes as bytes)"`.
- Refusals carry an integer `code` beside `error`; nothing was written:
  - `-21`: `"Not written: <addr> is in executable memory (code); only data memory is written"`.
  - `-22`: `"Not written: <addr> is not writable as it stands (a read-only, guard or no-access page); a write never changes page protection"`, or `"... is not committed memory"`, or `"... could not be read"`.
  - `-23`: `"Not written: the memory at <addr> changed since it was read"`; the error also carries `current` (string): the bytes there now.
  - `-25`: the range is inside the DLL's own image (any loaded copy) and the connection is a background client; the message names the reason. Only background connections get this refusal.
- `"Write failed"` when the write itself fails after the checks.
- `expect` is a compare-then-write, not atomic: it catches a change made since the client's read.

**Example**
```json
{"id": 17, "cmd": "write_mem", "addr": "0x1F2A3B402D0", "bytes": "0000C842", "expect": "00002041"}
```

### `watch`

Starts sampling `size` bytes at `addr` every `interval_ms` on a background thread, and sends the samples to this connection as `watch` push events. Read-only: it only reads game memory. The reply comes at once; the samples arrive later, as described below.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | Address to read. It is not validated: a malformed string parses as address 0, the watch is created, and no event ever arrives because the read fails. |
| `size` | int | no (default 4, must be 1-65536) | Bytes read per sample. |
| `interval_ms` | int | no (default 500, floor 50, no upper limit) | Milliseconds between reads. A value below 50 is raised to 50. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `interval_ms` | int | The interval in force, after the floor of 50 was applied. |

**Push event**

Each sample goes out as a line with no `id` and no `ok`:

| Key | Type | Meaning |
|---|---|---|
| `event` | string | Always `"watch"`. |
| `addr` | hex string | The watched address (`"0x"` + uppercase hex). |
| `bytes` | string | The latest read, as uppercase hex, 2 characters per byte (`size` bytes). |
| `timestamp` | int | When that read was made: milliseconds since the Unix epoch (system clock). |
| `samples` | int | How many successful reads this event stands for since the previous event of this watch (at least 1). Only the latest read is sent; the earlier ones are dropped. |

**Errors and notes**
- `"Missing addr"`; `"Invalid size (1-65536)"`; `"too many watches on this connection (at most 32)"`; `"too many watches in this game (at most 64)"` (all connections together); `"the pipe server is stopping"`.
- **Delivery.** The DLL never writes an event on its own. After it handles each command from this connection, it writes one event per watch of this connection that has a new read, and then the command's reply. So a client receives watch events only while it sends commands, at most one per watch per command, and always just before a reply. A client that wants a steady stream must send a cheap command (for example `get_object_count`) at the rate it wants updates, and must accept `event` lines while it waits for a reply (match replies by `id`; treat any line with `event` as a push).
- A read that fails (unmapped or protected page) produces nothing for that interval. A successful read is reported even when the bytes did not change.
- A watch belongs to the connection that created it. Another connection cannot see or stop it. A second `watch` of the same address on the same connection replaces the first (new size and interval). All watches of a connection stop when it disconnects.

**Example**
```json
{"id": 1, "cmd": "watch", "addr": "0x7FF6A0012340", "size": 4, "interval_ms": 200}
```

### `unwatch`

Stops a watch this connection created with `watch`. Read-only with respect to the game.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `addr` | hex string | yes | The address the watch was created with (it is parsed the same way, so `0x` and case do not matter). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `stopped` | bool | `true` when this connection had a watch at that address and it is now stopped; `false` when this connection watched nothing there (not an error). |

**Errors and notes**
- `"Missing addr"`.
- The reply waits until the sampling thread has ended (at most about one interval plus one read). A watch of another connection at the same address is not affected.

**Example**
```json
{"id": 2, "cmd": "unwatch", "addr": "0x7FF6A0012340"}
```

-----

## 5.5 Value scans and group scans

Cheat-Engine-style scans over reflected fields of live objects, as sessions: begin, refine, query, end.

### `begin_value_scan`

Cheat Engine style "First Scan" over reflected (UPROPERTY) fields of every object, optionally also the unreflected bytes of each object. A struct is looked into, and an optional struct while it is set. Opens a server-side session that holds the full candidate set and returns its first page. Read-only (reads game memory); slow: bounded by `deadline_ms`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `data_type` | string | yes | One of: `Int8`, `Int16`, `Int32`, `Int64`, `UInt8`, `UInt16`, `UInt32`, `UInt64`, `Float`, `Double`, `Bool`; `FString`, `FName`, `FText`; `FVector`, `FRotator` (inside structs too: `Transform.Translation`), `FTransform` (finds nothing); `NumericNoByte` (every 2/4/8-byte integer, float and double field, each compared at its own width), `NumericAll` (`NumericNoByte` plus 1-byte integer, byte and enum fields). Case-sensitive. |
| `scan_type` | string | no (default `"Exact"`) | First-scan predicate. Numeric (incl. `Bool` and the Numeric* types): `Exact`, `Bigger`, `Smaller`, `Between`. Vector: `Exact`, `Bigger`, `Smaller`, `Between` (component-wise). String: `Exact`, `Contains`, `StartsWith`, `EndsWith`. Case-sensitive. |
| `value` | string | yes (except see notes) | Target. Integers: decimal or `0x` hex; a fractional value on an integer width is reduced by `rounding_mode`. `Float`/`Double`: decimal. `Bool`: `true`/`false`/`1`/`0`. Vector: three numbers separated by commas and/or spaces, e.g. `"100, 200.5, -3"`. String: the text. Surrounding whitespace is trimmed for scalar types. |
| `value2` | string | for `Between` | Upper bound, same format as `value`. Between is inclusive; reversed bounds are accepted for the Numeric* types. |
| `rounding_mode` | string | no (default `"Round"`) | How a float/double is reduced to the integer the game displays before comparing against a whole-number target: `Round` (half away from zero), `Trunc` (toward zero), `Ceil` (toward +infinity). A fractional target compares exactly. Unknown values fall back to `Round`. |
| `case_sensitive` | bool | no (default false) | String types only. |
| `game_only` | bool | no (default true) | Skip objects whose class is in an engine package. |
| `max_results` | int | no (default 50000, not clamped) | Most candidates kept in the session. |
| `page_size` | int | no (default 1000; negative = 0) | Candidates returned in this reply. |
| `parallel` | bool | no (default true) | `false` walks the object array on one thread (slower, fewer concurrent reads). |
| `batch_read` | bool | no (default true) | `false` reads each field separately instead of one read per object. |
| `deep` | bool | no (default false) | Walk nested containers on every class, not only on classes flagged automatically. |
| `native_c` | bool | no (default false) | Also scan each object's bytes that no reflected property covers. Numeric types only (ignored for string, vector and `Bool`). Noisy. |
| `native_align` | int | no (default 4) | Stride for `native_c`: 1, 2, 4 or 8. Any other value uses 4. |
| `newest_first` | bool | no (default false) | Walk from the highest object index down, so `max_results` keeps the newest objects. |
| `deadline_ms` | int | no (default 15000, clamped 1000-300000) | Wall-clock budget; on expiry the scan stops and keeps what it found. |
| `auto_skip_noise` | bool | no (default false) | Skip pure engine/system classes at the source (gameplay classes such as pawns, actors and components are never skipped). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | The session (unsigned 64-bit). Send it to the other value-scan commands. |
| `data_type` | string | The session's data type, echoed. |
| `total` | int | Candidates in the session. |
| `page_size` | int | The page size used. |
| `candidates` | array of object | The first `min(page_size, total)` candidates in scan order (shape below). |
| `scanned_classes` | int | Classes examined. |
| `scanned_objects` | int | Objects examined. |
| `duration_ms` | int | Scan time. |
| `deadline_hit` | bool | The scan stopped at `deadline_ms`; results are partial. |
| `class_histogram` | array of object | Up to 40 rows `{class_name: string, count: int}` over the whole session, count descending then name ascending. |
| `class_distinct` | int | Distinct owning classes in the session. |

Candidate object (also returned by `refine_value_scan` and `query_candidates`):

| Key | Type | Meaning |
|---|---|---|
| `candidates[].addr` | hex string | Address of the value. |
| `candidates[].instance_addr` | hex string | Owning object. |
| `candidates[].instance_index` | int | Owning object's array index (-1 if unknown). |
| `candidates[].instance_name` | string | Owning object's name. |
| `candidates[].class_name` | string | Owning object's class. |
| `candidates[].defining_class_name` | string | Class that declares the field (`""` for a native hit). |
| `candidates[].field_name` | string | Field name; `Name[i]` for a container element; `<raw@0xNN>` for a native hit. |
| `candidates[].field_type` | string | Property type, e.g. `IntProperty`. |
| `candidates[].field_offset` | int | Field offset in the object (for a container element: the container's offset). |
| `candidates[].bool_field_mask` | int | The bit mask of a packed bool; 0 or 255 for any other value. |
| `candidates[].value` | string | Value at the last scan: integers in decimal, floats with up to 6 significant digits and no exponent, `Bool` as `true`/`false`, vectors as `"X, Y, Z"`, strings as text. |
| `candidates[].is_native_c` | bool | `true` for a `native_c` hit. Absent otherwise. |
| `candidates[].guessed_type` | string | The width a native hit was read at, e.g. `"Int32"`. Present only with `is_native_c`. |

**Errors and notes**
- `"Unknown data_type: <x>"`, `"Unknown scan_type: <x>"`, `"scan_type '<x>' is only valid for refine (no prevValue on first scan)"`, `"scan_type '<x>' is not valid for data_type '<y>'"`.
- `"Invalid 'value' for data_type <y>"` (vector: `... (expected 'X,Y,Z' float triple)`; Numeric*: `... (does not fit any numeric width)`); `"Between requires 'value2' for data_type <y>"` (and variants); `"Between range '<a>'..'<b>' covers no numeric width of <y>"`; `"session_not_found"` if the session vanished before the reply (DLL shutting down).
- A string scan with an empty `value` opens a session with 0 candidates.
- `FTransform` is accepted but no struct maps to it: it always finds 0 candidates. To find a transform's position, scan for `FVector`: a hit inside one is `<Field>.Translation`.
- No `truncated` flag: `total == max_results` means the cap was reached.
- Session lifetime: a session belongs to the pipe connection that began it; on any other connection its id answers `session_not_found`. A connection keeps at most 8 value-scan sessions; a 9th `begin_value_scan` drops its least recently used one. A session idle for 300 s is dropped the next time the same connection runs `begin_value_scan`, `refine_value_scan` or `end_value_scan`. All of a connection's sessions are dropped when it disconnects. Call `end_value_scan` when done.

**Example**
```json
{"id": 7, "cmd": "begin_value_scan", "data_type": "NumericNoByte", "scan_type": "Exact", "value": "100", "page_size": 200}
```

### `refine_value_scan`

Cheat Engine style "Next Scan": re-reads every candidate of a session, keeps those that satisfy the new predicate, and stores the value just read as the baseline for the next refine. Read-only (reads game memory); time grows with the candidate count.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | From `begin_value_scan`. A JSON number, non-zero. |
| `scan_type` | string | yes | Any first-scan type, or a previous-value type: `Changed`, `Unchanged`, `Increased`, `Decreased`. Must be valid for the session's data type: strings accept `Exact`, `Contains`, `StartsWith`, `EndsWith`, `Changed`, `Unchanged`; vectors accept everything but the three substring types; numeric types accept everything but the substring types. |
| `value` | string | for targeted types | New target, format as in `begin_value_scan`. Ignored for previous-value types. |
| `value2` | string | for `Between` | Upper bound. |
| `rounding_mode` | string | no (default `"Round"`) | As in `begin_value_scan`. Also applies to the previous-value comparisons of floats. |
| `case_sensitive` | bool | no (default false) | String types only. |
| `page_size` | int | no (default 1000; negative = 0) | Candidates returned in this reply. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `data_type` | string | The session's data type. |
| `scan_type` | string | Echoed. |
| `total` | int | Surviving candidates. |
| `page_size` | int | The page size used. |
| `candidates` | array of object | First `min(page_size, total)` survivors in scan order; same shape as in `begin_value_scan`. |
| `duration_ms` | int | Refine time. |
| `class_histogram` | array of object | Top 40 `{class_name, count}` over the survivors. |
| `class_distinct` | int | Distinct owning classes among the survivors. |

**Errors and notes**
- `"Missing or zero session_id"`, `"Unknown scan_type: <x>"`, `"session_not_found"`, `"scan_type '<x>' is not valid for session's data_type"`, `"Invalid 'value' or 'value2' for session's data_type"`. None of these change the session.
- A candidate whose address became unreadable is dropped. A refine resets the cached view used by `query_candidates`.

**Example**
```json
{"id": 8, "cmd": "refine_value_scan", "session_id": 3, "scan_type": "Decreased"}
```

### `query_candidates`

Returns one page of a value-scan session after filtering and sorting the whole set on the server. Reads no game memory: values are those of the last scan or refine. The filtered, sorted order is cached, so paging with unchanged view parameters is cheap.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |
| `offset` | int | no (default 0; negative = 0) | First row of the window. |
| `limit` | int | no (default 1000; negative = 0, no upper clamp) | Rows in the window. Keep `offset + limit` below 2^31. |
| `filter` | string | no (default `""`) | One case-insensitive substring, matched against class name, defining class, field name, field type, instance name, rendered value, the origin label (`"Reflected"`, `"Native-C"`, `"Native-C (<type>)"`), field offset as lowercase `0x` hex, and address as lowercase `0x` hex. Spaces are part of the substring. `""` keeps all. |
| `sort_key` | string | no (default `""` = scan order) | `""` or `"scan"` (scan order), `"addr"` or `"address"`, `"value"`, `"class"`, `"field"`, `"instance"`, `"type"`, `"offset"`, `"index"` (object-array index). Sorts are stable. |
| `sort_desc` | bool | no (default false) | Descending. |
| `exclude_classes` | array of string | no | Owning class names to hide (exact, case-sensitive). Does not remove them from the session. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `data_type` | string | The session's data type. |
| `total` | int | Candidates in the session. |
| `filtered_total` | int | Candidates after `filter` and `exclude_classes`. |
| `offset` | int | The offset used (after clamping to 0). |
| `count` | int | Rows returned. |
| `candidates` | array of object | The window; same shape as in `begin_value_scan`. |

**Errors and notes**
- `"Missing or zero session_id"`, `"Unknown sort_key: <x>"`, `"session_not_found"`.
- Querying keeps the session alive (counts as use for the 300 s idle rule).

**Example**
```json
{"id": 10, "cmd": "query_candidates", "session_id": 3, "offset": 0, "limit": 100, "filter": "health", "sort_key": "value", "sort_desc": true}
```

### `end_value_scan`

Drops a value-scan session and frees its memory. Idempotent.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `ended` | bool | `true` if this call dropped it; `false` if it was already gone (expired, evicted) or belongs to another connection. |

**Errors and notes**
- `"Missing or zero session_id"`. A missing session is not an error.

**Example**
```json
{"id": 9, "cmd": "end_value_scan", "session_id": 3}
```

### `begin_group_scan`

Group scan: finds objects that hold ALL of 2 to 4 numeric values at the same time, each at a distinct field, in any order. Opens a server-side group session and returns its first page of object-level candidates. Read-only (reads game memory); single-threaded and bounded by `deadline_ms`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `values` | array of object | yes | 2 to 4 slots (element shape below). |
| `game_only` | bool | no (default true) | Skip objects whose class is in an engine package. |
| `max_results` | int | no (default 50000, not clamped) | Most candidates kept. |
| `page_size` | int | no (default 1000; negative = 0) | Candidates returned in this reply. |
| `deep` | bool | no (default false) | Also treat each numeric container, and each element of a struct array or map, as its own block and match within it. A deep slot's `field_name` is the indexed path and its `addr` the element's address. |
| `cross_object` | bool | no (default false) | Fold the numeric fields of the sub-objects an actor owns (its components, and the attribute sets of an ability-system component) into the actor's block. |
| `native_c` | bool | no (default false) | Also fold each object's unreflected bytes into its block (at most 64 matching raw fields per object). Noisy. |
| `newest_first` | bool | no (default false) | Walk from the highest object index down. |
| `deadline_ms` | int | no (default 15000, clamped 1000-300000) | Wall-clock budget. |
| `auto_skip_noise` | bool | no (default false) | As in `begin_value_scan`. |
| `per_slot_cap` | int | no (default 256, clamped 8-4096) | Most matching fields kept per slot per candidate. |

`values[]` element:

| Key | Type | Required | Meaning |
|---|---|---|---|
| `values[].value` | string | yes | Target (format as for `NumericNoByte` in `begin_value_scan`). |
| `values[].data_type` | string | no (default `"NumericNoByte"`) | `"NumericNoByte"` or `"NumericAll"` only. |
| `values[].scan_type` | string | no (default `"Exact"`) | `Exact`, `Bigger`, `Smaller`, `Between`. |
| `values[].value2` | string | for `Between` | Inclusive upper bound. |
| `values[].rounding_mode` | string | no (default `"Round"`) | `Round`, `Trunc`, `Ceil`, per slot. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | The group session (unsigned 64-bit). |
| `total` | int | Candidates in the session. |
| `page_size` | int | The page size used. |
| `slot_count` | int | Number of slots. |
| `candidates` | array of object | First `min(page_size, total)` candidates in scan order (shape below). |
| `scanned_classes` | int | Classes examined. |
| `scanned_objects` | int | Objects examined. |
| `duration_ms` | int | Scan time. |
| `deadline_hit` | bool | Stopped at `deadline_ms`; fewer objects were examined. |
| `per_slot_cap_hit` | bool | Some candidate matched more fields in a slot than `per_slot_cap`; the extras were dropped (a later refine can only re-read what was kept). |
| `per_slot_cap` | int | The cap actually applied, after clamping. |
| `candidates_dropped` | int | Matching objects let go at the first scan to save the game's memory; `total` is without them. |
| `class_histogram` | array of object | Top 40 `{class_name, count}` over the whole session, by candidate class. |
| `class_distinct` | int | Distinct candidate classes. |

Group candidate object (also returned by `refine_group_scan` and `query_group_candidates`):

| Key | Type | Meaning |
|---|---|---|
| `candidates[].instance_addr` | hex string | The candidate object. |
| `candidates[].instance_index` | int | Its object-array index. |
| `candidates[].instance_name` | string | Its name. |
| `candidates[].class_name` | string | Its class (from the first non-empty slot's field). |
| `candidates[].defining_class_name` | string | Defining class of that field. |
| `candidates[].slots` | array of object | One entry per slot, in slot order. Each shows ONE field ("witness"); no two slots show the same field. |
| `candidates[].slots[].slot_index` | int | 0-based slot number. |
| `candidates[].slots[].value` | string | The slot's target as last sent (may be `""` after a previous-value refine). |
| `candidates[].slots[].scan_type` | string | The slot's current predicate. |
| `candidates[].slots[].value2` | string | Upper bound. Present only when `scan_type` is `Between`. |
| `candidates[].slots[].field_name` | string | Witness field name (a path for nested, deep or cross-object fields). |
| `candidates[].slots[].field_offset` | int | Offset of the witness from the object holding it (0 for a deep element). |
| `candidates[].slots[].field_type` | string | Property type. |
| `candidates[].slots[].bool_field_mask` | int | As in value scans: a packed bool's bit mask, else 0 or 255. |
| `candidates[].slots[].addr` | hex string | Absolute address of the witness value. |
| `candidates[].slots[].owner_addr` | hex string | Object that directly holds the field: the candidate, or an owned sub-object for a cross-object field. |
| `candidates[].slots[].owner_class` | string | That object's class. |
| `candidates[].slots[].leaf_value` | string | Witness value at the last scan (rendered as in value scans). |
| `candidates[].slots[].is_native_c` | bool | `true` for a raw (unreflected) field. Absent otherwise. |
| `candidates[].slots[].guessed_type` | string | Width a raw field was read at. Present only with `is_native_c`. |
| `candidates[].slots[].matched_offsets` | array of int | Offsets of every field this slot still matches. |
| `candidates[].slots[].locked` | bool | Exactly one field remains for this slot. |
| `candidates[].slots[].match_count` | int | Number of fields this slot kept. Use `query_group_slot_leaves` to name them. |

**Errors and notes**
- `"begin_group_scan requires a 'values' array"`, `"group scan requires 2..4 values"`, `"Unknown data_type in values: <x>"`, `"group slot data_type must be NumericNoByte or NumericAll: <x>"`, `"Unknown scan_type in values: <x>"`, `"group first-scan scan_type must be Exact / Bigger / Smaller / Between: <x>"`, `"Invalid group value '<v>' (fits no numeric width)"`, `"Invalid group Between upper value '<v>' (fits no numeric width)"`, `"Group Between range '<a>'..'<b>' covers no numeric width"`, `"session_not_found"`.
- A session keeps at most 4,000,000 kept fields in total; candidates past that budget are dropped at begin without a flag.
- Session lifetime: as for value scans (owned by the connection, at most 8 group sessions per connection with least-recently-used eviction, 300 s idle expiry checked on the same connection's begin/refine/end, dropped on disconnect). Group and value sessions are counted separately. Call `end_group_scan` when done.

**Example**
```json
{"id": 11, "cmd": "begin_group_scan", "values": [{"value": "24"}, {"value": "10", "scan_type": "Bigger"}, {"value": "1", "scan_type": "Between", "value2": "100"}]}
```

### `refine_group_scan`

"Next Scan" for a group session: gives every slot a new predicate, re-reads each kept field, and keeps the candidates where every slot still matches at a distinct field. Read-only (reads game memory).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |
| `values` | array of object | yes | Exactly as many elements as the first scan had slots, same order. |
| `values[].scan_type` | string | no (default `"Exact"`) | `Exact`, `Bigger`, `Smaller`, `Between`, `Changed`, `Unchanged`, `Increased`, `Decreased`. Previous-value types compare each field with its value from the previous round. |
| `values[].value` | string | for targeted types | New target. For previous-value types it is only echoed back. |
| `values[].value2` | string | for `Between` | Upper bound. |
| `values[].rounding_mode` | string | no (default `"Round"`) | Per slot. |
| `page_size` | int | no (default 1000; negative = 0) | Candidates returned in this reply. |

A slot's `data_type` is fixed by the first scan; one sent here is ignored.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `total` | int | Surviving candidates. |
| `page_size` | int | The page size used. |
| `candidates` | array of object | First `min(page_size, total)` survivors; shape as in `begin_group_scan`. |
| `duration_ms` | int | Refine time. |
| `per_slot_cap_hit` | bool | Carried from `begin_group_scan`. |
| `per_slot_cap` | int | Carried from `begin_group_scan`. |
| `candidates_dropped` | int | Matching objects let go at the first scan to save the game's memory; `total` is without them. |
| `class_histogram` | array of object | Top 40 `{class_name, count}` over the survivors. |
| `class_distinct` | int | Distinct candidate classes among the survivors. |

**Errors and notes**
- `"Missing or zero session_id"`, `"refine_group_scan requires a 'values' array"`, `"session_not_found"`, `"refine value count must match the first scan"`, `"group refine scan_type must be Exact / Bigger / Smaller / Between / Changed / Unchanged / Increased / Decreased: <x>"`, `"Invalid refine value (fits no numeric width)"`.
- On the last two errors no candidate is pruned, but the slots before the failing one already hold their new predicate; send a corrected full refine.

**Example**
```json
{"id": 12, "cmd": "refine_group_scan", "session_id": 4, "values": [{"value": "24"}, {"scan_type": "Increased"}, {"scan_type": "Unchanged"}]}
```

### `query_group_candidates`

Returns one page of a group session after server-side filtering and sorting. Reads no game memory.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |
| `offset` | int | no (default 0; negative = 0) | First row. |
| `limit` | int | no (default 1000; negative = 0, no upper clamp) | Rows in the window. Keep `offset + limit` below 2^31. |
| `filter` | string | no (default `""`) | Whitespace-separated terms, ANDed; each term is a case-insensitive substring that must match something on the candidate: the instance name, or for any kept field of any slot its class name, defining class, field name, or value. When set, each slot's witness prefers a field that matches a term, so naming two fields puts one in each slot. |
| `sort_key` | string | no (default scan order) | Same strings as `query_candidates`. Effective keys: `"class"`, `"instance"`, `"index"`, `"offset"` (slot 0 witness), `"value"` (slot 0 witness). Any other accepted key keeps scan order. |
| `sort_desc` | bool | no (default false) | Descending. |
| `exclude_classes` | array of string | no | Candidate class names to hide (exact, case-sensitive). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `total` | int | Candidates in the session. |
| `filtered_total` | int | Candidates after `filter` and `exclude_classes`. |
| `offset` | int | Offset used. |
| `count` | int | Rows returned. |
| `candidates` | array of object | The window; shape as in `begin_group_scan`. |
| `per_slot_cap_hit` | bool | Carried from `begin_group_scan`. |
| `per_slot_cap` | int | Carried from `begin_group_scan`. |
| `candidates_dropped` | int | Matching objects let go at the first scan to save the game's memory; `total` is without them. |

**Errors and notes**
- `"Missing or zero session_id"`, `"Unknown sort_key: <x>"`, `"session_not_found"`.

**Example**
```json
{"id": 14, "cmd": "query_group_candidates", "session_id": 4, "offset": 0, "limit": 100, "filter": "tickcount frozenint", "sort_key": "class"}
```

### `query_group_slot_leaves`

Lists by name every field one slot of one group candidate kept (a row shows only one). The object's own declared fields come first, inherited and nested ones after. Reads no game memory and does not disturb the cached view.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |
| `instance_addr` | hex string | yes | The candidate's `instance_addr`. Non-zero. |
| `slot_index` | int | yes | 0-based slot. |
| `leaf_addr` | hex string | no | The `addr` of the slot's displayed witness. Send it: with `deep`, one object owns several candidates (one per container block), and this picks the right one. Without it the first candidate with that `instance_addr` is used. |
| `offset` | int | no (default 0; negative = 0) | First leaf. |
| `limit` | int | no (default 4096, clamped 0-4096) | Leaves returned. 4096 is the maximum `per_slot_cap`, so one call always returns a whole slot. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `instance_addr` | hex string | Echoed. |
| `slot_index` | int | Echoed. |
| `total` | int | Fields this slot kept. |
| `offset` | int | Offset used. |
| `count` | int | Leaves returned. |
| `leaves` | array of object | Each has the same keys as a group slot's witness: `field_name`, `field_offset`, `field_type`, `bool_field_mask`, `addr`, `owner_addr`, `owner_class`, `leaf_value`, and `is_native_c` / `guessed_type` for a raw field. |

**Errors and notes**
- `"Missing or zero session_id"`, `"Missing or malformed instance_addr"`, `"Missing or negative slot_index"`, `"session_not_found"`, `"candidate_not_found"`, `"slot_index out of range"`.
- `"stale_leaf_addr"`: `leaf_addr` matches no kept field and several candidates share `instance_addr` (a refine dropped that field). Re-query the row and retry. With a single candidate at that address the stale hint is ignored.

**Example**
```json
{"id": 15, "cmd": "query_group_slot_leaves", "session_id": 4, "instance_addr": "0x112FBCB4600", "slot_index": 1, "leaf_addr": "0x112FBCB4B04"}
```

### `end_group_scan`

Drops a group-scan session. Idempotent.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `session_id` | int | yes | Non-zero. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `session_id` | int | Echoed. |
| `ended` | bool | `true` if this call dropped it; `false` if it was already gone or belongs to another connection. |

**Errors and notes**
- `"Missing or zero session_id"`.

**Example**
```json
{"id": 13, "cmd": "end_group_scan", "session_id": 4}
```

-----

## 5.6 Calling game functions

Run a UFunction on the game thread through ProcessEvent.

### `invoke_function`

Calls a `UFunction` on a game object through the engine's `ProcessEvent`, with a parameter buffer the client supplies, and returns the buffer after the call (return value and out-parameters). **This CHANGES the game**: it runs game code with whatever effect that function has. By default the call is queued to the game thread and the reply waits for it (up to the invoke timeout, 5000 ms by default; see `set_invoke_timeout`, and `invoke_timeout_ms` in `get_pointers`).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `func_name` | string | yes | Function name, looked up on the object's class, its superclasses, then the interfaces they implement. An exact-case match wins (most-derived class first); when none matches exactly, a case-insensitive match is used. |
| `instance_addr` | hex string | one of `instance_addr` / `class_name` | The object to call the function on. Wins when both are sent. |
| `class_name` | string | one of `instance_addr` / `class_name` | Pick the object by class name instead (see Instance selection). |
| `class_path` | string | no | Sent with `class_name`: the class's full path as `list_all_functions` gives it in `class_path`. Two loaded classes can share a short name; with the path the object is of the class at that path or a subclass, and no partial name is tried. Not read when `instance_addr` is sent. No class there: `"No class is loaded at <path> -- nothing was invoked. Load the list again."` |
| `params_hex` | string | no | Bytes copied to the start of the parameter buffer, as hex (even length, no spaces, no `0x`). Bytes beyond the buffer size are ignored. Leave the rest of the buffer to its default: zero. |
| `parms_size` | int | no (default 0) | The parameter buffer size the client wants. The DLL reads the function's real parameter size itself and uses the LARGER of the two, so omitting it is safe. |
| `str_params` | array of object | no | String INPUT parameters the DLL builds in the game's memory (see String parameters). |
| `str_params[].off` | int | yes, per element | Byte offset of the 16-byte string struct in the parameter buffer. An element whose struct does not fit in the buffer (or with no `off`) is skipped silently. |
| `str_params[].wide` | bool | no (default `true`) | `true`: UTF-16 `FString` (`StrProperty`). `false`: narrow bytes as sent (UTF-8; for `Utf8StrProperty` / `AnsiStrProperty`). |
| `str_params[].text` | string | no (default `""`) | The text. |
| `expect_class_addr` | hex string | no | The class the client expects at `instance_addr`. When the object's class pointer reads another value, nothing is invoked. Use the `instance_class_addr` of an earlier reply, or the class address from the walk the client's function list came from. Absent or `"0x0"`: no check. Compared by equality, not derivation. |
| `direct_call` | bool | no (default `false`) | `true`: call `ProcessEvent` directly on the pipe thread, not on the game thread. Only for functions that are safe off the game thread (static native helpers such as `KismetMathLibrary` ones); it works on menus and loading screens where the game thread may not dispatch. The DLL does not check that claim. |
| `if_free` | bool | no (default `false`) | Refuse instead of queueing when another client's invoke is still queued or running, or when the game-thread hook is not active. |
| `grant` | bool | no (default `false`) | Only for a client whose requests are marked `background`; ignored otherwise. The call is made under a per-function grant and gets extra checks (see Background clients). |
| `expect_func_full` | string | with `grant` | The full name of the one function the grant allows, as `walk_functions` reports it in `full` (for example `//Script/Engine/Actor.SetActorHiddenInGame`). |

**Instance selection.** With `instance_addr`, that object is used (`instance_pick` is `"address"`). With `class_name`, the DLL walks the object pool: the first live object of that class or a subclass (a destroyed object that garbage collection has not removed yet is never picked); an object owned by a Debug Camera controller only when no other is live; else the class's own class-default object (the right target for a static function of a function library such as `KismetSystemLibrary`); and when no class has that exact name, an object whose class name contains it (live first, else any). Check `instance_pick`, `instance_name` and `instance_template` in the reply to see what was used.

**Parameter buffer.** The buffer is zero-filled, sized as described for `parms_size`, then `params_hex` is copied to its start. Lay parameters out at the offsets `walk_function_props` (or the function's property walk) reports. Pointer-type slots are adjusted before the call: in a `WeakObjectProperty` / `SoftObjectProperty` / `SoftClassProperty` input slot, write the plain address of a live object and the DLL converts it to the engine's weak or soft pointer value; in an `InterfaceProperty` slot, write the object address and the DLL fills in the interface pointer. A slot it cannot convert refuses the call. Then `str_params` are written.

**String parameters.** An `FString` parameter is a 16-byte struct `{ Data pointer (8), Num int32, Max int32 }` inside the buffer, and `Data` must be a game-process address. For each `str_params` element the DLL allocates the text (with a terminating NUL) in the game process and writes that struct at `off`, with `Num` = `Max` = characters including the NUL. Send only INPUT strings this way; leave the 16 bytes zero in `params_hex`. An OUT or return string must stay a zeroed struct; its text comes back in `str_results`.

**Response** (`ok: true`; the call ran, or was queued and timed out)

| Key | Type | Meaning |
|---|---|---|
| `result` | int | 0 = success; negative = see Result codes. |
| `message` | string | Present only when `result` is 0: `"ProcessEvent OK"`. |
| `error` | string | Present only when `result` is not 0: `"ProcessEvent error code <n> (<reason>)"`. Note that this reply still has `ok: true`. |
| `instance_addr` | hex string | The object the call used. |
| `instance_class_addr` | hex string | The class pointer read at that object; send it back as `expect_class_addr` on later calls on the same object. |
| `instance_pick` | string | How the object was chosen: `"address"`, `"live"`, `"debug_camera_owned"`, `"class_default"`, `"partial_name"`, `"partial_name_default"`. |
| `instance_name` | string | The object's name, read before the call. |
| `instance_class_name` | string | Its class name. |
| `instance_template` | string | `""` for a world object, `"class_default"` for a class-default object, `"template"` for an archetype (a default subobject or a Blueprint component template). |
| `template_owner_name` | string | Present only with `"template"`: the class-default object above it, or its outer. |
| `nonstatic_on_template` | bool | Warning: the function is not static (by the flags the DLL read) and the object is a class default or a template, where it may do nothing or fault. Not a refusal (except under a grant). |
| `func_addr` | hex string | The `UFunction` called. |
| `func_full` | string | Its full name (`//Script/<Package>/<Class>.<Function>` form); `""` when its flags could not be read. |
| `parms_size` | int | The buffer size actually used. |
| `result_hex` | string | Present when `parms_size` > 0: the whole buffer after the call, uppercase hex. Return value and out-parameters are at their offsets. After `result` -5 it is the buffer as sent (the call has not run yet). |
| `str_results` | array of object | Present only when `result` is 0 and the function has a return or out parameter of a string type (`StrProperty`, `Utf8StrProperty`, `AnsiStrProperty`): its text, because `result_hex` holds only a pointer into the game's heap. Never includes a slot sent in `str_params`. |
| `str_results[].off` | int | The parameter's offset in the buffer. |
| `str_results[].name` | string | The parameter name (`ReturnValue` for the return value). |
| `str_results[].text` | string | The text, UTF-8. |
| `str_results[].read` | bool | `false` when the string's data pointer did not read; `text` is then empty. |

**Result codes** (in `result`, on an `ok: true` reply)
- `0`: the call ran and returned.
- `-1`: invalid arguments. `-2`: the object's vtable did not read. `-3`: the `ProcessEvent` offset is not known (or is distrusted). `-4`: an exception was raised inside the call (it entered game code and faulted; the game state may be partly changed).
- `-5`: game-thread dispatch timeout. **The call is still queued and WILL run when the game thread next dispatches** (for example when the game is unpaused or the loading screen ends), unless the DLL shuts down first. Do NOT resend the same call automatically: it would run twice. Tell the user the game thread is not responding, wait, then check the effect (read the state the function changes) before deciding to call again. String buffers sent in `str_params` stay allocated (leaked on purpose) so the late call stays safe.
- `-7`: the game-thread hook went down; the call was never dispatched. Retry once the hook is active again.
- `-8`: refused off the game thread for a repeating internal worker; not expected for a pipe call.
- When the game-thread hook is not active (it installs on the first queued invoke), a call without `if_free` falls back to a direct call on the pipe thread; the reply looks the same.

**Errors and notes** (`ok: false`; nothing was invoked)
- `"func_name is required"`; `"Either instance_addr or class_name is required"`; `"Invalid instance_addr"` (malformed or 0).
- `"No instance found for class: <class_name>"`; `"Instance lookup for class <class_name> was cut short (the command was cancelled, or the DLL is shutting down) -- nothing was invoked"` (not the same as "no instance": retry).
- `"Failed to read class from instance <addr>"`.
- `"Invalid expect_class_addr"`; `"Not invoked: the object at <addr> is no longer the <class> this was opened on (its class pointer has changed). Look it up again before firing; in the Live Walker, Refresh."` (the object was freed and the memory reused; look the object up again).
- `"Function not found: <func_name> on <object> (class <class>)"` (the ` on ...` and ` (class ...)` parts appear when the names are known).
- `"Invalid params hex (need an even-length hex string): <params_hex>"`.
- `"Not invoked: <reason>"` with no `code`: an object-pointer parameter could not be converted (for example the object does not implement the interface, or the engine's soft-reference conversion failed).
- `code` -20 with `hold` `"invoke_queue"` and `holder`: `"Not invoked: another client's invoke is still queued or running"`. Only with `if_free`. `holder` is `{ "kind": "client" | "ce" | "none", "pid": int (a client's process id, when known), "background": bool (a client only), "you": bool }`.
- `code` -27: `"Not invoked: the game-thread hook is not active, and an if_free invoke runs only on the game thread"`. Only with `if_free`.
- `code` -26: `"Not invoked: dropped from the queue before it ran -- its client left"`.
- With `if_free`, an invoke of `ToggleDebugCamera` / `EnableDebugCamera` / `DisableDebugCamera` (any case) by a non-background client can also get the hold refusal of `set_debug_camera` (`ok: true`, `code` -20, `hold` `"debug_camera"`, `holder`, and none of the reply keys above). Such an invoke that turns the camera on makes the caller its holder.
- **Background clients** (a connection whose requests carry `background: true`) get `code` -24, `"Not invoked: <func_name> <reason>"`, when: `direct_call` is `true`; the function's flags cannot be read; it is a network RPC; it is latent (takes a `LatentActionInfo`); it is an async action's `Activate`; or its name is on the deny list (case-insensitive): debug-camera toggles (use `write_debug_camera`), console-command runners (`SendToConsole`, `ServerExec`, `ConsoleCommand`, `ExecuteConsoleCommand`, `CheatScript`, `SetBind`), quitting, level travel, restart and reset, streaming-level load and unload, actor or component destruction (`K2_DestroyActor`, `SetLifeSpan`, ...), save-slot writes and deletes, `RemovePlayer`, property-by-name setters (`Set*PropertyByName` and others), timers by name (`K2_SetTimer*`), `RemoteEvent`, `ExecuteUbergraph*`, `LaunchURL`, achievement / leaderboard writes and in-app purchases.
- **Under a grant** (background client, `grant: true`): `code` -28, `"Not invoked under the grant: <func_name> <reason>"`, plus `func_full` (the function actually resolved), when: the resolved function's full name is not exactly `expect_func_full` (or it is empty); it is a Blueprint event graph; its parameters cannot be read whole; a parameter is a delegate, a property path, a `UFunction`, or a name / string / struct whose parameter name contains `func`, `event`, `property`, `command`, `delegate` or `callback`; or the function is not static and the object is a class default or a template.
- Precedence (the first failing check answers): the `debug_camera` hold refusal; `func_name`; the instance (`instance_addr` / `class_name`); reading its class; `expect_class_addr`; finding the function; the background-client checks (-24), then the grant checks (-28); `params_hex`; the `if_free` invoke-queue check (-20); object-pointer conversion; then the call itself, which can still answer -20 (`if_free`), -27 or -26.

**Example**
```json
{"id": 9, "cmd": "invoke_function", "class_name": "KismetMathLibrary", "func_name": "Add_IntInt", "params_hex": "0200000003000000"}
```

-----

## 5.7 Live ProcessEvent profiler

Record which UFunctions the game actually calls, with an optional call trace and parameter snapshots.

### `pe_profile_start`

Starts the live ProcessEvent profiler: from now on the DLL counts every UFunction the game dispatches through
`ProcessEvent`, so a client can find which functions an in-game action fires. It CHANGES the game process: it
installs the ProcessEvent hook if it is not installed yet, and with `trace` it allocates a ring buffer (32-512 MB)
inside the game process and records every call into it. It clears the previous recording's table and frees the
previous trace (unless the Start is refused before that point, see below). Runs on the pipe thread; the game
thread pays only the hook's per-call cost.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `trace` | object | no | Ask for a call trace too. Absent (or not an object): a table-only recording, and any earlier trace buffer is freed. |
| `trace.bytes` | int | yes, with `trace` | Ring size in bytes: a power of two from 33554432 (32 MB) to 536870912 (512 MB). One record is 40 bytes. |
| `trace.ticked_names` | array of object | no | Functions to tick, by NAME. When given, only the calls of these functions and the calls they make (per thread) are traced. Each item: `class` (string), `func` (string), `keys` (array of `[fnIdx, fnNum, clsIdx, clsNum]` int arrays, taken from `pe_profile_get`'s `fname_key`). A key is used only when it still renders to exactly `class`/`func` in this process. |
| `trace.ticked` | array of hex string | no | Ticks by UFunction ADDRESS (older form). Ignored when `ticked_names` is given. Each address is checked against the previous recording's table; one whose function was unloaded or replaced since is dropped. |
| `trace.exclude_per_frame` | bool | no (default false) | Do not trace the functions the PREVIOUS recording found firing every frame (read before this Start clears that table). |
| `trace.snapshots` | object | no | Copy chosen functions' parameter blocks and/or native stacks into a second buffer. |
| `trace.snapshots.bytes` | int | yes, with `snapshots` | Snapshot buffer size: a power of two from 8388608 (8 MB) to 134217728 (128 MB). |
| `trace.snapshots.funcs` | array of object | no | Functions whose parameter block is copied on each call (one ring each). Items as in `ticked_names`, plus `parms_size` (int, the function's parameter-block size, used to size its ring: rounded up to 8, at most 2048; 0 means unknown and gives 256). |
| `trace.snapshots.per_ring_per_s` | int | no (default 1000, clamped 1-16777215) | Most parameter snapshots per second per function. A non-integer takes the default. |
| `trace.snapshots.total_per_s` | int | no (default 10000, clamped 1-16777215) | Most parameter snapshots per second in all. |
| `trace.snapshots.stacks` | object | no | Capture the native call stack at entry of chosen functions (one stack ring each). |
| `trace.snapshots.stacks.funcs` | array of object | no | Items as in `ticked_names`. A function may be in both `funcs` lists. |
| `trace.snapshots.stacks.depth` | int | no (default 16, clamped 1-62) | Frames kept per capture. |
| `trace.snapshots.stacks.per_ring_per_s` | int | no (default 25, clamped 1-16777215) | Most stack captures per second per function. |
| `trace.snapshots.stacks.total_per_s` | int | no (default 50, clamped 1-16777215) | Most stack captures per second in all. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `recording` | bool | Always true. |
| `hook_active` | bool | False when the ProcessEvent hook could not be installed: the command still succeeds, but every count stays 0. |
| `hook_detail` | string | Present only when `hook_active` is false: human-readable cause and remedy (ProcessEvent located but the hook could not be installed; not resolved yet, run a scan first; or detection failed on this game, restart the game). |
| `trace` | object | Present only when `trace` was asked for: the trace object (below) after the ring was allocated. |
| `trace.ticked_dropped` | int | Present when some `ticked` addresses were dropped as unloaded/replaced. |
| `trace.names` | object | Present when `ticked_names` or `snapshots` was given: `ticks` (int, ticks still named), `chosen` (int, parameter choices still named), `refused` (array of `{class, func, why}`; `why` is `"no key names it in this process"`), and `stacks` (int, stack choices still named; present only when stacks were asked for). |

The trace object (also returned by `pe_profile_stop`, `pe_trace_get`, `pe_snap_layouts`, `pe_snap_get`):

| Key | Type | Meaning |
|---|---|---|
| `allocated` | bool | A trace ring exists in the game process. |
| `tracing` | bool | The hook is writing to it now. |
| `quiesced` | bool | False when a hook never left its write within Stop's wait; such a ring is never read. |
| `gen` | int | Recording generation, one per traced Start. Check it on every page. |
| `bytes` | int | Ring size in bytes. |
| `capacity` | int | Ring size in records. |
| `written` | int | Records ever written. The ring keeps sequence numbers `[first_valid, written)`. |
| `first_valid` | int | Oldest sequence number still in the ring. |
| `qpc_freq` | int | QueryPerformanceCounter ticks per second (to turn `ticks` into time). |
| `record_size` | int | 40. |
| `ticked` | int | Ticked addresses in force. |
| `excluded` | int | Functions excluded by `exclude_per_frame`. |
| `scoped` | bool | The trace records only inside ticked calls (and the chosen calls alone). |
| `ticked_names` | int | Ticks by name in force. |
| `snap_only` | bool | Chosen functions and no ticks: only the chosen calls are recorded. |
| `snap` | object | Present only when a snapshot buffer exists: `allocated` (true), `bytes`, `slots_per_ring` (calls each ring keeps), `rings` (parameter rings only), `per_ring_per_s`, `total_per_s`, `skipped_budget` (calls recorded without parameters because of the budget), `dropped_budget` (lone or excluded chosen calls the budget left with nothing: not recorded at all). |
| `stack` | object | Present only when stacks were chosen: `rings`, `depth`, `per_ring_per_s`, `total_per_s`, `captures`, `skipped_budget`, `dropped_budget`, `spent_ticks` (total capture cost in QPC ticks), `max_ticks` (dearest capture). Mean capture time = `spent_ticks / captures / qpc_freq` s. |

**Errors and notes**
- `"trace.bytes must be a power of two from 32 MB to 512 MB"`; `"trace.snapshots.bytes must be a power of two from 8 MB to 128 MB"`.
- With `ticked_names` or `snapshots`, the previous trace is freed FIRST, so every refusal below leaves no trace.
- Refused when no tick, choice or stack is still named, or when ticks were asked and none is still named. Error text starts `"None of the ticked functions is known by that name in this game any more"` or `"None of the chosen functions is known by that name in this game any more"`. Remedy: record once without a trace and take fresh `fname_key`s.
- `"Every ticked function has been unloaded since it fired, ..."`: all `ticked` addresses were dropped.
- Snapshot buffer refusals: `"The game process could not spare N MB for the snapshot buffer. ..."`, or `"The snapshot buffer of N MB cannot keep 8 calls in each of the R rings ..."` (choose fewer functions or a bigger buffer).
- Trace ring refusals: `"The game process could not spare N MB for the trace buffer. ..."`; `"A game thread is still inside the previous trace's buffer, so it cannot be replaced yet. Wait a moment and Start again."`; `"The trace buffer is too small."`.
- The recording belongs to the client process that started it: when that process's last connection closes, the recording and its trace are freed. One Start/Stop/release runs at a time.
- Recording runs until `pe_profile_stop`. Read the table with `pe_profile_get`; read the trace after Stop with `pe_trace_get`, `pe_trace_names`, `pe_snap_layouts`, `pe_snap_get`; free it with `pe_trace_release`.

**Example**
```json
{"id": 1, "cmd": "pe_profile_start", "trace": {"bytes": 67108864, "ticked_names": [{"class": "MyActor", "func": "OpenShop", "keys": [[812, 0, 811, 0]]}], "exclude_per_frame": true}}
```

### `pe_profile_stop`

Stops the profiler recording (and its trace, if any) and freezes the table for `pe_profile_get` and the trace for the
`pe_trace_*` / `pe_snap_*` readers. Idempotent. It waits until no hook is inside a trace write, then spends up to
2 s reading parameter layouts still pending; layouts still unread after that are sealed raw-only. A trace that wrote
nothing is freed here.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `recording` | bool | Always false. |
| `trace` | object | Present when a trace buffer existed at Stop: the trace object (see `pe_profile_start`). `allocated` is false when the trace was empty and was freed now. |
| `trace.snap_rings` | array of object | Present when parameter rings exist: one per ring, `{ring, cap (slot payload bytes), written, first_valid, skipped_budget, dropped_budget}`. |
| `names` | array of object | Present when the recording followed names: `{class, func, key ([fnIdx, fnNum, clsIdx, clsNum]), tick (bool), chosen (bool, chosen for parameters), stack (bool, chosen for stack), addresses (int, addresses that matched), arms (int), arms_full (int, matches the full arm log could not take: no snapshots there), not_called (true, present only when no call matched)}`. |

**Errors and notes**
- Never fails. `not_called` means no call to that name was seen; it does not mean the function is not loaded.

**Example**
```json
{"id": 2, "cmd": "pe_profile_stop"}
```

### `pe_profile_get`

Returns the profiler table: every UFunction seen since `pe_profile_start`, ranked by call count, with names
resolved now. Read-only; works while recording (a live peek) and after Stop.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `limit` | int | no (default 200) | Most rows in `functions`. No clamp; 0 or less gives no rows. |
| `skip_per_frame` | bool | no (default false) | Leave out functions that fired every frame through the recording (mean gap <= 40 ms over 3+ gaps, active at least half the window) BEFORE `limit` is applied. |
| `include_unloaded` | bool | no (default false) | Also return functions unloaded (or whose address another function took) since they fired, named from their first call and marked `unloaded`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `recording` | bool | The recording is still running. |
| `distinct_funcs` | int | Distinct UFunctions in the table (before any filter or limit). |
| `total_calls` | int | Sum of all counts. |
| `window_ms` | int | Time from the table's earliest fire to its latest. |
| `functions` | array of object | Rows, count descending. |
| `functions[].class_name` | string | Owning class name. |
| `functions[].func_name` | string | Function name. |
| `functions[].fname_key` | array of int | `[fnIdx, fnNum, clsIdx, clsNum]`, the name-pool ints the names were rendered from. Present when known. Send these back in `pe_profile_start` `keys`. |
| `functions[].per_frame` | bool | Present (true) only when the function fired every frame. |
| `functions[].func_addr` | hex string | UFunction address. Dead when `unloaded` is set: never send it back. |
| `functions[].num_parms` | int | Parameter count. |
| `functions[].parms_size` | int | Parameter block size in bytes. |
| `functions[].count` | int | Calls recorded. |
| `functions[].first_seq` | int | Call-stream position of the first call (an entry point fires before the reactions it causes). |
| `functions[].function_flags` | int | UFunction::FunctionFlags. |
| `functions[].is_widget` | bool | Owning class derives from `UserWidget` or `Widget`. |
| `functions[].unloaded` | bool | Present (true) when the address no longer holds this function. |
| `functions[].recycled` | bool | Present (true) when another function now occupies the address. |
| `functions[].reused` | bool | Present (true) when another function took the address DURING the recording; the count mixes both. |
| `functions[].mean_period_ms` | number | Mean time between calls. |
| `functions[].cv` | number | Coefficient of variation of the gaps (low = regular). |
| `functions[].gap_samples` | int | Gaps measured. |
| `unloaded_funcs` | int | Functions in the whole table no longer at their address. |
| `unloaded_calls` | int | Their calls. |
| `unnamed_funcs` | int | Functions gone with no name ever read (never returned as rows). |
| `unnamed_calls` | int | Their calls. |
| `per_frame_hidden` | int | Present only with `skip_per_frame`: functions left out. |
| `per_frame_funcs` | array of hex string | Present only with `skip_per_frame`: their addresses. |
| `truncated` | bool | Present (true) when the command was cancelled mid-way: the list is incomplete. |

**Errors and notes**
- Never fails. An empty table (no Start yet, or the hook inactive) returns zero counts.

**Example**
```json
{"id": 3, "cmd": "pe_profile_get", "limit": 200, "skip_per_frame": true, "include_unloaded": true}
```

### `pe_trace_get`

Reads one page of the stopped call trace as raw binary records. Read-only. The ring is readable only after
`pe_profile_stop` (not while tracing, not when no trace exists, not when `quiesced` is false).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `from` | int | no (default 0) | First sequence number wanted. Clipped up to `first_valid`. |
| `max` | int | no (default 65536, clamped 1-262144) | Most records. |

**Response**

All keys of the trace object (see `pe_profile_start`), as seen under the same lock as the copy, plus:

| Key | Type | Meaning |
|---|---|---|
| `count` | int | Records in `data`. |
| `next` | int | Sequence number where the next page starts. Paging is done when `next >= written`. |
| `data` | string | The records, standard Base64 (RFC 4648 alphabet `A-Z a-z 0-9 + /`, with `=` padding, no line breaks), decoding to `count * 40` bytes. `""` when nothing was copied. |

Each record is 40 bytes, little-endian:

| Offset | Size | Field | Entry record | Return record |
|---|---|---|---|---|
| 0 | u64 | `seqKind` | its sequence number | its sequence number with bit 63 set |
| 8 | u64 | `ticks` | QueryPerformanceCounter at the hook | same |
| 16 | u64 | `a` | the UFunction address | the sequence number of this call's entry record |
| 24 | u64 | `b` | the object the call was made on | 0 |
| 32 | u32 | `tid` | calling thread id | same |
| 36 | u32 | `flags` | bit flags, below | 0 |

Entry `flags`: 1 = this call opened a ticked scope; 2 = a snapshot ring holds its parameters; 4 = lone: a chosen
call outside every scope, recorded only for its snapshot (its callees are not traced); 8 = a per-frame function
excluded by `exclude_per_frame` but chosen, kept for its snapshot; 16 = chosen for parameters but over budget,
recorded without them; 32 = a stack ring holds its native return addresses; 64 = chosen for its stack but over the
stack budget.

**Errors and notes**
- Never fails. Nothing to read (no trace, still recording, unquiesced): `count` 0, `next` = `from`, `data` `""`.
- `count` can be less than `next - from`: a slot overwritten out of turn is left out. Use each record's own sequence number (`seqKind & 0x7FFFFFFFFFFFFFFF`).
- Start at `first_valid`. Check `gen` on every page: a different `gen` means a new recording replaced the one you were reading.
- A return whose entry sequence is below `first_valid` belongs to a call that began before the kept window. An entry with no return was still running at Stop or was unwound by an exception.
- A page of 262144 records is about 13 MB of Base64.

**Example**
```json
{"id": 4, "cmd": "pe_trace_get", "from": 722590, "max": 65536}
```

### `pe_trace_names`

Names the distinct functions (kind `funcs`) or calling objects (kind `objs`) that appear in the stopped trace's kept
window, paged. Names are resolved now, not at call time. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `kind` | string | no (default `"funcs"`) | `"funcs"` or `"objs"`. |
| `offset` | int | no (default 0, negative becomes 0) | First list index. |
| `limit` | int | no (default 2000, clamped 1-20000) | Most items. |
| `gen` | int | no | The recording these names are for. When the DLL holds another recording, the reply is `stale` with no items. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `kind` | string | Echo. |
| `gen` | int | The trace's current generation. |
| `stale` | bool | Present (true) when `gen` did not match; then `total` 0 and `items` empty. |
| `total` | int | Distinct entries in the list (0 when no readable trace). |
| `offset` | int | Effective offset. |
| `count` | int | Items returned. |
| `items` | array of object | Sorted by address. |
| `items[].addr` | hex string | Function or object address. |
| `items[].live` | bool | `objs`: the object's own index still leads back to it. `funcs`: the address still holds the function that fired. |
| `items[].name` | string | `objs`, live only: object name. |
| `items[].class_name` | string | `objs`, live only: class name. `funcs`: owning class (when named). |
| `items[].func_name` | string | `funcs`, when named. |
| `items[].function_flags` | int | `funcs`, when named. |
| `items[].num_parms` | int | `funcs`, when named. |
| `items[].parms_size` | int | `funcs`, when named. |
| `items[].unloaded` | bool | `funcs`: present (true) when the function is gone; its names are from its first call. |
| `items[].recycled` | bool | `funcs`: present (true) when another function took the address. |
| `items[].reused` | bool | `funcs`: present (true) when the address held another function during the recording. |
| `items[].code_addr` | hex string | `funcs`, live only: native code entry for a CE address; `""` for a script function or when not found. |
| `truncated` | bool | Present (true) when cancelled mid-way. |

**Errors and notes**
- `"kind must be \"funcs\" or \"objs\""`.
- A `funcs` item with `live` false and no names was never named (traced outside the table) and is gone.
- Same readability rules as `pe_trace_get`.

**Example**
```json
{"id": 5, "cmd": "pe_trace_names", "kind": "objs", "gen": 3, "offset": 0, "limit": 2000}
```

### `pe_trace_release`

Frees the trace buffers in the game process now, instead of at the next Start or when the starting client leaves.
CHANGES the game process (releases memory). The profiler table is not touched.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `gen` | int | no | Free only this recording, and only if it has stopped. Without it, any trace is stopped and freed. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `released` | bool | With `gen`: true when that recording was freed. Without `gen`: true when no trace buffer remains (also when there was none). |

**Errors and notes**
- Never fails. Send `gen` so a release for what you read never frees a newer recording.

**Example**
```json
{"id": 6, "cmd": "pe_trace_release", "gen": 3}
```

### `pe_snap_layouts`

Lists every "arm" of the stopped trace (one load of a function chosen for parameter snapshots) with the parameter
layout needed to read its snapshots, paged by arm. Read-only.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `offset` | int | no (default 0, negative becomes 0) | First arm index. |
| `limit` | int | no (default 1024, clamped 1-4096) | Most arms. A page also stops after about 1 MB of JSON. |
| `gen` | int | no | As in `pe_trace_names`. |

**Response**

All keys of the trace object (see `pe_profile_start`), plus:

| Key | Type | Meaning |
|---|---|---|
| `offset` | int | Effective offset. |
| `stale` | bool | Present (true) when `gen` did not match; then `total`/`count` 0, `arms`/`layouts` empty, no `rings`/`next`. |
| `rings` | array of object | Parameter rings, `{ring, cap, written, first_valid, skipped_budget, dropped_budget}`; empty while tracing, unquiesced or none. |
| `total` | int | Arms in all. |
| `count` | int | Arms in this page. |
| `next` | int | Index of the next arm to ask for; done when `next >= total`. |
| `arms[].index` | int | Arm number (matches `pe_snap_get` `items[].arm`). |
| `arms[].ring` | int | Its parameter ring. |
| `arms[].addr` | hex string | UFunction address at that load. |
| `arms[].class_name` / `arms[].func_name` | string | Names read at arming. |
| `arms[].function_flags` | string | `"0x"` + 16 uppercase hex digits. |
| `arms[].parms_size` / `arms[].num_parms` | int | As read at arming. |
| `arms[].arm_ms` | int | When it was armed. |
| `arms[].state` | string | `read`, `doubtful`, `failed`, `unloaded_before_read`, `replaced_before_read`, `not_read_before_stop`, `pending`. |
| `arms[].why` | string | Present when there is a reason text. |
| `arms[].read_ms` | int | Present unless `state` is `pending` or `not_read_before_stop`. |
| `arms[].layout` | int | Present when a layout exists: index into THIS page's `layouts`. |
| `layouts` | array of object | `{class_name, func_name, function_flags ("0x..." string), parms_size, num_parms, layout_end, params}`. Shared layouts appear once per page. |
| `layouts[].params[]` | array of object | `{name, type, offset, size, array_dim, flags ("0x" + 16 hex), kind ("in", "const_ref", "out", "in_out", "return")}`, plus when relevant `bool_mask` (int), `bool_native` (true), `struct`, `obj_class`, `enum` (strings), `opt_layout`/`opt_inner_type`/`opt_inner_size` (optional types), `sub` (array of params, a struct's members). |
| `truncated` | bool | Present (true) when cancelled mid-way. |

**Errors and notes**
- Never fails. Enum tables are not sent; `pe_snap_get` decodes values itself.

**Example**
```json
{"id": 7, "cmd": "pe_snap_layouts", "gen": 3, "offset": 0}
```

### `pe_snap_get`

Reads one page of one snapshot ring of the stopped trace: parameter copies decoded with each arm's layout, or with
`"kind": "stack"` native stack captures resolved to modules and functions. Read-only. The first stack page of a
recording builds an index over the object array, which can take seconds.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `ring` | int | yes (default -1 gives nothing) | Ring number: a parameter ring, or with `kind` `"stack"` a stack ring (0 to `stack.rings - 1`). |
| `from` | int | no (default 0) | First slot number. |
| `max` | int | no (default 1024, clamped 1-4096) | Most slots. A page also stops after about 1 MB of JSON. |
| `gen` | int | no | Recording expected; a mismatch gives `stale` and no items. |
| `kind` | string | no | `"stack"` for a stack ring; anything else or absent means parameters. |

**Response**

All keys of the trace object (see `pe_profile_start`), plus:

| Key | Type | Meaning |
|---|---|---|
| `ring` | int | Echo of the request. |
| `kind` | string | Present only for stacks: `"stack"`. |
| `rings` | array of object | Stacks only, always present: `{ring, cap, depth, written, first_valid, skipped_budget, dropped_budget, spent_ticks}` (empty when stale or unreadable). |
| `stale` | bool | Present (true) on a `gen` mismatch. |
| `count` | int | Items returned. |
| `next` | int | Slot number where the next page starts. |
| `orphans` | int | Present when slots were read: slots left out because the trace ring no longer keeps their call's entry record. |
| `items` | array of object | The slots. |
| `sites` | array of object | Stacks only: each distinct frame address of the page, once. |

Parameter `items[]`: `index` (slot number), `entry_seq` (the call's entry record in the trace), `phase` (`"entry"` or
`"return"`: copy before or after the call), `len` (bytes copied), `flags` (1 = no parameter block, 2 = the copy
faulted, nothing copied, 4 = truncated: block larger than the slot), `arm` (arm index), `data` (the copied bytes,
Base64 with padding), and either `values` (array lined up with the arm layout's `params`; each value is
`[text, mark]` or `[text, mark, [sub values...]]`) or `raw_only` (the arm's layout state, when it has no layout).
`mark`: 0 exact, 1 now (an object named as it is NOW), 2 gone (no live object there now), 3 missing (not in this
copy), 4 header only (string/container data not copied), 5 raw hex.

Stack `items[]`: `index`, `entry_seq`, `flags` (1 partial: only the caller known, 2 the walk faulted, 4 more frames
than the depth, 8 bad stack pointer: nothing read, 16 too little stack left: nothing read, 0x8000 no capturer),
`ticks` (capture cost in QPC ticks), `len` (bytes of frames), `frames` (array of int: indexes into `sites`, the
game's caller first).

`sites[]`: `addr` (hex string), `module` (file name, `""` outside any module), `module_base` (hex string) and `rva`
(int) only inside a module, `unwind` (bool: unwind data covers it), `fn` (hex string) and `fn_rva` (int) only with
unwind data (start of the function holding the return address), `ufunc` (hex string), `func`, `class` (strings) when
`fn` is a UFunction's native entry, `shared` (int, present when several UFunctions enter there), `script` (true when
that entry is the script interpreter: the named function is only the lowest-addressed of many), `own` (true: inside
this DLL), `known` (`"process_event"` when `fn` is the hooked ProcessEvent).

**Errors and notes**
- Never fails. `count` 0, `next` = `from` and empty `items` while tracing, unquiesced, released, stale, or for a bad ring.
- Addresses are valid for this game run only.

**Example**
```json
{"id": 8, "cmd": "pe_snap_get", "gen": 3, "ring": 0, "from": 0, "max": 1024}
```

-----

## 5.8 Gameplay features

Toggles and knobs that change the game. Most are holds (section 4).

### `set_god_mode`

Turns GodMode on or off. ON forces the local player pawn's `AActor::bCanBeDamaged` to false, plus every bool on the pawn's class whose name matches a known invincibility keyword (for example `bInvulnerable`, `bInvincible`, `bImmortal`, `bGodMode`), and a background worker re-asserts those bits every 300 ms so the effect survives respawns. OFF puts back the flags the hold changed on the pawn and stops the worker; a flag the game had at its protected value itself stays there. An OFF with nothing held and nothing to put back sets `bCanBeDamaged` to true, and no other flag. CHANGES the game (raw memory writes; no game-thread call). Holds a process-wide state; takes part in holds under the hold name `god_mode`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `enable` | bool | no (default false) | true = GodMode ON, false = OFF. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = the pawn is now immune (`bCanBeDamaged` reads false), 0 = it can be damaged; negative = an error code (same value as `code`). |
| `code` | int | 0 when `state` is 0 or 1; otherwise the negative error code. |

**Errors and notes**
- `code` values: -1 DLL not initialized / GWorld unavailable (or the DLL is shutting down and refused the ON: nothing was changed); -3 no local pawn (menu, loading, cutscene, spectator); -4 `bCanBeDamaged` could not be resolved on the pawn's class; -10 the bit write failed.
- The wanted state is stored even when `code` is negative, -1 for an unavailable GWorld included; only an ON refused by a shutdown stores nothing (`want` in `get_protect_state` tells which): after an ON that answered -3, the worker keeps trying and applies GodMode as soon as a pawn exists. Send `enable: false` to disarm.
- Only flag-based damage gates are affected. A game that keeps re-setting the flag every tick most likely uses value-based health; GodMode then has no visible effect.
- An OFF that answers `state` 1 is a success: the hold is over, and the game itself protects this pawn.
- Read the state back with `get_god_mode` or `get_protect_state`.

**Example**
```json
{"id": 1, "cmd": "set_god_mode", "enable": true}
```

### `get_god_mode`

Reads the observed GodMode state on the live pawn (whether `bCanBeDamaged` is currently false). Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = immune, 0 = can be damaged; negative = error code (same value as `code`). |
| `code` | int | 0 when `state` is 0 or 1; otherwise -1 (not initialized), -3 (no pawn) or -4 (`bCanBeDamaged` not resolved or not readable). |

**Errors and notes**
- This reports the live bit only, not whether GodMode is armed. Use `get_protect_state` for the wanted toggle.

**Example**
```json
{"id": 2, "cmd": "get_god_mode"}
```

### `get_protect_state`

Returns the GodMode toggle the DLL wants and the state observed on the pawn, in one call. A client uses it on connect to restore its GodMode switch, even when no pawn exists (menu). Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `want` | int | 1 = GodMode is armed (last `set_god_mode` was ON), 0 = not armed. Survives client reconnects. |
| `godmode` | int | Observed state: 1 = immune, 0 = can be damaged, -1 = no pawn or the property could not be read. |
| `resolvable` | bool | true when the pawn and `bCanBeDamaged` could be read at this instant. |
| `code` | int | Always 0. |

**Example**
```json
{"id": 3, "cmd": "get_protect_state"}
```

### `set_foreground_lock`

Turns the foreground lock on or off. ON hooks `user32!GetForegroundWindow` in the game so the game always believes it is the foreground application: it keeps ticking (no idle when not foreground, no focus-loss pause), which keeps game-thread commands working while another window has focus. While the lock is on and the game is really in the background, the game's `ClipCursor` / `SetCursorPos` calls are neutralized so the mouse is not trapped. CHANGES the game (installs API hooks). Holds a process-wide state; takes part in holds under the hold name `foreground_lock`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `enable` | bool | no (default false) | true = lock on, false = lock off. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = lock on, 0 = lock off; negative = error code (same value as `code`). |
| `code` | int | 0 on success; negative on a hook-install failure. |

**Errors and notes**
- `code` values: -1 the hook library could not initialize; -2 `GetForegroundWindow` was not found in `user32`; -3 the hook could not be created on `GetForegroundWindow` (refused or failed); -4 the hook could not be enabled.
- OFF does not remove the hook; it switches it to pass-through. The call is idempotent.

**Example**
```json
{"id": 4, "cmd": "set_foreground_lock", "enable": true}
```

### `get_foreground_lock`

Reads whether the foreground lock is on. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = lock on, 0 = lock off. |

**Errors and notes**
- There is no `code` key in this reply.

**Example**
```json
{"id": 5, "cmd": "get_foreground_lock"}
```

### `get_debug_camera_state`

Reads whether the engine's Debug Camera is active. Read-only (a reflection read; no game function is called).

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | `1` = ON (a Debug Camera controller is possessing the player), `0` = OFF, `-1` = unknown (the read failed). With no live CheatManager (common in Shipping builds) the answer is `0` or `1`, never `-1`. |

**Errors and notes**
- No command-specific errors.

**Example**
```json
{"id": 10, "cmd": "get_debug_camera_state"}
```

### `set_debug_camera`

Forces the engine's Debug Camera (free-fly spectator camera) ON or OFF. **This CHANGES the game**: it calls `ToggleDebugCamera` on the game thread only when the current state differs, and when an OFF cannot take effect it switches the local player back to its original controller by hand. Idempotent. The reply can wait for the game thread (up to the invoke timeout). The client that turns the camera on becomes the holder of the `debug_camera` hold (see `get_holds`).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `enable` | bool | no (default `false`) | `true` = force ON, `false` = force OFF. Omitting it turns the camera OFF. |
| `if_free` | bool | no (default `false`) | Read by the request envelope: refuse instead of acting when another client holds the camera or has an invoke outstanding. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | The resulting state, or why nothing changed: `1` = ON; `0` = OFF; `-1` = the state did not read or the toggle failed; `-5` = the toggle timed out on the game thread and is still QUEUED (a queued ON will still run, do not resend it; a queued OFF may not turn the camera off, so send OFF again once the game responds; also answered when a toggle in the same direction was already queued, which a non-background client then takes over as its own); `-6` = not sent, because a toggle in the OPPOSITE direction is still queued, send again once the game responds; `-17` = ON not sent, because no CheatManager is live (UE 5 Shipping builds usually compile it out), answered at once; `-25` / `-27` = only with `if_free`, see below. |
| `code` | int | Present only with `state` -25 (then `code` is -20) or `state` -27 (then `code` is -27, the game-thread hook is not active and nothing was sent). |
| `hold` | string | Present only with `state` -25: `"invoke_queue"` (another client's game-thread call is outstanding; nothing was sent). |
| `holder` | object | With `hold`: who it is, `{ "kind": "client" | "ce" | "none", "pid": int (a client's process id, when known), "background": bool (a client only), "you": bool }`. |

**Errors and notes**
- **`if_free` refusal shape.** When `if_free` is `true` and another client (or Cheat Engine) holds the camera (it is on, or an ON it sent is still queued), the reply is `ok: true` with NO `state` key and: `code` -20, `hold` `"debug_camera"`, `holder` as above. Nothing was sent. A client must check for `code` before reading `state`.
- The OFF direction is never refused for a missing CheatManager.
- All these outcomes are `ok: true`.

**Example**
```json
{"id": 11, "cmd": "set_debug_camera", "enable": true, "if_free": true}
```

### `get_movement_params`

Reads the three movement knobs on the local pawn's `CharacterMovement` component and the gravity direction, with the hold state of each. Read-only. Knob names: `walk_speed` (`MaxWalkSpeed`), `gravity` (`GravityScale`), `jump` (`JumpZVelocity`).

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; -1 not initialized, -3 no local pawn, -5 the pawn has no `CharacterMovement` (vehicle, custom movement framework). |
| `has_cmc` | bool | true when a `CharacterMovement` component resolved on the pawn. |
| `cmc_addr` | hex string | Address of the `CharacterMovement` component. Present only when it resolved. |
| `knobs` | object | One entry per knob: `knobs.walk_speed`, `knobs.gravity`, `knobs.jump`. |
| `knobs.<knob>.resolved` | bool | The field was found on the live component at this instant. |
| `knobs.<knob>.current` | number | Live value read from memory (0 when not resolved). |
| `knobs.<knob>.base` | number | Captured original value the multiplier applies to (meaningful only while `active`). |
| `knobs.<knob>.multiplier` | number | Wanted multiplier (1.0 = not changed). |
| `knobs.<knob>.active` | bool | The DLL is holding this knob. |
| `knobs.<knob>.owner_addr` | hex string | The component address (owner of the field). Present only when resolved. |
| `knobs.<knob>.field_offset` | int | Byte offset of the field inside the owner. Present only when resolved. |
| `knobs.<knob>.field_name` | string | Reflected property name. Present only when resolved. |
| `gravity_direction` | object | The UE 5.3+ gravity direction vector. |
| `gravity_direction.resolved` | bool | false on games before UE 5.3 or where the field is not reflected. |
| `gravity_direction.x` / `.y` / `.z` | number | Live unit vector; (0, 0, -1) = straight down. |
| `gravity_direction.active` | bool | The DLL is holding the direction. |
| `gravity_direction.owner_addr` / `.field_offset` / `.field_name` | hex string / int / string | Owner, byte offset and name of the `GravityDirection` field. Present only when resolved. |

**Errors and notes**
- On a negative `code` the per-knob `multiplier`, `active` and `base` still show the DLL's stored hold state, so a client can show "active" while the pawn is briefly missing.
- `owner_addr` + `field_offset` locate the exact field, for example as the target of a path search from GWorld.

**Example**
```json
{"id": 6, "cmd": "get_movement_params"}
```

### `set_movement_multiplier`

Sets one movement knob to (captured base value x multiplier) and holds it with a background worker that re-writes it every 250 ms when the game changes it. The base is captured on first activation and again when the pawn changes (respawn). CHANGES the game (raw memory writes; no game-thread call). Holds a process-wide state; takes part in holds under the hold name `movement:<knob>` (for example `movement:walk_speed`).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `knob` | string | yes | `walk_speed` (`MaxWalkSpeed`), `gravity` (`GravityScale`) or `jump` (`JumpZVelocity`). |
| `multiplier` | number | no (default 1.0, clamped 0.1-10.0) | Factor applied to the captured base. 1.0 holds the knob at its base; it does not turn the hold off (use `reset_movement`). |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = hold active; negative = error code (same value as `code`). |
| `code` | int | 0 when `state` is 1; otherwise the negative error code. |
| `current` | number | Live value of the field after the write. |
| `base` | number | Captured base value. |
| `multiplier` | number | Multiplier now in effect (after the clamp). |
| `active` | bool | The knob is being held. |
| `resolved` | bool | The field was found on the live component. |
| `owner_addr` | hex string | `CharacterMovement` component address. Present only when `resolved`. |
| `field_offset` | int | Byte offset of the field in the component. Present only when `resolved`. |
| `field_name` | string | Reflected property name. Present only when `resolved`. |

**Errors and notes**
- An unknown `knob` fails with `error` `"Unknown movement knob: <knob>"` (a missing `knob` gives an empty name).
- `code` values: -1 not initialized (or the DLL is shutting down and refused the ON: nothing was changed); -3 no local pawn; -4 the field is not reflected, cannot be read, the multiplier is not a finite number, or the field's current value is 0 or not finite (cutscene, swimming, mount: nothing is engaged; retry in normal play); -5 no `CharacterMovement`; -10 the write failed (the hold stays active and the worker retries).
- On -1, -3, -4 and -5 nothing is engaged.

**Example**
```json
{"id": 7, "cmd": "set_movement_multiplier", "knob": "walk_speed", "multiplier": 2.0}
```

### `reset_movement`

Releases one movement knob: writes the captured base back (best effort, only on the same pawn it was read from) and stops holding it. The worker stops when no knob and no gravity direction remains held. CHANGES the game. Takes part in holds under the hold name `movement:<knob>`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `knob` | string | yes | `walk_speed`, `gravity` or `jump`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | Always 0 for a known knob: the hold ends even when the restore write fails. |
| `current` | number | Live value after the reset (0 when the field does not resolve). |
| `base` | number | Captured base. |
| `multiplier` | number | 1.0 after a reset. |
| `active` | bool | false after a reset. |
| `resolved` | bool | The field was found on the live component. |

**Errors and notes**
- An unknown `knob` fails with `error` `"Unknown movement knob: <knob>"`.
- When the pawn changed since the hold started (respawn), nothing is written; the new pawn was never modified.
- Compare `current` with `base` to see whether the restore landed.

**Example**
```json
{"id": 8, "cmd": "reset_movement", "knob": "walk_speed"}
```

### `set_gravity_direction`

Sets the pawn's `CharacterMovement.GravityDirection` (UE 5.3 and later) to the given vector, normalized by the DLL, and holds it with the movement worker. The game's original direction is captured on first activation (straight down when the field holds no usable vector). The vector (0, 0, 0) means OFF and works like `reset_gravity_direction`. CHANGES the game (raw memory writes). Holds a process-wide state; takes part in holds under the hold name `gravity_direction`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `x` | number | no (default 0.0) | X component of the wanted direction. |
| `y` | number | no (default 0.0) | Y component. |
| `z` | number | no (default 0.0) | Z component. All three 0 = turn the hold off. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = hold active, 0 = turned off by (0, 0, 0); negative = error code (same value as `code`). |
| `code` | int | 0 when `state` is 0 or 1; otherwise the negative error code. |
| `resolved` | bool | The `GravityDirection` field was found on the live component. |
| `x` / `y` / `z` | number | Live direction read after the change (unit vector). (0, 0, -1) when not resolved. |
| `active` | bool | The direction is being held. |
| `owner_addr` | hex string | `CharacterMovement` component address. Present only when `resolved`. |
| `field_offset` | int | Byte offset of `GravityDirection` in the component. Present only when `resolved`. |
| `field_name` | string | Reflected property name. Present only when `resolved`. |

**Errors and notes**
- `code` values: -1 not initialized (or the DLL is shutting down and refused the ON: nothing was changed); -3 no local pawn; -4 `GravityDirection` is not reflected (games before UE 5.3), cannot be read, or a component is not a finite number; -5 no `CharacterMovement`; -10 the write failed (the hold stays active and the worker retries).

**Example**
```json
{"id": 9, "cmd": "set_gravity_direction", "x": 0.0, "y": 0.0, "z": 1.0}
```

### `reset_gravity_direction`

Writes the captured original gravity direction back (best effort, only on the pawn it was read from) and stops holding it. CHANGES the game. Takes part in holds under the hold name `gravity_direction`.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | Always 0: the hold ends even when the restore write fails. |
| `resolved` | bool | The `GravityDirection` field was found on the live component. |
| `x` / `y` / `z` | number | Live direction after the reset. |
| `active` | bool | false after a reset. |

**Example**
```json
{"id": 10, "cmd": "reset_gravity_direction"}
```

### `set_time_dilation`

Holds a time-dilation value at an absolute number, re-written every 250 ms when the game (a slow-motion ability, a Sequencer track) changes it. Target names: `global` = `AWorldSettings::TimeDilation` (the whole world), `pawn` = the local pawn's `AActor::CustomTimeDilation` (the player only). 1.0 = normal speed, 0.5 = half speed, 0 = frozen. The natural value is captured on first activation (and again when the owner changes) to be restored by `reset_time_dilation`. CHANGES the game (raw memory writes; no game-thread call). Holds a process-wide state; takes part in holds under the hold name `time:<target>` (`time:global` or `time:pawn`).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `target` | string | no (default `"global"`) | `global` or `pawn`. |
| `value` | number | no (default 1.0, clamped 0.0-100.0) | Absolute dilation to hold. 1.0 is a valid hold ("lock at normal speed"); it does not turn the hold off. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `state` | int | 1 = hold active; negative = error code (same value as `code`). |
| `code` | int | 0 when `state` is 1; otherwise the negative error code. |
| `target` | string | The target name as sent (or `global`). |
| `dilation` | object | State of the target after the change. |
| `dilation.resolved` | bool | The field was found on the live owner. |
| `dilation.current` | number | Live value read from memory. |
| `dilation.base` | number | Captured natural value (restored on reset). |
| `dilation.value` | number | Held value (after the clamp). |
| `dilation.active` | bool | The target is being held. |
| `dilation.owner_addr` | hex string | WorldSettings or pawn address. Present only when resolved. |
| `dilation.field_offset` | int | Byte offset of the field in the owner. Present only when resolved. |
| `dilation.field_name` | string | Reflected property name. Present only when resolved. |

**Errors and notes**
- An unknown `target` fails with `error` `"Unknown time target: <target>"`.
- `code` values: -1 not initialized (or the DLL is shutting down and refused the ON: nothing was changed); -4 the field is not reflected or cannot be read, or `value` is not a finite number; -6 WorldSettings or the local pawn was not found at this instant; -10 the write failed (the hold stays active and the worker retries).
- Writing `TimeDilation` directly bypasses the game's min/max global dilation clamp. A paused game cannot be stepped by dilation, and an active Sequencer time track can flicker for up to one worker tick.

**Example**
```json
{"id": 11, "cmd": "set_time_dilation", "target": "global", "value": 0.5}
```

### `reset_time_dilation`

Releases one time-dilation target: writes the captured natural value back (best effort, only on the owner it was read from) and stops holding it. The worker stops when no target remains held. CHANGES the game. Takes part in holds under the hold name `time:<target>`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `target` | string | no (default `"global"`) | `global` or `pawn`. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 on success, or a negative code (-1, -4, -6, -10 as in `set_time_dilation`). |
| `target` | string | The target name. |
| `dilation` | object | State after the reset, same keys as in `set_time_dilation` (`dilation.resolved`, `.current`, `.base`, `.value`, `.active`, and `.owner_addr` / `.field_offset` / `.field_name` when resolved). |

**Errors and notes**
- An unknown `target` fails with `error` `"Unknown time target: <target>"`.

**Example**
```json
{"id": 12, "cmd": "reset_time_dilation", "target": "global"}
```

### `get_time_state`

Reads both time-dilation targets and their hold state. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; negative (-1, -4, -6) when a target could not be read. |
| `dilation` | object | `dilation.global` and `dilation.pawn`, each with the keys `resolved`, `current`, `base`, `value`, `active`, and `owner_addr` (hex string) / `field_offset` (int) / `field_name` (string) when resolved. Meanings as in `set_time_dilation`. |

**Example**
```json
{"id": 13, "cmd": "get_time_state"}
```

### `force_field`

Forces a reflected field to a value on every live instance of a class and of every class derived from it, and holds it with a background worker that looks at it every 300 ms and writes it where it changed. Instances are found again on each tick, so new spawns are covered. Templates (class default objects, their subobjects, Blueprint component templates) are never written. CHANGES the game (raw memory writes; no game-thread call). Holds a value; takes part in holds under the hold name `force_field:<class_name>::<field_name>` (`Stats[0]` is named `Stats`).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_name` | string | yes | Class name; the class and all subclasses are covered (a derivation test, not a substring match). |
| `field_name` | string | yes | Reflected property name on that class. For a property that is a fixed-length array, `Stats[2]` is its third value; the name alone is the first, the same field and the same hold as `Stats[0]`. |
| `kind` | string | no (default `"bool"`) | `bool` (a bool property, uses `on`), `object_null` (an object pointer forced to null; `value` is ignored), `numeric` (a float, double, int, int64, int8 or byte property held at `value`). |
| `on` | bool | no (default false) | For `kind: "bool"`: the value to hold. |
| `value` | number | no (default 0.0) | For `kind: "numeric"`: the absolute value to hold. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `held` | int | Number of live instances whose field this hold wrote, or found at the value, on this pass (0 on error). |
| `resolved` | bool | true when `held` > 0. |
| `code` | int | 0, or a negative error code. |
| `truncated` | bool | The instance pool hit its cap of 256, so `held` is a floor: more instances may exist, and those are not held. Present only when `held` > 0. |
| `templates_skipped` | int | Templates of the class that were passed over (never written). Present when `code` is 0. With `held` 0 it tells "only templates exist" from "nothing spawned yet". |

**Errors and notes**
- Missing or empty `class_name` / `field_name` fails with `error` `"force_field: missing class_name or field_name"`. An unknown `kind` fails with `error` `"force_field: unknown kind: <kind>"`.
- `held` 0 with `code` 0 means nothing was written: no live instance exists right now, or the field was not found by its exact name (a field whose name only contains `field_name` is not taken, whatever the `kind`). The hold stays armed and applies when a matching instance appears within the cap of 256: on a broad base class whose first 256 instances lack the field it stays at 0 (`get_forced_fields` then says `truncated`). A value or kind that the field refuses is found out only when an instance appears; the hold then stays at 0 and the log says so once.
- `code` values: -1 not initialized (GWorld unavailable) (or the DLL is shutting down and refused the ON: nothing was changed); -4 `numeric` kind on a field that is not a float, double, int, int64, int8 or byte property, or `bool` kind on a field that is not a bool (or a bool whose bit cannot be told); -10 the write failed on every instance (also the result of a numeric value the field cannot hold: outside an integer field's range, or past a float's, which is never written); -12 `object_null` on a field that is not a strong object pointer or an 8-byte weak object pointer (soft, lazy and remote-handle weak pointers are refused: their path re-resolves the pointer). -4, -10 and -12 mean the field was found on at least one instance and refused on every one.
- When a NEW hold is refused on every instance it is not kept. Re-sending `force_field` for an existing hold replaces its kind and value; when that is refused on every instance, the code says so and the hold stays as it was.
- `object_null` cannot be undone by `reset_field`. A weak object pointer is set to UE's own null value.
- List holds with `get_forced_fields`; release with `reset_field` or `reset_all_fields`.

**Example**
```json
{"id": 14, "cmd": "force_field", "class_name": "BP_Enemy_C", "field_name": "bCanSeePlayer", "kind": "bool", "on": false}
```

### `reset_field`

Removes one force-field hold: writes the value captured before the hold back on every live instance the hold wrote, also one that new spawns have since pushed past the cap of 256 (bool and numeric only; an instance whose memory cannot be written is logged), and stops holding. An instance whose field another hold also writes keeps that hold's value; the last of them to go writes the original back. The worker stops when no hold remains. CHANGES the game. Takes part in holds under the hold name `force_field:<class_name>::<field_name>`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `class_name` | string | yes | Class name of the hold. |
| `field_name` | string | yes | Field name of the hold. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 (also when no such hold exists). |

**Errors and notes**
- Missing or empty `class_name` / `field_name` fails with `error` `"reset_field: missing class_name or field_name"`.
- The pair must match the one sent to `force_field` exactly.

**Example**
```json
{"id": 15, "cmd": "reset_field", "class_name": "BP_Enemy_C", "field_name": "bCanSeePlayer"}
```

### `reset_all_fields`

Removes every force-field hold, restoring each as `reset_field` does, and stops the worker. CHANGES the game. Takes part in holds: it changes the hold `force_field:<class>::<field>` of every current job.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | Always 0. |

**Example**
```json
{"id": 16, "cmd": "reset_all_fields"}
```

### `get_forced_fields`

Lists the active force-field holds and their state from the last worker pass. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | Always 0. |
| `fields` | array of object | One entry per hold; empty when there are none. |
| `fields[].class_name` | string | Class of the hold. |
| `fields[].field_name` | string | Field of the hold. |
| `fields[].kind` | string | `bool`, `object_null` or `numeric`. |
| `fields[].value` | number | Held value (bool: 1 or 0; numeric: the absolute value; object_null: ignored). |
| `fields[].held` | int | Instances whose field this hold wrote, or found at the value, on its last pass. |
| `fields[].truncated` | bool | The pool hit the 256 cap; `held` is a floor. |
| `fields[].templates_skipped` | int | Templates passed over on the last pass. |
| `fields[].owner_addr` | hex string | One live instance that holds the field. Present only when one resolved. |
| `fields[].field_offset` | int | Byte offset of the field in that instance. Present only with `owner_addr`. |

**Example**
```json
{"id": 17, "cmd": "get_forced_fields"}
```

### `find_stealth_meter`

Searches the local pawn and the objects it owns (components and related objects) for float fields whose names look like a stealth, noise, visibility or detection meter, and returns them ranked by a keyword score, best first. A client then holds the chosen field with `force_field`. Read-only; walks objects, so it can take a moment.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `max` | int | no (default 8) | Maximum candidates returned; 0 or negative = no limit. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK (the list may be empty); -1 not initialized; -6 no local player controller or pawn. |
| `candidates` | array of object | Ranked candidates, highest `score` first. |
| `candidates[].class_name` | string | Class of the object holding the field (the pawn or a component). |
| `candidates[].class_addr` | hex string | Address of that class. |
| `candidates[].field_name` | string | Property name. |
| `candidates[].prop_type` | string | Reflected type, for example `FloatProperty` or `DoubleProperty`. |
| `candidates[].owner_addr` | hex string | The object the value was read from. |
| `candidates[].current` | number | Live value. |
| `candidates[].score` | int | Keyword score (higher = more likely). |
| `stops` | object | Why the walk of the pawn's objects stopped short; a meter past that point is not found. |
| `stops.result_cap_hit` / `stops.owned_cap_hit` / `stops.visit_cap_hit` / `stops.deadline_hit` / `stops.cancelled` | bool | Which limit (if any) stopped the walk. |
| `stops.max_results` / `stops.max_owned` / `stops.max_visited` / `stops.deadline_ms` | int | The limits the walk used. |

**Errors and notes**
- Each (class, field) pair appears once. Names containing limit or config words (`max`, `min`, `default`, `radius`, `range`, ...) are scored down.

**Example**
```json
{"id": 18, "cmd": "find_stealth_meter", "max": 8}
```

### `fly_set`

Configures and toggles Fly: the local pawn's movement mode is forced to Flying (no gravity) and held, and a ~60 Hz worker in the DLL reads the keyboard while the game window is in the foreground and drives the pawn's velocity relative to the camera yaw (mouse turns). Every key is optional; the keys present are applied, then the live status is returned. CHANGES the game (raw memory writes; noclip calls `SetActorEnableCollision` on the game thread). Holds a process-wide state; takes part in holds under the hold name `fly`.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `preset` | int | no | Key preset: 0 = WASD move + Z/C up/down, 1 = numpad 8/2/4/6 move + 1/3 up/down, 2 = arrow keys move + PgUp/PgDn up/down. Vertical keys move along world Z. Applied first. |
| `speed` | number | no (clamped 50-20000; DLL default 1200) | Flight speed in unreal units per second. |
| `noclip` | bool | no | true = disable the pawn's collision so it flies through walls; false = keep collision. |
| `enable` | bool | no | true = start flying, false = stop (restores the captured movement mode and zeroes velocity). |

**Response**

The fly status object (shared with `fly_get_state`), plus `state`.

| Key | Type | Meaning |
|---|---|---|
| `state` | int | When `enable` was sent: 1 = flying, 0 = off, negative = error code. When it was not: 1 if Fly is active, else 0. |
| `code` | int | Status code read after the change (see `fly_get_state`). |
| `active` | bool | Fly is engaged. |
| `noclip` | bool | Noclip requested. |
| `has_cmc` | bool | A `CharacterMovement` resolved on the pawn. |
| `preset` | int | Active key preset (0, 1, 2). |
| `speed` | number | Flight speed (uu/s). |
| `mode_resolved` | bool | The `MovementMode` field was found. |
| `current_mode` | int | Live `MovementMode` byte (5 = Flying; -1 = unknown). |
| `collision` | int | The pawn's collision as read now: 1 on, 0 off, -1 not read. |
| `cmc_addr` | hex string | `CharacterMovement` address. Present only when `has_cmc`. |

**Errors and notes**
- A `preset` other than 0, 1 or 2 fails with `error` `"fly_set: preset must be 0 (WASD), 1 (numpad) or 2 (arrows); nothing was changed"`, and no other key is applied.
- Negative `state` on enable: -1 not initialized (or the DLL is shutting down and refused the ON: the game was not changed, but other keys sent with it are stored); -3 no local pawn; -4 `MovementMode` / `Velocity` not resolved; -5 no `CharacterMovement`; -10 the movement-mode write failed (Fly is not engaged).
- `speed`, `preset` and `noclip` take effect on the worker's next tick. A noclip change is applied after the reply, so `collision` in the `fly_set` reply still shows the old state; poll `fly_get_state` to see the result.
- Single-player only. A game that zeroes velocity every frame cannot be flown.

**Example**
```json
{"id": 19, "cmd": "fly_set", "enable": true, "speed": 1200.0, "preset": 0, "noclip": false}
```

### `fly_get_state`

Reads the Fly status. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; -1 not initialized, -3 no local pawn, -4 `MovementMode` / `Velocity` not resolved, -5 no `CharacterMovement`, -10 a write failed. |
| `active` | bool | Fly is engaged. |
| `noclip` | bool | Noclip requested (what was asked; `collision` is what happened). |
| `has_cmc` | bool | A `CharacterMovement` resolved on the pawn. |
| `preset` | int | Key preset: 0 WASD, 1 numpad, 2 arrows. |
| `speed` | number | Flight speed (uu/s). |
| `mode_resolved` | bool | The `MovementMode` field was found at this instant. |
| `current_mode` | int | Live `MovementMode` byte (5 = Flying; -1 = unknown). |
| `collision` | int | The pawn's `bActorEnableCollision` read now: 1 on, 0 off, -1 not read. |
| `cmc_addr` | hex string | `CharacterMovement` address. Present only when `has_cmc`. |

**Errors and notes**
- There is no `state` key in this reply.

**Example**
```json
{"id": 20, "cmd": "fly_get_state"}
```

### `seethrough_set`

Configures and toggles See-through: a ~10 Hz worker traces a ray from the camera along its view direction (`LineTraceSingle`, on the game thread) and hides the nearest blocking actors with `SetActorHiddenInGame(true)`; pawns and characters are never hidden and do not count. Hidden actors are shown again when they stop blocking, when See-through is turned off, or when the last client that turned it on disconnects. CHANGES the game (calls game functions on the game thread). See-through is not a hold: it does not read `if_free`; instead every client that turns it on records a claim.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `enable` | bool | no | true = turn on (records the caller's claim); false = turn off for everyone (drops every claim, shows every hidden actor, stops the worker). Absent = only apply `count`. |
| `count` | int | no (DLL default 1, clamped 1-10) | Pierce depth: how many nearest occluders along the ray to hide. Takes effect on the next tick. |
| `own_claim` | bool | no (default false) | With `enable: false`: drop only the caller's claim. See-through turns off only when that was the last claim. `count` is ignored in this case. |

**Response**

The See-through status object (shared with `seethrough_get_state`), plus:

| Key | Type | Meaning |
|---|---|---|
| `state` | int | When `enable` was sent (without `own_claim`): 1 = on, 0 = off, negative = error code. Otherwise: 1 if active, else 0. |
| `released` | string | Only on an `own_claim` OFF: `not_held` (the caller had no claim; nothing changed), `off` (it was the last claim; See-through is now off), `still_held` (another claim keeps it on). |

**Errors and notes**
- Negative `state` on enable: -1 GWorld not resolved (or the DLL is shutting down and refused the ON: the game was not changed, but other keys sent with it are stored); -2 no local pawn; -3 `LineTraceSingle` or `SetActorHiddenInGame` is not available in this game; -4 camera manager / camera location unavailable; -5 the game-thread hook is not active, so See-through refuses to run (`hook_active` in the reply shows the live hook state; a later enable retries the hook).
- Single-player only.

**Example**
```json
{"id": 21, "cmd": "seethrough_set", "enable": true, "count": 2}
```

### `seethrough_get_state`

Reads the See-through status. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | Result of the last worker tick: 0 OK, -1 GWorld not resolved, -2 no local pawn, -3 trace or hide function not available, -4 camera unavailable, -5 game-thread hook not active. |
| `active` | bool | The worker is engaged. |
| `hook_active` | bool | The game-thread hook is active right now (needed for See-through to run). |
| `has_target` | bool | Camera and pawn resolved on the last tick. |
| `hidden_count` | int | Number of actors currently hidden by See-through. |
| `hidden_actors` | array of hex string | Addresses of those actors (its length is `hidden_count`). |
| `pierce_count` | int | Current pierce depth (1-10). |
| `claims` | int | Number of owners (clients and CE) that turned it on and still hold a claim. |
| `ce_claimed` | bool | Cheat Engine's script record is one of the claims. |
| `you` | bool | The asking client holds one of the claims. |
| `restore_pending` | bool | Actors are still hidden after an OFF and are waiting for the game thread to show them again. |
| `restore_abandoned` | bool | Actors are still hidden after an OFF and the DLL gave up restoring them. |

**Errors and notes**
- `hidden_count` > 0 with `active` false means actors were left hidden; `restore_pending` and `restore_abandoned` say which case it is. Only a pending restore clears by itself; the next ON or OFF also restores them.

**Example**
```json
{"id": 22, "cmd": "seethrough_get_state"}
```

### `get_trainer_offsets`

Returns, as plain numbers, everything a standalone Cheat Engine Lua trainer needs to reach the player without the DLL: the pointer chain from `*GWorld` to the pawn, and the offsets of location, movement knobs, control rotation, movement mode, velocity and the GodMode protection bits. Must be called during normal gameplay (a live pawn). Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; negative = the chain, pawn or root component did not resolve (-1 not initialized, -2 no player controller, -3 no pawn, -4 a required property not resolved). Every other key is present only when `code` is 0. |
| `chain` | array of object | Hops from the value of `*GWorld` to the pawn pointer, in order. |
| `chain[].field` | string | Property name of the hop. |
| `chain[].offset` | int | Byte offset. |
| `chain[].deref` | bool | true: `addr = readQword(addr + offset)`; false: `addr = addr + offset`. |
| `pawn_to_root` | int | Offset of `APawn.RootComponent` (pointer, dereference). -1 when not resolved (all offsets below use -1 the same way). |
| `root_to_relloc` | int | Offset of `USceneComponent.RelativeLocation` (inline FVector) in the root component. |
| `fvector_width` | int | Total FVector size: 12 (float) or 24 (double, UE5 large world coordinates). |
| `pawn_to_cmc` | int | Offset of `CharacterMovement` (pointer) in the pawn. |
| `walk_speed_off` | int | Offset of `MaxWalkSpeed` in the movement component. |
| `gravity_off` | int | Offset of `GravityScale`. |
| `jump_off` | int | Offset of `JumpZVelocity`. |
| `ctrl_rot_off` | int | Offset of `AController.ControlRotation` (inline FRotator). |
| `ctrl_rot_size` | int | FRotator size: 12 or 24. |
| `pawn_to_controller` | int | Offset of `APawn.Controller` (pointer). |
| `move_mode_off` | int | Offset of `MovementMode` (1-byte enum) in the movement component. |
| `velocity_off` | int | Offset of `Velocity` (inline FVector) in the movement component. |
| `velocity_size` | int | Velocity FVector size: 12 or 24. |
| `god_bits` | array of object | Protection bools found on the pawn (`bCanBeDamaged` plus matched invincibility bools); empty when none resolved. |
| `god_bits[].name` | string | Property name. |
| `god_bits[].byte_offset` | int | Byte offset from the pawn base. |
| `god_bits[].mask` | int | Single-bit mask inside that byte. |
| `god_bits[].protect` | int | Bit value that means "protected": 0 for `bCanBeDamaged` and other "can take damage" flags, 1 for invincibility flags. |

**Example**
```json
{"id": 23, "cmd": "get_trainer_offsets"}
```

### `set_mouse_cursor`

Shows or hides the OS mouse cursor by writing the local player controller's `bShowMouseCursor` flag once. CHANGES the game (one raw bit write; not held). A game that sets the flag every tick may revert it, and a captured input mode can still hide the cursor.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `show` | bool | no (default true) | true = show the cursor, false = hide it. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = written. -1 no world (not initialized), -2 no local player controller, -4 the `bShowMouseCursor` property did not resolve or could not be read, -10 the write failed. |
| `state` | bool | The flag after the write (false when the write failed). |

**Example**
```json
{"id": 33, "cmd": "set_mouse_cursor", "show": true}
```

### `get_mouse_cursor`

Reads the local player controller's `bShowMouseCursor` flag. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = read. -1 no world (not initialized), -2 no local player controller, -4 the `bShowMouseCursor` property did not resolve or could not be read. |
| `state` | bool | true = cursor shown. Present only when `code` is 0. |

**Example**
```json
{"id": 34, "cmd": "get_mouse_cursor"}
```

-----

## 5.9 Teleport

The player's pose and camera, saved markers, and teleports.

### `teleport_get_pose`

Reads the local pawn's position and rotation, the current map name, and its live velocity and acceleration, with the owner and offset of each field. Read-only (when the pawn is attached to a vehicle or platform, it calls `K2_GetActorLocation` on the game thread to get world coordinates).

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; a negative teleport code (table below). Every other key is present only when `code` is 0. |
| `x` / `y` / `z` | number | Pawn location in unreal units (cm). |
| `pitch` / `yaw` / `roll` | number | Controller rotation in degrees. |
| `map` | string | Current world (map) object name. |
| `source` | string | `raw` = read from `RootComponent.RelativeLocation`; `invoke` = world location from `K2_GetActorLocation` (attached pawn). |
| `parent_relative` | bool | Present (true) only when the pawn is attached and the world read failed: `x`/`y`/`z` are then relative to the parent, NOT world coordinates. Do not save or teleport to them. |
| `pawn_addr` | hex string | The resolved pawn (`"0x0"` when none). |
| `loc_owner_addr` / `loc_field_offset` / `loc_field_name` | hex string / int / string | Root component, offset of the location field, and `"RelativeLocation"`. Present when resolved. |
| `rot_owner_addr` / `rot_field_offset` / `rot_field_name` | hex string / int / string | Controller, offset of the rotation field, and `"ControlRotation"`. Present when resolved. |
| `has_movement` | bool | The pawn has a `CharacterMovement` component. |
| `vel_x` / `vel_y` / `vel_z` | number | Velocity (cm/s). Present only when `has_movement`. |
| `acc_x` / `acc_y` / `acc_z` | number | Acceleration (cm/s^2). Present only when `has_movement`. |
| `speed` | number | Length of the velocity (cm/s). Present only when `has_movement`. |
| `vel_owner_addr` / `vel_field_offset` / `vel_field_name` | hex string / int / string | Movement component, offset of the velocity field, and `"Velocity"`. Present only when `has_movement` and resolved. |
| `acc_owner_addr` / `acc_field_offset` / `acc_field_name` | hex string / int / string | Movement component, offset of the acceleration field, and `"Acceleration"`. Present only when `has_movement` and resolved. |

**Errors and notes**
- Teleport codes, used by every `teleport_*` command, `get_trainer_offsets` and the mouse-cursor commands (a code is not an `ok: false` error): 0 OK; -1 DLL not initialized / GWorld unavailable; -2 local player controller not resolved; -3 no pawn (menu, cutscene, spectator); -4 a required property or function not resolved; -5 a game-thread call failed or timed out; -6 marker slot empty or slot index out of range; -7 recall refused, the marker was saved on another map; -8 the trace found no blocking hit; -9 mouse position unavailable and the center fallback is off; -10 the raw-write fallback failed; -16 refused, the stored or current pose is parent-relative, not world coordinates (nothing moved).

**Example**
```json
{"id": 24, "cmd": "teleport_get_pose"}
```

### `teleport_get_pov`

Reads the camera point of view (location, rotation, field of view) from the player camera manager, plus the pawn location for comparison. Read-only; the getters run on the game thread, so it answers -5 while the game thread is idle (menu, loading). There is no command to set the camera this way.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = OK; a negative teleport code (see `teleport_get_pose`). Every other key is present only when `code` is 0. |
| `camX` / `camY` / `camZ` | number | Camera world location (uu). |
| `pitch` / `yaw` / `roll` | number | Camera rotation (degrees). |
| `fov` | number | Field of view (degrees). |
| `hasPawn` | bool | A pawn location was read. |
| `pawnX` / `pawnY` / `pawnZ` | number | Pawn world location. Present only when `hasPawn`. |
| `source` | string | `invoke` = read through the camera getters; `raw` = read from the cached camera data. |
| `cam_owner_addr` | hex string | The camera manager object. Present when resolved. |
| `cam_loc_field_offset` / `cam_loc_field_name` | int / string | Offset of the cached location and `"CameraCachePrivate.POV.Location"`. Present with `cam_owner_addr` when resolved. |
| `cam_rot_field_offset` / `cam_rot_field_name` | int / string | Offset of the cached rotation and `"CameraCachePrivate.POV.Rotation"`. Present with `cam_owner_addr` when resolved. |
| `cam_fov_field_offset` / `cam_fov_field_name` | int / string | Offset of the cached FOV and `"CameraCachePrivate.POV.FOV"`. Present with `cam_owner_addr` when resolved. |

**Errors and notes**
- The offsets are measured from the camera manager; the fields are nested two struct levels deep (`CameraCachePrivate` -> `POV` -> leaf).

**Example**
```json
{"id": 25, "cmd": "teleport_get_pov"}
```

### `teleport_save_marker`

Saves the pawn's current pose and map name into a marker slot. Marker slots are 0, 1 and 2, kept in the DLL for the process lifetime. Does not move the pawn.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `slot` | int | yes (default -1, which is refused) | Marker slot 0-2. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = saved; a negative teleport code (see `teleport_get_pose`). |
| `slot` | int | The slot as sent. |
| `x` / `y` / `z` | number | Saved location. Present only when `code` is 0. |
| `pitch` / `yaw` / `roll` | number | Saved rotation. Present only when `code` is 0. |
| `map` | string | Map name saved with the marker. Present only when `code` is 0. |
| `parent_relative` | bool | Present when `code` is 0. true = the pose came from a parent-relative read; `teleport_recall_marker` will refuse this marker with -16. |

**Errors and notes**
- A slot outside 0-2 answers `code` -6.

**Example**
```json
{"id": 26, "cmd": "teleport_save_marker", "slot": 0}
```

### `teleport_recall_marker`

Teleports the pawn to a saved marker, or to an explicit pose when `x`, `y` and `z` are all sent. Before the jump the current pose is saved to the system "last" slot (see `teleport_recall_last`). CHANGES the game: moves the pawn with `K2_SetActorLocation` on the game thread (tier 1), or with a raw write of the location as a fallback (tier 2).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `slot` | int | marker form (default -1, which is refused) | Marker slot 0-2. Ignored in the explicit form. |
| `force` | bool | no (default false) | Marker form: teleport even when the marker was saved on another map. |
| `x` / `y` / `z` | number | explicit form: all three | Destination in world coordinates. Sending all three selects the explicit form, which skips the marker store and the map check. |
| `pitch` / `yaw` / `roll` | number | no (default 0.0) | Explicit form: rotation to apply. Rotation is applied only when `pitch` or `yaw` is present. |
| `keep_undo` | bool | no (default false) | Explicit form: do not update the "last" slot, so `teleport_recall_last` still returns to where the user last was. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = moved; a negative teleport code (see `teleport_get_pose`). |
| `tier` | int | 1 = moved by the engine call, 2 = moved by the raw-write fallback (the game may snap back), 0 = the pawn is not at the target: nothing moved, or (`code` 0) the calls ran and the game put the pawn back. An attached pawn (on a mount, in a vehicle) that no setter moves gives `code` -4 or -5, never a raw write. |
| `markerMap` | string | Only on `code` -7: the map the marker was saved on. |
| `map` | string | Only on `code` -7: the current map. |

**Errors and notes**
- Marker form refusals, in this order: -6 empty slot or slot out of range; -16 the marker was saved from a parent-relative read (also with `force`); -7 different map (send `force: true` to override). A refusal moves nothing and does not change the "last" slot.
- A jump that then fails (`code` -4, -5 or -10) and moved nothing does not change the "last" slot either; if a setter may have moved the pawn before it failed, or still may, the slot holds the pose before the jump. On an attached pawn a -5 is final: the move does not run later. On a free pawn a setter that timed out stays queued and runs when the game goes on.
- If only one or two of `x`, `y`, `z` are sent, the marker form is used.

**Example**
```json
{"id": 27, "cmd": "teleport_recall_marker", "slot": 0, "force": false}
```

### `teleport_recall_last`

Teleports back to the system "last" slot: the pose saved automatically right before the most recent jump made by `teleport_recall_marker`, `teleport_to_cursor` or `teleport_relative`. It does not update that slot, so repeated calls return to the same place. No map check. CHANGES the game (moves the pawn, game thread or raw write).

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = moved; -6 nothing has been saved yet; another negative teleport code (see `teleport_get_pose`). |
| `tier` | int | 1 = engine call, 2 = raw-write fallback, 0 = the pawn is not at the target: nothing moved, or (`code` 0) the game put it back. |

**Errors and notes**
- A jump whose starting pose could not be read in world coordinates does not update the slot, so it can be older than the most recent jump.

**Example**
```json
{"id": 28, "cmd": "teleport_recall_last"}
```

### `teleport_clear_marker`

Empties a marker slot. Does not touch the game.

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `slot` | int | yes (default -1, which is refused) | Marker slot 0-2. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = cleared (also when already empty); -6 slot out of range. |
| `slot` | int | The slot as sent. |

**Example**
```json
{"id": 29, "cmd": "teleport_clear_marker", "slot": 0}
```

### `teleport_get_markers`

Lists the three marker slots and the system "last" slot in one reply. Read-only.

**Request**

No keys beyond `id` and `cmd`.

**Response**

| Key | Type | Meaning |
|---|---|---|
| `markers` | array of object | Four entries: slots 0, 1, 2, then the "last" slot with `slot` -1. |
| `markers[].slot` | int | 0-2, or -1 for the "last" slot. |
| `markers[].valid` | bool | The slot holds a pose. The keys below are present only when true. |
| `markers[].x` / `.y` / `.z` | number | Saved location. |
| `markers[].pitch` / `.yaw` / `.roll` | number | Saved rotation. |
| `markers[].map` | string | Map name saved with the pose. |
| `markers[].parent_relative` | bool | Present (true) only when the pose came from a parent-relative read. |

**Errors and notes**
- There is no `code` key. The "last" slot is managed by the DLL; it cannot be saved or cleared, only recalled with `teleport_recall_last`.

**Example**
```json
{"id": 30, "cmd": "teleport_get_markers"}
```

### `teleport_to_cursor`

Teleports the pawn to the world point under the mouse cursor: it traces a ray from the cursor (or from the screen center as a fallback), up to 1 km, and moves the pawn to the hit point plus a height offset. The pose before the jump is saved to the "last" slot. CHANGES the game (traces and moves on the game thread; raw write as a fallback).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `zOffset` | number | no (default 100.0) | Added to the hit Z so the pawn does not spawn inside the ground (uu). |
| `channel` | int | no (default 0) | Raw trace channel index (`ETraceTypeQuery`); 0 is Visibility on stock projects. |
| `fallbackCenter` | bool | no (default true) | Use the screen center when the mouse position is unavailable. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = moved; a negative teleport code (see `teleport_get_pose`), notably -8 no hit, -9 no cursor and fallback off. |
| `tier` | int | 1 = engine call, 2 = raw-write fallback, 0 = the pawn is not at the target: nothing moved, or (`code` 0) the game put it back. |
| `usedCenter` | bool | The screen-center fallback was used. |
| `hitX` / `hitY` / `hitZ` | number | Hit point without `zOffset`. Present only when `code` is 0. |

**Example**
```json
{"id": 31, "cmd": "teleport_to_cursor", "zOffset": 100.0, "channel": 0, "fallbackCenter": true}
```

### `teleport_relative`

Moves the pawn along its facing direction by a distance (negative = backward). The pose before the jump is saved to the "last" slot. CHANGES the game (moves the pawn on the game thread; raw write as a fallback).

**Request**

| Key | Type | Required | Meaning |
|---|---|---|---|
| `distance` | number | no (default 0.0) | Distance in unreal units; negative moves backward. |
| `horizontal` | bool | no (default true) | true = move on the ground plane using yaw only, Z kept; false = full 3D forward vector including pitch. |

**Response**

| Key | Type | Meaning |
|---|---|---|
| `code` | int | 0 = moved; a negative teleport code (see `teleport_get_pose`); -16 = the current pose is parent-relative, nothing moved. |
| `tier` | int | 1 = engine call, 2 = raw-write fallback, 0 = the pawn is not at the target: nothing moved, or (`code` 0) the game put it back. |
| `x` / `y` / `z` | number | Pose read after the move. Present only when `code` is 0 and the re-read worked. |
| `pitch` / `yaw` / `roll` | number | Rotation read after the move. Same condition. |
| `landing_unknown` | bool | Present (true) when `code` is 0 but the pose could not be re-read in world coordinates after the move. The move happened; the landing position is unknown. |

**Example**
```json
{"id": 32, "cmd": "teleport_relative", "distance": 500.0, "horizontal": true}
```
