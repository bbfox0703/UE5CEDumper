namespace UE5DumpUI;

/// <summary>
/// Centralized constants for the UI application.
/// </summary>
public static class Constants
{
    // Named Pipe
    // [PIPE-PER-PROCESS-2026-11-06] Each game process serves \\.\pipe\UE5DumpBfx_<its pid> (Core/PipeTargets builds and
    // parses the name), so the UI names the game it connects to: with one shared name a client would land on whichever
    // game listened first, and the two lanes could reach different games.
    public const string PipeNamePrefix = "UE5DumpBfx_";
    /// <summary>The one name every DLL served before the per-process name. A game whose DLL predates it (typically a
    /// proxy left in its folder) still serves this; the UI never connects to it and says why.</summary>
    public const string LegacyPipeName = "UE5DumpBfx";
    // [PIPE-PER-PROCESS-2026-11-06] The DLL's at-capacity pipe-log line and the holders it carries, read when
    // every connection is taken: Grimoire.h's PIPE_AT_CAPACITY_TEXT / PIPE_HOLDERS_TOKEN / PIPE_HOLDERS_MORE_TOKEN /
    // PIPE_SLOT_FREED_TEXT, pinned equal by PipePerProcessSourceTests.
    public const string PipeAtCapacityText = "pipe instances in use";
    public const string PipeHoldersToken = " holders=";
    public const string PipeHoldersMoreToken = " more=";
    public const string PipeSlotFreedText = "slot freed";

    // ── Hold names: the DLL's own words for what get_holds lists (Grimoire.h), matched whole and ordinally ──
    // ⛔ DO NOT LOCALIZE. [MCP-WRITE-GRANTS-2026-11-14] PipePerProcessSourceTests pins each to Grimoire.h.
    public const string HoldGodMode = "god_mode";
    public const string HoldForegroundLock = "foreground_lock";
    public const string HoldGravityDirection = "gravity_direction";
    public const string HoldFly = "fly";
    public const string HoldDebugCamera = "debug_camera";
    /// <summary>A movement knob's hold is this plus the knob (walk_speed, gravity, jump).</summary>
    public const string HoldMovementPrefix = "movement:";
    /// <summary>A time-dilation lane's hold is this plus the lane (global, pawn).</summary>
    public const string HoldTimePrefix = "time:";
    /// <summary>A force-field job's hold is this plus the class and field as the client sent them, joined by
    /// <see cref="HoldForceFieldSeparator"/>.</summary>
    public const string HoldForceFieldPrefix = "force_field:";
    public const string HoldForceFieldSeparator = "::";
    /// <summary>The holder kinds get_holds names.</summary>
    public const string HoldKindCe = "ce";
    public const string HoldKindClient = "client";
    public const string HoldKindNone = "none";
    /// <summary>The first DLL build that answers get_holds, which says who holds each hold.</summary>
    public const int HoldsMinDllBuild = 3704;
    /// <summary>[RESCAN-DECOY-REINIT] The first DLL build whose Extra Scan replaces a published GObjects that reads no
    /// objects. An older one answers "all pointers found", so the panel does not offer it there.</summary>
    public const int RescanReplaceMinDllBuild = 3775;

    // ── apply_rescan's gobjects_outcome (Genau::RescanApplyName / ReplaceOutcomeName) ── ⛔ DO NOT LOCALIZE ──────────
    /// <summary>GObjects was 0 and the job's first hit is published.</summary>
    public const string RescanOutcomeFilled = "filled";
    /// <summary>A GObjects that read no objects was replaced by the largest named candidate.</summary>
    public const string RescanOutcomeReplaced = "replaced";
    /// <summary>The published GObjects reads objects now; it was re-initialised where it is.</summary>
    public const string RescanOutcomeReinitInPlace = "reinit_in_place";
    /// <summary>No candidate reads objects whose head resolves names: GObjects is unchanged.</summary>
    public const string RescanOutcomeNoneQualified = "none_qualified";

    // ── Protocol text: other programs' WORDS, matched by these openings ─────────────────────────────────
    // ⛔ DO NOT LOCALIZE, and never move these into en.axaml. [I18N-READINESS-2026-11-04]
    // A branch below tells another program's reply apart by its text, because that reply carries no code. The words
    // are the other side's: translated, the match stops and the branch silently takes its other arm. ProtocolTextTests
    // pins the DLL's three to the source that sends them. A proxy DLL left in a game folder outlives a UI upgrade, so
    // even once the DLL sends codes these stay as the fallback for the older one.

    /// <summary>The DLL's reply to a command it does not know (Fern's dispatcher): an older DLL, typically a proxy
    /// left in a game folder.</summary>
    public const string DllErrorUnknownCommand = "Unknown command";
    /// <summary>invoke_function's opening when the class has no such function (Renge::FunctionNotFoundText).</summary>
    public const string DllErrorFunctionNotFound = "Function not found";
    /// <summary>invoke_function's opening when a class name resolved to nothing (Renge::InstanceNotFoundText).</summary>
    public const string DllErrorNoInstanceFound = "No instance found";
    /// <summary>The AOBMaker plugin's reply to a message type it predates.</summary>
    public const string AobMakerErrorUnknownType = "Unknown type";
    /// <summary>Windows' English sharing-violation message: matched only AFTER the HResult check, as its fallback. A
    /// localized Windows never says it, which is why the HResult comes first.</summary>
    public const string WindowsIoBeingUsed = "being used";

