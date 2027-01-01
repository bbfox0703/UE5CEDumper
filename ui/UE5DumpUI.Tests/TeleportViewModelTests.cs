using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// VM-level tests for the Teleport panel: connection gating, error-code →
/// message mapping (incl. the -7 force flow), marker-list refresh on connect,
/// and hotkey-scheme selection. All over a fake IDumpService.
/// </summary>
public class TeleportViewModelTests
{
    private sealed class FakeDumpService : StubDumpService
    {
        public TeleportPose NextPose { get; set; } = new() { Code = 0 };
        public TeleportResult NextResult { get; set; } = new() { Code = 0, Tier = 1 };
        public List<TeleportMarker> NextMarkers { get; set; } = new();
        public TeleportPov NextPov { get; set; } = new() { Code = 0 };
        public int GetPovCalls { get; private set; }

        // ── get_holds ([MCP-WRITE-GRANTS-2026-11-14]) ──
        public HoldsReport? NextHolds { get; set; }
        public int GetHoldsCalls { get; private set; }
        public bool HoldsFail { get; set; }
        /// <summary>When set, get_holds waits for it: a reply that lands later (after a disconnect, say).</summary>
        public TaskCompletionSource<HoldsReport>? HoldsGate { get; set; }
        public override Task<HoldsReport> GetHoldsAsync(CancellationToken ct = default)
        {
            GetHoldsCalls++;
            if (HoldsFail) return Task.FromException<HoldsReport>(new InvalidOperationException("DLL error: test"));
            if (HoldsGate is { } gate) return gate.Task;
            return NextHolds is { } r ? Task.FromResult(r) : throw new NotImplementedException();
        }

        public ProtectState NextProtectState { get; set; } = new();
        public int GetProtectStateCalls { get; private set; }
        public bool ProtectStateFails { get; set; }
        public override Task<ProtectState> GetProtectStateAsync(CancellationToken ct = default)
        {
            GetProtectStateCalls++;
            if (ProtectStateFails) return Task.FromException<ProtectState>(new InvalidOperationException("DLL error: test"));
            return Task.FromResult(NextProtectState);
        }

        public int GetPoseCalls { get; private set; }
        public int SaveCalls { get; private set; }
        public int RecallCalls { get; private set; }
        public bool LastForce { get; private set; }
        public int ClearCalls { get; private set; }
        public int CursorCalls { get; private set; }
        public int GetMarkersCalls { get; private set; }
        public int RecallLastCalls { get; private set; }
        public (double X, double Y, double Z, double? P)? LastExplicit { get; private set; }

        public int NextDebugCameraState { get; set; } = -1;
        public int SetDebugCameraCalls { get; private set; }
        public int GetDebugCameraCalls { get; private set; }
        public bool? LastSetDebugCameraEnable { get; private set; }

        public override Task<int> SetDebugCameraAsync(bool enable, CancellationToken ct = default)
        { SetDebugCameraCalls++; LastSetDebugCameraEnable = enable; return Task.FromResult(NextDebugCameraState); }

        public bool? NextDebugCameraOnTemplate { get; set; }   // [INVOKE-NONSTATIC-ON-CDO] null = an older DLL

        public override async Task<DebugCameraSetResult> SetDebugCameraDetailedAsync(bool enable, CancellationToken ct = default)
            => new(await SetDebugCameraAsync(enable, ct), NextDebugCameraOnTemplate);

        public override Task<int> GetDebugCameraStateAsync(CancellationToken ct = default)
        { GetDebugCameraCalls++; return Task.FromResult(NextDebugCameraState); }

        // Opt-in: null keeps the base stub's NotImplementedException, which the connect tests rely on.
        public int? NextForegroundLock { get; set; }
        public int GetForegroundLockCalls { get; private set; }
        public override Task<int> GetForegroundLockAsync(CancellationToken ct = default)
        {
            GetForegroundLockCalls++;
            return NextForegroundLock is { } state ? Task.FromResult(state) : throw new NotImplementedException();
        }

        public int NextGodModeState { get; set; } = -1;
        public int SetGodModeCalls { get; private set; }
        public int GetGodModeCalls { get; private set; }
        public bool? LastSetGodModeEnable { get; private set; }

        public override Task<int> SetGodModeAsync(bool enable, CancellationToken ct = default)
        { SetGodModeCalls++; LastSetGodModeEnable = enable; return Task.FromResult(NextGodModeState); }

        public override Task<int> GetGodModeAsync(CancellationToken ct = default)
        { GetGodModeCalls++; return Task.FromResult(NextGodModeState); }

        // ── Player stealth meter (Solide) ──
        public IReadOnlyList<StealthCandidate> NextStealthCandidates { get; set; } = new List<StealthCandidate>();
        public ForceFieldResult NextForce { get; set; } = new() { Held = 1, Resolved = true };
        public int FindStealthCalls { get; private set; }
        public int ForceFieldCalls { get; private set; }
        public int ResetFieldCalls { get; private set; }
        public string? LastForceClass { get; private set; }
        public string? LastForceField { get; private set; }
        public string? LastForceKind { get; private set; }
        public double LastForceValue { get; private set; }

        public override Task<IReadOnlyList<StealthCandidate>> FindStealthMeterAsync(int max = 8, CancellationToken ct = default)
        { FindStealthCalls++; return Task.FromResult(NextStealthCandidates); }

        /// <summary>[SOLIDE-RELATED-STOPS] Why the search stopped short; null says it finished.</summary>
        public RelatedObjectsStops? NextStealthStops { get; set; }
        public override async Task<StealthMeterResult> FindStealthMeterDetailedAsync(int max = 8, CancellationToken ct = default)
            => new StealthMeterResult { Candidates = await FindStealthMeterAsync(max, ct), Stops = NextStealthStops };

        // [A4-STEALTH-PRIME] Opt-in: null keeps the base stub's NotImplementedException, which every older test relied on.
        public IReadOnlyList<ForcedFieldInfo>? NextForcedFields { get; set; }
        public int GetForcedFieldsCalls { get; private set; }
        public override Task<IReadOnlyList<ForcedFieldInfo>> GetForcedFieldsAsync(CancellationToken ct = default)
        {
            GetForcedFieldsCalls++;
            return NextForcedFields is { } f ? Task.FromResult(f) : throw new NotImplementedException();
        }

        public override Task<ForceFieldResult> ForceFieldAsync(string className, string fieldName, string kind, double value = 0, bool on = false, CancellationToken ct = default)
        { ForceFieldCalls++; LastForceClass = className; LastForceField = fieldName; LastForceKind = kind; LastForceValue = value; return Task.FromResult(NextForce); }

        public override Task<int> ResetFieldAsync(string className, string fieldName, CancellationToken ct = default)
        { ResetFieldCalls++; LastForceClass = className; LastForceField = fieldName; return Task.FromResult(0); }

        // ── Movement tuning (Laufen) ──
        public MovementParams NextMovementParams { get; set; } = new();
        public MovementSetResult NextMovementSet { get; set; } = new() { State = 1 };
        public int SetMovementCalls { get; private set; }
        public int ResetMovementCalls { get; private set; }
        public string? LastMovementKnob { get; private set; }
        public double LastMovementMultiplier { get; private set; }

        public int GetMovementParamsCalls { get; private set; }
        public override Task<MovementParams> GetMovementParamsAsync(CancellationToken ct = default)
        { GetMovementParamsCalls++; return Task.FromResult(NextMovementParams); }

        public override Task<MovementSetResult> SetMovementMultiplierAsync(string knob, double multiplier, CancellationToken ct = default)
        { SetMovementCalls++; LastMovementKnob = knob; LastMovementMultiplier = multiplier; return Task.FromResult(NextMovementSet); }

        public override Task<MovementSetResult> ResetMovementAsync(string knob, CancellationToken ct = default)
        { ResetMovementCalls++; LastMovementKnob = knob; return Task.FromResult(new MovementSetResult { State = 0 }); }

        // ── Time dilation (Hemmung) ──
        public TimeState NextTimeState { get; set; } = new();
        public TimeDilationSetResult NextTimeSet { get; set; } = new() { State = 1 };
        public int SetTimeCalls { get; private set; }
        public int ResetTimeCalls { get; private set; }
        public string? LastTimeTarget { get; private set; }
        public double LastTimeValue { get; private set; }

        public int GetTimeStateCalls { get; private set; }
        public override Task<TimeState> GetTimeStateAsync(CancellationToken ct = default)
        { GetTimeStateCalls++; return Task.FromResult(NextTimeState); }

        public override Task<TimeDilationSetResult> SetTimeDilationAsync(string target, double value, CancellationToken ct = default)
        { SetTimeCalls++; LastTimeTarget = target; LastTimeValue = value; return Task.FromResult(NextTimeSet); }

        public override Task<TimeDilationSetResult> ResetTimeDilationAsync(string target, CancellationToken ct = default)
        { ResetTimeCalls++; LastTimeTarget = target; return Task.FromResult(new TimeDilationSetResult { State = 0 }); }

        public MovementVectorResult NextGravDir { get; set; } = new() { State = 1 };
        public int SetGravDirCalls { get; private set; }
        public int ResetGravDirCalls { get; private set; }
        public double LastGravDirX { get; private set; }
        public double LastGravDirY { get; private set; }
        public double LastGravDirZ { get; private set; }

        public override Task<MovementVectorResult> SetGravityDirectionAsync(double x, double y, double z, CancellationToken ct = default)
        { SetGravDirCalls++; LastGravDirX = x; LastGravDirY = y; LastGravDirZ = z; return Task.FromResult(NextGravDir); }

        public override Task<MovementVectorResult> ResetGravityDirectionAsync(CancellationToken ct = default)
        { ResetGravDirCalls++; return Task.FromResult(new MovementVectorResult { State = 0 }); }

        // ── Fly (Dunste) ──
        public FlyStatus NextFlyStatus { get; set; } = new() { HasCmc = true };
        public int FlySetCalls { get; private set; }
        public int FlyGetStateCalls { get; private set; }
        public bool? LastFlyEnable { get; private set; }
        public double? LastFlySpeed { get; private set; }
        public int? LastFlyPreset { get; private set; }
        public bool? LastFlyNoclip { get; private set; }

        public override Task<FlyStatus> FlySetAsync(bool? enable, double? speed, int? preset, bool? noclip, CancellationToken ct = default)
        { FlySetCalls++; LastFlyEnable = enable; LastFlySpeed = speed; LastFlyPreset = preset; LastFlyNoclip = noclip; return Task.FromResult(NextFlyStatus); }

        /// <summary>What fly_get_state answers; null answers <see cref="NextFlyStatus"/>, as fly_set does.</summary>
        public FlyStatus? NextFlyGetStatus { get; set; }

        public override Task<FlyStatus> FlyGetStateAsync(CancellationToken ct = default)
        { FlyGetStateCalls++; return Task.FromResult(NextFlyGetStatus ?? NextFlyStatus); }

        // ── See-through (Schlacht) ──
        public SeeThroughStatus NextSeeThroughStatus { get; set; } = new() { Active = false };
        public int SeeThroughSetCalls { get; private set; }
        public int SeeThroughGetStateCalls { get; private set; }
        public bool? LastSeeThroughEnable { get; private set; }
        public int? LastSeeThroughCount { get; private set; }

        public override Task<SeeThroughStatus> SeeThroughSetAsync(bool? enable, int? count, CancellationToken ct = default)
        { SeeThroughSetCalls++; LastSeeThroughEnable = enable; LastSeeThroughCount = count; return Task.FromResult(NextSeeThroughStatus); }

        public bool SeeThroughGetStateFails { get; set; }
        public override Task<SeeThroughStatus> SeeThroughGetStateAsync(CancellationToken ct = default)
        {
            SeeThroughGetStateCalls++;
            if (SeeThroughGetStateFails)
                return Task.FromException<SeeThroughStatus>(new InvalidOperationException("DLL error: test"));
            return Task.FromResult(NextSeeThroughStatus);
        }

        public override Task<TeleportPose> TeleportGetPoseAsync(CancellationToken ct = default)
        { GetPoseCalls++; return Task.FromResult(NextPose); }

        public override Task<TeleportPose> TeleportSaveMarkerAsync(int slot, CancellationToken ct = default)
        { SaveCalls++; return Task.FromResult(NextPose); }

        public override Task<TeleportResult> TeleportRecallMarkerAsync(int slot, bool force, CancellationToken ct = default)
        { RecallCalls++; LastForce = force; return Moved(); }

        /// <summary>Where the player stands once a move succeeds; null leaves <see cref="NextPose"/> as it is.</summary>
        public TeleportPose? PoseAfterMove { get; set; }
        private Task<TeleportResult> Moved()
        {
            if (NextResult.Code == TeleportCodes.Ok && PoseAfterMove is { } p) NextPose = p;
            return Task.FromResult(NextResult);
        }

        public override Task<TeleportResult> TeleportRecallExplicitAsync(double x, double y, double z,
            double? pitch = null, double? yaw = null, double? roll = null, CancellationToken ct = default)
        { LastExplicit = (x, y, z, pitch); return Moved(); }

        public override Task<TeleportResult> TeleportToCursorAsync(double zOffset, int channel, bool fallbackCenter, CancellationToken ct = default)
        { CursorCalls++; return Moved(); }

        public override Task<List<TeleportMarker>> TeleportGetMarkersAsync(CancellationToken ct = default)
        { GetMarkersCalls++; return Task.FromResult(NextMarkers); }

        public override Task<int> TeleportClearMarkerAsync(int slot, CancellationToken ct = default)
        { ClearCalls++; return Task.FromResult(0); }

        public override Task<TeleportResult> TeleportRecallLastAsync(CancellationToken ct = default)
        { RecallLastCalls++; return Moved(); }

        public override Task<TeleportPov> TeleportGetPovAsync(CancellationToken ct = default)
        { GetPovCalls++; return Task.FromResult(NextPov); }

        public int RelativeCalls { get; private set; }
        public (double Distance, bool Horizontal)? LastRelative { get; private set; }
        public override Task<TeleportPose> TeleportRelativeAsync(double distance, bool horizontal, CancellationToken ct = default)
        { RelativeCalls++; LastRelative = (distance, horizontal); return Task.FromResult(NextPose); }

        public int NextCursorState { get; set; } = -1;
        public int SetCursorCalls { get; private set; }
        public int GetCursorCalls { get; private set; }
        public bool? LastSetCursorShow { get; private set; }
        public override Task<int> SetMouseCursorAsync(bool show, CancellationToken ct = default)
        { SetCursorCalls++; LastSetCursorShow = show; return Task.FromResult(NextCursorState); }
        public override Task<int> GetMouseCursorAsync(CancellationToken ct = default)
        { GetCursorCalls++; return Task.FromResult(NextCursorState); }
    }

    private sealed class NoopLogger : ILoggingService
    {
        public void Info(string message) { }
        public void Warn(string message) { }
        public void Error(string message) { }
        public void Error(string message, Exception ex) { }
        public void Debug(string message) { }
        public void Info(string category, string message) { }
        public void Warn(string category, string message) { }
        public void Error(string category, string message) { }
        public void Error(string category, string message, Exception ex) { }
        public void Debug(string category, string message) { }
        public void StartProcessMirror(string processName) { }
        public void StopProcessMirror() { }
    }

