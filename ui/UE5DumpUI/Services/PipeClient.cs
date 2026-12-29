using System.Collections.Concurrent;
using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Named Pipe client for communicating with the injected DLL.
/// </summary>
public sealed class PipeClient : IPipeClient
{
    private NamedPipeClientStream? _pipe;
    private StreamReader? _reader;
    private StreamWriter? _writer;
    private CancellationTokenSource _cts = new();
    private int _nextId = 1;
    private readonly ConcurrentDictionary<int, TaskCompletionSource<JsonObject>> _pending = new();
    private readonly ILoggingService _log;
    private SemaphoreSlim _writeLock = new(1, 1);   // one per connection: a write that never ends keeps its own

    /// <summary>For a test: what the requests are written to, given the pipe.</summary>
    internal Func<Stream, Stream>? WritesTo { get; set; }

    // A snapshot_chunk response is multi-MB JSON; logging the FULL body cost ~98 s of a
    // ~100 s capture in-game (verified by the parse+pipe split — the "Pipe RX" debug log
    // alone). Cap the logged body so a huge payload is debug-logged as a short prefix +
    // length, never the whole thing.
    private const int MaxLogBodyChars = 1024;

    /// <summary>Measurement escape hatch: set <c>UE5DUMP_PIPE_LOG_FULL=1</c> before
    /// launching to log response bodies UNCAPPED, so
    /// <c>scripts/analysis/walk_payload_audit.py</c> sees whole payloads instead of
    /// 1 KiB prefixes (a prefix biases every per-key byte share). Off by default and
    /// read once — the capture is enormous and slow, exactly the cost the cap exists
    /// to avoid; turn it on for one export, then off.</summary>
    private static readonly bool LogFullBodies =
        Environment.GetEnvironmentVariable("UE5DUMP_PIPE_LOG_FULL") == "1";

    private static string LogBody(string s) =>
        LogFullBodies || s.Length <= MaxLogBodyChars
            ? s
            : $"{s[..MaxLogBodyChars]}… ({s.Length:N0} chars)";
    private Task? _readLoopTask;

    // Lane label for the Pipe Activity log ("I" interactive / "B" bulk / "" single).
    private readonly string _laneTag;

    public bool IsConnected { get; private set; }

    /// <summary>The teardown under way, or the last one, was a lost connection's.</summary>
    private volatile bool _lost;
    public event Action<bool>? ConnectionStateChanged;
    public event Action<JsonObject>? EventReceived;
    public event Action<PipeLogEntry>? Activity;
    // Raised per response that carries the flag (raw observation — NOT
    // edge-suppressed here). The two-lane router (LaneRoutingPipeClient) owns the
    // single combined latch that dedupes for the UI: per-lane suppression here would
    // leave the "game thread paused" banner stuck ON when the lane that saw the
    // pause goes idle after the game resumes.
    public event Action<bool>? GameThreadStalledChanged;

    // id -> (command name, TX tick) so the RX line can show which command it
    // answers and the round-trip ms. Only populated when Activity has a
    // subscriber. Entries are removed on RX / cancel / disconnect.
    private readonly ConcurrentDictionary<int, (string cmd, long tx)> _txMeta = new();

    private static string NowStr() => DateTime.Now.ToString("HH:mm:ss.fff");

    /// <summary>Why a pipe write failed — see <see cref="ClassifySendFailure"/>.</summary>
    internal enum SendFailure
    {
        /// <summary>The caller's own token was cancelled.</summary>
        CallerCancelled,
        /// <summary>DisconnectAsync / Dispose is tearing this client down.</summary>
        Disconnecting,
        /// <summary>Nobody asked — the pipe died under us (game closed / DLL unloaded).</summary>
        PipeDied,
        /// <summary>Still connected, nothing cancelled: a real I/O error on a live pipe.</summary>
        TransportError,
    }

    /// <summary>
    /// Classify a failed write. Pure, and split out so it can be tested: the collapsed form,
    /// <c>!IsConnected || _cts.IsCancellationRequested</c> reported as one cancellation,
    /// would hide an unexpected disconnect.
    ///
    /// The order matters and is not arbitrary. Both deliberate teardowns cancel
    /// <c>_cts</c> BEFORE clearing <c>IsConnected</c>, so <paramref name="clientCancelled"/>
    /// already covers them; the only other writer of <c>IsConnected = false</c> is
    /// ReadLoopAsync's finally on an unplanned exit. That makes <c>!connected</c> —
    /// checked LAST, after both cancellation reasons — a clean signal for unexpected
    /// death, which the read loop's own finally hands to every other in-flight request as
    /// an IOException. Fold it back into the cancel branch and an unexpected disconnect
    /// becomes indistinguishable from a user pressing Cancel.
    /// </summary>
    internal static SendFailure ClassifySendFailure(bool callerCancelled, bool clientCancelled, bool connected)
    {
        if (callerCancelled)  return SendFailure.CallerCancelled;
        if (clientCancelled)  return SendFailure.Disconnecting;
        if (!connected)       return SendFailure.PipeDied;
        return SendFailure.TransportError;
    }