    // ── MCP server mode (`UE5DumpUI.exe --mcp`) ─────────────────────────────────────────────────────────
    // [PIPE-PER-PROCESS-2026-11-06] A stdio Model Context Protocol server for an AI client, branched in
    // Program.Main before the single-instance mutex. ⛔ DO NOT LOCALIZE: these are protocol words the client matches.
    /// <summary>The command-line switch that starts the MCP server instead of the window.</summary>
    public const string McpSwitch = "--mcp";
    /// <summary>The server's name in <c>serverInfo</c>: what a client shows, not what it registers it under.</summary>
    public const string McpServerName = "ue5cedumper";
    public const string McpServerTitle = "UE5CEDumper";
    /// <summary>The handshake revision answered when the client asks for one this server does not speak; the newest
    /// of <see cref="McpProtocolVersions"/>. 2026-07-28 removed the handshake, and this server answers its
    /// <c>server/discover</c> with an error, which Claude Code documents as its fallback to the handshake.</summary>
    public const string McpLatestProtocolVersion = "2025-11-25";
    /// <summary>Handshake revisions this server speaks; a client's request for one of them is echoed back.</summary>
    public static readonly string[] McpProtocolVersions = ["2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"];
    /// <summary>The MCP process's log: one file per process (several AI sessions run their own), in the UI's log
    /// folder, aged out by the same <see cref="LogMaxAgeDays"/> sweep.</summary>
    public const string McpLogFilePrefix = "mcp-";
    /// <summary>The tool-definition <c>_meta</c> key Claude Code reads to ask before every call of a tool, in every
    /// permission mode, an allow rule notwithstanding (Claude Code 2.1.246 and later). Which tools carry it depends on
    /// the host's decision (<see cref="Mcp.McpGrants.IsMarked"/>).</summary>
    public const string McpRequiresInteractionKey = "anthropic/requiresUserInteraction";
    /// <summary>The first DLL build the write tools may change a game through: the first that both records who holds
    /// each hold (if_free, get_holds) and keeps the user's undo point on an AI's teleport (keep_undo). An older DLL
    /// ignores those keys and would let a write replace what the user holds, so the write tools refuse it.</summary>
    public const int McpMinDllBuildForWrites = 3705;
    /// <summary>The first DLL build a raw write (write_mem) or an invoke may go through: write_mem refuses
    /// code and read-only pages and honours expect, and the invoke queue records owners, refuses an if_free invoke beside another
    /// client's and drops a departed session's. An older DLL would patch code and queue the AI's call beside the user's.
    /// The same build stops the debug camera's queued ON from coming on ownerless.</summary>
    public const int McpMinDllBuildForRawWrites = 3706;
    /// <summary>The first DLL build whose seethrough_set takes own_claim: an OFF that drops only the caller's claim
    /// ([MCP-WRITE-GRANTS-2026-11-14]). An older DLL ignores the key and runs an explicit OFF, which drops every claim,
    /// the user's and CE's too, so the AI's See-through OFF is refused there.</summary>
    public const int McpMinDllBuildForOwnClaim = 3714;
    /// <summary>The first DLL build an invoke grant may call through ([MCP-WRITE-GRANTS-2026-11-14]): its
    /// invoke_function checks a call under a grant (grant, expect_func_full) against the function the grant names, its
    /// parameters and a template. An older DLL ignores both keys and would run whatever function it resolves.</summary>
    public const int McpMinDllBuildForInvokeGrants = 3717;
    /// <summary>The first DLL build a field grant may write through ([MCP-WRITE-GRANTS-2026-11-14]): its
    /// get_object names the template verdict (template), so write_field can refuse a class default and an archetype. An
    /// older DLL sends no verdict, and an archetype is named like any component.</summary>
    public const int McpMinDllBuildForFieldWrites = 3718;
    /// <summary>The switch that runs the exe as a Claude Code PreToolUse hook instead: it reads the hook's input on stdin
    /// and refuses a subagent's or workflow agent's write or grant ([MCP-WRITE-GRANTS-2026-11-14]).</summary>
    public const string McpAgentGuardSwitch = "--mcp-agent-guard";
    /// <summary>The <c>--writes=</c> switch after --mcp. Written into one host's own registration, it opens writes to
    /// that host only ([MCP-WRITE-GRANTS-2026-11-14]); any other value stops the server before it serves.</summary>
    public const string McpWritesArgPrefix = "--writes=";
    /// <summary>Grants for a host other than Claude Code. On a host that never asks, the AI then grants itself.</summary>
    public const string McpWritesAnyHost = "any-host";
    /// <summary>No write and no grant tool on any host.</summary>
    public const string McpWritesOff = "off";
    /// <summary>The <c>clientInfo.name</c> Claude Code sends in initialize, compared ordinally: the only host whose
    /// approval prompt this server knows how to rely on ([MCP-WRITE-GRANTS-2026-11-14]).</summary>
    public const string McpClaudeCodeClientName = "claude-code";
    /// <summary>The first Claude Code whose approval prompt for a marked tool has no "don't ask again": below it one
    /// such click on a grant tool would make every later grant silent, so an older or unparseable version gets every
    /// write marked per call instead of grants.</summary>
    public static readonly Version McpClaudeCodeMinVersion = new(2, 1, 246);
    /// <summary>The grant tools. Claude Code's prompt shows only a tool's name, so each name states what
    /// it unlocks; refusals and the server's instructions quote these, so the model asks for the exact grant.</summary>
    public const string McpGrantToolToggles = "grant_god_mode_camera_cursor_time_see_through_foreground";
    public const string McpGrantToolMovement = "grant_movement_fly_teleport_may_kill_or_lose_pawn";
    /// <summary>The invoke grant: one UFunction, named by its function and class arguments, which the prompt shows.
    /// </summary>
    public const string McpGrantToolInvoke = "grant_invoke_one_function_any_object_and_args";
    /// <summary>The tool that calls a function an invoke grant names, without a prompt per call.</summary>
    public const string McpInvokeGrantedTool = "write_invoke_granted_function";
    /// <summary>The field grant: one field of one class, on every instance of it and its subclasses.</summary>
    public const string McpGrantToolField = "grant_write_field_one_property_every_instance";
    /// <summary>The tool that writes a field a field grant names, without a prompt per call.</summary>
    public const string McpFieldGrantedTool = "write_field";
    // The ranges an AI's gameplay values must lie in: the UI's own, refused outside rather than clamped, because the
    // DLL clamps several silently and allows more than the UI for two (time dilation, jump).
    /// <summary>The world time-dilation slider's ceiling (TeleportPanel); the DLL's TIME_DILATION_MAX is 100.</summary>
    public const double McpWorldTimeDilationMax = 3.0;
    /// <summary>The pawn time-dilation slider's ceiling.</summary>
    public const double McpPawnTimeDilationMax = 10.0;
    /// <summary>The walk-speed and gravity multipliers: the DLL's MOVE_MULT_MIN / MOVE_MULT_MAX and the UI's sliders.
    /// </summary>
    public const double McpMoveMultiplierMin = 0.1;
    public const double McpMoveMultiplierMax = 10.0;
    /// <summary>The jump knob's multiplier is velocity, and the UI's slider is height, 10% to 30x: velocity is the
    /// square root. Kept exact, never as a rounded 0.316 / 5.48, which would refuse the edge itself.</summary>
    public static readonly double McpJumpVelocityMin = Math.Sqrt(0.1);
    public static readonly double McpJumpVelocityMax = Math.Sqrt(30.0);
    /// <summary>Fly's speed in uu/s: the DLL's FLY_SPEED_MIN / FLY_SPEED_MAX and the UI's slider.</summary>
    public const double McpFlySpeedMin = 50.0;
    public const double McpFlySpeedMax = 20000.0;
    /// <summary>See-through's pierce count: the DLL's SCHLACHT_PIERCE_MAX and the UI's box.</summary>
    public const int McpSeeThroughCountMax = 10;

