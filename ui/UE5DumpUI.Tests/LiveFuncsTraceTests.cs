using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [LIVEFUNCS-TIMELINE-2026-10-04] What Live Funcs' Start and Stop do for the call trace: experimental only, the
/// buffer and its estimate, ticks deciding the scope, the once-per-session question when nothing is ticked but there
/// is something to tick, and what a stopped trace leaves for the Call Trace tab.
/// </summary>
public class LiveFuncsTraceTests
{
    private sealed class Gate(bool enabled) : IExperimentalGate
    {
        public bool IsEnabled { get; set; } = enabled;
        public int SnapshotQuotaMb { get; set; }
        public bool TeardownOwed { get; set; }
        public bool IsLocked => false;
        public void Lock() { }
        public event EventHandler? Changed { add { } remove { } }
    }

    private sealed class FakeDumpService : StubDumpService, IDumpService
    {
        public int StartCalls { get; private set; }
        public TraceStartOptions? LastTrace { get; private set; }
        public bool LastStartHadTraceArgument { get; private set; }
        public TraceInfo? StopTrace { get; set; }
        public PeProfileResult NextGet { get; set; } = new();
        /// <summary>A DLL that predates the trace: it ignores the `trace` key and answers no trace object.</summary>
        public bool StartOmitsTrace { get; set; }
        public bool StartThrows { get; set; }
        /// <summary>What the traced Start's reply says the DLL left out of the ticks.</summary>
        public int StartTickedDropped { get; set; }
        public bool StopThrows { get; set; }
        /// <summary>[LIVEFUNCS-STEP2] A DLL that predates names: it answers the trace but no trace.names.</summary>
        public bool StartOmitsNames { get; set; }
        public List<ulong> Released { get; } = new();
        public int StopCalls { get; private set; }
        /// <summary>When set, a stop's reply waits for it: the reply still in flight while the user acts.</summary>
        public TaskCompletionSource<TraceInfo?>? HeldStop { get; set; }

        Task IDumpService.PeTraceReleaseAsync(ulong gen, CancellationToken ct)
        {
            Released.Add(gen);
            return Task.CompletedTask;
        }

        public override Task<PeProfileStartResult> PeProfileStartAsync(CancellationToken ct = default)
        {
            StartCalls++;
            LastTrace = null;
            LastStartHadTraceArgument = false;
            return Task.FromResult(new PeProfileStartResult { HookActive = true });
        }

        Task<PeProfileStartResult> IDumpService.PeProfileStartAsync(TraceStartOptions? trace, CancellationToken ct)
        {
            StartCalls++;
            LastTrace = trace;
            LastStartHadTraceArgument = true;
            if (StartThrows) throw new InvalidOperationException("The game process could not spare the buffer.");
            return Task.FromResult(new PeProfileStartResult
            {
                HookActive = true,
                Trace = trace == null || StartOmitsTrace ? null
                    : new TraceInfo
                    {
                        Allocated = true, Tracing = true, Gen = 1, TickedDropped = StartTickedDropped,
                        Names = StartOmitsNames || (trace.TickedNames.Count == 0 && trace.Snapshots == null) ? null
                            : new StartNames { Ticks = trace.TickedNames.Count, Chosen = trace.Snapshots?.Funcs.Count ?? 0 },
                    },
            });
        }

        public override Task PeProfileStopAsync(CancellationToken ct = default) => Task.CompletedTask;

        Task<TraceInfo?> IDumpService.PeProfileStopWithTraceAsync(CancellationToken ct)
        {
            StopCalls++;
            if (HeldStop != null) return HeldStop.Task;
            return StopThrows ? throw new InvalidOperationException("pipe closed") : Task.FromResult(StopTrace);
        }

        public override Task<PeProfileResult> PeProfileGetAsync(int limit = 200, CancellationToken ct = default)
            => Task.FromResult(NextGet);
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

    private static (LiveFuncsViewModel vm, FakeDumpService dump) MakeVm(bool experimental = true,
                                                                         IPlatformService? platform = null)
    {
        var dump = new FakeDumpService();
        var vm = new LiveFuncsViewModel(dump, new NoopLogger(), platform, experimentalGate: new Gate(experimental));
        return (vm, dump);
    }

    private static PeProfileEntry Row(string cls, string func, string addr, long count = 10)
        => new() { ClassName = cls, FuncName = func, FuncAddr = addr, Count = count };

    private static PeProfileResult ResultOf(long? windowMs, params PeProfileEntry[] entries) => new()
    {
        DistinctFuncs = entries.Length,
        TotalCalls = entries.Sum(e => e.Count),
        WindowMs = windowMs,
        Entries = entries.ToList(),
    };

    private static async Task RecordOnce(LiveFuncsViewModel vm)
    {
        await vm.StartCommand.ExecuteAsync(null);
        await vm.StopCommand.ExecuteAsync(null);
    }

    [Fact]
    public async Task Without_the_experimental_tabs_a_Start_asks_for_no_trace()
    {
        var (vm, dump) = MakeVm(experimental: false);
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.False(vm.TraceAvailable);
        Assert.False(dump.LastStartHadTraceArgument);
    }

    [Fact]
    public async Task With_Trace_off_a_Start_asks_for_no_trace()
    {
        var (vm, dump) = MakeVm();
        await vm.StartCommand.ExecuteAsync(null);
        Assert.False(dump.LastStartHadTraceArgument);
    }

    [Fact]
    public async Task The_first_traced_Start_has_nothing_to_tick_and_does_not_ask()
    {
        var (vm, dump) = MakeVm();
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(0, asked);
        Assert.NotNull(dump.LastTrace);
        Assert.Empty(dump.LastTrace!.Ticked);
        Assert.Equal(64L << 20, dump.LastTrace.Bytes);   // the default, 2^6 MB
    }