    /// <summary>[TRACE-UI-READ-SPEED] The reply reader's buffer, which is the size of each read from the pipe. The
    /// StreamReader default (1 KB) makes a multi-MB pe_trace_get page thousands of async reads, and the read loop
    /// runs far slower than at 64 KB. The rig reads in 64 KB blocks for the same reason.</summary>
    internal const int PipeReadBufferBytes = 64 * 1024;

    public PipeClient(ILoggingService log, string laneTag = "")
    {
        _log = log;
        _laneTag = laneTag;
    }

    public async Task ConnectAsync(string pipeName, CancellationToken ct = default)
    {
        if (IsConnected) return;

        // An unexpected pipe death exits ReadLoop without disposing the stream set
        // (DisconnectAsync early-returns on !IsConnected), so reconnecting here would
        // abandon the old NamedPipeClientStream with its OS handle open until GC
        // finalization. Dispose any leftover set before building a new one.
        CloseStreams();

        // Dispose previous CTS before creating a new one (prevent WaitHandle leak)
        _cts.Dispose();
        _cts = new CancellationTokenSource();
        _lost = false;

        _pipe = new NamedPipeClientStream(".", pipeName,
            PipeDirection.InOut, PipeOptions.Asynchronous);

        _log.Info(Constants.LogCatPipe, $"Connecting to pipe: {pipeName}...");
        await _pipe.ConnectAsync(Constants.PipeConnectTimeoutMs, ct);

        _reader = new StreamReader(_pipe, Encoding.UTF8, detectEncodingFromByteOrderMarks: true, bufferSize: PipeReadBufferBytes);
        _writer = new StreamWriter(WritesTo?.Invoke(_pipe) ?? _pipe, Encoding.UTF8) { AutoFlush = true };

        _writeLock = new SemaphoreSlim(1, 1);

        IsConnected = true;
        ConnectionStateChanged?.Invoke(true);
        _log.Info(Constants.LogCatPipe, "Pipe connected");

        _readLoopTask = Task.Run(ReadLoopAsync, _cts.Token);
    }

    public Task DisconnectAsync() => TearDownAsync(lost: false);

    /// <summary>Take this lane down because the connection it belongs to is gone. As <see cref="DisconnectAsync"/>, but
    /// nobody asked for it: a request in flight ends as a lost connection, not as a cancel.</summary>
    public Task DisconnectLostAsync() => TearDownAsync(lost: true);

    /// <summary>End every request in flight. The teardown and the read loop it stops both come here, in either order,
    /// so what a request ends as is decided by why the connection ends, not by who got to it first. Each entry is taken
    /// out before it is completed: a request registered meanwhile keeps its entry for the reap in SendCoreAsync.
    /// </summary>
    private void EndPending()
    {
        foreach (var id in _pending.Keys)
        {
            _txMeta.TryRemove(id, out _);
            if (_pending.TryRemove(id, out var tcs)) End(tcs, "Pipe disconnected");
        }
    }

    /// <summary>A cancel when somebody took this client down, a lost connection otherwise.</summary>
    private void End(TaskCompletionSource<JsonObject> tcs, string lostText)
    {
        if (_cts.IsCancellationRequested && !_lost) tcs.TrySetCanceled();
        else tcs.TrySetException(new IOException(lostText));
    }

    private async Task TearDownAsync(bool lost)
    {
        if (!IsConnected) return;

        _log.Info(Constants.LogCatPipe, "Disconnecting pipe...");
        _lost = lost;   // before the cancel: a write failing on it reads this
        _cts.Cancel();

        EndPending();

        if (_readLoopTask != null)
        {
            try { await _readLoopTask; } catch { /* expected */ }
        }

        CloseStreams();

        IsConnected = false;
        ConnectionStateChanged?.Invoke(false);
        _log.Info(Constants.LogCatPipe, "Pipe disconnected");
    }