    /// <summary>[LIVEFUNCS-UI-SNAP-MEMORY] The most a Call Trace load holds of decoded parameter values, after sharing what
    /// recurs. Past it the oldest calls keep only their raw bytes. A large struct's decoded copy weighs some 27 times its
    /// raw bytes, so without it the largest snapshot buffer could take gigabytes.</summary>
    public const int SnapDecodedBudgetMb = 256;
    /// <summary>The sentence each grant tool requires as <c>scope_ack</c>, its schema's one allowed value. Claude Code's
    /// prompt shows a call's arguments in full, so the user approves these words, not the model's own.
    /// </summary>
    public const string McpGrantAckToggles =
        "The user asked for this. Until this game run or this session ends, the AI may turn on and off: god mode, "
        + "the debug camera, the mouse cursor, time dilation, See-through, Keep Foreground.";
    public const string McpGrantAckMovement =
        "The user asked for this. Until this game run or this session ends, the AI may change movement, gravity "
        + "direction and Fly, and teleport the player. This may kill or lose the pawn; a teleport is not undone.";
    public const string McpGrantAckField =
        "The user asked for this. Until this game run or this session ends, the AI may write the one field named here "
        + "on every instance of this class and its subclasses (NPCs included), with any value its type allows, without "
        + "asking again. A value can still crash the game.";
    public const string McpGrantAckInvoke =
        "The user asked for this. Until this game run or this session ends, the AI may call the one UFunction named "
        + "here, on any object (NPCs included), with any arguments, without asking again.";

    // Application
    public const string AppName = "UE5DumpUI";
    public const string MutexName = "Global\\UE5DumpUI_SingleInstance";
    public const string AppVersion = "1.0.0";

    // Logging — category-routed to separate files
    public const string LogFolderName = "UE5CEDumper";

    /// <summary>
    /// Breadcrumb file naming the folder that holds UE5Dumper.dll, so
    /// scripts/UE5CEDumper.CT can find the DLL when Cheat Engine gives it nothing
    /// to infer from. Lives at the %LOCALAPPDATA%\UE5CEDumper ROOT, deliberately
    /// NOT under Logs\ — the retention sweep walks only the Logs directory and
    /// globs only *.log, so this is outside it on both counts.
    /// </summary>
    public const string DllPathBreadcrumbFile = "dll-path.txt";
    public const string LogSubFolder = "Logs";
    public const string LogSubfolderName = "UE5DumpUI";      // UI module subfolder under Logs/
    public const string MirrorLogPrefix = "ui";               // Prefix for mirror files in game folders
    // Retention is by AGE (LogMaxAgeDays), not by generation count. The previous
    // session's -0.log is archived to -YYYYMMDD-HHMMSS.log and aged out from there;
    // a file count cannot express "keep N days" because rotation runs on every
    // startup. Matches Grimoire::LOG_RETENTION_DAYS on the DLL side.
    public const long LogMaxSizeBytes = 8 * 1024 * 1024;     // 8MB per file

