using System.IO.Pipes;
using System.Text;
using System.Threading;
using System.Text.Json;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Named Pipe client for AOBMaker CE Plugin bridge.
/// Connects to <c>\\.\pipe\AOBMakerCEBridge</c> to navigate CE Memory Viewer.
/// Wire format: 4-byte LE uint32 length prefix + UTF-8 JSON payload.
/// Per-request reconnect (CE Plugin disconnects after each request).
/// </summary>
public sealed class AobMakerBridgeService : IAobMakerBridge, IDisposable
{
    private const string PipeName = "AOBMakerCEBridge";
    private const int ConnectTimeoutMs = 2000;
    private const int ResponseTimeoutMs = 5000;
    private const int MaxMessageSize = 10 * 1024 * 1024;

    // AOBMaker CE Plugin message types
    private const string TypeNavigateHexView = "NavigateHexView";
    private const string TypeNavigateDisassembler = "NavigateDisassembler";
    private const string TypeCreateAAScript = "CreateAAScript";
    private const string TypeCreateSymbolScript = "CreateSymbolScript";
    private const string TypeCreateMemoryRecord = "CreateMemoryRecord";
    private const string TypeInjectTableFile = "InjectTableFile";
    private const string TypeGetAttachedProcess = "GetAttachedProcess";
    private const string TypeGetCapabilities = "GetCapabilities";
    /// <summary>The name <c>GetCapabilities</c> lists when <c>CreateAAScript</c> reads <c>ifExists</c>.</summary>
    private const string FeatureAAScriptIfExists = "CreateAAScript.ifExists";
    private const string IfExistsSkip = "skip";
    private const string TypeRecordTreeBegin = "CreateRecordTreeBegin";
    private const string TypeRecordTreeChunk = "CreateRecordTreeChunk";
    private const string TypeRecordTreeEnd = "CreateRecordTreeEnd";
    /// <summary>The reply type a plugin gives a request it cannot read, "Unknown type" among them.</summary>
    private const string TypeError = "Error";

    // A chunk is one synchronize() on CE's main thread; AOBMaker's own client allows a minute for one.
    private const int ChunkResponseTimeoutMs = 60000;

    // Inject ships an entire helper Lua file payload, runs CE Lua via
    // synchronize() (which yields to CE's main thread), and verifies the
    // stream size on the way out — the navigation-class 5 s deadline is
    // tight against that. Give it a roomier window so a momentary CE
    // pause doesn't show up as a spurious failure to the user.
    private const int InjectResponseTimeoutMs = 15000;

    private readonly ILoggingService? _log;
    private NamedPipeClientStream? _pipe;

    // All public methods share the single _pipe field with per-request
    // reconnect + CleanupPipe and can be invoked concurrently (e.g. a tab
    // switch fires CheckAvailabilityAsync fire-and-forget while the user
    // clicks a button that calls CreateAAScriptAsync / InjectTableFileAsync).
    // Without this gate, one method's CleanupPipe() would dispose the _pipe
    // another is mid-read/write on → ObjectDisposedException → spurious
    // "not connected". The public methods never call each other (only
    // private helpers, none of which takes the lock), so a non-reentrant
    // semaphore serializes them deadlock-free.
    private readonly SemaphoreSlim _opLock = new(1, 1);
    private bool _disposed;

    public bool IsAvailable { get; private set; }

    /// <inheritdoc/>
    /// <remarks>Written only by <see cref="ReconnectAsync"/> (and the defensive catch in
    /// <see cref="CheckAvailabilityAsync"/>), always under <see cref="_opLock"/>.</remarks>
    public AobMakerFailure LastFailure { get; private set; } = AobMakerFailure.Absent;

    public AobMakerBridgeService(ILoggingService? log = null)
        : this(log, PipeName, ConnectTimeoutMs, PipeExists) { }

    /// <summary>[W1-PIPEBUSY-LOG] Test seam: the pipe to reach, how long to wait, and how to tell a BUSY pipe from an
    /// absent one. The public constructor passes the real ones.</summary>
    internal AobMakerBridgeService(ILoggingService? log, string pipeName, int connectTimeoutMs,
                                   Func<string, bool> pipeExists)
    {
        _log = log;
        _pipeName = pipeName;
        _connectTimeoutMs = connectTimeoutMs;
        _pipeExists = pipeExists;
    }