    public async Task<JsonObject> SendAsync(JsonObject request, CancellationToken ct = default)
    {
        // Capture the writer into a local: a concurrent DisconnectAsync nulls the
        // _writer field, and dereferencing the field at write time would throw a
        // NullReferenceException that the IOException/ObjectDisposedException
        // filters below don't catch. A disposed local still throws
        // ObjectDisposedException, which IS filtered.
        var writer = _writer;
        if (!IsConnected || writer == null)
            throw new PipeNotConnectedException();

        // Transport timing starts here and ends at the response — the ONE extra
        // measurement that lets DiagnosticsProbe split a heavy operation into
        // dll / ipc / ui. See PipeTransportStats for why that split matters.
        //
        // The record wraps the whole send, not only the await on the response: the
        // write-lock wait, WriteLineAsync and every throw out of the
        // IOException/ObjectDisposedException classifier count too. A cancelled or
        // faulted request still consumed transport time, and a misbehaving pipe is
        // exactly when writes fail, so dropping those samples would flatter the IPC
        // figure exactly when the pipe is misbehaving.
        //
        // The not-connected guard deliberately stays ABOVE the timer: nothing was
        // sent, so there is no transport time to attribute, and a 0 ms sample would
        // deflate the average just as dropped write-failures would inflate it.
        long txStart = System.Diagnostics.Stopwatch.GetTimestamp();
        try
        {
            return await SendCoreAsync(request, writer, ct);
        }
        finally
        {
            PipeTransportStats.Record(System.Diagnostics.Stopwatch.GetTimestamp() - txStart);
        }
    }