    // Per-process mirror logging.
    //
    // There is deliberately NO folder-COUNT cap here. The comment above is the whole
    // policy, and a count cap would contradict it: a per-process folder is named after the
    // GAME, so the count is "distinct games played in the window" and cannot run away,
    // while an eviction would be recursive and take the DLL's log categories with it —
    // files Sein.cpp's age-only sweep deliberately keeps.
    public const int LogMaxAgeDays = 21;               // Keep this in sync with Grimoire::LOG_RETENTION_DAYS

    // ---- Log compression (compact /C /EXE:LZX, in place) -------------------------
    //
    // Retention bounds the AGE of the log corpus, not its SIZE, and archived logs compress
    // well under LZX. Compression leaves LastWriteTime untouched — which is why
    // PruneAgedLogs needs no change. Numbers + traps: docs/log-compression-eval.md.
    //
    // Size floor: the many small files hold a negligible share of the bytes, so
    // compressing them is work for almost nothing.
    public const long LogCompressMinSizeBytes = 4096;

    // Idle window for the MANUAL button: don't touch a file something may still be
    // appending to. The -0.log name guard is the real protection; this covers the
    // DLL-written per-game categories whose names the UI does not know.
    public const int LogCompressMinIdleHours = 1;

    // Extra idle time a `<cat>-0.log` must have before it counts as finished — applied on
    // BOTH triggers, on top of the ordinary idle window.
    //
    // `-0.log` is a SLOT NAME, not a liveness fact: a game last played 13 days ago still
    // owns a walk-0.log that nothing will ever append to again. Excluding those outright
    // would be stricter than LoggingService.PurgeOrphanedLogs, which passes a live-name set
    // only for the UI's own folder and sweeps every GAME folder on age alone — it would
    // refuse to COMPRESS files the same subsystem is willing to DELETE, and that set only
    // grows, one final log per game ever tested.
    //
    // Compressing them is durable: Sein archives a `-0.log` by RENAME on the next
    // injection, and a rename preserves LZX. A game that really is running keeps its
    // log's mtime fresh, and the file lock is the backstop if it somehow does not.
    public const int LogCompressLiveFileMinAgeDays = 7;

    // Age floor for the AUTOMATIC startup sweep (opt-in, default OFF). Deliberately longer
    // than the manual window: an unattended pass should only ever touch logs that are
    // plainly historical, and a log you might still be reading about yesterday's session
    // is not.
    public const int LogAutoCompressMinAgeDays = 7;

    // compact.exe batching. The CHARACTER budget is the binding one — Windows caps a
    // command line at 32,767 and these paths are long (a per-game folder is named after
    // the game EXE). Set well under the cap; overflowing fails a whole batch.
    public const int LogCompressBatchSize = 40;

    // ── Invoke result codes ─────────────────────────────────────────────────
    // invoke_function / UE5_CallProcessEvent result -5: the wait for the game-thread dispatch
    // ended -- it TIMED OUT, or a shutdown cut it short on a stalled game thread -- and the
    // request STAYS QUEUED: it will still execute when the game thread next drains (dll/src/Stark.cpp,
    // EnqueueInvoke's timeout path; Fern leaks the FString buffers for exactly that reason).
    // So never "resend on failure" for it: that runs the call twice.
    // [W3-CONSOLE-REINVOKE]
    public const int InvokeDispatchTimeoutResult = -5;

    // invoke_function's `instance_pick`: how the DLL chose the object for a class name (Aura::UserPickWire, plus
    // "address" when the caller sent one). [FINDINSTANCE-SUBSTRING-USERFACING]
    public const string InvokePickLive = "live";
    public const string InvokePickAddress = "address";
    public const string InvokePickDebugCameraOwned = "debug_camera_owned";
    public const string InvokePickClassDefault = "class_default";
    public const string InvokePickPartialName = "partial_name";
    public const string InvokePickPartialNameDefault = "partial_name_default";

    // find_live_instance's `pick` when it has nothing to open, and the UI's own mark for the exact-name answer a DLL
    // older than the command gives. [MAINWINDOW-NAVIGATE-EXACT-NAME]
    public const string LiveLookupPickNone = "none";
    public const string LiveLookupPickLegacy = "legacy";

    // invoke_function's `instance_template` (Aura::TemplateKindWire): a class-default object, or another template.
    // [INVOKE-NONSTATIC-ON-CDO]
    public const string InvokeTemplateClassDefault = "class_default";
    public const string InvokeTemplateSubobject = "template";

    // set_debug_camera's `state` -5: the ToggleDebugCamera call TIMED OUT on the game thread and STAYS QUEUED. The two
    // directions differ. A queued ON will run: not a failure, so say "queued, do not press again", because a second
    // Force ON queues a second toggle [W3-DEBUGCAM-QUEUED]. A queued OFF does not turn the camera off on stock UE
    // 4.18-5.7 (DebugCameraText says why), so the camera stays on: say it did not complete, and Force OFF /
    // untick again once the game responds [DEBUGCAM-QUEUED-OFF-NOESCALATE]. Same number as the dispatch timeout it
    // passes through (Stark::StatefulToggleFailure).
    public const int DebugCameraToggleQueuedResult = InvokeDispatchTimeoutResult;

