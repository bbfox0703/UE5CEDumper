using System.Text.Json.Nodes;
using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Two-connection lane router (Path A — docs/multipipe-eval.md §9). Presents a
/// single <see cref="IPipeClient"/> to the rest of the app while internally
/// holding TWO connections to the same DLL pipe server:
///   • interactive — light, fast browse commands (Live Walker, properties,
///     teleport, godmode/movement, pagination);
///   • bulk        — heavy, long-running commands (snapshot, value/group scan,
///     find_*, search_*, list_*, invoke).
/// Each connection is its own handle served by its own DLL thread, so a heavy
/// command on the bulk lane never blocks a light command on the interactive
/// lane (and the synchronous-pipe single-handle deadlock can't occur).
///
/// Reconnect policy: if EITHER lane drops unexpectedly, BOTH are torn down so a
/// reconnect re-establishes both together, and the app only ever sees one
/// connection state. (The DLL's cancel does not depend on it: a lane that drops cancels
/// only the command it was serving.)
/// </summary>
public sealed class LaneRoutingPipeClient : IPipeClient
{
    private readonly PipeClient _interactive;
    private readonly PipeClient _bulk;
    private readonly ILoggingService _log;

    // Commands routed to the BULK lane. Everything else goes interactive.
    // Long and heavy: kept off the interactive lane so Live Walker stays
    // responsive. Not a race guard: the Aura class-metadata caches some of them
    // build take their mutex on every access, so two of them may run at once
    // ([PIPE-PER-PROCESS-2026-11-06]).
    private static readonly HashSet<string> BulkCommands = new(StringComparer.Ordinal)
    {
        "begin_value_scan", "refine_value_scan", "end_value_scan", "query_candidates",
        "begin_group_scan", "refine_group_scan", "end_group_scan", "query_group_candidates",
        // Same lane as its session's other commands: it takes GroupSessionManager::mu_,
        // which refine_group_scan holds for the WHOLE refine. On the interactive lane an
        // expanded row would block Live Walker behind a running refine.
        "query_group_slot_leaves",
        "begin_snapshot", "snapshot_chunk",
        "find_instances", "find_by_address", "find_refs_to_uobject", "find_path_from_gworld",
        // [MAINWINDOW-NAVIGATE-EXACT-NAME] invoke_function's resolver walk, without the invoke.
        "find_live_instance",
        // [LW-OWNED-OBJECTS] A walk of the whole object array, like find_instances.
        "find_objects_with_outer",
        "search_properties", "search_properties_batch",
        "list_classes", "list_all_functions", "list_enums",
        "search_objects", "detect_noise_classes", "walk_world",
        "get_related_objects", "get_current_target",
        "find_property_xrefs", "find_functions_by_class", "walk_function_props",
        "walk_function_script",
        "walk_datatable_rows",
        "invoke_function",
        "rescan", "trigger_scan", "apply_rescan",
        // [LIVEFUNCS-TIMELINE-2026-10-04] Paging out a trace of up to 512 MB, and naming everything in it.
        "pe_trace_get", "pe_trace_names",
        // [LIVEFUNCS-STEP2] The snapshots of the same trace: thousands of decoded slots a page, read before the release.
        "pe_snap_layouts", "pe_snap_get",
    };

    /// <summary>Whether <paramref name="cmd"/> runs on the bulk lane (a test pins the trace's readers there).</summary>
    internal static bool IsBulk(string cmd) => BulkCommands.Contains(cmd);

    private bool _lastReported;          // last combined IsConnected we raised
    private bool _tearingDown;           // guards the reconnect-both teardown

    // Single combined game-thread-stalled level. Both lanes report EVERY
    // per-response observation (PipeClient does not edge-suppress per lane), and
    // this one latch dedupes so the consumer still only hears transitions. A
    // per-lane edge filter would leave the banner stuck ON when the lane that saw
    // the pause goes idle after the game resumes.
    private readonly Helpers.GameThreadStalledLevel _stalled = new();