    private sealed class FakePlatform : IPlatformService
    {
        // Unique per-instance AppData root so the marker-hotkey store file from
        // one test never bleeds into another test's VM load (tests run parallel).
        private readonly string _dir = Path.Combine(Path.GetTempPath(),
            "ue5cd-vmtest-" + Guid.NewGuid().ToString("N"));
        public string? LastClipboard { get; private set; }
        /// <summary>Answer every copy with "did nothing" (a clipboard another application holds), the copy still recorded.</summary>
        public bool RefuseClipboard { get; set; }
        /// <summary>The processes that run, by pid: every other pid reads as exited, as DescribeProcess answers it.
        /// </summary>
        public Dictionary<int, string> Running { get; } = new();
        /// <summary>Each DescribeProcess call's pid, and the synchronization context it ran under.</summary>
        public System.Collections.Concurrent.ConcurrentQueue<(int Pid, SynchronizationContext? Context)> Described
        { get; } = new();
        public (string ImageName, string? WindowTitle) DescribeProcess(int pid)
        {
            Described.Enqueue((pid, SynchronizationContext.Current));
            return Running.TryGetValue(pid, out var image) ? (image, null) : ("", null);
        }
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => _dir;
        public string GetLogDirectoryPath() => _dir;
        public Task<bool> CopyToClipboardAsync(string text) { LastClipboard = text; return Task.FromResult(!RefuseClipboard); }
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "TEST";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName, string filterExtension)
            => Task.FromResult<string?>(null);
    }

    private sealed class FakeHotkeyService : IGlobalHotkeyService
    {
        public List<(uint Mods, uint Vk, string Label)> Registered { get; } = new();
        public IGlobalHotkeyRegistration? RegisterCursorHotkey(Action onPressed)
            => new FakeReg("Ctrl+F8");
        public IGlobalHotkeyRegistration? RegisterSpecific(uint modifiers, uint vk, string label, Action onPressed)
        {
            Registered.Add((modifiers, vk, label));
            return new FakeReg(label);
        }
        private sealed class FakeReg : IGlobalHotkeyRegistration
        {
            public FakeReg(string label) => Label = label;
            public string Label { get; }
            public void Dispose() { }
        }
    }

    /// <summary>RegisterSpecific as Win32 RegisterHotKey answers it: a combo is refused while a registration holds it,
    /// ours included, or while another app does (<see cref="Taken"/>), and is free again once its registration is
    /// disposed. <see cref="Live"/> is what is registered now, in registration order. The cursor hotkey claims the
    /// ladder's first rung, Ctrl+F8, the same way.</summary>
    private sealed class OsHotkeyService : IGlobalHotkeyService
    {
        public HashSet<(uint Mods, uint Vk)> Taken { get; } = new();
        public List<(uint Mods, uint Vk)> Live { get; } = new();
        public IGlobalHotkeyRegistration? RegisterCursorHotkey(Action onPressed)
            => RegisterSpecific(HotkeyModifiers.Control, 0x77, "Ctrl+F8", onPressed);
        public IGlobalHotkeyRegistration? RegisterSpecific(uint modifiers, uint vk, string label, Action onPressed)
        {
            var combo = (modifiers, vk);
            if (Taken.Contains(combo) || Live.Contains(combo)) return null;
            Live.Add(combo);
            return new Registration(this, combo, label);
        }
        private sealed class Registration(OsHotkeyService owner, (uint, uint) combo, string label)
            : IGlobalHotkeyRegistration
        {
            private bool _disposed;
            public string Label => label;
            public void Dispose()
            {
                if (_disposed) return;
                _disposed = true;
                owner.Live.Remove(combo);
            }
        }
    }

    /// <summary>Every RegisterSpecific fails (combo held by another app) — models
    /// the "saved hotkey is taken at startup" case.</summary>
    private sealed class FailingHotkeyService : IGlobalHotkeyService
    {
        public IGlobalHotkeyRegistration? RegisterCursorHotkey(Action onPressed) => null;
        public IGlobalHotkeyRegistration? RegisterSpecific(uint modifiers, uint vk, string label, Action onPressed) => null;
    }

    /// <summary>Minimal in-test IExperimentalGate — flips <see cref="IsEnabled"/> and
    /// raises Changed, mirroring the shared opt-in the Teleport cards bind to.</summary>
    private sealed class FakeExperimentalGate : IExperimentalGate
    {
        private bool _enabled;
        public FakeExperimentalGate(bool enabled = false) => _enabled = enabled;
        public bool IsEnabled
        {
            get => _enabled;
            set
            {
                if (_enabled == value) return;
                _enabled = value;
                TeardownOwed = !value;   // as the app's gate: an untick owes a teardown, a tick owes none
                Changed?.Invoke(this, EventArgs.Empty);
            }
        }
        public bool TeardownOwed { get; set; }
        public int SnapshotQuotaMb { get; set; } = 1024;
        public bool IsLocked => false;
        public void Lock() { }
        public event EventHandler? Changed;
    }

    // ── Block AI writes ([MCP-WRITE-GRANTS-2026-11-14] §4.10) ───────────────────────────────────────────

    private sealed class FakeBlockGate : IAiWriteBlockGate
    {
        public bool IsBlocked { get; set; }
        public long RevokeStamp { get; set; }
        public bool SaveSucceeds { get; set; } = true;
        public int AsyncReloads { get; private set; }
        public event EventHandler? Changed;

        public bool TrySetBlocked(bool blocked)
        {
            if (!SaveSucceeds) return false;
            IsBlocked = blocked;
            if (blocked) RevokeStamp++;
            Changed?.Invoke(this, EventArgs.Empty);
            return true;
        }

        public Task ReloadAsync()
        {
            AsyncReloads++;
            return Task.CompletedTask;
        }
        public void RaiseChanged() => Changed?.Invoke(this, EventArgs.Empty);
    }

    private static TeleportViewModel CreateBlockVm(FakeBlockGate gate)
        => new(new FakeDumpService(), new NoopLogger(), new FakePlatform(), aiWriteBlock: gate);

    [Fact]
    public void BlockAiWrites_ShowsTheSwitch_AndTicksThroughToIt()
    {
        var gate = new FakeBlockGate { IsBlocked = true };
        var vm = CreateBlockVm(gate);
        Assert.True(vm.HasAiWriteBlock);
        Assert.True(vm.BlockAiWrites);
        vm.BlockAiWrites = false;
        Assert.False(gate.IsBlocked);
        vm.BlockAiWrites = true;
        Assert.True(gate.IsBlocked);
        Assert.Equal(1, gate.RevokeStamp);
    }

    [Fact]
    public void BlockAiWrites_ASaveThatFails_UnticksTheBox_AndSaysSo()
    {
        // A stop control that looks on while nothing reached the servers stops nothing.
        var gate = new FakeBlockGate { SaveSucceeds = false };
        var vm = CreateBlockVm(gate);
        var raised = new List<string?>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName);
        vm.BlockAiWrites = true;
        Assert.False(vm.BlockAiWrites);
        Assert.Contains(nameof(TeleportViewModel.BlockAiWrites), raised);
        Assert.False(string.IsNullOrWhiteSpace(TeleportViewModel.BlockAiSaveFailedText));
        Assert.Equal(TeleportViewModel.BlockAiSaveFailedText, vm.StatusText);
    }

    [Fact]
    public void BlockAiWrites_FollowsAChangeMadeElsewhere()
    {
        var gate = new FakeBlockGate();
        var vm = CreateBlockVm(gate);
        var raised = new List<string?>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName);
        gate.IsBlocked = true;
        gate.RaiseChanged();
        Assert.True(vm.BlockAiWrites);
        Assert.Contains(nameof(TeleportViewModel.BlockAiWrites), raised);
    }

    [Fact]
    public void BlockAiWrites_SaysWhatItDoes_InTheDictionary()
    {
        foreach (var key in new[] { "str.TP.BlockAi", "str.Tip.TP.BlockAi", "str.TP.BlockAiOnNote",
                                    TeleportViewModel.KeyBlockAiSaveFailed })
            Assert.False(string.IsNullOrWhiteSpace(Res.Get(key)), key);
        Assert.Equal(Res.Get(TeleportViewModel.KeyBlockAiSaveFailed), TeleportViewModel.BlockAiSaveFailedText);
    }

    // ── The cards' holder labels ([MCP-WRITE-GRANTS-2026-11-14] §4.10) ──────────────────────────────────

    private const int AiPid = 8048;
    private const int OtherPid = 77;

    private static HoldEntry HeldBy(string hold, string kind = "client", long? pid = AiPid, bool background = true,
        bool you = false, bool active = true, bool pending = false)
        => new()
        {
            Hold = hold, Active = active, Pending = pending,
            Holder = new HoldOwner { Kind = kind, Pid = pid, Background = background, You = you },
        };

    private static HoldsReport Report(params HoldEntry[] holds) => new() { Holds = holds };

    /// <summary>A window connected to a DLL that answers get_holds (unless <paramref name="dllBuild"/> says
    /// otherwise), with no connect prime: only the poll's own reads are counted.</summary>
    private static (TeleportViewModel Vm, FakeDumpService Dump) HoldsVm(int dllBuild = Constants.HoldsMinDllBuild,
        bool experimental = false, IAiWriteBlockGate? gate = null, HoldsReport? first = null,
        FakePlatform? platform = null)
    {
        var dump = new FakeDumpService { NextHolds = first ?? Report() };
        platform ??= new FakePlatform();
        platform.Running[AiPid] = "UE5DumpUI.exe";
        platform.Running[OtherPid] = "Other.exe";
        var vm = new TeleportViewModel(dump, new NoopLogger(), platform,
            experimentalGate: experimental ? new FakeExperimentalGate(true) : null, aiWriteBlock: gate);
        vm.IsConnected = true;
        vm.SetEngineState(new EngineState { DllBuildNumber = dllBuild });
        return (vm, dump);
    }

    [Fact]
    public void TheHoldsPoll_RunsEveryTwoSeconds()
    {
        Assert.Equal(TimeSpan.FromSeconds(2), TeleportViewModel.HoldsPollInterval);
        var (vm, _) = HoldsVm();
        Assert.Equal(TeleportViewModel.HoldsPollInterval, vm.HoldsTimerInterval);   // the timer is built with it
    }

    private static Dictionary<string, int> CardReads(FakeDumpService d) => new()
    {
        ["god"] = d.GetProtectStateCalls, ["camera"] = d.GetDebugCameraCalls, ["movement"] = d.GetMovementParamsCalls,
        ["time"] = d.GetTimeStateCalls, ["foreground"] = d.GetForegroundLockCalls, ["fly"] = d.FlyGetStateCalls,
    };

    // [MCP-WRITE-GRANTS-2026-11-14] Every card, not only God Mode: each card someone else holds is read again by its own
    // read and by no other card's.
    [Theory]
    [InlineData(Constants.HoldGodMode, "god")]
    [InlineData(Constants.HoldDebugCamera, "camera")]
    [InlineData(Constants.HoldMovementPrefix + "walk_speed", "movement")]
    [InlineData(Constants.HoldMovementPrefix + "gravity", "movement")]
    [InlineData(Constants.HoldMovementPrefix + "jump", "movement")]
    [InlineData(Constants.HoldGravityDirection, "movement")]
    [InlineData(Constants.HoldTimePrefix + "global", "time")]
    [InlineData(Constants.HoldTimePrefix + "pawn", "time")]
    [InlineData(Constants.HoldForegroundLock, "foreground")]
    [InlineData(Constants.HoldFly, "fly")]
    public async Task EachCardSomeoneElseHolds_IsReadAgain_ByItsOwnRead(string hold, string read)
    {
        var (vm, dump) = HoldsVm(experimental: true);
        dump.NextForegroundLock = 1;
        await vm.HoldsFirstPoll;
        var before = CardReads(dump);
        dump.NextHolds = Report(HeldBy(hold));
        await vm.PollHoldsOnceAsync();
        var after = CardReads(dump);
        foreach (var (key, count) in after)
            Assert.True(count == before[key] + (key == read ? 1 : 0), $"{hold}: {key} read {count - before[key]} time(s)");
    }

    [Fact]
    public async Task TheTimeReRead_FillsTheReadout_AndLeavesTheSliders()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        vm.WorldTimeDilation = 0.5;   // the user's own slider, not yet applied
        vm.PawnTimeDilation = 0.25;
        dump.NextTimeState = new TimeState
        {
            Global = new TimeDilationKnob { Resolved = true, Active = true, Current = 2, Value = 2 },
            Pawn = new TimeDilationKnob { Resolved = true, Active = true, Current = 3, Value = 3 },
        };
        dump.NextHolds = Report(HeldBy(Constants.HoldTimePrefix + "global"), HeldBy(Constants.HoldTimePrefix + "pawn"));
        await vm.PollHoldsOnceAsync();
        Assert.Contains("2", vm.WorldTimeCurrentText);
        Assert.Contains("3", vm.PawnTimeCurrentText);
        Assert.Equal((0.5, 0.25), (vm.WorldTimeDilation, vm.PawnTimeDilation));
    }

    [Fact]
    public async Task EachCard_NamesWhoElseHoldsIt()
    {
        var (vm, _) = HoldsVm(first: Report(
            HeldBy(Constants.HoldGodMode),
            HeldBy(Constants.HoldForegroundLock, kind: "ce", pid: null, background: false),
            HeldBy(Constants.HoldFly, pid: OtherPid, background: false),
            HeldBy(Constants.HoldMovementPrefix + "walk_speed"),
            HeldBy(Constants.HoldMovementPrefix + "gravity", you: true, background: false),
            HeldBy(Constants.HoldMovementPrefix + "jump", active: false),
            HeldBy(Constants.HoldTimePrefix + "global", kind: "ce", pid: null, background: false),
            HeldBy(Constants.HoldTimePrefix + "pawn", kind: "none", pid: null, background: false),
            HeldBy(Constants.HoldGravityDirection, pid: null),
            HeldBy(Constants.HoldDebugCamera, active: false, pending: true)));
        await vm.HoldsFirstPoll;

        Assert.True(vm.HoldsPollRunning);
        Assert.Equal("Held by an AI session (pid 8048)", vm.GodModeHolderText);
        Assert.Equal("Held by Cheat Engine", vm.ForegroundLockHolderText);
        Assert.Equal("Held by another program (pid 77)", vm.FlyHolderText);
        Assert.Equal("Held by an AI session (pid 8048)", vm.MoveSpeedHolderText);
        Assert.Equal("", vm.GravityHolderText);       // this window's own
        Assert.Equal("", vm.SuperJumpHolderText);     // no longer in force
        Assert.Equal("Held by Cheat Engine", vm.WorldTimeHolderText);
        Assert.Equal("Held by a program that recorded no owner", vm.PawnTimeHolderText);
        Assert.Equal("Held by an AI session", vm.GravDirHolderText);
        Assert.Equal("Held by an AI session (pid 8048)", vm.DebugCameraHolderText);   // an ON on its way
        Assert.Equal("", vm.StealthHolderText);       // no meter detected: no job is this card's
    }

    [Fact]
    public async Task AHolderWhosePidNoLongerRuns_IsSaidToHaveExited()
    {
        var (vm, _) = HoldsVm(first: Report(HeldBy(Constants.HoldGodMode, pid: 99, background: false)));
        await vm.HoldsFirstPoll;
        Assert.Equal("Held by a program that has exited (pid 99)", vm.GodModeHolderText);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] A pid Windows gives to a new process names that process, not the one that
    // exited -- an AI session's MCP server among them.
    [Fact]
    public async Task AnExitedHoldersPid_ThatRunsAgain_IsNamedForWhatRunsNow()
    {
        var platform = new FakePlatform();
        var (vm, dump) = HoldsVm(platform: platform,
            first: Report(HeldBy(Constants.HoldGodMode, pid: 99, background: false)));
        await vm.HoldsFirstPoll;
        Assert.Equal("Held by a program that has exited (pid 99)", vm.GodModeHolderText);

        platform.Running[99] = "UE5DumpUI.exe";
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode, pid: 99));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by an AI session (pid 99)", vm.GodModeHolderText);
    }

    private sealed class MarkerContext : SynchronizationContext
    {
    }

    // [MCP-WRITE-GRANTS-2026-11-14] A lookup lists every process and window, so one lookup per hold would run several on
    // the UI thread every two seconds for the holds of one AI session.
    [Fact]
    public async Task EachHolderPid_IsLookedUpOncePerPoll_OffTheCallersThread()
    {
        var platform = new FakePlatform();
        var (vm, dump) = HoldsVm(platform: platform);
        await vm.HoldsFirstPoll;
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode), HeldBy(Constants.HoldMovementPrefix + "walk_speed"),
            HeldBy(Constants.HoldTimePrefix + "global"), HeldBy(Constants.HoldGravityDirection),
            HeldBy(Constants.HoldFly, pid: OtherPid, background: false));
        platform.Described.Clear();

        var marker = new MarkerContext();
        var outer = SynchronizationContext.Current;
        Task poll;
        SynchronizationContext.SetSynchronizationContext(marker);
        try { poll = vm.PollHoldsOnceAsync(); }
        finally { SynchronizationContext.SetSynchronizationContext(outer); }
        await poll;

        var calls = platform.Described.ToArray();
        Assert.Equal(1, calls.Count(c => c.Pid == AiPid));
        Assert.Equal(1, calls.Count(c => c.Pid == OtherPid));
        Assert.DoesNotContain(calls, c => ReferenceEquals(c.Context, marker));
        Assert.Equal("Held by an AI session (pid 8048)", vm.GodModeHolderText);
    }

    [Fact]
    public async Task TheStealthCard_IsLabelledFromItsOwnMetersJob()
    {
        var (vm, dump) = HoldsVm();
        dump.NextStealthCandidates = new List<StealthCandidate>
        {
            new() { ClassName = "BP_Player_C", FieldName = "Visibility", Score = 9 },
        };
        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        // Matched whole and ordinally: a job on another spelling is another job, which this card's Reset does not end.
        // Listed first, so a looser match would name it (listed second, nothing could tell).
        var otherSpelling = HeldBy(Constants.HoldForceFieldPrefix + "bp_player_c" + Constants.HoldForceFieldSeparator
                                   + "Visibility", kind: "ce", pid: null, background: false);
        var longer = HeldBy(Constants.HoldForceFieldPrefix + "BP_Player_C" + Constants.HoldForceFieldSeparator
                            + "VisibilityScale", pid: OtherPid, background: false);
        dump.NextHolds = Report(otherSpelling, longer,
            HeldBy(Constants.HoldForceFieldPrefix + "BP_Player_C" + Constants.HoldForceFieldSeparator + "Visibility"));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by an AI session (pid 8048)", vm.StealthHolderText);

        dump.NextHolds = Report(otherSpelling, longer);   // only the jobs on other names
        await vm.PollHoldsOnceAsync();
        Assert.Equal("", vm.StealthHolderText);
    }

    private const string StealthJob = Constants.HoldForceFieldPrefix + "BP_Player_C"
                                      + Constants.HoldForceFieldSeparator + "Visibility";

    private static ForcedFieldInfo StealthJobAt(double value)
        => new() { ClassName = "BP_Player_C", FieldName = "Visibility", Kind = "numeric", Value = value, Held = 1 };

    /// <summary>A window whose Stealth card detected BP_Player_C::Visibility, then held and released it itself: the
    /// card then knows that no stealth hold exists.</summary>
    private static async Task<(TeleportViewModel Vm, FakeDumpService Dump)> StealthReleasedVm()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextStealthCandidates = new List<StealthCandidate>
        {
            new() { ClassName = "BP_Player_C", FieldName = "Visibility", Score = 9 },
        };
        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);
        await vm.ResetStealthCommand.ExecuteAsync(null);
        Assert.Equal(1, dump.ResetFieldCalls);
        return (vm, dump);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] The chip says the card's Reset takes the feature over and ends it.
    [Fact]
    public async Task TheStealthCardsReset_EndsTheJobItsChipNames()
    {
        var (vm, dump) = await StealthReleasedVm();
        dump.NextHolds = Report(HeldBy(StealthJob));          // an AI session forces the same meter
        dump.NextForcedFields = new List<ForcedFieldInfo> { StealthJobAt(0) };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by an AI session (pid 8048)", vm.StealthHolderText);

        await vm.ResetStealthCommand.ExecuteAsync(null);
        Assert.Equal(2, dump.ResetFieldCalls);
        Assert.Equal(("BP_Player_C", "Visibility"), (dump.LastForceClass, dump.LastForceField));
    }

    [Fact]
    public async Task TheStealthBadge_FollowsTheJobSomeoneElseHolds_WithoutSearchingAgain()
    {
        var (vm, dump) = await StealthReleasedVm();
        int searches = dump.FindStealthCalls;

        dump.NextHolds = Report(HeldBy(StealthJob));
        dump.NextForcedFields = new List<ForcedFieldInfo> { StealthJobAt(0) };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Holding @0", vm.StealthState);

        dump.NextForcedFields = new List<ForcedFieldInfo> { StealthJobAt(5) };   // held, at a value this card never sets
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Unknown", vm.StealthState);

        dump.NextHolds = Report();                             // they let go
        dump.NextForcedFields = new List<ForcedFieldInfo>();
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Off", vm.StealthState);
        Assert.Equal(searches, dump.FindStealthCalls);         // the forced fields only: no search of the pawn
    }

    // Solide keeps a job that matched no live instance (a menu, a level between); it holds nothing yet.
    [Fact]
    public async Task AStealthJobHoldingNoInstance_ReadsArmed_NotHolding()
    {
        var (vm, dump) = await StealthReleasedVm();
        dump.NextHolds = Report(HeldBy(StealthJob));
        var armed = StealthJobAt(0);
        dump.NextForcedFields = new List<ForcedFieldInfo>
        {
            new() { ClassName = armed.ClassName, FieldName = armed.FieldName, Kind = "numeric", Value = 0, Held = 0 },
        };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Armed @0", vm.StealthState);
    }

    [Fact]
    public async Task TheCardsOwnArmedHold_IsNotTurnedIntoHolding_ByTheReadItIsOwed()
    {
        var (vm, dump) = await StealthReleasedVm();
        dump.NextHolds = Report(HeldBy(StealthJob));                    // someone else's job on the meter
        dump.NextForcedFields = new List<ForcedFieldInfo> { StealthJobAt(0) };
        await vm.PollHoldsOnceAsync();

        dump.NextForce = new ForceFieldResult { Held = 0, Resolved = true };   // the window's Hold @0 takes it over,
        await vm.HoldStealthCommand.ExecuteAsync(null);                     // with nothing live to hold yet
        Assert.Equal("Armed @0", vm.StealthState);
        dump.NextHolds = Report(HeldBy(StealthJob, you: true, background: false));
        dump.NextForcedFields = new List<ForcedFieldInfo>
        {
            new() { ClassName = "BP_Player_C", FieldName = "Visibility", Kind = "numeric", Value = 0, Held = 0 },
        };
        await vm.PollHoldsOnceAsync();                                     // the read owed after the takeover
        Assert.Equal("Armed @0", vm.StealthState);
    }

    // The readout follows the job as the badge does; kept at "= 0 (held)" it would read Off beside held, or a value the
    // holder no longer holds.
    [Fact]
    public async Task TheStealthReadout_FollowsTheJobSomeoneElseHolds()
    {
        var (vm, dump) = await StealthReleasedVm();
        dump.NextHolds = Report(HeldBy(StealthJob));
        dump.NextForcedFields = new List<ForcedFieldInfo> { StealthJobAt(5) };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("BP_Player_C::Visibility = 5 (held)", vm.StealthFieldText);

        dump.NextHolds = Report();
        dump.NextForcedFields = new List<ForcedFieldInfo>();
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Off", vm.StealthState);
        Assert.Equal("BP_Player_C::Visibility", vm.StealthFieldText);   // the meter's name, no value it no longer knows
    }

    [Fact]
    public async Task SeeThrough_IsLabelledFromItsClaims_WhileItsCardShows()
    {
        var (vm, dump) = HoldsVm(experimental: true);
        dump.NextSeeThroughStatus = new SeeThroughStatus { Active = true, Claims = 2, You = true };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by another program or AI session", vm.SeeThroughHolderText);

        var (hidden, hiddenDump) = HoldsVm(experimental: false);
        await hidden.HoldsFirstPoll;
        Assert.Equal(0, hiddenDump.SeeThroughGetStateCalls);   // its card is hidden: no read every two seconds
        Assert.Equal("", hidden.SeeThroughHolderText);
    }

    [Fact]
    public async Task ThePoll_IsQuiet()
    {
        var (vm, dump) = HoldsVm(first: Report(HeldBy(Constants.HoldGodMode)));
        string status = vm.StatusText;
        await vm.HoldsFirstPoll;
        // A poll that reads a card again never touches the busy flag (every CanOperate button would flicker every two
        // seconds), nor the status line, even for a moment.
        var raised = new List<string?>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName);
        await vm.PollHoldsOnceAsync();
        Assert.Equal(1, dump.GetProtectStateCalls);   // it did read the card
        foreach (var name in new[] { nameof(TeleportViewModel.IsBusy), nameof(TeleportViewModel.StatusText),
                                     nameof(TeleportViewModel.CanOperate) })
            Assert.DoesNotContain(name, raised);
        Assert.Equal(status, vm.StatusText);
        Assert.False(vm.IsBusy);
    }

    [Fact]
    public async Task ACardHeldBySomeoneElse_IsReadAgain_AndNoOtherCard()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        Assert.Equal((0, 0, 0), (dump.GetProtectStateCalls, dump.GetTimeStateCalls, dump.GetMovementParamsCalls));

        // An AI takes god mode: its card is read again, and again on each poll while it holds it (a value changed
        // inside the hold changes neither its holder nor its state).
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode),
            HeldBy(Constants.HoldTimePrefix + "global", you: true, background: false));
        await vm.PollHoldsOnceAsync();
        Assert.Equal(1, dump.GetProtectStateCalls);
        await vm.PollHoldsOnceAsync();
        Assert.Equal(2, dump.GetProtectStateCalls);
        Assert.Equal((0, 0), (dump.GetTimeStateCalls, dump.GetMovementParamsCalls));   // this window's own: read on use

        // It lets go: read once more, to show the card as it is now, then left alone.
        dump.NextHolds = Report();
        await vm.PollHoldsOnceAsync();
        await vm.PollHoldsOnceAsync();
        Assert.Equal(3, dump.GetProtectStateCalls);
    }

    [Fact]
    public async Task WhileACommandRuns_TheCardsAreNotReadAgain_ButTheLabelsMove()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        vm.IsBusy = true;
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by an AI session (pid 8048)", vm.GodModeHolderText);
        Assert.Equal(0, dump.GetProtectStateCalls);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] The read a card is owed once its holder lets go is made, whatever the
    // poll that saw the release met -- a command running, or a read that failed.
    [Fact]
    public async Task AHoldReleasedWhileACommandRuns_IsReadOnceTheCommandEnds()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode));
        await vm.PollHoldsOnceAsync();
        Assert.Equal(1, dump.GetProtectStateCalls);

        vm.IsBusy = true;                // the AI lets go while a command of the window's runs
        dump.NextHolds = Report();
        await vm.PollHoldsOnceAsync();
        Assert.Equal(1, dump.GetProtectStateCalls);   // the command's own readout stands

        vm.IsBusy = false;
        await vm.PollHoldsOnceAsync();
        Assert.Equal(2, dump.GetProtectStateCalls);   // the read it was owed
        await vm.PollHoldsOnceAsync();
        Assert.Equal(2, dump.GetProtectStateCalls);   // and only that one
    }

    [Fact]
    public async Task AReadThatFails_IsMadeAgainOnTheNextPoll()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode));
        await vm.PollHoldsOnceAsync();

        dump.NextHolds = Report();       // released, and the read that follows fails
        dump.ProtectStateFails = true;
        await vm.PollHoldsOnceAsync();
        Assert.Equal(2, dump.GetProtectStateCalls);

        dump.ProtectStateFails = false;
        await vm.PollHoldsOnceAsync();
        Assert.Equal(3, dump.GetProtectStateCalls);
        await vm.PollHoldsOnceAsync();
        Assert.Equal(3, dump.GetProtectStateCalls);
    }

    [Fact]
    public async Task ASeeThroughReadThatFails_KeepsWhatTheLastPollKnew()
    {
        var (vm, dump) = HoldsVm(experimental: true);
        await vm.HoldsFirstPoll;
        dump.NextSeeThroughStatus = new SeeThroughStatus { Active = true, Claims = 1, You = false };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("ON", vm.SeeThroughState);

        dump.SeeThroughGetStateFails = true;
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by another program or AI session", vm.SeeThroughHolderText);   // as it was

        // The other program lets go: the card is shown as it is now, though the poll before could not read it.
        dump.SeeThroughGetStateFails = false;
        dump.NextSeeThroughStatus = new SeeThroughStatus { Active = false, Claims = 0, You = false };
        await vm.PollHoldsOnceAsync();
        Assert.Equal("", vm.SeeThroughHolderText);
        Assert.Equal("OFF", vm.SeeThroughState);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] get_debug_camera_state reads OFF until a queued ON's toggle runs, so a
    // read then would replace the card's "Queued" ([W3-DEBUGCAM-QUEUED]) with an OFF the game is about to undo.
    [Fact]
    public async Task ADebugCameraOnOnItsWay_IsShownQueued_AndReadOnceItRuns()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextDebugCameraState = 0;
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera, active: false, pending: true));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Queued", vm.DebugCameraState);
        Assert.Equal(0, dump.GetDebugCameraCalls);

        dump.NextDebugCameraState = 1;   // the toggle ran
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("ON", vm.DebugCameraState);
    }

    [Fact]
    public async Task AQueuedOnTheWindowJoined_StaysQueued_UntilItRuns()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextDebugCameraState = 0;
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera, active: false, pending: true));
        await vm.PollHoldsOnceAsync();

        // The window's Force ON joins the AI's queued toggle and is told it is its own: no longer someone else's.
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera, active: false, pending: true, you: true,
            background: false));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("", vm.DebugCameraHolderText);
        Assert.Equal("Queued", vm.DebugCameraState);
        Assert.Equal(0, dump.GetDebugCameraCalls);

        dump.NextDebugCameraState = 1;
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera, you: true, background: false));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("ON", vm.DebugCameraState);
        await vm.PollHoldsOnceAsync();
        Assert.Equal(1, dump.GetDebugCameraCalls);   // read once it ran, then the window's own: read on use
    }

    [Fact]
    public async Task ADebugCameraTheDllOwesAnOff_IsLabelled_AndFollowedUntilItIsOff()
    {
        var (vm, dump) = HoldsVm();
        await vm.HoldsFirstPoll;
        dump.NextDebugCameraState = 1;
        dump.NextHolds = Report(new HoldEntry
        {
            Hold = Constants.HoldDebugCamera, Active = true, ReleaseOwed = true, Holder = new HoldOwner { Kind = "none" },
        });
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Turning off: the AI session that held it has ended", vm.DebugCameraHolderText);
        Assert.Equal("ON", vm.DebugCameraState);

        dump.NextDebugCameraState = 0;   // the owed OFF ran
        dump.NextHolds = Report(HeldBy(Constants.HoldDebugCamera, kind: "none", pid: null, background: false,
            active: false));
        await vm.PollHoldsOnceAsync();
        Assert.Equal("", vm.DebugCameraHolderText);
        Assert.Equal("OFF", vm.DebugCameraState);
    }

    [Theory]
    [InlineData(0, false)]                                // an engine state that names no build
    [InlineData(Constants.HoldsMinDllBuild - 1, false)]   // a DLL that answers get_holds with an error
    [InlineData(Constants.HoldsMinDllBuild, true)]
    public async Task ThePoll_RunsOnlyAgainstADllThatAnswersGetHolds(int build, bool runs)
    {
        var (vm, dump) = HoldsVm(dllBuild: build);
        await vm.HoldsFirstPoll;
        Assert.Equal(runs, vm.HoldsPollRunning);
        Assert.Equal(runs ? 1 : 0, dump.GetHoldsCalls);
    }

    [Fact]
    public async Task ThePoll_StartsWhicheverComesFirst_TheConnectOrTheEngineState_AndOnce()
    {
        var dump = new FakeDumpService { NextHolds = Report() };
        var vm = new TeleportViewModel(dump, new NoopLogger(), new FakePlatform());
        vm.SetEngineState(new EngineState { DllBuildNumber = Constants.HoldsMinDllBuild });
        Assert.False(vm.HoldsPollRunning);   // not connected yet
        vm.SetConnected(true);
        vm.SetConnected(true);               // a connect reports itself twice
        await vm.HoldsFirstPoll;
        Assert.True(vm.HoldsPollRunning);
        Assert.Equal(1, dump.GetHoldsCalls);
        vm.SetEngineState(new EngineState { DllBuildNumber = Constants.HoldsMinDllBuild });   // a rescan
        await vm.HoldsFirstPoll;
        Assert.Equal(1, dump.GetHoldsCalls);
    }

    [Fact]
    public async Task ADisconnect_StopsThePoll_AndClearsEveryLabel()
    {
        var (vm, _) = HoldsVm(first: Report(HeldBy(Constants.HoldGodMode), HeldBy(Constants.HoldFly)));
        await vm.HoldsFirstPoll;
        Assert.NotEqual("", vm.GodModeHolderText);

        vm.SetConnected(false);

        Assert.False(vm.HoldsPollRunning);
        Assert.Equal("", vm.GodModeHolderText);
        Assert.Equal("", vm.FlyHolderText);
        // A reconnect to an older DLL starts nothing until its engine state says it can.
        vm.SetConnected(true);
        Assert.False(vm.HoldsPollRunning);
    }

    [Fact]
    public async Task AReplyThatLandsAfterADisconnect_IsDropped()
    {
        var dump = new FakeDumpService { HoldsGate = new TaskCompletionSource<HoldsReport>() };
        var vm = new TeleportViewModel(dump, new NoopLogger(), new FakePlatform());
        vm.IsConnected = true;
        vm.SetEngineState(new EngineState { DllBuildNumber = Constants.HoldsMinDllBuild });
        vm.SetConnected(false);
        dump.HoldsGate.SetResult(Report(HeldBy(Constants.HoldGodMode)));
        await vm.HoldsFirstPoll;
        Assert.Equal("", vm.GodModeHolderText);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] The case the generation check is for. The test above drops its reply through
    // IsConnected alone; here the window is connected again, perhaps to another game, when the old reply lands.
    [Fact]
    public async Task AReplyFromBeforeAReconnect_IsDropped_AndLeavesTheNewStartItsBaseline()
    {
        var oldReply = new TaskCompletionSource<HoldsReport>();
        var dump = new FakeDumpService { HoldsGate = oldReply };
        var vm = new TeleportViewModel(dump, new NoopLogger(), new FakePlatform());
        vm.IsConnected = true;
        vm.SetEngineState(new EngineState { DllBuildNumber = Constants.HoldsMinDllBuild });
        var stale = vm.HoldsFirstPoll;

        vm.SetConnected(false);
        vm.IsConnected = true;   // connected again (without the connect prime, whose reads would be counted)
        dump.HoldsGate = null;
        dump.NextHolds = Report();
        vm.SetEngineState(new EngineState { DllBuildNumber = Constants.HoldsMinDllBuild });
        oldReply.SetResult(Report(HeldBy(Constants.HoldGodMode)));
        await stale;
        Assert.Equal("", vm.GodModeHolderText);

        // The new start's first poll still only records: the connect prime has just read every card.
        dump.NextHolds = Report(HeldBy(Constants.HoldGodMode));
        await vm.PollHoldsOnceAsync();
        Assert.NotEqual("", vm.GodModeHolderText);
        Assert.Equal(0, dump.GetProtectStateCalls);
    }

    [Fact]
    public async Task AFailedRead_LeavesTheLabelsAsTheyWere()
    {
        var (vm, dump) = HoldsVm(first: Report(HeldBy(Constants.HoldGodMode)));
        await vm.HoldsFirstPoll;
        dump.HoldsFail = true;
        await vm.PollHoldsOnceAsync();
        Assert.Equal("Held by an AI session (pid 8048)", vm.GodModeHolderText);
    }

    [Fact]
    public async Task ThePoll_ReadsTheBlockAiWritesSwitchAgain()
    {
        // The switch can change in another window or by hand: the box must not show a tick the servers do not see.
        var gate = new FakeBlockGate();
        var (vm, _) = HoldsVm(gate: gate);
        await vm.HoldsFirstPoll;
        int after = gate.AsyncReloads;
        await vm.PollHoldsOnceAsync();
        Assert.True(after >= 1);
        Assert.Equal(after + 1, gate.AsyncReloads);
    }

    [Fact]
    public async Task Dispose_StopsThePoll()
    {
        var (vm, _) = HoldsVm();
        await vm.HoldsFirstPoll;
        vm.Dispose();
        Assert.False(vm.HoldsPollRunning);
    }

    private static TeleportViewModel CreateVm(FakeDumpService fake, out FakePlatform platform,
        IGlobalHotkeyService? hotkeys = null, IExperimentalGate? experimentalGate = null)
    {
        platform = new FakePlatform();
        return new TeleportViewModel(fake, new NoopLogger(), platform, aobMaker: null,
            globalHotkeys: hotkeys, experimentalGate: experimentalGate);
    }

    [Fact]
    public void Starts_disconnected_with_three_markers()
    {
        var vm = CreateVm(new FakeDumpService(), out _);
        Assert.False(vm.IsConnected);
        Assert.False(vm.CanOperate);
        Assert.Equal(3, vm.Markers.Count);
        Assert.All(vm.Markers, m => Assert.Equal("(empty)", m.Summary));
    }

    [Fact]
    public void SetConnected_refreshes_markers()
    {
        var fake = new FakeDumpService
        {
            NextMarkers = new()
            {
                new() { Slot = 0, Valid = true, X = 10, Y = 20, Z = 30, Map = "Act1" },
                new() { Slot = 1, Valid = false },
                new() { Slot = 2, Valid = false },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        Assert.True(vm.IsConnected);
        Assert.True(vm.CanOperate);
        Assert.Equal(1, fake.GetMarkersCalls);
        Assert.True(vm.Markers[0].Valid);
        Assert.Contains("Act1", vm.Markers[0].Summary);
        Assert.False(vm.Markers[1].Valid);
    }

    // ---- [W2-MARKER-PARENTREL] a marker saved from a parent-relative read says so ----

    [Fact]
    public async Task SaveMarker_FromAParentRelativeRead_SaysSo_InTheStatusAndTheRow()
    {
        // The pose card warns "do not save these as a marker", so the save path must know too: a save from the
        // degraded read carries the flag, and the row and the status name it.
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 12, Y = 34, Z = 5, Map = "Act1", Source = "raw", ParentRelative = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.SaveMarkerCommand.ExecuteAsync(0);

        Assert.True(vm.Markers[0].ParentRelative);
        Assert.Contains("parent-relative", vm.Markers[0].Summary);
        Assert.Contains("PARENT-RELATIVE", vm.StatusText);
    }

    [Theory]
    [InlineData(false, true)]    // a degraded save switches the chip ON
    [InlineData(true, false)]    // a healthy save switches a stale chip OFF
    public async Task SaveMarker_TheReplysFlagDrivesThePoseChip_ThoughItCarriesNoSource(bool chipBefore, bool parentRel)
    {
        // The save reply carries parent_relative but never 'source', so the reply's flag must drive the chip: keeping
        // the chip for a source-less reply shows a degraded save's parent-relative numbers under a chip that stays off.
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 12, Y = 34, Z = 5, Map = "Act1", SourceAbsent = true,
                               ParentRelative = parentRel, ParentRelativeKnown = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.PoseParentRelative = chipBefore;

        await vm.SaveMarkerCommand.ExecuteAsync(0);

        Assert.Equal(parentRel, vm.PoseParentRelative);
    }

    [Fact]
    public async Task SaveMarker_FromAnOlderDllThatSaysNothing_KeepsTheChip()
    {
        // The control: no key at all (an older DLL) says nothing, so the last state stands.
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 12, Y = 34, Z = 5, Map = "Act1", SourceAbsent = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.PoseParentRelative = true;

        await vm.SaveMarkerCommand.ExecuteAsync(0);

        Assert.True(vm.PoseParentRelative);
    }

    [Fact]
    public void RefreshMarkers_FlagsAParentRelativeMarker_AndTheLastSlot()
    {
        var fake = new FakeDumpService
        {
            NextMarkers = new()
            {
                new() { Slot = 0, Valid = true, X = 1, Y = 2, Z = 3, Map = "Act1", ParentRelative = true },
                new() { Slot = 1, Valid = true, X = 4, Y = 5, Z = 6, Map = "Act1" },
                new() { Slot = 2, Valid = false },
                new() { Slot = -1, Valid = true, X = 7, Y = 8, Z = 9, Map = "Act1", ParentRelative = true },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        Assert.True(vm.Markers[0].ParentRelative);
        Assert.Contains("parent-relative", vm.Markers[0].Summary);
        Assert.False(vm.Markers[1].ParentRelative);                      // the control: a healthy marker
        Assert.DoesNotContain("parent-relative", vm.Markers[1].Summary);
        Assert.Contains("parent-relative", vm.LastSummary);
    }

    [Fact]
    public async Task SaveMarker_FromAHealthyRead_KeepsItsPlainStatus()
    {
        // The control, green before and after.
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 1, Y = 2, Z = 3, Map = "Act1", Source = "raw" },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.SaveMarkerCommand.ExecuteAsync(0);

        Assert.Equal("Marker 1 saved.", vm.StatusText);
        Assert.DoesNotContain("parent-relative", vm.Markers[0].Summary);
    }

    [Fact]
    public async Task RefreshPose_populates_display_on_success()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 1.5, Y = 2.5, Z = 3.5, Yaw = 90, Map = "World1", Source = "raw" },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Equal("1.500", vm.PoseX);
        Assert.Equal("90.00", vm.PoseYaw);
        Assert.Equal("World1", vm.PoseMap);
        Assert.Equal("raw", vm.PoseSource);
    }

    [Fact]
    public async Task GetPov_populates_camera_display_and_pawn_delta()
    {
        var fake = new FakeDumpService
        {
            // camera at (0,0,100), pawn at (0,0,0) → delta 100; fov 90.
            NextPov = new()
            {
                Code = 0, CamX = 0, CamY = 0, CamZ = 100, Pitch = -30, Yaw = 45, Roll = 0,
                Fov = 90, Source = "raw", HasPawn = true, PawnX = 0, PawnY = 0, PawnZ = 0,
            },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.GetPovCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.GetPovCalls);
        Assert.Equal("100.000", vm.PovZ);
        Assert.Equal("45.00", vm.PovYaw);
        Assert.Equal("90.0°", vm.PovFov);
        Assert.Equal("raw", vm.PovSource);       // cached-POV fallback surfaced
        Assert.Contains("100.0", vm.PovDelta);   // Δ to pawn
    }

    [Fact]
    public async Task GetPov_shows_hint_on_error_code()
    {
        var fake = new FakeDumpService { NextPov = new() { Code = TeleportCodes.Invoke } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.GetPovCommand.ExecuteAsync(null);

        Assert.Equal("—", vm.PovZ);              // cleared
        Assert.Contains("Game thread idle", vm.StatusText);
    }

    [Fact]
    public async Task RefreshPose_shows_hint_on_error_code()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = TeleportCodes.NoPawn } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Equal("—", vm.PoseX);
        Assert.Contains("pawn", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // ── Time dilation (Hemmung) ──

    [Fact]
    public async Task ApplyWorldTime_sends_global_target_and_slider_value()
    {
        var fake = new FakeDumpService
        {
            NextTimeSet   = new() { State = 1 },
            NextTimeState = new() { Global = new() { Resolved = true, Active = true, Current = 0.5, Base = 1.0 } },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.WorldTimeDilation = 0.5;

        await vm.ApplyWorldTimeCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetTimeCalls);
        Assert.Equal("global", fake.LastTimeTarget);
        Assert.Equal(0.5, fake.LastTimeValue);
        Assert.Equal("ON", vm.WorldTimeState);
    }

    // ── Player stealth meter (Solide) ──

    [Fact]
    public async Task DetectStealthMeter_loads_top_candidate_and_readout()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Player_C", FieldName = "Visibility", PropType = "FloatProperty", Current = 0.8, Score = 9 },
                new() { ClassName = "BP_Player_C", FieldName = "NoiseLevel", PropType = "FloatProperty", Current = 0.2, Score = 8 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.FindStealthCalls);
        Assert.Contains("Visibility", vm.StealthFieldText);
        Assert.Equal("Ready", vm.StealthState);
    }

    // [SOLIDE-RELATED-STOPS] The search scores the pawn and the objects it owns, the Related Objects walk's list, which
    // stops at 128 owned objects (and at a pointer budget and a deadline). A meter past that point is never found, so
    // the result must say the search has not looked there.

    private static RelatedObjectsStops OwnedCut => new() { OwnedCapHit = true, MaxOwned = 128 };

    [Fact]
    public async Task DetectStealthMeter_NoneFound_InAnUnfinishedSearch_SaysSo()
    {
        var fake = new FakeDumpService { NextStealthStops = OwnedCut };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);

        Assert.Equal("Not found", vm.StealthState);
        Assert.Contains("Not every object the player owns was searched", vm.StatusText);
        Assert.Contains("128", vm.StatusText);
    }

    [Fact]
    public async Task DetectStealthMeter_Found_InAnUnfinishedSearch_SaysSo()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility", Score = 9 } },
            NextStealthStops = OwnedCut,
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);

        Assert.Equal("Ready", vm.StealthState);
        Assert.Contains("Not every object the player owns was searched", vm.StatusText);
    }

    [Fact]
    public async Task DetectStealthMeter_AFinishedSearch_SaysNothingMore()
    {
        var fake = new FakeDumpService { NextStealthStops = new RelatedObjectsStops { MaxOwned = 128 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);

        Assert.DoesNotContain("Not every object", vm.StatusText);
    }

    [Fact]
    public void Fern_CarriesTheStealthSearchsStops()
    {
        var fern = File.ReadAllText(NumericInputCoercionTests.RepoFile("dll/src/Fern.cpp"));
        int h = fern.IndexOf("cmd == Renge::CMD_FIND_STEALTH_METER", StringComparison.Ordinal);
        int stops = fern.IndexOf("data[\"stops\"]", h, StringComparison.Ordinal);
        int end = fern.IndexOf("return Renge::MakeResponse", h, StringComparison.Ordinal);
        Assert.True(h > 0 && stops > h && stops < end, "find_stealth_meter must carry the walk's stops");
    }

    [Fact]
    public async Task DetectStealthMeter_none_found_shows_amber_not_found()
    {
        var fake = new FakeDumpService();   // empty candidate list
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);

        Assert.Equal("Not found", vm.StealthState);
        Assert.Equal("#C9A04E", vm.StealthBadgeColor);
    }

    [Fact]
    public async Task HoldStealth_forces_detected_field_to_zero()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Player_C", FieldName = "Visibility" },
            },
            NextForce = new() { Held = 2, Resolved = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ForceFieldCalls);
        Assert.Equal("BP_Player_C", fake.LastForceClass);
        Assert.Equal("Visibility", fake.LastForceField);
        Assert.Equal("numeric", fake.LastForceKind);
        Assert.Equal(0.0, fake.LastForceValue);
        Assert.Equal("Holding @0", vm.StealthState);
        // Uncapped pool → the unqualified claim is honest and must survive.
        Assert.Contains("you are minimal to detection", vm.StatusText);
        Assert.DoesNotContain("UNHELD", vm.StatusText);
    }

    // "You are minimal to detection" is FALSE for every instance past the cap, so a
    // truncated pool must withdraw the claim rather than qualify it quietly. This is the
    // strongest wording in the app that a capped pool can invalidate.
    [Fact]
    public async Task HoldStealth_capped_pool_withdraws_the_undetectable_claim()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Guard_C", FieldName = "Awareness" },
            },
            NextForce = new() { Held = 256, Resolved = true, Truncated = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);

        Assert.DoesNotContain("you are minimal to detection", vm.StatusText);
        Assert.Contains("UNHELD", vm.StatusText);
        Assert.Contains("BP_Guard_C", vm.StatusText);
        Assert.Equal("Holding @0", vm.StealthState);   // the hold itself still succeeded
    }

    // Turning the experimental gate OFF force-disables Keep-Foreground / Fly / SeeThrough
    // and must release an active Solide stealth hold too: otherwise its re-assert worker
    // keeps writing after the (gated) Stealth card is hidden, with no visible way to stop it.
    [Fact]
    public async Task ExperimentalGateOff_releases_active_stealth_hold()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Enemy_C", FieldName = "Awareness" },
            },
            NextForce = new() { Held = 3, Resolved = true },
        };
        var gate = new FakeExperimentalGate(enabled: true);
        var vm = CreateVm(fake, out _, experimentalGate: gate);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);
        Assert.Equal("Holding @0", vm.StealthState);
        Assert.Equal(0, fake.ResetFieldCalls);

        gate.IsEnabled = false;   // hides the Stealth card → teardown must release the hold

        Assert.Equal(1, fake.ResetFieldCalls);
        Assert.Equal("BP_Enemy_C", fake.LastForceClass);
        Assert.Equal("Awareness", fake.LastForceField);
        Assert.Equal("Off", vm.StealthState);
    }

    // The teardown must NOT fire a needless release when no hold is active.
    [Fact]
    public async Task ExperimentalGateOff_no_stealth_hold_does_not_reset()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Enemy_C", FieldName = "Awareness" },
            },
        };
        var gate = new FakeExperimentalGate(enabled: true);
        var vm = CreateVm(fake, out _, experimentalGate: gate);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);   // "Ready", not holding
        Assert.Equal("Ready", vm.StealthState);

        gate.IsEnabled = false;

        Assert.Equal(0, fake.ResetFieldCalls);
    }

    // SetConnected(false) resets every card badge, the Stealth card included, or a reconnect
    // (possibly to a different game) shows a stale hold.
    [Fact]
    public async Task Disconnect_resets_stealth_card()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>
            {
                new() { ClassName = "BP_Enemy_C", FieldName = "Awareness" },
            },
            NextForce = new() { Held = 1, Resolved = true },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);
        Assert.Equal("Holding @0", vm.StealthState);

        vm.SetConnected(false);

        // [A4-STEALTH-PRIME] "Unknown", not "Off": the DLL's hold survives a PIPE drop for as long as the game lives, so
        // "Off" would be a claim nothing has checked. The connect prime settles it.
        Assert.Equal("Unknown", vm.StealthState);
        Assert.Equal("—", vm.StealthFieldText);
    }

    // [A4-STEALTH-PRIME] BADGEPRIME's connect prime covers the Stealth card too: skipping it, the card reads "Off" after a
    // reconnect while Solide keeps holding the meter -- and the experimental gate-off, which keys on the badge, then
    // releases nothing.
    [Fact]
    public async Task Connect_primes_a_Stealth_hold_the_DLL_still_holds()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility" } },
            NextForcedFields = new List<ForcedFieldInfo>
            {
                new() { ClassName = "BP_Player_C", FieldName = "Visibility", Kind = "numeric", Value = 0, Held = 1 },
            },
        };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal("Holding @0", vm.StealthState);
    }

    // [STEALTH-RESET-STALE-HELD] After a primed hold, Reset releases it and sets the badge Off, and must drop the readout
    // too: a StealthFieldText left alone keeps claiming "= 0 (held)".
    [Fact]
    public async Task Reset_after_a_primed_hold_drops_the_held_readout()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility" } },
            NextForcedFields = new List<ForcedFieldInfo>
            {
                new() { ClassName = "BP_Player_C", FieldName = "Visibility", Kind = "numeric", Value = 0, Held = 1 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;
        Assert.Contains("(held)", vm.StealthFieldText);   // the prime's readout

        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.Equal("Off", vm.StealthState);
        Assert.DoesNotContain("(held)", vm.StealthFieldText);
        Assert.Contains("Visibility", vm.StealthFieldText);   // which meter it was stays readable
    }

    // [STEALTH-RESET-STALE-HELD] With no meter detected Reset sends nothing, so it must not say it released the hold.
    [Fact]
    public async Task Reset_with_no_meter_does_not_claim_a_release()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.DoesNotContain("Released", vm.StatusText);
        Assert.Contains("no stealth meter", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // [STEALTH-RESET-STALE-HELD] A reconnect during a loading screen -- find_stealth_meter answers nothing, so the prime
    // cannot match the forced field and the card shows Unknown with no meter. Reset then sends nothing, and must not set
    // the badge Off or say there is no hold to release, over a hold Solide may still run.
    [Fact]
    public async Task Reset_with_no_known_meter_claims_neither_Off_nor_an_absent_hold()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate>(),   // no meter on any pawn while the level loads
            NextForcedFields = new List<ForcedFieldInfo>
            {
                new() { ClassName = "BP_Player_C", FieldName = "Visibility", Kind = "numeric", Value = 0, Held = 0 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;
        Assert.Equal("Unknown", vm.StealthState);   // something is held, and the prime cannot say what

        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.ResetFieldCalls);      // no meter to name, so nothing was sent
        Assert.Equal("Unknown", vm.StealthState);   // not "Off": nothing was released, and the hold may still run
        Assert.DoesNotContain("no hold", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("Detect", vm.StatusText);   // what the user can do about it
    }

    // [STEALTH-RESET-STALE-HELD] The "Detect first" advice must not show in the Off state, where the prime read every hold
    // the DLL has and there was none. Following it (Detect, then Reset) would send reset_field for a job that never
    // existed, which Solide answers OK, and the card would say "Released".
    private static FakeDumpService NothingForcedFake() => new()
    {
        NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility" } },
        NextForcedFields = new List<ForcedFieldInfo>(),   // the prime reads no forced field at all: a definite Off
    };

    [Fact]
    public async Task Reset_when_the_card_knows_nothing_is_held_says_so_and_does_not_send_the_user_to_Detect()
    {
        var fake = NothingForcedFake();
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;
        Assert.Equal("Off", vm.StealthState);

        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.ResetFieldCalls);
        Assert.Equal("Off", vm.StealthState);
        Assert.DoesNotContain("Detect", vm.StatusText);
        Assert.Contains("Nothing is held", vm.StatusText);
    }

    [Fact]
    public async Task Reset_after_Detect_with_no_Hold_releases_nothing_and_claims_no_release()
    {
        var fake = NothingForcedFake();
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;
        await vm.DetectStealthMeterCommand.ExecuteAsync(null);   // a candidate now, and still nothing held

        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.ResetFieldCalls);
        Assert.DoesNotContain("Released", vm.StatusText);
        Assert.Contains("Nothing is held", vm.StatusText);
    }

    [Fact]
    public async Task Connect_never_takes_a_Property_Search_force_for_the_Stealth_hold()
    {
        // A numeric 0-hold on a field the meter search does not name may be a Property Search Force -- and the
        // experimental gate-off would release it if the card claimed it. Something IS held, so not "Off" either.
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility" } },
            NextForcedFields = new List<ForcedFieldInfo>
            {
                new() { ClassName = "BP_Enemy_C", FieldName = "Health", Kind = "numeric", Value = 0, Held = 4 },
            },
        };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal("Unknown", vm.StealthState);
    }

    [Fact]
    public async Task Connect_with_nothing_forced_reads_the_Stealth_card_Off()
    {
        var fake = new FakeDumpService { NextForcedFields = new List<ForcedFieldInfo>() };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal("Off", vm.StealthState);
    }

    [Fact]
    public async Task HoldStealth_zero_held_shows_armed()
    {
        // [EXPOFF-ROUND3-PAUSED] Held 0 with code 0 is a job Solide KEPT: it applies as soon as an instance spawns.
        // "Not found" or "Hold failed" would be wrong here: the DLL forces the meter on the next spawn.
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "C", FieldName = "F" } },
            NextForce = new() { Held = 0, Resolved = false },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);

        Assert.Equal("Armed @0", vm.StealthState);
        Assert.DoesNotContain("Hold failed", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task HoldStealth_zero_held_because_only_templates_exist_says_so()
    {
        // [LISTINSTANCES-KEEPS-TEMPLATES] The Teleport card's twin of Property Search's note.
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "C", FieldName = "F" } },
            NextForce = new() { Held = 0, Resolved = false, TemplatesSkipped = 2 },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);

        Assert.Equal("Armed @0", vm.StealthState);
        Assert.Contains(UE5DumpUI.Helpers.ForceText.TemplatesOnlyNote("C", 2), vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task HoldStealth_refused_with_nothing_armed_shows_not_found()
    {
        // A negative code on a first hold: Solide dropped the job it refused, so nothing is armed.
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "C", FieldName = "F" } },
            NextForce = new() { Held = 0, Resolved = false, Code = -3 },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);

        Assert.Equal("Not found", vm.StealthState);
        Assert.Contains("DLL error -3", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task ResetStealth_releases_hold_and_resets_badge()
    {
        var fake = new FakeDumpService
        {
            NextStealthCandidates = new List<StealthCandidate> { new() { ClassName = "BP_Player_C", FieldName = "Visibility" } },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.DetectStealthMeterCommand.ExecuteAsync(null);
        await vm.HoldStealthCommand.ExecuteAsync(null);
        await vm.ResetStealthCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetFieldCalls);
        Assert.Equal("Off", vm.StealthState);
    }

    [Fact]
    public async Task ApplyPawnTime_sends_pawn_target_and_slider_value()
    {
        var fake = new FakeDumpService { NextTimeSet = new() { State = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.PawnTimeDilation = 2.0;

        await vm.ApplyPawnTimeCommand.ExecuteAsync(null);

        Assert.Equal("pawn", fake.LastTimeTarget);
        Assert.Equal(2.0, fake.LastTimeValue);
    }

    [Fact]
    public async Task ApplyWorldThenPawn_holds_both_levers_independently()
    {
        // The whole point of the dual-row card: set World and Player to different
        // values; each Apply hits only its own target and neither resets the other.
        var fake = new FakeDumpService { NextTimeSet = new() { State = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        vm.WorldTimeDilation = 0.5;
        await vm.ApplyWorldTimeCommand.ExecuteAsync(null);
        Assert.Equal("global", fake.LastTimeTarget);
        Assert.Equal(0.5, fake.LastTimeValue);

        vm.PawnTimeDilation = 2.0;
        await vm.ApplyPawnTimeCommand.ExecuteAsync(null);
        Assert.Equal("pawn", fake.LastTimeTarget);
        Assert.Equal(2.0, fake.LastTimeValue);

        Assert.Equal(2, fake.SetTimeCalls);   // one Set per lever; no ResetTime calls
        Assert.Equal(0, fake.ResetTimeCalls);
    }

    [Fact]
    public async Task ApplyWorldTime_negative_state_shows_no_owner_hint()
    {
        var fake = new FakeDumpService { NextTimeSet = new() { State = -6 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplyWorldTimeCommand.ExecuteAsync(null);

        Assert.Equal("Unavailable", vm.WorldTimeState);
        Assert.Contains("WorldSettings", vm.StatusText);
    }

    [Fact]
    public async Task ResetWorldTime_restores_slider_to_normal()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.WorldTimeDilation = 0.2;

        await vm.ResetWorldTimeCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetTimeCalls);
        Assert.Equal("global", fake.LastTimeTarget);
        Assert.Equal(1.0, vm.WorldTimeDilation);
    }

    [Fact]
    public async Task ApplyWorldTimePreset_sets_slider_then_applies()
    {
        var fake = new FakeDumpService { NextTimeSet = new() { State = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplyWorldTimePresetCommand.ExecuteAsync("0.25");

        Assert.Equal(0.25, vm.WorldTimeDilation);
        Assert.Equal(1, fake.SetTimeCalls);
        Assert.Equal(0.25, fake.LastTimeValue);
    }

    [Fact]
    public async Task ApplyPawnTimePreset_sets_pawn_slider_then_applies()
    {
        var fake = new FakeDumpService { NextTimeSet = new() { State = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplyPawnTimePresetCommand.ExecuteAsync("0.5");

        Assert.Equal(0.5, vm.PawnTimeDilation);
        Assert.Equal("pawn", fake.LastTimeTarget);
        Assert.Equal(0.5, fake.LastTimeValue);
    }

    [Fact]
    public void WorldTimePercentText_reflects_slider()
    {
        var vm = CreateVm(new FakeDumpService(), out _);
        vm.WorldTimeDilation = 0.5;
        Assert.Equal("50%", vm.WorldTimePercentText);
    }

    [Fact]
    public void PawnEffectiveRateText_is_world_times_pawn()
    {
        // The player's real speed is world × pawn (UE multiplies global TimeDilation
        // into the pawn's CustomTimeDilation) — the readout surfaces that product so
        // "Whole world" slowing the player isn't a surprise.
        var vm = CreateVm(new FakeDumpService(), out _);
        vm.WorldTimeDilation = 0.5;
        vm.PawnTimeDilation = 2.0;
        // world 0.5 × pawn 2 = 1.0 (bullet time: player normal in a half-speed world)
        Assert.StartsWith("Combined player speed: 1", vm.PawnEffectiveRateText);
        Assert.Contains("world 0.5", vm.PawnEffectiveRateText);
        Assert.Contains("pawn 2", vm.PawnEffectiveRateText);
    }

    [Fact]
    public void PawnEffectiveRateText_updates_when_either_slider_changes()
    {
        var vm = CreateVm(new FakeDumpService(), out _);
        int raised = 0;
        vm.PropertyChanged += (_, e) =>
        { if (e.PropertyName == nameof(vm.PawnEffectiveRateText)) raised++; };
        vm.WorldTimeDilation = 0.25;   // world slider change must refresh the combined readout
        vm.PawnTimeDilation = 3.0;     // pawn slider change too
        Assert.True(raised >= 2);
        Assert.StartsWith("Combined player speed: 0.75", vm.PawnEffectiveRateText); // 0.25 × 3
    }

    [Fact]
    public void SetConnected_reflects_held_dilation_and_syncs_both_sliders()
    {
        // The DLL keeps holding BOTH levers as long as the game lives, so on a UI
        // reconnect the card must reflect each engaged override (badge ON + slider).
        var fake = new FakeDumpService
        {
            NextTimeState = new()
            {
                Global = new() { Resolved = true, Active = true, Current = 0.3, Base = 1.0, Value = 0.3 },
                Pawn   = new() { Resolved = true, Active = true, Current = 2.0, Base = 1.0, Value = 2.0 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        Assert.Equal("ON", vm.WorldTimeState);
        Assert.Equal(0.3, vm.WorldTimeDilation);   // world slider synced to the held value
        Assert.Equal("ON", vm.PawnTimeState);
        Assert.Equal(2.0, vm.PawnTimeDilation);    // pawn slider synced to the held value
    }

    [Fact]
    public void SetConnected_no_held_dilation_keeps_persisted_slider()
    {
        // Nothing engaged (menu / no world): the persisted slider preference is left
        // untouched and the badge reads Unavailable.
        var fake = new FakeDumpService { NextTimeState = new() };   // both levers Resolved=false
        var vm = CreateVm(fake, out _);
        vm.WorldTimeDilation = 0.7;   // simulate a restored preference
        vm.SetConnected(true);

        Assert.Equal(0.7, vm.WorldTimeDilation);          // unchanged
        Assert.Equal("Unavailable", vm.WorldTimeState);
    }

    // ── [TELEPORT-RECALL-PARENTREL] a pose that is not world coordinates ───────────
    // Marker Recall and Force, TP facing direction, Fill from current pos and the coordinate library must not take a pose
    // read from the parent-relative fallback for world coordinates. The DLL refuses the jumps (-16); the UI refuses to
    // store such numbers where nothing can carry the flag.

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task Recall_and_Force_of_a_parent_relative_marker_say_why_and_that_Force_cannot_help(bool force)
    {
        var fake = new FakeDumpService { NextResult = new() { Code = TeleportCodes.ParentRelative } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        if (force) await vm.ForceRecallMarkerCommand.ExecuteAsync(1);
        else await vm.RecallMarkerCommand.ExecuteAsync(1);

        Assert.Equal(force, fake.LastForce);
        Assert.Equal(TeleportViewModel.RecallParentRelativeText(force, 2), vm.StatusText);
        Assert.DoesNotContain("code -16", vm.StatusText);
    }

    [Fact]
    public async Task SaveMarker_from_a_parent_relative_read_says_Recall_and_Force_will_refuse_it()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 1, Y = 2, Z = 3, ParentRelative = true, ParentRelativeKnown = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.SaveMarkerCommand.ExecuteAsync(0);

        Assert.Equal(TeleportViewModel.MarkerSavedParentRelativeText(1), vm.StatusText);
        Assert.DoesNotContain("drives the pawn there", vm.StatusText);
    }

    [Fact]
    public async Task TeleportRelative_refused_for_a_parent_relative_start_says_why()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = TeleportCodes.ParentRelative } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.Equal(TeleportViewModel.RelativeParentRelativeText, vm.StatusText);
    }

    [Fact]
    public async Task FillCoordsFromCurrent_refuses_a_parent_relative_pose()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 100, Y = 200, Z = 300, ParentRelative = true, ParentRelativeKnown = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.CoordX = 7; vm.CoordY = 8; vm.CoordZ = 9;

        await vm.FillCoordsFromCurrentCommand.ExecuteAsync(null);

        Assert.Equal(7, vm.CoordX);                   // the boxes keep what they held
        Assert.Equal(9, vm.CoordZ);
        Assert.Equal(TeleportViewModel.CoordFillParentRelativeText, vm.StatusText);
        Assert.True(vm.PoseParentRelative);           // the pose card's chip still shows the read
    }

    [Fact]
    public async Task SaveCurrentPos_refuses_a_parent_relative_pose()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, Map = "Map01", X = 100, ParentRelative = true, ParentRelativeKnown = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.LoadCoordLibraryForGame("Game.exe");

        await vm.SaveCurrentPosToLibraryCommand.ExecuteAsync(null);

        Assert.Empty(vm.CoordEntries);
        Assert.Equal(TeleportViewModel.LibParentRelativeText, vm.CoordStatus);
    }

    [Fact]
    public async Task UpdateCoordFromCurrent_refuses_a_parent_relative_pose()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        await vm.AddCoordFromFieldsCommand.ExecuteAsync(null);   // selects the new row
        Assert.NotNull(vm.SelectedCoord);
        fake.NextPose = new() { Code = 0, Map = "Map02", X = 50, Y = 60, Z = 70, ParentRelative = true, ParentRelativeKnown = true };

        await vm.UpdateCoordFromCurrentCommand.ExecuteAsync(null);

        var e = Assert.Single(vm.CoordEntries);
        Assert.Equal(1, e.X);
        Assert.Equal("Map01", e.Map);
        Assert.Equal(TeleportViewModel.LibParentRelativeText, vm.CoordStatus);
    }

    /// <summary>The library's distance column must not measure from a parent-relative pose: that read is not world
    /// coordinates there either.</summary>
    [Fact]
    public async Task A_parent_relative_pose_gives_the_library_no_distance()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Source = "invoke", Map = "Map01" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 100; vm.CoordY = 0; vm.CoordZ = 0;
        await vm.AddCoordFromFieldsCommand.ExecuteAsync(null);
        await vm.RefreshPoseCommand.ExecuteAsync(null);
        Assert.True(vm.CoordResults[0].HasDistance);          // control: a world pose measures

        fake.NextPose = new() { Code = 0, Source = "raw", Map = "Map01", X = 30, Y = 31, Z = 284,
                                ParentRelative = true, ParentRelativeKnown = true };
        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.False(vm.CoordResults[0].HasDistance);
    }

    /// <summary>A jump whose position could not be read in world coordinates saves no undo point, so the empty-slot
    /// texts must not say every jump saves it.</summary>
    [Fact]
    public async Task RecallLast_on_an_empty_slot_does_not_claim_every_jump_saves_it()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = TeleportCodes.EmptyMarker } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        Assert.Equal(TeleportViewModel.LastEmptySummaryText, vm.LastSummary);

        await vm.RecallLastCommand.ExecuteAsync(null);

        Assert.Equal(TeleportViewModel.LastEmptyText, vm.StatusText);
    }

    [Fact]
    public void Describe_names_a_parent_relative_refusal()
    {
        var text = TeleportCodes.Describe(TeleportCodes.ParentRelative);
        Assert.Equal(TeleportCodes.ParentRelativeText, text);
        Assert.DoesNotContain("code -16", text);
    }

    [Fact]
    public async Task Recall_maps_minus7_to_force_hint_and_does_not_force()
    {
        var fake = new FakeDumpService
        {
            NextResult = new() { Code = TeleportCodes.MapMismatch, CurrentMap = "Act2", MarkerMap = "Act1" },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RecallMarkerCommand.ExecuteAsync(0);

        Assert.False(fake.LastForce);
        Assert.Contains("Force", vm.StatusText);
        Assert.Contains("Act1", vm.StatusText);
    }

    [Fact]
    public async Task ForceRecall_passes_force_true()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ForceRecallMarkerCommand.ExecuteAsync(1);

        Assert.True(fake.LastForce);
        Assert.Equal(1, fake.RecallCalls);
    }

    [Fact]
    public async Task Recall_tier2_warns_about_snap_back()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 2 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RecallMarkerCommand.ExecuteAsync(0);

        Assert.Contains("snap back", vm.StatusText);
    }

    [Fact]
    public async Task CopyAsBugItGo_copies_and_fills_run_field()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, X = 100, Y = 200, Z = 300 } };
        var vm = CreateVm(fake, out var platform);
        vm.IsConnected = true;

        await vm.CopyAsBugItGoCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.StartsWith("BugItGo 100.000 200.000 300.000", platform.LastClipboard);
        // Also pasted into the Run field so BugItGo can fire immediately.
        Assert.StartsWith("BugItGo 100.000 200.000 300.000", vm.BugItGoInput);
    }

    [Fact]
    public async Task CopyAsBugItGo_a_parent_relative_pose_is_not_copied_and_empties_the_run_field()
    {
        // [TELEPORT-BUGITGO-PARENTREL] A "BugItGo X Y Z" string claims world coordinates to whatever reads it, and a
        // parent-relative read is not -- the string cannot carry the flag a marker keeps. So Copy refuses it: otherwise
        // the Run field (and the `bugitgo` hotkey) drives those numbers into the pawn as world coordinates.
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 1, Y = 2, Z = 3, Source = "raw", ParentRelative = true, ParentRelativeKnown = true },
        };
        var vm = CreateVm(fake, out var platform);
        vm.IsConnected = true;
        vm.BugItGoInput = "BugItGo 9 9 9";

        await vm.CopyAsBugItGoCommand.ExecuteAsync(null);

        Assert.Null(platform.LastClipboard);
        Assert.Equal("", vm.BugItGoInput);                       // not the older string either: the hotkey would fire it
        Assert.Equal(TeleportViewModel.BugItParentRelativeText, vm.StatusText);
        Assert.True(vm.PoseParentRelative);                      // the pose card's chip still shows it

        await vm.RunBugItGoCommand.ExecuteAsync(null);
        Assert.Null(fake.LastExplicit);
    }

    [Fact]
    public async Task CopyAsBugItGo_a_refused_clipboard_is_not_claimed_and_the_run_field_is_still_filled()
    {
        // The line follows the clipboard's answer: "copied + filled the Run field" over a refused write sends the user
        // to paste the previous clipboard into the console.
        var fake = new FakeDumpService { NextPose = new() { Code = 0, X = 100, Y = 200, Z = 300 } };
        var vm = CreateVm(fake, out var platform);
        vm.IsConnected = true;
        platform.RefuseClipboard = true;

        await vm.CopyAsBugItGoCommand.ExecuteAsync(null);

        Assert.StartsWith("BugItGo 100.000 200.000 300.000", platform.LastClipboard);   // it tried
        Assert.StartsWith("BugItGo 100.000 200.000 300.000", vm.BugItGoInput);         // the field does not depend on it
        Assert.DoesNotContain("copied +", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("do not paste", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("filled the Run field", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task RunBugItGo_empty_field_shows_message_without_parsing()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.BugItGoInput = "   ";   // whitespace only

        await vm.RunBugItGoCommand.ExecuteAsync(null);

        Assert.Null(fake.LastExplicit);
        Assert.Contains("empty", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task RunBugItGo_parses_and_recalls_explicit()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.BugItGoInput = "BugItGo 5 6 7";

        await vm.RunBugItGoCommand.ExecuteAsync(null);

        Assert.NotNull(fake.LastExplicit);
        Assert.Equal(5, fake.LastExplicit!.Value.X, 3);
        Assert.Equal(7, fake.LastExplicit.Value.Z, 3);
    }

    [Fact]
    public async Task RunBugItGo_rejects_garbage_without_calling_dll()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.BugItGoInput = "not a coordinate";

        await vm.RunBugItGoCommand.ExecuteAsync(null);

        Assert.Null(fake.LastExplicit);
        Assert.Contains("parse", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task Fly_toggle_enables_then_disables()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1 };
        await vm.ApplyFlyCommand.ExecuteAsync(null);
        Assert.True(fake.LastFlyEnable);
        Assert.Equal("ON", vm.FlyState);

        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = false, CurrentMode = 1, State = 0 };
        await vm.ResetFlyCommand.ExecuteAsync(null);
        Assert.False(fake.LastFlyEnable);
        Assert.Equal("OFF", vm.FlyState);
    }

    // ⛔ [SLICEB-FLY-2026-09-09] -- neither fly status line may be a claim from the ATTEMPT.
    //
    // The DLL's SetEnabled writes one byte (UCharacterMovementComponent::MovementMode) and
    // that write IS the effect; everything else is bookkeeping. Macht::WriteBytes returns
    // false when VirtualProtect refuses a freed page or the memcpy faults; a call site that
    // drops it logs "Fly: ENABLED" over a pawn that never left its old mode, or clears
    // `active` and logs "Fly: DISABLED" over a pawn still in MOVE_Flying with nothing
    // tracking it.
    //
    // ⭐ THE UI HALF CAN BE WRONG ON ITS OWN, which is why these are two tests and not one:
    // a "Fly ON" keyed on st.HasCmc -- "a CharacterMovement was RESOLVED" -- or a "Fly OFF."
    // said unconditionally lies even while the DLL tells the truth. FlyStatus.State carries
    // the code.

    // [FLY-REPORTS-WISH] "Fly ON (noclip)" must not be built from the card's own checkbox, nor from the DLL's `noclip` key,
    // which is the request: a game whose pawn class has no SetActorEnableCollision, or a call the game thread never ran,
    // leaves the pawn colliding under a card that says noclip. The DLL reads bActorEnableCollision on the pawn.

    [Fact]
    public async Task Fly_noclip_with_collision_still_on_does_not_say_noclip()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.FlySettleStep = TimeSpan.FromMilliseconds(1);
        vm.IsConnected = true;
        vm.FlyNoclip = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Noclip = true, Collision = 1 };

        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.DoesNotContain("(noclip)", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision still on", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision on", vm.FlyCurrentText, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData(5, true)]     // MOVE_Flying: the game's own, or what a Fly just turned off leaves until it lands
    [InlineData(1, false)]
    public async Task A_pawn_already_flying_is_not_told_to_take_off(int mode, bool flying)
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = false, CurrentMode = mode, State = 0, Collision = 1 };

        await vm.RefreshFlyCommand.ExecuteAsync(null);

        Assert.Contains($"MovementMode = {mode}, collision on", vm.FlyCurrentText, StringComparison.Ordinal);
        Assert.Equal(!flying, vm.FlyCurrentText.Contains("take off", StringComparison.Ordinal));
        Assert.Equal(flying, vm.FlyCurrentText.Contains("already in flying mode", StringComparison.Ordinal));
    }

    [Fact]
    public async Task Fly_noclip_with_collision_off_says_noclip()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.FlyNoclip = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Noclip = true, Collision = 0 };

        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.Contains("(noclip)", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision off", vm.FlyCurrentText, StringComparison.Ordinal);
    }

    // [FLY-REPORTS-WISH] fly_set answers before the Fly worker's next tick applies noclip on the game thread, so its
    // `collision` is always the one from before. The card re-reads fly_get_state until what it reads agrees with what it
    // asked for, or a bounded window ends; then it says what it read.

    [Fact]
    public async Task Fly_noclip_says_noclip_once_the_worker_has_applied_it()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.FlySettleStep = TimeSpan.FromMilliseconds(1);
        vm.IsConnected = true;
        vm.FlyNoclip = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Noclip = true, Collision = 1 };
        fake.NextFlyGetStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, Noclip = true, Collision = 0 };

        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.True(fake.FlyGetStateCalls >= 1);
        Assert.Contains("(noclip)", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision off", vm.FlyCurrentText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Fly_noclip_that_never_applies_says_so_after_the_window()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.FlySettleStep = TimeSpan.FromMilliseconds(1);
        vm.IsConnected = true;
        vm.FlyNoclip = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Noclip = true, Collision = 1 };

        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.True(fake.FlyGetStateCalls >= 2);   // it looked again, more than once, before saying so
        Assert.Contains("collision still on", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Fly_without_noclip_over_a_pawn_still_not_colliding_does_not_say_collision()
    {
        // [FLY-REPORTS-WISH] The other direction of the same report. A pawn left not colliding (an
        // earlier noclip whose restore the game thread refused) under a Fly ON with noclip unticked.
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.FlySettleStep = TimeSpan.FromMilliseconds(1);
        vm.IsConnected = true;
        vm.FlyNoclip = false;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Collision = 0 };

        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.DoesNotContain("(collision)", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision still off", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("collision off", vm.FlyCurrentText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Fly_noclip_toggled_in_flight_shows_the_collision_once_applied()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.FlySettleStep = TimeSpan.FromMilliseconds(1);
        vm.IsConnected = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, State = 1, Collision = 1 };
        await vm.ApplyFlyCommand.ExecuteAsync(null);
        fake.NextFlyGetStatus = new FlyStatus { HasCmc = true, Active = true, CurrentMode = 5, Noclip = true, Collision = 0 };

        vm.FlyNoclip = true;   // the config push runs on its own task

        for (int i = 0; i < 200 && !vm.FlyCurrentText.Contains("collision off", StringComparison.Ordinal); i++)
            await Task.Delay(10, TestContext.Current.CancellationToken);
        Assert.Contains("collision off", vm.FlyCurrentText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Fly_enable_that_the_DLL_REFUSED_is_not_reported_as_ON()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        // The CMC resolved (HasCmc), and the MovementMode write still failed: FR_ERR_WRITE,
        // Active false, and the pawn left in mode 1 (MOVE_Walking).
        fake.NextFlyStatus = new FlyStatus
        { HasCmc = true, Active = false, CurrentMode = 1, State = -10 };
        await vm.ApplyFlyCommand.ExecuteAsync(null);

        Assert.Equal("OFF", vm.FlyState);
        Assert.DoesNotContain("Fly ON", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("did NOT engage", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("-10", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Fly_disable_whose_MovementMode_restore_FAILED_says_so()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        // The worker stopped (Active false) but the restore write was refused, so the pawn
        // is still in mode 5 == MOVE_Flying. "Fly OFF." here is the [FREEZESTUCK] shape.
        fake.NextFlyStatus = new FlyStatus
        { HasCmc = true, Active = false, CurrentMode = 5, State = -10 };
        await vm.ResetFlyCommand.ExecuteAsync(null);

        Assert.Contains("NOT restored", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("still be flying", vm.StatusText, StringComparison.Ordinal);
        // ⭐ THE CONTROL IS IN Fly_toggle_enables_then_disables ABOVE: State = 0 must keep
        //    saying plainly "Fly OFF.", or this "fix" has simply made every disable shout.
    }

    [Fact]
    public async Task Fly_disable_that_SUCCEEDED_still_says_plainly_Fly_OFF()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        fake.NextFlyStatus = new FlyStatus
        { HasCmc = true, Active = false, CurrentMode = 1, State = 0 };
        await vm.ResetFlyCommand.ExecuteAsync(null);

        Assert.Equal("Fly OFF.", vm.StatusText);
        Assert.Equal("OFF", vm.FlyState);
    }

    [Fact]
    public void Fly_preset_change_pushes_config_without_enable()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = false, CurrentMode = 1 };

        vm.FlyPresetIndex = 2;   // OnFlyPresetIndexChanged → PushFlyConfigAsync (config-only)

        Assert.Equal(2, fake.LastFlyPreset);
        Assert.Null(fake.LastFlyEnable);   // no enable field on a config-only push
    }

    [Fact]
    public void Fly_noclip_toggle_pushes_config_without_enable()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        fake.NextFlyStatus = new FlyStatus { HasCmc = true, Active = false, Noclip = true };

        vm.FlyNoclip = true;   // OnFlyNoclipChanged → PushFlyConfigAsync (config-only)

        Assert.Equal(true, fake.LastFlyNoclip);
        Assert.Null(fake.LastFlyEnable);
    }

    [Fact]
    public void Hotkey_rows_cover_all_teleport_actions()
    {
        var vm = CreateVm(new FakeDumpService(), out _, new FakeHotkeyService());
        // Main card (22): 3 save + 3 recall + recall_last + bugit + bugitgo +
        // debugcam_on/off + godmode_on/off + superjump_toggle + movespeed_toggle +
        // gravity_toggle + gravdir_toggle + pov_get + relative + coords + cursor_on/off.
        Assert.Equal(22, vm.HotkeyRows.Count);
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "save0" && r.DisplayName == "Save marker 1");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "recall2" && r.DisplayName == "Recall marker 3");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "recall_last" && r.DisplayName == "Recall last");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "bugit");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "bugitgo");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "debugcam_on" && r.DisplayName == "Debug cam ON");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "debugcam_off" && r.DisplayName == "Debug cam OFF");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "godmode_on" && r.DisplayName == "God Mode ON");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "godmode_off" && r.DisplayName == "God Mode OFF");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "superjump_toggle" && r.DisplayName == "Super Jump toggle");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "movespeed_toggle" && r.DisplayName == "Move Speed toggle");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "gravity_toggle" && r.DisplayName == "Gravity toggle");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "gravdir_toggle" && r.DisplayName == "Gravity Dir toggle");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "pov_get" && r.DisplayName == "Get POV");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "relative" && r.DisplayName == "TP facing dir");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "coords" && r.DisplayName == "TP to coords");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "cursor_on" && r.DisplayName == "Cursor ON");
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "cursor_off" && r.DisplayName == "Cursor OFF");
        Assert.All(vm.HotkeyRows, r => Assert.False(r.HasBinding));

        // Experimental card (4): Fly + Keep Foreground ON/OFF + See-through, split out.
        Assert.Equal(4, vm.ExperimentalHotkeyRows.Count);
        Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == "fly_toggle" && r.DisplayName == "Fly toggle");
        Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == "foreground_on" && r.DisplayName == "Keep Foreground ON");
        Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == "foreground_off" && r.DisplayName == "Keep Foreground OFF");
        Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == "seethrough_toggle" && r.DisplayName == "See-through toggle");
        Assert.All(vm.ExperimentalHotkeyRows, r => Assert.False(r.HasBinding));
    }

    // ── God Mode / Keep Foreground "Add to CE" delivery ────────────────
    // Pinned: these must NOT copy raw AA to the clipboard (a bare AA body
    // can't be pasted into a CE record). With no AOBMaker they fall back to
    // paste-able CE memory-record XML (WrapAaScriptXml).

    [Fact]
    public async Task CopyGodModeScript_without_aobmaker_copies_pasteable_ce_xml()
    {
        var vm = CreateVm(new FakeDumpService(), out var platform);   // aobMaker null → clipboard fallback

        await vm.CopyGodModeScriptCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("<CheatTable>", platform.LastClipboard);
        Assert.Contains("<VariableType>Auto Assembler Script</VariableType>", platform.LastClipboard);
        Assert.False(platform.LastClipboard!.TrimStart().StartsWith("[ENABLE]", StringComparison.Ordinal),
            "clipboard must be wrapped CE XML, not a bare AA body");
    }

    [Fact]
    public async Task CopyForegroundLockScript_without_aobmaker_copies_pasteable_ce_xml()
    {
        var vm = CreateVm(new FakeDumpService(), out var platform);

        await vm.CopyForegroundLockScriptCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("<CheatTable>", platform.LastClipboard);
        Assert.Contains("<VariableType>Auto Assembler Script</VariableType>", platform.LastClipboard);
        Assert.False(platform.LastClipboard!.TrimStart().StartsWith("[ENABLE]", StringComparison.Ordinal),
            "clipboard must be wrapped CE XML, not a bare AA body");
    }

    /// <summary>
    /// [QUERYPTR-LOG-ABSENT-LABEL] The global-pointer record reaches the clipboard on three different branches, and
    /// the log has to say which. A second Get GWorld click takes the already-pushed branch, where the push is never
    /// attempted -- so a log that reads only "was a push attempted" writes "(AOBMaker absent)" with the toolbar showing
    /// AOBMaker Connected, and sends a reader chasing a failed push after a disconnect that never happened.
    /// </summary>
    [Theory]
    [InlineData("already pushed", "(already pushed this session)")]
    [InlineData("refused", "(AOBMaker refused)")]
    [InlineData("absent", "(AOBMaker absent)")]
    public async Task QueryPtr_clipboard_log_names_the_branch_that_was_taken(string branch, string expected)
    {
        var log = new MockLoggingService();
        var bridge = new ScriptedAobMakerBridge
        {
            Available = branch != "absent",
            AaResult = branch != "refused",
        };
        var platform = new FakePlatform();
        var vm = new TeleportViewModel(new FakeDumpService(), log, platform, aobMaker: bridge);

        if (branch == "already pushed")
            await vm.GetGWorldAddressCommand.ExecuteAsync(null);   // the first click lands in CE
        await vm.GetGWorldAddressCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        var line = Assert.Single(log.Messages,
            m => m.Contains("Teleport query-ptr -> clipboard XML", StringComparison.Ordinal));
        Assert.Contains(expected, line, StringComparison.Ordinal);
        if (branch != "absent")
            Assert.DoesNotContain("absent", line, StringComparison.Ordinal);
    }

    // ── Debug Camera force on/off ──────────────────────────────────────

    [Fact]
    public async Task ForceDebugCameraOn_whose_toggle_ran_on_the_class_default_object_says_so()
    {
        // [INVOKE-NONSTATIC-ON-CDO] the Teleport card's Force shares the Console's note (a DLL whose toggle ran on the
        // class default object).
        var fake = new FakeDumpService { NextDebugCameraState = 0, NextDebugCameraOnTemplate = true };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Contains(UE5DumpUI.Helpers.DebugCameraText.OnTemplateText, vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task ForceDebugCameraOn_calls_dll_and_sets_badge()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetDebugCameraCalls);
        Assert.True(fake.LastSetDebugCameraEnable);
        Assert.Equal("ON", vm.DebugCameraState);
    }

    [Fact]
    public async Task ForceDebugCameraOff_sends_disable_and_sets_badge()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 0 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetDebugCameraCalls);
        Assert.False(fake.LastSetDebugCameraEnable);
        Assert.Equal("OFF", vm.DebugCameraState);
    }

    [Fact]
    public async Task ForceDebugCameraOn_refused_for_no_live_CheatManager_says_so_and_the_badge_stays_OFF()
    {
        // [DEBUGCAM-FORCEON-CDO] The Teleport card's (and the debugcam_on hotkey's) twin of the Console's refusal.
        var fake = new FakeDumpService { NextDebugCameraState = Constants.DebugCameraNoLiveCheatManagerResult };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.True(fake.LastSetDebugCameraEnable);
        Assert.Contains(UE5DumpUI.Helpers.DebugCameraText.NoLiveCheatManagerText, vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("re-drive", vm.StatusText, StringComparison.Ordinal);
        Assert.Equal("OFF", vm.DebugCameraState);
    }

    [Fact]
    public async Task ForceDebugCamera_minus1_is_a_failure_not_a_missing_CheatManager()
    {
        // [DEBUGCAM-FORCEON-CDO] -17 says "no live CheatManager"; -1 is a read or a toggle that failed.
        var fake = new FakeDumpService { NextDebugCameraState = -1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal("Unknown", vm.DebugCameraState);
        Assert.Contains(UE5DumpUI.Helpers.DebugCameraText.ForceFailed(wantOn: false), vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("no live CheatManager", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task RefreshDebugCamera_minus1_is_a_failed_read_not_advice_to_enter_gameplay()
    {
        // [DEBUGCAM-FORCEON-CDO] -1 is a read that failed, never the no-live-CheatManager case.
        var fake = new FakeDumpService { NextDebugCameraState = -1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshDebugCameraCommand.ExecuteAsync(null);

        Assert.Equal("Unknown", vm.DebugCameraState);
        Assert.Equal(UE5DumpUI.Helpers.DebugCameraText.StateUnknownText, vm.StatusText);
    }

    [Fact]
    public async Task ForceDebugCamera_reports_a_queued_toggle_as_queued()
    {
        // [W3-DEBUGCAM-QUEUED] The Teleport card's twin of the Console's Force: a queued toggle is not a failure.
        var fake = new FakeDumpService { NextDebugCameraState = Constants.DebugCameraToggleQueuedResult };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal("Queued", vm.DebugCameraState);
        Assert.Contains("QUEUED", vm.StatusText);
        // [DBGCAM-QUEUEDON-UNDO-TEXT] The reason not to press again must hold on every engine.
        Assert.Contains("Do not press Force ON again: the toggle is already queued.", vm.StatusText);
        Assert.DoesNotContain("undo", vm.StatusText);
        Assert.DoesNotContain("no live CheatManager", vm.StatusText);
    }

    [Fact]
    public async Task ForceDebugCamera_OFF_queued_does_not_promise_that_it_will_turn_the_camera_off()
    {
        // [DEBUGCAM-QUEUED-OFF-NOESCALATE] (c): the Teleport card's twin of the Console's queued-OFF text -- and badge:
        // "Queued" would read as an OFF on its way over a camera that stays on, so it reads ON.
        var fake = new FakeDumpService { NextDebugCameraState = Constants.DebugCameraToggleQueuedResult };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal("ON", vm.DebugCameraState);
        Assert.DoesNotContain("will run", vm.StatusText);
        Assert.DoesNotContain("Do not press Force OFF again", vm.StatusText);
        Assert.Contains("press Force OFF again once the game responds", vm.StatusText);
    }

    [Theory]
    [InlineData(false, "Queued", "Force OFF was not sent — an earlier Force ON is still queued")]
    [InlineData(true, "ON", "Force ON was not sent — an earlier Force OFF is still queued")]
    public async Task ForceDebugCamera_over_an_opposite_queued_toggle_says_it_was_not_sent(bool wantOn, string badge,
                                                                                           string says)
    {
        // [DBGCAM-OFF-OVER-QUEUED-ON] The Teleport card's twin of the Console's -6 handling.
        var fake = new FakeDumpService { NextDebugCameraState = -6 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        if (wantOn) await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        else await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal(badge, vm.DebugCameraState);
        Assert.Contains(says, vm.StatusText);
        Assert.Contains("again once the game responds", vm.StatusText);
    }

    [Fact]
    public async Task ForceGodModeOn_calls_dll_and_sets_badge()
    {
        var fake = new FakeDumpService { NextGodModeState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceGodModeOnCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetGodModeCalls);
        Assert.True(fake.LastSetGodModeEnable);
        Assert.Equal("ON", vm.GodModeState);
    }

    [Fact]
    public async Task ForceGodModeOff_sends_disable_and_sets_badge()
    {
        var fake = new FakeDumpService { NextGodModeState = 0 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceGodModeOffCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetGodModeCalls);
        Assert.False(fake.LastSetGodModeEnable);
        Assert.Equal("OFF", vm.GodModeState);
    }

    [Fact]
    public async Task ForceGodMode_does_nothing_when_disconnected()
    {
        var fake = new FakeDumpService { NextGodModeState = 1 };
        var vm = CreateVm(fake, out _);   // not connected

        await vm.ForceGodModeOnCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.SetGodModeCalls);
        Assert.Equal("Unknown", vm.GodModeState);
    }

    // ══ The God Mode badge tells three different situations apart, which one
    // collapsed number cannot.
    //
    // get_god_mode returns a single tri-state. get_protect_state carries want /
    // live / resolvable separately, and the badge reads it. Read through the
    // tri-state, each case below would render as a flat "OFF" or "Unknown".
    // ═══════════════════════════════════════════════════════════════════

    /// <summary>Enabled, but nothing to write to yet — the hold is armed and will
    /// engage when a pawn spawns. "Unknown" here would be indistinguishable from a
    /// broken connection.</summary>
    [Fact]
    public async Task GodMode_wanted_but_unresolvable_reads_pending_not_unknown()
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = 1, Live = -1, Resolvable = false },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGodModeCommand.ExecuteAsync(null);

        Assert.Equal("ON (pending)", vm.GodModeState);
    }

    /// <summary>Immune, but not because of us. Reporting a plain "ON" would credit
    /// the tool for a state it is not maintaining — and the badge would then flip
    /// "off" by itself when the game changed it back.</summary>
    [Fact]
    public async Task GodMode_immune_without_a_request_reads_not_held()
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = 0, Live = 1, Resolvable = true },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGodModeCommand.ExecuteAsync(null);

        Assert.Equal("ON (not held)", vm.GodModeState);
    }

    /// <summary>THE CELL THAT MATTERS. The hold is engaged and resolvable, and the
    /// game just won the drift race — the re-assert worker will take it back.
    /// Read as "OFF" it is identical to never having enabled it, the exact
    /// conflation the badge exists to remove.</summary>
    [Fact]
    public async Task GodMode_engaged_but_drifted_reads_contested_not_off()
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = 1, Live = 0, Resolvable = true },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGodModeCommand.ExecuteAsync(null);

        Assert.Equal("ON (contested)", vm.GodModeState);
    }

    /// <summary>The unambiguous cells must not move — the three pre-existing
    /// assertions above depend on them.</summary>
    [Theory]
    [InlineData(1, 1, true,  "ON")]
    [InlineData(0, 0, true,  "OFF")]
    [InlineData(0, -1, false, "Unknown")]
    public async Task GodMode_unambiguous_cells_are_unchanged(
        int want, int live, bool resolvable, string expected)
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = want, Live = live, Resolvable = resolvable },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGodModeCommand.ExecuteAsync(null);

        Assert.Equal(expected, vm.GodModeState);
    }

    /// <summary>The badge must reflect a hold that survived a UI reconnect without
    /// the user pressing ↻ — `want` lives in the DLL, and nothing queried it on
    /// connect (AutoTick polls pose + markers only).</summary>
    [Fact]
    public async Task Connecting_reads_the_held_protect_state_without_a_manual_refresh()
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = 1, Live = 1, Resolvable = true },
        };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await Task.Delay(50, TestContext.Current.CancellationToken);   // fire-and-forget

        Assert.True(fake.GetProtectStateCalls >= 1);
        Assert.Equal("ON", vm.GodModeState);
    }

    /// <summary>…and it must not stomp the status line or hold the busy flag —
    /// that is why it is not RefreshGodModeAsync.</summary>
    [Fact]
    public async Task Connect_time_protect_read_leaves_status_and_busy_alone()
    {
        var fake = new FakeDumpService
        {
            NextProtectState = new ProtectState { Want = 1, Live = 1, Resolvable = true },
        };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await Task.Delay(50, TestContext.Current.CancellationToken);

        Assert.False(vm.IsBusy);
        Assert.Equal("Connected", vm.StatusText);
    }

    /// <summary>A force with no pawn yet must show the REQUEST, not "Unknown":
    /// set_god_mode reports only the observed value, and the user needs to see that
    /// their toggle registered. The force path needs this as much as the refresh path.</summary>
    [Fact]
    public async Task ForceGodModeOn_with_no_pawn_reads_pending_not_unknown()
    {
        var fake = new FakeDumpService { NextGodModeState = -1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceGodModeOnCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetGodModeCalls);
        Assert.Equal("ON (pending)", vm.GodModeState);
    }

    /// <summary>A pawn that is there but takes no write is not "no pawn": the text says which.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task ForceGodMode_whose_write_is_refused_says_so(bool on)
    {
        var fake = new FakeDumpService { NextGodModeState = -10 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await (on ? vm.ForceGodModeOnCommand : vm.ForceGodModeOffCommand).ExecuteAsync(null);

        Assert.Contains("could not be written", vm.StatusText);
        Assert.DoesNotContain("no pawn", vm.StatusText);
    }

    // ── Movement tuning (Laufen): Move Speed / Gravity / Super Jump ─────

    [Fact]
    public async Task ApplyMoveSpeed_sends_walk_speed_multiplier_and_sets_badge()
    {
        var fake = new FakeDumpService
        {
            NextMovementSet = new MovementSetResult { State = 1 },
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                WalkSpeed = new MovementKnob { Resolved = true, Active = true, Current = 1200, Base = 600, Multiplier = 2.0 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.MoveSpeedExponent = 0.30103;   // 10^0.30103 ≈ 2.0×

        await vm.ApplyMoveSpeedCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetMovementCalls);
        Assert.Equal("walk_speed", fake.LastMovementKnob);
        Assert.Equal(2.0, fake.LastMovementMultiplier, 2);   // 2 decimal places
        Assert.Equal("ON", vm.MoveSpeedState);
    }

    [Fact]
    public async Task ResetMoveSpeed_calls_dll_and_resets_slider()
    {
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                WalkSpeed = new MovementKnob { Resolved = true, Active = false, Current = 600 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.MoveSpeedExponent = 0.5;

        await vm.ResetMoveSpeedCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetMovementCalls);
        Assert.Equal("walk_speed", fake.LastMovementKnob);
        Assert.Equal(0.0, vm.MoveSpeedExponent);   // slider snapped back to 100%
        Assert.Equal("OFF", vm.MoveSpeedState);
    }

    [Fact]
    public async Task ApplyGravity_sends_gravity_knob()
    {
        var fake = new FakeDumpService
        {
            NextMovementSet = new MovementSetResult { State = 1 },
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                Gravity = new MovementKnob { Resolved = true, Active = true, Current = 0.5, Base = 1.0, Multiplier = 0.5 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.GravityExponent = -0.30103;   // ≈ 0.5×

        await vm.ApplyGravityCommand.ExecuteAsync(null);

        Assert.Equal("gravity", fake.LastMovementKnob);
        Assert.Equal("ON", vm.GravityState);
    }

    [Fact]
    public async Task ForceSuperJumpOn_sends_jump_knob_with_sqrt_height_multiplier()
    {
        var fake = new FakeDumpService
        {
            NextMovementSet = new MovementSetResult { State = 1 },
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                Jump = new MovementKnob { Resolved = true, Active = true, Current = 840, Base = 420, Multiplier = 2.0 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.SuperJumpExponent = 0.60206;   // 10^0.60206 ≈ 4.0× HEIGHT → √4 = 2.0× velocity

        await vm.ForceSuperJumpOnCommand.ExecuteAsync(null);

        Assert.Equal("jump", fake.LastMovementKnob);
        Assert.Equal(2.0, fake.LastMovementMultiplier, 2);   // velocity multiplier = √height
        Assert.Equal("ON", vm.SuperJumpState);
    }

    [Fact]
    public async Task ForceSuperJumpOff_resets_jump_knob()
    {
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                Jump = new MovementKnob { Resolved = true, Active = false, Current = 420 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceSuperJumpOffCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetMovementCalls);
        Assert.Equal("jump", fake.LastMovementKnob);
        Assert.Equal("OFF", vm.SuperJumpState);
    }

    [Fact]
    public async Task ResetSuperJump_turns_off_and_snaps_slider_to_100()
    {
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                Jump = new MovementKnob { Resolved = true, Active = false, Current = 420 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.SuperJumpExponent = 0.8;   // ~630% height

        await vm.ResetSuperJumpCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetMovementCalls);
        Assert.Equal("jump", fake.LastMovementKnob);
        Assert.Equal(0.0, vm.SuperJumpExponent);   // slider back to 100%
        Assert.Equal("OFF", vm.SuperJumpState);
    }

    [Fact]
    public async Task ApplyMoveSpeed_does_nothing_when_disconnected()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);   // not connected

        await vm.ApplyMoveSpeedCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.SetMovementCalls);
    }

    [Fact]
    public async Task ApplyGravDir_sends_xyz_and_sets_badge()
    {
        var fake = new FakeDumpService
        {
            NextGravDir = new MovementVectorResult { State = 1, Resolved = true },
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                GravityDirection = new MovementVectorKnob { Resolved = true, Active = true, X = 0, Y = 0.7, Z = -0.7 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.GravDirX = 0; vm.GravDirY = 0.7; vm.GravDirZ = -0.7;

        await vm.ApplyGravDirCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetGravDirCalls);
        Assert.Equal(0.7, fake.LastGravDirY, 2);
        Assert.Equal(-0.7, fake.LastGravDirZ, 2);
        Assert.Equal("ON", vm.GravDirState);
    }

    [Fact]
    public async Task ResetGravDir_resets_sliders_to_down()
    {
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                GravityDirection = new MovementVectorKnob { Resolved = true, Active = false, Z = -1 },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        vm.GravDirX = 0.5; vm.GravDirZ = 0;

        await vm.ResetGravDirCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.ResetGravDirCalls);
        Assert.Equal(0.0, vm.GravDirX);
        Assert.Equal(-1.0, vm.GravDirZ);   // sliders back to "down"
        Assert.Equal("OFF", vm.GravDirState);
    }

    // [HELD-NO-PAWN-2026-12-29] The DLL reports a hold as active while no pawn or world resolves, and applies it to the
    // next one: the card says so, and the hotkey still turns it off.
    [Fact]
    public async Task AHoldWithNoPawnRightNow_IsPending_AndItsHotkeyTurnsItOff()
    {
        MovementKnob Held(double x) => new() { Active = true, Multiplier = x, Base = 600 };
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = false, WalkSpeed = Held(3), Gravity = Held(0.5), Jump = Held(2),
                GravityDirection = new MovementVectorKnob { Active = true },
            },
            NextTimeState = new TimeState { Global = new TimeDilationKnob { Active = true, Value = 0.5 }, Pawn = new TimeDilationKnob() },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshMoveSpeedCommand.ExecuteAsync(null);
        await vm.RefreshGravityCommand.ExecuteAsync(null);
        await vm.RefreshSuperJumpCommand.ExecuteAsync(null);
        await vm.RefreshGravDirCommand.ExecuteAsync(null);
        await vm.RefreshTimeStateCommand.ExecuteAsync(null);

        foreach (var badge in new[] { vm.MoveSpeedState, vm.GravityState, vm.SuperJumpState, vm.GravDirState, vm.WorldTimeState })
            Assert.Equal("ON (pending)", badge);
        Assert.Equal("Unavailable", vm.PawnTimeState);
        Assert.Contains("3", vm.MoveSpeedCurrentText);
        Assert.Contains("0.5", vm.WorldTimeCurrentText);

        vm.RunHotkeyAction("movespeed_toggle");
        Assert.Equal((1, 0), (fake.ResetMovementCalls, fake.SetMovementCalls));
    }

    // [GODMODE-OFF-NO-PAWN-2026-12-29] An OFF is stored nowhere: nothing will "apply once a pawn exists".
    [Fact]
    public async Task ForceGodModeOff_WithNoPawn_PromisesNothing()
    {
        var fake = new FakeDumpService { NextGodModeState = -3 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceGodModeOffCommand.ExecuteAsync(null);
        Assert.DoesNotContain("will apply", vm.StatusText);
        Assert.Contains("off", vm.StatusText, StringComparison.OrdinalIgnoreCase);

        await vm.ForceGodModeOnCommand.ExecuteAsync(null);
        Assert.Contains("will apply once a pawn exists", vm.StatusText);
    }

    // [GODMODE-OFF-STRIPS-GAME-PROTECTION] The pawn the game protects itself stays so after an OFF, which is a success.
    [Fact]
    public async Task ForceGodModeOff_OnAPawnTheGameProtects_SaysWhoseItIs()
    {
        var vm = CreateVm(new FakeDumpService { NextGodModeState = 1 }, out _);
        vm.SetConnected(true);

        await vm.ForceGodModeOffCommand.ExecuteAsync(null);
        Assert.Equal("ON (not held)", vm.GodModeState);
        Assert.StartsWith("✓", vm.StatusText);
        Assert.Contains("The game itself keeps this pawn from being damaged", vm.StatusText);
    }

    [Fact]
    public async Task GravDir_unavailable_when_not_reflected()
    {
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true,
                GravityDirection = new MovementVectorKnob { Resolved = false },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGravDirCommand.ExecuteAsync(null);

        Assert.Equal("Unavailable", vm.GravDirState);   // pre-5.3 / not reflected
    }

    // ---- [W2-GRAVDIR-VERDICT] a transient absence is not a verdict about the engine ----
    //
    // The card must not say "needs UE5.4+ (no reflected GravityDirection)" or paint an amber Unavailable badge
    // whenever a pawn / CMC does not resolve AT THAT INSTANT -- main menu, loading, cutscene, spectator,
    // vehicle pawn -- on engines that fully support it. `resolved` comes from a fresh read, which is false
    // with no pawn as well, so it is no verdict about the engine.

    [Fact]
    public async Task GravDir_readout_without_a_pawn_is_Unknown_not_a_version_verdict()
    {
        var fake = new FakeDumpService { NextMovementParams = new MovementParams { HasCmc = false } };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.RefreshGravDirCommand.ExecuteAsync(null);

        Assert.Equal("Unknown", vm.GravDirState);
        Assert.DoesNotContain("UE5.3", vm.GravDirCurrentText);
        Assert.DoesNotContain("UE5.3", vm.StatusText);
    }

    [Fact]
    public async Task ApplyGravDir_without_a_pawn_says_so_not_needs_UE53()
    {
        var fake = new FakeDumpService
        {
            NextGravDir = new MovementVectorResult { State = -3, Resolved = false },   // MR_ERR_NO_PAWN
            NextMovementParams = new MovementParams { HasCmc = false },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ApplyGravDirCommand.ExecuteAsync(null);

        Assert.DoesNotContain("UE5.3", vm.StatusText);
        Assert.Contains("enter gameplay", vm.StatusText);
        Assert.Equal("Unknown", vm.GravDirState);
    }

    [Fact]
    public async Task ApplyGravDir_on_a_pre_UE53_engine_still_says_so()
    {
        // The control, green before and after: a CMC without a reflected GravityDirection.
        var fake = new FakeDumpService
        {
            NextGravDir = new MovementVectorResult { State = -4, Resolved = false },   // MR_ERR_REFLECT
            NextMovementParams = new MovementParams
            {
                HasCmc = true, GravityDirection = new MovementVectorKnob { Resolved = false },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ApplyGravDirCommand.ExecuteAsync(null);

        Assert.Contains("UE5.3", vm.StatusText);
        Assert.Equal("Unavailable", vm.GravDirState);
    }

    [Theory]
    [InlineData(-4, false, false)]   // MR_ERR_REFLECT, but the fresh read finds no live CMC: ResolveCtx also
                                     // returns -4 when the pawn / CMC class lookup fails
    [InlineData(-4, true,  true)]    // MR_ERR_REFLECT from a failed vector read: the field IS reflected
    [InlineData(-3, true,  false)]   // the SET saw no pawn; a (pre-5.3) pawn spawned before the read
    public async Task ApplyGravDir_says_needs_UE53_only_when_both_signals_agree(int state, bool hasCmc, bool resolved)
    {
        // -4 alone is not the pre-5.3 verdict (Laufen.cpp ResolveCtx and the ReadVec3At fallback return it
        // too), and the fresh read alone reports a later instant than the set. The verdict needs both.
        var fake = new FakeDumpService
        {
            NextGravDir = new MovementVectorResult { State = state, Resolved = resolved },
            NextMovementParams = new MovementParams
            {
                HasCmc = hasCmc, GravityDirection = new MovementVectorKnob { Resolved = resolved },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ApplyGravDirCommand.ExecuteAsync(null);

        Assert.DoesNotContain("UE5.3", vm.StatusText);
    }

    /// <summary>A refusal says what it is. -10 is a hold the DLL keeps and writes again every tick, -4 a value it could
    /// not find or read or that is 0 (nothing to multiply), -1 a DLL that is not ready; none of them is "no pawn".</summary>
    [Theory]
    [InlineData(-10, "held")]
    [InlineData(-4, "is 0 right now")]
    [InlineData(-1, "not ready")]
    public async Task An_override_the_DLL_did_not_apply_says_why(int state, string says)
    {
        var live = new MovementKnob { Resolved = true };
        var fake = new FakeDumpService
        {
            NextGravDir = new MovementVectorResult { State = state, Resolved = true },
            NextMovementSet = new MovementSetResult { State = state },
            NextTimeSet = new TimeDilationSetResult { State = state },
            NextMovementParams = new MovementParams
            {
                HasCmc = true, WalkSpeed = live, Gravity = live, Jump = live,
                GravityDirection = new MovementVectorKnob { Resolved = true },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        foreach (var (name, apply) in new (string, CommunityToolkit.Mvvm.Input.IAsyncRelayCommand)[]
                 {
                     ("walk", vm.ApplyMoveSpeedCommand), ("gravity", vm.ApplyGravityCommand),
                     ("direction", vm.ApplyGravDirCommand), ("jump", vm.ForceSuperJumpOnCommand),
                     ("world", vm.ApplyWorldTimeCommand), ("player", vm.ApplyPawnTimeCommand),
                 })
        {
            await apply.ExecuteAsync(null);
            Assert.True(vm.StatusText.Contains(says), $"{name}: {vm.StatusText}");
            Assert.True(!vm.StatusText.Contains("enter gameplay") && !vm.StatusText.Contains("enter a level"),
                        $"{name}: {vm.StatusText}");
        }
    }

    [Fact]
    public async Task LocateGravDir_without_a_pawn_is_not_a_version_verdict()
    {
        // A third entrance: Locate re-reads the params and paints the right Unknown badge, and
        // must not then overwrite the status with "needs UE5.4+".
        var fake = new FakeDumpService { NextMovementParams = new MovementParams { HasCmc = false } };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.LocateGravDirInGWorldCommand.ExecuteAsync(null);

        Assert.DoesNotContain("UE5.3", vm.StatusText);
        Assert.Contains("enter gameplay", vm.StatusText);
    }

    [Fact]
    public async Task LocateGravDir_on_a_pre_UE53_engine_still_says_so()
    {
        // The control, green before and after: a CMC without a reflected GravityDirection.
        var fake = new FakeDumpService
        {
            NextMovementParams = new MovementParams
            {
                HasCmc = true, GravityDirection = new MovementVectorKnob { Resolved = false },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.LocateGravDirInGWorldCommand.ExecuteAsync(null);

        Assert.Contains("UE5.3", vm.StatusText);
    }

    // ---- [W2-MS-PROMISE] a refused apply must not promise a queued override ----

    [Fact]
    public async Task ApplyMoveSpeed_without_a_pawn_promises_nothing()
    {
        var fake = new FakeDumpService
        {
            NextMovementSet = new MovementSetResult { State = -3 },   // MR_ERR_NO_PAWN: Laufen stored nothing
            NextMovementParams = new MovementParams { HasCmc = false },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ApplyMoveSpeedCommand.ExecuteAsync(null);

        Assert.DoesNotContain("applies once", vm.StatusText);
        Assert.Contains("enter gameplay first", vm.StatusText);
    }

    [Theory]
    [InlineData(true)]    // the pawn lane
    [InlineData(false)]   // the world lane
    public async Task ApplyTime_without_its_owner_promises_nothing(bool pawnLane)
    {
        // The twin of [W2-MS-PROMISE]: Hemmung::SetDilation also returns before storing
        // anything when its owner does not resolve, so nothing is queued to "apply once" it exists.
        var fake = new FakeDumpService { NextTimeSet = new TimeDilationSetResult { State = -3 } };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await (pawnLane ? vm.ApplyPawnTimeCommand : vm.ApplyWorldTimeCommand).ExecuteAsync(null);

        Assert.DoesNotContain("applies once", vm.StatusText);
    }

    [Fact]
    public async Task ForceDebugCamera_does_nothing_when_disconnected()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 1 };
        var vm = CreateVm(fake, out _);   // not connected

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.SetDebugCameraCalls);
        Assert.Equal("Unknown", vm.DebugCameraState);
    }

    [Fact]
    public async Task Disconnect_resets_debug_camera_badge()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        Assert.Equal("ON", vm.DebugCameraState);

        vm.SetConnected(false);

        Assert.Equal("Unknown", vm.DebugCameraState);
    }

    // ── Directional teleport ───────────────────────────────────────────

    [Fact]
    public async Task TeleportRelative_passes_distance_and_mode_and_applies_pose()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 7, Y = 8, Z = 9, Yaw = 45 },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.RelativeDistance = 250;
        vm.RelativeHorizontal = false;

        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.RelativeCalls);
        Assert.Equal((250, false), fake.LastRelative);
        Assert.Equal("7.000", vm.PoseX);          // landed pose surfaced
        Assert.Contains("Teleported", vm.StatusText);
    }

    [Fact]
    public async Task TeleportRelative_does_nothing_when_disconnected()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);   // not connected

        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.RelativeCalls);
    }

    // ── Teleport to explicit coordinates ───────────────────────────────

    [Fact]
    public async Task TeleportToCoords_without_rotation_passes_xyz_only()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.CoordX = 11; vm.CoordY = 22; vm.CoordZ = 33;
        vm.CoordSetRotation = false;

        await vm.TeleportToCoordsCommand.ExecuteAsync(null);

        Assert.NotNull(fake.LastExplicit);
        Assert.Equal(11, fake.LastExplicit!.Value.X, 3);
        Assert.Equal(33, fake.LastExplicit.Value.Z, 3);
        Assert.Null(fake.LastExplicit.Value.P);   // rotation omitted
        Assert.Contains("Teleported", vm.StatusText);
    }

    [Fact]
    public async Task TeleportToCoords_with_rotation_passes_pitch()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.CoordSetRotation = true;
        vm.CoordPitch = -15;

        await vm.TeleportToCoordsCommand.ExecuteAsync(null);

        Assert.NotNull(fake.LastExplicit);
        Assert.Equal(-15, fake.LastExplicit!.Value.P!.Value, 3);
    }

    [Fact]
    public async Task FillCoordsFromCurrent_populates_coord_fields()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, X = 100, Y = 200, Z = 300, Pitch = 5, Yaw = 10, Roll = 0 },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.FillCoordsFromCurrentCommand.ExecuteAsync(null);

        Assert.Equal(100, vm.CoordX);
        Assert.Equal(300, vm.CoordZ);
        Assert.Equal(10, vm.CoordYaw);
    }

    // ── Force mouse cursor ─────────────────────────────────────────────

    [Fact]
    public async Task ForceCursorOn_calls_dll_and_sets_badge()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceCursorOnCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SetCursorCalls);
        Assert.True(fake.LastSetCursorShow);
        Assert.Equal("ON", vm.MouseCursorState);
    }

    [Fact]
    public async Task ForceCursorOff_sends_hide_and_sets_badge()
    {
        var fake = new FakeDumpService { NextCursorState = 0 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        await vm.ForceCursorOffCommand.ExecuteAsync(null);

        Assert.False(fake.LastSetCursorShow);
        Assert.Equal("OFF", vm.MouseCursorState);
    }

    [Fact]
    public async Task RefreshCursor_reads_live_state()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        // Connect PRIMES every badge the disconnect branch resets, the cursor
        // included ([BADGEPRIME]), so wait for that and start the count from
        // zero. Asserting ">= 1" instead would hide the duplicate call this test
        // exists to catch.
        await vm.ConnectPrime;
        int before = fake.GetCursorCalls;

        await vm.RefreshCursorCommand.ExecuteAsync(null);

        Assert.Equal(before + 1, fake.GetCursorCalls);
        Assert.Equal("ON", vm.MouseCursorState);
    }

    [Fact]
    public async Task Disconnect_resets_cursor_badge()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ForceCursorOnCommand.ExecuteAsync(null);
        Assert.Equal("ON", vm.MouseCursorState);

        vm.SetConnected(false);

        Assert.Equal("Unknown", vm.MouseCursorState);
    }

    // ── Startup hotkey-conflict surfacing ──────────────────────────────

    [Fact]
    public void Saved_hotkey_taken_at_startup_is_flagged_not_silently_dropped()
    {
        var platform = new FakePlatform();
        // Pre-seed a saved binding so the ctor's LoadAndRegisterHotkeys tries it.
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["save0"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x74 /*F5*/),
        });

        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: new FailingHotkeyService());

        var row = vm.HotkeyRows.First(r => r.ActionId == "save0");
        Assert.True(row.Conflicted);              // flagged, not dropped
        Assert.True(row.HasBinding);              // label still shown
        Assert.Contains("⚠", row.DisplayLabel);
        Assert.True(vm.HasHotkeyWarning);         // top banner is set
    }

    [Fact]
    public void Clearing_a_conflicted_hotkey_clears_the_warning()
    {
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["save0"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x74),
        });
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: new FailingHotkeyService());
        var row = vm.HotkeyRows.First(r => r.ActionId == "save0");
        Assert.True(vm.HasHotkeyWarning);

        vm.ClearHotkeyCommand.Execute(row);

        Assert.False(row.Conflicted);
        Assert.False(row.HasBinding);
        Assert.False(vm.HasHotkeyWarning);
    }

    [Fact]
    public void A_combo_taken_at_startup_stays_saved_when_another_row_is_rebound_or_cleared()
    {
        // A combo another app holds this launch may be free the next: the row keeps it, flagged, and so must the file.
        // Every re-bind or clear of ANY row rewrites the file from the persisted set, so a combo left out of that set
        // would be erased by the first one.
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["recall2"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x75),   // Ctrl+F6
        });
        var hk = new OsHotkeyService();
        hk.Taken.Add((HotkeyModifiers.Control, 0x75));   // held by another app this launch
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hk);
        var recall2 = vm.HotkeyRows.First(r => r.ActionId == "recall2");
        Assert.True(recall2.Conflicted);

        var save0 = BindSave0ToF5(vm);
        Assert.Equal(new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x75),
            new TeleportHotkeyStore(platform).Load().GetValueOrDefault("recall2"));
        vm.ClearHotkeyCommand.Execute(save0);

        var saved = new TeleportHotkeyStore(platform).Load();
        Assert.Equal(new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x75), saved.GetValueOrDefault("recall2"));
        Assert.False(saved.ContainsKey("save0"));
        Assert.True(recall2.Conflicted);                  // still flagged: nothing has registered it
        Assert.Equal("Ctrl+F6", recall2.Label);
    }

    /// <summary>The banner says to free the combo and reconnect: so a connect tries the refused ones again, and only
    /// those.</summary>
    [Fact]
    public void A_combo_taken_at_startup_is_tried_again_on_a_connect()
    {
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["save0"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x74),
            ["recall2"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x75),
            ["recall1"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x76),
            ["fly_toggle"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x78),
        });
        var hk = new OsHotkeyService();
        hk.Taken.Add((HotkeyModifiers.Control, 0x75));
        hk.Taken.Add((HotkeyModifiers.Control, 0x76));
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hk, experimentalGate: new FakeExperimentalGate(enabled: false));
        var freed = vm.HotkeyRows.First(r => r.ActionId == "recall2");
        var held = vm.HotkeyRows.First(r => r.ActionId == "recall1");
        Assert.True(freed.Conflicted && held.Conflicted);

        hk.Taken.Remove((HotkeyModifiers.Control, 0x75));  // the other app let one of them go
        vm.SetConnected(true);
        vm.SetConnected(true);                             // the main window says it twice for one connect

        Assert.Equal(new[] { (HotkeyModifiers.Control, 0x74u), (HotkeyModifiers.Control, 0x75u) }, hk.Live);
        Assert.False(freed.Conflicted);
        Assert.True(held.Conflicted);
        Assert.Contains(held.DisplayName, vm.HotkeyWarning);
        Assert.DoesNotContain(freed.DisplayName, vm.HotkeyWarning);
    }

    [Fact]
    public async Task An_experimental_combo_taken_at_startup_is_tried_again_when_the_box_is_ticked_again()
    {
        // Ticking the box registers the experimental rows' saved combos; one taken at startup is a saved combo too.
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["foreground_off"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x75),   // Ctrl+F6
        });
        var hk = new OsHotkeyService();
        hk.Taken.Add((HotkeyModifiers.Control, 0x75));
        var gate = new FakeExperimentalGate(enabled: true);
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hk, experimentalGate: gate);
        var row = vm.ExperimentalHotkeyRows.First(r => r.ActionId == "foreground_off");
        Assert.True(row.Conflicted);

        gate.IsEnabled = false;
        await vm.ExperimentalTeardown;
        hk.Taken.Clear();                                 // the other app let it go
        gate.IsEnabled = true;

        Assert.Equal(new[] { (HotkeyModifiers.Control, 0x75u) }, hk.Live);
        Assert.False(row.Conflicted);
        Assert.Equal("Ctrl+F6", row.Label);
    }

    // ── Experimental gating (Keep Foreground / Fly / Standalone trainer) ──

    [Fact]
    public void Experimental_feature_hotkeys_live_in_their_own_collection()
    {
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: new FakeHotkeyService());

        // The three trainer-flavoured hotkeys moved out of the main card…
        foreach (var id in new[] { "foreground_on", "foreground_off", "fly_toggle" })
        {
            Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == id);
            Assert.DoesNotContain(vm.HotkeyRows, r => r.ActionId == id);
        }
        // …while the ordinary ones stay in the main card.
        Assert.Contains(vm.HotkeyRows, r => r.ActionId == "save0");
        Assert.DoesNotContain(vm.ExperimentalHotkeyRows, r => r.ActionId == "save0");
    }

    [Fact]
    public void Experimental_disabled_hides_cards_and_hotkey_card()
    {
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: new FakeHotkeyService(),
            experimentalGate: new FakeExperimentalGate(enabled: false));

        Assert.False(vm.ExperimentalEnabled);       // feature cards hidden
        Assert.False(vm.ShowExperimentalHotkeys);   // hotkey card hidden
    }

    [Fact]
    public void Experimental_enabled_shows_cards_and_hotkey_card_when_hotkeys_available()
    {
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: new FakeHotkeyService(),
            experimentalGate: new FakeExperimentalGate(enabled: true));

        Assert.True(vm.ExperimentalEnabled);
        Assert.True(vm.ShowExperimentalHotkeys);
    }

    [Fact]
    public void Experimental_hotkey_card_stays_hidden_without_a_hotkey_service()
    {
        // Enabled gate but no hotkey service (headless) → cards show, hotkey card doesn't.
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: null,
            experimentalGate: new FakeExperimentalGate(enabled: true));

        Assert.True(vm.ExperimentalEnabled);
        Assert.False(vm.ShowExperimentalHotkeys);   // needs CanBindCursorHotkey too
    }

    [Fact]
    public void Toggling_gate_raises_property_changed_for_visibility()
    {
        var gate = new FakeExperimentalGate(enabled: false);
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: new FakeHotkeyService(),
            experimentalGate: gate);
        var raised = new List<string>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName ?? "");

        gate.IsEnabled = true;

        Assert.Contains(nameof(vm.ExperimentalEnabled), raised);
        Assert.Contains(nameof(vm.ShowExperimentalHotkeys), raised);
        Assert.True(vm.ShowExperimentalHotkeys);
    }

    [Fact]
    public void Experimental_hotkey_not_registered_while_gate_off_but_combo_still_shown()
    {
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["fly_toggle"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x77 /*F8*/),
        });
        var hotkeys = new FakeHotkeyService();

        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hotkeys, experimentalGate: new FakeExperimentalGate(enabled: false));

        // Gate off → the combo is NOT grabbed globally…
        Assert.DoesNotContain(hotkeys.Registered, r => r.Vk == 0x77);
        // …but the saved combo still shows in the (hidden) row so it isn't lost.
        var row = vm.ExperimentalHotkeyRows.First(r => r.ActionId == "fly_toggle");
        Assert.True(row.HasBinding);
    }

    [Fact]
    public void Experimental_hotkey_registered_when_gate_on_at_startup()
    {
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["fly_toggle"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x77 /*F8*/),
        });
        var hotkeys = new FakeHotkeyService();

        _ = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hotkeys, experimentalGate: new FakeExperimentalGate(enabled: true));

        Assert.Contains(hotkeys.Registered, r => r.Vk == 0x77);
    }

    [Fact]
    public void Enabling_gate_registers_experimental_hotkey_that_was_gated_off()
    {
        var platform = new FakePlatform();
        new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
        {
            ["fly_toggle"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x77 /*F8*/),
        });
        var hotkeys = new FakeHotkeyService();
        var gate = new FakeExperimentalGate(enabled: false);
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), platform,
            aobMaker: null, globalHotkeys: hotkeys, experimentalGate: gate);
        Assert.DoesNotContain(hotkeys.Registered, r => r.Vk == 0x77);

        gate.IsEnabled = true;   // user ticks the opt-in

        Assert.Contains(hotkeys.Registered, r => r.Vk == 0x77);
    }

    // ── See-through occluders (Schlacht) ──

    [Fact]
    public async Task ApplySeeThrough_enables_and_reflects_active_state()
    {
        var fake = new FakeDumpService { NextSeeThroughStatus = new() { Active = true, HasTarget = true, HiddenCount = 2, PierceCount = 3 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.SeeThroughPierce = 3;

        await vm.ApplySeeThroughCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SeeThroughSetCalls);
        Assert.True(fake.LastSeeThroughEnable);
        Assert.Equal(3, fake.LastSeeThroughCount);   // pierce depth threaded through
        Assert.Equal("ON", vm.SeeThroughState);
    }

    // The DLL refuses to enable See-through when the game-thread hook is down,
    // because its ~10 Hz tracing invokes would otherwise run off the game thread.
    // Nothing visibly happens on a refusal, so the card MUST say why — and must say
    // it is retryable, since a MinHook trampoline-allocation failure is a VM-layout
    // accident, not a property of the game.
    [Fact]
    public async Task ApplySeeThrough_refused_for_no_hook_explains_and_offers_a_retry()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, Code = -5, State = -5, HookActive = false }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplySeeThroughCommand.ExecuteAsync(null);

        Assert.Equal("Unavailable", vm.SeeThroughState);
        Assert.Contains("Game-thread hook unavailable", vm.SeeThroughCurrentText);
        Assert.Contains("retry", vm.SeeThroughCurrentText, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("retry", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // Once the hook comes back, a Refresh must CLEAR the warning rather than leave
    // the card looking broken — the recovery half of "reflect failure/restore".
    [Fact]
    public async Task RefreshSeeThrough_after_the_hook_recovers_drops_the_warning()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, Code = -5, State = -5, HookActive = false }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.ApplySeeThroughCommand.ExecuteAsync(null);
        Assert.Equal("Unavailable", vm.SeeThroughState);

        // Hook recovered on a later attempt; the stale refusal code is still there.
        fake.NextSeeThroughStatus = new() { Active = false, Code = -5, HookActive = true };
        await vm.RefreshSeeThroughCommand.ExecuteAsync(null);

        Assert.Equal("OFF", vm.SeeThroughState);
        Assert.DoesNotContain("hook", vm.SeeThroughCurrentText, StringComparison.OrdinalIgnoreCase);
    }

    // A fresh session has never invoked anything, so the hook is legitimately not
    // installed yet. That must NOT read as a failure.
    [Fact]
    public async Task Lazy_hook_not_yet_installed_is_not_reported_as_unavailable()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, Code = 0, HookActive = false }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshSeeThroughCommand.ExecuteAsync(null);

        Assert.Equal("OFF", vm.SeeThroughState);
        Assert.DoesNotContain("hook", vm.SeeThroughCurrentText, StringComparison.OrdinalIgnoreCase);
    }

    // Disabling while the game thread is paused CANNOT un-hide; the DLL keeps the
    // record and reports the leftover in HiddenCount. Clicking in the UI backgrounds
    // the game, which is exactly when this fires, so reporting only "OFF" would leave
    // an actor invisible with no hint why.
    [Fact]
    public async Task ResetSeeThrough_with_actors_left_hidden_says_so_and_how_to_recover()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, HiddenCount = 1 }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ResetSeeThroughCommand.ExecuteAsync(null);

        Assert.Equal("OFF", vm.SeeThroughState);
        Assert.Contains("still hidden", vm.StatusText);
        Assert.Contains("still hidden", vm.SeeThroughCurrentText);
        // Recovery is AUTOMATIC (the DLL waits for the game thread), so the message
        // must say that rather than hand the user a chore -- and it points at the
        // feature that avoids the situation entirely.
        Assert.Contains("automatically", vm.StatusText);
        Assert.Contains("Keep Foreground", vm.StatusText);
        Assert.Contains("Keep Foreground", vm.SeeThroughCurrentText);
    }

    // [P1-SEETHRU-NOPRODUCER] A build without LineTraceSingle or SetActorHiddenInGame can hide nothing, so the DLL
    // refuses at enable (-3). The card must say so -- and, unlike the hook refusal, offer no retry: it is the build.
    [Fact]
    public async Task ApplySeeThrough_refused_for_missing_producers_says_the_build_cannot()
    {
        var fake = new FakeDumpService { NextSeeThroughStatus = new() { Active = false, Code = -3, State = -3 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplySeeThroughCommand.ExecuteAsync(null);

        Assert.Equal("Unavailable", vm.SeeThroughState);
        Assert.Contains("SetActorHiddenInGame", vm.SeeThroughCurrentText);
        Assert.DoesNotContain("retry", vm.SeeThroughCurrentText, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("cannot hide", vm.StatusText);
    }

    // [P1-SEETHRU-GIVEUP] After the restore window the DLL gives up, and "click back and they reappear" is then false.
    [Fact]
    public async Task RefreshSeeThrough_after_the_restore_gave_up_names_the_real_remedy()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, HiddenCount = 1, RestoreAbandoned = true }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshSeeThroughCommand.ExecuteAsync(null);

        Assert.Contains("gave up", vm.SeeThroughCurrentText);
        Assert.Contains("on and off again", vm.SeeThroughCurrentText);
        Assert.DoesNotContain("Click back into the game", vm.SeeThroughCurrentText);
    }

    [Fact]
    public async Task RefreshSeeThrough_while_the_restore_still_waits_keeps_the_promise()
    {
        var fake = new FakeDumpService
        {
            NextSeeThroughStatus = new() { Active = false, HiddenCount = 1, RestorePending = true }
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshSeeThroughCommand.ExecuteAsync(null);

        Assert.Contains("Click back into the game", vm.SeeThroughCurrentText);
    }

    [Fact]
    public async Task Changing_pierce_depth_while_active_pushes_it_live()
    {
        var fake = new FakeDumpService { NextSeeThroughStatus = new() { Active = true, HasTarget = true } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.ApplySeeThroughCommand.ExecuteAsync(null);   // now active
        int callsBefore = fake.SeeThroughSetCalls;

        vm.SeeThroughPierce = 4;                              // live change

        Assert.True(fake.SeeThroughSetCalls > callsBefore);   // pushed
        Assert.Equal(4, fake.LastSeeThroughCount);
        Assert.Null(fake.LastSeeThroughEnable);               // config-only (no enable field)
    }

    [Fact]
    public async Task ResetSeeThrough_disables_and_reflects_off_state()
    {
        var fake = new FakeDumpService { NextSeeThroughStatus = new() { Active = false } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ResetSeeThroughCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.SeeThroughSetCalls);
        Assert.False(fake.LastSeeThroughEnable);
        Assert.Equal("OFF", vm.SeeThroughState);
    }

    [Fact]
    public void SeeThrough_hotkey_is_experimental_and_in_its_own_collection()
    {
        var vm = CreateVm(new FakeDumpService(), out _, hotkeys: new FakeHotkeyService());
        Assert.Contains(vm.ExperimentalHotkeyRows, r => r.ActionId == "seethrough_toggle");
        Assert.DoesNotContain(vm.HotkeyRows, r => r.ActionId == "seethrough_toggle");
    }

    [Fact]
    public async Task RecallLast_calls_dll_and_reports_success()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = 0, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RecallLastCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.RecallLastCalls);
        Assert.Contains("last position", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task RecallLast_empty_slot_explains_auto_save()
    {
        var fake = new FakeDumpService { NextResult = new() { Code = TeleportCodes.EmptyMarker } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RecallLastCommand.ExecuteAsync(null);

        Assert.Contains("auto-save", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public void SetConnected_routes_last_sentinel_to_last_display()
    {
        var fake = new FakeDumpService
        {
            NextMarkers = new()
            {
                new() { Slot = 0, Valid = false },
                new() { Slot = 1, Valid = false },
                new() { Slot = 2, Valid = false },
                // slot -1 = system "last" sentinel (Fern get_markers).
                new() { Slot = -1, Valid = true, X = 12, Y = 3, Z = 80, Map = "World1" },
            },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);

        Assert.True(vm.LastValid);
        Assert.True(vm.CanRecallLast);
        Assert.Contains("World1", vm.LastSummary);
        // The sentinel must not leak into the 3 real marker rows.
        Assert.Equal(3, vm.Markers.Count);
        Assert.All(vm.Markers, m => Assert.False(m.Valid));
    }

    [Fact]
    public void Capture_assigns_combo_and_registers_global_hotkey()
    {
        var hk = new FakeHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out _, hk);
        var row = vm.HotkeyRows.First(r => r.ActionId == "save0");

        vm.BeginCaptureCommand.Execute(row);
        Assert.True(vm.IsCapturingHotkey);

        // Hold Ctrl, press F7 → Ctrl+F7 (Win32 MOD_CONTROL=2, VK_F7=0x76).
        bool handled = vm.ApplyCapturedKey(Avalonia.Input.Key.F7, Avalonia.Input.KeyModifiers.Control);

        Assert.True(handled);
        Assert.False(vm.IsCapturingHotkey);
        Assert.Equal("Ctrl+F7", row.Label);
        Assert.Contains(hk.Registered, x => x.Mods == 2 && x.Vk == 0x76 && x.Label == "Ctrl+F7");
    }

    [Fact]
    public void Capture_modifier_only_key_keeps_listening()
    {
        var vm = CreateVm(new FakeDumpService(), out _, new FakeHotkeyService());
        var row = vm.HotkeyRows.First();
        vm.BeginCaptureCommand.Execute(row);

        // LeftCtrl alone is not a bindable key → not handled, still capturing.
        bool handled = vm.ApplyCapturedKey(Avalonia.Input.Key.LeftCtrl, Avalonia.Input.KeyModifiers.Control);
        Assert.False(handled);
        Assert.True(vm.IsCapturingHotkey);
    }

    [Fact]
    public void BeginCapture_toggles_off_when_clicked_again()
    {
        var vm = CreateVm(new FakeDumpService(), out _, new FakeHotkeyService());
        var row = vm.HotkeyRows.First();

        vm.BeginCaptureCommand.Execute(row);   // start
        Assert.True(vm.IsCapturingHotkey);
        Assert.Equal("Cancel", row.CaptureButtonText);

        vm.BeginCaptureCommand.Execute(row);   // click "Cancel" → abort
        Assert.False(vm.IsCapturingHotkey);
        Assert.Equal("Set", row.CaptureButtonText);
        Assert.False(row.HasBinding);
    }

    [Fact]
    public void Capture_escape_cancels()
    {
        var vm = CreateVm(new FakeDumpService(), out _, new FakeHotkeyService());
        var row = vm.HotkeyRows.First();
        vm.BeginCaptureCommand.Execute(row);

        bool handled = vm.ApplyCapturedKey(Avalonia.Input.Key.Escape, Avalonia.Input.KeyModifiers.None);
        Assert.True(handled);
        Assert.False(vm.IsCapturingHotkey);
        Assert.False(row.HasBinding);
    }

    [Fact]
    public void Clear_hotkey_removes_binding()
    {
        var vm = CreateVm(new FakeDumpService(), out _, new FakeHotkeyService());
        var row = vm.HotkeyRows.First();
        vm.BeginCaptureCommand.Execute(row);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F5, Avalonia.Input.KeyModifiers.None);
        Assert.True(row.HasBinding);

        vm.ClearHotkeyCommand.Execute(row);
        Assert.False(row.HasBinding);
    }

    // ── [HOTKEY-REBIND-DEAD] a re-bind the OS refuses leaves the row's hotkey as it was ──

    /// <summary>F5 bound to save0 through the capture, as a user binds it: VK_F5 0x74, no modifier.</summary>
    private static TeleportHotkeyRow BindSave0ToF5(TeleportViewModel vm)
    {
        var row = vm.HotkeyRows.First(r => r.ActionId == "save0");
        vm.BeginCaptureCommand.Execute(row);
        Assert.True(vm.ApplyCapturedKey(Avalonia.Input.Key.F5, Avalonia.Input.KeyModifiers.None));
        Assert.Equal("F5", row.Label);
        return row;
    }

    [Fact]
    public void Rebinding_to_a_combo_another_app_holds_keeps_the_old_hotkey_live()
    {
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out var platform, hk);
        var row = BindSave0ToF5(vm);
        hk.Taken.Add((HotkeyModifiers.Control, 0x76));   // Ctrl+F7, held by another app

        vm.BeginCaptureCommand.Execute(row);
        bool handled = vm.ApplyCapturedKey(Avalonia.Input.Key.F7, Avalonia.Input.KeyModifiers.Control);

        Assert.True(handled);
        Assert.False(vm.IsCapturingHotkey);
        Assert.Equal(new[] { (0u, 0x74u) }, hk.Live);    // F5 still registered: the row's key still fires
        Assert.Equal("F5", row.Label);
        Assert.False(row.Conflicted);
        Assert.False(vm.HasHotkeyWarning);
        Assert.Contains("'Ctrl+F7' is already in use by another app", vm.StatusText);
        Assert.Contains("keeps F5", vm.StatusText);
        Assert.Equal(new TeleportHotkeyBinding(0, 0x74), new TeleportHotkeyStore(platform).Load()["save0"]);
    }

    [Fact]
    public void Rebinding_to_a_combo_another_row_holds_keeps_both_rows_live()
    {
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out _, hk);
        BindSave0ToF5(vm);
        var recall = vm.HotkeyRows.First(r => r.ActionId == "recall0");
        vm.BeginCaptureCommand.Execute(recall);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F6, Avalonia.Input.KeyModifiers.None);

        vm.BeginCaptureCommand.Execute(recall);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F5, Avalonia.Input.KeyModifiers.None);   // save0's combo

        Assert.Equal(new[] { (0u, 0x74u), (0u, 0x75u) }, hk.Live.OrderBy(c => c.Vk));
        Assert.Equal("F6", recall.Label);
        Assert.False(recall.Conflicted);
        // The holder is ours, so say which row it is: "another app" sends the user hunting for a program that is not
        // there.
        Assert.Contains("'F5' is already bound to 'Save marker 1'", vm.StatusText);
        Assert.Contains("'Recall marker 1' keeps F6", vm.StatusText);
        Assert.DoesNotContain("another app", vm.StatusText);
    }

    [Fact]
    public void Rebinding_to_the_cursor_hotkeys_combo_names_the_cursor_hotkey()
    {
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out _, hk);
        vm.CursorHotkeyEnabled = true;                      // claims Ctrl+F8
        Assert.Equal("Ctrl+F8", vm.CursorHotkeyLabel);
        var row = BindSave0ToF5(vm);

        vm.BeginCaptureCommand.Execute(row);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F8, Avalonia.Input.KeyModifiers.Control);

        Assert.Equal("F5", row.Label);
        Assert.Contains("'Ctrl+F8' is the cursor-teleport hotkey", vm.StatusText);
        Assert.Contains("keeps F5", vm.StatusText);
        Assert.DoesNotContain("another app", vm.StatusText);

        // The cursor hotkey being on does not make it the holder of every refused combo.
        hk.Taken.Add((HotkeyModifiers.Control, 0x76));     // Ctrl+F7, held by another app
        vm.BeginCaptureCommand.Execute(row);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F7, Avalonia.Input.KeyModifiers.Control);
        Assert.Contains("'Ctrl+F7' is already in use by another app", vm.StatusText);
    }

    [Fact]
    public void Rebinding_a_row_to_the_combo_it_holds_keeps_it_live()
    {
        // RegisterHotKey refuses a combo already registered, ours included: trying it again before the row's own
        // registration is let go would always fail.
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out _, hk);
        var row = BindSave0ToF5(vm);

        vm.BeginCaptureCommand.Execute(row);
        bool handled = vm.ApplyCapturedKey(Avalonia.Input.Key.F5, Avalonia.Input.KeyModifiers.None);

        Assert.True(handled);
        Assert.Equal(new[] { (0u, 0x74u) }, hk.Live);
        Assert.Equal("F5", row.Label);
        Assert.False(row.Conflicted);
        Assert.Contains("bound to F5", vm.StatusText);
    }

    [Fact]
    public void Rebinding_to_a_free_combo_releases_the_old_one()
    {
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out var platform, hk);
        var row = BindSave0ToF5(vm);

        vm.BeginCaptureCommand.Execute(row);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F7, Avalonia.Input.KeyModifiers.Control);

        Assert.Equal(new[] { (HotkeyModifiers.Control, 0x76u) }, hk.Live);
        Assert.Equal("Ctrl+F7", row.Label);
        Assert.Equal(new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x76),
            new TeleportHotkeyStore(platform).Load()["save0"]);
    }

    [Fact]
    public void Rebinding_to_the_same_key_with_a_modifier_is_a_new_combo()
    {
        // The combo the row already holds is kept as it is; the same key under other modifiers is not that combo, and
        // must be claimed like any other -- or the row would show and save Ctrl+F5 while F5 stayed the live key.
        var hk = new OsHotkeyService();
        var vm = CreateVm(new FakeDumpService(), out var platform, hk);
        var row = BindSave0ToF5(vm);

        vm.BeginCaptureCommand.Execute(row);
        vm.ApplyCapturedKey(Avalonia.Input.Key.F5, Avalonia.Input.KeyModifiers.Control);

        Assert.Equal(new[] { (HotkeyModifiers.Control, 0x74u) }, hk.Live);
        Assert.Equal("Ctrl+F5", row.Label);
        Assert.Equal(new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x74),
            new TeleportHotkeyStore(platform).Load()["save0"]);
    }

    [Fact]
    public async Task Operations_noop_when_disconnected()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake, out _);
        // not connected
        await vm.RefreshPoseCommand.ExecuteAsync(null);
        await vm.SaveMarkerCommand.ExecuteAsync(0);
        await vm.TeleportToCursorCommand.ExecuteAsync(null);

        Assert.Equal(0, fake.GetPoseCalls);
        Assert.Equal(0, fake.SaveCalls);
        Assert.Equal(0, fake.CursorCalls);
    }

    [Fact]
    public void Disconnect_turns_off_auto_refresh()
    {
        var vm = CreateVm(new FakeDumpService(), out _);
        vm.SetConnected(true);
        vm.AutoRefresh = true;
        vm.SetConnected(false);
        Assert.False(vm.AutoRefresh);
        Assert.False(vm.IsConnected);
    }

    [Fact]
    public async Task Disconnect_clears_pov_display()
    {
        var fake = new FakeDumpService
        {
            NextPov = new() { Code = 0, CamZ = 100, Fov = 90, HasPawn = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.GetPovCommand.ExecuteAsync(null);
        Assert.Equal("100.000", vm.PovZ);   // populated

        vm.SetConnected(false);
        Assert.Equal("—", vm.PovZ);          // cleared on disconnect
        Assert.Equal("—", vm.PovFov);
        Assert.Equal("", vm.PovSource);
        Assert.Equal("", vm.PovDelta);
    }

    // ── Velocity / acceleration readout + Locate in GWorld ─────────────

    [Fact]
    public async Task RefreshPose_populates_velocity_when_movement_present()
    {
        var fake = new FakeDumpService
        {
            NextPose = new()
            {
                Code = 0, X = 1, Y = 2, Z = 3, Map = "W", Source = "raw",
                PawnAddr = "0x1234", HasMovement = true,
                VelX = 100, VelY = 0, VelZ = -50, Speed = 111.8,
                AccX = 10, AccY = 20, AccZ = 0,
            },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Equal("100.0", vm.VelX);
        Assert.Equal("-50.0", vm.VelZ);
        Assert.Equal("10.0", vm.AccX);
        Assert.Contains("cm/s", vm.Speed);
        Assert.Equal("", vm.MovementNote);            // available → no note
        Assert.Equal("0x1234", vm.PawnAddrDisplay);
    }

    [Fact]
    public async Task RefreshPose_marks_velocity_unavailable_without_movement()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, PawnAddr = "0xABC", HasMovement = false },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Equal("—", vm.VelX);
        Assert.Equal("—", vm.Speed);
        Assert.Equal("—", vm.AccZ);
        Assert.Contains("unavailable", vm.MovementNote, StringComparison.OrdinalIgnoreCase);
        Assert.Equal("0xABC", vm.PawnAddrDisplay);    // pawn addr still shown
    }

    [Fact]
    public async Task RefreshPose_error_clears_velocity_and_pawn()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, PawnAddr = "0xAAA", HasMovement = true, VelX = 5, Speed = 5 },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseCommand.ExecuteAsync(null);
        Assert.Equal("5.0", vm.VelX);                 // populated
        Assert.Equal("0xAAA", vm.PawnAddrDisplay);

        fake.NextPose = new() { Code = TeleportCodes.NoPawn };
        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Equal("—", vm.VelX);                   // cleared on error
        Assert.Equal("", vm.PawnAddrDisplay);
        Assert.Equal("", vm.MovementNote);
    }

    [Fact]
    public async Task LocateCurrentPose_fires_event_with_pawn_addr()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, PawnAddr = "0xDEAD", HasMovement = true },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        string? located = null;
        vm.LocateInGWorld += a => located = a;

        await vm.LocateCurrentPoseInGWorldCommand.ExecuteAsync(null);

        Assert.Equal("0xDEAD", located);
        Assert.Equal(1, fake.GetPoseCalls);           // reads a fresh pose first
        Assert.Equal("0xDEAD", vm.PawnAddrDisplay);   // display updated too
    }

    [Fact]
    public async Task LocateCurrentPose_no_pawn_addr_does_not_fire()
    {
        var fake = new FakeDumpService
        {
            NextPose = new() { Code = 0, PawnAddr = "0x0" },   // unresolved pawn
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        bool fired = false;
        vm.LocateInGWorld += _ => fired = true;

        await vm.LocateCurrentPoseInGWorldCommand.ExecuteAsync(null);

        Assert.False(fired);
        Assert.Contains("no pawn", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task LocatePosition_fires_value_event_with_root_component_and_offset()
    {
        var fake = new FakeDumpService
        {
            NextPose = new()
            {
                Code = 0, PawnAddr = "0xDEAD",
                LocOwnerAddr = "0xR007", LocFieldOffset = 0x140, LocFieldName = "RelativeLocation",
            },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        (string owner, int off, string name)? got = null;
        vm.LocateValueInGWorld += (o, f, n) => got = (o, f, n);

        await vm.LocatePositionInGWorldCommand.ExecuteAsync(null);

        Assert.NotNull(got);
        Assert.Equal("0xR007", got!.Value.owner);
        Assert.Equal(0x140, got.Value.off);
        Assert.Equal("RelativeLocation", got.Value.name);
        Assert.Equal(1, fake.GetPoseCalls);   // reads a fresh pose first
    }

    [Fact]
    public async Task LocateVelocity_fires_value_event_with_movement_component_and_offset()
    {
        var fake = new FakeDumpService
        {
            NextPose = new()
            {
                Code = 0, PawnAddr = "0xDEAD", HasMovement = true,
                VelOwnerAddr = "0xCMC0", VelFieldOffset = 0x16C, VelFieldName = "Velocity",
            },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        (string owner, int off, string name)? got = null;
        vm.LocateValueInGWorld += (o, f, n) => got = (o, f, n);

        await vm.LocateVelocityInGWorldCommand.ExecuteAsync(null);

        Assert.NotNull(got);
        Assert.Equal("0xCMC0", got!.Value.owner);
        Assert.Equal(0x16C, got.Value.off);
        Assert.Equal("Velocity", got.Value.name);
    }

    [Fact]
    public async Task LocateVelocity_no_movement_does_not_fire()
    {
        var fake = new FakeDumpService
        {
            // Pawn resolved but no CharacterMovement → no velocity vector to locate.
            NextPose = new() { Code = 0, PawnAddr = "0xDEAD", HasMovement = false },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        bool fired = false;
        vm.LocateValueInGWorld += (_, _, _) => fired = true;

        await vm.LocateVelocityInGWorldCommand.ExecuteAsync(null);

        Assert.False(fired);
        Assert.Contains("velocity", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task LocatePosition_no_loc_addr_does_not_fire()
    {
        var fake = new FakeDumpService
        {
            // Old DLL / unresolved owner → loc owner address missing.
            NextPose = new() { Code = 0, PawnAddr = "0xDEAD", LocOwnerAddr = "" },
        };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        bool fired = false;
        vm.LocateValueInGWorld += (_, _, _) => fired = true;

        await vm.LocatePositionInGWorldCommand.ExecuteAsync(null);

        Assert.False(fired);
        Assert.Contains("position", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public void TeleportPose_HasLocAddr_HasVelAddr_reject_null_and_zero()
    {
        Assert.False(new TeleportPose { LocOwnerAddr = "" }.HasLocAddr);
        Assert.False(new TeleportPose { LocOwnerAddr = "0x0" }.HasLocAddr);
        Assert.True(new TeleportPose { LocOwnerAddr = "0x7FF00010" }.HasLocAddr);
        Assert.False(new TeleportPose { VelOwnerAddr = "0X0" }.HasVelAddr);
        Assert.True(new TeleportPose { VelOwnerAddr = "0x7FF00020" }.HasVelAddr);
    }

    [Fact]
    public async Task LocateCurrentPose_error_code_shows_hint_without_firing()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = TeleportCodes.NoPawn } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        bool fired = false;
        vm.LocateInGWorld += _ => fired = true;

        await vm.LocateCurrentPoseInGWorldCommand.ExecuteAsync(null);

        Assert.False(fired);
        Assert.Contains("pawn", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task LocateCurrentPose_noop_when_disconnected()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, PawnAddr = "0x1" } };
        var vm = CreateVm(fake, out _);   // not connected
        bool fired = false;
        vm.LocateInGWorld += _ => fired = true;

        await vm.LocateCurrentPoseInGWorldCommand.ExecuteAsync(null);

        Assert.False(fired);
        Assert.Equal(0, fake.GetPoseCalls);
    }

    [Fact]
    public void TeleportPose_HasPawnAddr_rejects_null_and_zero()
    {
        Assert.False(new TeleportPose { PawnAddr = "" }.HasPawnAddr);
        Assert.False(new TeleportPose { PawnAddr = "0x0" }.HasPawnAddr);
        Assert.False(new TeleportPose { PawnAddr = "0X0" }.HasPawnAddr);
        Assert.True(new TeleportPose { PawnAddr = "0x7FF00010" }.HasPawnAddr);
    }

    // ── Coordinate Library: experimental gating + pending-import lifecycle ──

    [Fact]
    public void CoordLibrary_card_is_hidden_until_the_experimental_gate_is_on()
    {
        // The card binds IsVisible to ExperimentalEnabled: it writes the pawn
        // position live and emits CE scripts that do the same.
        var gate = new FakeExperimentalGate(enabled: false);
        var vm = CreateVm(new FakeDumpService(), out _, experimentalGate: gate);

        Assert.False(vm.ExperimentalEnabled);

        gate.IsEnabled = true;
        Assert.True(vm.ExperimentalEnabled);
    }

    [Fact]
    public void CoordLibrary_pending_import_is_cancelled_when_the_gate_is_switched_off()
    {
        // A previewed-but-unapplied import must not survive behind a hidden card,
        // where the user can neither see it nor cancel it.
        var gate = new FakeExperimentalGate(enabled: true);
        var vm = CreateVm(new FakeDumpService(), out _, experimentalGate: gate);

        vm.BuildImportPreview(
            CoordCsvCodec.Parse("label,map,x,y,z\nChest 1,Map01,1,2,3\n"), "test.csv");
        Assert.True(vm.HasPendingCoordImport);

        gate.IsEnabled = false;

        Assert.False(vm.HasPendingCoordImport);
        Assert.Equal("", vm.CoordImportPreview);
    }

    [Fact]
    public void CoordLibrary_pending_import_is_dropped_when_the_game_changes()
    {
        // The diff is computed against the PREVIOUS game's library, so applying it
        // after a game switch would write those rows into the new game's file. This
        // fires even while the card is hidden, so the stale preview is invisible.
        var vm = CreateVm(new FakeDumpService(), out _,
                          experimentalGate: new FakeExperimentalGate(enabled: true));

        vm.BuildImportPreview(
            CoordCsvCodec.Parse("label,map,x,y,z\nChest 1,Map01,1,2,3\n"), "test.csv");
        Assert.True(vm.HasPendingCoordImport);

        vm.LoadCoordLibraryForGame("OtherGame-Win64-Shipping.exe");

        Assert.False(vm.HasPendingCoordImport);
    }

    // ---- [W2-TPREL-MAP] an absent map is not an empty map ----
    //
    // teleport_relative's reply carries no `map` key. Read as "", ApplyPose would write "" over the
    // known map: every library row re-flagged as another map's, the summary reading "you are on ''",
    // and "Add from fields" persisting map = "" -- which then matches no map ever again.

    [Fact]
    public async Task ParsePose_reports_an_absent_map_as_absent_not_empty()
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(req =>
        {
            if (req["cmd"]?.GetValue<string>() == "teleport_relative")   // the DLL's reply: no map, no source
                return new System.Text.Json.Nodes.JsonObject { ["ok"] = true, ["code"] = 0, ["x"] = 1.0 };
            return new System.Text.Json.Nodes.JsonObject
                { ["ok"] = true, ["code"] = 0, ["map"] = "", ["source"] = "raw" };
        });
        var svc = new UE5DumpUI.Services.DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);

        var rel = await svc.TeleportRelativeAsync(100, true, TestContext.Current.CancellationToken);
        var pose = await svc.TeleportGetPoseAsync(TestContext.Current.CancellationToken);

        Assert.True(rel.MapAbsent);
        Assert.True(rel.SourceAbsent);
        Assert.False(pose.MapAbsent);      // "" IS a report -- of the empty name. The KEY decides.
        Assert.False(pose.SourceAbsent);
    }

    [Fact]
    public async Task TeleportRelative_keeps_the_known_map()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01", Source = "invoke" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseCommand.ExecuteAsync(null);
        Assert.Equal("Map01", vm.PoseMap);

        // What teleport_relative's reply parses to: a landing, and no map / source keys.
        fake.NextPose = new() { Code = 0, X = 10, MapAbsent = true, SourceAbsent = true };
        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.Equal("10.000", vm.PoseX);        // the landing itself is applied
        Assert.Equal("Map01", vm.PoseMap);
        Assert.Equal("invoke", vm.PoseSource);   // the twin: an absent source is not "raw"
    }

    [Fact]
    public async Task A_reply_that_reports_a_map_is_still_believed()
    {
        // The control, green before and after: MapAbsent is about the KEY, not the value.
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseCommand.ExecuteAsync(null);

        fake.NextPose = new() { Code = 0, Map = "Map02" };
        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.Equal("Map02", vm.PoseMap);
    }

    [Fact]
    public void AddCoordFromFields_reads_the_map_at_add_time()
    {
        // The second entrance: nothing has read the pose yet (a fresh connect, or right after a
        // directional teleport), so PoseMap is "" and, unless the add reads it, the entry goes
        // to disk with map = "".
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;

        vm.AddCoordFromFieldsCommand.Execute(null);

        Assert.Equal("Map01", Assert.Single(vm.CoordEntries).Map);
    }

    [Fact]
    public async Task SaveCurrentPos_is_refused_while_the_library_is_unavailable()
    {
        // [PATH-UI-LEGACY-QMARK] The save-pose path of the refusal.
        string dir = Path.Combine(Path.GetTempPath(), "ue5-qmark-pose", Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var platform = new MockPlatformService(dir);
            var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
            var vm = new TeleportViewModel(fake, new NoopLogger(), platform,
                coordStore: new CoordinateLibraryStore(platform));
            vm.IsConnected = true;
            vm.LoadCoordLibraryForGame("???-Win64-Shipping.exe");

            await vm.SaveCurrentPosToLibraryCommand.ExecuteAsync(null);

            Assert.Empty(vm.CoordEntries);
            Assert.Contains("Nothing was saved", vm.CoordStatus);
            Assert.Empty(Directory.GetFiles(dir, "*.json", SearchOption.AllDirectories));
        }
        finally { try { Directory.Delete(dir, true); } catch { /* best effort */ } }
    }

    [Fact]
    public async Task Connect_primes_the_pose_map()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal("Map01", vm.PoseMap);
    }

    /// <summary>Three library rows named Cave / Castle / Beach ("ca" matches two).</summary>
    private static async Task<TeleportViewModel> CoordLibraryVmAsync()
    {
        var vm = CreateVm(new FakeDumpService(), out _);
        vm.LoadCoordLibraryForGame("Game.exe");
        foreach (var label in new[] { "Cave", "Castle", "Beach" })
        {
            await vm.AddCoordFromFieldsCommand.ExecuteAsync(null);   // selects the new row
            vm.EditCoordLabel = label;
            vm.ApplyCoordEditCommand.Execute(null);
        }
        return vm;
    }

    /// <summary>[KEYWORD-BOX-VIEW-KEEP] A filter edit that shows the same rows must not re-set
    /// the grid: that throws it to its first row. The rebuild also made new row objects, so the
    /// selection survived only as a different object.</summary>
    [Fact]
    public async Task A_coord_filter_edit_showing_the_same_rows_keeps_the_rows_and_the_selection()
    {
        var vm = await CoordLibraryVmAsync();
        vm.CoordFilterText = "ca";
        Assert.Equal(2, vm.CoordResults.Count);
        vm.SelectedCoord = vm.CoordResults[1];
        var picked = vm.SelectedCoord;
        int changes = 0;
        vm.CoordResults.CollectionChanged += (_, _) => changes++;

        vm.CoordFilterText = "ca ";

        Assert.Equal(0, changes);
        Assert.Same(picked, vm.SelectedCoord);
    }

    /// <summary>A narrowing rebuilds the rows; the view model re-selects the kept entry itself
    /// (selecting runs the editor sync, so an edit in progress must survive it) and the View is handed it to keep
    /// visible, keyed on the uid because the row objects are new.</summary>
    [Fact]
    public async Task A_coord_narrowing_keeps_the_entry_selected_and_hands_it_to_the_View()
    {
        var vm = await CoordLibraryVmAsync();
        vm.CoordFilterText = "ca";
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Castle");
        var uid = vm.SelectedCoord!.Entry.Uid;
        vm.EditCoordLabel = "Castle (edit in progress)";
        var handed = new List<(object Row, UE5DumpUI.Helpers.FilterViewRestore Mode)>();
        vm.CoordView.CaptureView = () => new UE5DumpUI.Helpers.FilterViewState(
            vm.SelectedCoord is { } s ? new object[] { s } : Array.Empty<object>(), null);
        vm.CoordView.RestoreView = (state, mode) => handed.Add((state.Selected[0], mode));

        vm.CoordFilterText = "cas";

        Assert.Equal(uid, vm.SelectedCoord?.Entry.Uid);
        Assert.Equal("Castle (edit in progress)", vm.EditCoordLabel);    // the edit in progress is not reverted
        var (row, mode) = Assert.Single(handed);
        Assert.Equal(UE5DumpUI.Helpers.FilterViewRestore.Narrowed, mode);
        Assert.Equal(uid, vm.CoordView.KeyOf!(row));

        handed.Clear();
        vm.CoordFilterText = "";                                          // select all, Delete
        Assert.Equal(UE5DumpUI.Helpers.FilterViewRestore.Cleared, Assert.Single(handed).Mode);
        Assert.Equal("Castle (edit in progress)", vm.EditCoordLabel);
    }

    /// <summary>[B21-CSV-QUOTE-HOLES] A double quote typed into the label or
    /// the group is refused, not stored -- it is the one character a hand-edited CSV mis-splits on. Nothing
    /// changes, and the status says why.</summary>
    [Fact]
    public async Task A_double_quote_typed_into_a_label_or_group_is_refused()
    {
        var vm = await CoordLibraryVmAsync();
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Cave");

        vm.EditCoordLabel = "Cave \"north\"";
        vm.ApplyCoordEditCommand.Execute(null);
        Assert.Contains(vm.CoordResults, r => r.Label == "Cave");
        Assert.DoesNotContain(vm.CoordResults, r => r.Label.Contains('"'));
        Assert.Contains("double quote", vm.CoordStatus, StringComparison.Ordinal);
        Assert.Contains("Nothing was changed", vm.CoordStatus, StringComparison.Ordinal);

        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Cave");
        vm.EditCoordLabel = "Cave";
        vm.EditCoordGroup = "a\"b";
        vm.ApplyCoordEditCommand.Execute(null);
        Assert.DoesNotContain(vm.CoordResults, r => r.Entry.Group.Contains('"'));
        Assert.Contains("double quote", vm.CoordStatus, StringComparison.Ordinal);
    }

    /// <summary>Only a quote the edit ADDS is refused: testing the whole pre-filled label would leave an entry that
    /// already holds a quote (imported, or typed before quotes were refused) unable even to have its group
    /// changed.</summary>
    [Fact]
    public async Task An_entry_that_already_holds_a_quote_can_still_be_edited()
    {
        var vm = await CoordLibraryVmAsync();
        vm.BuildImportPreview(CoordCsvCodec.Parse("label,group,map,x,y,z\n\"Boss \"\"big\"\"\",G,M,1,2,3\n"), "t.csv");
        vm.ApplyCoordImportCommand.Execute(null);
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Boss \"big\"");

        vm.EditCoordGroup = "Bosses";
        vm.ApplyCoordEditCommand.Execute(null);

        Assert.Equal("Bosses", vm.CoordResults.First(r => r.Label == "Boss \"big\"").Entry.Group);
    }

    /// <summary>The untouched field is compared as the editor shows it: judged after Normalize, which trims, a stored
    /// field cut at a space by the import's length cap would no longer match itself, and its quote would read as
    /// typed.</summary>
    [Fact]
    public async Task An_untouched_field_that_was_cut_at_a_space_is_still_unchanged()
    {
        var vm = await CoordLibraryVmAsync();
        var group = "Grp \"\"q\"\" " + new string('z', 23) + " rest";   // CSV-escaped; char 31 of the value is a space
        vm.BuildImportPreview(CoordCsvCodec.Parse($"label,group,map,x,y,z\nPlain,\"{group}\",M,7,8,9\n"), "t.csv");
        vm.ApplyCoordImportCommand.Execute(null);
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Plain");
        Assert.EndsWith(" ", vm.SelectedCoord!.Entry.Group);   // the shape this case needs

        vm.EditCoordLabel = "Plain renamed";
        vm.ApplyCoordEditCommand.Execute(null);

        Assert.Contains(vm.CoordResults, r => r.Label == "Plain renamed");
    }

    /// <summary>A changed field may not hold a quote even when the quote was already there (a
    /// case-only fix of an imported label) -- by design, but then the status must not say a quote was typed.</summary>
    [Fact]
    public async Task Changing_a_field_that_holds_a_quote_is_refused_without_claiming_one_was_typed()
    {
        var vm = await CoordLibraryVmAsync();
        vm.BuildImportPreview(CoordCsvCodec.Parse("label,group,map,x,y,z\n\"Boss \"\"big\"\"\",G,M,1,2,3\n"), "t.csv");
        vm.ApplyCoordImportCommand.Execute(null);
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Boss \"big\"");

        vm.EditCoordLabel = "Boss \"Big\"";
        vm.ApplyCoordEditCommand.Execute(null);

        Assert.Contains(vm.CoordResults, r => r.Label == "Boss \"big\"");
        Assert.Contains("double quote", vm.CoordStatus, StringComparison.Ordinal);
        Assert.DoesNotContain("typed", vm.CoordStatus, StringComparison.Ordinal);
    }

    /// <summary>Counting quotes would let a typed one through whenever the same edit deleted a stored one. A field
    /// the edit CHANGES may not hold a quote at all; only an untouched one keeps its old quotes.</summary>
    [Fact]
    public async Task A_quote_typed_while_deleting_a_stored_one_is_still_refused()
    {
        var vm = await CoordLibraryVmAsync();
        vm.BuildImportPreview(CoordCsvCodec.Parse("label,group,map,x,y,z\n\"Boss \"\"big\"\"\",\"a\"\"b\",M,1,2,3\n"), "t.csv");
        vm.ApplyCoordImportCommand.Execute(null);

        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Boss \"big\"");
        vm.EditCoordLabel = "\"Arena\"";
        vm.ApplyCoordEditCommand.Execute(null);
        Assert.DoesNotContain(vm.CoordResults, r => r.Label == "\"Arena\"");
        Assert.Contains("double quote", vm.CoordStatus, StringComparison.Ordinal);

        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Boss \"big\"");
        vm.EditCoordGroup = "\"x";
        vm.ApplyCoordEditCommand.Execute(null);
        Assert.Equal("a\"b", vm.CoordResults.First(r => r.Label == "Boss \"big\"").Entry.Group);
    }

    /// <summary>...while an edit that renames a row in place still repaints it: the same
    /// entries, but the row shows new text.</summary>
    [Fact]
    public async Task Renaming_a_coord_still_rebuilds_its_row()
    {
        var vm = await CoordLibraryVmAsync();
        vm.SelectedCoord = vm.CoordResults.First(r => r.Label == "Cave");

        vm.EditCoordLabel = "Grotto";
        vm.ApplyCoordEditCommand.Execute(null);

        Assert.Contains(vm.CoordResults, r => r.Label == "Grotto");
        Assert.DoesNotContain(vm.CoordResults, r => r.Label == "Cave");
    }

    [Fact]
    public async Task An_unknown_current_map_is_not_a_different_map()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Map = "Map01" } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        vm.LoadCoordLibraryForGame("Game.exe");
        await vm.RefreshPoseCommand.ExecuteAsync(null);   // PoseMap = Map01, so the entry is Map01's
        vm.AddCoordFromFieldsCommand.Execute(null);

        vm.SetConnected(false);                           // clears the pose, and with it the map
        vm.SelectedCoord = vm.CoordResults[0];

        Assert.Equal("", vm.PoseMap);
        Assert.True(vm.CoordResults[0].OnCurrentMap);
        Assert.DoesNotContain("different map", vm.SelectedCoordSummary);
    }

    // ---- [W2-POSEATTACH-QUIETPOLL] a parent-relative read is a state on the card ----
    //
    // Only the manual Refresh said so, in the status line, which any later message erases. The 0.5s
    // auto-refresh -- the mode this tab is left in -- applied parent-relative numbers and said nothing.

    [Fact]
    public async Task QuietPoll_surfaces_a_parent_relative_read()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Source = "raw", ParentRelative = true } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshPoseQuietAsync();

        Assert.True(vm.PoseParentRelative);
    }

    [Fact]
    public async Task A_healthy_read_clears_the_parent_relative_state()
    {
        // The control: a healthy read must clear what a degraded one set.
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Source = "raw", ParentRelative = true } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseQuietAsync();

        fake.NextPose = new() { Code = 0, Source = "invoke" };
        await vm.RefreshPoseQuietAsync();

        Assert.False(vm.PoseParentRelative);
    }

    [Fact]
    public async Task A_directional_teleport_keeps_the_parent_relative_state()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Source = "raw", ParentRelative = true } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseQuietAsync();

        // teleport_relative's reply carries no read metadata at all -- see [W2-TPREL-MAP].
        fake.NextPose = new() { Code = 0, X = 5, MapAbsent = true, SourceAbsent = true };
        await vm.TeleportRelativeCommand.ExecuteAsync(null);

        Assert.True(vm.PoseParentRelative);
    }

    [Fact]
    public async Task Disconnect_clears_the_parent_relative_state()
    {
        var fake = new FakeDumpService { NextPose = new() { Code = 0, Source = "raw", ParentRelative = true } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;
        await vm.RefreshPoseQuietAsync();
        Assert.True(vm.PoseParentRelative);   // precondition

        vm.SetConnected(false);

        Assert.False(vm.PoseParentRelative);
    }

    // [MCP-WRITE-GRANTS-2026-11-14] No test renders the panel either: pin each card's holder chip in the markup.
    [Theory]
    [InlineData("DebugCamera")]
    [InlineData("GodMode")]
    [InlineData("Stealth")]
    [InlineData("ForegroundLock")]
    [InlineData("MoveSpeed")]
    [InlineData("WorldTime")]
    [InlineData("PawnTime")]
    [InlineData("Gravity")]
    [InlineData("SuperJump")]
    [InlineData("Fly")]
    [InlineData("SeeThrough")]
    [InlineData("GravDir")]
    public void EachGameplayCard_ShowsWhoElseHoldsIt_BesideItsBadge(string card)
    {
        var axaml = System.IO.File.ReadAllText(
            NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/TeleportPanel.axaml")).Replace("\r\n", "\n");
        string text = "Text=\"{Binding " + card + "HolderText}\"";
        Assert.Contains("IsVisible=\"{Binding " + card + "HolderText, Converter={x:Static StringConverters.IsNotNullOrEmpty}}\"",
            axaml);
        int badge = axaml.IndexOf("Text=\"{Binding " + card + "State}\"", StringComparison.Ordinal);
        int chip = axaml.IndexOf(text, StringComparison.Ordinal);
        Assert.True(badge > 0 && chip > badge, card + ": the chip follows the card's own badge");
        // In the badge's header row: nothing but the badge's own closing tags between them, so the chip is not a
        // top-level Border the jump menu would list, nor ahead of the card's title.
        string between = axaml[badge..chip];
        Assert.DoesNotContain("<StackPanel", between);
        Assert.DoesNotContain("FontWeight=\"SemiBold\"", axaml[chip..axaml.IndexOf("/>", chip, StringComparison.Ordinal)]);
    }

    [Fact]
    public void TheHolderChip_SaysHowToTakeTheFeatureBack()
    {
        var axaml = System.IO.File.ReadAllText(
            NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/TeleportPanel.axaml"));
        Assert.Equal(12, System.Text.RegularExpressions.Regex.Matches(axaml,
            System.Text.RegularExpressions.Regex.Escape("{StaticResource str.Tip.TP.HolderChip}")).Count);
        Assert.Contains("Block AI writes", Res.Get("str.Tip.TP.HolderChip"));
        Assert.DoesNotContain("MouseCursorHolderText", axaml);   // the cursor holds nothing: no holder
    }

    [Fact]
    public void The_Current_Pose_card_shows_the_parent_relative_state()
    {
        // No test renders the panel, so pin the markup. Compiled bindings (x:DataType) already make a
        // misspelt property a build error; this pins that the chip EXISTS and is bound to the state.
        var axaml = System.IO.File.ReadAllText(
            NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/TeleportPanel.axaml"));
        Assert.Contains("IsVisible=\"{Binding PoseParentRelative}\"", axaml);
        Assert.Contains("{StaticResource str.TP.ParentRelative}", axaml);
    }

    [Fact]
    public async Task CoordLibrary_noDll_export_refuses_without_AOBMaker()
    {
        // Matches the Standalone Trainer export: gated on AOBMaker with NO
        // clipboard fallback, by design. The emitted script calls UE5T_* helpers
        // defined by that trainer's Setup record, which only an AOBMaker push can
        // deliver -- a clipboard blob would be a record that can never work, whose
        // failure reads as a bug in the script rather than a missing prerequisite.
        var vm = CreateVm(new FakeDumpService(), out var platform,
                          experimentalGate: new FakeExperimentalGate(enabled: true));
        vm.LoadCoordLibraryForGame("Game.exe");
        // Add via the fields, not Save-current-pos: the latter needs a live pipe.
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.AddCoordFromFieldsCommand.Execute(null);
        Assert.NotEmpty(vm.CoordEntries);

        await vm.ExportCoordLuaNoDllCommand.ExecuteAsync(null);

        Assert.Contains("AOBMaker", vm.CoordStatus);
        Assert.Null(platform.LastClipboard);      // no fallback, deliberately
    }

    [Fact]
    public async Task CoordLibrary_noDll_push_refused_for_its_size_says_the_size()
    {
        // [COORDPICK-OVERSIZE-REASON] The bridge refuses a request over AOBMaker's message cap before sending a byte
        // and carries the size as the reason -- but only through the detailed call. The no-DLL push used the bool
        // one, so a library too large to push read "AOBMaker pipe dropped mid-push (CE closed?)" over a CE that is fine.
        const string reason = "the request is 11,000,000 bytes, too large for AOBMaker's 10 MiB message limit " +
                              "(10,485,760 bytes); nothing was sent";
        var bridge = new ScriptedAobMakerBridge
        {
            Available = true,
            AaResult = false,
            AaDetail = new SymbolScriptResult(false, null, null, reason),
        };
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), new FakePlatform(), aobMaker: bridge,
                                       experimentalGate: new FakeExperimentalGate(enabled: true));
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.AddCoordFromFieldsCommand.Execute(null);

        await vm.ExportCoordLuaNoDllCommand.ExecuteAsync(null);

        Assert.Single(bridge.AaScripts);
        Assert.False(bridge.AaScripts[0].AutoActivate);   // still pushed unticked, into the trainer's group
        Assert.Contains(reason, vm.CoordStatus);
        Assert.DoesNotContain("pipe dropped", vm.CoordStatus);
    }

    [Fact]
    public async Task A_push_that_finds_the_pipe_gone_reaches_the_toolbar_even_when_the_flag_already_said_so()
    {
        // [PROPSEARCH-FREEZE-STALE-AOBMAKER] The no-DLL push is gated on the BRIDGE, not this panel's flag, so the flag can
        // already say "down" when the push learns the pipe is gone. Set directly, false -> false raises nothing, and the
        // toolbar chip -- which mirrors a change -- would keep saying "connected" over a dead pipe.
        var bridge = new ScriptedAobMakerBridge
        {
            Available = true, AaResult = false, AaDetail = new SymbolScriptResult(false, null, null, null),
            AvailableAfterCall = false,
        };
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), new FakePlatform(), aobMaker: bridge,
                                       experimentalGate: new FakeExperimentalGate(enabled: true));
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.AddCoordFromFieldsCommand.Execute(null);
        Assert.False(vm.IsAobMakerAvailable);
        var heard = new List<bool>();
        vm.AobMakerProbed += heard.Add;

        await vm.ExportCoordLuaNoDllCommand.ExecuteAsync(null);

        Assert.Single(bridge.AaScripts);
        Assert.Equal(new[] { false }, heard);
    }

    private static async Task<string> NoDllPushStatusAsync(SymbolScriptResult detail, bool? availableAfter = null,
                                                           AobMakerFailure? failure = null)
    {
        var bridge = new ScriptedAobMakerBridge
        {
            Available = true, AaResult = false, AaDetail = detail, AvailableAfterCall = availableAfter, Failure = failure,
        };
        var vm = new TeleportViewModel(new FakeDumpService(), new NoopLogger(), new FakePlatform(), aobMaker: bridge,
                                       experimentalGate: new FakeExperimentalGate(enabled: true));
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.AddCoordFromFieldsCommand.Execute(null);
        await vm.ExportCoordLuaNoDllCommand.ExecuteAsync(null);
        Assert.Single(bridge.AaScripts);
        return vm.CoordStatus;
    }

    [Fact]
    public async Task CoordLibrary_noDll_push_with_no_reply_says_it_may_have_been_added()
    {
        // [COORDPICK-TIMEDOUT-TEXT] No reply in time is not "nothing was added": the plugin may have made the record
        // after the wait gave up, so a second press can add a second picker (AOBMaker reply section 3 rule 8). The
        // other AOBMaker pushes say so already.
        var status = await NoDllPushStatusAsync(new SymbolScriptResult(false, null, null, null, TimedOut: true));

        Assert.DoesNotContain("nothing was added", status, StringComparison.Ordinal);
        Assert.Contains("may still have been added", status, StringComparison.Ordinal);
        // The bridge sets TimedOut for a pipe that broke or hit EOF after the request too (RoundTripAsync's IOException
        // and ReadMessageAsync's short read both return no reply), so the line names neither cause alone -- the way
        // str.AobMaker.Struct.TimedOut, fed by the same call, already reads.
        Assert.DoesNotContain("in time", status, StringComparison.Ordinal);
        Assert.Contains("the pipe closed", status, StringComparison.Ordinal);
    }

    [Fact]
    public async Task CoordLibrary_noDll_push_that_never_reached_the_plugin_still_says_nothing_was_added()
    {
        // [COORDPICK-TIMEDOUT-TEXT] The control: a request that never reached the plugin made nothing, and says so. The
        // pipe never opened, so the bridge reads unavailable afterwards, with the reason it recorded.
        var status = await NoDllPushStatusAsync(new SymbolScriptResult(false, null, null, null), availableAfter: false);

        Assert.Contains("nothing was added", status, StringComparison.Ordinal);
        Assert.DoesNotContain("may still have been added", status, StringComparison.Ordinal);
        // A pipe that broke after the request is TimedOut above; "dropped mid-push" names the one case that never
        // lands here.
        Assert.DoesNotContain("mid-push", status, StringComparison.Ordinal);
        Assert.Contains("open Cheat Engine", status, StringComparison.Ordinal);   // absent: the bridge's own remedy
    }

    [Fact]
    public async Task CoordLibrary_noDll_push_to_a_busy_pipe_names_the_busy_pipe_not_a_closed_CE()
    {
        // [COORDPICK-TIMEDOUT-TEXT] A pipe another client holds fails the connect too, and the bridge records Busy.
        // Starting or checking Cheat Engine cannot help there ([W1-PIPEBUSY-STATUS]), so the line takes the bridge's
        // own sentence, as the guard above this push already does.
        var status = await NoDllPushStatusAsync(new SymbolScriptResult(false, null, null, null),
                                                availableAfter: false, failure: AobMakerFailure.Busy);

        Assert.Contains("busy", status, StringComparison.Ordinal);
        Assert.Contains("nothing was added", status, StringComparison.Ordinal);
        Assert.DoesNotContain("CE closed", status, StringComparison.Ordinal);
    }

    [Fact]
    public async Task CoordLibrary_noDll_push_refused_without_a_reason_says_it_was_refused()
    {
        // [COORDPICK-TIMEDOUT-TEXT] A reply came back (the bridge stays available) saying not created, with no reason:
        // the plugin was reached, so "could not be reached" would be false.
        var status = await NoDllPushStatusAsync(new SymbolScriptResult(false, null, null, null));

        Assert.Contains("refused", status, StringComparison.Ordinal);
        Assert.Contains("nothing was added", status, StringComparison.Ordinal);
        Assert.DoesNotContain("could not be reached", status, StringComparison.Ordinal);
    }

    [Fact]
    public void CoordLibrary_load_without_a_store_is_a_no_op()
    {
        // Headless tests construct the VM with no store; it must not throw.
        var vm = CreateVm(new FakeDumpService(), out _);
        vm.LoadCoordLibraryForGame("Game.exe");
        Assert.Empty(vm.CoordEntries);
    }

    /// <summary>
    /// [AOBM-TRAINER-SETUP-MODAL] The standalone trainer lands in CE with every entry unticked, Setup included. A
    /// Setup that fails raises <c>showMessage</c>; activated by the push, that modal would run on CE's main thread while
    /// the plugin's single bridge worker waits on it, so every bridge client stalls until the user closes it. Ticked by
    /// the user, no bridge call waits on the activation and the bridge keeps serving other clients while the modal is
    /// open -- so the status has to tell the user to tick Setup.
    /// </summary>
    [Fact]
    public async Task Standalone_trainer_push_leaves_Setup_for_the_user_to_tick()
    {
        var bridge = new ScriptedAobMakerBridge { Available = true };
        var vm = new TeleportViewModel(new TrainerDump(), new NoopLogger(), new FakePlatform(), aobMaker: bridge);
        vm.SetEngineState(new EngineState
        {
            ModuleName = "Game.exe", GWorldAob = "48 8B 1D ?? ?? ?? ??", GWorldAobPos = 3, GWorldAobLen = 7,
        });

        await vm.ExportTrainerCommand.ExecuteAsync(null);

        Assert.True(bridge.AaScripts.Count > 1, vm.StatusText);
        Assert.Equal(StandaloneTrainerScriptGenerator.SetupDescription, bridge.AaScripts[0].Description);
        Assert.All(bridge.AaScripts, s => Assert.False(s.AutoActivate, $"'{s.Description}' was pushed ticked"));
        Assert.Contains("tick Setup first", vm.StatusText, StringComparison.Ordinal);
    }

    // [TRAINER-PUSH-TIMEDOUT-TEXT] The trainer pushed each entry through the bool call, so any failure on entry k read
    // "AOBMaker pipe dropped (CE closed?)": a lost reply although that entry may exist (AOBMaker reply section 3 rule 8),
    // a refusal that carried its reason (the send-side size cap), a busy pipe. The [COORDPICK-TIMEDOUT-TEXT] split applies.
    private static async Task<(TeleportViewModel Vm, ScriptedAobMakerBridge Bridge)> TrainerPushFailingAsync(
        int failAt, SymbolScriptResult failure, bool? availableAfter = null, AobMakerFailure? lastFailure = null)
    {
        var bridge = new ScriptedAobMakerBridge
        {
            Available = true, Failure = lastFailure,
            AaDetailByCall = i => i == failAt ? failure : null,
        };
        var vm = new TeleportViewModel(new TrainerDump(), new NoopLogger(), new FakePlatform(), aobMaker: bridge);
        vm.SetEngineState(new EngineState
        {
            ModuleName = "Game.exe", GWorldAob = "48 8B 1D ?? ?? ?? ??", GWorldAobPos = 3, GWorldAobLen = 7,
        });
        if (availableAfter is bool a)
            bridge.AaDetailByCall = i => { if (i == failAt) bridge.Available = a; return i == failAt ? failure : null; };
        await vm.ExportTrainerCommand.ExecuteAsync(null);
        return (vm, bridge);
    }

    [Fact]
    public async Task Trainer_push_with_no_reply_on_an_entry_says_it_may_have_been_added()
    {
        var (vm, bridge) = await TrainerPushFailingAsync(1, new SymbolScriptResult(false, null, null, null, TimedOut: true));

        Assert.Equal(2, bridge.AaScripts.Count);                                    // stops at the lost reply
        Assert.Contains("Pushed 1/", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("may still have been added", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains(bridge.AaScripts[1].Description, vm.StatusText, StringComparison.Ordinal);   // names the entry
        Assert.DoesNotContain("pipe dropped", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Trainer_push_refused_with_a_reason_says_the_reason()
    {
        const string why = "the request is 11.0 MiB, over AOBMaker's 10 MiB message limit";
        var (vm, _) = await TrainerPushFailingAsync(0, new SymbolScriptResult(false, null, null, why));

        Assert.Contains("Pushed 0/", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains(why, vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("pipe dropped", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Trainer_push_to_a_busy_pipe_names_the_busy_pipe()
    {
        var (vm, _) = await TrainerPushFailingAsync(0, new SymbolScriptResult(false, null, null, null),
                                                   availableAfter: false, lastFailure: AobMakerFailure.Busy);

        Assert.Contains("busy", vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("CE closed", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Trainer_push_refused_without_a_reason_says_it_was_refused()
    {
        var (vm, _) = await TrainerPushFailingAsync(2, new SymbolScriptResult(false, null, null, null));

        Assert.Contains("Pushed 2/", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("refused", vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("pipe dropped", vm.StatusText, StringComparison.Ordinal);
    }

    /// <summary>Offsets <see cref="TrainerOffsets.IsUsable"/> accepts, with every optional feature resolved.</summary>
    private sealed class TrainerDump : StubDumpService
    {
        public override Task<TrainerOffsets> GetTrainerOffsetsAsync(CancellationToken ct = default)
            => Task.FromResult(new TrainerOffsets
            {
                Code = 0,
                Chain = { new TrainerChainHop { Field = "OwningGameInstance", Offset = 0x1B8, Deref = true } },
                PawnToRoot = 0x1A0, RootToRelLoc = 0x120, FVectorWidth = 24,
                PawnToCmc = 0x520, WalkSpeedOff = 0x1B0, GravityOff = 0x100, JumpOff = 0x1A4,
                CtrlRotOff = 0x2C8, CtrlRotSize = 24, PawnToController = 0x210,
                MoveModeOff = 0x1F4, VelocityOff = 0x160, VelocitySize = 24,
                GodBits = { new TrainerProtectBit { Name = "bCanBeDamaged", ByteOffset = 0x9C, Mask = 0x1, Protect = 0 } },
            });
    }
    /// <summary>
    /// [BADGEPRIME] — connect must PRIME every badge the disconnect branch
    /// resets, not only some of them.
    /// </summary>
    /// <remarks>
    /// <para>An unprimed badge reads "State: Unknown" while the pipe answers
    /// <c>state: 0</c> / <c>has_cmc: true</c> for it, beside primed badges showing real
    /// values. The assertion is that NO badge is left Unknown, so a card added to the reset
    /// list without a prime fails.</para>
    ///
    /// <para>It matters because a DLL hold survives a UI reconnect for as long as the game
    /// lives, so an unprimed still-active Fly or Move Speed hold would show "Unknown" and the
    /// user would have no sign the game is still modified.</para>
    /// </remarks>
    [Fact]
    public async Task Connect_primes_every_badge_that_disconnect_resets()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        // ⛔ ASSERT THAT CONNECT *ASKED*, NOT WHAT THE BADGE SAYS. Badge text compared against
        // "Unknown" fails on cards whose FAKE defaults legitimately mean unknown
        // (GetForegroundLockAsync is not even overridden): it conflates "the VM never asked"
        // with "the fake had nothing to say", and only the first of those is the defect. The
        // call counters separate them.
        Assert.True(fake.GetProtectStateCalls >= 1, "connect did not read the God Mode hold");
        Assert.True(fake.GetDebugCameraCalls >= 1, "connect did not read the Debug Camera state");
        Assert.True(fake.GetCursorCalls >= 1, "connect did not read the mouse-cursor state");
        Assert.True(fake.FlyGetStateCalls >= 1, "connect did not read the Fly state");
    }

    /// <summary>The other half of the symmetry: a badge the prime DID light up goes back to
    /// Unknown on disconnect. Without this the test above could pass over a UI that lights
    /// badges and never clears them, which is the stale-badge hazard in the other direction.</summary>
    [Fact]
    public async Task Disconnect_returns_a_primed_badge_to_Unknown()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;
        // The cursor is a badge the fake CAN answer for, so it is genuinely lit here --
        // which is what makes the reset below a real observation rather than a no-op.
        Assert.Equal("ON", vm.MouseCursorState);

        vm.SetConnected(false);

        // ⚠ THE BADGES DO NOT SHARE A WORD, so this assertion must not assume they do:
        // Apply*State(-1) renders "Unknown" for the cursor but "Unavailable" for
        // Fly, See-through and Gravity. Pinning the literal per card is deliberate -- a
        // helper that accepted either would stop noticing if one card's reset broke.
        Assert.Equal("Unknown", vm.MouseCursorState);
        Assert.Equal("Unavailable", vm.FlyState);
        Assert.Equal("Unavailable", vm.SeeThroughState);
        Assert.Equal("Unavailable", vm.GravityState);
    }

    /// <summary>The prime must never write StatusText — it would stamp over "Connected" —
    /// and must not leave the UI busy.</summary>
    [Fact]
    public async Task Connect_prime_is_quiet()
    {
        var fake = new FakeDumpService { NextCursorState = 1 };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal("Connected", vm.StatusText);
        Assert.False(vm.IsBusy);
    }

    /// <summary>
    /// [POSEATTACH-2026-09-10] — a parent-relative fallback must SAY it is not world space.
    /// </summary>
    /// <remarks>
    /// docs/teleport-spec.md requires this flag for the fallback: "return the raw values
    /// anyway with `source = raw` <b>and a warning flag</b>". Without it a degraded
    /// attached-pawn read and a healthy unattached one both arrive as <c>source = "raw"</c>,
    /// which the UI model's XML documents as MEANING not-attached — so those numbers would be
    /// shown as world coordinates, saved into a marker that passes the map guard, and later
    /// driven back into the pawn as a world-space destination.
    /// </remarks>
    [Fact]
    public async Task Pose_read_that_degraded_to_parent_relative_warns_loudly()
    {
        var fake = new FakeDumpService
        {
            NextPose = new TeleportPose { Code = 0, Source = "raw", ParentRelative = true },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.Contains("PARENT-RELATIVE", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("not world coordinates", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        // ⭐ It must also tell the user what NOT to do — the damage is off-screen (a marker
        // saved from these numbers teleports the pawn somewhere else entirely), so naming
        // the consequence is the point rather than flagging a colour.
        Assert.Contains("marker", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>The anti-over-shout control: a HEALTHY raw read must stay quiet. Without
    /// this, "warn on every raw pose" would pass the test above and cry wolf on the common
    /// case — every unattached pawn reads raw.</summary>
    [Fact]
    public async Task Healthy_raw_pose_read_does_NOT_warn()
    {
        var fake = new FakeDumpService
        {
            NextPose = new TeleportPose { Code = 0, Source = "raw", ParentRelative = false },
        };
        var vm = CreateVm(fake, out _);
        vm.SetConnected(true);
        await vm.ConnectPrime;

        await vm.RefreshPoseCommand.ExecuteAsync(null);

        Assert.DoesNotContain("PARENT-RELATIVE", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("Pose read (raw)", vm.StatusText, StringComparison.Ordinal);
    }

    private static string CoordCsv(IEnumerable<CoordEntry> rows) =>
        "uid,label,group,map,x,y,z,pitch,yaw,roll\n"
        + string.Concat(rows.Select(e => System.FormattableString.Invariant(
            $"{e.Uid},{e.Label},{e.Group},{e.Map},{e.X},{e.Y},{e.Z},{e.Pitch},{e.Yaw},{e.Roll}\n")));

    /// <summary>[COORDIMPORT-STALE-2026-12-30] The preview says what Apply will do, also after "Replace" is ticked.</summary>
    [Fact]
    public async Task Ticking_Replace_rewrites_the_import_preview()
    {
        var vm = await CoordLibraryVmAsync();
        vm.BuildImportPreview(CoordCsvCodec.Parse("label,map,x,y,z\nNew,M,1,2,3\n"), "t.csv");
        Assert.DoesNotContain("removed", vm.CoordImportPreview);

        vm.CoordImportReplace = true;
        Assert.Contains("3 removed", vm.CoordImportPreview);

        vm.CoordImportReplace = false;
        Assert.DoesNotContain("removed", vm.CoordImportPreview);
        Assert.Contains("1 added", vm.CoordImportPreview);
    }

    /// <summary>[COORDIMPORT-STALE-2026-12-30] A library edit between the preview and Apply: the rows deleted since are added
    /// again, and the preview says so.</summary>
    [Fact]
    public async Task An_import_after_a_delete_brings_the_deleted_rows_back()
    {
        var vm = await CoordLibraryVmAsync();
        vm.BuildImportPreview(CoordCsvCodec.Parse(CoordCsv(vm.CoordEntries)), "t.csv");
        Assert.Contains("3 unchanged", vm.CoordImportPreview);

        foreach (var label in new[] { "Cave", "Castle" })
        {
            vm.SelectedCoord = vm.CoordResults.First(r => r.Label == label);
            vm.DeleteCoordCommand.Execute(null);
        }
        Assert.Contains("2 added", vm.CoordImportPreview);

        vm.ApplyCoordImportCommand.Execute(null);
        Assert.Equal(new[] { "Beach", "Castle", "Cave" }, vm.CoordEntries.Select(e => e.Label).OrderBy(s => s, StringComparer.Ordinal));
        Assert.False(vm.HasPendingCoordImport);
    }

    /// <summary>[TPCOORD-DIST-STALE-2026-12-30] The pose card and the library's distances are where the player now is
    /// after every kind of teleport, with the pose poll off too.</summary>
    [Theory]
    [InlineData("library")]
    [InlineData("library force")]
    [InlineData("marker")]
    [InlineData("marker force")]
    [InlineData("last")]
    [InlineData("cursor")]
    [InlineData("coords")]
    [InlineData("bugitgo")]
    public async Task A_teleport_reads_the_new_place(string how)
    {
        static TeleportPose At(double x) => new() { Code = TeleportCodes.Ok, X = x, Y = 0, Z = 0, Map = "M", Source = "raw", HasMovement = true };
        var fake = new FakeDumpService { NextPose = At(0), NextResult = new TeleportResult { Code = TeleportCodes.Ok, Tier = 1 } };
        var vm = CreateVm(fake, out _);
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.SetConnected(true);
        await vm.SaveCurrentPosToLibraryCommand.ExecuteAsync(null);
        vm.SelectedCoord = vm.CoordResults.Single();
        Assert.Equal("0", vm.SelectedCoord.DistanceText);

        fake.PoseAfterMove = At(300);
        await Jump();

        async Task Jump()
        {
        switch (how)
        {
            case "library": await vm.TeleportToSelectedCoordCommand.ExecuteAsync(null); break;
            case "library force": await vm.ForceTeleportToSelectedCoordCommand.ExecuteAsync(null); break;
            case "marker": await vm.RecallMarkerCommand.ExecuteAsync(0); break;
            case "marker force": await vm.ForceRecallMarkerCommand.ExecuteAsync(0); break;
            case "last": await vm.RecallLastCommand.ExecuteAsync(null); break;
            case "cursor": await vm.TeleportToCursorCommand.ExecuteAsync(null); break;
            case "bugitgo": vm.BugItGoInput = "300 0 0"; await vm.RunBugItGoCommand.ExecuteAsync(null); break;
            default: await vm.TeleportToCoordsCommand.ExecuteAsync(null); break;
        }
        }

        Assert.Equal("300.000", vm.PoseX);
        Assert.Equal("300", vm.CoordResults.Single().DistanceText);
        string said = how.StartsWith("library") ? vm.CoordStatus : vm.StatusText;
        // [TELEPORT-NOT-THERE-2027-01-01] The calls ran and the pawn is not there: no line says it was moved.
        fake.NextResult = new TeleportResult { Code = TeleportCodes.Ok, Tier = 0 };
        await Jump();
        string kept = how.StartsWith("library") ? vm.CoordStatus : vm.StatusText;
        Assert.Contains("the game put the pawn back", kept);
        Assert.DoesNotContain("Teleported", kept);
        Assert.DoesNotContain("Recalled", kept);
        Assert.StartsWith(how.StartsWith("library") ? "Teleported to '" : how is "marker" or "marker force" or "last" ? "Recalled to" : "Teleported to",
            said);
    }

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] A Fly that outlived the last UI: the card's controls take what it runs with,
    /// and setting them sends nothing back.</summary>
    [Fact]
    public async Task Connecting_to_a_running_fly_shows_its_speed_keys_and_noclip()
    {
        var fake = new FakeDumpService { NextFlyStatus = new() { HasCmc = true, Active = true, Preset = 2, Speed = 5000, Noclip = true, Collision = 0, CurrentMode = 5 } };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal((2, 5000.0, true), (vm.FlyPresetIndex, vm.FlySpeed, vm.FlyNoclip));
        Assert.Equal(0, fake.FlySetCalls);
        vm.FlyPresetIndex = 0;
        Assert.Equal((1, 0), (fake.FlySetCalls, fake.LastFlyPreset));
    }

    [Fact]
    public async Task Connecting_while_fly_is_off_leaves_the_controls_alone()
    {
        var fake = new FakeDumpService { NextFlyStatus = new() { HasCmc = true, Active = false, Preset = 2, Speed = 5000, CurrentMode = 1 } };
        var vm = CreateVm(fake, out _);
        vm.FlySpeed = 700;

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal((0, 700.0), (vm.FlyPresetIndex, vm.FlySpeed));
    }

    /// <summary>Another client changed the keys while the card was open: the readout names them.</summary>
    [Fact]
    public async Task A_fly_running_with_other_keys_than_the_card_shows_names_them()
    {
        var fake = new FakeDumpService { NextFlyStatus = new() { HasCmc = true, Active = true, Preset = 2, Speed = 1200, CurrentMode = 5 } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.RefreshFlyCommand.ExecuteAsync(null);
        Assert.Contains(vm.FlyPresets[2], vm.FlyCurrentText);

        fake.NextFlyStatus = new() { HasCmc = true, Active = true, Preset = 0, Speed = 1200, CurrentMode = 5 };
        await vm.RefreshFlyCommand.ExecuteAsync(null);
        Assert.DoesNotContain(vm.FlyPresets[0], vm.FlyCurrentText);
    }

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] The reason Fly is unavailable is the one the DLL gives.</summary>
    [Theory]
    [InlineData(-1, "no world", "No world")]
    [InlineData(-3, "no pawn", "No pawn")]
    [InlineData(-4, "not recognized", "not recognized")]
    [InlineData(-5, "no CharacterMovement", "No CharacterMovement")]
    public async Task Fly_unavailable_says_why(int code, string inCard, string inStatus)
    {
        var fake = new FakeDumpService { NextFlyStatus = new() { Code = code, HasCmc = false, State = code } };
        var vm = CreateVm(fake, out _);
        vm.IsConnected = true;

        await vm.ApplyFlyCommand.ExecuteAsync(null);
        Assert.Contains(inCard, vm.FlyCurrentText);
        Assert.Contains(inCard, vm.StatusText);
        await vm.RefreshFlyCommand.ExecuteAsync(null);
        Assert.Contains(inStatus, vm.StatusText);
        if (code != -5) Assert.DoesNotContain("CharacterMovement on", vm.FlyCurrentText + vm.StatusText);
    }

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] See-through turned on by a Cheat Engine record at depth 3: connecting takes the
    /// depth and sends nothing, and a card that shows another depth names the one in force.</summary>
    [Fact]
    public async Task Connecting_to_a_running_see_through_shows_its_depth()
    {
        var fake = new FakeDumpService { NextSeeThroughStatus = new() { Active = true, HasTarget = true, HiddenCount = 3, PierceCount = 3 } };
        var vm = CreateVm(fake, out _);

        vm.SetConnected(true);
        await vm.ConnectPrime;

        Assert.Equal(3, vm.SeeThroughPierce);
        Assert.Equal(0, fake.SeeThroughSetCalls);
        Assert.DoesNotContain("depth", vm.SeeThroughCurrentText);

        fake.NextSeeThroughStatus = new() { Active = true, HasTarget = true, HiddenCount = 1, PierceCount = 2 };
        await vm.RefreshSeeThroughCommand.ExecuteAsync(null);
        Assert.Contains("depth 2", vm.SeeThroughCurrentText);
    }
}