    // [DBGCAM-OFF-OVER-QUEUED-ON] set_debug_camera's `state` -6 (Stark::kToggleBlockedByQueued): NOT SENT, because an earlier
    // toggle of the other direction is still queued and the state the DLL would read predates it. Not a queued toggle of
    // the caller's own direction, so it is never read as -5: send it again once the game responds.
    public const int DebugCameraToggleBlockedResult = -6;

    // [DEBUGCAM-FORCEON-CDO] set_debug_camera's `state` -17 (Mimic::DBGCAM_ERR_NO_LIVE_CHEATMANAGER): a Force ON NOT SENT,
    // because no CheatManager is live and ToggleDebugCamera does nothing on its class default object. The DLL read the
    // camera OFF ("already ON" answers first), so the badge reads OFF, not Unknown.
    public const int DebugCameraNoLiveCheatManagerResult = -17;

    // ── Movement result codes (Laufen) ──────────────────────────────────────
    // set_gravity_direction's `state` carries Laufen::MoveResult (dll/src/Laufen.h). -4, MR_ERR_REFLECT,
    // is what a pre-5.3 engine returns: the CMC exists but has no reflected GravityDirection. It is NOT
    // only that -- ResolveCtx returns it when the pawn / CMC class lookup fails, SetGravityDirection when
    // the vector read fails or a component is not a finite number -- so the UI states the pre-5.3 verdict only when a fresh read ALSO shows a
    // live CMC without the field. -3 (no pawn), -5 (no CharacterMovement) and -1 (not initialised) are
    // transient: a menu, a loading screen, a vehicle pawn. [W2-GRAVDIR-VERDICT]
    public const int LaufenErrReflect = -4;

    // A `state` of -10 from a movement knob, a time lever or God Mode (MR_ / TR_ / PR_ERR_WRITE in the DLL): the raw write
    // failed AFTER the override was latched active, and the worker re-writes it every tick. The override is held, not
    // refused, so a CE row ticked into it stays ticked and unticking is what releases it.
    // [DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]
    public const int OverrideHeldWriteFailedResult = -10;

    // A `state` of -1 from a movement knob or a time lever (MR_ / TR_ERR_NOT_INIT): the DLL has no world yet, or it is
    // shutting down and starts nothing new.
    public const int OverrideNotReadyResult = -1;

    public const int LogCompressMaxArgChars = 24000;

    // Leftover-proxy cleanup reports (Reports/leftover-proxies-<stamp>.txt).
    //
    // AGE, not a generation count, for the same reason the logs above use age — and the flaw is the
    // same one, just driven by clicks instead of launches: comparing before/after can produce several
    // reports in one session, and "keep the last 5" would then evict a genuinely older useful one
    // regardless of its date.
    //
    // Longer than the log window on purpose: a report is the record of a DESTRUCTIVE action, which is
    // exactly the thing someone comes back to look at. Pruned when a new report is written rather than
    // at startup (these are user-initiated artefacts, so a launch that never touches the feature must
    // not silently delete anything), and the NEWEST report is never pruned whatever its age.
    public const int ReportMaxAgeDays = 30;

    // Log category names
    public const string LogCatInit = "init";
    public const string LogCatPipe = "pipe";
    public const string LogCatView = "view";

    // ---- Crash diagnostics -------------------------------------------------
    //
    // Single-file crash report at the %LOCALAPPDATA%\UE5CEDumper ROOT (not under
    // Logs\ — the retention sweep walks only that folder and globs only *.log).
    // Under Native AOT this is the ONLY diagnostic surface for a fault that kills
    // the process before, or instead of, anything reaching the normal log files.
    public const string CrashLogFileName = "crash.log";

    // Above this uptime, a crash report still claiming the "Startup" phase is
    // reporting a STALE marker rather than a real startup failure — no startup of
    // this app takes a minute. CrashReportFormatter.Headline says so explicitly
    // instead of repeating the phase, so a crash deep into a session is not filed
    // as a startup crash [PASTECRASH-2026-08-18].
    public const int CrashStartupPhaseMaxSeconds = 60;

    // Pipe Communication
    public const int PipeConnectTimeoutMs = 5000;
    public const int DefaultPageSize = 200;

    // Hard timeout for Live Walker refresh / walk calls. If the DLL hangs on a
    // destroyed object (e.g. garbage FField chain from recycled memory), this
    // guarantees the UI unblocks instead of spinning IsLoading forever.
    public const int LiveWalkerRefreshTimeoutMs = 10000;

    // Object Tree
    public const int ObjectTreePageSize = 2000;     // Batch size for loading all objects
    public const int ObjectTreeMaxDisplay = 5000;   // Max items shown in FilteredNodes ListBox
    // Server-side cap for the top Search box (search_objects). Matches ObjectTreeMaxDisplay
    // so every returned row can display; the server reports Truncated when more matches
    // exist (the UI then points at Reload + bottom filter for the whole pool).
    public const int ObjectTreeSearchCap = 5000;

    // Objects-per-page when walking the FULL GObjects pool via GetObjectListAsync
    // (SDK / USMAP / symbol / dump-all exports). Distinct from ObjectTreePageSize
    // (2000) — the exporters page in larger 5000-object batches.
    public const int GObjectsWalkPageSize = 5000;