    private async Task<JsonObject> SendCoreAsync(JsonObject request, StreamWriter writer,
                                                 CancellationToken ct)
    {
        int id = Interlocked.Increment(ref _nextId);
        request["id"] = id;

        // Activity tail (System tab): record the TX line + remember the command
        // name / start time so the matching RX can show command + round-trip ms.
        if (Activity != null)
        {
            string cmd = request["cmd"]?.GetValue<string>() ?? "?";
            _txMeta[id] = (cmd, Environment.TickCount64);
            Activity.Invoke(new PipeLogEntry { Time = NowStr(), Lane = _laneTag, Dir = "→", Cmd = cmd, Id = id });
        }

        var writeLock = _writeLock;
        var tcs = new TaskCompletionSource<JsonObject>(TaskCreationOptions.RunContinuationsAsynchronously);
        _pending[id] = tcs;

        // Register cancellation
        await using var reg = ct.Register(() => {
            _txMeta.TryRemove(id, out _);
            if (_pending.TryRemove(id, out var removed))
                removed.TrySetCanceled(ct);
        });

        bool ended = false;
        var json = request.ToJsonString();
        _log.Debug(Constants.LogCatPipe, $"Pipe TX: {LogBody(json)}");

        try
        {
            // [PIPE-WRITE-NEVER-ENDS-2026-12-29] A write whose pipe is closed under it may never be told that it
            // ended, and those behind it then wait for its lock. So the request's own end is waited for beside it.
            var writing = WriteAsync();
            ended = await Task.WhenAny(writing, tcs.Task) != writing;
            if (ended)
                _ = writing.ContinueWith(static w => _ = w.Exception, CancellationToken.None,
                    TaskContinuationOptions.OnlyOnFaulted | TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
            else
                await writing;
        }
        catch (Exception ex) when (ex is IOException or ObjectDisposedException
                                   || (ex is OperationCanceledException && !ct.IsCancellationRequested))
        {
            // (A write whose pipe is closed under it ends as a cancel that names no token; it is classified like the
            // others, or a lost connection would read as somebody's cancel.)
            // A write can fail for reasons that callers must be able to tell apart,
            // so each is thrown as its own exception, a cancel carrying the token that
            // caused it -- never one token-less OperationCanceledException for all.
            //
            // `!IsConnected` with nothing cancelled means unexpected pipe death: both
            // deliberate teardowns (DisconnectAsync, Dispose) cancel _cts BEFORE
            // they clear IsConnected, so the cancellation check already covers them,
            // and the only other writer of `IsConnected = false` is ReadLoopAsync's
            // finally on an unplanned exit. That is precisely the case this file's
            // own finally at the bottom of ReadLoopAsync says must surface as an
            // IOException, "so callers surface it as an error rather than a silent
            // cancel" — and the late-death reap below does exactly that when the
            // write happens to SUCCEED on the dying pipe, so the write reports the
            // same failure whether it loses the race or wins it.
            //
            // Drain the bookkeeping first, or _pending/_txMeta keep an orphaned
            // entry until the next disconnect.
            _txMeta.TryRemove(id, out _);
            _pending.TryRemove(id, out _);

            switch (ClassifySendFailure(ct.IsCancellationRequested, _cts.IsCancellationRequested && !_lost, IsConnected && !_lost))
            {
                // The CALLER cancelled. Carry ct, so a caller matching on
                // `oce.CancellationToken == ct` recognises its own cancellation (the
                // export commands thread a real token through).
                case SendFailure.CallerCancelled:
                    throw new OperationCanceledException("Pipe send cancelled by caller", ex, ct);

                // A deliberate DisconnectAsync/Dispose. Still a cancel — the behaviour
                // callers already rely on — but with the token that caused it.
                case SendFailure.Disconnecting:
                    throw new OperationCanceledException("Pipe disconnected during send", ex, new CancellationToken(canceled: true));

                // The pipe died under us. Same exception type the read loop's finally
                // hands to every other in-flight request for the same event.
                case SendFailure.PipeDied:
                    throw new IOException("Pipe disconnected during send", ex);

                // Live pipe, real I/O error. Preserve it exactly as thrown.
                default:
                    throw;
            }
        }

        // Late-death reap: the IsConnected guard at entry is a TOCTOU —
        // ReadLoopAsync's finally can drain+clear _pending and flip IsConnected to
        // false in the window between that guard and the `_pending[id] = tcs` insert
        // above. If the write then happens to succeed on the just-dying pipe (OS
        // buffered), neither the IOException filters nor the loop's one-shot drain
        // will ever complete this tcs, so a ct=None caller would await it forever.
        // Re-check now that the entry is registered and fail the orphan ourselves.
        if (!ended && (!IsConnected || _cts.IsCancellationRequested))
        {
            _txMeta.TryRemove(id, out _);
            if (_pending.TryRemove(id, out var orphan))
                End(orphan, "Pipe disconnected during send");
        }

        // The transport-time record lives in SendAsync's finally, which wraps this whole
        // method — so a cancel or fault HERE is counted, and so is one in the write above.
        return await tcs.Task;

        // Serialize writes to prevent interleaved JSON on the pipe. A request that ended while it waited is not sent.
        async Task WriteAsync()
        {
            await writeLock.WaitAsync(ct);
            try
            {
                if (!tcs.Task.IsCompleted) await writer.WriteLineAsync(json);
            }
            finally
            {
                writeLock.Release();
            }
        }
    }

    private async Task ReadLoopAsync()
    {
        // Capture the reader into a local, for exactly the reason SendAsync captures the
        // writer. Dispose() calls CloseStreams() — which nulls the FIELD — WITHOUT awaiting
        // this loop, so a null test and a dereference on the field can straddle it. The
        // resulting NullReferenceException is not covered by the IOException /
        // ObjectDisposedException filters below; it would fall through to the generic
        // handler and log a "ReadLoop error" for what is an ordinary shutdown.
        // A disposed local instead throws ObjectDisposedException, which IS filtered.
        // Capturing once is correct: _reader is assigned in ConnectAsync before this task
        // starts and is only ever nulled, never replaced, for the life of the loop.
        var reader = _reader;

        try
        {
            while (!_cts.IsCancellationRequested && reader != null)
            {
                // Telemetry split (snapshot capture profiling): the response line read, the
                // "Pipe RX" debug log of it, and the JSON DOM parse each scale with payload
                // size. Time them separately and inject the ms into the response object so a
                // snapshot_chunk caller can read them back (harmless to every other response).
                var readSw = System.Diagnostics.Stopwatch.StartNew();
                var line = await reader.ReadLineAsync(_cts.Token);
                readSw.Stop();
                if (line is null)
                {
                    _log.Warn(Constants.LogCatPipe, "Pipe: ReadLine returned null (disconnected)");
                    break;
                }

                var rxLogSw = System.Diagnostics.Stopwatch.StartNew();
                _log.Debug(Constants.LogCatPipe, $"Pipe RX: {LogBody(line)}");
                rxLogSw.Stop();

                try
                {
                    var parseSw = System.Diagnostics.Stopwatch.StartNew();
                    var obj = JsonNode.Parse(line) as JsonObject;
                    parseSw.Stop();
                    if (obj == null) continue;

                    // App-wide game-thread liveness hint. The DLL rides
                    // `game_thread_stalled` on a success envelope ONLY when it is a
                    // measurement; it withholds the key when no PE hook is installed
                    // and it cannot tell. Report on every success envelope either way —
                    // a withheld key WITHDRAWS a claim, and must not be silently
                    // ignored, or a banner raised by a real stall would stick after the
                    // hook comes back down. Push events and ok:false errors say nothing
                    // and are skipped. The router's combined latch
                    // (GameThreadStalledLevel) dedupes, so a paging burst does not spam
                    // the UI. (STALLDEFAULT-2026-08-26)
                    if (Helpers.PipeEnvelope.TryReadStalled(obj, out bool stalled))
                        GameThreadStalledChanged?.Invoke(stalled);

                    if (obj["event"] != null)
                    {
                        // Push event from DLL
                        Activity?.Invoke(new PipeLogEntry {
                            Time = NowStr(), Lane = _laneTag, Dir = "⚡",
                            Cmd = obj["event"]?.GetValue<string>() ?? "event" });
                        EventReceived?.Invoke(obj);
                    }
                    else
                    {
                        // Response to a request
                        var id = obj["id"]?.GetValue<int>() ?? 0;
                        if (_pending.TryRemove(id, out var tcs))
                        {
                            // Activity tail: pair the RX with its TX (command +
                            // round-trip ms) recorded in _txMeta on send.
                            if (Activity != null)
                            {
                                string cmd = "?";
                                string detail = "";
                                if (_txMeta.TryRemove(id, out var meta))
                                {
                                    cmd = meta.cmd;
                                    long ms = Environment.TickCount64 - meta.tx;
                                    bool ok = obj["ok"]?.GetValue<bool>() ?? true;
                                    detail = ok ? $"{ms} ms" : $"err {ms} ms";
                                }
                                Activity.Invoke(new PipeLogEntry {
                                    Time = NowStr(), Lane = _laneTag, Dir = "←", Cmd = cmd, Id = id, Detail = detail });
                            }
                            obj["_t_read_ms"]  = readSw.ElapsedMilliseconds;
                            obj["_t_rxlog_ms"] = rxLogSw.ElapsedMilliseconds;
                            obj["_t_parse_ms"] = parseSw.ElapsedMilliseconds;
                            tcs.TrySetResult(obj);
                        }
                    }
                }
                catch (JsonException ex)
                {
                    _log.Error(Constants.LogCatPipe, $"Pipe: JSON parse error: {ex.Message}");
                }
            }
        }
        catch (OperationCanceledException) { /* normal shutdown */ }
        catch (IOException) { /* expected when pipe closes during cancellation */ }
        catch (ObjectDisposedException) { /* expected when pipe disposed during read */ }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatPipe, "Pipe: ReadLoop error", ex);
        }
        finally
        {
            // Fail every in-flight request so awaiting callers don't hang forever
            // when the pipe dies unexpectedly (game closed / DLL unloaded): an IOException,
            // so callers surface it as an error rather than a silent cancel. A deliberate
            // teardown cancels this loop before it ends the requests itself, so this can
            // run first; EndPending then makes them the cancel they are.
            EndPending();

            // If we exit the read loop unexpectedly, mark disconnected
            if (IsConnected)
            {
                IsConnected = false;
                ConnectionStateChanged?.Invoke(false);
            }
        }
    }

    /// <summary>
    /// Tear down the reader/writer/pipe without ever throwing. The reader and writer wrap
    /// the SAME <see cref="_pipe"/>; disposing the reader first closes that shared stream,
    /// so the writer's Dispose() then flushes to a closed pipe and throws
    /// ObjectDisposedException. On the synchronous shutdown path (App ShutdownRequested →
    /// PipeClient.Dispose) that exception is unhandled and FailFast-crashes the process
    /// on exit while connected. Dispose the WRITER first (flush while the pipe
    /// is still open), then the reader, then the pipe — and guard each: a broken pipe at
    /// teardown (game closed / connection dropped) is expected, never fatal.
    /// A writer with a request still being written refuses to be disposed (InvalidOperationException, which
    /// ObjectDisposedException is one of): closing the pipe under it ends that write. [PIPE-CLOSE-WRITE-IN-FLIGHT]
    /// </summary>
    private void CloseStreams()
    {
        try { _writer?.Dispose(); } catch (Exception ex) when (ex is IOException or InvalidOperationException) { }
        try { _reader?.Dispose(); } catch (Exception ex) when (ex is IOException or InvalidOperationException) { }
        try { _pipe?.Dispose(); } catch (Exception ex) when (ex is IOException or InvalidOperationException) { }
        _reader = null;
        _writer = null;
        _pipe = null;
    }

    public void Dispose()
    {
        _cts.Cancel();

        EndPending();   // so callers don't hang

        CloseStreams();
        _cts.Dispose();
        _writeLock.Dispose();
    }
}
