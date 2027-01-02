using System.Linq;
using System.Text.Json.Nodes;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Mock pipe client for testing DumpService.
/// </summary>
public sealed class MockPipeClient : IPipeClient
{
    public bool IsConnected { get; set; } = true;
    public event Action<bool>? ConnectionStateChanged;
    public event Action<JsonObject>? EventReceived;
    public event Action<PipeLogEntry>? Activity { add { } remove { } }
    public event Action<bool>? GameThreadStalledChanged { add { } remove { } }

    private Func<JsonObject, JsonObject>? _handler;

    public void SetHandler(Func<JsonObject, JsonObject> handler) => _handler = handler;

    public Task ConnectAsync(string pipeName, CancellationToken ct = default)
    {
        IsConnected = true;
        ConnectionStateChanged?.Invoke(true);
        return Task.CompletedTask;
    }

    public Task DisconnectAsync()
    {
        IsConnected = false;
        ConnectionStateChanged?.Invoke(false);
        return Task.CompletedTask;
    }

    public Task<JsonObject> SendAsync(JsonObject request, CancellationToken ct = default)
    {
        if (_handler != null)
            return Task.FromResult(_handler(request));

        return Task.FromResult(new JsonObject { ["ok"] = true });
    }

    public void SimulateEvent(JsonObject evt) => EventReceived?.Invoke(evt);

    public void Dispose() { }
}

/// <summary>
/// Mock logging service for testing.
/// </summary>
public sealed class MockLoggingService : ILoggingService
{
    // Thread-safe by necessity, not by taste. The code under test logs from several
    // threads at once (the capture's producer/consumer Task.Runs, the store cleanup),
    // and a bare List<string>.Add racing with itself corrupts the backing array or
    // throws IndexOutOfRangeException / ArgumentException from inside the logger. That
    // exception then propagates out of _log.Info(...) into the caller's catch — for
    // SnapshotViewModel.CaptureCoreAsync it lands in the handler that DELETES the
    // partial snapshot, which is indistinguishable from a real capture failure. A test
    // double must never be able to fail the thing it is observing.
    private readonly object _gate = new();
    private readonly List<string> _messages = new();

    /// <summary>A point-in-time copy — safe to enumerate while the subject keeps logging.</summary>
    public List<string> Messages { get { lock (_gate) return new List<string>(_messages); } }

    /// <summary>Runs on the logging thread after each line: what else happens at that point of the subject's work.</summary>
    public Action<string>? OnMessage { get; set; }

    private void Add(string line) { lock (_gate) _messages.Add(line); OnMessage?.Invoke(line); }

    public void Info(string message) => Add($"[INFO] {message}");
    public void Warn(string message) => Add($"[WARN] {message}");
    public void Error(string message) => Add($"[ERROR] {message}");
    public void Error(string message, Exception ex) => Add($"[ERROR] {message}: {Describe(ex)}");
    public void Debug(string message) => Add($"[DEBUG] {message}");
    public void Info(string category, string message) => Add($"[INFO:{category}] {message}");
    public void Warn(string category, string message) => Add($"[WARN:{category}] {message}");
    public void Error(string category, string message) => Add($"[ERROR:{category}] {message}");
    public void Error(string category, string message, Exception ex) => Add($"[ERROR:{category}] {message}: {Describe(ex)}");
    public void Debug(string category, string message) => Add($"[DEBUG:{category}] {message}");
    public void StartProcessMirror(string processName) { }
    public void StopProcessMirror() { }

    // Type + message + a few frames. A bare ex.Message is enough for a SqliteException
    // ("database is locked") but useless for, say, a NullReferenceException — and a
    // CI-only failure gives you exactly one shot at the information.
    private static string Describe(Exception ex)
    {
        var frames = (ex.StackTrace ?? "")
            .Split(Environment.NewLine, StringSplitOptions.RemoveEmptyEntries)
            .Select(l => l.Trim())
            .Where(l => l.Length > 0)
            .Take(3);
        var inner = ex.InnerException is { } ie ? $" <- {ie.GetType().Name}: {ie.Message}" : "";
        return $"{ex.GetType().Name}: {ex.Message}{inner} @ {string.Join(" / ", frames)}";
    }
}

public class DumpServiceTests
{
    private readonly MockPipeClient _pipe = new();
    private readonly MockLoggingService _log = new();

    private DumpService CreateService() => new(_pipe, _log, UE5DumpUI.Core.IdentityCodePage.Instance);