    [Fact]
    public async Task With_rows_to_tick_and_none_ticked_it_asks_and_Cancel_starts_nothing_and_asks_again()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);   // the table now has rows
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(false); };
        vm.TraceEnabled = true;
        int startsBefore = dump.StartCalls;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(1, asked);
        Assert.Equal(startsBefore, dump.StartCalls);
        Assert.False(vm.IsRecording);

        await vm.StartCommand.ExecuteAsync(null);   // Cancel did not count as asked
        Assert.Equal(2, asked);
    }

    [Fact]
    public async Task Confirmed_once_a_later_Start_with_nothing_ticked_runs_without_asking()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;

        await RecordOnce(vm);
        await RecordOnce(vm);
        Assert.Equal(1, asked);
        Assert.NotNull(dump.LastTrace);
        Assert.Empty(dump.LastTrace!.Ticked);
    }

    [Fact]
    public async Task Without_a_confirm_hook_a_Start_that_needs_the_question_does_not_start()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        vm.TraceEnabled = true;
        int startsBefore = dump.StartCalls;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(startsBefore, dump.StartCalls);
    }

    [Fact]
    public async Task Ticked_functions_are_sent_by_address_and_nothing_is_asked()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"), Row("Pawn", "Tick", "0x200"));
        await RecordOnce(vm);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;
        vm.TraceExcludePerFrame = true;
        vm.TraceBufferExponent = 7;

        vm.ToggleTickCommand.Execute(vm.Results.Single(r => r.FuncName == "Jump"));
        Assert.Equal(new[] { "Character::Jump" }, vm.TickedFunctions);
        await vm.StartCommand.ExecuteAsync(null);

        Assert.Equal(0, asked);
        Assert.Equal(new[] { "0x100" }, dump.LastTrace!.Ticked);
        Assert.True(dump.LastTrace.ExcludePerFrame);
        Assert.Equal(128L << 20, dump.LastTrace.Bytes);
    }

    [Fact]
    public async Task Ticks_survive_a_fetch_and_follow_the_functions_new_address()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single());
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x180"), Row("Pawn", "Tick", "0x200"));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.True(vm.Results.Single(r => r.FuncName == "Jump").IsTicked);
        Assert.False(vm.Results.Single(r => r.FuncName == "Tick").IsTicked);
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(new[] { "0x180" }, dump.LastTrace!.Ticked);
    }

    [Fact]
    public async Task Ticking_is_refused_while_recording_and_ticking_twice_unticks()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        var row = vm.Results.Single();
        vm.ToggleTickCommand.Execute(row);
        vm.ToggleTickCommand.Execute(row);
        Assert.Empty(vm.TickedFunctions);
        Assert.False(row.IsTicked);

        await vm.StartCommand.ExecuteAsync(null);
        vm.ToggleTickCommand.Execute(row);
        Assert.Empty(vm.TickedFunctions);
    }

    [Fact]
    public void The_buffer_slider_is_32_to_512_MB()
    {
        var (vm, _) = MakeVm();
        vm.TraceBufferExponent = 2;
        Assert.Equal(LiveFuncsViewModel.TraceBufferMinExponent, vm.TraceBufferExponent);
        Assert.Equal(32, vm.TraceBufferMb);
        vm.TraceBufferExponent = 12;
        Assert.Equal(512, vm.TraceBufferMb);
    }

    [Fact]
    public async Task The_estimate_comes_from_the_last_fetchs_call_rate()
    {
        Assert.Equal(16.777216, LiveFuncsViewModel.EstimateSeconds(64L << 20, 50_000), 6);   // 64 MB / (50k/s * 80 B)
        Assert.Equal(0, LiveFuncsViewModel.EstimateSeconds(64L << 20, 0));

        // The text itself is en.axaml's (Res has no application in a unit test); the number behind it is this.
        var (vm, dump) = MakeVm();
        var raised = new List<string?>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName);
        dump.NextGet = ResultOf(10_000, Row("Pawn", "Tick", "0x200", count: 500_000));   // 50,000 calls/s
        await RecordOnce(vm);
        Assert.Equal(50_000, vm.LastCallsPerSecond, 3);
        Assert.Contains(nameof(LiveFuncsViewModel.TraceEstimate), raised);

        raised.Clear();
        vm.TraceBufferExponent = 8;
        Assert.Contains(nameof(LiveFuncsViewModel.TraceEstimate), raised);
    }

    [Fact]
    public async Task An_older_DLL_without_window_ms_gives_no_rate()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(null, Row("Pawn", "Tick", "0x200", count: 500_000));
        await RecordOnce(vm);
        Assert.Equal(0, vm.LastCallsPerSecond);
    }

    [Fact]
    public async Task A_stopped_trace_is_offered_to_the_Call_Trace_tab()
    {
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 1000, FirstValid = 200 };
        bool navigated = false;
        vm.NavigateToCallTrace += () => navigated = true;

        await RecordOnce(vm);
        Assert.True(vm.HasTraceToOpen);
        Assert.Same(dump.StopTrace, vm.LastTraceInfo);
        vm.OpenCallTraceCommand.Execute(null);
        Assert.True(navigated);

        // A Start clears the offer until the next traced Stop.
        await vm.StartCommand.ExecuteAsync(null);
        Assert.False(vm.HasTraceToOpen);
    }

    [Fact]
    public async Task A_stop_that_could_not_quiesce_offers_nothing()
    {
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = false, Written = 1000 };
        await RecordOnce(vm);
        Assert.False(vm.HasTraceToOpen);
        Assert.False(vm.LastTraceInfo!.Quiesced);
    }

    [Fact]
    public async Task An_untraced_recording_offers_no_trace()
    {
        var (vm, dump) = MakeVm();
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 1000 };   // a stale one
        await RecordOnce(vm);
        Assert.False(vm.HasTraceToOpen);
    }

    [Fact]
    public void The_trace_settings_persist_through_the_main_window_and_default_off_at_64_MB()
    {
        // MainWindowViewModel cannot be built in a unit test; pin its persistence sites by source.
        var root = new DirectoryInfo(AppContext.BaseDirectory);
        while (root is not null && !File.Exists(Path.Combine(root.FullName, "build.ps1"))) root = root.Parent;
        Assert.NotNull(root);
        var src = File.ReadAllText(Path.Combine(root!.FullName, "ui", "UE5DumpUI", "ViewModels", "MainWindowViewModel.cs"));
        foreach (var p in new[] { "TraceEnabled", "TraceBufferExponent", "TraceExcludePerFrame" })
        {
            Assert.Contains($"nameof(LiveFuncsViewModel.{p})", src);
            Assert.Contains($"LiveFuncs.{p} = o.LiveFuncs.{p}", src);
            Assert.Contains($"o.LiveFuncs.{p} = LiveFuncs.{p}", src);
        }
        // The stored defaults are the view model's: a first run is the same with or without ui-options.json.
        var o = new LiveFuncsUiOptions();
        var (vm, _) = MakeVm();
        Assert.Equal(vm.TraceEnabled, o.TraceEnabled);
        Assert.Equal(vm.TraceBufferExponent, o.TraceBufferExponent);
        Assert.Equal(vm.TraceExcludePerFrame, o.TraceExcludePerFrame);
        Assert.False(o.TraceEnabled);
        Assert.Equal(6, o.TraceBufferExponent);
    }

    [Fact]
    public async Task A_DLL_that_armed_no_trace_is_not_reported_as_tracing()
    {
        // An older DLL ignores the `trace` key: the recording is plain, so Stop offers nothing to open.
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.StartOmitsTrace = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 50 };   // a stale one
        await RecordOnce(vm);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
    }

    [Fact]
    public async Task A_refused_traced_Start_withdraws_the_offer_of_the_previous_trace()
    {
        // The DLL releases the previous trace before it tries the new buffer.
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 50 };
        await RecordOnce(vm);
        Assert.True(vm.HasTraceToOpen);

        dump.StartThrows = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.False(vm.IsRecording);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
    }

    [Fact]
    public async Task A_stop_that_fails_on_leaving_the_tab_reports_no_earlier_trace()
    {
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 50 };
        await RecordOnce(vm);
        Assert.NotNull(vm.LastTraceInfo);

        await vm.StartCommand.ExecuteAsync(null);
        dump.StopThrows = true;
        vm.OnLeavingTab();
        await vm.PendingAutoStop;
        Assert.Null(vm.LastTraceInfo);   // the earlier recording's trace is not this one's
        Assert.False(vm.HasTraceToOpen);
    }

    [Fact]
    public async Task Rows_that_share_a_name_tick_together_and_send_every_address()
    {
        // pe_profile_get names a class by its short name, so two Blueprint classes in different folders can give two
        // rows with the same Class::Func: a tick is by name, so both rows show it and both addresses are traced.
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("BP_Door_C", "Open", "0x100"), Row("BP_Door_C", "Open", "0x200"),
                                Row("Pawn", "Tick", "0x300"));
        await RecordOnce(vm);
        var doors = vm.Results.Where(r => r.FuncName == "Open").ToList();
        vm.ToggleTickCommand.Execute(doors[1]);
        Assert.True(doors[0].IsTicked && doors[1].IsTicked);
        Assert.Equal(new[] { "BP_Door_C::Open" }, vm.TickedFunctions);

        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(new[] { "0x100", "0x200" }, dump.LastTrace!.Ticked.OrderBy(a => a).ToArray());
        await vm.StopCommand.ExecuteAsync(null);

        vm.ToggleTickCommand.Execute(vm.Results.First(r => r.FuncName == "Open"));
        Assert.All(vm.Results, r => Assert.False(r.IsTicked));
        Assert.Empty(vm.TickedFunctions);
    }

    // [TRACE-UI-LOAD-MEMORY] What a full buffer costs, beside the slider, from the buffer alone -- before any
    // recording, at any call rate: the game holds N MB from Start; the UI holds the window and the trace's columns
    // while it loads (about twice N, plus a page in flight) and the columns after (about N).
    // "Up to" is 2.25 x N + 45 over the load's start (333 at 128 MB, 1,197 at 512 MB), above what a full live load
    // peaks at over its start (303 and 1,054 MB on Avowed); a freshly started UI adds what it already held before the
    // load (about 150 MB).
    [Theory]
    [InlineData(5, 32, 117, 32)]
    [InlineData(6, 64, 189, 64)]
    [InlineData(9, 512, 1197, 512)]
    public void The_memory_estimate_comes_from_the_buffer_alone(int exponent, int gameMb, int uiPeakMb, int uiHeldMb)
    {
        var (vm, _) = MakeVm();
        Assert.Equal(0, vm.LastCallsPerSecond);   // no recording yet
        vm.TraceBufferExponent = exponent;
        Assert.Equal(gameMb, vm.TraceGameMb);
        Assert.Equal(uiPeakMb, vm.TraceUiPeakMb);
        Assert.Equal(uiHeldMb, vm.TraceUiHeldMb);
    }

    [Fact]
    public async Task Above_the_available_memory_the_estimate_warns_and_Start_still_starts()
    {
        var platform = new MockPlatformService(Path.GetTempPath()) { AvailablePhysicalMemory = 1L << 30 };   // 1 GB
        var (vm, dump) = MakeVm(platform: platform);
        vm.TraceEnabled = true;
        vm.TraceBufferExponent = 9;   // 512 MB in the game and about 1 GB in the UI: more than 1 GB free
        Assert.True(vm.TraceMemoryOverAvailable);

        int reads = platform.AvailableMemoryReads;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.True(vm.IsRecording);                      // a warning, never a refusal
        Assert.Equal(1, dump.StartCalls);
        Assert.True(platform.AvailableMemoryReads > reads);   // read again at Start: memory moves while the slider waits

        await vm.StopCommand.ExecuteAsync(null);
        vm.TraceBufferExponent = 5;
        Assert.False(vm.TraceMemoryOverAvailable);        // 32 MB + about 110 MB fits in 1 GB
    }

    private sealed class RaisingGate : IExperimentalGate
    {
        public bool IsEnabled { get; set; }
        public int SnapshotQuotaMb { get; set; }
        public bool TeardownOwed { get; set; }
        public bool IsLocked => false;
        public void Lock() { }
        public event EventHandler? Changed;
        public void Turn(bool on) { IsEnabled = on; Changed?.Invoke(this, EventArgs.Empty); }
    }

    [Fact]
    public void The_free_memory_is_read_again_when_the_tab_is_shown_and_when_the_experimental_tabs_come_on()
    {
        // Read once at startup, the line would keep a figure from before the game was launched.
        var platform = new MockPlatformService(Path.GetTempPath()) { AvailablePhysicalMemory = 64L << 30 };
        var gate = new RaisingGate();
        var vm = new LiveFuncsViewModel(new FakeDumpService(), new NoopLogger(), platform, experimentalGate: gate);
        vm.TraceBufferExponent = 9;
        Assert.False(vm.TraceMemoryOverAvailable);

        platform.AvailablePhysicalMemory = 1L << 30;   // the game came up and took the rest
        vm.OnEnteringTab();
        Assert.True(vm.TraceMemoryOverAvailable);

        platform.AvailablePhysicalMemory = 64L << 30;
        int reads = platform.AvailableMemoryReads;
        gate.Turn(true);
        Assert.True(platform.AvailableMemoryReads > reads);
        Assert.False(vm.TraceMemoryOverAvailable);
    }

    [Fact]
    public void With_plenty_of_memory_or_none_known_there_is_no_warning()
    {
        var plenty = new MockPlatformService(Path.GetTempPath()) { AvailablePhysicalMemory = 64L << 30 };
        var (vm, _) = MakeVm(platform: plenty);
        vm.TraceBufferExponent = 9;
        Assert.False(vm.TraceMemoryOverAvailable);

        var (vm2, _) = MakeVm();   // no platform service: unknown, so no warning
        vm2.TraceBufferExponent = 9;
        Assert.False(vm2.TraceMemoryOverAvailable);
    }

    [Fact]
    public void The_UI_figures_say_they_are_a_reference_from_the_developers_PC()
    {
        // The game's N MB is the buffer itself, but the UI's peak and what it keeps come from one machine; another PC,
        // game or trace can differ, and every place that shows them says so.
        var strings = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        foreach (var key in new[] { "str.LF.Trace.Memory", "str.LF.Trace.MemoryOver", "str.LF.Trace.MemoryWarnStart",
                                    "str.Tip.LF.Trace.Memory" })
        {
            var m = System.Text.RegularExpressions.Regex.Match(strings, $"x:Key=\"{key.Replace(".", "\\.")}\">([^<]*)<");
            Assert.True(m.Success, key);
            Assert.Contains("measured on the developer's PC", m.Groups[1].Value, StringComparison.Ordinal);
        }
    }

    // [TRACE-UNLOADED-NAMES] A function the game unloaded since it fired keeps its row, named from its first call,
    // but its address is dead: never ticked, never sent.
    private static PeProfileEntry Unloaded(string cls, string func, string addr, long count = 10)
        => new() { ClassName = cls, FuncName = func, FuncAddr = addr, Count = count, IsUnloaded = true };

    private static PeProfileEntry Keyed(PeProfileEntry e, NameKey key) => new()
    {
        ClassName = e.ClassName, FuncName = e.FuncName, FuncAddr = e.FuncAddr, Count = e.Count, IsUnloaded = e.IsUnloaded,
        FnameKey = key, ParmsSize = e.ParmsSize,
    };

    [Fact]
    public async Task An_unloaded_keyed_row_ticks_by_name_and_its_dead_address_is_never_sent()
    {
        // [LIVEFUNCS-STEP2] The name follows the function to wherever it loads next.
        var (vm, dump) = MakeVm();
        var key = new NameKey(70, 0, 90, 0);
        dump.NextGet = ResultOf(10_000, Keyed(Unloaded("WBP_Inventory_C", "OnOpen", "0x100"), key));
        await RecordOnce(vm);
        var dead = vm.Results.Single();

        vm.ToggleTickCommand.Execute(dead);
        Assert.Equal(new[] { "WBP_Inventory_C::OnOpen" }, vm.TickedFunctions);
        Assert.True(dead.IsTicked);
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.True(vm.IsRecording);
        Assert.Empty(dump.LastTrace!.Ticked);   // 0x100 is dead: never sent
        var named = Assert.Single(dump.LastTrace.TickedNames);
        Assert.Equal(key, Assert.Single(named.Keys));
    }

    [Fact]
    public async Task An_unloaded_row_without_a_key_cannot_be_ticked_and_its_address_is_never_sent()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Unloaded("WBP_Inventory_C", "OnOpen", "0x100"),
                                Row("WBP_Inventory_C", "OnOpen", "0x180"));
        await RecordOnce(vm);
        var dead = vm.Results.Single(r => r.IsUnloaded);
        var live = vm.Results.Single(r => !r.IsUnloaded);

        vm.ToggleTickCommand.Execute(dead);
        Assert.Empty(vm.TickedFunctions);
        Assert.False(dead.IsTicked);

        // Ticking the live row of the same name ticks the name, but only the live address goes to the DLL.
        vm.ToggleTickCommand.Execute(live);
        Assert.True(live.IsTicked);
        Assert.False(dead.IsTicked);
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(new[] { "0x180" }, dump.LastTrace!.Ticked.ToArray());
    }

    [Fact]
    public async Task A_ticked_function_that_unloaded_is_traced_by_name_without_asking()
    {
        var (vm, dump) = MakeVm();
        var key = new NameKey(70, 0, 90, 0);
        dump.NextGet = ResultOf(10_000, Keyed(Row("WBP_Inventory_C", "OnOpen", "0x100"), key), Row("Character", "Jump", "0x200"));
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single(r => r.FuncName == "OnOpen"));
        dump.NextGet = ResultOf(10_000, Keyed(Unloaded("WBP_Inventory_C", "OnOpen", "0x100"), key), Row("Character", "Jump", "0x200"));
        await RecordOnce(vm);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(0, asked);
        Assert.True(vm.IsRecording);
        Assert.Empty(dump.LastTrace!.Ticked);
        Assert.Equal(key, Assert.Single(Assert.Single(dump.LastTrace.TickedNames).Keys));
    }

    [Fact]
    public async Task Names_sent_to_a_DLL_that_ignores_them_stop_the_recording_and_release_it()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Keyed(Row("Character", "Jump", "0x200"), new NameKey(1, 0, 2, 0)));
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single());
        dump.StartOmitsNames = true;
        dump.StopTrace = new TraceInfo { Allocated = true, Gen = 1 };
        vm.TraceEnabled = true;
        int stopsBefore = dump.StopCalls;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.False(vm.IsRecording);
        Assert.Equal(stopsBefore + 1, dump.StopCalls);
        Assert.Equal(new[] { 1UL }, dump.Released);
    }

    [Fact]
    public async Task A_ticked_keyless_function_that_unloaded_sends_no_dead_address_and_is_not_traced_as_every_call()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("WBP_Inventory_C", "OnOpen", "0x100"), Row("Character", "Jump", "0x200"));
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single(r => r.FuncName == "OnOpen"));
        // The next recording finds it unloaded: the inventory closed before Stop.
        dump.NextGet = ResultOf(10_000, Unloaded("WBP_Inventory_C", "OnOpen", "0x100"), Row("Character", "Jump", "0x200"));
        await RecordOnce(vm);
        Assert.Equal(new[] { "WBP_Inventory_C::OnOpen" }, vm.TickedFunctions);   // the tick stays, by name
        Assert.False(vm.Results.Single(r => r.FuncName == "OnOpen").IsTicked);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;
        int startsBefore = dump.StartCalls;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(0, asked);                        // not the nothing-ticked question: something IS ticked
        Assert.Equal(startsBefore, dump.StartCalls);   // and not a trace of every call either: refused
        Assert.False(vm.IsRecording);

        // Loaded again, at a new address: the tick follows it.
        vm.TraceEnabled = false;
        dump.NextGet = ResultOf(10_000, Row("WBP_Inventory_C", "OnOpen", "0x900"));
        await RecordOnce(vm);
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(new[] { "0x900" }, dump.LastTrace!.Ticked.ToArray());
    }

    [Fact]
    public async Task A_traced_Start_says_how_many_ticks_the_DLL_left_out()
    {
        // A tick whose function unloaded after the last fetch (its row cut by the fetch limit) is caught by
        // the DLL at Start; the UI says so instead of tracing fewer functions in silence.
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"), Row("WBP_Inventory_C", "OnOpen", "0x200"));
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single(r => r.FuncName == "Jump"));
        vm.ToggleTickCommand.Execute(vm.Results.Single(r => r.FuncName == "OnOpen"));
        dump.StartTickedDropped = 1;
        vm.TraceEnabled = true;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.True(vm.IsRecording);
        Assert.Equal(1, vm.LastTickedDropped);
    }

    [Fact]
    public async Task Unloaded_rows_with_a_key_are_something_to_tick_so_the_question_is_asked()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Keyed(Unloaded("WBP_Inventory_C", "OnOpen", "0x100"), new NameKey(7, 0, 9, 0)));
        await RecordOnce(vm);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(false); };
        vm.TraceEnabled = true;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(1, asked);
        Assert.False(vm.IsRecording);
    }

    [Fact]
    public async Task With_only_unloaded_rows_there_is_nothing_to_tick_and_nothing_is_asked()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Unloaded("WBP_Inventory_C", "OnOpen", "0x100"));
        await RecordOnce(vm);
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(false); };
        vm.TraceEnabled = true;

        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(0, asked);
        Assert.True(vm.IsRecording);
        Assert.Empty(dump.LastTrace!.Ticked);
    }

    [Fact]
    public async Task Rows_from_an_earlier_connection_lose_their_ticks_and_cannot_be_ticked()
    {
        // Their addresses belong to a process that is gone: a tick on one would send a dead address.
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        var row = vm.Results.Single();
        vm.ToggleTickCommand.Execute(row);
        Assert.True(row.IsTicked);

        vm.ResetOnDisconnect();
        Assert.False(row.IsTicked);
        Assert.False(vm.CanTick);
        vm.ToggleTickCommand.Execute(row);
        Assert.False(row.IsTicked);
        Assert.Empty(vm.TickedFunctions);

        // A fetch in the new connection brings fresh rows, and ticking works again.
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x180"));
        await vm.RefreshCommand.ExecuteAsync(null);
        Assert.True(vm.CanTick);
        vm.ToggleTickCommand.Execute(vm.Results.Single());
        Assert.Equal(new[] { "Character::Jump" }, vm.TickedFunctions);
    }

    [Fact]
    public async Task Rows_from_an_earlier_connection_are_nothing_to_tick_for_the_question()
    {
        var (vm, dump) = MakeVm();
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        await RecordOnce(vm);
        vm.ResetOnDisconnect();
        int asked = 0;
        vm.ConfirmTraceAllCalls = () => { asked++; return Task.FromResult(true); };
        vm.TraceEnabled = true;
        await vm.StartCommand.ExecuteAsync(null);
        Assert.Equal(0, asked);
        Assert.NotNull(dump.LastTrace);
    }

    [Fact]
    public async Task A_disconnect_drops_the_ticks_the_offer_and_the_rate()
    {
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        dump.NextGet = ResultOf(10_000, Row("Character", "Jump", "0x100"));
        dump.StopTrace = new TraceInfo { Allocated = true, Quiesced = true, Written = 10 };
        await RecordOnce(vm);
        vm.ToggleTickCommand.Execute(vm.Results.Single());

        vm.ResetOnDisconnect();
        Assert.Empty(vm.TickedFunctions);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
        Assert.Equal(0, vm.LastCallsPerSecond);
    }

    // ---- [LF-EXPOFF-TRACE] The defence line behind the System tab's box: a trace kept while the features were on, and
    // then they are off by any path, is neither offered nor opened, and the status line drops its sentences. The Call
    // Trace tab is hidden then, and opening its content anyway would bypass the opt-out. [EXPOFF-ROUND3-PAUSED] And the
    // DLL gives the trace back at once, so nothing returns when they are on again.

    /// <summary>Trace on, a Stop that keeps <paramref name="firstValid"/>..1000, the strings by their keys, and an
    /// experimental switch the test flips.</summary>
    private static (LiveFuncsViewModel vm, RaisingGate gate) MakeSwitchable(ulong firstValid = 0)
    {
        var (vm, gate, _) = MakeSwitchableWithDll(firstValid);
        return (vm, gate);
    }

    /// <summary>The generation of the trace a switchable recording keeps.</summary>
    private const ulong KeptGen = 7;

    private static (LiveFuncsViewModel vm, RaisingGate gate, FakeDumpService dump) MakeSwitchableWithDll(ulong firstValid = 0)
        => MakeSwitchableStoppingWith(new TraceInfo
        {
            Allocated = true, Quiesced = true, Written = 1000, FirstValid = firstValid, Gen = KeptGen,
        });

    [Theory]
    [InlineData(0UL, "str.LF.Trace.KeptAll")]
    [InlineData(200UL, "str.LF.Trace.KeptLast")]
    public async Task Off_a_kept_trace_is_released_and_neither_offered_nor_opened_again(ulong firstValid, string kept)
    {
        var (vm, gate, dump) = MakeSwitchableWithDll(firstValid);
        int navigated = 0;
        vm.NavigateToCallTrace += () => navigated++;
        await RecordOnce(vm);
        string on = vm.StatusText;
        Assert.Contains(kept, on, StringComparison.Ordinal);
        Assert.True(vm.CanOpenCallTrace);

        var raised = new List<string>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName ?? "");
        gate.Turn(false);
        // An untick tears down at once what the features keep: the buffer and its parameter block go back to the game
        // now, not at the next Start or when the client leaves.
        Assert.Equal(new[] { KeptGen }, dump.Released);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
        Assert.False(vm.CanOpenCallTrace);
        Assert.Contains(nameof(LiveFuncsViewModel.CanOpenCallTrace), raised);
        Assert.Contains(nameof(LiveFuncsViewModel.StatusText), raised);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        // What is left is the Stop's own line: exactly what came before the sentences, not a blank one.
        Assert.NotEmpty(vm.StatusText);
        Assert.StartsWith(vm.StatusText + " " + kept, on, StringComparison.Ordinal);
        vm.OpenCallTraceCommand.Execute(null);
        Assert.Equal(0, navigated);

        // On again: the trace is gone, so neither the offer nor the sentences come back, and nothing is released twice.
        string off = vm.StatusText;
        gate.Turn(true);
        Assert.False(vm.CanOpenCallTrace);
        Assert.Equal(off, vm.StatusText);
        Assert.Single(dump.Released);
    }

    [Fact]
    public async Task A_change_that_leaves_the_features_on_keeps_the_trace()
    {
        // The gate raises Changed for its session lock too, with the features still on.
        var (vm, gate, dump) = MakeSwitchableWithDll();
        await RecordOnce(vm);
        gate.Turn(true);
        Assert.Empty(dump.Released);
        Assert.True(vm.CanOpenCallTrace);
    }

    [Fact]
    public async Task Off_a_trace_that_could_not_be_stopped_cleanly_is_released_too()
    {
        // Not offered, as it will not be read -- but the DLL still holds its buffer.
        var (vm, gate, dump) = MakeSwitchableStoppingWith(
            new TraceInfo { Allocated = true, Quiesced = false, Written = 1000, Gen = KeptGen });
        await RecordOnce(vm);
        Assert.Contains("str.LF.Trace.NotQuiesced", vm.StatusText, StringComparison.Ordinal);

        gate.Turn(false);
        Assert.Equal(new[] { KeptGen }, dump.Released);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        gate.Turn(true);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_status_that_replaced_the_Stops_is_left_alone_by_the_switch()
    {
        var (vm, gate) = MakeSwitchable();
        await RecordOnce(vm);
        vm.ClearCommand.Execute(null);
        string cleared = vm.StatusText;

        gate.Turn(false);
        Assert.Equal(cleared, vm.StatusText);
        gate.Turn(true);
        Assert.Equal(cleared, vm.StatusText);   // the Stop's trace sentences do not come back over a later status
    }

    [Fact]
    public async Task The_stop_on_leaving_the_tab_keeps_a_trace_the_untick_releases_for_good()
    {
        // Reaching the System tab's box leaves this tab, so this is the path an untick takes.
        var (vm, gate, dump) = MakeSwitchableWithDll();
        await vm.StartCommand.ExecuteAsync(null);
        vm.OnLeavingTab();
        await vm.PendingAutoStop;
        Assert.Contains("str.LF.Trace.KeptAll", vm.StatusText, StringComparison.Ordinal);

        gate.Turn(false);
        Assert.Equal(new[] { KeptGen }, dump.Released);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.False(vm.CanOpenCallTrace);
        gate.Turn(true);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.False(vm.CanOpenCallTrace);
    }

    /// <summary>The untick releases only a trace the last Stop's reply already brought, and
    /// a reply can still be in flight when the box is unticked -- Linie's stop waits up to two seconds for the hooks to
    /// leave. What lands after the untick is given back as it lands, as the untick would have done.</summary>
    private static async Task AssertGivenBackAsItLands(LiveFuncsViewModel vm, RaisingGate gate, FakeDumpService dump,
                                                       TaskCompletionSource<TraceInfo?> stop, TraceInfo? reply, Task stopping)
    {
        Assert.Empty(dump.Released);   // nothing was kept yet for the untick to give back
        stop.SetResult(reply);
        await stopping;
        Assert.Equal(new[] { KeptGen }, dump.Released);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
        Assert.False(vm.CanOpenCallTrace);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);

        // On again: the trace is gone, so neither the offer nor the sentences come back, and nothing is released twice.
        gate.Turn(true);
        Assert.False(vm.CanOpenCallTrace);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.Single(dump.Released);
    }

    [Fact]
    public async Task A_Stop_whose_reply_lands_after_an_untick_gives_its_trace_back()
    {
        // Stop clicked, then the System tab and its box before the reply came back.
        var (vm, gate, dump) = MakeSwitchableWithDll();
        await vm.StartCommand.ExecuteAsync(null);
        var stop = new TaskCompletionSource<TraceInfo?>();
        dump.HeldStop = stop;
        var stopping = vm.StopCommand.ExecuteAsync(null);
        gate.Turn(false);
        await AssertGivenBackAsItLands(vm, gate, dump, stop, dump.StopTrace, stopping);
    }

    [Fact]
    public async Task The_stop_on_leaving_the_tab_whose_reply_lands_after_the_untick_gives_its_trace_back()
    {
        // Reaching the System tab's box leaves this tab, which sends the stop: the untick can beat its reply.
        var (vm, gate, dump) = MakeSwitchableWithDll();
        await vm.StartCommand.ExecuteAsync(null);
        var stop = new TaskCompletionSource<TraceInfo?>();
        dump.HeldStop = stop;
        vm.OnLeavingTab();
        gate.Turn(false);
        await AssertGivenBackAsItLands(vm, gate, dump, stop, dump.StopTrace, vm.PendingAutoStop);
        Assert.Contains("auto-stopped", vm.StatusText, StringComparison.Ordinal);   // the stop's own line stays
    }

    [Theory]
    [InlineData("empty", "str.LF.Trace.Empty")]
    [InlineData("not allocated", "str.LF.Trace.NoneKept")]
    [InlineData("no trace object", "str.LF.Trace.NoneKept")]
    public async Task A_reply_that_lands_after_an_untick_with_no_buffer_releases_nothing(string stop, string key)
    {
        // The same rule as an untick after the reply: the DLL holds nothing for these, so nothing is sent, and the
        // sentences follow the switch.
        TraceInfo? info = stop switch
        {
            "empty" => new TraceInfo { Allocated = true, Quiesced = true, Written = 0, Gen = KeptGen },
            "not allocated" => new TraceInfo { Allocated = false, Quiesced = true, Written = 1000, Gen = KeptGen },
            _ => null,
        };
        var (vm, gate, dump) = MakeSwitchableStoppingWith(info);
        await vm.StartCommand.ExecuteAsync(null);
        var held = new TaskCompletionSource<TraceInfo?>();
        dump.HeldStop = held;
        var stopping = vm.StopCommand.ExecuteAsync(null);
        gate.Turn(false);
        held.SetResult(info);
        await stopping;
        Assert.Empty(dump.Released);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        gate.Turn(true);
        Assert.Contains(key, vm.StatusText, StringComparison.Ordinal);
        Assert.Empty(dump.Released);
    }

    [Fact]
    public async Task A_reply_that_lands_after_an_untick_and_a_tick_keeps_its_trace()
    {
        // On again before the reply landed: the features are on when it does, so the trace is offered as usual.
        var (vm, gate, dump) = MakeSwitchableWithDll();
        await vm.StartCommand.ExecuteAsync(null);
        var stop = new TaskCompletionSource<TraceInfo?>();
        dump.HeldStop = stop;
        vm.OnLeavingTab();
        gate.Turn(false);
        gate.Turn(true);
        stop.SetResult(dump.StopTrace);
        await vm.PendingAutoStop;
        Assert.Empty(dump.Released);
        Assert.True(vm.CanOpenCallTrace);
        Assert.Contains("str.LF.Trace.KeptAll", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task The_offer_is_raised_when_a_trace_is_kept_and_when_it_is_withdrawn()
    {
        var (vm, _) = MakeSwitchable();
        var raised = new List<string>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName ?? "");
        await RecordOnce(vm);
        Assert.True(vm.CanOpenCallTrace);
        Assert.Contains(nameof(LiveFuncsViewModel.CanOpenCallTrace), raised);

        raised.Clear();
        vm.ResetOnDisconnect();
        Assert.False(vm.CanOpenCallTrace);
        Assert.Contains(nameof(LiveFuncsViewModel.CanOpenCallTrace), raised);
    }

    /// <summary>A traced Stop that reports <paramref name="stop"/>, the strings by their keys, and an experimental switch
    /// the test flips.</summary>
    private static (LiveFuncsViewModel vm, RaisingGate gate, FakeDumpService dump) MakeSwitchableStoppingWith(TraceInfo? stop)
    {
        var dump = new FakeDumpService { StopTrace = stop };
        var gate = new RaisingGate();
        gate.Turn(true);
        var vm = new LiveFuncsViewModel(dump, new NoopLogger(), experimentalGate: gate) { StringLookup = k => k };
        vm.TraceEnabled = true;
        return (vm, gate, dump);
    }

    /// <summary>The Stop sentences that offer nothing sit in the switched clause with the offer, so they are read across
    /// the switch here: otherwise keying the clause on the offer instead of the switch would pass.</summary>
    [Theory]
    [InlineData("empty", "str.LF.Trace.Empty")]
    [InlineData("not allocated", "str.LF.Trace.NoneKept")]
    [InlineData("no trace object", "str.LF.Trace.NoneKept")]
    public async Task The_Stops_sentences_that_offer_no_trace_follow_the_switch_too(string stop, string key)
    {
        TraceInfo? info = stop switch
        {
            "empty" => new TraceInfo { Allocated = true, Quiesced = true, Written = 0 },
            "not allocated" => new TraceInfo { Allocated = false, Quiesced = true, Written = 1000 },
            _ => null,
        };
        var (vm, gate, dump) = MakeSwitchableStoppingWith(info);
        await RecordOnce(vm);
        string on = vm.StatusText;
        Assert.Contains(key, on, StringComparison.Ordinal);
        Assert.False(vm.CanOpenCallTrace);

        gate.Turn(false);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.StartsWith(vm.StatusText + " " + key, on, StringComparison.Ordinal);
        Assert.Empty(dump.Released);   // the DLL holds no buffer for these
        gate.Turn(true);
        Assert.Equal(on, vm.StatusText);
    }

    /// <summary>A disconnect withdraws the offer AND the sentences: left behind, they would send the user to a trace the
    /// DLL dropped with the client, and a switch turned off and on again would put them back.</summary>
    [Fact]
    public async Task A_disconnect_takes_the_trace_sentences_off_the_status_line()
    {
        var (vm, _) = MakeSwitchable();
        await RecordOnce(vm);
        string on = vm.StatusText;

        vm.ResetOnDisconnect();
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.StartsWith(vm.StatusText + " str.LF.Trace.KeptAll", on, StringComparison.Ordinal);   // the Stop's own line
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task After_a_disconnect_a_re_tick_never_brings_back_a_dead_traces_sentences(bool offBeforeTheDisconnect)
    {
        var (vm, gate) = MakeSwitchable();
        await RecordOnce(vm);
        string on = vm.StatusText;

        if (offBeforeTheDisconnect) gate.Turn(false);
        vm.ResetOnDisconnect();
        if (!offBeforeTheDisconnect) gate.Turn(false);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);

        gate.Turn(true);
        Assert.DoesNotContain("str.LF.Trace.", vm.StatusText, StringComparison.Ordinal);
        Assert.False(vm.CanOpenCallTrace);
        Assert.StartsWith(vm.StatusText + " str.LF.Trace.KeptAll", on, StringComparison.Ordinal);
    }

    /// <summary>[TRACE-OFFER-FREED-2026-12-30] A Start sent before the leave-the-tab stop has answered: the DLL frees that stop's
    /// trace, so its late reply offers nothing to open.</summary>
    [Fact]
    public async Task A_Start_before_the_auto_stop_has_answered_offers_no_freed_trace()
    {
        var (vm, dump) = MakeVm();
        vm.TraceEnabled = true;
        var kept = new TraceInfo { Allocated = true, Quiesced = true, Written = 50, Gen = 3 };
        await vm.StartCommand.ExecuteAsync(null);
        var stop = new TaskCompletionSource<TraceInfo?>();
        dump.HeldStop = stop;
        vm.OnLeavingTab();
        vm.OnEnteringTab();

        vm.TraceEnabled = false;
        var starting = vm.StartCommand.ExecuteAsync(null);
        stop.SetResult(kept);
        await starting;
        await vm.PendingAutoStop;
        Assert.True(vm.IsRecording);
        Assert.False(vm.HasTraceToOpen);
        Assert.Null(vm.LastTraceInfo);
        Assert.DoesNotContain("auto-stopped", vm.StatusText, StringComparison.Ordinal);

        dump.HeldStop = null;
        await vm.StopCommand.ExecuteAsync(null);
        Assert.False(vm.HasTraceToOpen);
    }
}