    // Most objects the Invoke dialog's object picker lists.
    public const int InstancePickerRows = 500;

    // Live Walker preview
    public const int DefaultPreviewLimit = 2;       // Struct sub-fields in preview (0-6)

    // Live Walker auto-refresh
    public const int DefaultAutoRefreshIntervalSec = 10;
    public const int MinAutoRefreshIntervalSec = 6;
    public const int AutoRefreshBenchmarkBufferSec = 5; // Extra seconds added to benchmarked duration

    // AOB Usage Tracking
    public const string AobUsageFilePrefix = "UE5CEDumper";

    // The experimental features' settings (IExperimentalGate; the opt-in is the
    // System-tab credit checkbox). Persisted under %LOCALAPPDATA%\UE5CEDumper.
    public const string ExperimentalSettingsFile = "experimental.json";

    // [MCP-WRITE-GRANTS-2026-11-14] The "Block AI writes" switch and its revoke stamp (Models.AiWriteBlockSettings).
    // Written by the window, read by every MCP server on every call that would change the game.
    public const string AiWriteBlockFile = "ai-writes.json";

    // Global panel/Live-Walker OPTIONS (stable user preferences — export toggles,
    // scan/search behaviour, formats, limits). Persisted under %LOCALAPPDATA%\UE5CEDumper.
    public const string UiOptionsFile = "ui-options.json";

    // Per-game Live-Walker bookmarks — one file per game, bookmarks.<pe_hash>.json
    // under %LOCALAPPDATA%\UE5CEDumper\Bookmarks (same per-game convention as the
    // snapshot DB). See BookmarkSubFolder.
    public const string BookmarkFilePrefix = "bookmarks";

    // Number of Live-Walker bookmark slots.
    public const int BookmarkSlotCount = 8;

    // Per-game Teleport coordinate library — teleport-coords.<module>.json under
    // %LOCALAPPDATA%\UE5CEDumper\TeleportCoords\. Keyed by the EXE MODULE NAME, not the
    // PE hash: bookmarks store offsets and should die on a game patch, but a
    // hand-curated coordinate list must survive one. See
    // docs/teleport-coord-library-spec.md D1.
    //
    // A per-game family, so it has its own subfolder beside Snapshots\ and Bookmarks\:
    // the App-data layout rule keeps the root for files that are app-wide and FIXED IN
    // NUMBER, and this one grows by up to four files per game forever
    // (.json + .bak + .preimport.bak + .preclear.bak). AppDataFolderMaintenance moves
    // anything left at the root on first use, per game, as a GROUP.
    public const string CoordLibraryFilePrefix = "teleport-coords";
    public const string CoordLibrarySubFolder  = "TeleportCoords";

    // Soft warning threshold for a CE-Lua export (CE's AA-script EDITOR gets
    // sluggish long before the pipe does: 4000 entries is ~480 KB, ~4.6% of the
    // verified 10 MiB cap). Not a hard cap.
    public const int CoordLibraryExportWarnCount = 2000;

    // Experimental Snapshot store — per-game SQLite DB under
    // %LOCALAPPDATA%\UE5CEDumper\Snapshots, named snapshots.<pe_hash>.db so each
    // game's snapshots stay isolated (no cross-game mixing / growth / corruption).
    // See SnapshotSubFolder.
    public const string SnapshotDbPrefix = "snapshots";

    // ---- Per-game data SUBFOLDERS under %LOCALAPPDATA%\UE5CEDumper ----------------
    //
    // Not at the folder ROOT: these families' count grows without bound — one set per
    // game, and a new PE hash on every game patch — so there they would bury the handful
    // of app-wide files (dll-path.txt,
    // experimental.json, ai-writes.json, ui-options.json, teleport-hotkeys.txt, window-state.txt,
    // UE5CEDumper.{COMPUTERNAME}.json — the per-machine hint cache, see
    // dll/src/Grimoire.h) that someone actually has to find by hand.
    //
    // Sibling folders of Logs\ and Reports\, PascalCase to match them. Files left at
    // the root are MOVED here once, at first use, by
    // Services.AppDataFolderMaintenance — see that file for why a game's files move as
    // a GROUP (a .db that arrives without its -wal has silently lost every transaction
    // the WAL held).
    //
    // Same folder scheme, DIFFERENT retention: Snapshots\ is swept at DataMaxAgeDays,
    // Bookmarks\ is never swept. See DataMaxAgeDays for why.
    public const string SnapshotSubFolder = "Snapshots";
    public const string BookmarkSubFolder = "Bookmarks";