    private readonly string _pipeName;
    private readonly int _connectTimeoutMs;
    private readonly Func<string, bool> _pipeExists;

    /// <summary>[W1-PIPEBUSY-LOG] Does a server instance of this pipe exist at all -- busy or not? The pipe namespace
    /// lists every pipe that has at least one instance. A refused enumeration answers "cannot tell" (false), which
    /// keeps the "not running" reading rather than inventing a busy one. It only lists names, never opens a pipe,
    /// which is why AOBMaker.UI's status dot can afford to call it on a timer.</summary>
    internal static bool PipeExists(string name)
    {
        try
        {
            foreach (var p in System.IO.Directory.EnumerateFiles(@"\\.\pipe\"))
                if (string.Equals(System.IO.Path.GetFileName(p), name, StringComparison.OrdinalIgnoreCase))
                    return true;
        }
        catch (Exception) { /* cannot tell */ }
        return false;
    }

    public async Task<bool> CheckAvailabilityAsync(CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            try
            {
                if (await ReconnectAsync(ct))
                {
                    IsAvailable = true;
                    CleanupPipe();
                    _log?.Info(Constants.LogCatInit, "AOBMaker CE Plugin bridge: available");
                    return true;
                }
            }
            catch (Exception ex)
            {
                _log?.Debug(Constants.LogCatInit, $"AOBMaker CE Plugin bridge check failed: {ex.Message}");
                LastFailure = AobMakerFailure.Failed;
            }

            IsAvailable = false;
            return false;
        }
        finally
        {
            _opLock.Release();
        }
    }

    public async Task<bool> NavigateHexViewAsync(string hexAddress, CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return false;
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeNavigateHexView,
                    Address = hexAddress
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();  // CE Plugin disconnects after each request — release handle immediately
                if (response == null || !response.Success)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker NavigateHexView failed: {response?.Message ?? "no response"}");
                    return false;
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit, $"AOBMaker: navigated hex view to {hexAddress}");
                return true;
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker NavigateHexView timed out for {hexAddress}");
                CleanupPipe();
                return false;
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker NavigateHexView error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return false;
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    public async Task<bool> NavigateDisassemblerAsync(string hexAddress, CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return false;
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeNavigateDisassembler,
                    Address = hexAddress
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();  // CE Plugin disconnects after each request — release handle immediately
                if (response == null || !response.Success)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker NavigateDisassembler failed: {response?.Message ?? "no response"}");
                    return false;
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit, $"AOBMaker: navigated disassembler to {hexAddress}");
                return true;
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker NavigateDisassembler timed out for {hexAddress}");
                CleanupPipe();
                return false;
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker NavigateDisassembler error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return false;
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    public async Task<bool> CreateAAScriptAsync(string description, string script,
        bool autoActivate = true, string? group = null, CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return false;
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeCreateAAScript,
                    Description = description,
                    Script = script,
                    AutoActivate = autoActivate,
                    Group = string.IsNullOrEmpty(group) ? null : group,
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();
                if (response == null || !response.Success)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker CreateAAScript failed: {response?.Message ?? "no response"}");
                    return false;
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit, $"AOBMaker: created AA script '{description}'");
                return true;
            }
            catch (RequestTooLargeException ex)
            {
                // No reason channel on this call: false sends its callers down their clipboard fallback, which has
                // no such cap; the WARN carries the size.
                NoteTooLarge(TypeCreateAAScript, ex);
                return false;
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateAAScript timed out for '{description}'");
                CleanupPipe();
                return false;
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateAAScript error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return false;
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    /// <summary>
    /// [AOBM-ACTIVATE-RESULT] What a <c>CreateSymbolScript</c> reply says. <c>activated</c> and
    /// <c>symbolRegistered</c> only mean something beside <c>success:true</c>, and a plugin older than build 155 sends
    /// neither: absent stays null, "not known".
    /// </summary>
    internal static SymbolScriptResult ToSymbolScriptResult(AobMakerMessage? response)
    {
        if (response is null) return new SymbolScriptResult(false, null, null, null);
        var reason = string.IsNullOrEmpty(response.Message) ? null : response.Message;
        return response.Success
            ? new SymbolScriptResult(true, response.Activated, response.SymbolRegistered, reason,
                                     Skipped: response.Skipped == true)
            : new SymbolScriptResult(false, null, null, reason);
    }

    public async Task<bool> CreateSymbolScriptAsync(string name, string aob, int pos, int aoblen,
        string symbol, string module, bool autoActivate = true, CancellationToken ct = default)
        => (await CreateSymbolScriptDetailedAsync(name, aob, pos, aoblen, symbol, module, autoActivate, ct)).Created;

    public async Task<SymbolScriptResult> CreateSymbolScriptDetailedAsync(string name, string aob, int pos, int aoblen,
        string symbol, string module, bool autoActivate = true, CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return new SymbolScriptResult(false, null, null, null);
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeCreateSymbolScript,
                    Name = name,
                    Aob = aob,
                    Pos = pos,
                    AobLen = aoblen,
                    Symbol = symbol,
                    Module = module,
                    AutoActivate = autoActivate
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();
                var result = ToSymbolScriptResult(response);
                if (!result.Created)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker CreateSymbolScript failed: {response?.Message ?? "no response"}");
                    return result;
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit,
                    $"AOBMaker: created symbol script '{name}' → {symbol} (AOB: {aob}); activated=" +
                    $"{result.Activated?.ToString() ?? "not reported"}, symbolRegistered=" +
                    $"{result.SymbolRegistered?.ToString() ?? "not reported"}{(result.Message is null ? "" : ": " + result.Message)}");
                return result;
            }
            catch (OperationCanceledException) when (!ct.IsCancellationRequested)
            {
                // No reply in time: CE may still be scanning, and the record may exist and be active, so the caller
                // must not read this as "nothing happened" (AOBMaker reply §3 rule 8).
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateSymbolScript timed out for '{name}'");
                CleanupPipe();
                return new SymbolScriptResult(false, null, null, null, TimedOut: true);
            }
            catch (OperationCanceledException)
            {
                CleanupPipe();
                return new SymbolScriptResult(false, null, null, null);
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateSymbolScript error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return new SymbolScriptResult(false, null, null, null);
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    public async Task<bool> CreateMemoryRecordAsync(string description, string address,
        int valueType, bool isSigned = false, bool showAsHex = false, CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return false;
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeCreateMemoryRecord,
                    Description = description,
                    Address = address,
                    ValueType = valueType,
                    IsSigned = isSigned,
                    ShowAsHex = showAsHex
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();
                if (response == null || !response.Success)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker CreateMemoryRecord failed: {response?.Message ?? "no response"}");
                    return false;
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit,
                    $"AOBMaker: created memory record '{description}' @ {address} (type {valueType})");
                return true;
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateMemoryRecord timed out for '{description}'");
                CleanupPipe();
                return false;
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker CreateMemoryRecord error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return false;
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    /// <inheritdoc/>
    public Task<SymbolScriptResult> CreateAAScriptDetailedAsync(string description, string script,
        bool autoActivate = true, string? group = null, CancellationToken ct = default)
        => SendAAScriptAsync(description, script, autoActivate, group, ifExists: null, ct);

    /// <inheritdoc/>
    public Task<SymbolScriptResult> CreateAAScriptIfAbsentAsync(string description, string script,
        string? group = null, CancellationToken ct = default)
        => SendAAScriptAsync(description, script, autoActivate: false, group, IfExistsSkip, ct);

    /// <inheritdoc/>
    public async Task<bool> CanSkipExistingAsync(CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            var (reply, _) = await RoundTripAsync(new AobMakerMessage { Type = TypeGetCapabilities },
                                                  ResponseTimeoutMs, ct);
            bool can = reply is { Success: true, Features: { } features } && features.Contains(FeatureAAScriptIfExists);
            _log?.Debug(Constants.LogCatInit, can
                ? "AOBMaker: this CE plugin can leave existing records alone"
                : $"AOBMaker: this CE plugin cannot leave existing records alone ({reply?.Message ?? "not listed"})");
            return can;
        }
        finally
        {
            _opLock.Release();
        }
    }