    public LaneRoutingPipeClient(ILoggingService log)
    {
        _log = log;
        _interactive = new PipeClient(log, "I");
        _bulk = new PipeClient(log, "B");

        // Forward responses-as-events + activity from both lanes.
        _interactive.EventReceived += e => EventReceived?.Invoke(e);
        _bulk.EventReceived        += e => EventReceived?.Invoke(e);
        _interactive.Activity      += a => Activity?.Invoke(a);
        _bulk.Activity             += a => Activity?.Invoke(a);
        // Both lanes observe the same global game-thread state, each whenever it
        // gets a response. Feed every observation into the one combined latch and
        // raise only on a real level change.
        _interactive.GameThreadStalledChanged += RaiseStalledIfChanged;
        _bulk.GameThreadStalledChanged        += RaiseStalledIfChanged;

        _interactive.ConnectionStateChanged += _ => OnChildStateChanged();
        _bulk.ConnectionStateChanged        += _ => OnChildStateChanged();
    }

    private void RaiseStalledIfChanged(bool stalled)
        => _stalled.Observe(stalled, level => GameThreadStalledChanged?.Invoke(level));

    public bool IsConnected => _interactive.IsConnected && _bulk.IsConnected;
    public event Action<bool>? ConnectionStateChanged;
    public event Action<JsonObject>? EventReceived;
    public event Action<PipeLogEntry>? Activity;
    public event Action<bool>? GameThreadStalledChanged;

    public async Task ConnectAsync(string pipeName, CancellationToken ct = default)
    {
        // Connect both lanes; on partial failure, tear the other down so we
        // never run half-connected. Both dial the one game's own name
        // [PIPE-PER-PROCESS-2026-11-06]: with a shared name the two lanes could
        // land in different games.
        // Forget the combined stall level, so that a game already paused before this
        // connection raises on its first observation -- and say so: already connected
        // (Inject on the game that is open), no disconnect has withdrawn it.
        RaiseStalledIfChanged(false);
        try
        {
            await _interactive.ConnectAsync(pipeName, ct).ConfigureAwait(false);
            await _bulk.ConnectAsync(pipeName, ct).ConfigureAwait(false);
        }
        catch
        {
            try { await _interactive.DisconnectAsync().ConfigureAwait(false); } catch { }
            try { await _bulk.DisconnectAsync().ConfigureAwait(false); } catch { }
            throw;
        }
        RaiseCombined();
    }

    public Task DisconnectAsync() => TearDownAsync(lost: false);

    /// <param name="lost">One lane dropped by itself: what still waits on the other ends as a lost connection too, so a
    /// game exit does not read as the user's own cancel.</param>
    private async Task TearDownAsync(bool lost)
    {
        _tearingDown = true;
        try
        {
            await (lost ? _interactive.DisconnectLostAsync() : _interactive.DisconnectAsync()).ConfigureAwait(false);
            await (lost ? _bulk.DisconnectLostAsync() : _bulk.DisconnectAsync()).ConfigureAwait(false);
        }
        finally
        {
            _tearingDown = false;
        }
        RaiseCombined();
    }

    public Task<JsonObject> SendAsync(JsonObject request, CancellationToken ct = default)
    {
        var cmd = request["cmd"]?.GetValue<string>();
        var lane = (cmd != null && BulkCommands.Contains(cmd)) ? _bulk : _interactive;
        return lane.SendAsync(request, ct);
    }

    // A child connection changed state. If one lane dropped unexpectedly (not
    // during our own teardown), tear BOTH down so the next connect is a
    // clean both-lane reconnect (see class remarks). Always re-raise combined.
    private void OnChildStateChanged()
    {
        if (!_tearingDown && _lastReported && !IsConnected)
        {
            _log.Warn(Constants.LogCatPipe, "Pipe lane dropped — tearing down both lanes for a clean reconnect");
            _ = TearDownAsync(lost: true);   // fire-and-forget; RaiseCombined runs inside
            return;
        }
        RaiseCombined();
    }

    private void RaiseCombined()
    {
        bool now = IsConnected;
        if (now == _lastReported) return;
        _lastReported = now;
        ConnectionStateChanged?.Invoke(now);
    }

    public void Dispose()
    {
        _interactive.Dispose();
        _bulk.Dispose();
    }
}