    // Age-out window for the SNAPSHOT folder only. Same 21 days as LogMaxAgeDays, and by
    // AGE for the same reason a file count could not express the policy — but a SEPARATE
    // constant on purpose: this is user data, not logs, so the two windows must be free
    // to diverge without one silently dragging the other along.
    //
    // BOOKMARKS ARE DELIBERATELY EXEMPT — BookmarkStore passes maxAgeDays: 0. A snapshot DB
    // is a regenerable multi-GB capture, which is what makes a disk-reclaiming sweep worth
    // its risk; a bookmark file is a few KB of hand-placed navigation nobody can replay
    // their way back to. Same folder scheme, deliberately different retention.
    //
    // "Unused" is honest rather than "unmodified", but NOT via last-access time: NTFS
    // last-access updates are on by default here (fsutil DisableLastAccess = 2), so AV /
    // backup / indexer reads keep every file looking like today and the sweep would never
    // fire. Instead SnapshotStore RECORDS use — AppDataFolderMaintenance.TouchUsed stamps
    // the write time when a game becomes active — so connecting to a game resets its
    // window even in a session that never opens the Snapshot tab. Aged out per GAME, not
    // per file: the newest timestamp in a game's set governs the whole set, so a
    // 30-day-old denylist sibling never outlives (or drags down) the .db it belongs to.
    public const int DataMaxAgeDays = 21;
    // Objects streamed per snapshot_chunk pipe round-trip. 8192, for two reasons on huge
    // games (hundreds of thousands of objects):
    //   (a) fewer pipe round-trips + SQLite write transactions;
    //   (b) the DLL parallelizes each chunk's object walk, and ScanThreadCount only
    //       engages worker threads at >= 8192 work items — so a full chunk runs
    //       multi-threaded (a single-threaded walk is the bottleneck).
    // Safe: byte-mode pipe (no message cap) + StreamReader.ReadLineAsync accumulates
    // any size. See the "Snapshot capture too slow on huge games" item in docs/todo.md.
    public const int SnapshotChunkSize = 8192;

    /// <summary>The most elements a snapshot keeps of one array, map or set. Sent with each chunk, and named in the note
    /// that says some were longer.</summary>
    public const int SnapshotArrayCap = 256;

    // Snapshot Diff / SPC / Group / Value snapshot-query row cap. Shared by the
    // model defaults (SpcQuery.MaxRows, SnapshotDiffFilter.MaxRows, group MaxResults,
    // ValueSearchUiOptions.MaxResults) AND the SnapshotStore `x > 0 ? x : N` fallbacks
    // so a single number governs the cap everywhere.
    public const int DefaultMaxQueryRows = 50000;

    // [W1-PARTIAL-MARK] snapshots.partial_reason tokens -- WHY a kept capture is partial; "" = complete.
    // PERSISTED, so never rename one. A separate marker from is_usable on purpose: is_usable=0 would
    // auto-delete the partial the cap / low-disk stop deliberately keeps (DeleteUnusableSnapshotsAsync).
    public const string SnapshotPartialCap     = "cap";       // stopped at the max-dataset cap
    public const string SnapshotPartialDiskLow = "disklow";   // stopped on low disk mid-capture

    // Live DLL value/group scan candidate cap (the DLL session's max returned rows).
    // Intentionally a SEPARATE constant from DefaultMaxQueryRows even though the value
    // matches — different subsystem (in-game scan session vs. snapshot-DB query).
    public const int ScanSessionMaxResults = 50000;

    // The Value Search Max box's ceiling (its NumericUpDown Maximum, which a test keeps equal to this). The group
    // First Scan's truncation note offers raising Max only while it is below this, where the box can still go higher.
    public const int ScanSessionMaxResultsCeiling = 1000000;

    // Value/group scan begin deadline in ms (Value Search "Timeout" slider default).
    // Also the sentinel the wire-shape code compares against to omit the field when
    // the user hasn't overridden it. Mirrors the DLL's 15000 ms scan default.
    /// <summary>Leaves kept PER SLOT per object in a group scan (DLL `per_slot_cap`).
    /// NOT a performance knob: this list is what a later Changed/Decreased refine
    /// re-reads, and leaves arrive base-class-first, so too small a value silently hides
    /// a derived class's own fields — at a cap of 8, every AActor would keep only
    /// PrimaryActorTick/CustomTimeDilation and a Changed refine would prune everything.
    /// The DLL owns the clamp band; these mirror it so the UI can validate locally.</summary>
    public const int GroupPerSlotCap    = 256;
    public const int GroupPerSlotCapMin = 8;
    public const int GroupPerSlotCapMax = 4096;

    public const int ScanSessionDeadlineMs = 15000;

    // Server-side paging window for scan begin / refine / query. Distinct from
    // DefaultPageSize (200) — the scan session pages in 1000-row windows.
    public const int ScanSessionPageSize = 1000;

    // GameThreadDispatch (Stark) default invoke timeout in ms. Mirrors the DLL's
    // Stark::kDefaultInvokeTimeoutMs; also the sentinel the UI uses to treat a value
    // as "clear override" so the per-game JSON stays clean.
    public const int StarkDefaultInvokeTimeoutMs = 5000;

    // Class / array pivot group cap (PivotQuery.MaxGroups, ArrayPivotQuery.MaxGroups).
    public const int DefaultMaxPivotGroups = 5000;

    // Batch-xref confirm warning threshold: warn before running a batch "Find Funcs"
    // over more than this many classes/rows (each is a full game-wide sweep).
    // NOTE: InterestingFunctionsViewModel intentionally uses its own local 100.
    public const int XrefBatchWarnThreshold = 25;

    // WalkWorldAsync actor limit passed by the Live Walker world-root walks.
    public const int WorldWalkMaxDepth = 500;

    // Default inline array element read limit (2^7). InstanceFinder / LiveWalker
    // seed their per-panel ArrayLimit with this; MainWindow derives its own from an
    // exponent slider.
    public const int DefaultArrayLimit = 128;

    // The lowest Array Limit the toolbar slider reaches (2^1; MainWindow.axaml's slider Minimum="1"). [R7-X8] A
    // container with more elements than this is one that lowering the slider shrinks.
    public const int MinArrayLimit = 2;