    private async Task<SymbolScriptResult> SendAAScriptAsync(string description, string script, bool autoActivate,
        string? group, string? ifExists, CancellationToken ct)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            var (reply, reached) = await RoundTripAsync(new AobMakerMessage
            {
                Type = TypeCreateAAScript,
                Description = description,
                Script = script,
                AutoActivate = autoActivate,
                Group = string.IsNullOrEmpty(group) ? null : group,
                IfExists = ifExists,
            }, ResponseTimeoutMs, ct);
            if (!reached) return new SymbolScriptResult(false, null, null, null);
            // No reply in time: the plugin may still have made the record (reply §3 rule 8).
            if (reply == null) return new SymbolScriptResult(false, null, null, null, TimedOut: true);
            var result = ToSymbolScriptResult(reply);
            _log?.Info(Constants.LogCatInit,
                $"AOBMaker: AA script '{description}': created={result.Created}{(result.Skipped ? " (was there)" : "")}, activated={result.Activated?.ToString() ?? "unknown"}"
                + (result.Message != null ? $" ({result.Message})" : ""));
            return result;
        }
        finally
        {
            _opLock.Release();
        }
    }

    /// <inheritdoc/>
    /// <remarks>
    /// [AOBM-PLUSCE-FIDELITY] Three connections -- the plugin answers one request per connection and keeps the batch in
    /// CE's Lua between them -- held under one <see cref="_opLock"/>, so none of this app's other requests lands in the
    /// middle. The rules come from AOBMaker's reply §3 and its record-tree spec:
    /// <list type="bullet">
    /// <item>"Unknown type" to the Begin is a plugin from before the record tree;</item>
    /// <item>a Begin that does not list a feature a node needs is closed with End before any record exists (rule 16)
    /// -- a build-153 plugin lists none and would build a Binary record without its bit and still say success;</item>
    /// <item>after a failed chunk, End is sent ONCE and its count reported: the plugin does not roll records back, so
    /// a retry would duplicate them (rule 9).</item>
    /// </list>
    /// </remarks>
    public async Task<RecordTreeResult> CreateRecordTreeAsync(string description, IReadOnlyList<CeRecordNode> nodes,
        CancellationToken ct = default)
    {
        if (nodes.Count == 0) return new RecordTreeResult(RecordTreeOutcome.Created, 0, null, Array.Empty<string>());
        await _opLock.WaitAsync(ct);
        try
        {
            var (begin, reached) = await RoundTripAsync(
                new AobMakerMessage { Type = TypeRecordTreeBegin, Description = description, TotalNodes = nodes.Count },
                ResponseTimeoutMs, ct);
            if (!reached) return new RecordTreeResult(RecordTreeOutcome.Unavailable, 0, null, Array.Empty<string>());
            if (begin == null)
                return new RecordTreeResult(RecordTreeOutcome.Failed, 0, "no reply to CreateRecordTreeBegin",
                                            Array.Empty<string>());
            if (begin.Type == TypeError
                && begin.Message?.Contains(Constants.AobMakerErrorUnknownType, StringComparison.Ordinal) == true)
            {
                _log?.Info(Constants.LogCatInit, "AOBMaker: this CE plugin has no record tree (Unknown type)");
                return RecordTreeResult.NotSupported;
            }
            if (!begin.Success || string.IsNullOrEmpty(begin.BatchId))
                return new RecordTreeResult(RecordTreeOutcome.Failed, 0, begin.Message ?? "CreateRecordTreeBegin failed",
                                            Array.Empty<string>());

            var batch = begin.BatchId;
            var features = begin.Features ?? new List<string>();
            var missing = nodes.Select(n => n.RequiredFeature).OfType<string>().Distinct()
                               .Where(f => !features.Contains(f)).ToList();
            if (missing.Count > 0)
            {
                await RoundTripAsync(new AobMakerMessage { Type = TypeRecordTreeEnd, BatchId = batch },
                                     ResponseTimeoutMs, ct);
                _log?.Info(Constants.LogCatInit,
                    $"AOBMaker: the CE plugin lacks {string.Join(", ", missing)}; '{description}' was not built");
                return new RecordTreeResult(RecordTreeOutcome.MissingFeature, 0, null, missing);
            }

            var (chunk, _) = await RoundTripAsync(new AobMakerMessage
            {
                Type = TypeRecordTreeChunk, BatchId = batch, Seq = 0,
                Nodes = nodes.Select((n, i) => ToWireNode(n, i)).ToList(),
            }, ChunkResponseTimeoutMs, ct);
            var (end, _) = await RoundTripAsync(new AobMakerMessage { Type = TypeRecordTreeEnd, BatchId = batch },
                                                ResponseTimeoutMs, ct);

            int created = end?.TotalCreated is > 0 ? end.TotalCreated.Value : chunk?.Created ?? 0;
            if (chunk?.Success == true && created >= nodes.Count)
            {
                _log?.Info(Constants.LogCatInit, $"AOBMaker: record tree '{description}': {created} record(s)");
                return new RecordTreeResult(RecordTreeOutcome.Created, created, null, Array.Empty<string>());
            }
            var why = chunk?.Message ?? end?.Message ?? "no reply to CreateRecordTreeChunk";
            _log?.Warn(Constants.LogCatInit,
                $"AOBMaker: record tree '{description}': {created} of {nodes.Count} record(s) built: {why}");
            return new RecordTreeResult(RecordTreeOutcome.Failed, created, why, Array.Empty<string>());
        }
        finally
        {
            _opLock.Release();
        }
    }

    /// <summary>[AOBM-PLUSCE-FIDELITY] A node under the plugin's own names. <c>unicode</c> goes only with a length:
    /// the plugin applies it only together with one.</summary>
    internal static AobMakerRecordNode ToWireNode(CeRecordNode n, int id) => new()
    {
        Id = id,
        Desc = n.Description,
        Addr = n.Address,
        Type = n.TypeKeyword,
        Hex = n.ShowAsHex,
        Signed = n.IsSigned,
        Offsets = n.Offsets,
        Length = n.StringLength,
        Unicode = n.StringLength != null ? n.Unicode : null,
        BitStart = n.BitStart,
        BitLength = n.BitLength,
        DropDown = n.DropDown,
        DropDownDisplayAsItem = n.DropDown != null ? true : null,
    };

    /// <summary>One request on its own connection. <c>Reached</c> is false only when the pipe could not be opened; a
    /// reply that never came is (null, true). A request refused for its size answers as a failed reply carrying the
    /// size reason -- never as (null, true), which every caller reads as "no reply, the record may exist".</summary>
    private async Task<(AobMakerMessage? Reply, bool Reached)> RoundTripAsync(AobMakerMessage request, int timeoutMs,
        CancellationToken ct)
    {
        if (!await ReconnectAsync(ct))
        {
            IsAvailable = false;
            return (null, false);
        }
        try
        {
            await WriteMessageAsync(_pipe!, request, ct);
            using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
            timeoutCts.CancelAfter(timeoutMs);
            var reply = await ReadMessageAsync(_pipe!, timeoutCts.Token);
            IsAvailable = true;
            return (reply, true);
        }
        catch (RequestTooLargeException ex)
        {
            NoteTooLarge(request.Type, ex);
            return (new AobMakerMessage { Type = request.Type, Success = false, Message = ex.Message }, true);
        }
        catch (OperationCanceledException) when (!ct.IsCancellationRequested)
        {
            _log?.Warn(Constants.LogCatInit, $"AOBMaker {request.Type}: no reply within {timeoutMs} ms");
            return (null, true);
        }
        catch (IOException ex)
        {
            _log?.Warn(Constants.LogCatInit, $"AOBMaker {request.Type} error: {ex.Message}");
            return (null, true);
        }
        finally
        {
            CleanupPipe();
        }
    }

    public async Task<(bool Ok, string? ErrorMessage)> InjectTableFileAsync(string fileName, string content,
        CancellationToken ct = default)
    {
        if (string.IsNullOrEmpty(fileName))
            throw new ArgumentException("fileName must not be empty", nameof(fileName));
        if (string.IsNullOrEmpty(content))
            throw new ArgumentException("content must not be empty", nameof(content));

        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return (false, null);
            }

            try
            {
                var request = new AobMakerMessage
                {
                    Type = TypeInjectTableFile,
                    FileName = fileName,
                    Content = content
                };

                await WriteMessageAsync(_pipe!, request, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(InjectResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();
                if (response == null || !response.Success)
                {
                    var msg = response?.Message ?? "no response";
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker InjectTableFile '{fileName}' failed: {msg}");
                    return (false, response?.Message);
                }

                IsAvailable = true;
                _log?.Info(Constants.LogCatInit,
                    $"AOBMaker: injected table file '{fileName}' ({content.Length:N0} chars)");
                return (true, null);
            }
            catch (RequestTooLargeException ex)
            {
                NoteTooLarge(TypeInjectTableFile, ex);
                return (false, ex.Message);
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker InjectTableFile timed out for '{fileName}'");
                CleanupPipe();
                return (false, "timed out waiting for CE Plugin response");
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker InjectTableFile error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return (false, ex.Message);
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    /// <inheritdoc/>
    public async Task<CeAttachedProcess?> GetAttachedProcessAsync(CancellationToken ct = default)
    {
        await _opLock.WaitAsync(ct);
        try
        {
            if (!await ReconnectAsync(ct))
            {
                IsAvailable = false;
                return null;
            }

            try
            {
                await WriteMessageAsync(_pipe!, new AobMakerMessage { Type = TypeGetAttachedProcess }, ct);

                using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
                timeoutCts.CancelAfter(ResponseTimeoutMs);

                var response = await ReadMessageAsync(_pipe!, timeoutCts.Token);
                CleanupPipe();
                if (response == null || !response.Success || response.ProcessId is not int pid)
                {
                    _log?.Warn(Constants.LogCatInit,
                        $"AOBMaker GetAttachedProcess failed: {response?.Message ?? "no process id in the reply"}");
                    return null;
                }

                IsAvailable = true;
                _log?.Debug(Constants.LogCatInit,
                    $"AOBMaker: Cheat Engine has pid {pid} ('{response.ProcessName}') open");
                return new CeAttachedProcess(pid, response.ProcessName ?? "");
            }
            catch (OperationCanceledException)
            {
                _log?.Warn(Constants.LogCatInit, "AOBMaker GetAttachedProcess timed out");
                CleanupPipe();
                return null;
            }
            catch (Exception ex)
            {
                _log?.Warn(Constants.LogCatInit, $"AOBMaker GetAttachedProcess error: {ex.Message}");
                IsAvailable = false;
                CleanupPipe();
                return null;
            }
        }
        finally
        {
            _opLock.Release();
        }
    }

    // --- Per-request reconnect (CE Plugin disconnects after each request) ---

    /// <summary>
    /// Open a fresh connection to the CE-plugin pipe. Never throws — every public
    /// method turns a false into the same user-visible "AOBMaker not connected".
    ///
    /// That is exactly why the failure must be LOGGED here: the call sites mostly do
    /// nothing but <c>IsAvailable = false; return false;</c>, so a
    /// bare catch would make "CE isn't running", "the plugin isn't loaded", "another client
    /// owns the single pipe instance", "the ACL refused us" and "the caller cancelled"
    /// one indistinguishable outcome with zero diagnostics anywhere.
    ///
    /// Split by level on purpose: not-running is the overwhelmingly common case and a
    /// tab switch probes on every activation, so it stays at Debug; anything else is a
    /// real fault and gets a Warn that names the exception type.
    ///
    /// [W1-PIPEBUSY-STATUS] The log alone does not reach the user, and the user-facing status must not
    /// say "open Cheat Engine" for a busy pipe. Every branch therefore also records
    /// <see cref="LastFailure"/>, which the status text reads to pick the remedy.
    /// </summary>
    private async Task<bool> ReconnectAsync(CancellationToken ct)
    {
        try
        {
            CleanupPipe();
            _pipe = new NamedPipeClientStream(".", _pipeName,
                PipeDirection.InOut, PipeOptions.Asynchronous);
            await _pipe.ConnectAsync(_connectTimeoutMs, ct);
            LastFailure = AobMakerFailure.None;
            return true;
        }
        catch (OperationCanceledException)
        {
            // The caller withdrew (tab switch / window close). Not a fault, and NOT
            // rethrown: every call site is written against a bool.
            _log?.Debug(Constants.LogCatInit,
                $"AOBMaker bridge: connect to '{_pipeName}' cancelled by caller");
            LastFailure = AobMakerFailure.Cancelled;
            CleanupPipe();
            return false;
        }
        catch (TimeoutException)
        {
            // ConnectAsync's own deadline. [W1-PIPEBUSY-LOG] That is NOT only "nothing is listening": .NET waits for a
            // FREE instance until the deadline, and the AOBMaker server has one, so a pipe another client holds (a second
            // Cheat Engine with the plugin, or another tool)
            // times out exactly the same way. Ask whether the pipe exists before blaming Cheat Engine.
            if (_pipeExists(_pipeName))
            {
                _log?.Warn(Constants.LogCatInit,
                    $"AOBMaker bridge: \\\\.\\pipe\\{_pipeName} EXISTS but no instance was free within {_connectTimeoutMs} ms " +
                    "— another client holds it (a second Cheat Engine with the AOBMaker plugin, or another tool)");
                LastFailure = AobMakerFailure.Busy;
            }
            else
            {
                _log?.Debug(Constants.LogCatInit,
                    $"AOBMaker bridge: no server on \\\\.\\pipe\\{_pipeName} within {_connectTimeoutMs} ms " +
                    "(Cheat Engine not running, or the AOBMaker plugin is not loaded)");
                LastFailure = AobMakerFailure.Absent;
            }
            CleanupPipe();
            return false;
        }
        catch (Exception ex)
        {
            // Everything else means a server EXISTS and we still could not reach it —
            // pipe busy (all instances taken), access denied, broken pipe. Those need
            // a different remedy from "start CE", so they must read differently.
            _log?.Warn(Constants.LogCatInit,
                $"AOBMaker bridge: connect to '{_pipeName}' failed ({ex.GetType().Name}): {ex.Message}");
            LastFailure = ex is UnauthorizedAccessException ? AobMakerFailure.Denied : AobMakerFailure.Failed;
            CleanupPipe();
            return false;
        }
    }

    // --- Length-prefixed JSON read/write (matches AOBMaker protocol) ---

    private static async Task<AobMakerMessage?> ReadMessageAsync(Stream stream, CancellationToken ct)
    {
        var lengthBuf = new byte[4];
        var bytesRead = await ReadExactAsync(stream, lengthBuf, 4, ct);
        if (bytesRead < 4) return null;

        var length = BitConverter.ToUInt32(lengthBuf, 0);
        if (length == 0 || length > MaxMessageSize) return null;

        var payloadBuf = new byte[length];
        bytesRead = await ReadExactAsync(stream, payloadBuf, (int)length, ct);
        if (bytesRead < (int)length) return null;

        var json = Encoding.UTF8.GetString(payloadBuf);
        return JsonSerializer.Deserialize(json, AobMakerJsonContext.Default.AobMakerMessage);
    }

    /// <summary>The bytes <see cref="WriteMessageAsync"/> sends after the length prefix.</summary>
    internal static byte[] EncodeMessage(AobMakerMessage message)
    {
        var json = JsonSerializer.Serialize(TableSafe(message), AobMakerJsonContext.Relaxed.AobMakerMessage);
        return Encoding.UTF8.GetBytes(json);
    }

    /// <summary>[CE-XML-FORBIDDEN-CHARS] The message with every text CE keeps in its table made storable: CE escapes
    /// only the XML metacharacters when it saves, and stops writing the table at a character XML forbids. A copy when
    /// anything changes, so the caller's message stays as it was. A file's content is not touched: it is a table or
    /// a script this program already wrote through the same escapes.</summary>
    private static AobMakerMessage TableSafe(AobMakerMessage m)
    {
        static string? Safe(string? s) => s is null ? null : CeTextSafety.MakeXmlSafe(s);
        static bool Changes(string? s) => s is not null && !ReferenceEquals(s, CeTextSafety.MakeXmlSafe(s));
        bool nodes = m.Nodes?.Exists(n => Changes(n.Desc) || Changes(n.Addr) || Changes(n.DropDown)) == true;
        if (!nodes && !Changes(m.Description) && !Changes(m.Script) && !Changes(m.Group) && !Changes(m.Name)
            && !Changes(m.Address) && !Changes(m.Symbol) && !Changes(m.Module))
            return m;
        var c = m.ShallowCopy();
        c.Description = Safe(m.Description);
        c.Script = Safe(m.Script);
        c.Group = Safe(m.Group);
        c.Name = Safe(m.Name);
        c.Address = Safe(m.Address);
        c.Symbol = Safe(m.Symbol);
        c.Module = Safe(m.Module);
        if (nodes)
            c.Nodes = m.Nodes!.ConvertAll(n =>
            {
                var nc = n.ShallowCopy();
                nc.Desc = CeTextSafety.MakeXmlSafe(n.Desc);
                nc.Addr = CeTextSafety.MakeXmlSafe(n.Addr);
                nc.DropDown = Safe(n.DropDown);
                return nc;
            });
        return c;
    }

    private static async Task WriteMessageAsync(Stream stream, AobMakerMessage message, CancellationToken ct)
    {
        // Relaxed encoder: quotes and non-ASCII go as UTF-8, not \uXXXX. The plugin's C++ parser has decoded \uXXXX
        // since AOBMaker 3ac12c2 (2026-03-05), so this is no longer required; it keeps plugins older than that working.
        var payload = EncodeMessage(message);
        // The pre-flight size check (teleport-coord-library-spec.md §10, item 6). AOBMaker rejects a length prefix over
        // this cap, and a plugin from before AOBMaker's oversize reply hangs up WITHOUT replying -- so an
        // oversized request would come back as a broken pipe or a timeout, read as "AOBMaker not connected". Refused here,
        // BEFORE the length prefix, so not one byte reaches the wire and the caller gets the real reason.
        if (payload.Length > MaxMessageSize)
            throw new RequestTooLargeException(payload.Length);
        var lengthBuf = BitConverter.GetBytes((uint)payload.Length);

        await stream.WriteAsync(lengthBuf, ct);
        await stream.WriteAsync(payload, ct);
        await stream.FlushAsync(ct);
    }

    /// <summary>A request <see cref="WriteMessageAsync"/> refused for its size before sending anything. Its message is
    /// the user-readable reason, because the reason-carrying calls hand it straight to their caller.</summary>
    private sealed class RequestTooLargeException(int bytes) : Exception(Reason(bytes))
    {
        private static string Reason(int bytes) => string.Create(System.Globalization.CultureInfo.InvariantCulture,
            $"the request is {bytes:N0} bytes, too large for AOBMaker's {MaxMessageSize / (1024 * 1024)} MiB message limit ({MaxMessageSize:N0} bytes); nothing was sent");
    }

    /// <summary>The one handling of <see cref="RequestTooLargeException"/>. The connect itself succeeded, so the bridge
    /// stays AVAILABLE -- marking it offline would send the user to restart a Cheat Engine that is fine. The unused
    /// connection is released the way <see cref="CheckAvailabilityAsync"/> releases its own.</summary>
    private void NoteTooLarge(string requestType, RequestTooLargeException ex)
    {
        _log?.Warn(Constants.LogCatInit, $"AOBMaker {requestType}: {ex.Message}");
        IsAvailable = true;
        CleanupPipe();
    }

    private static async Task<int> ReadExactAsync(Stream stream, byte[] buffer, int count, CancellationToken ct)
    {
        var totalRead = 0;
        while (totalRead < count)
        {
            var read = await stream.ReadAsync(buffer.AsMemory(totalRead, count - totalRead), ct);
            if (read == 0) break;
            totalRead += read;
        }
        return totalRead;
    }

    private void CleanupPipe()
    {
        if (_pipe != null)
        {
            try { _pipe.Dispose(); } catch { /* ignore */ }
            _pipe = null;
        }
    }

    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;
        CleanupPipe();
        _opLock.Dispose();
    }
}