    // [UI-TEXT-AUDIT-2026-11-18] A write the DLL refuses comes back with a code and a sentence written for the
    // reader ("Not written: <addr> <why>"); the field edit shows it after "Write failed for X:", so it is passed on as
    // it is, not under "DLL error:", and it names no pipe command. A failure without a code keeps the "DLL error:" form.
    [Fact]
    public async Task WriteMemAsync_PassesARefusalOnAsTheDllWroteIt()
    {
        const string refusal = "Not written: 0x1000 is in executable memory (code); only data memory is written";
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = refusal, ["code"] = -21 });
        var svc = CreateService();
        var ex = await Assert.ThrowsAsync<InvalidOperationException>(
            () => svc.WriteMemAsync("0x1000", new byte[] { 0x01 }, TestContext.Current.CancellationToken));
        Assert.Equal(refusal, ex.Message);

        _pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = "Write failed" });
        ex = await Assert.ThrowsAsync<InvalidOperationException>(
            () => svc.WriteMemAsync("0x1000", new byte[] { 0x01 }, TestContext.Current.CancellationToken));
        Assert.Equal("DLL error: Write failed", ex.Message);

        // That no refusal of the DLL's names the command is fern_pipe_test's MEM.20.
    }

    // get_protect_state parsing.
    //
    // The one trap: the live value arrives on the wire as `godmode`, NOT `live`
    // (Fern.cpp's CMD_GET_PROTECT_STATE handler). Reading the wrong key falls
    // through to the ?? -1 default, which means "no pawn" — a silent, permanent
    // "Unknown" badge that looks exactly like a game with no pawn spawned.
    [Fact]
    public async Task GetProtectStateAsync_ParsesTheFlatEnvelope()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            lastReq = req;
            return new JsonObject
            {
                ["ok"]         = true,
                ["want"]       = 1,
                ["godmode"]    = 1,     // <- the wire name for ProtectState.Live
                ["resolvable"] = false,
                ["code"]       = 0,
                // Every response also carries this; the parse must ignore extras
                // rather than depend on an exact key set.
                ["game_thread_stalled"] = false,
            };
        });

        var svc = CreateService();
        var st = await svc.GetProtectStateAsync(TestContext.Current.CancellationToken);

        Assert.Equal("get_protect_state", lastReq?["cmd"]?.GetValue<string>());
        Assert.Equal(1, st.Want);
        Assert.Equal(1, st.Live);          // reddens if the key is read as "live"
        Assert.False(st.Resolvable);
        Assert.Equal(0, st.Code);
    }

    /// <summary>Missing fields must degrade to the honest defaults, not to a
    /// confident wrong answer: no live reading is -1 ("no pawn"), not 0
    /// ("damageable").</summary>
    [Fact]
    public async Task GetProtectStateAsync_MissingFields_DefaultToUnknownNotOff()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true });

        var svc = CreateService();
        var st = await svc.GetProtectStateAsync(TestContext.Current.CancellationToken);

        Assert.Equal(0, st.Want);
        Assert.Equal(-1, st.Live);
        Assert.False(st.Resolvable);
    }

    [Fact]
    public async Task InvokeFunctionAsync_StringParams_SerializedAsStrParamsArray()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "invoke_function")
                lastReq = req;
            return new JsonObject { ["ok"] = true, ["result"] = 0, ["parms_size"] = 16 };
        });

        var svc = CreateService();
        await svc.InvokeFunctionAsync(
            "SetPlayerName",
            instanceAddr: "0x1000",
            parmsSize: 16,
            paramsHex: "00000000000000000000000000000000",
            stringParams: new[]
            {
                new InvokeStringParam(0, Wide: true, "Hero"),
                new InvokeStringParam(16, Wide: false, "utf8"),
            },
            ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        var arr = lastReq!["str_params"] as JsonArray;
        Assert.NotNull(arr);
        Assert.Equal(2, arr!.Count);

        var wide = arr[0]!.AsObject();
        Assert.Equal(0, wide["off"]!.GetValue<int>());
        Assert.True(wide["wide"]!.GetValue<bool>());
        Assert.Equal("Hero", wide["text"]!.GetValue<string>());

        var narrow = arr[1]!.AsObject();
        Assert.Equal(16, narrow["off"]!.GetValue<int>());
        Assert.False(narrow["wide"]!.GetValue<bool>());
        Assert.Equal("utf8", narrow["text"]!.GetValue<string>());
    }

    [Fact]
    public async Task InvokeFunctionAsync_NoStringParams_OmitsStrParams()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "invoke_function")
                lastReq = req;
            return new JsonObject { ["ok"] = true, ["result"] = 0 };
        });

        var svc = CreateService();
        await svc.InvokeFunctionAsync("DoThing", instanceAddr: "0x1000",
            ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.False(lastReq!.ContainsKey("str_params"));
    }

    // [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] A PIPE dialog stays open across FIREs with the address it opened with; the
    // class its function list was read from goes with each FIRE, and the DLL refuses an object of another class there.
    [Fact]
    public async Task InvokeFunctionAsync_ExpectClassAddr_IsSent()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "invoke_function")
                lastReq = req;
            return new JsonObject { ["ok"] = true, ["result"] = 0 };
        });

        await CreateService().InvokeFunctionAsync("DoThing", instanceAddr: "0x1000", expectClassAddr: "0xC100",
            ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.Equal("0xC100", lastReq!["expect_class_addr"]?.GetValue<string>());
    }

    // [INVOKE-CLASS-PATH-2027-01-01] The path goes with the name: an older DLL reads the name alone.
    [Theory]
    [InlineData("/Game/A.BP_Cheats_C", "/Game/A.BP_Cheats_C")]
    [InlineData("", null)]
    [InlineData(null, null)]
    public async Task InvokeFunctionAsync_ClassPath_IsSentWithTheName(string? path, string? sent)
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "invoke_function")
                lastReq = req;
            return new JsonObject { ["ok"] = true, ["result"] = 0 };
        });

        await CreateService().InvokeFunctionAsync("Heal", className: "BP_Cheats_C", classPath: path,
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("BP_Cheats_C", lastReq!["class_name"]?.GetValue<string>());
        Assert.Equal(sent, lastReq["class_path"]?.GetValue<string>());
        Assert.Equal(sent != null, lastReq.ContainsKey("class_path"));
    }

    // [LEAD-CONSOLE-PIN-EXPECT-CLASS] The reply names the class the DLL read at the address it used, so a caller that
    // keeps the address can send that class back with it.
    [Fact]
    public async Task InvokeFunctionAsync_ReadsTheClassOfTheObjectItUsed()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000", ["instance_class_addr"] = "0xC100",
        });

        var r = await CreateService().InvokeFunctionAsync("DoThing", className: "Foo",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("0xC100", r.InstanceClassAddr);
    }

    // [FINDINSTANCE-SUBSTRING-USERFACING] The reply says how the class name was resolved and names the object, so the
    // Console can show it and decline to pin a class-default or Debug-Camera-owned pick.
    [Fact]
    public async Task InvokeFunctionAsync_ReadsHowTheObjectWasPickedAndItsNames()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000", ["instance_pick"] = "class_default",
            ["instance_name"] = "Default__CheatManager", ["instance_class_name"] = "CheatManager",
        });

        var r = await CreateService().InvokeFunctionAsync("God", className: "CheatManager",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("class_default", r.InstancePick);
        Assert.Equal("Default__CheatManager", r.InstanceName);
        Assert.Equal("CheatManager", r.InstanceClassName);
    }

    // [INVOKE-NONSTATIC-ON-CDO] The reply says whether the object is a template and whether the call ran a function that
    // is not static there; absent keys (an older DLL) stay null, so the UI keeps its older note.
    [Fact]
    public async Task InvokeFunctionAsync_ReadsTheTemplateVerdict()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000", ["instance_template"] = "template",
            ["template_owner_name"] = "Default__Character", ["nonstatic_on_template"] = true,
        });

        var r = await CreateService().InvokeFunctionAsync("Jump", className: "CharacterMovementComponent",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("template", r.InstanceTemplate);
        Assert.Equal("Default__Character", r.TemplateOwnerName);
        Assert.True(r.NonStaticOnTemplate);
    }

    // [VND9-03] The reply carries each returned or out string's text by offset; an unread one is null, and an older
    // DLL's reply (no str_results) leaves the map empty.
    [Fact]
    public async Task InvokeFunctionAsync_ReadsTheReturnedStrings()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000",
            ["str_results"] = new JsonArray
            {
                new JsonObject { ["off"] = 16, ["name"] = "ReturnValue", ["text"] = "Hello", ["read"] = true },
                new JsonObject { ["off"] = 32, ["name"] = "OutBad", ["text"] = "", ["read"] = false },
            },
        });

        var r = await CreateService().InvokeFunctionAsync("GetDisplayName", className: "Actor",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("Hello", r.StringResults[16]);
        Assert.True(r.StringResults.ContainsKey(32));
        Assert.Null(r.StringResults[32]);

        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000" });
        var old = await CreateService().InvokeFunctionAsync("GetDisplayName", className: "Actor",
            ct: TestContext.Current.CancellationToken);
        Assert.Empty(old.StringResults);
    }

    [Fact]
    public async Task SetDebugCameraDetailedAsync_ReadsTheStateAndTheTemplateVerdict()
    {
        // [INVOKE-NONSTATIC-ON-CDO] set_debug_camera says when its toggle ran on the CheatManager's class default object.
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["state"] = 0, ["nonstatic_on_template"] = true });

        var r = await CreateService().SetDebugCameraDetailedAsync(true, TestContext.Current.CancellationToken);

        Assert.Equal(0, r.State);
        Assert.True(r.NonStaticOnTemplate);
    }

    [Fact]
    public async Task SetDebugCameraDetailedAsync_control_an_older_dll_sends_no_verdict()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["state"] = 1 });

        var r = await CreateService().SetDebugCameraDetailedAsync(true, TestContext.Current.CancellationToken);

        Assert.Equal(1, r.State);
        Assert.Null(r.NonStaticOnTemplate);
    }

    [Fact]
    public async Task InvokeFunctionAsync_control_an_older_dll_sends_no_template_verdict()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000" });

        var r = await CreateService().InvokeFunctionAsync("Jump", className: "X",
            ct: TestContext.Current.CancellationToken);

        Assert.Null(r.InstanceTemplate);
        Assert.Null(r.NonStaticOnTemplate);
    }

    [Fact]
    public async Task InvokeFunctionAsync_control_an_older_dll_sends_no_pick()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["result"] = 0, ["instance_addr"] = "0x1000" });

        var r = await CreateService().InvokeFunctionAsync("God", className: "CheatManager",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("", r.InstancePick);
        Assert.Equal("", r.InstanceName);
        Assert.Equal("", r.InstanceClassName);
    }

    [Fact]
    public async Task InvokeFunctionAsync_NoExpectClassAddr_OmitsTheKey()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "invoke_function")
                lastReq = req;
            return new JsonObject { ["ok"] = true, ["result"] = 0 };
        });

        await CreateService().InvokeFunctionAsync("DoThing", instanceAddr: "0x1000",
            ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.False(lastReq!.ContainsKey("expect_class_addr"));
    }

    [Fact]
    public void ParamBufferBuilder_ClassifiesStringTypes()
    {
        Assert.True(ParamBufferBuilder.IsStringType("StrProperty"));
        Assert.True(ParamBufferBuilder.IsStringType("Utf8StrProperty"));
        Assert.True(ParamBufferBuilder.IsStringType("AnsiStrProperty"));
        Assert.False(ParamBufferBuilder.IsStringType("IntProperty"));

        Assert.True(ParamBufferBuilder.IsWideString("StrProperty"));
        Assert.False(ParamBufferBuilder.IsWideString("Utf8StrProperty"));
        Assert.False(ParamBufferBuilder.IsWideString("AnsiStrProperty"));
    }

    [Fact]
    public async Task InitAsync_ParsesResponse()
    {
        int callCount = 0;
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            callCount++;
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 504 };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["gnames"] = "0x7FF600B56780",
                    ["object_count"] = 58432
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal(504, state.UEVersion);
        Assert.True(state.VersionDetected);  // Default when field absent
        Assert.Equal("0x7FF600A12340", state.GObjectsAddr);
        Assert.Equal(58432, state.ObjectCount);
        // init + get_pointers + get_offsets. The third fetches the DLL's offset-validation
        // verdict; unfetched, nothing could tell the user the walker was running on
        // unmeasured defaults. Kept as an exact count deliberately — this assertion is what would catch an
        // accidental extra round-trip being added to the connect path.
        Assert.Equal(3, callCount);
    }

    [Fact]
    public async Task InitAsync_ParsesUserOverrideAndLowConfidence()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 427,
                    ["version_detected"] = true,
                    ["is_user_override"] = true,
                    ["is_low_confidence"] = false,
                    ["publisher_thumbprint"] = "SQUARE_ENIX",
                };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["gnames"] = "0x7FF600B56780",
                    ["object_count"] = 1024,
                    ["ue_version"] = 427,
                    ["is_user_override"] = true,
                    ["publisher_thumbprint"] = "SQUARE_ENIX",
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal(427, state.UEVersion);
        Assert.True(state.IsUserOverride);
        Assert.False(state.IsLowConfidence);
        Assert.Equal("SQUARE_ENIX", state.PublisherThumbprint);
    }

    [Fact]
    public async Task InitAsync_ReadsTheSymbolExportNames()
    {
        // [AOBM-EXPORT-GWORLD-AOB] A symbol-export winner has no AOB triple; its export name is what SYM can anchor on.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 506 };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                    ["gworld"] = "0x7FF8B739CB88",
                    ["gworld_aob"] = "",
                    ["gworld_export"] = "?GWorld@@3VUWorldProxy@@A",
                    ["gengine"] = "0x7FF8B739F768",
                    ["gengine_export"] = "?GEngine@@3PEAVUEngine@@EA",
                    ["gobjects_export"] = "?GUObjectArray@@3VFUObjectArray@@A",
                    ["gobjects_adjustment"] = -16,
                    ["gnames_adjustment"] = -8,
                    ["object_count"] = 0,
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal("?GWorld@@3VUWorldProxy@@A", state.GWorldExport);
        Assert.Equal("?GEngine@@3PEAVUEngine@@EA", state.GEngineExport);
        Assert.Equal("?GUObjectArray@@3VFUObjectArray@@A", state.GObjectsExport);   // [AOBM-EXPORT-SYM-REST]
        Assert.Equal(-16, state.GObjectsAdjustment);   // [AOBM-GWORLD-GENAOB]
        Assert.Equal(-8, state.GNamesAdjustment);
    }

    [Fact]
    public async Task InitAsync_ParsesLowConfidenceFlag()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 504,
                    ["version_detected"] = true,
                    ["is_user_override"] = false,
                    ["is_low_confidence"] = true,
                };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                    ["object_count"] = 0,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.True(state.IsLowConfidence);
        Assert.False(state.IsUserOverride);
    }

    [Fact]
    public async Task GetPointersAsync_CarriesPreUE4SentinelAndRefusalFlag()
    {
        // A pre-UE4 (UE3) refusal reaches the UI as ue_version = 300 (the sentinel) plus
        // is_version_too_old = true. Both must survive the get_pointers-only path, because the
        // sentinel is the ONLY thing that tells PointerPanelViewModel which of the two refusal
        // banners to show — there is deliberately no extra pipe field for it.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 300,
                    ["is_version_too_old"] = true,
                    ["gobjects"] = "0x0",
                    ["gnames"] = "0x0",
                    ["object_count"] = 0,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.Equal(300, state.UEVersion);
        Assert.True(state.IsVersionTooOld);
    }

    [Fact]
    public async Task GetPointersAsync_OmittedRefusalFlagReadsAsNotGated()
    {
        // An older DLL omits is_version_too_old entirely; "not gated" is the right default.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 504,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.False(state.IsVersionTooOld);
        // [VND13-B1] Likewise for the shifted-head refusal: an older DLL never sends it.
        Assert.False(state.IsUObjectHeadShifted);
    }

    [Fact]
    public async Task GetPointersAsync_CarriesTheShiftedUObjectHeadRefusal()
    {
        // [VND13-B1] GObjects refused because its objects keep ClassPrivate at +0x18: the pointers payload says so, and
        // it is not the version gate.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 417,
                    ["is_version_too_old"] = false,
                    ["is_uobject_head_shifted"] = true,
                    ["gobjects"] = "0x0",
                    ["gnames"] = "0x2",
                    ["object_count"] = 0,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.True(state.IsUObjectHeadShifted);
        Assert.False(state.IsVersionTooOld);
    }

    [Fact]
    public async Task GetPointersAsync_CarriesAutoPending()
    {
        // [UE-OVERRIDE-HINT-AUTO] Auto chosen with no detection on record to hand back: the override's version stays
        // in force until the next launch, and every refresh -- a reconnect included -- must keep saying so.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 427,
                    ["is_user_override"] = true,
                    ["auto_pending"] = true,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.True(state.IsAutoPending);
        Assert.True(state.IsUserOverride);
    }

    [Fact]
    public async Task GetPointersAsync_OmittedAutoPendingReadsAsNotPending()
    {
        // An older DLL omits auto_pending; it never restored Auto in-process, so "not pending" is the right default.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 504,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.False(state.IsAutoPending);
    }

    [Fact]
    public async Task GetPointersAsync_CarriesOverrideContradicted()
    {
        // [OVERRIDE-REVIEW2-LOWS] An override saved before the DLL refused a version the UFunctions contradict, or chosen
        // before any scan, is applied at every launch; get_pointers says so, and every refresh must keep saying it.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 417,
                    ["is_user_override"] = true,
                    ["override_contradicted"] = true,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.True(state.IsOverrideContradicted);
        Assert.True(state.IsUserOverride);
    }

    [Fact]
    public async Task GetPointersAsync_OmittedOverrideContradictedReadsAsFitting()
    {
        // An older DLL omits override_contradicted; it never measured the override in force against anything it could
        // publish, so no note is the right default.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 417,
                    ["is_user_override"] = true,
                    ["gobjects"] = "0x1",
                    ["gnames"] = "0x2",
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.False(state.IsOverrideContradicted);
    }

    [Theory]
    [InlineData("restored", "restored the detection on record")]
    [InlineData("no_detection", "Auto applies at the next launch")]
    [InlineData("stale_detection", "Auto applies at the next launch")]
    [InlineData("too_old", "Auto applies at the next launch")]
    public async Task SetUeVersionOverrideAsync_Auto_LogsWhatTheDllDid(string outcome, string expected)
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_ue_version_override")
                return new JsonObject { ["ok"] = true, ["auto_restore"] = outcome };
            return new JsonObject { ["ok"] = true, ["gobjects"] = "0x1", ["gnames"] = "0x2" };
        });

        await CreateService().SetUeVersionOverrideAsync(0, persist: true, TestContext.Current.CancellationToken);

        Assert.Contains(_log.Messages, m => m.Contains("override cleared") && m.Contains(expected));
    }

    /// <summary>[PIPE-PER-PROCESS-2026-11-06] `persisted` is the write's answer. A refused clear proves only
    /// that the clear was not written -- an override saved earlier still applies at the next launch, and whether one was
    /// saved is not known here -- so the log says that, and never promises "Auto applies at the next launch". Even with
    /// no override in force in this session one may be on disk (an Auto whose write failed, then a refused pick), so
    /// not_overridden says both.</summary>
    [Theory]
    [InlineData("no_detection", "an override saved there earlier still applies at the next launch")]
    [InlineData("stale_detection", "an override saved there earlier still applies at the next launch")]
    [InlineData("too_old", "an override saved there earlier still applies at the next launch")]
    [InlineData("restored", "an override saved there earlier still applies at the next launch")]
    [InlineData("not_overridden", "no override was in force")]
    public async Task SetUeVersionOverrideAsync_Auto_ARefusedWriteIsLoggedAsWhatItProves(string outcome, string expected)
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_ue_version_override")
                return new JsonObject { ["ok"] = true, ["auto_restore"] = outcome, ["persisted"] = false };
            return new JsonObject { ["ok"] = true, ["gobjects"] = "0x1", ["gnames"] = "0x2" };
        });

        await CreateService().SetUeVersionOverrideAsync(0, persist: true, TestContext.Current.CancellationToken);

        var line = Assert.Single(_log.Messages, m => m.Contains("override cleared"));
        Assert.Contains("persisted=False", line);
        Assert.DoesNotContain("Auto applies at the next launch", line);
        Assert.Contains(expected, line);
        Assert.Contains("an override saved there earlier still applies at the next launch", line);
    }

    [Fact]
    public void DescribeAutoRestore_NamesEveryOutcomeTheDllSends()
    {
        // The wire names are the DLL's (Flamme::AutoRestoreName). Read them from the header, so one added there cannot
        // reach the log as "the DLL did not say".
        var d = new DirectoryInfo(AppContext.BaseDirectory);
        while (d != null && !File.Exists(Path.Combine(d.FullName, "build.ps1"))) d = d.Parent;
        string flamme = File.ReadAllText(Path.Combine(
            d?.FullName ?? throw new DirectoryNotFoundException("repo root"), "dll", "src", "Flamme.h")).Replace("\r\n", "\n");
        int start = flamme.IndexOf("constexpr const char* AutoRestoreName(", StringComparison.Ordinal);
        Assert.True(start >= 0, "Flamme::AutoRestoreName not found");
        int end = flamme.IndexOf("\n}\n", start, StringComparison.Ordinal);
        var names = System.Text.RegularExpressions.Regex.Matches(flamme[start..end], "return \"([a-z_]+)\";")
            .Select(m => m.Groups[1].Value).Where(n => n != "unknown").ToList();
        Assert.Equal(5, names.Count);

        string silent = DumpService.DescribeAutoRestore(null);
        var described = names.Select(DumpService.DescribeAutoRestore).ToList();
        Assert.All(described, s => Assert.NotEqual(silent, s));
        Assert.Equal(described.Count, described.Distinct().Count());
    }

    [Fact]
    public async Task SetUeVersionOverrideAsync_SendsCorrectPayloadAndRefetches()
    {
        JsonObject? lastOverrideReq = null;
        int getPointersCount = 0;
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_ue_version_override")
            {
                lastOverrideReq = req;
                return new JsonObject
                {
                    ["ok"] = true,
                    ["ue_version"] = 427,
                    ["is_user_override"] = true,
                    ["persisted"] = true,
                };
            }
            if (cmd == "get_pointers")
            {
                getPointersCount++;
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 5,
                    ["ue_version"] = 427,
                    ["is_user_override"] = true,
                };
            }
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.SetUeVersionOverrideAsync(427, persist: true, TestContext.Current.CancellationToken);

        Assert.NotNull(lastOverrideReq);
        Assert.Equal(427, lastOverrideReq!["version"]?.GetValue<int>());
        Assert.True(lastOverrideReq["persist"]?.GetValue<bool>());
        Assert.Equal(427, state.UEVersion);
        Assert.True(state.IsUserOverride);
        Assert.Equal(1, getPointersCount);   // SetUeVersionOverride re-fetches state once
    }

    [Fact]
    public async Task SetUeVersionOverrideAsync_ZeroClearsOverride()
    {
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_ue_version_override")
            {
                lastReq = req;
                return new JsonObject { ["ok"] = true, ["is_user_override"] = false };
            }
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 0,
                    ["is_user_override"] = false,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.SetUeVersionOverrideAsync(0, persist: true, TestContext.Current.CancellationToken);

        Assert.Equal(0, lastReq!["version"]?.GetValue<int>());
        Assert.False(state.IsUserOverride);
    }

    [Fact]
    public async Task SetInvokeTimeoutAsync_SendsCorrectPayloadAndRefetches()
    {
        // The Meltopia shape: GameThreadDispatch invoke timeout (5s) errors fire on
        // Blueprint widget delegates. UI raises the timeout to 15s for that game; the
        // value must round-trip and surface in the next state.
        JsonObject? lastReq = null;
        int getPointersCount = 0;
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_invoke_timeout")
            {
                lastReq = req;
                return new JsonObject
                {
                    ["ok"] = true,
                    ["invoke_timeout_ms"] = 15000,
                    ["persisted"] = true,
                };
            }
            if (cmd == "get_pointers")
            {
                getPointersCount++;
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 5,
                    ["invoke_timeout_ms"] = 15000,
                };
            }
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.SetInvokeTimeoutAsync(15000, persist: true, TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.Equal(15000, lastReq!["timeout_ms"]?.GetValue<int>());
        Assert.True(lastReq["persist"]?.GetValue<bool>());
        Assert.Equal(15000, state.InvokeTimeoutMs);
        Assert.Equal(1, getPointersCount);   // SetInvokeTimeout re-fetches state once
    }

    [Fact]
    public async Task SetInvokeTimeoutAsync_ZeroClearsOverride()
    {
        // 0 → DLL clears the override and reverts to Stark::kDefaultInvokeTimeoutMs (5000).
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_invoke_timeout")
            {
                lastReq = req;
                return new JsonObject { ["ok"] = true, ["invoke_timeout_ms"] = 5000 };
            }
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 0,
                    ["invoke_timeout_ms"] = 5000,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.SetInvokeTimeoutAsync(0, persist: true, TestContext.Current.CancellationToken);

        Assert.Equal(0, lastReq!["timeout_ms"]?.GetValue<int>());
        Assert.Equal(5000, state.InvokeTimeoutMs);
    }

    [Fact]
    public async Task GetPointersAsync_DefaultsInvokeTimeoutWhenAbsent()
    {
        // Old DLL builds (or response paths) won't include invoke_timeout_ms.
        // EngineState should fall back to 5000 (the Stark default), not 0.
        _pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 0,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);
        Assert.Equal(5000, state.InvokeTimeoutMs);
    }

    [Fact]
    public async Task InitAsync_ParsesVersionDetectedFalse()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 504, ["version_detected"] = false };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["gnames"] = "0x7FF600B56780",
                    ["object_count"] = 32759,
                    ["version_detected"] = false
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal(504, state.UEVersion);
        Assert.False(state.VersionDetected);
    }

    // BuildEngineState must read ptrs["version_detected"], not lean on a `bool versionDetected = true`
    // default with no "absent" sentinel: if only InitAsync passes the real value, the honest
    // "⚠ Version not detected — inferred from engine analysis (custom UE build?)" badge
    // (PointerPanelViewModel.ShowVersionWarning) shows after connect and then VANISHES on the
    // next pointer refresh. The DLL puts the field on every snapshot (Fern.cpp
    // FillPointerSnapshot) — the UI has to read it.
    [Fact]
    public async Task GetPointersAsync_ParsesVersionDetectedFalse()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["gnames"] = "0x7FF600B56780",
                    ["object_count"] = 32759,
                    ["ue_version"] = 504,
                    ["version_detected"] = false,
                    ["is_low_confidence"] = true,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.Equal(504, state.UEVersion);
        Assert.False(state.VersionDetected);
        // is_low_confidence is read from the wire too (bool? param) — pin it so the two
        // flags can't diverge.
        Assert.True(state.IsLowConfidence);
    }

    [Fact]
    public async Task GetPointersAsync_VersionDetectedDefaultsTrueWhenFieldAbsent()
    {
        // A DLL that predates the flag omits it → "detected", i.e. no warning badge.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["gobjects"] = "0x10",
            ["gnames"] = "0x20",
            ["object_count"] = 1,
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.True(state.VersionDetected);
        Assert.False(state.IsLowConfidence);
    }

    // Any refresh routed through GetPointersAsync (invoke-timeout change, UE version
    // override) must keep VersionDetected, not reset it to the `= true` default.
    // Models The Adventures of Elliot: ueVersion=504, versionDetected=false, lowConfidence=true.
    [Fact]
    public async Task SetInvokeTimeoutAsync_PreservesVersionDetectedFalse()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "set_invoke_timeout")
                return new JsonObject { ["ok"] = true, ["invoke_timeout_ms"] = 15000, ["persisted"] = true };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x10",
                    ["gnames"] = "0x20",
                    ["object_count"] = 5,
                    ["ue_version"] = 504,
                    ["version_detected"] = false,
                    ["is_low_confidence"] = true,
                    ["is_user_override"] = false,
                    ["invoke_timeout_ms"] = 15000,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.SetInvokeTimeoutAsync(15000, persist: true, TestContext.Current.CancellationToken);

        Assert.Equal(15000, state.InvokeTimeoutMs);
        Assert.False(state.VersionDetected);   // warning badge must survive the refresh
        Assert.True(state.IsLowConfidence);
        Assert.False(state.IsUserOverride);
    }

    [Fact]
    public async Task GetScanStatusAsync_CompletionParsesVersionDetectedFalse()
    {
        // scan_status completion carries the same FillPointerSnapshot payload as get_pointers.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["running"] = false,
            ["phase"] = 3,
            ["status_text"] = "Complete",
            ["scanned"] = true,
            ["gobjects"] = "0x10",
            ["gnames"] = "0x20",
            ["object_count"] = 7,
            ["ue_version"] = 504,
            ["version_detected"] = false,
        });

        var svc = CreateService();
        var status = await svc.GetScanStatusAsync(TestContext.Current.CancellationToken);

        Assert.NotNull(status.EngineState);
        Assert.Equal(504, status.EngineState!.UEVersion);
        Assert.False(status.EngineState.VersionDetected);
    }

    // [SCAN-OFFSETS-VERDICT-2026-12-29] scan_status does not say whether the offsets were measured, so it is asked for:
    // without it the state reads "validated" and the warning never shows after a Start Scan.
    [Fact]
    public async Task GetScanStatusAsync_CompletionCarriesTheOffsetsVerdict()
    {
        _pipe.SetHandler(req => (string?)req["cmd"] == "get_offsets"
            ? new JsonObject { ["ok"] = true, ["validated"] = false }
            : new JsonObject { ["ok"] = true, ["running"] = false, ["phase"] = 7, ["scanned"] = true, ["ue_version"] = 504 });

        var status = await CreateService().GetScanStatusAsync(TestContext.Current.CancellationToken);

        Assert.False(status.EngineState!.OffsetsValidated);
    }

    [Fact]
    public async Task GetObjectCountAsync_ReturnsCount()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["count"] = 12345 });

        var svc = CreateService();
        var count = await svc.GetObjectCountAsync(TestContext.Current.CancellationToken);

        Assert.Equal(12345, count);
    }

    [Fact]
    public async Task GetRelatedObjectsAsync_ParsesGraphAndPreservesOrder()
    {
        _pipe.SetHandler(req =>
        {
            Assert.Equal("get_related_objects", req["cmd"]?.GetValue<string>());
            Assert.Equal("0x7FF6AA00", req["addr"]?.GetValue<string>());
            return new JsonObject
            {
                ["ok"] = true,
                ["query_addr"] = "0x7FF6AA00",
                ["related"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["addr"] = "0x7FF6AA00", ["index"] = 100,
                        ["name"] = "BP_Enemy_C_0", ["class"] = "BP_Enemy_C",
                        ["relation"] = "Self", ["field_name"] = "",
                        ["field_offset"] = -1, ["depth"] = 0, ["parent_addr"] = "0x0",
                    },
                    new JsonObject
                    {
                        ["addr"] = "0x7FF6BB00", ["index"] = 200,
                        ["name"] = "AbilitySystem_0", ["class"] = "AbilitySystemComponent",
                        ["relation"] = "AbilitySystem (ASC)", ["field_name"] = "AbilitySystem",
                        ["field_offset"] = 0x2A8, ["depth"] = 1, ["parent_addr"] = "0x7FF6AA00",
                    },
                    new JsonObject
                    {
                        ["addr"] = "0x7FF6CC00", ["index"] = 300,
                        ["name"] = "HealthSet_0", ["class"] = "MyHealthAttributeSet",
                        ["relation"] = "AttributeSet", ["field_name"] = "SpawnedAttributes[0]",
                        ["field_offset"] = 0x1B0, ["depth"] = 2, ["parent_addr"] = "0x7FF6BB00",
                    },
                },
            };
        });

        var svc = CreateService();
        var result = await svc.GetRelatedObjectsAsync("0x7FF6AA00", ct: TestContext.Current.CancellationToken);

        Assert.Equal("0x7FF6AA00", result.QueryAddress);
        Assert.Equal(3, result.Related.Count);

        var self = result.Related[0];
        Assert.Equal("Self", self.Relation);
        Assert.Equal("BP_Enemy_C", self.ClassName);

        var asc = result.Related[1];
        Assert.Equal("AbilitySystem (ASC)", asc.Relation);
        Assert.Equal(0x2A8, asc.FieldOffset);
        Assert.Equal(1, asc.Depth);
        Assert.Equal("0x7FF6AA00", asc.ParentAddress);

        var attr = result.Related[2];
        Assert.Equal("AttributeSet", attr.Relation);
        Assert.Equal(2, attr.Depth);
        Assert.Equal("SpawnedAttributes[0]", attr.FieldName);
        Assert.Contains("0x1B0", attr.FieldDisplay);   // offset hint surfaced
    }

    [Fact]
    public async Task GetRelatedObjectsAsync_CarriesEachStopCause()
    {
        // [W4-RELATED-STOPS] One key per cause on the wire; each must reach the model on its own.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["related"] = new JsonArray(),
            ["stops"] = new JsonObject
            {
                ["result_cap_hit"] = true, ["owned_cap_hit"] = false, ["visit_cap_hit"] = true,
                ["deadline_hit"] = false, ["cancelled"] = true,
                ["max_results"] = 128, ["max_owned"] = 64, ["max_visited"] = 200000L, ["deadline_ms"] = 8000L,
            },
        });

        var result = await CreateService().GetRelatedObjectsAsync("0x1", ct: TestContext.Current.CancellationToken);

        var s = Assert.IsType<RelatedObjectsStops>(result.Stops);
        Assert.True(s.ResultCapHit);
        Assert.False(s.OwnedCapHit);
        Assert.True(s.VisitCapHit);
        Assert.False(s.DeadlineHit);
        Assert.True(s.Cancelled);
        Assert.Equal(128, s.MaxResults);
        Assert.Equal(64, s.MaxOwned);
        Assert.Equal(200000L, s.MaxVisited);
        Assert.Equal(8000L, s.DeadlineMs);
    }

    [Fact]
    public async Task GetRelatedObjectsAsync_AnOlderDllWithoutStops_LeavesThemNull()
    {
        // The control: no "stops" key reads as "not said", never as "complete".
        _pipe.SetHandler(req => new JsonObject { ["ok"] = true, ["related"] = new JsonArray() });

        var result = await CreateService().GetRelatedObjectsAsync("0x1", ct: TestContext.Current.CancellationToken);

        Assert.Null(result.Stops);
    }

    [Fact]
    public async Task TeleportGetMarkersAsync_CarriesTheParentRelativeFlag()
    {
        // [W2-MARKER-PARENTREL] Each marker, and the "last" sentinel, say whether they were saved from a
        // parent-relative read; the key is absent on a healthy one.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["markers"] = new JsonArray
            {
                new JsonObject { ["slot"] = 0, ["valid"] = true, ["x"] = 1.0, ["map"] = "M", ["parent_relative"] = true },
                new JsonObject { ["slot"] = 1, ["valid"] = true, ["x"] = 2.0, ["map"] = "M" },
                new JsonObject { ["slot"] = -1, ["valid"] = true, ["x"] = 3.0, ["map"] = "M", ["parent_relative"] = true },
            },
        });

        var list = await CreateService().TeleportGetMarkersAsync(TestContext.Current.CancellationToken);

        Assert.True(list[0].ParentRelative);
        Assert.False(list[1].ParentRelative);
        Assert.True(list[2].ParentRelative);
    }

    [Fact]
    public async Task WalkClassAsync_CarriesEachContainerInnersEnum()
    {
        // [A4-USMAP-CONTAINER-ENUM] inner_enum / elem_enum / key_enum / value_enum are additive wire keys.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["class"] = new JsonObject { ["name"] = "C", ["fields"] = new JsonArray
            {
                new JsonObject { ["name"] = "Items", ["type"] = "ArrayProperty", ["inner_type"] = "ByteProperty", ["inner_enum"] = "EA" },
                new JsonObject { ["name"] = "Tags", ["type"] = "SetProperty", ["elem_type"] = "EnumProperty", ["elem_enum"] = "EB" },
                new JsonObject
                {
                    ["name"] = "Lookup", ["type"] = "MapProperty",
                    ["key_type"] = "ByteProperty", ["key_enum"] = "EC",
                    ["value_type"] = "EnumProperty", ["value_enum"] = "ED",
                },
            } },
        });

        var model = await CreateService().WalkClassAsync("0x1", TestContext.Current.CancellationToken);

        Assert.Equal("EA", model.Fields[0].InnerEnumName);
        Assert.Equal("EB", model.Fields[1].ElemEnumName);
        Assert.Equal("EC", model.Fields[2].KeyEnumName);
        Assert.Equal("ED", model.Fields[2].ValueEnumName);
    }

    [Fact]
    public async Task WalkClassAsync_CarriesTheEnumUnderlyingType()
    {
        // [USMAP-ENUM-SIGNEDNESS] enum_underlying is a new, additive wire key.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["class"] = new JsonObject { ["name"] = "C", ["fields"] = new JsonArray
            {
                new JsonObject { ["name"] = "Space", ["type"] = "EnumProperty", ["enum_name"] = "ESpace", ["enum_underlying"] = "Int8Property" },
                new JsonObject { ["name"] = "Old", ["type"] = "EnumProperty", ["enum_name"] = "EOld" },
            } },
        });

        var model = await CreateService().WalkClassAsync("0x1", TestContext.Current.CancellationToken);

        Assert.Equal("Int8Property", model.Fields[0].EnumUnderlyingType);
        Assert.Equal("", model.Fields[1].EnumUnderlyingType);   // an older DLL sends none
    }

    [Fact]
    public async Task WalkClassAsync_CarriesEachContainerObjClass()
    {
        // [SDK-CONTAINER-OBJCLASS] key_obj_class / value_obj_class / elem_obj_class are additive wire keys.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["class"] = new JsonObject { ["name"] = "C", ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "ByName", ["type"] = "MapProperty",
                    ["key_type"] = "ClassProperty", ["key_obj_class"] = "BlueprintGeneratedClass",
                    ["value_type"] = "ObjectProperty", ["value_obj_class"] = "Actor",
                },
                new JsonObject { ["name"] = "Watched", ["type"] = "SetProperty", ["elem_type"] = "WeakObjectProperty", ["elem_obj_class"] = "Pawn" },
                new JsonObject { ["name"] = "Old", ["type"] = "SetProperty", ["elem_type"] = "ObjectProperty" },
            } },
        });

        var model = await CreateService().WalkClassAsync("0x1", TestContext.Current.CancellationToken);

        Assert.Equal("BlueprintGeneratedClass", model.Fields[0].KeyObjClass);
        Assert.Equal("Actor", model.Fields[0].ValueObjClass);
        Assert.Equal("Pawn", model.Fields[1].ElemObjClass);
        Assert.Equal("", model.Fields[2].ElemObjClass);   // an older DLL sends none
    }

    [Fact]
    public async Task WalkClassAsync_CarriesEachMetaClass()
    {
        // [SDK-METACLASS] meta_class / inner_meta_class / key_meta_class / value_meta_class / elem_meta_class are
        // new, additive wire keys; obj_class keeps meaning the PropertyClass.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["class"] = new JsonObject { ["name"] = "C", ["fields"] = new JsonArray
            {
                new JsonObject { ["name"] = "Pawn", ["type"] = "ClassProperty", ["obj_class"] = "Class", ["meta_class"] = "Pawn" },
                new JsonObject { ["name"] = "Mods", ["type"] = "ArrayProperty", ["inner_type"] = "ClassProperty", ["inner_meta_class"] = "CameraModifier" },
                new JsonObject
                {
                    ["name"] = "Map", ["type"] = "MapProperty",
                    ["key_type"] = "ClassProperty", ["key_meta_class"] = "PlatformSettings",
                    ["value_type"] = "SoftClassProperty", ["value_meta_class"] = "Actor",
                },
                new JsonObject { ["name"] = "Set", ["type"] = "SetProperty", ["elem_type"] = "SoftClassProperty", ["elem_meta_class"] = "Widget" },
                new JsonObject { ["name"] = "Old", ["type"] = "ClassProperty", ["obj_class"] = "Class" },
            } },
        });

        var model = await CreateService().WalkClassAsync("0x1", TestContext.Current.CancellationToken);

        Assert.Equal("Pawn", model.Fields[0].MetaClassName);
        Assert.Equal("Class", model.Fields[0].ObjClassName);
        Assert.Equal("CameraModifier", model.Fields[1].InnerMetaClass);
        Assert.Equal("PlatformSettings", model.Fields[2].KeyMetaClass);
        Assert.Equal("Actor", model.Fields[2].ValueMetaClass);
        Assert.Equal("Widget", model.Fields[3].ElemMetaClass);
        Assert.Equal("", model.Fields[4].MetaClassName);   // an older DLL sends none
    }

    [Fact]
    public async Task ListEnumsDetailedAsync_CarriesTheFailedLatchAndTheTruncation()
    {
        // [P1-ENUMNAMES] list_enums can answer ok with every UEnum's entries empty; the reply says why.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["enums"] = new JsonArray
            {
                new JsonObject { ["addr"] = "0x1", ["name"] = "ENetRole", ["entries"] = new JsonArray() },
            },
            ["enum_names_failed"] = true,
            ["truncated"] = true,
        });

        var r = await CreateService().ListEnumsDetailedAsync(TestContext.Current.CancellationToken);

        Assert.Single(r.Enums);
        Assert.True(r.EnumNamesFailed);
        Assert.True(r.Truncated);
    }

    [Theory]
    [InlineData(true, false)]
    [InlineData(false, true)]
    public async Task ListEnumsDetailedAsync_ReadsEachFlagFromItsOwnKey(bool failed, bool truncated)
    {
        // The test above sets both keys, so a swapped or duplicated key would pass it.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true, ["enums"] = new JsonArray(), ["enum_names_failed"] = failed, ["truncated"] = truncated,
        });

        var r = await CreateService().ListEnumsDetailedAsync(TestContext.Current.CancellationToken);

        Assert.Equal(failed, r.EnumNamesFailed);
        Assert.Equal(truncated, r.Truncated);
    }

    [Fact]
    public async Task DetectCurrentTargetAsync_ParsesChainAndPreservesCandidateOrder()
    {
        _pipe.SetHandler(req =>
        {
            Assert.Equal("get_current_target", req["cmd"]?.GetValue<string>());
            Assert.Equal(8, req["max_candidates"]?.GetValue<int>());
            return new JsonObject
            {
                ["ok"] = true,
                ["resolved"] = true,
                ["world"] = "0x1AD0000",
                ["player_controller"] = "0x7FF6AA00",
                ["player_pawn"] = "0x7FF6BB00",
                ["note"] = "Detected target: Enemy_0 (BP_Enemy_C) — score 95 via CurrentTarget.",
                ["candidates"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["addr"] = "0x7FF6CC00", ["index"] = 500,
                        ["name"] = "Enemy_0", ["class"] = "BP_Enemy_C",
                        ["score"] = 95, ["source_addr"] = "0x7FF6AA00",
                        ["source_class"] = "BP_PlayerController_C",
                        ["field_name"] = "CurrentTarget", ["field_offset"] = 0x3C0,
                        ["reason"] = "field 'CurrentTarget', is-Pawn",
                    },
                    new JsonObject
                    {
                        ["addr"] = "0x7FF6DD00", ["index"] = 600,
                        ["name"] = "Ally_0", ["class"] = "BP_Ally_C",
                        ["score"] = 45, ["source_addr"] = "0x7FF6BB00",
                        ["source_class"] = "BP_Pawn_C",
                        ["field_name"] = "FocusActor", ["field_offset"] = -1,
                        ["reason"] = "field 'FocusActor', is-Pawn",
                    },
                },
            };
        });

        var svc = CreateService();
        var result = await svc.DetectCurrentTargetAsync(ct: TestContext.Current.CancellationToken);

        Assert.True(result.Resolved);
        Assert.Equal("0x7FF6BB00", result.PlayerPawn);
        Assert.StartsWith("Detected target", result.Note);
        Assert.Equal(2, result.Candidates.Count);

        var top = result.Candidates[0];   // order preserved (server ranks best-first)
        Assert.Equal("Enemy_0", top.Name);
        Assert.Equal(95, top.Score);
        Assert.Equal("CurrentTarget", top.FieldName);
        Assert.Equal(0x3C0, top.FieldOffset);
        Assert.Contains("CurrentTarget", top.ScoreDisplay);

        var second = result.Candidates[1];
        Assert.Equal("Ally_0", second.Name);
        Assert.Equal(-1, second.FieldOffset);   // container/path edge tolerated
    }

    [Fact]
    public async Task ResolveGameEngineAsync_ParsesFoundEngine()
    {
        _pipe.SetHandler(req =>
        {
            Assert.Equal("resolve_game_engine", req["cmd"]?.GetValue<string>());
            return new JsonObject
            {
                ["ok"] = true,
                ["found"] = true,
                ["addr"] = "0x1AD12340",
                ["class"] = "GameEngine",
                ["game_viewport_ok"] = true,
                ["game_instance_ok"] = true,
            };
        });

        var svc = CreateService();
        var result = await svc.ResolveGameEngineAsync(TestContext.Current.CancellationToken);

        Assert.True(result.Found);
        Assert.Equal("0x1AD12340", result.Address);
        Assert.Equal("GameEngine", result.ClassName);
        Assert.True(result.GameViewportOk);
        Assert.True(result.GameInstanceOk);
    }

    [Fact]
    public async Task ResolveGameEngineAsync_ParsesNotFound()
    {
        _pipe.SetHandler(req =>
        {
            Assert.Equal("resolve_game_engine", req["cmd"]?.GetValue<string>());
            return new JsonObject { ["ok"] = true, ["found"] = false };
        });

        var svc = CreateService();
        var result = await svc.ResolveGameEngineAsync(TestContext.Current.CancellationToken);

        Assert.False(result.Found);
        Assert.Equal("", result.Address);
        Assert.False(result.GameInstanceOk);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]   // a DLL older than the option: it answers the name test and does not say "derived"
    public async Task FindInstancesDerivedFrom_AsksByDerivation_AndSaysWhetherItWasAnswered(bool knows)
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = (JsonObject)req.DeepClone();
            var res = new JsonObject
            {
                ["ok"] = true, ["truncated"] = true,
                ["instances"] = new JsonArray(new JsonObject { ["addr"] = "0x10", ["name"] = "Hero_1", ["class"] = "BP_Hero_C" }),
            };
            if (knows) res["derived"] = true;
            return res;
        });

        var r = await CreateService().FindInstancesDerivedFromAsync("Character", 7, TestContext.Current.CancellationToken);

        Assert.Equal(("find_instances", "Character", true, 7), ((string?)sent!["cmd"], (string?)sent["class_name"], (bool?)sent["derived"], (int?)sent["limit"]));
        Assert.Equal((knows, true, "BP_Hero_C"), (r.Derived, r.Truncated, Assert.Single(r.Instances).ClassName));
    }

    [Fact]
    public async Task FindInstancesAsync_SendsNewestFirstFlag()
    {
        bool? sentNewestFirst = null;
        _pipe.SetHandler(req =>
        {
            sentNewestFirst = req["newest_first"]?.GetValue<bool>();
            return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
        });

        var svc = CreateService();
        await svc.FindInstancesAsync("BP_Enemy_C", newestFirst: true, ct: TestContext.Current.CancellationToken);

        Assert.True(sentNewestFirst);   // default path (false) is covered by every other find_instances test
    }

    /// <summary>A search the DLL cut short has read part of the objects: the Instance Finder must not show what it found
    /// as all there is. A DLL that does not say is one that never cut short.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    [InlineData(null)]
    public async Task FindInstances_CutShort_IsSaidOnTheInstanceFindersStatus(bool? aborted)
    {
        _pipe.SetHandler(_ =>
        {
            var r = new JsonObject
            {
                ["ok"] = true, ["scanned"] = 100, ["non_null"] = 90, ["named"] = 90,
                ["instances"] = new JsonArray(new JsonObject { ["addr"] = "0x10", ["name"] = "A_0", ["class"] = "A" }),
            };
            if (aborted is { } a) r["aborted"] = a;
            return r;
        });
        var vm = new UE5DumpUI.ViewModels.InstanceFinderViewModel(CreateService(), new MockLoggingService(), new MockPlatformService(Path.GetTempPath()))
        {
            SearchClassName = "A",
        };

        await vm.SearchCommand.ExecuteAsync(null);

        Assert.StartsWith("Found 1 instances", vm.StatusText);
        Assert.Equal(aborted == true, vm.StatusText.Contains(UE5DumpUI.Core.PartialResultNotice.Cancelled()));
    }

    [Fact]
    public async Task FindInstancesAsync_SendsClassAndNameFilter()
    {
        string? sentClass = null;
        string? sentName = null;
        _pipe.SetHandler(req =>
        {
            sentClass = req["class_name"]?.GetValue<string>();
            sentName = req["name_filter"]?.GetValue<string>();
            return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
        });

        var svc = CreateService();
        await svc.FindInstancesAsync("WB_HUD_MagicStone_C", nameFilter: "MagicStone",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("WB_HUD_MagicStone_C", sentClass);
        Assert.Equal("MagicStone", sentName);
    }

    [Fact]
    public async Task FindInstancesAsync_NameOnly_SendsEmptyClass()
    {
        string? sentClass = null;
        string? sentName = null;
        _pipe.SetHandler(req =>
        {
            sentClass = req["class_name"]?.GetValue<string>();
            sentName = req["name_filter"]?.GetValue<string>();
            return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
        });

        var svc = CreateService();
        await svc.FindInstancesAsync("", nameFilter: "MagicStone",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal("", sentClass);
        Assert.Equal("MagicStone", sentName);
    }

    [Fact]
    public async Task FindInstancesAsync_ParsesTruncatedFlag()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["truncated"] = true,
            ["instances"] = new JsonArray(),
        });

        var svc = CreateService();
        var result = await svc.FindInstancesAsync("Component",
            ct: TestContext.Current.CancellationToken);

        Assert.True(result.Truncated);
    }

    [Fact]
    public async Task FindInstancesAsync_TruncatedDefaultsFalse()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["instances"] = new JsonArray(),
        });

        var svc = CreateService();
        var result = await svc.FindInstancesAsync("PlayerController",
            ct: TestContext.Current.CancellationToken);

        Assert.False(result.Truncated);
    }

    [Fact]
    public async Task FindInstancesAsync_SendsExcludeClassesAndLimit()
    {
        JsonNode? sentExclude = null;
        int? sentLimit = null;
        _pipe.SetHandler(req =>
        {
            sentExclude = req["exclude_classes"];
            sentLimit = req["limit"]?.GetValue<int>();
            return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
        });

        var svc = CreateService();
        await svc.FindInstancesAsync("Actor", limit: 5000,
            excludeClasses: new[] { "WidgetTree", "SoundCue" },
            ct: TestContext.Current.CancellationToken);

        Assert.Equal(5000, sentLimit);
        var arr = Assert.IsType<JsonArray>(sentExclude);
        Assert.Equal(new[] { "WidgetTree", "SoundCue" },
            arr.Select(n => n!.GetValue<string>()));
    }

    [Fact]
    public async Task FindInstancesAsync_OmitsExcludeClasses_WhenEmpty()
    {
        bool hasKey = true;
        _pipe.SetHandler(req =>
        {
            // Absent (not just null) so the common no-exclude page stays byte-identical.
            hasKey = req.AsObject().ContainsKey("exclude_classes");
            return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
        });

        var svc = CreateService();
        await svc.FindInstancesAsync("PlayerController",
            excludeClasses: System.Array.Empty<string>(),
            ct: TestContext.Current.CancellationToken);

        Assert.False(hasKey);
    }

    [Fact]
    public async Task FindInstancesAsync_ParsesClassHistogramAndDistinct()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["instances"] = new JsonArray(),
            ["class_distinct"] = 137,
            ["class_histogram"] = new JsonArray
            {
                new JsonObject { ["class_name"] = "BP_Enemy_C", ["count"] = 42 },
                new JsonObject { ["class_name"] = "WidgetTree", ["count"] = 9 },
            },
        });

        var svc = CreateService();
        var result = await svc.FindInstancesAsync("Actor",
            ct: TestContext.Current.CancellationToken);

        Assert.Equal(137, result.ClassDistinct);
        Assert.Equal(2, result.ClassHistogram.Count);
        Assert.Equal("BP_Enemy_C", result.ClassHistogram[0].ClassName);
        Assert.Equal(42, result.ClassHistogram[0].Count);
        Assert.Equal("WidgetTree", result.ClassHistogram[1].ClassName);
        Assert.Equal(9, result.ClassHistogram[1].Count);
    }

    [Fact]
    public async Task WalkClassAsync_ParsesFields()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["class"] = new JsonObject
            {
                ["name"] = "BP_Player_C",
                ["full_path"] = "/Game/BP_Player.BP_Player_C",
                ["super_addr"] = "0x100",
                ["super_name"] = "Character",
                ["props_size"] = 1024,
                ["fields"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["addr"] = "0x200",
                        ["name"] = "Health",
                        ["type"] = "FloatProperty",
                        ["offset"] = 720,
                        ["size"] = 4
                    }
                }
            }
        });

        var svc = CreateService();
        var ci = await svc.WalkClassAsync("0x7FF000", TestContext.Current.CancellationToken);

        Assert.Equal("BP_Player_C", ci.Name);
        Assert.Equal(1024, ci.PropertiesSize);
        Assert.Single(ci.Fields);
        Assert.Equal("Health", ci.Fields[0].Name);
        Assert.Equal(720, ci.Fields[0].Offset);
    }

    [Fact]
    public async Task ReadMemAsync_DecodesHex()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["bytes"] = "48656C6C6F" });

        var svc = CreateService();
        var data = await svc.ReadMemAsync("0x100", 5, TestContext.Current.CancellationToken);

        Assert.Equal(5, data.Length);
        Assert.Equal((byte)'H', data[0]);
        Assert.Equal((byte)'o', data[4]);
    }

    [Fact]
    public async Task ErrorResponse_ThrowsException()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = "Object not found" });

        var svc = CreateService();
        var ex = await Assert.ThrowsAsync<InvalidOperationException>(
            () => svc.FindObjectAsync("/Game/Missing", TestContext.Current.CancellationToken));

        Assert.Contains("Object not found", ex.Message);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesInlineArrayElements()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "TestObj",
            ["class"] = "Actor",
            ["class_addr"] = "0x200",
            ["outer"] = "0x0",
            ["outer_name"] = "",
            ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "Multipliers",
                    ["type"] = "ArrayProperty",
                    ["offset"] = 256,
                    ["size"] = 16,
                    ["count"] = 3,
                    ["array_inner_type"] = "FloatProperty",
                    ["array_elem_size"] = 4,
                    ["array_inner_addr"] = "0x7FF601234560",
                    ["elements"] = new JsonArray
                    {
                        new JsonObject { ["i"] = 0, ["v"] = "1.5", ["h"] = "0000C03F" },
                        new JsonObject { ["i"] = 1, ["v"] = "2", ["h"] = "00000040" },
                        new JsonObject { ["i"] = 2, ["v"] = "0.5", ["h"] = "0000003F" },
                    }
                }
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.Single(result.Fields);
        var field = result.Fields[0];
        Assert.Equal("Multipliers", field.Name);
        Assert.Equal("ArrayProperty", field.TypeName);
        Assert.Equal(3, field.ArrayCount);
        Assert.Equal("FloatProperty", field.ArrayInnerType);
        Assert.Equal(4, field.ArrayElemSize);
        Assert.Equal("0x7FF601234560", field.ArrayInnerAddr);
        Assert.NotNull(field.ArrayElements);
        Assert.Equal(3, field.ArrayElements!.Count);
        Assert.Equal(0, field.ArrayElements[0].Index);
        Assert.Equal("1.5", field.ArrayElements[0].Value);
        Assert.Equal("0000C03F", field.ArrayElements[0].Hex);
        Assert.Equal("2", field.ArrayElements[1].Value);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task TeleportSaveMarkerAsync_ReportsWhetherTheReplyCarriedTheFlag(bool carried)
    {
        // The save reply never carries 'source', so the pose card needs to know whether it carried
        // parent_relative at all -- false is an answer, absence (an older DLL) is not.
        _pipe.SetHandler(_ =>
        {
            var o = new JsonObject
            {
                ["ok"] = true, ["code"] = 0, ["slot"] = 0, ["x"] = 1.0, ["y"] = 2.0, ["z"] = 3.0,
                ["pitch"] = 0.0, ["yaw"] = 0.0, ["roll"] = 0.0, ["map"] = "M",
            };
            if (carried) o["parent_relative"] = false;
            return o;
        });

        var p = await CreateService().TeleportSaveMarkerAsync(0, TestContext.Current.CancellationToken);

        Assert.Equal(carried, p.ParentRelativeKnown);
        Assert.False(p.ParentRelative);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] get_holds and See-through's claims: the cards' holder labels.
    [Fact]
    public async Task GetHoldsAsync_ParsesEachHold_AndItsHolder()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["holds"] = new JsonArray(
                new JsonObject
                {
                    ["hold"] = "god_mode", ["active"] = true,
                    // A uint32 pid past int.MaxValue must not throw.
                    ["holder"] = new JsonObject
                    {
                        ["kind"] = "client", ["pid"] = 4294967295L, ["background"] = true, ["you"] = false,
                    },
                },
                new JsonObject
                {
                    ["hold"] = "debug_camera", ["active"] = false, ["pending"] = true, ["release_owed"] = true,
                    // No pid: the DLL keyed this owner by its connection.
                    ["holder"] = new JsonObject { ["kind"] = "client", ["background"] = false, ["you"] = true },
                },
                new JsonObject
                {
                    ["hold"] = "fly", ["active"] = false,
                    ["holder"] = new JsonObject { ["kind"] = "none", ["you"] = false },
                }),
            ["invokes"] = new JsonArray(),
        });

        var r = await CreateService().GetHoldsAsync(TestContext.Current.CancellationToken);

        Assert.Equal(3, r.Holds.Count);
        var god = r.Find("god_mode")!;
        Assert.True(god.InForce);
        Assert.Equal("client", god.Holder.Kind);
        Assert.Equal(4294967295L, god.Holder.Pid);
        Assert.True(god.Holder.Background);
        Assert.False(god.Holder.You);
        var cam = r.Find("debug_camera")!;
        Assert.True(cam.Pending);
        Assert.True(cam.ReleaseOwed);
        Assert.True(cam.InForce);
        Assert.Null(cam.Holder.Pid);
        Assert.True(cam.Holder.You);
        var fly = r.Find("fly")!;
        Assert.False(fly.InForce);
        Assert.Equal("none", fly.Holder.Kind);
        Assert.Null(r.Find("time:global"));
    }

    [Fact]
    public async Task GetHoldsAsync_ThrowsOnAnOlderDllsUnknownCommand()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = "Unknown command: get_holds" });
        await Assert.ThrowsAnyAsync<Exception>(() =>
            CreateService().GetHoldsAsync(TestContext.Current.CancellationToken));
    }

    [Theory]
    [InlineData(true)]    // DLL 3714+: you
    [InlineData(false)]   // 3698-3713: claims and ce_claimed only
    public async Task SeeThroughGetStateAsync_ParsesTheClaims(bool sendsYou)
    {
        var reply = new JsonObject
        {
            ["ok"] = true, ["code"] = 0, ["active"] = true, ["claims"] = 2, ["ce_claimed"] = true,
        };
        if (sendsYou) reply["you"] = true;
        _pipe.SetHandler(_ => reply);

        var st = await CreateService().SeeThroughGetStateAsync(TestContext.Current.CancellationToken);

        Assert.Equal(2, st.Claims);
        Assert.True(st.CeClaimed);
        Assert.Equal(sendsYou ? true : null, st.You);
    }

    [Theory]
    [InlineData(true, false)]
    [InlineData(false, true)]
    public async Task SeeThroughGetStateAsync_ParsesTheRestoreVerdict(bool pending, bool abandoned)
    {
        // [P1-SEETHRU-GIVEUP] Additive keys: absent from an older DLL, both false.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["code"] = 0, ["active"] = false, ["hidden_count"] = 1,
            ["restore_pending"] = pending, ["restore_abandoned"] = abandoned,
        });

        var st = await CreateService().SeeThroughGetStateAsync(TestContext.Current.CancellationToken);

        Assert.Equal(pending, st.RestorePending);
        Assert.Equal(abandoned, st.RestoreAbandoned);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesTheDelegateArrayElementPad()
    {
        // [A4-DELEGATE-ARRAY-PAD] An additive key: absent from an older DLL (0), and never the field's own delegate_pad.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "TestObj",
            ["class"] = "Actor",
            ["class_addr"] = "0x200",
            ["outer"] = "0x0",
            ["outer_name"] = "",
            ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "Handlers", ["type"] = "ArrayProperty", ["offset"] = 0xA0, ["size"] = 16,
                    ["count"] = 2, ["array_inner_type"] = "DelegateProperty", ["array_elem_size"] = 24,
                    ["array_elem_delegate_pad"] = 8,
                },
            },
        });

        var result = await CreateService().WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.Equal(8, result.Fields[0].ArrayElemDelegatePad);
        Assert.Equal(0, result.Fields[0].DelegatePad);
    }

    // [CEXML-DROPDOWN-SELF-LINK]
    [Fact]
    public async Task WalkInstanceAsync_GivesEachEnumMemberOfAStructItsNames()
    {
        static JsonObject Member(string name, string? addr) =>
            new() { ["n"] = name, ["t"] = "ByteProperty", ["o"] = 4, ["s"] = 1, ["ea"] = addr };
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["name"] = "TestObj", ["class"] = "Actor", ["class_addr"] = "0x200",
            ["outer"] = "0x0", ["outer_name"] = "", ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "Items", ["type"] = "ArrayProperty", ["offset"] = 0xA0, ["size"] = 16,
                    ["count"] = 2, ["array_inner_type"] = "StructProperty", ["array_elem_size"] = 8,
                    ["member_enums"] = new JsonArray { new JsonObject { ["addr"] = "0xE000", ["entries"] = new JsonArray { new JsonObject { ["v"] = 1L, ["n"] = "Busy" } } } },
                    ["elements"] = new JsonArray
                    {
                        new JsonObject { ["i"] = 0, ["sf"] = new JsonArray { Member("State", "0xE000"), Member("Kind", "0xE100"), Member("Plain", null) } },
                        new JsonObject { ["i"] = 1, ["sf"] = new JsonArray { Member("State", "0xE000") } },
                    },
                },
            },
        });

        var rows = (await CreateService().WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken)).Fields[0].ArrayElements!;

        var first = rows[0].StructFields!;
        Assert.Equal(new[] { "0xE000", "0xE100", "" }, first.Select(f => f.EnumAddr));
        Assert.Equal((1, "Busy"), (first[0].EnumEntries![0].Value, first[0].EnumEntries![0].Name));
        Assert.Null(first[1].EnumEntries);
        Assert.Null(first[2].EnumEntries);
        Assert.Same(first[0].EnumEntries, rows[1].StructFields![0].EnumEntries);
    }

    [Fact]
    public async Task FindReferencesToUObjectAsync_ParsesSparseUnlocated()
    {
        // [P1-SPARSEDELEGATE-REFS] An additive key (0 from an older DLL); a sweep that skipped any is not complete.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["query_addr"] = "0x100",
            ["scan"] = new JsonObject
            {
                ["objects_scanned"] = 5, ["objects_total"] = 5, ["deadline_hit"] = false, ["sparse_unlocated"] = 3,
            },
            ["references"] = new JsonArray(),
        });

        var r = await CreateService().FindReferencesToUObjectAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.Equal(3, r.Scan!.SparseUnlocated);
        Assert.False(r.Scan.IsComplete);
    }

    [Fact]
    public async Task TheKeysThatSayAReplyIsNotAllThereIs_AreRead()
    {
        // [FERN-REVIEW-REST-2026-12-23] Additive keys, absent from an older DLL.
        var ct = TestContext.Current.CancellationToken;
        bool sent = true;
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["aborted"] = sent, ["arrays_cut"] = sent ? 3 : 0, ["arrays_capped"] = sent ? 7 : 0, ["candidates_dropped"] = sent ? 12L : 0L,
            ["scan"] = new JsonObject { ["objects_scanned"] = 5, ["objects_total"] = 5, ["cap_hit"] = sent, ["cap"] = 32 },
        });
        var svc = CreateService();
        var slots = new List<GroupSlotInput> { new() { Value = "1" }, new() { Value = "2" } };

        foreach (var said in new[] { true, false })
        {
            sent = said;
            var refs = (await svc.FindReferencesToUObjectAsync("0x100", ct: ct)).Scan!;
            Assert.Equal((said, 32, !said), (refs.CapHit, refs.Cap, refs.IsComplete));
            Assert.Equal(said, (await svc.SearchObjectsAsync("x", ct: ct)).Aborted);
            var chunk = await svc.SnapshotChunkAsync("NumericNoByte", true, 0, 10, ct: ct);
            Assert.Equal(said ? (3, 7) : (0, 0), (chunk.ArraysCut, chunk.ArraysCapped));
            Assert.Equal(said ? 12 : 0, (await svc.BeginGroupScanAsync(slots, ct: ct)).CandidatesDropped);
            Assert.Equal(said ? 12 : 0, (await svc.RefineGroupScanAsync(1, slots, ct: ct)).CandidatesDropped);
        }
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["scan"] = new JsonObject() });
        Assert.False((await svc.FindReferencesToUObjectAsync("0x100", ct: ct)).Scan!.CapHit);
        Assert.False((await svc.SearchObjectsAsync("x", ct: ct)).Aborted);
        var older = await svc.SnapshotChunkAsync("NumericNoByte", true, 0, 10, ct: ct);
        Assert.Equal((0, 0), (older.ArraysCut, older.ArraysCapped));
        Assert.Equal(0, (await svc.BeginGroupScanAsync(slots, ct: ct)).CandidatesDropped);
    }

    [Fact]
    public async Task FindReferencesToUObjectAsync_ParsesSparseSkipped()
    {
        // [R7-A-01] An additive key (false from an older DLL): on a compact-set build the sparse pass did not run.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["query_addr"] = "0x100",
            ["scan"] = new JsonObject
            {
                ["objects_scanned"] = 5, ["objects_total"] = 5, ["deadline_hit"] = false, ["sparse_unlocated"] = 0,
                ["sparse_skipped"] = true,
            },
            ["references"] = new JsonArray(),
        });

        var r = await CreateService().FindReferencesToUObjectAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(r.Scan!.SparseSkipped);
        Assert.False(r.Scan.IsComplete);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesUnreadable()
    {
        // [P1-WALK-UNREADABLE] An additive key, absent from an older DLL (false) -- and not the same verdict as stale.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["unreadable"] = true, ["fields"] = new JsonArray(),
        });

        var r = await CreateService().WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(r.IsUnreadable);
        Assert.False(r.IsStale);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesNoHeader()
    {
        // [WALK-NULLCLASS-SILENT] Additive too: a header that names no readable class. Not stale, not unreadable.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["no_header"] = true, ["fields"] = new JsonArray(),
        });

        var r = await CreateService().WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(r.IsNoHeader);
        Assert.False(r.IsStale);
        Assert.False(r.IsUnreadable);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesEnumNamesFailed()
    {
        // [CEXPORT-ENUMNAMES-NOTE] Additive: UEnum::Names was never located, so the enum fields carry no entries.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["enum_names_failed"] = true, ["fields"] = new JsonArray(),
        });

        var r = await CreateService().WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(r.EnumNamesFailed);
    }

    [Fact]
    public async Task FindStealthMeterDetailedAsync_ReadsTheSearchsStops()
    {
        // [SOLIDE-RELATED-STOPS] The same stops object get_related_objects carries.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["code"] = 0, ["candidates"] = new JsonArray(),
            ["stops"] = new JsonObject { ["owned_cap_hit"] = true, ["max_owned"] = 128 },
        });

        var r = await ((UE5DumpUI.Core.IDumpService)CreateService()).FindStealthMeterDetailedAsync(
            ct: TestContext.Current.CancellationToken);

        Assert.NotNull(r.Stops);
        Assert.True(r.Stops!.OwnedCapHit);
        Assert.Equal(128, r.Stops.MaxOwned);
    }

    [Fact]
    public void Ubel_NameGuards_GoThroughOneUtf8AwareCheck()
    {
        // [UBEL-ASCII-FIRSTCHAR] A guard that tests a name's first byte against printable ASCII drops a name opening with
        // a CJK character. Ubel.cpp's guards go through Utf8Helpers::IsPlausibleNameStart (unit-tested in
        // utf8_helpers_test); no raw first-byte test of a name may be left.
        var s = File.ReadAllText(NumericInputCoercionTests.RepoFile("dll/src/Ubel.cpp"));
        Assert.Contains("IsPlausibleNameStart(", s);
        // A file that "mirrors" Ubel's probe (Wirbel::StructInner) can carry the same ASCII-only test where a pin over
        // Ubel.cpp alone cannot see it, so every DLL source is held to it.
        var src = Path.GetDirectoryName(NumericInputCoercionTests.RepoFile("dll/src/Ubel.cpp"))!;
        var left = new List<string>();
        foreach (var file in Directory.EnumerateFiles(src, "*.*").Where(f => f.EndsWith(".cpp") || f.EndsWith(".h")))
            foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(
                         File.ReadAllText(file), @"\w+\[0\]\)?\s*(<|>=)\s*0x(20|7F)\b"))
                left.Add($"{Path.GetFileName(file)}: {m.Value}");
        Assert.True(left.Count == 0, "raw first-byte name checks left: " + string.Join(" | ", left));
    }

    // [FIXED-ARRAY-REST-2026-12-23] A row is a list of columns wherever it is read, so a column of a fixed number of
    // values is there as its values.
    [Fact]
    public async Task WalkDataTableRowsAsync_GivesEachValueOfAFixedColumnItsPlace()
    {
        static JsonObject Cost(string name, int offset, string value) => new()
        {
            ["name"] = name, ["type"] = "IntProperty", ["offset"] = offset, ["size"] = 4, ["value"] = value,
        };
        _pipe.SetHandler(_ =>
        {
            var costs = Cost("Costs", 0, "10");
            costs["fixed_count"] = 2;
            costs["fixed_elements"] = new JsonArray { Cost("Costs[0]", 0, "10"), Cost("Costs[1]", 4, "11") };
            return new JsonObject
            {
                ["ok"] = true, ["row_count"] = 1,
                ["rows"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["sparse_index"] = 0, ["row_name"] = "Sword", ["data_addr"] = "0x5000",
                        ["fields"] = new JsonArray { costs, Cost("Tier", 8, "3") },
                    },
                },
            };
        });

        var dt = await CreateService().WalkDataTableRowsAsync("0x1", ct: TestContext.Current.CancellationToken);

        Assert.Equal(new[] { ("Costs[0]", 0, "10"), ("Costs[1]", 4, "11"), ("Tier", 8, "3") },
                     dt.Rows[0].Fields.Select(f => (f.Name, f.Offset, f.TypedValue)));
        Assert.Equal("Costs[0]=10   ·   Costs[1]=11   ·   Tier=3", DataTablePivotEngine.Build(dt, []).Rows[0].ValuesDisplay);
    }

    [Fact]
    public async Task WalkDataTableRowsAsync_CarriesTheFailedLatch()
    {
        // [CEXPORT-ENUMNAMES-NOTE] A DataTable's rows are read by their own command, whose reply must say the latch is
        // set too -- the table's own walk can run before the row walk that trips detection.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true, ["row_count"] = 0, ["rows"] = new JsonArray(), ["enum_names_failed"] = true,
        });

        var r = await CreateService().WalkDataTableRowsAsync("0x1", ct: TestContext.Current.CancellationToken);

        Assert.True(r.EnumNamesFailed);

        // ...and Live Walker latches it from every DataTable reading: one helper reads the rows, and no raw call is left.
        var vm = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs"));
        Assert.Single(System.Text.RegularExpressions.Regex.Matches(vm, @"_dump\.WalkDataTableRowsAsync\("));
        Assert.Contains("_enumNamesFailed |= dt.EnumNamesFailed", vm);
    }

    [Fact]
    public async Task WalkInstanceAsync_ParsesEnumArrayElements()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "TestObj",
            ["class"] = "Actor",
            ["class_addr"] = "0x200",
            ["outer"] = "0x0",
            ["outer_name"] = "",
            ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "Roles",
                    ["type"] = "ArrayProperty",
                    ["offset"] = 300,
                    ["size"] = 16,
                    ["count"] = 2,
                    ["array_inner_type"] = "EnumProperty",
                    ["array_elem_size"] = 1,
                    ["elements"] = new JsonArray
                    {
                        new JsonObject { ["i"] = 0, ["v"] = "0", ["h"] = "00", ["en"] = "ROLE_Authority" },
                        new JsonObject { ["i"] = 1, ["v"] = "2", ["h"] = "02", ["en"] = "ROLE_SimulatedProxy" },
                    }
                }
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        var field = result.Fields[0];
        Assert.NotNull(field.ArrayElements);
        Assert.Equal("ROLE_Authority", field.ArrayElements![0].EnumName);
        Assert.Equal("ROLE_SimulatedProxy", field.ArrayElements[1].EnumName);
    }

    [Fact]
    public async Task WalkInstanceAsync_NoElements_ArrayElementsNull()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "TestObj",
            ["class"] = "Actor",
            ["class_addr"] = "0x200",
            ["outer"] = "0x0",
            ["outer_name"] = "",
            ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "BigArray",
                    ["type"] = "ArrayProperty",
                    ["offset"] = 100,
                    ["size"] = 16,
                    ["count"] = 500,
                    ["array_inner_type"] = "IntProperty",
                    ["array_elem_size"] = 4,
                }
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        var field = result.Fields[0];
        Assert.Equal(500, field.ArrayCount);
        Assert.Null(field.ArrayElements);
    }

    // [EXTPR-539-540-2026-10-02] The object index asks get_object_list for paths and GObjects indexes;
    // a DLL that predates include_index sends no index, and the node keeps none rather than one guessed from
    // the page position (the handler skips null and unnamed slots).
    [Fact]
    public async Task GetObjectIndexPageAsync_AsksForPathsAndIndexes_AndReadsTheIndex()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject
            {
                ["ok"] = true,
                ["total"] = 10,
                ["scanned"] = 10,
                ["objects"] = new JsonArray
                {
                    new JsonObject { ["addr"] = "0x10", ["name"] = "A", ["class"] = "Class", ["outer"] = "", ["full_path"] = "/Script/Game.A", ["index"] = 7 },
                    new JsonObject { ["addr"] = "0x20", ["name"] = "B", ["class"] = "Class", ["outer"] = "", ["full_path"] = "/Script/Game.B" },
                }
            };
        });

        IDumpService svc = CreateService();
        var page = await svc.GetObjectIndexPageAsync(0, 10, TestContext.Current.CancellationToken);

        Assert.True(sent!["include_path"]!.GetValue<bool>());
        Assert.True(sent["include_index"]!.GetValue<bool>());
        Assert.Equal(7, page.Objects[0].Index);
        Assert.Null(page.Objects[1].Index);
        Assert.Equal("/Script/Game.A", page.Objects[0].FullPath);
    }

    [Fact]
    public async Task GetObjectListAsync_StaysLean_AsksForNoIndex()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject { ["ok"] = true, ["total"] = 0, ["scanned"] = 0, ["objects"] = new JsonArray() };
        });

        await CreateService().GetObjectListAsync(0, 10, TestContext.Current.CancellationToken);

        Assert.False(sent!.ContainsKey("include_index"));
    }

    // [LIVEFUNCS-HIDE-PERFRAME] skip_per_frame goes on the wire only when asked, and per_frame_hidden is read back;
    // absent, it stays null (a DLL that predates the option left nothing out).
    [Fact]
    public async Task PeProfileGetAsync_AsksToSkipPerFrame_OnlyWhenToldTo_AndReadsTheCount()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            var reply = new JsonObject { ["ok"] = true, ["recording"] = false, ["distinct_funcs"] = 9, ["total_calls"] = 99L,
                                         ["functions"] = new JsonArray() };
            if (req["skip_per_frame"]?.GetValue<bool>() == true)
            {
                reply["per_frame_hidden"] = 2;
                reply["per_frame_funcs"] = new JsonArray { "0x1A", "0x2B" };
            }
            return reply;
        });
        IDumpService svc = CreateService();

        var asked = await svc.PeProfileGetAsync(64, skipPerFrame: true, TestContext.Current.CancellationToken);
        Assert.True(sent!["skip_per_frame"]!.GetValue<bool>());
        Assert.Equal(64, sent["limit"]!.GetValue<int>());
        Assert.Equal(2, asked.PerFrameHidden);
        Assert.Equal(new[] { "0x1A", "0x2B" }, asked.PerFrameFuncs);

        var plain = await svc.PeProfileGetAsync(64, skipPerFrame: false, TestContext.Current.CancellationToken);
        Assert.False(sent!.ContainsKey("skip_per_frame"));
        Assert.Null(plain.PerFrameHidden);
        Assert.Empty(plain.PerFrameFuncs);
    }

    // [TRACE-UI-LOAD-MEMORY] pe_trace_get decodes straight into the caller's window. A reply parsed from the pipe's
    // text holds its values as JSON elements (the UTF-8 path); one built in code holds strings (the char path). Both are
    // run, so a test cannot pass on the path production never takes.
    private static string TracePageJson(TraceRecord[] recs) =>
        "{\"ok\":true,\"allocated\":true,\"tracing\":false,\"quiesced\":true,\"gen\":5,\"written\":9,\"first_valid\":0,"
        + "\"count\":" + recs.Length + ",\"next\":9,\"data\":\""
        + Convert.ToBase64String(System.Runtime.InteropServices.MemoryMarshal.AsBytes(recs.AsSpan())) + "\"}";

    private static readonly TraceRecord[] PageRecs =
    {
        new(1, 100, 0xA1, 0xB1, 7, 0), new(2 | TraceRecord.ReturnBit, 110, 1, 0, 7, 0), new(3, 120, 0xA2, 0, 9, 1),
    };

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task PeTraceGetInto_decodes_the_reply_into_the_given_window(bool parsedFromText)
    {
        string json = TracePageJson(PageRecs);
        _pipe.SetHandler(_ => parsedFromText
            ? JsonNode.Parse(json)!.AsObject()
            : new JsonObject
            {
                ["ok"] = true, ["allocated"] = true, ["quiesced"] = true, ["gen"] = 5UL, ["written"] = 9UL, ["next"] = 9UL,
                ["count"] = 3,
                ["data"] = Convert.ToBase64String(System.Runtime.InteropServices.MemoryMarshal.AsBytes(PageRecs.AsSpan())),
            });
        IDumpService svc = CreateService();
        var window = new TraceRecord[5];

        var page = await svc.PeTraceGetIntoAsync(0, 4, window.AsMemory(2), TestContext.Current.CancellationToken);
        Assert.Equal(3, page.Count);
        Assert.Equal(9UL, page.Next);
        Assert.Equal(5UL, page.Info.Gen);
        Assert.Equal(PageRecs, window[2..5]);
        Assert.Equal(default, window[1]);
    }

    [Fact]
    public async Task PeProfileStartAsync_ReadsHowManyTicksTheDllLeftOut()
    {
        // The DLL checks the ticks against the previous recording and leaves out the unloaded ones.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["hook_active"] = true,
            ["trace"] = new JsonObject { ["allocated"] = true, ["tracing"] = true, ["gen"] = 3UL, ["ticked"] = 1,
                                         ["ticked_dropped"] = 2 },
        });
        IDumpService svc = CreateService();
        var r = await svc.PeProfileStartAsync(new TraceStartOptions { Bytes = 32L << 20, Ticked = new[] { "0x1", "0x2", "0x3" } },
                                              TestContext.Current.CancellationToken);
        Assert.Equal(1, r.Trace!.Ticked);
        Assert.Equal(2, r.Trace.TickedDropped);
    }

    // [TRACE-UNLOADED-NAMES] A function unloaded since it fired comes back named from its first call, marked.
    [Fact]
    public async Task PeProfileGetAsync_AsksForUnloadedRows_AndReadsTheirMarksAndTheCounts()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject
            {
                ["ok"] = true, ["recording"] = false, ["distinct_funcs"] = 3, ["total_calls"] = 60L,
                ["functions"] = new JsonArray
                {
                    new JsonObject { ["class_name"] = "PlayerController", ["func_name"] = "Jump", ["func_addr"] = "0x100",
                                     ["count"] = 50L },
                    new JsonObject { ["class_name"] = "WBP_Inventory_C", ["func_name"] = "OnOpen", ["func_addr"] = "0x200",
                                     ["count"] = 7L, ["unloaded"] = true },
                    new JsonObject { ["class_name"] = "WBP_Tip_C", ["func_name"] = "Show", ["func_addr"] = "0x300",
                                     ["count"] = 3L, ["unloaded"] = true, ["recycled"] = true },
                    new JsonObject { ["class_name"] = "WBP_Map_C", ["func_name"] = "OnTile", ["func_addr"] = "0x400",
                                     ["count"] = 9L, ["reused"] = true },
                },
                ["unloaded_funcs"] = 2, ["unloaded_calls"] = 10L, ["unnamed_funcs"] = 1, ["unnamed_calls"] = 4L,
            };
        });
        IDumpService svc = CreateService();

        var r = await svc.PeProfileGetAsync(64, skipPerFrame: false, TestContext.Current.CancellationToken);
        Assert.True(sent!["include_unloaded"]!.GetValue<bool>());
        Assert.False(r.Entries[0].IsUnloaded);
        Assert.True(r.Entries[1].IsUnloaded);
        Assert.False(r.Entries[1].IsRecycled);
        Assert.True(r.Entries[2].IsUnloaded && r.Entries[2].IsRecycled);
        Assert.False(r.Entries[2].IsReused);
        Assert.True(r.Entries[3].IsReused && !r.Entries[3].IsUnloaded);   // two functions at one address
        Assert.Equal(2, r.UnloadedFuncs);
        Assert.Equal(10L, r.UnloadedCalls);
        Assert.Equal(1, r.UnnamedFuncs);
        Assert.Equal(4L, r.UnnamedCalls);
    }

    [Fact]
    public async Task PeProfileGetAsync_FromAnOlderDll_HasNoUnloadedCounts()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["recording"] = false, ["distinct_funcs"] = 1, ["total_calls"] = 5L,
            ["functions"] = new JsonArray { new JsonObject { ["class_name"] = "A", ["func_name"] = "B", ["func_addr"] = "0x1" } },
        });
        IDumpService svc = CreateService();

        var r = await svc.PeProfileGetAsync(64, skipPerFrame: false, TestContext.Current.CancellationToken);
        Assert.False(r.Entries[0].IsUnloaded);
        Assert.Null(r.UnloadedFuncs);
        Assert.Null(r.UnloadedCalls);
        Assert.Null(r.UnnamedFuncs);
        Assert.Null(r.UnnamedCalls);
    }

    [Fact]
    public async Task PeTraceFuncNamesAsync_ReadsTheUnloadedMarkAndItsFirstCallName()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["gen"] = 4UL, ["total"] = 3, ["offset"] = 0,
            ["items"] = new JsonArray
            {
                new JsonObject { ["addr"] = "0x100", ["live"] = true, ["class_name"] = "PlayerController", ["func_name"] = "Jump" },
                new JsonObject { ["addr"] = "0x200", ["live"] = false, ["unloaded"] = true,
                                 ["class_name"] = "WBP_Inventory_C", ["func_name"] = "OnOpen" },
                new JsonObject { ["addr"] = "0x300", ["live"] = false },
                new JsonObject { ["addr"] = "0x400", ["live"] = true, ["reused"] = true,
                                 ["class_name"] = "WBP_Map_C", ["func_name"] = "OnTile" },
            },
        });
        IDumpService svc = CreateService();

        var page = await svc.PeTraceFuncNamesAsync(4, 0, 100, TestContext.Current.CancellationToken);
        Assert.True(page.Items[0].Live);
        Assert.False(page.Items[0].Unloaded);
        Assert.True(page.Items[1].Unloaded);
        Assert.False(page.Items[1].Recycled);
        Assert.Equal("OnOpen", page.Items[1].FuncName);
        Assert.Equal("WBP_Inventory_C", page.Items[1].ClassName);
        Assert.False(page.Items[2].Live || page.Items[2].Unloaded);
        Assert.False(page.Items[1].Reused);
        Assert.True(page.Items[3].Reused && page.Items[3].Live);
    }

    // ---- [LIVEFUNCS-STEP2] following functions by name, and parameter snapshots (docs/archive/live-funcs-step2-items.md, U1) ----

    [Fact]
    public async Task PeProfileGetAsync_ReadsTheNameKeyAndPerFrame_AndAnOlderDllHasNoKey()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["recording"] = false, ["distinct_funcs"] = 2, ["total_calls"] = 9L,
            ["functions"] = new JsonArray
            {
                new JsonObject { ["class_name"] = "A", ["func_name"] = "Tick", ["func_addr"] = "0x1", ["count"] = 8L,
                                 ["fname_key"] = new JsonArray { 11, 0, 22, 3 }, ["per_frame"] = true },
                new JsonObject { ["class_name"] = "A", ["func_name"] = "Old", ["func_addr"] = "0x2", ["count"] = 1L },
            },
        });
        IDumpService svc = CreateService();
        var r = await svc.PeProfileGetAsync(64, skipPerFrame: false, TestContext.Current.CancellationToken);
        Assert.Equal(new NameKey(11, 0, 22, 3), r.Entries[0].FnameKey);   // function ints first, then the class's
        Assert.True(r.Entries[0].IsPerFrame);
        Assert.Null(r.Entries[1].FnameKey);
        Assert.False(r.Entries[1].IsPerFrame);
    }

    [Fact]
    public async Task PeProfileStartAsync_SendsNamesAndSnapshots_AndReadsWhatTheDllMadeOfThem()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject
            {
                ["ok"] = true, ["hook_active"] = true,
                ["trace"] = new JsonObject
                {
                    ["allocated"] = true, ["tracing"] = true, ["gen"] = 4UL, ["ticked"] = 0, ["scoped"] = true,
                    ["ticked_names"] = 1, ["snap_only"] = false,
                    ["snap"] = new JsonObject { ["allocated"] = true, ["bytes"] = 33554432L, ["slots_per_ring"] = 97541UL,
                                                ["rings"] = 2, ["per_ring_per_s"] = 30, ["total_per_s"] = 10000 },
                    ["names"] = new JsonObject
                    {
                        ["ticks"] = 1, ["chosen"] = 1,
                        ["refused"] = new JsonArray { new JsonObject { ["class"] = "B", ["func"] = "Gone", ["why"] = "no key" } },
                    },
                },
            };
        });
        IDumpService svc = CreateService();
        var opts = new TraceStartOptions
        {
            Bytes = 64L << 20,
            TickedNames = new[] { new NamedFunction { ClassName = "A", FuncName = "Outer", Keys = new[] { new NameKey(1, 2, 3, 4) } } },
            Snapshots = new SnapshotStartOptions
            {
                Funcs = new[] { new NamedFunction { ClassName = "A", FuncName = "Call", ParmsSize = 152,
                                                    Keys = new[] { new NameKey(5, 0, 3, 4), new NameKey(5, 1, 3, 4) } } },
                Bytes = 32L << 20, PerRingPerSec = 30, TotalPerSec = 10000,
            },
        };
        var r = await svc.PeProfileStartAsync(opts, TestContext.Current.CancellationToken);

        var t = sent!["trace"]!.AsObject();
        var tick = t["ticked_names"]!.AsArray()[0]!.AsObject();
        Assert.Equal("A", tick["class"]!.GetValue<string>());
        Assert.Equal("Outer", tick["func"]!.GetValue<string>());
        Assert.Equal(new[] { 1, 2, 3, 4 }, tick["keys"]!.AsArray()[0]!.AsArray().Select(n => n!.GetValue<int>()));
        Assert.False(tick.ContainsKey("parms_size"));
        var snaps = t["snapshots"]!.AsObject();
        var call = snaps["funcs"]!.AsArray()[0]!.AsObject();
        Assert.Equal(152, call["parms_size"]!.GetValue<int>());
        Assert.Equal(2, call["keys"]!.AsArray().Count);
        Assert.Equal(new[] { 5, 1, 3, 4 }, call["keys"]!.AsArray()[1]!.AsArray().Select(n => n!.GetValue<int>()));
        Assert.Equal(32L << 20, snaps["bytes"]!.GetValue<long>());
        Assert.Equal(30, snaps["per_ring_per_s"]!.GetValue<int>());

        Assert.True(r.Trace!.Scoped);
        Assert.Equal(1, r.Trace.TickedNames);
        Assert.Equal(97541UL, r.Trace.Snap!.SlotsPerRing);
        Assert.Equal(2, r.Trace.Snap.Rings);
        Assert.Equal(1, r.Trace.Names!.Chosen);
        Assert.Equal(("B", "Gone", "no key"), r.Trace.Names.Refused[0]);
    }

    [Fact]
    public async Task PeProfileStartAsync_WithoutNames_SendsTheStepOneRequest_AndAnOlderDllReadsAsOne()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject { ["ok"] = true, ["hook_active"] = true,
                                    ["trace"] = new JsonObject { ["allocated"] = true, ["gen"] = 2UL, ["ticked"] = 1 } };
        });
        IDumpService svc = CreateService();
        var r = await svc.PeProfileStartAsync(new TraceStartOptions { Bytes = 32L << 20, Ticked = new[] { "0x10" } },
                                              TestContext.Current.CancellationToken);
        var t = sent!["trace"]!.AsObject();
        Assert.False(t.ContainsKey("ticked_names"));
        Assert.False(t.ContainsKey("snapshots"));
        Assert.Null(r.Trace!.Scoped);    // an older DLL: Ticked > 0 says it was scoped
        Assert.Null(r.Trace.Snap);
        Assert.Null(r.Trace.Names);
    }

    [Fact]
    public async Task PeProfileStopWithTraceAsync_ReadsTheFollowedNamesAndTheRings()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["recording"] = false,
            ["trace"] = new JsonObject
            {
                ["allocated"] = false, ["gen"] = 5UL, ["written"] = 0UL,
                ["snap_rings"] = new JsonArray { new JsonObject { ["ring"] = 0, ["cap"] = 152, ["written"] = 40UL,
                                                                  ["dropped_budget"] = 7UL } },
            },
            ["names"] = new JsonArray
            {
                new JsonObject { ["class"] = "A", ["func"] = "Late", ["key"] = new JsonArray { 9, 0, 3, 0 },
                                 ["tick"] = false, ["chosen"] = true, ["addresses"] = 0L, ["arms"] = 0L, ["arms_full"] = 0L,
                                 ["not_called"] = true },
            },
        });
        IDumpService svc = CreateService();
        var info = await svc.PeProfileStopWithTraceAsync(TestContext.Current.CancellationToken);
        Assert.Single(info!.Followed);
        Assert.True(info.Followed[0].NotCalled && info.Followed[0].Chosen);
        Assert.Equal(new NameKey(9, 0, 3, 0), info.Followed[0].Key);
        Assert.Equal(40UL, info.SnapRings[0].Written);
        Assert.Equal(7UL, info.SnapRings[0].DroppedBudget);
    }

    [Fact]
    public async Task PeSnapLayoutsAndGet_ParseArmsLayoutsAndDecodedSlots()
    {
        _pipe.SetHandler(req => req["cmd"]!.GetValue<string>() == "pe_snap_layouts"
            ? new JsonObject
            {
                ["ok"] = true, ["gen"] = 5UL, ["total"] = 2, ["next"] = 2,
                ["arms"] = new JsonArray
                {
                    new JsonObject { ["index"] = 0, ["ring"] = 0, ["addr"] = "0x7FF0", ["class_name"] = "A", ["func_name"] = "Call",
                                     ["function_flags"] = "0x0000000000C20401", ["parms_size"] = 180, ["state"] = "read",
                                     ["read_ms"] = 3L, ["layout"] = 0 },
                    new JsonObject { ["index"] = 1, ["ring"] = 0, ["addr"] = "0x8FF0", ["state"] = "not_read_before_stop" },
                },
                ["layouts"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["func_name"] = "Call", ["function_flags"] = "0x0000000000C20401", ["parms_size"] = 180,
                        ["params"] = new JsonArray
                        {
                            new JsonObject { ["name"] = "Round", ["type"] = "IntProperty", ["offset"] = 0, ["size"] = 4,
                                             ["flags"] = "0x0000000000000080", ["kind"] = "in" },
                            new JsonObject { ["name"] = "S", ["type"] = "StructProperty", ["offset"] = 8, ["size"] = 40,
                                             ["kind"] = "in", ["struct"] = "SnapStruct",
                                             ["sub"] = new JsonArray { new JsonObject { ["name"] = "A", ["type"] = "IntProperty" } } },
                        },
                    },
                },
            }
            : new JsonObject
            {
                ["ok"] = true, ["gen"] = 5UL, ["ring"] = 0, ["count"] = 1, ["next"] = 7UL, ["orphans"] = 0UL,
                ["items"] = new JsonArray
                {
                    new JsonObject
                    {
                        ["index"] = 6UL, ["entry_seq"] = 51234UL, ["phase"] = "return", ["len"] = 4, ["flags"] = 0, ["arm"] = 0,
                        ["data"] = Convert.ToBase64String(new byte[] { 41, 0, 0, 0 }),
                        ["values"] = new JsonArray
                        {
                            new JsonArray { "", 3 },
                            new JsonArray { "{A=41}", 0, new JsonArray { new JsonArray { "41", 0 } } },
                        },
                    },
                },
            });
        IDumpService svc = CreateService();
        var lp = await svc.PeSnapLayoutsAsync(5, 0, TestContext.Current.CancellationToken);
        Assert.Equal(2, lp.Arms.Count);
        Assert.Equal(0xC20401u, lp.Arms[0].FunctionFlags);
        Assert.Equal(3L, lp.Arms[0].ReadMs);
        Assert.Equal("SnapStruct", lp.Arms[0].Layout!.Params[1].Struct);
        Assert.Equal("A", lp.Arms[0].Layout!.Params[1].Sub[0].Name);
        Assert.Equal(0x80UL, lp.Arms[0].Layout!.Params[0].Flags);
        Assert.Null(lp.Arms[1].Layout);
        Assert.Null(lp.Arms[1].ReadMs);

        var page = await svc.PeSnapGetAsync(5, 0, 0, 1024, TestContext.Current.CancellationToken);
        var s = page.Items[0];
        Assert.True(s.IsAfter);
        Assert.Equal(51234UL, s.EntrySeq);
        Assert.Equal(new byte[] { 41, 0, 0, 0 }, s.Data);
        Assert.Equal(SnapMark.Missing, s.Values![0].Mark);
        Assert.Equal("41", s.Values[1].Sub[0].Text);
        Assert.Equal(7UL, page.Next);
    }

    // [LIVEFUNCS-STEP2] Every reader of a stopped trace pages megabytes; none may hold the interactive lane.
    [Theory]
    [InlineData("pe_snap_layouts", true)]
    [InlineData("pe_snap_get", true)]
    [InlineData("pe_trace_get", true)]
    [InlineData("pe_trace_names", true)]
    [InlineData("pe_profile_start", false)]
    public void TheTraceReadersRunOnTheBulkLane(string cmd, bool bulk)
        => Assert.Equal(bulk, LaneRoutingPipeClient.IsBulk(cmd));

    // ---- [LW-OWNED-OBJECTS] find_objects_with_outer ----

    [Fact]
    public async Task FindObjectsWithOuterAsync_SendsTheAddress_OnTheBulkLane_AndReadsEveryRow()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return JsonNode.Parse("""
                {"ok":true,"total":2,"scanned":46289,"truncated":true,"aborted":false,"objects":[
                  {"addr":"0x7FEFBBFBB000","index":33672,"name":"BCS_PlayerProgressSubsystem_2147482475",
                   "class":"BCS_PlayerProgressSubsystem","class_addr":"0x7FE8DC10CE80"},
                  {"addr":"0x7FEFBBFC1000","index":33680,"name":"Thing_0","class":"Thing","class_addr":""}]}
                """)!.AsObject();
        });

        var r = await CreateService().FindObjectsWithOuterAsync("0x7FEDFBFB6C00", 500, TestContext.Current.CancellationToken);

        Assert.Equal("find_objects_with_outer", sent!["cmd"]!.GetValue<string>());
        Assert.True(LaneRoutingPipeClient.IsBulk("find_objects_with_outer"));
        Assert.Equal("0x7FEDFBFB6C00", sent["addr"]!.GetValue<string>());
        Assert.Equal(500, sent["limit"]!.GetValue<int>());
        Assert.Equal(2, r.Objects.Count);
        Assert.Equal(("0x7FEFBBFBB000", 33672, "BCS_PlayerProgressSubsystem_2147482475", "BCS_PlayerProgressSubsystem",
                      "0x7FE8DC10CE80", "0x7FEDFBFB6C00"),
                     (r.Objects[0].Address, r.Objects[0].Index, r.Objects[0].Name, r.Objects[0].ClassName,
                      r.Objects[0].ClassAddress, r.Objects[0].OuterAddr));
        Assert.Equal("Thing_0", r.Objects[1].Name);
        Assert.Equal((46289, true, false), (r.Scanned, r.Truncated, r.Aborted));
    }

    [Fact]
    public async Task FindObjectsWithOuterAsync_ACutShortWalk_IsReadAsSuch()
    {
        _pipe.SetHandler(_ => JsonNode.Parse("""
            {"ok":true,"total":0,"scanned":46289,"truncated":false,"aborted":true,"objects":[]}
            """)!.AsObject());

        var r = await CreateService().FindObjectsWithOuterAsync("0x7FEDFBFB6C00", ct: TestContext.Current.CancellationToken);

        Assert.Equal((false, true), (r.Truncated, r.Aborted));
    }

    [Fact]
    public async Task FindObjectsWithOuterAsync_ADllError_Throws()
    {
        _pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = "Missing or invalid addr" });

        await Assert.ThrowsAnyAsync<Exception>(
            () => CreateService().FindObjectsWithOuterAsync("0x0", ct: TestContext.Current.CancellationToken));
    }

    // ---- [MAINWINDOW-NAVIGATE-EXACT-NAME] find_live_instance ----

    [Fact]
    public async Task FindLiveInstance_SendsTheClass_AndReadsTheObject()
    {
        var pipe = new MockPipeClient();
        JsonObject? sent = null;
        pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject
            {
                ["ok"] = true, ["pick"] = "live", ["scanned"] = 24530, ["addr"] = "0x2A0", ["name"] = "BP_PC_C_0",
                ["class"] = "BP_PC_C", ["class_addr"] = "0x1F0",
            };
        });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var r = await dump.FindLiveInstanceAsync("PlayerController", TestContext.Current.CancellationToken);

        Assert.Equal("find_live_instance", sent!["cmd"]!.GetValue<string>());
        Assert.Equal("PlayerController", sent["class_name"]!.GetValue<string>());
        Assert.True(r.Found);
        Assert.Equal("0x2A0", r.Address);
        Assert.Equal("BP_PC_C", r.ClassName);          // a subclass of the class asked for
        Assert.Equal("live", r.Pick);
        Assert.Equal(24530, r.Scanned);
    }

    /// <summary>[CEXML-HANDLE-HOP] A path step the DLL marks <c>via_handle</c> keeps the mark; one without the key
    /// (every other step, and every step from an older DLL) reads false.</summary>
    [Fact]
    public async Task FindPathFromGWorld_ReadsTheHandleMark()
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["found"] = true, ["status"] = "ok", ["root_addr"] = "0x1000",
            ["steps"] = new JsonArray
            {
                new JsonObject
                {
                    ["from"] = "0x1000", ["to"] = "0x2000", ["field_offset"] = 0x340,
                    ["field_name"] = "DrinkerStatus", ["field_type"] = "ObjectProperty", ["element_index"] = -1,
                },
                new JsonObject
                {
                    ["from"] = "0x2000", ["to"] = "0x3000", ["field_offset"] = 0xD0,
                    ["field_name"] = "OnUpdatedAlcohol", ["field_type"] = "ArrayProperty",
                    ["inner_type"] = "MulticastInlineDelegateProperty", ["element_index"] = 0,
                    ["via_handle"] = true,
                },
            },
        });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var r = await dump.FindPathFromGWorldAsync("0x3000", ct: TestContext.Current.CancellationToken);

        Assert.Equal(2, r.Steps.Count);
        Assert.False(r.Steps[0].ViaHandle);
        Assert.True(r.Steps[1].ViaHandle);
    }

    /// <summary>[LOCATE-PREFER-RAW-PATH] The raw-pass keys reach the result; an older DLL's reply has neither and reads
    /// as "no raw pass".</summary>
    [Fact]
    public async Task FindPathFromGWorld_ReadsTheRawPassKeys()
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["found"] = true, ["status"] = "ok", ["root_addr"] = "0x1000",
            ["raw_pass"] = "replaced", ["skipped_handle_hops"] = 2, ["steps"] = new JsonArray(),
        });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);
        var r = await dump.FindPathFromGWorldAsync("0x3000", ct: TestContext.Current.CancellationToken);
        Assert.Equal("replaced", r.RawPass);
        Assert.Equal(2, r.SkippedHandleHops);

        pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["found"] = true, ["status"] = "ok", ["steps"] = new JsonArray() });
        var old = await dump.FindPathFromGWorldAsync("0x3000", ct: TestContext.Current.CancellationToken);
        Assert.Equal("", old.RawPass);
        Assert.Equal(0, old.SkippedHandleHops);
    }

    [Fact]
    public async Task FindLiveInstance_WithNothingLive_IsNotFound()
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["pick"] = "none", ["scanned"] = 100 });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var r = await dump.FindLiveInstanceAsync("CheatManager", TestContext.Current.CancellationToken);

        Assert.False(r.Found);
        Assert.Equal("none", r.Pick);
    }

    [Fact]
    public async Task FindLiveInstance_OnADllThatPredatesIt_FallsBackToTheExactNameLookup()
    {
        // A proxy DLL left in a game folder outlives a UI upgrade. It answers "Unknown command", and without a fallback
        // every navigate and Locate would do nothing at all, with Detect Stats reporting "0 confirmed" as a result.
        var pipe = new MockPipeClient();
        var cmds = new List<string>();
        pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]!.GetValue<string>();
            cmds.Add(cmd);
            return cmd == "find_live_instance"
                ? new JsonObject { ["ok"] = false, ["error"] = "Unknown command: find_live_instance" }
                : new JsonObject
                {
                    ["ok"] = true,
                    ["instances"] = new JsonArray
                    {
                        new JsonObject { ["addr"] = "0x100", ["name"] = "Default__PlayerController", ["class"] = "PlayerController" },
                        new JsonObject { ["addr"] = "0x200", ["name"] = "PlayerController_0", ["class"] = "PlayerController" },
                    },
                };
        });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var r = await dump.FindLiveInstanceAsync("PlayerController", TestContext.Current.CancellationToken);

        Assert.Equal(new[] { "find_live_instance", "find_instances" }, cmds);
        Assert.True(r.Found);
        Assert.Equal("0x200", r.Address);
        Assert.Equal("legacy", r.Pick);
    }

    /// <summary>A pipe that answers find_live_instance "Unknown command", like a DLL older than it, and records every
    /// find_instances request.</summary>
    private static (MockPipeClient Pipe, List<JsonObject> Sent) OldDllPipe(bool anyInstance)
    {
        var pipe = new MockPipeClient();
        var sent = new List<JsonObject>();
        pipe.SetHandler(req =>
        {
            sent.Add(req);
            if (req["cmd"]!.GetValue<string>() == "find_live_instance")
                return new JsonObject { ["ok"] = false, ["error"] = "Unknown command: find_live_instance" };
            var list = new JsonArray();
            if (anyInstance)
                list.Add(new JsonObject { ["addr"] = "0x200", ["name"] = "PlayerController_0", ["class"] = "PlayerController" });
            return new JsonObject { ["ok"] = true, ["instances"] = list };
        });
        return (pipe, sent);
    }

    [Fact]
    public async Task FindLiveInstance_OnAnOldDll_AsksTheOldLookupExactly_AndAMissIsStillMarkedLegacy()
    {
        // The legacy answer has the old limits (an exact class name, no subclass), so a MISS must not read as "none" --
        // that would claim "no live instance of X or of a subclass" though no subclass had been looked for.
        var (pipe, sent) = OldDllPipe(anyInstance: false);
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var r = await dump.FindLiveInstanceAsync("Character", TestContext.Current.CancellationToken);

        var old = Assert.Single(sent, s => s["cmd"]!.GetValue<string>() == "find_instances");
        Assert.True(old["exact_match"]!.GetValue<bool>());
        Assert.Equal(5, old["limit"]!.GetValue<int>());
        Assert.False(r.Found);
        Assert.Equal("legacy", r.Pick);
    }

    [Fact]
    public async Task FindLiveInstance_OnAnOldDll_IsAskedOncePerConnection()
    {
        // Asked every time, each call would pay a failing round trip and a warning -- dozens in one Detect Stats run.
        var (pipe, sent) = OldDllPipe(anyInstance: true);
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);
        var ct = TestContext.Current.CancellationToken;

        await dump.FindLiveInstanceAsync("PlayerController", ct);
        await dump.FindLiveInstanceAsync("PlayerController", ct);
        Assert.Equal(new[] { "find_live_instance", "find_instances", "find_instances" },
                     sent.Select(s => s["cmd"]!.GetValue<string>()));

        await pipe.ConnectAsync("UE5DumpBfx_1", ct);   // a new connection may be a newer DLL
        sent.Clear();
        await dump.FindLiveInstanceAsync("PlayerController", ct);
        Assert.Equal("find_live_instance", sent[0]["cmd"]!.GetValue<string>());
    }

    [Fact]
    public async Task FindLiveInstance_AnOldDllsAnswer_ThatArrivesAfterAReconnect_DoesNotMarkTheNewConnection()
    {
        // The "Unknown command" reply's continuation can run after the connection dropped and a newer DLL connected --
        // and must not set the flag for a connection that has the command.
        var pipe = new MockPipeClient();
        var cmds = new List<string>();
        bool reconnectDuringRequest = true;
        pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]!.GetValue<string>();
            cmds.Add(cmd);
            if (cmd != "find_live_instance") return new JsonObject { ["ok"] = true, ["instances"] = new JsonArray() };
            if (reconnectDuringRequest)
            {
                reconnectDuringRequest = false;
                pipe.ConnectAsync("UE5DumpBfx_1", TestContext.Current.CancellationToken);   // the game swapped while this request was out
                return new JsonObject { ["ok"] = false, ["error"] = "Unknown command: find_live_instance" };
            }
            return new JsonObject { ["ok"] = true, ["pick"] = "none", ["scanned"] = 1 };
        });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);
        var ct = TestContext.Current.CancellationToken;

        await dump.FindLiveInstanceAsync("A", ct);
        cmds.Clear();
        await dump.FindLiveInstanceAsync("A", ct);

        Assert.Equal("find_live_instance", cmds[0]);
    }

    [Fact]
    public async Task FindLiveInstance_AnotherError_IsStillAnError()
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(_ => new JsonObject { ["ok"] = false, ["error"] = "Instance lookup for class X was cut short" });
        var dump = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        await Assert.ThrowsAsync<InvalidOperationException>(
            () => dump.FindLiveInstanceAsync("X", TestContext.Current.CancellationToken));
    }

    [Fact]
    public void FindLiveInstance_RunsOnTheBulkLane()
        // The resolver walk invoke_function runs, which is on the bulk lane: it walks every object, and keeps the
        // interactive lane (Live Walker) answering meanwhile.
        => Assert.True(LaneRoutingPipeClient.IsBulk("find_live_instance"));

    // ---- [LIVEFUNCS-STEP3] native stack snapshots (docs/live-funcs-step3-items.md, S3-U1) ----
    // The replies are parsed from JSON text, as the pipe delivers them, so every number reads the way it will on the wire.

    private sealed class MarkingCodePage : ISystemCodePage
    {
        public string AnsiModuleName(string moduleFile) => "ce:" + moduleFile;
    }

    private static JsonObject Reply(string json) => JsonNode.Parse(json)!.AsObject();

    [Fact]
    public async Task PeProfileStartAsync_SendsStacksInsideSnapshots_WithoutSizes_AndStacksOnlyHasNoParamFuncs()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req => { sent = req; return new JsonObject { ["ok"] = true, ["hook_active"] = true }; });
        IDumpService svc = CreateService();
        var defaults = new StackStartOptions();
        Assert.Equal((16, 25, 50), (defaults.Depth, defaults.PerRingPerSec, defaults.TotalPerSec));

        await svc.PeProfileStartAsync(new TraceStartOptions
        {
            Bytes = 64L << 20,
            Snapshots = new SnapshotStartOptions
            {
                Bytes = 32L << 20,
                Stacks = new StackStartOptions
                {
                    // A size the UI happens to know must still not go out: it would size a parameter ring.
                    Funcs = new[] { new NamedFunction { ClassName = "DumperTest58Actor", FuncName = "SnapProbe_Call", ParmsSize = 96,
                                                        Keys = new[] { new NameKey(5, 0, 3, 4), new NameKey(5, 1, 3, 4) } } },
                    Depth = 12, PerRingPerSec = 50, TotalPerSec = 150,
                },
            },
        }, TestContext.Current.CancellationToken);

        var snaps = sent!["trace"]!["snapshots"]!.AsObject();
        Assert.Empty(snaps["funcs"]!.AsArray());
        Assert.Equal(32L << 20, snaps["bytes"]!.GetValue<long>());
        var st = Assert.IsType<JsonObject>(snaps["stacks"]);
        var f = Assert.Single(st["funcs"]!.AsArray())!.AsObject();
        Assert.Equal("DumperTest58Actor", f["class"]!.GetValue<string>());
        Assert.Equal("SnapProbe_Call", f["func"]!.GetValue<string>());
        Assert.Equal(new[] { 5, 1, 3, 4 }, f["keys"]!.AsArray()[1]!.AsArray().Select(n => n!.GetValue<int>()));
        Assert.False(f.ContainsKey("parms_size"));
        Assert.Equal(12, st["depth"]!.GetValue<int>());
        Assert.Equal(50, st["per_ring_per_s"]!.GetValue<int>());
        Assert.Equal(150, st["total_per_s"]!.GetValue<int>());
    }

    // A guard: it passes before stacks exist. A DLL that predates them must keep getting exactly the step-2 request.
    [Fact]
    public async Task PeProfileStartAsync_WithoutStacks_IsTheStepTwoRequestByteForByte()
    {
        var sent = new List<string>();
        _pipe.SetHandler(req => { sent.Add(req.ToJsonString()); return new JsonObject { ["ok"] = true, ["hook_active"] = true }; });
        IDumpService svc = CreateService();
        await svc.PeProfileStartAsync(TestContext.Current.CancellationToken);
        await svc.PeProfileStartAsync(new TraceStartOptions
        {
            Bytes = 64L << 20, Ticked = new[] { "0x10" }, ExcludePerFrame = true,
            TickedNames = new[] { new NamedFunction { ClassName = "A", FuncName = "Outer", Keys = new[] { new NameKey(1, 2, 3, 4) } } },
            Snapshots = new SnapshotStartOptions
            {
                Funcs = new[] { new NamedFunction { ClassName = "A", FuncName = "Call", ParmsSize = 152, Keys = new[] { new NameKey(5, 0, 3, 4) } } },
                Bytes = 32L << 20, PerRingPerSec = 30, TotalPerSec = 10000,
            },
        }, TestContext.Current.CancellationToken);

        Assert.Equal("{\"cmd\":\"pe_profile_start\"}", sent[0]);
        Assert.Equal(
            "{\"cmd\":\"pe_profile_start\",\"trace\":{\"bytes\":67108864,\"ticked\":[\"0x10\"],\"exclude_per_frame\":true,"
            + "\"ticked_names\":[{\"class\":\"A\",\"func\":\"Outer\",\"keys\":[[1,2,3,4]]}],"
            + "\"snapshots\":{\"funcs\":[{\"class\":\"A\",\"func\":\"Call\",\"keys\":[[5,0,3,4]],\"parms_size\":152}],"
            + "\"bytes\":33554432,\"per_ring_per_s\":30,\"total_per_s\":10000}}}",
            sent[1]);
    }

    // "Every stack choice refused" (names.stacks 0) must read apart from "an old DLL" (absent).
    [Fact]
    public async Task TheStartAndStopReplies_ReadTraceStackAndNamesStacks_AndTheirAbsenceReadsNull()
    {
        var replies = new Queue<string>(new[]
        {
            // Stacks only: the snapshot buffer is allocated with no parameter ring.
            """
            {"ok":true,"hook_active":true,"trace":{"allocated":true,"tracing":true,"gen":4,"qpc_freq":10000000,"snap_only":true,
             "snap":{"allocated":true,"bytes":33554432,"slots_per_ring":139810,"rings":0},
             "stack":{"rings":2,"depth":16,"per_ring_per_s":100,"total_per_s":200,"captures":812,"skipped_budget":3,
                      "dropped_budget":1443,"spent_ticks":2412345,"max_ticks":51234},
             "names":{"ticks":0,"chosen":0,"stacks":2,"refused":[]}}}
            """,
            // A DLL that knows stacks and refused every one asked: no stack ring, but names.stacks is there.
            """
            {"ok":true,"hook_active":true,"trace":{"allocated":true,"gen":5,
             "names":{"ticks":1,"chosen":0,"stacks":0,"refused":[{"class":"B","func":"Gone","why":"no key"}]}}}
            """,
            // A DLL that predates stacks.
            """
            {"ok":true,"hook_active":true,"trace":{"allocated":true,"gen":6,"names":{"ticks":1,"chosen":0}}}
            """,
            """
            {"ok":true,"recording":false,"trace":{"allocated":false,"gen":4},
             "names":[{"class":"A","func":"Lone","key":[9,0,3,0],"tick":false,"chosen":false,"stack":true,"addresses":1,"arms":1,"arms_full":0},
                      {"class":"A","func":"Old","key":[8,0,3,0],"tick":false,"chosen":true,"addresses":1,"arms":1,"arms_full":0}]}
            """,
        });
        _pipe.SetHandler(_ => Reply(replies.Dequeue()));
        IDumpService svc = CreateService();
        var ct = TestContext.Current.CancellationToken;
        var asked = new TraceStartOptions { Bytes = 64L << 20 };

        var r = (await svc.PeProfileStartAsync(asked, ct)).Trace!;
        var s = Assert.IsType<StackInfo>(r.Stack);
        Assert.Equal((2, 16, 100, 200), (s.Rings, s.Depth, s.PerRingPerSec, s.TotalPerSec));
        Assert.Equal((812UL, 3UL, 1443UL), (s.Captures, s.SkippedBudget, s.DroppedBudget));
        Assert.Equal((2412345UL, 51234UL), (s.SpentTicks, s.MaxTicks));
        Assert.Equal(2, r.Names!.Stacks);
        Assert.Equal(0, r.Snap!.Rings);

        var refused = (await svc.PeProfileStartAsync(asked, ct)).Trace!;
        Assert.Null(refused.Stack);
        Assert.Equal(0, refused.Names!.Stacks);

        var old = (await svc.PeProfileStartAsync(asked, ct)).Trace!;
        Assert.Null(old.Stack);
        Assert.Null(old.Names!.Stacks);

        var stopped = await svc.PeProfileStopWithTraceAsync(ct);
        Assert.True(stopped!.Followed[0].Stack);
        Assert.False(stopped.Followed[1].Stack);
    }

    [Fact]
    public async Task PeStackGetAsync_ReadsASitesUFunctionNames_AndTheirAbsence()
    {
        // [LIVEFUNCS-STEP3] The DLL's native-entry index on a site; an older DLL sends none of it.
        _pipe.SetHandler(req => Reply("""
            {"ok":true,"allocated":true,"gen":5,"qpc_freq":10000000,"ring":0,"kind":"stack","rings":[],"count":1,"next":1,
             "orphans":0,
             "items":[{"index":0,"entry_seq":1,"flags":0,"ticks":9,"len":16,"frames":[0,1]}],
             "sites":[{"addr":"0x7FF6A0001018","module":"Game.exe","module_base":"0x7FF6A0000000","rva":4120,
                       "fn":"0x7FF6A0001000","fn_rva":4096,"unwind":true,"ufunc":"0x2C0001230","class":"Weapon",
                       "func":"Fire","shared":3},
                      {"addr":"0x7FF6A0002010","module":"Game.exe","module_base":"0x7FF6A0000000","rva":8208,
                       "fn":"0x7FF6A0002000","fn_rva":8192,"unwind":true}]}
            """));
        IDumpService svc = CreateService();
        var page = await svc.PeStackGetAsync(5, 0, 0, 16, TestContext.Current.CancellationToken);
        var named = page.Items[0].Frames[0];
        Assert.Equal((0x2C0001230UL, "Weapon", "Fire", 3), (named.UFunc, named.ClassName, named.FuncName, named.Shared));
        var plain = page.Items[0].Frames[1];
        Assert.Equal((0UL, "", "", 0), (plain.UFunc, plain.ClassName, plain.FuncName, plain.Shared));
    }

    [Fact]
    public async Task PeStackGetAsync_ReadsWhetherASitesEntryIsTheInterpreter()
    {
        // [A1-INTERP-LABEL] script: true on the script functions' entry; absent (an older DLL, or native code) is false.
        _pipe.SetHandler(req => Reply("""
            {"ok":true,"allocated":true,"gen":5,"qpc_freq":10000000,"ring":0,"kind":"stack","rings":[],"count":1,"next":1,
             "orphans":0,
             "items":[{"index":0,"entry_seq":1,"flags":0,"ticks":9,"len":16,"frames":[0,1,2,3]}],
             "sites":[{"addr":"0x7FF6A0001525","module":"Game.exe","module_base":"0x7FF6A0000000","rva":5413,
                       "fn":"0x7FF6A0001000","fn_rva":4096,"unwind":true,"ufunc":"0x2C0001230","class":"x00_Snd_Common_C",
                       "func":"Game - CasinoNpcScheduleEnd","shared":6678,"script":true},
                      {"addr":"0x7FF6A0002010","module":"Game.exe","module_base":"0x7FF6A0000000","rva":8208,
                       "fn":"0x7FF6A0002000","fn_rva":8192,"unwind":true,"ufunc":"0x2C0004560","class":"Weapon",
                       "func":"Fire"},
                      {"addr":"0x7FF6A0003010","module":"Game.exe","module_base":"0x7FF6A0000000","rva":12304,
                       "fn":"0x7FF6A0003000","fn_rva":12288,"unwind":true,"ufunc":"0x2C0007890","class":"Gen",
                       "func":"execStub","shared":300},
                      {"addr":"0x7FF6A0004010","module":"Game.exe","module_base":"0x7FF6A0000000","rva":16400,
                       "fn":"0x7FF6A0004000","fn_rva":16384,"unwind":true,"ufunc":"0x2C000ABC0","class":"BP_A_C",
                       "func":"Tick","script":true}]}
            """));
        IDumpService svc = CreateService();
        var page = await svc.PeStackGetAsync(5, 0, 0, 16, TestContext.Current.CancellationToken);
        var f = page.Items[0].Frames;
        // Read from its own key: many natives folded onto one thunk are not script, and a lone script entry is.
        Assert.Equal(new[] { true, false, false, true }, f.Select(s => s.Script).ToArray());
    }

    [Fact]
    public async Task PeStackGetAsync_SendsKindStack_AndResolvesFramesToTheirSites_WithTheCeModule()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            // Frame lists are deliberately not 0, 1, 2: an index is a position in "sites", not in the frame list.
            return Reply("""
                {"ok":true,"allocated":true,"gen":5,"qpc_freq":10000000,"ring":1,"kind":"stack",
                 "rings":[{"ring":0,"cap":128,"depth":16,"written":420,"first_valid":0,"skipped_budget":0,"dropped_budget":1443,"spent_ticks":1234567},
                          {"ring":1,"cap":128,"depth":16,"written":9,"first_valid":0,"skipped_budget":2,"dropped_budget":0,"spent_ticks":7654}],
                 "count":2,"next":9,"orphans":3,
                 "items":[{"index":7,"entry_seq":1234,"flags":0,"ticks":412,"frames":[2,0,1]},
                          {"index":8,"entry_seq":1240,"flags":5,"ticks":4294967295,"frames":[3,9,-1,1]}],
                 "sites":[{"addr":"0x7FF6A14804C9","module":"DumperTest58-Win64-Shipping.exe","module_base":"0x7FF6A0000000",
                           "rva":21497033,"fn":"0x7FF6A1480440","fn_rva":21496896,"unwind":true},
                          {"addr":"0x7FF6A0F00123","module":"DumperTest58-Win64-Shipping.exe","module_base":"0x7FF6A0000000",
                           "rva":15728931,"fn":"0x7FF6A0F00000","fn_rva":15728640,"unwind":true,"known":"process_event"},
                          {"addr":"0x7FFC12345678","module":"dxgi.dll","module_base":"0x7FFC12300000",
                           "rva":284280,"fn":"0x7FFC12345000","fn_rva":282624,"unwind":true,"own":true},
                          {"addr":"0x1F000012345","module":"","unwind":false}]}
                """);
        });
        IDumpService svc = new DumpService(_pipe, _log, new MarkingCodePage());
        var page = await svc.PeStackGetAsync(5, 1, 7, 512, TestContext.Current.CancellationToken);

        Assert.Equal("pe_snap_get", sent!["cmd"]!.GetValue<string>());
        Assert.True(LaneRoutingPipeClient.IsBulk(sent["cmd"]!.GetValue<string>()));
        Assert.Equal("stack", sent["kind"]?.GetValue<string>());
        Assert.Equal((5UL, 1, 7UL, 512),
                     (sent["gen"]!.GetValue<ulong>(), sent["ring"]!.GetValue<int>(), sent["from"]!.GetValue<ulong>(), sent["max"]!.GetValue<int>()));

        Assert.Equal(5UL, page.Info.Gen);
        Assert.False(page.Stale);
        Assert.Equal((1, 2, 9UL, 3UL), (page.Ring, page.Count, page.Next, page.Orphans));
        Assert.Equal(2, page.Rings.Count);
        Assert.Equal((128, 420UL, 1443UL), (page.Rings[0].Cap, page.Rings[0].Written, page.Rings[0].DroppedBudget));
        Assert.Equal((9UL, 2UL), (page.Rings[1].Written, page.Rings[1].SkippedBudget));

        var a = page.Items[0];
        Assert.Equal((7UL, 1234UL, 0, 412u), (a.Index, a.EntrySeq, a.Flags, a.Ticks));
        Assert.Equal(new[] { 0x7FFC12345678UL, 0x7FF6A14804C9UL, 0x7FF6A0F00123UL }, a.Frames.Select(x => x.Addr));

        var own = a.Frames[0];
        Assert.True(own.Own);
        Assert.Equal(("dxgi.dll", "ce:dxgi.dll", 0x7FFC12300000UL, 284280u), (own.Module, own.CeModule, own.ModuleBase, own.Rva));
        Assert.Equal("", own.Known);

        var game = a.Frames[1];
        Assert.Equal("ce:DumperTest58-Win64-Shipping.exe", game.CeModule);
        Assert.Equal("0x7FF6A0000000", game.ModuleBaseHex);
        Assert.Equal((0x7FF6A1480440UL, 21496896u, 21497033u), (game.Fn, game.FnRva, game.Rva));
        Assert.True(game.Unwind);
        Assert.False(game.Own);
        Assert.Equal("", game.Known);
        Assert.Equal("process_event", a.Frames[2].Known);

        var b = page.Items[1];
        Assert.Equal(StackSlot.Partial | StackSlot.More, b.Flags);
        Assert.Equal(uint.MaxValue, b.Ticks);
        Assert.Equal(2, b.Frames.Count);                 // 9 and -1 name no site: dropped, and logged
        var nowhere = b.Frames[0];
        Assert.Equal(0x1F000012345UL, nowhere.Addr);
        Assert.Equal(("", "", 0UL, ""), (nowhere.Module, nowhere.CeModule, nowhere.ModuleBase, nowhere.ModuleBaseHex));
        Assert.Equal((0UL, 0u, 0u), (nowhere.Fn, nowhere.FnRva, nowhere.Rva));
        Assert.False(nowhere.Unwind);
        Assert.Same(a.Frames[2], b.Frames[1]);           // one site, one object, whichever slots hold it
        Assert.Contains(_log.Messages, m => m.StartsWith("[WARN") && m.Contains("dropped 2 frame"));
    }

    // One command, two reply shapes: a page not marked as stacks carries parameter slots, which must never be
    // joined to calls as stacks. A refused or stale page carries nothing to misread, and stays quiet.
    [Fact]
    public async Task PeStackGetAsync_APageNotMarkedAsStacks_ReadsNoSlots_AndAStalePageStaysQuiet()
    {
        var replies = new Queue<string>(new[]
        {
            """
            {"ok":true,"gen":5,"ring":0,"count":1,"next":3,"orphans":0,
             "items":[{"index":2,"entry_seq":9,"phase":"entry","len":4,"flags":0,"arm":0,"data":"KQAAAA=="}]}
            """,
            """
            {"ok":true,"gen":6,"ring":0,"stale":true,"count":0,"next":2,"items":[]}
            """,
        });
        _pipe.SetHandler(_ => Reply(replies.Dequeue()));
        IDumpService svc = CreateService();
        var ct = TestContext.Current.CancellationToken;

        var param = await svc.PeStackGetAsync(5, 0, 2, 512, ct);
        Assert.Empty(param.Items);
        Assert.Equal(0, param.Count);
        Assert.Equal(2UL, param.Next);                  // no further page: the caller's paging stops here
        Assert.Single(_log.Messages, m => m.StartsWith("[WARN"));

        var stale = await svc.PeStackGetAsync(5, 0, 2, 512, ct);
        Assert.True(stale.Stale);
        Assert.Empty(stale.Items);
        Assert.Single(_log.Messages, m => m.StartsWith("[WARN"));
    }

    // --- WalkFunctionsAsync: struct_fields parsing ---

    [Fact]
    public async Task WalkFunctionsAsync_ParsesStructFields()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["count"] = 1,
            ["functions"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "SetAttribute",
                    ["full"] = "Function SetAttribute",
                    ["addr"] = "0x100",
                    ["flags"] = (uint)0,
                    ["num_parms"] = (byte)1,
                    ["parms_size"] = (ushort)8,
                    ["ret_offset"] = (ushort)0xFFFF,
                    ["ret"] = "",
                    ["params"] = new JsonArray
                    {
                        new JsonObject
                        {
                            ["name"] = "NewValue",
                            ["type"] = "StructProperty",
                            ["size"] = 8,
                            ["offset"] = 0,
                            ["out"] = false,
                            ["ret"] = false,
                            ["struct_type"] = "GameplayAttributeData",
                            ["struct_fields"] = new JsonArray
                            {
                                new JsonObject { ["name"] = "BaseValue", ["type"] = "FloatProperty", ["offset"] = 0, ["size"] = 4 },
                                new JsonObject { ["name"] = "CurrentValue", ["type"] = "FloatProperty", ["offset"] = 4, ["size"] = 4 },
                            }
                        }
                    }
                }
            }
        });

        var svc = CreateService();
        var funcs = await svc.WalkFunctionsAsync("0x7FF000", TestContext.Current.CancellationToken);

        Assert.Single(funcs);
        Assert.Single(funcs[0].Params);
        var param = funcs[0].Params[0];
        Assert.Equal("StructProperty", param.TypeName);
        Assert.Equal("GameplayAttributeData", param.StructName);
        Assert.Equal(2, param.StructFields.Count);
        Assert.Equal("BaseValue", param.StructFields[0].Name);
        Assert.Equal("FloatProperty", param.StructFields[0].TypeName);
        Assert.Equal(0, param.StructFields[0].Offset);
        Assert.Equal(4, param.StructFields[0].Size);
        Assert.Equal("CurrentValue", param.StructFields[1].Name);
        Assert.Equal(4, param.StructFields[1].Offset);
    }

    // [EXTPR-539-540-2026-10-02] `parm` says which chain entries are parameters (a Blueprint function's
    // locals follow them in the same chain). A DLL that predates the key sends none, and that must stay apart
    // from "not a parameter".
    [Fact]
    public async Task WalkFunctionsAsync_ReadsTheParmFlag_AndKeepsItsAbsenceApart()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["count"] = 1,
            ["functions"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "DoIt",
                    ["addr"] = "0x100",
                    ["num_parms"] = (byte)1,
                    ["parms_size"] = (ushort)4,
                    ["params"] = new JsonArray
                    {
                        new JsonObject { ["name"] = "Count", ["type"] = "IntProperty", ["size"] = 4, ["offset"] = 0, ["parm"] = true },
                        new JsonObject { ["name"] = "Temp_int_Variable", ["type"] = "IntProperty", ["size"] = 4, ["offset"] = 4, ["parm"] = false },
                        new JsonObject { ["name"] = "FromAnOlderDll", ["type"] = "IntProperty", ["size"] = 4, ["offset"] = 8 },
                    }
                }
            }
        });

        var svc = CreateService();
        var funcs = await svc.WalkFunctionsAsync("0x7FF000", TestContext.Current.CancellationToken);

        var ps = Assert.Single(funcs).Params;
        Assert.Equal(3, ps.Count);
        Assert.True(ps[0].IsParm);
        Assert.False(ps[1].IsParm);
        Assert.Null(ps[2].IsParm);
    }

    // [VND584-04] The function list's interface half: asked for with include_interfaces, read back as ViaInterface, and
    // shown with the interface's name so the row says where the function comes from.
    [Fact]
    public async Task WalkFunctionsWithInterfacesAsync_AsksForThem_AndReadsTheInterface()
    {
        JsonObject? sent = null;
        _pipe.SetHandler(req =>
        {
            sent = req;
            return new JsonObject
            {
                ["ok"] = true, ["count"] = 2,
                ["functions"] = new JsonArray
                {
                    new JsonObject { ["name"] = "Tick", ["addr"] = "0x100", ["params"] = new JsonArray() },
                    new JsonObject { ["name"] = "DoFoo", ["addr"] = "0x200", ["interface"] = "FooInterface",
                                     ["params"] = new JsonArray() },
                },
            };
        });

        IDumpService svc = CreateService();
        var funcs = await svc.WalkFunctionsWithInterfacesAsync("0x7FF000", TestContext.Current.CancellationToken);

        Assert.True(sent?["include_interfaces"]?.GetValue<bool>() ?? false);
        Assert.Equal("", funcs[0].ViaInterface);
        Assert.Equal("Tick", funcs[0].DisplayName);
        Assert.Equal("FooInterface", funcs[1].ViaInterface);
        Assert.Contains("FooInterface", funcs[1].DisplayName);
        Assert.StartsWith("DoFoo", funcs[1].DisplayName);
    }

    // [A3-FIRE-STRUCT-BOOLMASK] A packed bool sub-field carries its single-bit mask on the wire,
    // so FIRE and Copy AA Script can read-modify-write its bit instead of the whole byte.
    [Fact]
    public async Task WalkFunctionsAsync_ParsesAStructSubFieldsBoolMask()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["count"] = 1,
            ["functions"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "OnHit", ["full"] = "Function OnHit", ["addr"] = "0x100",
                    ["flags"] = (uint)0, ["num_parms"] = (byte)1, ["parms_size"] = (ushort)8,
                    ["ret_offset"] = (ushort)0xFFFF, ["ret"] = "",
                    ["params"] = new JsonArray
                    {
                        new JsonObject
                        {
                            ["name"] = "Hit", ["type"] = "StructProperty", ["size"] = 8, ["offset"] = 0,
                            ["out"] = false, ["ret"] = false, ["struct_type"] = "HitResult",
                            ["struct_fields"] = new JsonArray
                            {
                                new JsonObject { ["name"] = "bBlockingHit", ["type"] = "BoolProperty", ["offset"] = 0, ["size"] = 1, ["bool_mask"] = 1 },
                                new JsonObject { ["name"] = "bStartPenetrating", ["type"] = "BoolProperty", ["offset"] = 0, ["size"] = 1, ["bool_mask"] = 2 },
                                new JsonObject { ["name"] = "Time", ["type"] = "FloatProperty", ["offset"] = 4, ["size"] = 4 },
                            }
                        }
                    }
                }
            }
        });

        var svc = CreateService();
        var funcs = await svc.WalkFunctionsAsync("0x7FF000", TestContext.Current.CancellationToken);

        var sf = funcs[0].Params[0].StructFields;
        Assert.Equal(1, sf[0].BoolFieldMask);
        Assert.Equal(2, sf[1].BoolFieldMask);
        Assert.Equal(0, sf[2].BoolFieldMask);   // absent = 0: not a packed bool
    }

    // [A3-BOOL-NATIVE-NOWRITE] The DLL marks a native (whole-byte) bool with an additive key; the
    // UI must parse it, or it cannot tell a native bool from an unresolved packed one.
    [Fact]
    public async Task WalkInstanceAsync_ParsesBoolNative()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["name"] = "TestObj", ["class"] = "Actor",
            ["class_addr"] = "0x200", ["outer"] = "0x0", ["outer_name"] = "", ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject { ["name"] = "bNative", ["type"] = "BoolProperty", ["offset"] = 16, ["size"] = 1,
                                 ["hex"] = "01", ["value"] = "true", ["bool_native"] = true },
                new JsonObject { ["name"] = "bPacked", ["type"] = "BoolProperty", ["offset"] = 17, ["size"] = 1,
                                 ["hex"] = "04", ["value"] = "true", ["bool_bit"] = 2, ["bool_mask"] = 4, ["bool_byte_offset"] = 0 },
                new JsonObject { ["name"] = "bUnresolved", ["type"] = "BoolProperty", ["offset"] = 18, ["size"] = 1,
                                 ["hex"] = "01", ["value"] = "true" },
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(result.Fields[0].BoolNative);
        Assert.False(result.Fields[1].BoolNative);
        Assert.Equal(4, result.Fields[1].BoolFieldMask);
        Assert.False(result.Fields[2].BoolNative);   // no key: UNRESOLVED, not native
        Assert.Equal(0, result.Fields[2].BoolFieldMask);
    }

    // [CEXML-HANDLE-HOP] An optional's pointer that came out of a weak handle is marked by the DLL; the UI keeps it.
    [Fact]
    public async Task WalkInstanceAsync_ParsesPtrViaHandle()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = "0x100", ["name"] = "TestObj", ["class"] = "Actor",
            ["class_addr"] = "0x200", ["outer"] = "0x0", ["outer_name"] = "", ["outer_class"] = "",
            ["fields"] = new JsonArray
            {
                new JsonObject { ["name"] = "MaybeWeak", ["type"] = "OptionalProperty", ["offset"] = 16, ["size"] = 12,
                                 ["ptr"] = "0x5000", ["ptr_class"] = "Actor", ["ptr_via_handle"] = true },
                new JsonObject { ["name"] = "MaybeObj", ["type"] = "OptionalProperty", ["offset"] = 32, ["size"] = 16,
                                 ["ptr"] = "0x6000", ["ptr_class"] = "Actor" },
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.True(result.Fields[0].PtrViaHandle);
        Assert.False(result.Fields[1].PtrViaHandle);   // no key: a raw pointer, as before
    }

    [Fact]
    public async Task WalkFunctionsAsync_MissingStructFields_EmptyList()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["count"] = 1,
            ["functions"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "OldFunc",
                    ["full"] = "Function OldFunc",
                    ["addr"] = "0x100",
                    ["flags"] = (uint)0,
                    ["num_parms"] = (byte)1,
                    ["parms_size"] = (ushort)4,
                    ["ret_offset"] = (ushort)0xFFFF,
                    ["ret"] = "",
                    ["params"] = new JsonArray
                    {
                        new JsonObject
                        {
                            ["name"] = "Amount",
                            ["type"] = "IntProperty",
                            ["size"] = 4,
                            ["offset"] = 0,
                            ["out"] = false,
                            ["ret"] = false,
                            // No struct_fields key — backward compat
                        }
                    }
                }
            }
        });

        var svc = CreateService();
        var funcs = await svc.WalkFunctionsAsync("0x7FF000", TestContext.Current.CancellationToken);

        Assert.Single(funcs);
        var param = funcs[0].Params[0];
        Assert.Empty(param.StructFields);
    }

    [Fact]
    public async Task WalkFunctionsAsync_StructParamNoFields_EmptyList()
    {
        // StructProperty with struct_type but no struct_fields (DLL couldn't resolve)
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["count"] = 1,
            ["functions"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "DoThing",
                    ["full"] = "Function DoThing",
                    ["addr"] = "0x100",
                    ["flags"] = (uint)0,
                    ["num_parms"] = (byte)1,
                    ["parms_size"] = (ushort)16,
                    ["ret_offset"] = (ushort)0xFFFF,
                    ["ret"] = "",
                    ["params"] = new JsonArray
                    {
                        new JsonObject
                        {
                            ["name"] = "Data",
                            ["type"] = "StructProperty",
                            ["size"] = 16,
                            ["offset"] = 0,
                            ["out"] = false,
                            ["ret"] = false,
                            ["struct_type"] = "CustomStruct",
                            // No struct_fields
                        }
                    }
                }
            }
        });

        var svc = CreateService();
        var funcs = await svc.WalkFunctionsAsync("0x7FF000", TestContext.Current.CancellationToken);

        var param = funcs[0].Params[0];
        Assert.Equal("CustomStruct", param.StructName);
        Assert.Empty(param.StructFields);
    }

    // --- WalkInstanceAsync: definition object (ScriptStruct/Class) ---

    [Fact]
    public async Task WalkInstanceAsync_DefinitionObject_ParsesFieldsCorrectly()
    {
        // Simulates walk_instance response when instanceAddr is a UScriptStruct definition.
        // DLL detects className="ScriptStruct" and returns field definitions via WalkClassEx.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x7FF12345",
            ["name"] = "JackDataTableCoinShop",
            ["class"] = "ScriptStruct",
            ["class_addr"] = "0x7FF00100",
            ["outer"] = "0x7FF00200",
            ["outer_name"] = "CoinShopPackage",
            ["outer_class"] = "Package",
            ["is_definition"] = true,
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "ItemID",
                    ["type"] = "IntProperty",
                    ["offset"] = 0,
                    ["size"] = 4,
                    // No hex or value — definition only
                },
                new JsonObject
                {
                    ["name"] = "Price",
                    ["type"] = "FloatProperty",
                    ["offset"] = 4,
                    ["size"] = 4,
                    ["value"] = "",
                },
                new JsonObject
                {
                    ["name"] = "ItemClass",
                    ["type"] = "ObjectProperty",
                    ["offset"] = 8,
                    ["size"] = 8,
                    ["value"] = "\u2192 ItemBase",
                },
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x7FF12345", ct: TestContext.Current.CancellationToken);

        Assert.Equal("JackDataTableCoinShop", result.Name);
        Assert.Equal("ScriptStruct", result.ClassName);
        Assert.True(result.IsDefinition);
        Assert.Equal(3, result.Fields.Count);

        Assert.Equal("ItemID", result.Fields[0].Name);
        Assert.Equal("IntProperty", result.Fields[0].TypeName);
        Assert.Equal(0, result.Fields[0].Offset);
        Assert.Equal(4, result.Fields[0].Size);

        Assert.Equal("Price", result.Fields[1].Name);
        Assert.Equal("FloatProperty", result.Fields[1].TypeName);
        Assert.Equal(4, result.Fields[1].Offset);

        Assert.Equal("ItemClass", result.Fields[2].Name);
        Assert.Equal("ObjectProperty", result.Fields[2].TypeName);
        Assert.Equal("\u2192 ItemBase", result.Fields[2].TypedValue);
    }

    [Fact]
    public async Task WalkInstanceAsync_DefinitionObject_EmptyFields()
    {
        // UScriptStruct with no properties → empty field list
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x7FF12345",
            ["name"] = "EmptyStruct",
            ["class"] = "ScriptStruct",
            ["class_addr"] = "0x7FF00100",
            ["outer"] = "0x0",
            ["outer_name"] = "",
            ["outer_class"] = "",
            ["fields"] = new JsonArray()
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x7FF12345", ct: TestContext.Current.CancellationToken);

        Assert.Equal("EmptyStruct", result.Name);
        Assert.Equal("ScriptStruct", result.ClassName);
        // Backward compat: no is_definition key → false
        Assert.False(result.IsDefinition);
        Assert.Empty(result.Fields);
    }

    // --- WalkInstanceAsync: Guess What (fill_gaps / guessed flag) ---

    [Fact]
    public async Task WalkInstanceAsync_ParsesGuessedFlag()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "TestObj",
            ["class"] = "TestClass",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "Health",
                    ["type"] = "FloatProperty",
                    ["offset"] = 0x90,
                    ["size"] = 4,
                    ["value"] = "100",
                    ["hex"] = "0000C842",
                },
                new JsonObject
                {
                    ["name"] = "?0xC0_i32",
                    ["type"] = "Int32?",
                    ["offset"] = 0xC0,
                    ["size"] = 4,
                    ["value"] = "171",
                    ["hex"] = "AB000000",
                    ["guessed"] = true,
                },
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.Equal(2, result.Fields.Count);
        Assert.False(result.Fields[0].IsGuessed);
        Assert.True(result.Fields[1].IsGuessed);
        Assert.Equal("?0xC0_i32", result.Fields[1].Name);
        Assert.Equal("Int32?", result.Fields[1].TypeName);
    }

    /// <summary>[LW-SUBSYSTEM-COLLECTION] walk_instance sends "synthetic": true only on a row it found by shape; a
    /// row without the key is a reflected one.</summary>
    [Fact]
    public async Task WalkInstanceAsync_ParsesSyntheticFlag()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["addr"] = "0x100",
            ["name"] = "World",
            ["class"] = "World",
            ["fields"] = new JsonArray
            {
                new JsonObject
                {
                    ["name"] = "AuthorityGameMode",
                    ["type"] = "ObjectProperty",
                    ["offset"] = 0x158,
                    ["size"] = 8,
                },
                new JsonObject
                {
                    ["name"] = "(SubsystemCollection)",
                    ["type"] = "MapProperty",
                    ["offset"] = 0x9F0,
                    ["size"] = 0x50,
                    ["synthetic"] = true,
                    ["map_count"] = 41,
                    ["map_key_type"] = "ClassProperty",
                    ["map_value_type"] = "ObjectProperty",
                    ["map_stride"] = 0x18,
                    ["map_value_offset"] = 8,
                },
            }
        });

        var svc = CreateService();
        var result = await svc.WalkInstanceAsync("0x100", ct: TestContext.Current.CancellationToken);

        Assert.Equal(2, result.Fields.Count);
        Assert.False(result.Fields[0].IsSynthetic);
        Assert.True(result.Fields[1].IsSynthetic);
        Assert.False(result.Fields[1].IsGuessed);
        Assert.True(result.Fields[1].IsContainerNavigable);
    }

    [Fact]
    public async Task WalkInstanceAsync_FillGapsParam_SentWhenTrue()
    {
        JsonObject? capturedRequest = null;
        _pipe.SetHandler(req =>
        {
            capturedRequest = req;
            return new JsonObject
            {
                ["ok"] = true,
                ["addr"] = "0x100",
                ["name"] = "TestObj",
                ["class"] = "TestClass",
                ["fields"] = new JsonArray()
            };
        });

        var svc = CreateService();
        await svc.WalkInstanceAsync("0x100", fillGaps: true, ct: TestContext.Current.CancellationToken);

        Assert.NotNull(capturedRequest);
        Assert.True(capturedRequest!["fill_gaps"]?.GetValue<bool>());
    }

    [Fact]
    public async Task WalkInstanceAsync_FillGapsParam_NotSentWhenFalse()
    {
        JsonObject? capturedRequest = null;
        _pipe.SetHandler(req =>
        {
            capturedRequest = req;
            return new JsonObject
            {
                ["ok"] = true,
                ["addr"] = "0x100",
                ["name"] = "TestObj",
                ["class"] = "TestClass",
                ["fields"] = new JsonArray()
            };
        });

        var svc = CreateService();
        await svc.WalkInstanceAsync("0x100", fillGaps: false, ct: TestContext.Current.CancellationToken);

        Assert.NotNull(capturedRequest);
        Assert.Null(capturedRequest!["fill_gaps"]);
    }

    [Fact]
    public void GuessedField_IsNotEditable()
    {
        var field = new LiveFieldValue
        {
            Name = "?0xC0_i32",
            TypeName = "Int32?",
            Offset = 0xC0,
            Size = 4,
            TypedValue = "171",
            HexValue = "AB000000",
            IsGuessed = true,
        };
        field.FieldAddress = "0x1000C0";

        Assert.False(field.IsEditable);
    }

    [Fact]
    public void GuessedField_IsNotNavigable()
    {
        var field = new LiveFieldValue
        {
            Name = "?0xC0_ptr",
            TypeName = "Pointer?",
            Offset = 0xC0,
            Size = 8,
            TypedValue = "0x7FF12345",
            HexValue = "4523F17F00000000",
            PtrAddress = "0x7FF12345",
            IsGuessed = true,
        };

        Assert.False(field.IsNavigable);
        Assert.False(field.IsContainerNavigable);
    }

    [Fact]
    public async Task ReadArrayElementsAsync_ParsesResponse()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["total"] = 128,
            ["read"] = 3,
            ["inner_type"] = "IntProperty",
            ["elem_size"] = 4,
            ["elements"] = new JsonArray
            {
                new JsonObject { ["i"] = 0, ["v"] = "42", ["h"] = "2A000000" },
                new JsonObject { ["i"] = 1, ["v"] = "99", ["h"] = "63000000" },
                new JsonObject { ["i"] = 2, ["v"] = "-1", ["h"] = "FFFFFFFF" },
            }
        });

        var svc = CreateService();
        var result = await svc.ReadArrayElementsAsync("0x100", 256, "0x200", "IntProperty", 4, ct: TestContext.Current.CancellationToken);

        Assert.Equal(128, result.TotalCount);
        Assert.Equal(3, result.ReadCount);
        Assert.Equal("IntProperty", result.InnerType);
        Assert.Equal(4, result.ElemSize);
        Assert.Equal(3, result.Elements.Count);
        Assert.Equal(42, int.Parse(result.Elements[0].Value));
        Assert.Equal("2A000000", result.Elements[0].Hex);
    }

    // --- WalkFunctionPropsAsync: Path 1 (bytecode) vs Path 2 (native disasm) ---

    [Fact]
    public async Task WalkFunctionPropsAsync_ParsesBytecodeMethod()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["query_addr"] = "0x100",
            ["script_bytes"] = 12544,
            ["method"] = "bytecode",
            ["unmapped"] = 0,
            ["props"] = new JsonArray
            {
                new JsonObject
                {
                    ["prop_addr"] = "0x200",
                    ["name"] = "CurrentHealth",
                    ["type"] = "FloatProperty",
                    ["occurrences"] = 5,
                    ["write_count"] = 2,
                    ["scope"] = "instance",
                    // bytecode rows carry no offset/confidence
                },
            }
        });

        var svc = CreateService();
        var res = await svc.WalkFunctionPropsAsync("0x100", TestContext.Current.CancellationToken);

        Assert.Equal("bytecode", res.Method);
        Assert.False(res.IsDisasm);
        Assert.Equal(12544, res.ScriptBytes);
        Assert.Single(res.Props);
        Assert.Equal("CurrentHealth", res.Props[0].Name);
        Assert.Equal(-1, res.Props[0].Offset);            // absent → -1
        Assert.Equal("", res.Props[0].Confidence);        // absent → ""
        Assert.True(res.Props[0].IsClassField);
    }

    [Fact]
    public async Task WalkFunctionPropsAsync_ParsesNativeDisasmMethod()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["query_addr"] = "0x100",
            ["script_bytes"] = 0,                  // native — no bytecode
            ["method"] = "disasm",
            ["unmapped"] = 3,
            ["props"] = new JsonArray
            {
                new JsonObject
                {
                    ["prop_addr"] = "0x200",
                    ["name"] = "MaxHealth",
                    ["type"] = "FloatProperty",
                    ["occurrences"] = 2,
                    ["write_count"] = 1,
                    ["scope"] = "instance",
                    ["offset"] = 0x1C0,
                    ["confidence"] = "high",
                },
                new JsonObject
                {
                    ["prop_addr"] = "0x208",
                    ["name"] = "Stamina",
                    ["type"] = "FloatProperty",
                    ["occurrences"] = 1,
                    ["write_count"] = 0,
                    ["scope"] = "instance",
                    ["offset"] = 0x1C8,
                    ["confidence"] = "low",
                },
            }
        });

        var svc = CreateService();
        var res = await svc.WalkFunctionPropsAsync("0x100", TestContext.Current.CancellationToken);

        Assert.Equal("disasm", res.Method);
        Assert.True(res.IsDisasm);
        Assert.Equal(0, res.ScriptBytes);
        Assert.Equal(3, res.Unmapped);
        Assert.Equal(2, res.Props.Count);

        Assert.Equal(0x1C0, res.Props[0].Offset);
        Assert.Equal("high", res.Props[0].Confidence);
        Assert.False(res.Props[0].IsLowConfidence);

        Assert.Equal("low", res.Props[1].Confidence);
        Assert.True(res.Props[1].IsLowConfidence);
    }

    /// <summary>[DENKEN-WRITE-SITES] A native row carries the instructions that write it; an older DLL, or a read-only
    /// row, carries none.</summary>
    [Fact]
    public async Task WalkFunctionPropsAsync_ParsesWriteSites()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["query_addr"] = "0x100",
            ["script_bytes"] = 0,
            ["method"] = "disasm",
            ["unmapped"] = 0,
            ["props"] = new JsonArray
            {
                new JsonObject
                {
                    ["prop_addr"] = "0x200", ["name"] = "Health", ["type"] = "FloatProperty",
                    ["occurrences"] = 3, ["write_count"] = 2, ["scope"] = "instance", ["offset"] = 0x1C0,
                    ["confidence"] = "high",
                    ["write_sites"] = new JsonArray { "0x7FF612340010", "0x7FF612340030" },
                    ["write_sites_via_this"] = 1,
                    ["write_sites_truncated"] = true,
                    ["shared_offset"] = 2,
                },
                new JsonObject
                {
                    ["prop_addr"] = "0x208", ["name"] = "MaxHealth", ["type"] = "FloatProperty",
                    ["occurrences"] = 1, ["write_count"] = 0, ["scope"] = "instance", ["offset"] = 0x1C4,
                    ["confidence"] = "high",
                },
            }
        });

        var res = await CreateService().WalkFunctionPropsAsync("0x100", TestContext.Current.CancellationToken);

        Assert.Equal(new[] { "0x7FF612340010", "0x7FF612340030" }, res.Props[0].WriteSites);
        Assert.True(res.Props[0].WriteSitesTruncated);
        Assert.Equal(1, res.Props[0].WriteSitesViaThis);
        Assert.Equal(2, res.Props[0].SharedOffset);
        Assert.Equal("0x7FF612340010 +1…", res.Props[0].WriteSitesText);
        Assert.Equal(0, res.Props[1].SharedOffset);
        Assert.Empty(res.Props[1].WriteSites);
        Assert.False(res.Props[1].WriteSitesTruncated);
        Assert.Equal("", res.Props[1].WriteSitesText);
    }

    [Fact]
    public void FunctionPropRef_WriteSitesText_NamesTheFirstAndCountsTheRest()
    {
        Assert.Equal("0x10", new UE5DumpUI.Models.FunctionPropRef { WriteSites = new[] { "0x10" }, WriteSitesViaThis = 1 }.WriteSitesText);
        Assert.Equal("0x10 +2", new UE5DumpUI.Models.FunctionPropRef
            { WriteSites = new[] { "0x10", "0x20", "0x30" }, WriteSitesViaThis = 1 }.WriteSitesText);
        Assert.Equal("", new UE5DumpUI.Models.FunctionPropRef().WriteSitesText);
        // When not even the first site is proven to write through `this`, the text says so.
        Assert.Equal("0x10 ?", new UE5DumpUI.Models.FunctionPropRef { WriteSites = new[] { "0x10" } }.WriteSitesText);
    }

    [Fact]
    public async Task WalkFunctionPropsAsync_ParsesNoneMethod()
    {
        // Native function but UFunction::Func offset unresolved on this build.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["query_addr"] = "0x100",
            ["script_bytes"] = 0,
            ["method"] = "none",
            ["unmapped"] = 0,
            ["props"] = new JsonArray()
        });

        var svc = CreateService();
        var res = await svc.WalkFunctionPropsAsync("0x100", TestContext.Current.CancellationToken);

        Assert.Equal("none", res.Method);
        Assert.False(res.IsDisasm);
        Assert.Empty(res.Props);
    }

    [Fact]
    public async Task WalkFunctionPropsAsync_DefaultsToBytecodeWhenMethodAbsent()
    {
        // Older DLLs don't emit "method" — must default to "bytecode", not "none",
        // so existing bytecode results keep rendering.
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true,
            ["query_addr"] = "0x100",
            ["script_bytes"] = 256,
            ["props"] = new JsonArray
            {
                new JsonObject
                {
                    ["prop_addr"] = "0x200",
                    ["name"] = "Gold",
                    ["type"] = "IntProperty",
                    ["occurrences"] = 1,
                    ["write_count"] = 1,
                    ["scope"] = "instance",
                },
            }
        });

        var svc = CreateService();
        var res = await svc.WalkFunctionPropsAsync("0x100", TestContext.Current.CancellationToken);

        Assert.Equal("bytecode", res.Method);
        Assert.Equal(0, res.Unmapped);
        Assert.Single(res.Props);
    }

    // --- UE5.7+ packed FUObjectItem layout surfacing ---

    [Fact]
    public async Task InitAsync_ParsesPackedItemLayout()
    {
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 507 };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["object_count"] = 1024,
                    ["item_packed"] = true,
                    ["item_layout_mode"] = "packed57",
                    ["item_obj_offset"] = 0,
                    ["item_size"] = 24,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.True(state.ItemPacked);
        Assert.Equal("packed57", state.ItemLayoutMode);
        Assert.Equal(0, state.ItemObjOffset);
    }

    [Fact]
    public async Task InitAsync_DefaultsItemLayoutToClassicWhenKeysAbsent()
    {
        // Older DLLs omit the item_* keys → must default to classic / not-packed.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 504 };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["object_count"] = 1024,
                };
            return new JsonObject { ["ok"] = true };
        });

        var svc = CreateService();
        var state = await svc.InitAsync(TestContext.Current.CancellationToken);

        Assert.False(state.ItemPacked);
        Assert.Equal("classic", state.ItemLayoutMode);
        Assert.Equal(0, state.ItemObjOffset);
    }

    [Fact]
    public async Task InitAsync_ParsesTheStrideVerdict()
    {
        // [W4-STRIDE-TENTATIVE] DetectItemSize's verdict goes on the wire, not only into log lines.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 505 };
            if (cmd == "get_pointers")
                return new JsonObject
                {
                    ["ok"] = true,
                    ["gobjects"] = "0x7FF600A12340",
                    ["object_count"] = 1024,
                    ["item_detect"] = "tentative",
                    ["item_detect_validated"] = 3,
                    ["item_detect_probes"] = 200,
                };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal("tentative", state.ItemDetect);
        Assert.Equal(3, state.ItemDetectValidated);
        Assert.Equal(200, state.ItemDetectProbes);
        Assert.True(state.ItemStrideUntrusted);
    }

    [Fact]
    public async Task InitAsync_AnOlderDllWithoutTheStrideVerdict_IsNotUntrusted()
    {
        // The control: absent evidence must not become a warning.
        _pipe.SetHandler(req =>
        {
            var cmd = req["cmd"]?.GetValue<string>();
            if (cmd == "init")
                return new JsonObject { ["ok"] = true, ["ue_version"] = 505 };
            if (cmd == "get_pointers")
                return new JsonObject { ["ok"] = true, ["gobjects"] = "0x7FF600A12340", ["object_count"] = 1024 };
            return new JsonObject { ["ok"] = true };
        });

        var state = await CreateService().InitAsync(TestContext.Current.CancellationToken);

        Assert.Equal("", state.ItemDetect);
        Assert.False(state.ItemStrideUntrusted);
    }

    [Fact]
    public async Task GetCePointerInfo_PackedLayout_DegradesToAbsoluteAddress()
    {
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["packed_layout"] = true,
            ["warning"] = "UE5.7+ packed FUObjectItem layout (UNVERIFIED): absolute address only.",
            ["ce_base"] = "0x1F809E08FB0",
            ["ce_offsets"] = new JsonArray { 0x40 },
            ["internal_index"] = 123,
        });

        var svc = CreateService();
        var info = await svc.GetCePointerInfoAsync("0x1F809E08FB0", 0x40, TestContext.Current.CancellationToken);

        Assert.True(info.PackedLayout);
        Assert.False(string.IsNullOrEmpty(info.Warning));
        Assert.Equal("0x1F809E08FB0", info.CeBase);
        Assert.Single(info.CeOffsets);            // degraded: just the field hop
        Assert.Equal(0x40, info.CeOffsets[0]);
    }

    [Fact]
    public async Task GetCePointerInfo_DirectLayout_KeepsFullGObjectsChain()
    {
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["packed_layout"] = false,
            ["ce_base"] = "\"Game.exe\"+1BA1830",                     // the Objects field [CEPTR-OBJECTS-2026-11-19]
            ["ce_offsets"] = new JsonArray { 0x40, 0x108, 0x18 },     // field, item+objOff, chunk in the table
        });

        var svc = CreateService();
        var info = await svc.GetCePointerInfoAsync("0x1F809E08FB0", 0x40, TestContext.Current.CancellationToken);

        Assert.False(info.PackedLayout);
        Assert.Equal("", info.Warning);
        Assert.Equal("\"Game.exe\"+1BA1830", info.CeBase);
        Assert.Equal([0x40, 0x108, 0x18], info.CeOffsets);   // Objects field → chunk → item → field, as sent
    }

    [Fact]
    public async Task SetPackedConsts_ParsesModeAndSamples()
    {
        _pipe.SetHandler(req =>
        {
            Assert.Equal("set_packed_consts", req["cmd"]?.GetValue<string>());
            Assert.True(req["force"]?.GetValue<bool>());
            return new JsonObject
            {
                ["ok"] = true,
                ["item_packed"] = true,
                ["item_layout_mode"] = "packed57",
                ["item_obj_offset"] = 0,
                ["item_size"] = 24,
                ["samples"] = new JsonArray
                {
                    new JsonObject { ["index"] = 0, ["addr"] = "0x1F800000000", ["name"] = "CoreUObject" },
                    new JsonObject { ["index"] = 1, ["addr"] = "0x1F800000100", ["name"] = "Package" },
                },
            };
        });

        var svc = CreateService();
        var res = await svc.SetPackedConstsAsync(alignBits: 3, ptrMaskBits: 0x3FFF, force: true,
            ct: TestContext.Current.CancellationToken);

        Assert.True(res.ItemPacked);
        Assert.Equal("packed57", res.ItemLayoutMode);
        Assert.Equal(24, res.ItemSize);
        Assert.Equal(2, res.Samples.Length);
        Assert.Equal("CoreUObject", res.Samples[0].Name);
        Assert.Equal(1, res.Samples[1].Index);
    }

    // === Per-launch session token ===

    [Fact]
    public async Task GetPointersAsync_ParsesProcessCreationTime_IntoGameSessionId()
    {
        // The DLL emits process_creation_time in the get_pointers snapshot; it
        // must flow into EngineState and fold into GameSessionId = PeHash-CreationTime.
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["gobjects"] = "0x10",
            ["gnames"] = "0x20",
            ["object_count"] = 5,
            ["pe_hash"] = "ABCD1234",
            ["module_base"] = "0x7FF600000000",
            ["process_creation_time"] = "01D9ABCDEF012345",
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.Equal("01D9ABCDEF012345", state.ProcessCreationTime);
        Assert.Equal("ABCD1234-01D9ABCDEF012345", state.GameSessionId);
    }

    [Fact]
    public async Task GetPointersAsync_OlderDll_NoCreationTime_GameSessionIdDegrades()
    {
        // Back-compat: a DLL that predates the key omits process_creation_time →
        // ProcessCreationTime defaults to "" → GameSessionId = "PeHash-".
        _pipe.SetHandler(req => new JsonObject
        {
            ["ok"] = true,
            ["gobjects"] = "0x10",
            ["gnames"] = "0x20",
            ["object_count"] = 5,
            ["pe_hash"] = "ABCD1234",
            ["module_base"] = "0x7FF600000000",
        });

        var svc = CreateService();
        var state = await svc.GetPointersAsync(TestContext.Current.CancellationToken);

        Assert.Equal("", state.ProcessCreationTime);
        Assert.Equal("ABCD1234-", state.GameSessionId);
    }

    // === Property Search: deep descent ===

    [Fact]
    public async Task SearchPropertiesAsync_DefaultDeepFalse_SendsDeepFalse()
    {
        // The shallow direct-field search must stay the default: an unspecified
        // deep arg sends deep=false so older/expensive descent never runs unasked.
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            lastReq = req;
            return new JsonObject
            {
                ["ok"] = true,
                ["total"] = 0,
                ["scanned_classes"] = 0,
                ["scanned_objects"] = 0,
                ["results"] = new JsonArray(),
            };
        });

        var svc = CreateService();
        await svc.SearchPropertiesAsync("GP", ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.Equal("search_properties", lastReq!["cmd"]?.GetValue<string>());
        Assert.False(lastReq["deep"]?.GetValue<bool>());
    }

    [Fact]
    public async Task SearchPropertiesAsync_DeepTrue_SendsDeepAndParsesIsNested()
    {
        // deep=true must reach the wire, and a nested result row's is_nested
        // flag must round-trip onto the model (gates Copy Offset / Freeze).
        JsonObject? lastReq = null;
        _pipe.SetHandler(req =>
        {
            lastReq = req;
            return new JsonObject
            {
                ["ok"] = true,
                ["total"] = 2,
                ["scanned_classes"] = 1,
                ["scanned_objects"] = 100,
                ["results"] = new JsonArray
                {
                    // shallow row — no is_nested field (older-DLL / direct-field shape)
                    new JsonObject
                    {
                        ["class_name"] = "BP_LifeSaveData_C",
                        ["prop_name"] = "GP",
                        ["prop_type"] = "IntProperty",
                        ["prop_offset"] = 0x40,
                        ["field_addr"] = "0x1000",
                    },
                    // deep row — synthetic dotted path + is_nested = true
                    new JsonObject
                    {
                        ["class_name"] = "BP_LifeSaveData_C",
                        ["prop_name"] = "SaveSlotList[].MsTuneData.GP",
                        ["prop_type"] = "IntProperty",
                        ["prop_offset"] = 0x18,
                        ["field_addr"] = "0x2000",
                        ["is_nested"] = true,
                    },
                },
            };
        });

        var svc = CreateService();
        var res = await svc.SearchPropertiesAsync(
            "GP", deep: true, ct: TestContext.Current.CancellationToken);

        Assert.NotNull(lastReq);
        Assert.True(lastReq!["deep"]?.GetValue<bool>());

        Assert.Equal(2, res.Results.Count);
        // shallow row: is_nested absent → false → scalar actions stay visible
        Assert.False(res.Results[0].IsNested);
        Assert.True(res.Results[0].ShowScalarActions);
        // deep row: is_nested true → nested, scalar actions hidden, path tooltip shown
        Assert.True(res.Results[1].IsNested);
        Assert.False(res.Results[1].ShowScalarActions);
        Assert.Equal("SaveSlotList[].MsTuneData.GP", res.Results[1].PropName);
        Assert.NotNull(res.Results[1].PropNameTooltip);
    }

    // [BOOL-NATIVE-SEARCH] -- both search parsers must carry the DLL's bool_native. Without it a
    // mask-less bool is native OR unresolved, and every freeze path downstream read it as native.
    [Fact]
    public async Task BothPropertySearches_ParseHowManyValuesAFixedArrayHas()   // [FIXED-ARRAY-REST-2026-12-23]
    {
        _pipe.SetHandler(_ => JsonNode.Parse("""
            {"ok":true,"total":2,"results":[
              {"class_name":"Gun","prop_name":"Ammo[1]","prop_type":"IntProperty","prop_offset":52,"prop_size":4,"array_dim":3},
              {"class_name":"Gun","prop_name":"Clip","prop_type":"IntProperty","prop_offset":64,"prop_size":4}]}
            """)!.AsObject());
        var res = await CreateService().SearchPropertiesAsync("m", ct: TestContext.Current.CancellationToken);
        Assert.Equal(new[] { 3, 1 }, res.Results.Select(m => m.ArrayDim));

        var batch = DumpService.ParseSearchPropertiesBatchForTest("""
            {"per_query":[{"query":"m","match_count":2,"results":[
              {"class_name":"Gun","prop_name":"Ammo","prop_type":"IntProperty","prop_offset":48,"prop_size":4,"array_dim":3},
              {"class_name":"Gun","prop_name":"Clip","prop_type":"IntProperty","prop_offset":64,"prop_size":4}]}],
             "query_count":1,"total":2,"scanned_classes":1,"scanned_objects":1}
            """);
        Assert.Equal(new[] { 3, 1 }, batch.PerQuery[0].Results.Select(m => m.ArrayDim));
    }

    [Fact]
    public async Task SearchPropertiesAsync_ParsesBoolNative()
    {
        _pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["total"] = 3, ["scanned_classes"] = 1, ["scanned_objects"] = 10,
            ["results"] = new JsonArray
            {
                new JsonObject { ["class_name"] = "Actor", ["prop_name"] = "bCanBeDamaged",
                                 ["prop_type"] = "BoolProperty", ["prop_offset"] = 0x5A, ["prop_size"] = 1,
                                 ["bool_native"] = true },
                new JsonObject { ["class_name"] = "Actor", ["prop_name"] = "bHidden",
                                 ["prop_type"] = "BoolProperty", ["prop_offset"] = 0x58, ["prop_size"] = 1,
                                 ["bool_mask"] = 4 },
                // Neither key: an unresolved layout (or a DLL older than the key).
                new JsonObject { ["class_name"] = "Actor", ["prop_name"] = "bUnknown",
                                 ["prop_type"] = "BoolProperty", ["prop_offset"] = 0x59, ["prop_size"] = 1 },
            },
        });

        var res = await CreateService().SearchPropertiesAsync("b", ct: TestContext.Current.CancellationToken);

        Assert.True(res.Results[0].BoolNative);
        Assert.False(res.Results[1].BoolNative);
        Assert.Equal(4, res.Results[1].BoolFieldMask);
        Assert.False(res.Results[2].BoolNative);
        Assert.Equal(0, res.Results[2].BoolFieldMask);
    }

    [Fact]
    public void ParseSearchPropertiesBatch_ParsesBoolNative()
    {
        var json = """
        {"per_query":[{"query":"b","match_count":2,"results":[
            {"class_name":"Actor","prop_name":"bCanBeDamaged","prop_type":"BoolProperty",
             "prop_offset":90,"prop_size":1,"bool_native":true},
            {"class_name":"Actor","prop_name":"bUnknown","prop_type":"BoolProperty",
             "prop_offset":89,"prop_size":1}]}],
         "query_count":1,"total":2,"scanned_classes":1,"scanned_objects":1}
        """;

        var r = DumpService.ParseSearchPropertiesBatchForTest(json);

        Assert.True(r.PerQuery[0].Results[0].BoolNative);
        Assert.False(r.PerQuery[0].Results[1].BoolNative);
    }

    // "Auto detect Engine/System noise" PRE-filter: the opt-in toggle must reach the
    // wire as auto_skip_noise=true ONLY when enabled (off keeps the request byte-
    // identical, matching the other opt-in scan toggles).
    [Fact]
    public async Task BeginValueScanAsync_AutoSkipNoise_AttachedOnlyWhenOn()
    {
        JsonObject? captured = null;
        _pipe.SetHandler(req => { captured = req; return new JsonObject { ["ok"] = true }; });
        var svc = CreateService();

        await svc.BeginValueScanAsync(ValueScanDataType.Int32, ValueScanType.Exact, "100",
            ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.False(captured!.ContainsKey("auto_skip_noise"));   // default off → omitted

        await svc.BeginValueScanAsync(ValueScanDataType.Int32, ValueScanType.Exact, "100",
            autoSkipNoise: true, ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.True(captured!["auto_skip_noise"]?.GetValue<bool>());
    }

    [Fact]
    public async Task BeginGroupScanAsync_PerSlotCap_AttachedOnlyWhenMovedOffTheDefault()
    {
        // The cap decides what a later Changed/Decreased refine can re-read, so it is a
        // real setting rather than a tuning knob -- but the common case must stay
        // wire-identical, or every existing capture would show a spurious new field.
        JsonObject? captured = null;
        _pipe.SetHandler(req => { captured = req; return new JsonObject { ["ok"] = true }; });
        var svc = CreateService();
        var slots = new List<GroupSlotInput>
        {
            new() { DataType = ValueScanDataType.NumericNoByte, ScanType = ValueScanType.Exact, Value = "100" },
            new() { DataType = ValueScanDataType.NumericNoByte, ScanType = ValueScanType.Exact, Value = "50" },
        };

        await svc.BeginGroupScanAsync(slots, ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.False(captured!.ContainsKey("per_slot_cap"));   // default → omitted

        await svc.BeginGroupScanAsync(slots, perSlotCap: 512, ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.Equal(512, captured!["per_slot_cap"]?.GetValue<int>());
    }

    [Fact]
    public async Task BeginGroupScanAsync_AutoSkipNoise_AttachedOnlyWhenOn()
    {
        JsonObject? captured = null;
        _pipe.SetHandler(req => { captured = req; return new JsonObject { ["ok"] = true }; });
        var svc = CreateService();
        var slots = new List<GroupSlotInput>
        {
            new() { DataType = ValueScanDataType.NumericNoByte, ScanType = ValueScanType.Exact, Value = "100" },
            new() { DataType = ValueScanDataType.NumericNoByte, ScanType = ValueScanType.Exact, Value = "50" },
        };

        await svc.BeginGroupScanAsync(slots, ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.False(captured!.ContainsKey("auto_skip_noise"));   // default off → omitted

        await svc.BeginGroupScanAsync(slots, autoSkipNoise: true, ct: TestContext.Current.CancellationToken);
        Assert.NotNull(captured);
        Assert.True(captured!["auto_skip_noise"]?.GetValue<bool>());
    }

    // --- search_properties_batch truncation -----------------------------------
    //
    // The DLL emits per-query `truncated` and batch `aborted`. The single-query parser
    // reads them, and this batch twin in the same file must too -- otherwise the two
    // discovery panels present a capped page as the pool.

    [Fact]
    public void ParseSearchPropertiesBatch_CarriesPerQueryTruncation()
    {
        var json = """
        {"per_query":[
           {"query":"Max","match_count":200,"truncated":true,"results":[]},
           {"query":"Zzz","match_count":3,"truncated":false,"results":[]}],
         "query_count":2,"total":203,"scanned_classes":10,"scanned_objects":99,
         "aborted":false}
        """;

        var r = DumpService.ParseSearchPropertiesBatchForTest(json);

        Assert.True(r.PerQuery[0].Truncated);
        Assert.False(r.PerQuery[1].Truncated);
        Assert.Equal(new[] { "Max" }, r.TruncatedQueries);
        Assert.False(r.Aborted);
    }

    [Fact]
    public void ParseSearchPropertiesBatch_CarriesAborted()
    {
        var json = """
        {"per_query":[{"query":"Max","match_count":1,"results":[]}],
         "query_count":1,"total":1,"scanned_classes":1,"scanned_objects":1,
         "aborted":true}
        """;

        var r = DumpService.ParseSearchPropertiesBatchForTest(json);

        Assert.True(r.Aborted);
    }

    [Fact]
    public void ParseSearchPropertiesBatch_OlderDllWithoutTheFlags_StaysSilent()
    {
        // Backward-safe: a DLL that predates the keys omits both, and stays silent
        // (no cap warning) -- not a spurious warning on every scan.
        var json = """
        {"per_query":[{"query":"Max","match_count":5,"results":[]}],
         "query_count":1,"total":5,"scanned_classes":1,"scanned_objects":1}
        """;

        var r = DumpService.ParseSearchPropertiesBatchForTest(json);

        Assert.False(r.Aborted);
        Assert.False(r.PerQuery[0].Truncated);
        Assert.Empty(r.TruncatedQueries);
    }

    // ------------------------------------------------------------------
    // list_classes truncation
    //
    // The class list is a PAGE, not the pool: the DLL stops walking GObjects the
    // moment it has `limit` rows. Callers resolve class NAMES out of it, so a class
    // past the cap has to be distinguishable from one that does not exist.
    // ------------------------------------------------------------------

    private static JsonObject ClassListResponse(int rows, bool? truncated)
    {
        var arr = new JsonArray();
        for (int i = 0; i < rows; i++)
            arr.Add(new JsonObject
            {
                ["class_name"] = $"Class{i}",
                ["class_addr"] = $"0x{i:X}",
            });

        var res = new JsonObject
        {
            ["ok"] = true,
            ["total"] = rows,
            ["scanned_objects"] = 900_000,
            ["total_classes"] = rows,
            ["classes"] = arr,
        };
        if (truncated.HasValue) res["truncated"] = truncated.Value;
        return res;
    }

    [Fact]
    public async Task ListClassesAsync_CarriesTruncatedFlagAndLimit()
    {
        _pipe.SetHandler(_ => ClassListResponse(rows: 3, truncated: true));

        var svc = CreateService();
        var r = await svc.ListClassesAsync(gameOnly: false, limit: 3,
                                           ct: TestContext.Current.CancellationToken);

        Assert.True(r.Truncated);
        Assert.Equal(3, r.RequestedLimit);
    }

    [Fact]
    public async Task ListClassesAsync_FullWalkIsNotTruncated()
    {
        // The DLL walked to the end and says so — a short page must NOT be flagged,
        // or every lookup miss would claim the class "may still exist".
        _pipe.SetHandler(_ => ClassListResponse(rows: 2, truncated: false));

        var svc = CreateService();
        var r = await svc.ListClassesAsync(gameOnly: false, limit: 5000,
                                           ct: TestContext.Current.CancellationToken);

        Assert.False(r.Truncated);
    }

    [Fact]
    public async Task ListClassesAsync_OlderDllWithoutTheFlag_InfersFromAFullPage()
    {
        // A DLL that predates the key omits it. A FULL page is still evidence the walk
        // stopped, so the caveat must survive the older DLL rather than silently
        // degrading to "not found".
        _pipe.SetHandler(_ => ClassListResponse(rows: 4, truncated: null));

        var svc = CreateService();
        var full = await svc.ListClassesAsync(gameOnly: false, limit: 4,
                                              ct: TestContext.Current.CancellationToken);
        Assert.True(full.Truncated);

        // …and a SHORT page from the same older DLL must stay silent (asserts an
        // absence: no spurious cap warning on a game with few classes).
        var partial = await svc.ListClassesAsync(gameOnly: false, limit: 5000,
                                                 ct: TestContext.Current.CancellationToken);
        Assert.False(partial.Truncated);
    }

    [Fact]
    public async Task ListClassesAsync_HonestTotalExceedsThePage()
    {
        // [CLASSTOTAL-2026-08-18]: the DLL counts EVERY class to the end of GObjects
        // even after row collection stops at the cap, so total_classes can exceed the
        // returned row count. The UI must carry that number through unchanged — never
        // re-cap it to the page size — so the Classes tab can say "5,000 of 6,609".
        _pipe.SetHandler(_ =>
        {
            var arr = new JsonArray();
            for (int i = 0; i < 5000; i++)
                arr.Add(new JsonObject { ["class_name"] = $"Class{i}", ["class_addr"] = $"0x{i:X}" });
            return new JsonObject
            {
                ["ok"] = true,
                ["total"] = 5000,
                ["scanned_objects"] = 355_679,
                ["total_classes"] = 6609,   // honest pool total, > the 5,000 rows shown
                ["truncated"] = true,
                ["classes"] = arr,
            };
        });

        var svc = CreateService();
        var r = await svc.ListClassesAsync(gameOnly: false, limit: 5000,
                                           ct: TestContext.Current.CancellationToken);

        Assert.True(r.Truncated);
        Assert.Equal(5000, r.Total);          // rows shown
        Assert.Equal(6609, r.TotalClasses);   // real total, NOT re-capped to 5000
        Assert.True(r.TotalClasses > r.Total); // the two numbers differ meaningfully
    }

    [Fact]
    public void FindClassAddr_HitReturnsAddress()
    {
        var list = new ClassListResult
        {
            Truncated = true,
            RequestedLimit = 5000,
            Classes = { new GameClassEntry { ClassName = "BP_Player_C", ClassAddr = "0x1234" } },
        };

        var hit = list.FindClassAddr("BP_Player_C");

        Assert.True(hit.Found);
        Assert.Equal("0x1234", hit.Addr);
    }

    [Fact]
    public void FindClassAddr_MissOnACappedListSaysTheClassMayStillExist()
    {
        var list = new ClassListResult
        {
            Truncated = true,
            RequestedLimit = 5000,
            Classes = { new GameClassEntry { ClassName = "Other", ClassAddr = "0x1" } },
        };

        var miss = list.FindClassAddr("BP_Player_C");

        Assert.False(miss.Found);
        Assert.Contains("CAPPED", miss.MissReason);
        Assert.Contains("5,000", miss.MissReason);
        Assert.Contains("may still exist", miss.MissReason);
    }

    [Fact]
    public void FindClassAddr_MissOnACompleteListSaysNotFound()
    {
        // The other direction: a full walk that genuinely lacks the class must NOT
        // hedge, or the caveat becomes noise on every real miss.
        var list = new ClassListResult
        {
            Truncated = false,
            RequestedLimit = 5000,
            Classes = { new GameClassEntry { ClassName = "Other", ClassAddr = "0x1" } },
        };

        var miss = list.FindClassAddr("BP_Player_C");

        Assert.False(miss.Found);
        Assert.Equal("not found", miss.MissReason);
    }

    [Fact]
    public void FindClassAddr_RowWithNoAddressIsNotAHit()
    {
        // list_classes can emit a name with an empty class_addr; treating that as a hit
        // hands "" to walk_functions, which fails later and further from the cause.
        var list = new ClassListResult
        {
            RequestedLimit = 5000,
            Classes = { new GameClassEntry { ClassName = "BP_Player_C", ClassAddr = "" } },
        };

        Assert.False(list.FindClassAddr("BP_Player_C").Found);
    }
}