    // The most elements one walk_instance lists from a container: Ubel::WalkInstance clamps array_limit to it, so a
    // container larger than this is never listed whole, whatever limit is asked.
    public const int MaxWalkArrayLimit = 16384;

    // Default CE DropDownList enum-entry cap (2^9). InstanceFinder / LiveWalker seed
    // their per-panel DropDownLimit with this.
    public const int DefaultDropDownLimit = 512;

    // Default CE String leaf <Length> display window (2^8 = 256 chars). InstanceFinder /
    // LiveWalker seed their per-panel CeStringLength with this; the toolbar "String Length"
    // exponent slider floors at 2^4 = 16. Applies to Copy CE XML / Copy CE Field only.
    public const int DefaultCeStringLength = 256;

    // [PROXYDEPLOY-SCANDRIVES-CORPUS] Folder NAMES the Scan Drives walk prunes at, whatever
    // their depth. That scan exists to find UE games Steam does not know about (Epic, GOG, a manual
    // install) and recognises a game by FOLDER SHAPE alone -- so a tree full of unpacked game copies
    // looks exactly like a drive full of games. This machine's AOB corpus is one: `UE_Analyze_data`
    // holds `Varies Version builds\`, `Game archive\DropIn\` and `For Testing\`, and
    // tools/ue-sample/repackage.py already REFUSES to write into it by name (FORBIDDEN_ARCHIVE),
    // because inventory_builds.py / preflight.py assert its row counts. Unpruned, a scan lists its
    // folders as games, and one All + Deploy there would put a proxy DLL in every one.
    // ⚠ A NAME, not a path: the same corpus is reachable through any drive letter or junction.
    // Extend it through ui-options.json (`proxyDeploy.scanExcludedFolderNames`). The assumption it
    // rests on, stated so it can be argued with: nobody installs a game into UE_Analyze_data.
    public static readonly string[] DefaultScanExcludedFolderNames = { "UE_Analyze_data" };

    // Default instance-search result cap (InstanceFinderUiOptions.InstanceSearchCap
    // and the InstanceFinder panel's own default).
    public const int DefaultInstanceSearchCap = 5000;

    // Default Property Search result cap (PropertySearchUiOptions.PropertySearchCap and
    // the panel's own default). [PROPSEARCHCAP-2026-08-19]
    //
    // ⚠ Deliberately NOT DefaultInstanceSearchCap. A property-search row is a match per
    // property per class WITH a resolved preview value, so it is far heavier than an
    // instance address; 200 is the wire default, and the panel has a control to raise it.
    public const int DefaultPropertySearchCap = 200;

    // Default Classes-tab row cap (GameClassFilterUiOptions.ClassListCap and the panel's own
    // default). [CLASSCAP] — the panel's own status line advises "raise the cap", so
    // there must be a control to raise it.
    //
    // ⚠ 5,000 is the long-standing wire default and stays the default: a class row carries a
    // walked property/function summary, so a big pool is not free. Avowed has 7,409 game classes
    // (and 5,102 game-only), so a real title genuinely lands past it.
    public const int DefaultClassListCap = 5000;

    // [FIXED-ARRAY-REST-2026-12-23] Values of one fixed array (`int Stats[4]`) that a property search lists, and that a
    // cheat table gets a record for. The DLL's search has the same number: Aura::kMaxValueRows.
    public const int MaxArrayValueRows = 32;

    // Shared floor/ceiling for EVERY row cap the user can set — Instance Finder, Property
    // Search, Classes. The ceiling is also enforced DLL-side in Fern.cpp per command; the UI
    // clamp is a convenience, not the guarantee. Keep this in step with those clamps —
    // PropertySearchCapClampTests and ClassListCapTests each pin their own pairing.
    public const int MinSearchCap = 100;
    public const int MaxSearchCap = 50000;

    // UI
    public const int DefaultWindowWidth = 1400;
    public const int DefaultWindowHeight = 900;
    public const int TreePanelWidth = 350;

    // Proxy DLL Deploy
    // Three proxy DLL options — user picks one via the UI RadioButton.
    // ProxyDllName is kept as the legacy "default" name for backward
    // compatibility with existing tests; the canonical lookup goes through
    // ProxyType.GetDllName() (Models/ProxyType.cs).
    public const string ProxyDllName = "version.dll";
    public const string ProxyDllNameDinput8 = "dinput8.dll";
    // dxgi.dll — statically imported by every D3D11/D3D12 UE game; the
    // reliable hijack target for EXEs that import neither version nor dinput8.
    public const string ProxyDllNameDxgi = "dxgi.dll";
    // winmm.dll — a static-import hijack like dxgi. It exists NOT for coverage (it
    // reaches nothing dxgi misses) but as a second free SLOT: dxgi.dll is the name
    // ReShade and many mod loaders take, and version.dll is likewise often occupied.
    // See the 4th-proxy section in docs/todo.md.
    public const string ProxyDllNameWinmm = "winmm.dll";
    public const string ProxyProductName = "UE5CEDumper";
    public const string SteamRegistryPath = @"SOFTWARE\WOW6432Node\Valve\Steam";
    public const string SteamRegistryKey = "InstallPath";
    public const string SteamDefaultPath = @"C:\Program Files (x86)\Steam";
    public const string SteamLibraryFoldersVdf = @"config\libraryfolders.vdf";
    public const string SteamAppsCommon = @"steamapps\common";
}
