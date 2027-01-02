using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// VM-level tests for the Console panel — UFUNCTION(exec) discovery
/// (filters on FUNC_Exec = 0x00000200) + one-click invoke.
///
/// Coverage targets:
/// - Load filters to IsExec entries only, sorted by Class then Func.
/// - Filter text matches funcName OR className (case-insensitive
///   substring).
/// - RunSelectedAsync invokes InvokeFunctionAsync with the row's
///   className, no instance addr, and zero parmsSize.
/// - History gets one entry per Run, capped at MaxHistoryEntries.
/// - Commands with NumParms &gt; 0 raise RequestParameterInvoke
///   instead of invoking directly.
/// - RunCommandTextAsync resolves typed name + handles leading slash.
/// </summary>
public class ConsoleViewModelTests
{
    private sealed class FakeDumpService : StubDumpService
    {
        public AllFunctionsResult NextListResult { get; set; } = new();
        public InvokeFunctionResult NextInvokeResult { get; set; } =
            new() { Result = 0, Message = "ProcessEvent OK" };

        public int InvokeCallCount { get; private set; }
        public string LastInvokeClass { get; private set; } = "";
        public string LastInvokeFunc { get; private set; } = "";
        public int LastInvokeParmsSize { get; private set; }
        public string? LastInvokeInstanceAddr { get; private set; }

        /// <summary>Every instanceAddr passed to InvokeFunctionAsync, in
        /// call order — lets sticky-instance tests assert exactly when a
        /// pinned address was reused vs. a fresh null resolution.</summary>
        public List<string?> InstanceAddrHistory { get; } = new();

        /// <summary>Every classPath passed to InvokeFunctionAsync, in order.</summary>
        public List<string?> ClassPathHistory { get; } = new();

        /// <summary>[LEAD-CONSOLE-PIN-EXPECT-CLASS] Every expectClassAddr passed, in call order.</summary>
        public List<string?> ExpectClassHistory { get; } = new();

        /// <summary>Optional per-call result override; when set it takes
        /// precedence over <see cref="NextInvokeResult"/> for one call each.
        /// Used by the self-heal test to fail the pinned attempt + its retry
        /// while still pinning on an earlier success.</summary>
        public Queue<InvokeFunctionResult>? InvokeResultQueue { get; set; }

        /// <summary>[CONSOLE-PIN-THROWS] Per-call exceptions, dequeued BEFORE
        /// <see cref="InvokeResultQueue"/>. A null entry means "do not throw on this call".
        /// A dead pin does not come back as a failed result: DumpService.CheckResponse throws
        /// on the DLL's `ok:false, "Function not found"`, so a fake that can only return
        /// results cannot express that case at all.</summary>
        public Queue<Exception?>? InvokeThrowQueue { get; set; }

        // ── Debug Camera helper plumbing (logic lives DLL-side; the VM
        //    is a thin bridge over these two pipe calls) ─────────────────
        public int NextDebugCameraState { get; set; }          // get_debug_camera_state
        /// <summary>set_debug_camera result; null = echo (enable ? 1 : 0).</summary>
        public int? SetDebugCameraResult { get; set; }
        public List<bool> SetDebugCameraCalls { get; } = new();
        public int GetDebugCameraStateCallCount { get; private set; }

        public override Task<int> SetDebugCameraAsync(bool enable, CancellationToken ct = default)
        {
            SetDebugCameraCalls.Add(enable);
            return Task.FromResult(SetDebugCameraResult ?? (enable ? 1 : 0));
        }

        /// <summary>[INVOKE-NONSTATIC-ON-CDO] The DLL's verdict on a Force; null = an older DLL.</summary>
        public bool? SetDebugCameraOnTemplate { get; set; }

        /// <summary>[CONSOLE-ROWRUN-SELECTED] When set, every Force waits on it after it is recorded: a Force in
        /// flight.</summary>
        public TaskCompletionSource? ForceGate { get; set; }

        /// <summary>When set, the next Force throws it (after it is recorded): a pipe that broke mid-Force.</summary>
        public Exception? ForceThrow { get; set; }

        /// <summary>When set, every state query waits on it: a Refresh in flight.</summary>
        public TaskCompletionSource? QueryGate { get; set; }

        public override async Task<int> GetDebugCameraStateAsync(CancellationToken ct = default)
        {
            GetDebugCameraStateCallCount++;
            if (QueryGate is { } gate)
                await gate.Task;
            return NextDebugCameraState;
        }

        public override async Task<DebugCameraSetResult> SetDebugCameraDetailedAsync(bool enable, CancellationToken ct = default)
        {
            var state = await SetDebugCameraAsync(enable, ct);
            if (ForceThrow is { } boom)
            {
                ForceThrow = null;
                throw boom;
            }
            if (ForceGate is { } gate)
                await gate.Task;
            return new(state, SetDebugCameraOnTemplate);
        }

        public override Task<AllFunctionsResult> ListAllFunctionsAsync(
            bool gameOnly = true, int limit = 100000, CancellationToken ct = default)
        {
            return Task.FromResult(NextListResult);
        }

        /// <summary>[CONSOLE-ROWRUN-SELECTED] When set, every invoke waits on it: a run held in flight, as one waiting on
        /// a busy game thread is.</summary>
        public TaskCompletionSource? InvokeGate { get; set; }

        public override async Task<InvokeFunctionResult> InvokeFunctionAsync(
            string funcName, string? instanceAddr = null, string? className = null,
            int parmsSize = 0, string? paramsHex = null, bool directCall = false,
            IReadOnlyList<InvokeStringParam>? stringParams = null, string? expectClassAddr = null,
            string? classPath = null, CancellationToken ct = default)
        {
            InvokeCallCount++;
            LastInvokeFunc = funcName;
            LastInvokeClass = className ?? "";
            LastInvokeParmsSize = parmsSize;
            LastInvokeInstanceAddr = instanceAddr;
            InstanceAddrHistory.Add(instanceAddr);
            ClassPathHistory.Add(classPath);
            ExpectClassHistory.Add(expectClassAddr);
            if (InvokeGate is { } gate)
                await gate.Task;
            if (InvokeThrowQueue is { Count: > 0 } && InvokeThrowQueue.Dequeue() is { } boom)
                throw boom;
            var result = (InvokeResultQueue is { Count: > 0 })
                ? InvokeResultQueue.Dequeue()
                : NextInvokeResult;
            return result;
        }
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

    // ------------------------------------------------------------------
    // Test data: mix of exec + non-exec entries so the filter is exercised.
    // FUNC_Exec = 0x00000200; FUNC_BlueprintCallable = 0x04000000.
    // ------------------------------------------------------------------

    private const uint FUNC_Exec               = 0x0000_0200;
    private const uint FUNC_BlueprintCallable  = 0x0400_0000;
    private const uint FUNC_Native             = 0x0000_0400;

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] Enter in the command line runs the typed command, as Run does, and
    /// the box's tooltip says so.</summary>
    [Fact]
    public void Command_line_runs_on_Enter()
    {
        var axaml = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/ConsolePanel.axaml"));
        int at = axaml.IndexOf("Text=\"{Binding CommandInput}\"", StringComparison.Ordinal);
        Assert.True(at >= 0, "the command TextBox is missing from ConsolePanel.axaml");
        int start = axaml.LastIndexOf("<TextBox", at, StringComparison.Ordinal);
        int end = axaml.IndexOf("/>", at, StringComparison.Ordinal);
        Assert.Contains("KeyDown=\"CommandInput_KeyDown\"", axaml[start..end]);

        var code = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/ConsolePanel.axaml.cs"));
        int handler = code.IndexOf("void CommandInput_KeyDown(", StringComparison.Ordinal);
        Assert.True(handler >= 0, "CommandInput_KeyDown is missing from ConsolePanel.axaml.cs");
        int handled = code.IndexOf("e.Handled = true;", handler, StringComparison.Ordinal);
        Assert.True(handled > handler, "CommandInput_KeyDown does not mark the key handled");
        var body = code[handler..handled];
        Assert.Contains("Key.Enter", body);
        Assert.Contains("RunCommandTextCommand.Execute(", body);

        Assert.Contains("Enter", Res.Get("str.Tip.Con.CommandInput"), StringComparison.Ordinal);
    }

    // ClassAddr is populated because list_all_functions really does supply it per row —
    // and the handoff events carry it so MainWindow never re-derives an address from
    // the CAPPED list_classes page.
    private static List<AllFunctionEntry> BuildSampleEntries() => new()
    {
        // 4 exec entries — different classes + arities
        new() { ClassName="UCheatManager", ClassAddr="0x1000", FuncName="Fly",
                FunctionFlags=FUNC_Exec | FUNC_Native, NumParms=0, ParmsSize=0 },
        new() { ClassName="UCheatManager", ClassAddr="0x1000", FuncName="God",
                FunctionFlags=FUNC_Exec | FUNC_Native, NumParms=0, ParmsSize=0 },
        new() { ClassName="MyGameCheatMgr", ClassAddr="0x2000", ClassPath="/Script/MyGame.MyGameCheatMgr", FuncName="GiveItem",
                FunctionFlags=FUNC_Exec, NumParms=1, ParmsSize=4 },
        new() { ClassName="PlayerController", ClassAddr="0x3000", FuncName="DebugTeleport",
                FunctionFlags=FUNC_Exec | FUNC_BlueprintCallable, NumParms=3, ParmsSize=12 },

        // Non-exec — should be excluded from the results
        new() { ClassName="PlayerCharacter", ClassAddr="0x4000", FuncName="AddMoney",
                FunctionFlags=FUNC_BlueprintCallable, NumParms=2, ParmsSize=8 },
        new() { ClassName="GameMode", ClassAddr="0x5000", FuncName="StartPlay",
                FunctionFlags=FUNC_BlueprintCallable, NumParms=0, ParmsSize=0 },
    };

    private static ConsoleViewModel CreateVm(FakeDumpService fake)
    {
        var log = new NoopLogger();
        return new ConsoleViewModel(fake, log);
    }

    // ------------------------------------------------------------------

    [Fact]
    public async Task Load_filters_to_exec_only_and_sorts_by_class_then_func()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 6,
                ScannedObjects = 100,
                ScannedClasses = 5,
                TotalFunctions = 6,
                Functions = BuildSampleEntries(),
            }
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        // Exec entries only: 4 of the 6 inputs
        Assert.Equal(4, vm.Results.Count);
        // Sorted by class, then func
        Assert.Equal("MyGameCheatMgr",     vm.Results[0].ClassName);
        Assert.Equal("PlayerController",   vm.Results[1].ClassName);
        Assert.Equal("UCheatManager",      vm.Results[2].ClassName);
        Assert.Equal("UCheatManager",      vm.Results[3].ClassName);
        Assert.Equal("Fly",                vm.Results[2].FuncName);
        Assert.Equal("God",                vm.Results[3].FuncName);
        // Every surfaced row IS exec
        Assert.All(vm.Results, r => Assert.True(r.IsExec));
    }

    [Fact]
    public async Task Load_with_no_exec_entries_reports_helpful_status()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 2,
                ScannedObjects = 50,
                ScannedClasses = 1,
                TotalFunctions = 2,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="A", FuncName="X", FunctionFlags=FUNC_BlueprintCallable },
                    new() { ClassName="B", FuncName="Y", FunctionFlags=FUNC_Native },
                }
            }
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.Empty(vm.Results);
        Assert.Contains("No UFUNCTION(exec)", vm.StatusText);
        // A COMPLETE scan may make a claim about the game.
        Assert.Contains("in this game", vm.StatusText);
    }

    // ==================================================================
    // A capped list_all_functions cannot support a claim
    // about the GAME, only about the page that was scanned.
    // ==================================================================

    /// <summary>
    /// "No UFUNCTION(exec) commands found in this game (scanned 100,000 functions…)" must
    /// not be said of a walk that stopped at its row cap, possibly before ever reaching
    /// the classes in question. <c>total_functions</c> cannot expose the cap: it is
    /// identically <c>entries.size()</c> by construction. With the truncation flag on the
    /// wire the sentence becomes a claim about the SCAN.
    /// </summary>
    [Fact]
    public async Task Load_with_no_exec_on_a_TRUNCATED_scan_does_not_claim_the_game_has_none()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 100_000, ScannedObjects = 900_000, ScannedClasses = 9_000,
                TotalFunctions = 100_000, Truncated = true, Limit = 100_000,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="A", FuncName="X", FunctionFlags=FUNC_BlueprintCallable },
                },
            }
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.Empty(vm.Results);
        // The claim must be scoped to the scan, never to the game.
        Assert.DoesNotContain("in this game", vm.StatusText);
        Assert.Contains("scanned so far", vm.StatusText);
        Assert.Contains("not evidence the game has none", vm.StatusText);
        // ...and it must name the cap + a lever the panel actually has.
        Assert.Contains("STOPPED at the 100,000-row cap", vm.StatusText);
        // [A4-GAMEONLY-ADVICE] by the label this panel's checkbox actually shows ("Game Only"), and only while it is off.
        Assert.Contains("tick \"Game Only\"", vm.StatusText);
    }

    /// <summary>[A4-GAMEONLY-ADVICE] With Game Only already on, ticking it is a lever already spent: the advice must not
    /// offer it.</summary>
    [Fact]
    public async Task Load_TRUNCATED_with_Game_Only_already_on_does_not_advise_ticking_it()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 100_000, ScannedObjects = 900_000, ScannedClasses = 9_000,
                TotalFunctions = 100_000, Truncated = true, Limit = 100_000,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="A", FuncName="X", FunctionFlags=FUNC_BlueprintCallable },
                },
            }
        };
        var vm = CreateVm(fake);
        vm.GameOnly = true;

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.Contains("STOPPED at the 100,000-row cap", vm.StatusText);
        Assert.DoesNotContain("Game Only\" to", vm.StatusText);
        Assert.DoesNotContain("Game classes only", vm.StatusText);
        Assert.Contains("already on", vm.StatusText);
    }

    /// <summary>An aborted walk is partial for a different reason; same honesty rule.</summary>
    [Fact]
    public async Task Load_with_no_exec_on_an_ABORTED_scan_says_cancelled()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 12, ScannedObjects = 900, ScannedClasses = 4,
                TotalFunctions = 12, Aborted = true, Limit = 100_000,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="A", FuncName="X", FunctionFlags=FUNC_BlueprintCallable },
                },
            }
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.DoesNotContain("in this game", vm.StatusText);
        Assert.Contains("SCAN CANCELLED", vm.StatusText);
    }

    /// <summary>
    /// The truncation disclosure is not only for the empty case: a partial scan that DID
    /// find execs still under-reports, and the user needs to know more may exist.
    /// </summary>
    [Fact]
    public async Task Load_with_exec_rows_on_a_truncated_scan_still_discloses_the_cap()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 100_000, ScannedObjects = 900_000, ScannedClasses = 9_000,
                TotalFunctions = 100_000, Truncated = true, Limit = 100_000,
                Functions = BuildSampleEntries(),
            }
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.NotEmpty(vm.Results);
        Assert.Contains("STOPPED at the 100,000-row cap", vm.StatusText);
    }

    [Fact]
    public async Task ClearOnDisconnect_drops_exec_rows_and_resets_status()
    {
        // A reconnect (often to a different game) must not leave the previous
        // game's exec rows — each carries a live ClassAddr the Run action would use.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 6, ScannedObjects = 100, ScannedClasses = 5, TotalFunctions = 6,
                Functions = BuildSampleEntries(),
            }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.Results);

        vm.ClearOnDisconnect();

        Assert.Empty(vm.Results);
        Assert.Contains("Click Load", vm.StatusText);   // back to the initial prompt
    }

    [Fact]
    public async Task FilterText_matches_funcName_substring_case_insensitive()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Functions = BuildSampleEntries(),
                Total = 6, ScannedClasses = 5,
            }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.FilterText = "GIVE";
        Assert.Single(vm.Results);
        Assert.Equal("GiveItem", vm.Results[0].FuncName);

        vm.FilterText = "fly";
        Assert.Single(vm.Results);
        Assert.Equal("Fly", vm.Results[0].FuncName);
    }

    [Fact]
    public async Task FilterText_matches_className_substring_too()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.FilterText = "CheatMgr";
        Assert.Single(vm.Results);
        Assert.Equal("MyGameCheatMgr", vm.Results[0].ClassName);
    }

    [Fact]
    public async Task RunSelected_with_no_param_exec_invokes_directly_and_appends_history()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        // Pick UCheatManager::Fly (no params) — index 2 after the sort
        vm.SelectedResult = vm.Results[2];
        Assert.Equal("Fly", vm.SelectedResult.FuncName);

        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.InvokeCallCount);
        Assert.Equal("UCheatManager", fake.LastInvokeClass);
        Assert.Equal("Fly", fake.LastInvokeFunc);
        Assert.Equal(0, fake.LastInvokeParmsSize);
        Assert.Null(fake.LastInvokeInstanceAddr);
        Assert.Single(vm.History);
        Assert.True(vm.History[0].Success);
        Assert.Equal("UCheatManager", vm.History[0].ClassName);
        Assert.Equal("Fly", vm.History[0].FuncName);
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] A row's Run button runs ITS row. A click on a button inside a DataGrid cell
    /// does not select the row (with nothing selected, Run Selected says "Pick an exec command from the list first."),
    /// so a button that ran the selection would run whatever row was selected before -- another command.</summary>
    [Fact]
    public async Task RunRow_runs_its_own_row_not_the_selected_one()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        var fly = vm.Results[2];
        var god = vm.Results[3];
        Assert.Equal("God", god.FuncName);
        vm.SelectedResult = fly;

        await vm.RunRowCommand.ExecuteAsync(god);

        Assert.Equal(1, fake.InvokeCallCount);
        Assert.Equal("God", fake.LastInvokeFunc);
        Assert.Same(god, vm.SelectedResult);   // the selection follows the row that ran
    }

    [Fact]
    public async Task RunRow_with_nothing_selected_still_runs_its_row()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        Assert.Null(vm.SelectedResult);

        await vm.RunRowCommand.ExecuteAsync(vm.Results[2]);

        Assert.Equal(1, fake.InvokeCallCount);
        Assert.Equal("Fly", fake.LastInvokeFunc);
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] The row's Run button does not share Run Selected's command, so nothing
    /// disables it while a toolbar run is in flight. A second invoke sent while the first waits on a busy game
    /// thread could run the command twice (a timed-out invoke stays queued), so every run path refuses while one is
    /// in flight.</summary>
    [Fact]
    public async Task RunRow_while_a_run_is_in_flight_sends_nothing()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        var fly = vm.Results[2];
        var god = vm.Results[3];
        fake.InvokeGate = new TaskCompletionSource();
        vm.SelectedResult = fly;

        var first = vm.RunSelectedCommand.ExecuteAsync(null);
        Assert.True(vm.IsRunning);
        // Not awaited before the asserts: a second invoke that WAS sent waits on the same gate, and would hang here.
        var second = vm.RunRowCommand.ExecuteAsync(god);
        try
        {
            Assert.Equal(1, fake.InvokeCallCount);
            Assert.Equal("Fly", fake.LastInvokeFunc);
            Assert.Contains("God", vm.StatusText);
            Assert.Contains("still running", vm.StatusText);
        }
        finally
        {
            fake.InvokeGate.SetResult();
            await Task.WhenAll(first, second);
        }
        Assert.False(vm.IsRunning);
        Assert.Single(vm.History);
    }

    [Fact]
    public async Task Typed_run_and_replay_while_a_run_is_in_flight_send_nothing()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        await vm.RunRowCommand.ExecuteAsync(vm.Results[3]);   // God, completes: a history entry to replay
        Assert.Single(vm.History);
        fake.InvokeGate = new TaskCompletionSource();

        var first = vm.RunRowCommand.ExecuteAsync(vm.Results[2]);   // Fly, held in flight
        vm.CommandInput = "god";
        // Not awaited before the assert, for the reason in the test above.
        var typed = vm.RunCommandTextCommand.ExecuteAsync(null);
        var replay = vm.ReplayHistoryCommand.ExecuteAsync(vm.History[0]);
        try
        {
            Assert.Equal(2, fake.InvokeCallCount);
        }
        finally
        {
            fake.InvokeGate.SetResult();
            await Task.WhenAll(first, typed, replay);
        }
        Assert.Equal(2, vm.History.Count);
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] A refused row Run leaves the selection on the row that is running, and the
    /// refusal does not call the running command "another" -- it can be the same one, reached through a second path,
    /// and "run it again" would then be the advice that sends it twice.</summary>
    [Fact]
    public async Task RunRow_refused_while_a_run_is_in_flight_leaves_the_selection()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        var fly = vm.Results[2];
        fake.InvokeGate = new TaskCompletionSource();
        vm.SelectedResult = fly;

        var first = vm.RunSelectedCommand.ExecuteAsync(null);
        var second = vm.RunRowCommand.ExecuteAsync(vm.Results[3]);   // God, refused: the selection must stay on Fly
        try
        {
            Assert.Equal(1, fake.InvokeCallCount);
            Assert.Same(fly, vm.SelectedResult);
            Assert.DoesNotContain("another", vm.StatusText);
            Assert.DoesNotContain("again", vm.StatusText);
        }
        finally
        {
            fake.InvokeGate.SetResult();
            await Task.WhenAll(first, second);
        }
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] The Debug Camera Force and a run of ToggleDebugCamera each queue a
    /// toggle on a busy game thread, and two cancel out. Neither is sent while the other is in flight.</summary>
    [Fact]
    public async Task Force_while_a_run_is_in_flight_sends_nothing()
    {
        var fake = new FakeDumpService { InvokeGate = new TaskCompletionSource() };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());
        var toggle = vm.Results.First(r => r.FuncName == "ToggleDebugCamera");

        var run = vm.RunRowCommand.ExecuteAsync(toggle);
        var force = vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        try
        {
            Assert.Empty(fake.SetDebugCameraCalls);
            Assert.Contains("still running", vm.StatusText);
        }
        finally
        {
            fake.InvokeGate.SetResult();
            await Task.WhenAll(run, force);
        }
    }

    [Fact]
    public async Task Run_while_a_Force_is_in_flight_sends_nothing()
    {
        var fake = new FakeDumpService { ForceGate = new TaskCompletionSource() };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());
        var toggle = vm.Results.First(r => r.FuncName == "ToggleDebugCamera");

        var force = vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        Assert.Single(fake.SetDebugCameraCalls);
        var run = vm.RunRowCommand.ExecuteAsync(toggle);
        try
        {
            Assert.Equal(0, fake.InvokeCallCount);
            Assert.Contains("still running", vm.StatusText);
        }
        finally
        {
            fake.ForceGate.SetResult();
            await Task.WhenAll(force, run);
        }
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] The Force's in-flight flag is cleared when it finishes, whether it
    /// answered or threw -- left set, it would refuse every later run.</summary>
    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task A_run_after_a_finished_Force_is_sent(bool forceThrows)
    {
        var fake = new FakeDumpService();
        if (forceThrows) fake.ForceThrow = new InvalidOperationException("pipe broke");
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());
        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        Assert.Single(fake.SetDebugCameraCalls);

        await vm.RunRowCommand.ExecuteAsync(vm.Results.First(r => r.FuncName == "Fly"));

        Assert.Equal(1, fake.InvokeCallCount);
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] A Refresh is a state query and toggles nothing, so a run is not
    /// refused while one is in flight -- the reason the Force has its own flag rather than IsDebugCameraBusy.</summary>
    [Fact]
    public async Task A_run_during_a_Refresh_is_sent()
    {
        var fake = new FakeDumpService { QueryGate = new TaskCompletionSource() };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        var refresh = vm.RefreshDebugCameraStateCommand.ExecuteAsync(null);
        Assert.True(vm.IsDebugCameraBusy);
        var run = vm.RunRowCommand.ExecuteAsync(vm.Results.First(r => r.FuncName == "Fly"));
        try
        {
            Assert.Equal(1, fake.InvokeCallCount);
        }
        finally
        {
            fake.QueryGate.SetResult();
            await Task.WhenAll(refresh, run);
        }
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] The row's Run button hands the command its own row, as the row's Live and
    /// AA(B) buttons already do; the toolbar's Run Selected keeps running the selection.</summary>
    [Fact]
    public void Row_run_button_passes_its_row()
    {
        var axaml = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/ConsolePanel.axaml"));
        int at = axaml.IndexOf("Content=\"{StaticResource str.Con.RunRow}\"", StringComparison.Ordinal);
        Assert.True(at >= 0, "the row's Run button is missing from ConsolePanel.axaml");
        int start = axaml.LastIndexOf("<Button", at, StringComparison.Ordinal);
        int end = axaml.IndexOf("/>", at, StringComparison.Ordinal);
        var tag = axaml[start..end];
        Assert.Contains(".RunRowCommand}\"", tag);
        Assert.Contains("CommandParameter=\"{Binding}\"", tag);
    }

    [Fact]
    public async Task RunSelected_with_params_raises_RequestParameterInvoke_and_skips_pipe()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        string? capturedClass = null;
        string? capturedFunc = null;
        string? capturedAddr = null;
        string? capturedPath = null;
        vm.RequestParameterInvoke += (cls, fn, addr, path) =>
        {
            capturedPath = path;
            capturedClass = cls;
            capturedFunc = fn;
            capturedAddr = addr;
        };

        // GiveItem (NumParms=1) is the first row after the sort.
        vm.SelectedResult = vm.Results[0];
        Assert.Equal("GiveItem", vm.SelectedResult.FuncName);

        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal("MyGameCheatMgr", capturedClass);
        Assert.Equal("GiveItem", capturedFunc);
        Assert.Equal("/Script/MyGame.MyGameCheatMgr", capturedPath);
        // The row's own UClass address rides along, so the handler never has to look the
        // class up in the capped list_classes page.
        Assert.Equal("0x2000", capturedAddr);
        Assert.Equal(0, fake.InvokeCallCount);
        Assert.Empty(vm.History);
    }

    [Fact]
    public async Task RunSelected_with_no_selection_sets_helpful_status()
    {
        var fake = new FakeDumpService { NextListResult = new AllFunctionsResult() };
        var vm = CreateVm(fake);

        Assert.Null(vm.SelectedResult);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Contains("Pick an exec command", vm.StatusText);
        Assert.Equal(0, fake.InvokeCallCount);
    }

    [Fact]
    public async Task RunCommandText_resolves_typed_name_and_strips_leading_slash()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.CommandInput = "/fly";
        await vm.RunCommandTextCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.InvokeCallCount);
        Assert.Equal("Fly", fake.LastInvokeFunc);
    }

    [Fact]
    public async Task RunCommandText_unknown_command_reports_friendly_error()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.CommandInput = "nonexistent";
        await vm.RunCommandTextCommand.ExecuteAsync(null);

        Assert.Contains("No exec command named 'nonexistent'", vm.StatusText);
        Assert.Equal(0, fake.InvokeCallCount);
    }

    [Fact]
    public async Task RunCommandText_with_inline_args_routes_to_param_dialog()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        string? capturedFunc = null;
        string? capturedAddr = null;
        vm.RequestParameterInvoke += (_, fn, addr, _) => { capturedFunc = fn; capturedAddr = addr; };

        // "giveitem 5" — GiveItem takes 1 param; we don't parse "5"
        // yet (FString-input gap), so route to dialog.
        vm.CommandInput = "giveitem 5";
        await vm.RunCommandTextCommand.ExecuteAsync(null);

        Assert.Equal("GiveItem", capturedFunc);
        Assert.Equal("0x2000", capturedAddr);   // typed-command path carries it too
        Assert.Equal(0, fake.InvokeCallCount);
    }

    [Fact]
    public async Task History_appends_failed_invocations_with_error_text()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = -5,
                Error = "ProcessEvent error code -5 (game-thread dispatch timeout)",
            }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Single(vm.History);
        Assert.False(vm.History[0].Success);
        Assert.Contains("dispatch timeout", vm.History[0].ResultText);
        Assert.Equal("Err", vm.History[0].Badge);
    }

    [Fact]
    public async Task History_caps_at_max_entries()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        // Fly is no-arg — fire it 25 times. MaxHistoryEntries is 20.
        vm.SelectedResult = vm.Results[2];
        for (int i = 0; i < 25; i++)
            await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(20, vm.History.Count);
        // Newest first
        Assert.Equal("Fly", vm.History[0].FuncName);
    }

    [Fact]
    public async Task ReplayHistory_re_runs_the_same_command()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() }
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly
        await vm.RunSelectedCommand.ExecuteAsync(null);
        Assert.Equal(1, fake.InvokeCallCount);

        await vm.ReplayHistoryCommand.ExecuteAsync(vm.History[0]);
        Assert.Equal(2, fake.InvokeCallCount);
    }

    // ------------------------------------------------------------------
    // Sticky-instance pinning (so a Debug Camera toggled on can be toggled off).
    //
    // Stateful exec toggles must land on the SAME UObject across invokes.
    // The first invoke resolves by classname (instanceAddr=null); the DLL
    // echoes back the address it used, and every later invoke of any exec
    // on that class reuses the pinned address.
    // ------------------------------------------------------------------

    [Fact]
    public async Task FirstRun_resolves_by_classname_then_pins_for_subsequent_runs()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            // DLL resolves + echoes the instance it actually used.
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C",
            },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        // First: UCheatManager::Fly — no pin yet → classname resolution.
        vm.SelectedResult = vm.Results[2];
        Assert.Equal("Fly", vm.SelectedResult.FuncName);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        // Second: UCheatManager::God — SAME class → reuse the pinned addr.
        vm.SelectedResult = vm.Results[3];
        Assert.Equal("God", vm.SelectedResult.FuncName);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(2, fake.InvokeCallCount);
        // Call 1 passed null (resolve), call 2 passed the pinned address.
        Assert.Null(fake.InstanceAddrHistory[0]);
        Assert.Equal("0x1A2B3C", fake.InstanceAddrHistory[1]);
        Assert.Equal("0x1A2B3C", fake.LastInvokeInstanceAddr);
    }

    // [INVOKE-CLASS-PATH-2027-01-01] Two loaded classes can have one short name (two Blueprints in two folders). The run
    // names the row's own class by its path, and one class's pinned object is never used for the other.
    [Fact]
    public async Task Two_classes_of_one_name_are_run_by_their_path_and_share_no_pin()
    {
        AllFunctionEntry Row(string path) => new()
        {
            ClassName = "BP_Cheats_C", ClassAddr = "0x1000", ClassPath = path, FuncName = "Heal",
            FunctionFlags = FUNC_Exec, NumParms = 0,
        };
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = [Row("/Game/A.BP_Cheats_C"), Row("/Game/B.BP_Cheats_C")] },
            NextInvokeResult = new InvokeFunctionResult { Result = 0, InstanceAddr = "0x1A2B3C", InstancePick = "live" },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        foreach (var path in new[] { "/Game/A.BP_Cheats_C", "/Game/B.BP_Cheats_C", "/Game/A.BP_Cheats_C" })
        {
            vm.SelectedResult = vm.Results.Single(r => r.ClassPath == path);
            await vm.RunSelectedCommand.ExecuteAsync(null);
        }
        Assert.Equal(["/Game/A.BP_Cheats_C", "/Game/B.BP_Cheats_C", "/Game/A.BP_Cheats_C"], fake.ClassPathHistory);
        Assert.Equal([null, null, "0x1A2B3C"], fake.InstanceAddrHistory);
    }

    // [INVOKE-CLASS-PATH-2027-01-01] The retry after a pin that no longer works goes by the path too, both ways it fails.
    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task The_retry_after_a_dead_pin_names_the_class_by_its_path(bool throws)
    {
        var row = new AllFunctionEntry
        {
            ClassName = "BP_Cheats_C", ClassAddr = "0x1000", ClassPath = "/Game/A.BP_Cheats_C", FuncName = "Heal",
            FunctionFlags = FUNC_Exec,
        };
        var ok = new InvokeFunctionResult { Result = 0, InstanceAddr = "0x1A2B3C", InstancePick = "live" };
        var fake = new FakeDumpService { NextListResult = new AllFunctionsResult { Functions = [row] }, NextInvokeResult = ok };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results.Single();
        await vm.RunSelectedCommand.ExecuteAsync(null);
        if (throws) fake.InvokeThrowQueue = new(new Exception?[] { new InvalidOperationException("Function not found") });
        else fake.InvokeResultQueue = new([new InvokeFunctionResult { Result = -4 }, ok]);
        await vm.RunSelectedCommand.ExecuteAsync(null);
        Assert.Equal(3, fake.InvokeCallCount);
        Assert.Null(fake.InstanceAddrHistory[2]);
        Assert.Equal("/Game/A.BP_Cheats_C", fake.ClassPathHistory[2]);
    }

    // [FINDINSTANCE-SUBSTRING-USERFACING] A class name resolves to the class's own default object when nothing of it is
    // live, and to the Debug Camera's object when that is the only live one. Pinning either would keep every later run
    // of the class on it -- after a CheatManager spawned, after the Debug Camera was destroyed. Those picks re-resolve.

    private async Task<(FakeDumpService fake, ConsoleViewModel vm)> RunFlyThenGod(string pick)
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstancePick = pick,
                InstanceName = pick == "class_default" ? "Default__CheatManager" : "CheatManager_0",
                InstanceClassName = "CheatManager",
            },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[2];   // Fly
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];   // God, the same class
        await vm.RunSelectedCommand.ExecuteAsync(null);
        return (fake, vm);
    }

    [Theory]
    [InlineData("class_default")]
    [InlineData("debug_camera_owned")]
    public async Task A_class_default_or_debug_camera_pick_is_not_pinned(string pick)
    {
        var (fake, _) = await RunFlyThenGod(pick);

        Assert.Equal(2, fake.InvokeCallCount);
        Assert.Null(fake.InstanceAddrHistory[0]);
        Assert.Null(fake.InstanceAddrHistory[1]);   // re-resolved, not pinned
    }

    [Theory]
    [InlineData("live")]
    [InlineData("")]   // an older DLL, which never says: pinned, as before
    public async Task A_live_pick_is_pinned_control(string pick)
    {
        var (fake, _) = await RunFlyThenGod(pick);

        Assert.Equal("0x1A2B3C", fake.InstanceAddrHistory[1]);
    }

    [Fact]
    public async Task A_class_default_pick_says_so_in_the_status()
    {
        var (_, vm) = await RunFlyThenGod("class_default");

        Assert.Contains("⚠", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("Default__CheatManager", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains(InvokePickText.ClassDefaultText("Default__CheatManager", "CheatManager"), vm.StatusText,
            StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_live_pick_names_the_object_in_the_status()
    {
        var (_, vm) = await RunFlyThenGod("live");

        Assert.Contains(InvokePickText.ObjectText("CheatManager_0", "CheatManager"), vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("⚠", vm.StatusText, StringComparison.Ordinal);
    }

    // [INVOKE-NONSTATIC-ON-CDO] The note follows the DLL's verdict when it sends one: a static function on a class
    // default object is the normal case and says nothing alarming; a template part of a class default object is
    // reported, and never pinned.

    private async Task<(FakeDumpService fake, ConsoleViewModel vm)> RunFlyThenGodWith(InvokeFunctionResult result)
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = result,
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[2];   // Fly
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];   // God, the same class
        await vm.RunSelectedCommand.ExecuteAsync(null);
        return (fake, vm);
    }

    [Fact]
    public async Task A_class_default_pick_running_a_static_function_does_not_warn()
    {
        var (_, vm) = await RunFlyThenGodWith(new InvokeFunctionResult
        {
            Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstancePick = "class_default",
            InstanceName = "Default__CheatManager", InstanceClassName = "CheatManager",
            InstanceTemplate = "class_default", NonStaticOnTemplate = false,
        });

        Assert.DoesNotContain("⚠", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains(InvokePickText.ObjectText("Default__CheatManager", "CheatManager"), vm.StatusText,
            StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_class_default_pick_running_a_nonstatic_function_warns_control()
    {
        var (_, vm) = await RunFlyThenGodWith(new InvokeFunctionResult
        {
            Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstancePick = "class_default",
            InstanceName = "Default__CheatManager", InstanceClassName = "CheatManager",
            InstanceTemplate = "class_default", NonStaticOnTemplate = true,
        });

        Assert.Contains(InvokePickText.ClassDefaultText("Default__CheatManager", "CheatManager"), vm.StatusText,
            StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_live_pick_on_a_template_subobject_warns_and_is_not_pinned()
    {
        var (fake, vm) = await RunFlyThenGodWith(new InvokeFunctionResult
        {
            Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstancePick = "live",
            InstanceName = "CharMoveComp", InstanceClassName = "CharacterMovementComponent",
            InstanceTemplate = "template", TemplateOwnerName = "Default__Character", NonStaticOnTemplate = true,
        });

        Assert.Contains(InvokePickText.TemplateSubobjectText("CharMoveComp", "CharacterMovementComponent",
            "Default__Character"), vm.StatusText, StringComparison.Ordinal);
        Assert.Null(fake.InstanceAddrHistory[1]);   // a template re-resolves; a live object spawned later is found
    }

    [Fact]
    public async Task A_live_pick_from_a_contract7_dll_is_pinned_control()
    {
        // A current DLL always sends instance_template "" for a live object; a `template is null` check would pin
        // nothing against it, and an older DLL's null alone would not show that.
        var (fake, _) = await RunFlyThenGodWith(new InvokeFunctionResult
        {
            Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstancePick = "live",
            InstanceName = "CheatManager_0", InstanceClassName = "CheatManager",
            InstanceTemplate = "", NonStaticOnTemplate = false,
        });

        Assert.Equal("0x1A2B3C", fake.InstanceAddrHistory[1]);
    }

    [Fact]
    public async Task A_pin_whose_run_comes_back_as_a_template_is_dropped()
    {
        // A pin is made only from a live object, so a pinned run answering "template" must not keep it.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0, InstanceAddr = "0x1A2B3C", InstancePick = "live",
                    InstanceName = "CheatManager_0", InstanceClassName = "CheatManager", InstanceTemplate = "",
                    NonStaticOnTemplate = false },
                new InvokeFunctionResult { Result = 0, InstanceAddr = "0x1A2B3C", InstancePick = "address",
                    InstanceName = "CheatManager_0", InstanceClassName = "CheatManager", InstanceTemplate = "template",
                    TemplateOwnerName = "Default__X", NonStaticOnTemplate = true },
                new InvokeFunctionResult { Result = 0, InstanceAddr = "0x9999", InstancePick = "live",
                    InstanceName = "CheatManager_1", InstanceClassName = "CheatManager", InstanceTemplate = "",
                    NonStaticOnTemplate = false },
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[2];   // Fly
        await vm.RunSelectedCommand.ExecuteAsync(null);
        await vm.RunSelectedCommand.ExecuteAsync(null);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal("0x1A2B3C", fake.InstanceAddrHistory[1]);   // pinned
        Assert.Null(fake.InstanceAddrHistory[2]);                 // dropped: it came back a template
    }

    [Fact]
    public void InvokePickText_note_follows_the_verdict_for_every_pick()
    {
        static InvokeFunctionResult R(string pick, string tpl, bool warn) => new()
        {
            InstancePick = pick, InstanceName = "X_0", InstanceClassName = "X", InstanceTemplate = tpl,
            NonStaticOnTemplate = warn,
        };
        Assert.Equal(" " + InvokePickText.DebugCameraOwnedText("X_0", "X"),
                     InvokePickText.Note(R("debug_camera_owned", "", false)));
        Assert.Equal(" " + InvokePickText.TemplateClassDefaultText("X_0", "X"),
                     InvokePickText.Note(R("address", "class_default", true)));   // a CDO given by address
        Assert.Equal(" " + InvokePickText.ObjectText("X_0", "X"), InvokePickText.Note(R("live", "", false)));
    }

    [Fact]
    public void InvokePickText_template_warning_for_the_param_dialog()
    {
        static InvokeFunctionResult R(string? tpl, bool? warn, string owner = "") => new()
        {
            InstanceName = "X_0", InstanceClassName = "X", InstanceTemplate = tpl, NonStaticOnTemplate = warn,
            TemplateOwnerName = owner,
        };
        Assert.Equal(InvokePickText.TemplateClassDefaultText("X_0", "X"), InvokePickText.TemplateWarning(R("class_default", true)));
        Assert.Equal(InvokePickText.TemplateSubobjectText("X_0", "X", "Default__Y"),
                     InvokePickText.TemplateWarning(R("template", true, "Default__Y")));
        Assert.Equal("", InvokePickText.TemplateWarning(R("class_default", false)));   // a static function there
        Assert.Equal("", InvokePickText.TemplateWarning(R(null, null)));                // an older DLL
        Assert.Equal("", InvokePickText.TemplateWarning(R("", false)));                 // a live object
    }

    [Theory]
    [InlineData("", true)]
    [InlineData("live", true)]
    [InlineData("address", true)]
    [InlineData("class_default", false)]
    [InlineData("debug_camera_owned", false)]
    [InlineData("partial_name", false)]
    [InlineData("partial_name_default", false)]
    public void InvokePickText_pins_only_a_live_or_given_object(string pick, bool pinnable)
    {
        Assert.Equal(pinnable, InvokePickText.IsPinnable(pick));
    }

    [Fact]
    public void InvokePickText_note_for_each_pick()
    {
        Assert.Equal("", InvokePickText.Note("", "X_0", "X"));                       // an older DLL: nothing to say
        Assert.Equal("", InvokePickText.Note("live", "", ""));                        // nor without a name
        Assert.Equal(" " + InvokePickText.ObjectText("X_0", "X"), InvokePickText.Note("live", "X_0", "X"));
        Assert.Equal(" " + InvokePickText.ObjectText("X_0", "X"), InvokePickText.Note("partial_name", "X_0", "X"));
        Assert.Equal(" " + InvokePickText.ClassDefaultText("Default__X", "X"),
                     InvokePickText.Note("class_default", "Default__X", "X"));
        // A partial-name pick that is a default object is one too, with no live object of its class.
        Assert.Equal(" " + InvokePickText.ClassDefaultText("Default__X", "X"),
                     InvokePickText.Note("partial_name_default", "Default__X", "X"));
        Assert.Equal(" " + InvokePickText.DebugCameraOwnedText("X_0", "X"),
                     InvokePickText.Note("debug_camera_owned", "X_0", "X"));
    }

    // [LEAD-CONSOLE-PIN-EXPECT-CLASS] The pin is an address, and the DLL looks the function up by name on whatever
    // object sits there: a pinned object freed and its memory reused by an object of another class with a same-named
    // function would run that one. The pin keeps the class the DLL read at the address, and a pinned run sends it.

    [Fact]
    public async Task APinnedRun_SendsTheClassThePinnedObjectHad()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstanceClassAddr = "0xC0DE",
            },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];   // Fly: resolves, pins
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];   // God: pinned
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(new string?[] { null, "0x1A2B3C" }, fake.InstanceAddrHistory);
        Assert.Equal(new string?[] { null, "0xC0DE" }, fake.ExpectClassHistory);   // not { null, null }
    }

    [Fact]
    public async Task APinnedRun_WhoseObjectHasAnotherClassNow_ReResolvesWithNoPin()
    {
        // The DLL refuses with ok:false, which DumpService throws: the [CONSOLE-PIN-THROWS] retry re-resolves by name,
        // and nothing was dispatched on the refused call.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "ProcessEvent OK", InstanceAddr = "0x1A2B3C", InstanceClassAddr = "0xC0DE",
            },
            InvokeThrowQueue = new Queue<Exception?>(new Exception?[]
            {
                null,
                new InvalidOperationException("Not invoked: the object at 0x1A2B3C is no longer the UCheatManager"),
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];   // Fly: pins
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];   // God: the pinned call is refused, then re-resolved
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(new string?[] { null, "0x1A2B3C", null }, fake.InstanceAddrHistory);
        Assert.Equal(new string?[] { null, "0xC0DE", null }, fake.ExpectClassHistory);
    }

    /// <summary>A connection lost under a pinned run says nothing about whether the command ran: it is not sent again.
    /// </summary>
    [Fact]
    public async Task APinnedRun_WhoseConnectionIsLost_IsNotSentAgain()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult { Result = 0, Message = "OK", InstanceAddr = "0x1A2B3C" },
            InvokeThrowQueue = new Queue<Exception?>(new Exception?[] { null, new System.IO.IOException("Pipe disconnected") }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);   // pins
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(new string?[] { null, "0x1A2B3C" }, fake.InstanceAddrHistory);
        Assert.False(string.IsNullOrEmpty(vm.ErrorMessage));
    }

    [Fact]
    public async Task APinnedRun_AgainstADllThatSendsNoClass_SendsNone_AsBefore()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult { Result = 0, Message = "OK", InstanceAddr = "0x1A2B3C" },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal("0x1A2B3C", fake.InstanceAddrHistory[1]);
        Assert.Null(fake.ExpectClassHistory[1]);
    }

    [Fact]
    public async Task StalePin_failing_invoke_drops_pin_and_retries_with_classname()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            // Call 1 (Fly): success → pins 0x1234.
            // Call 2 (God, pinned attempt): fails → drop pin.
            // Call 3 (God, classname retry): fails too (still a dead game).
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x1234" },
                new InvokeFunctionResult { Result = -2, Error = "vtable read failed" },
                new InvokeFunctionResult { Result = -2, Error = "vtable read failed" },
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly — pins
        await vm.RunSelectedCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[3]; // God — pinned attempt fails → retry
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(3, fake.InvokeCallCount);
        Assert.Null(fake.InstanceAddrHistory[0]);          // Fly: resolve
        Assert.Equal("0x1234", fake.InstanceAddrHistory[1]); // God: pinned attempt
        Assert.Null(fake.InstanceAddrHistory[2]);          // God: self-heal retry
        Assert.DoesNotContain("queued", vm.StatusText, StringComparison.OrdinalIgnoreCase);   // -2 is not a timeout
    }

    [Fact]
    public async Task DispatchTimeout_on_a_pinned_invoke_is_not_resent_and_keeps_the_pin()
    {
        // [W3-CONSOLE-REINVOKE] -5 is the game-thread dispatch TIMEOUT, and the DLL says verbatim
        // "The request stays queued" (Stark.cpp): it WILL run when the game thread drains. A
        // self-heal retry on every non-zero code would enqueue the same exec command a second
        // time on a -5, and a stateful one (give, spawn, teleport) would run twice.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x1234" }, // Fly: pins
                new InvokeFunctionResult { Result = -5, Error = "game-thread dispatch timeout" },   // God: pinned, times out
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x1234" }, // God again
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly -- pins UCheatManager
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3]; // God -- the pinned call times out
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(2, fake.InvokeCallCount);                                    // NOT re-sent
        Assert.Contains("queued", vm.StatusText, StringComparison.OrdinalIgnoreCase);

        await vm.RunSelectedCommand.ExecuteAsync(null);                           // God again
        Assert.Equal("0x1234", fake.InstanceAddrHistory[2]);                      // the pin survived
    }

    [Fact]
    public async Task StalePin_minus4_is_still_retried()
    {
        // The other half: a stale pin produces -2 / -4, never -5, so -4 must keep self-healing.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x1234" },
                new InvokeFunctionResult { Result = -4, Error = "exception during call" },
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x5678" },
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(3, fake.InvokeCallCount);
        Assert.Null(fake.InstanceAddrHistory[2]);                                 // the self-heal re-resolve
        Assert.DoesNotContain("queued", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task StalePin_that_THROWS_still_self_heals()
    {
        // [CONSOLE-PIN-THROWS] A pin whose object is gone does not come back as a failed
        // RESULT. The DLL reads the class from the instance and then the function from that
        // class, and on freed-and-reused memory the class read succeeds with a garbage
        // pointer while the lookup fails -- so it answers `ok:false, "Function not found"` and
        // DumpService.CheckResponse THROWS. A retry gated only on `!result.Success` would jump
        // to the outer catch, never drop the pin, and leave the command broken until the user
        // pressed Load.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeThrowQueue = new Queue<Exception?>(new Exception?[]
            {
                null,                                                            // 1st: pins
                new InvalidOperationException("DLL error: Function not found: God"),  // 2nd: the dead pin
                null,                                                            // 3rd: the re-resolve
            }),
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0, Message = "OK", InstanceAddr = "0x1234" },
                new InvokeFunctionResult { Result = 0, Message = "OK", InstanceAddr = "0x5678" },
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);   // pins 0x1234
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);   // pinned attempt throws -> re-resolve

        Assert.Equal(3, fake.InvokeCallCount);
        Assert.Equal("0x1234", fake.InstanceAddrHistory[1]);   // the pinned attempt really was pinned
        Assert.Null(fake.InstanceAddrHistory[2]);              // ...and the retry dropped it
        Assert.Contains("re-resolved", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.StartsWith("\u2713", vm.StatusText);                 // and it SUCCEEDED, not "failed:"
    }

    [Fact]
    public async Task UnpinnedInvoke_that_throws_is_NOT_retried()
    {
        // ⭐ The control. The self-heal exists for a DEAD PIN, so a throw on a call that used no
        // pin must not be retried -- otherwise every transport failure runs the command twice.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeThrowQueue = new Queue<Exception?>(new Exception?[]
            {
                new InvalidOperationException("DLL error: pipe closed"),
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.InvokeCallCount);                 // exactly once
        Assert.Null(fake.InstanceAddrHistory[0]);
        Assert.Contains("failed", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task StalePin_that_throws_TWICE_reports_the_failure_and_does_not_loop()
    {
        // ⭐ The other control: the re-resolve gets ONE attempt. If it throws too, the failure is
        // reported -- it must not retry again, and it must not leave the pin in place.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeThrowQueue = new Queue<Exception?>(new Exception?[]
            {
                null,                                                            // pins
                new InvalidOperationException("DLL error: Function not found: God"),
                new InvalidOperationException("DLL error: No instance found for class: CheatManager"),
            }),
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0, Message = "OK", InstanceAddr = "0x1234" },
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(3, fake.InvokeCallCount);                 // pin, dead-pin attempt, one retry
        Assert.Contains("failed", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task DispatchTimeout_on_the_self_heal_retry_is_reported_as_queued()
    {
        // A stale pin (-4) triggers the self-heal, and the class-name retry goes
        // through the same queued dispatch, so it can time out too. That queued retry WILL run: it
        // needs the note, and it must not be sent a third time.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            InvokeResultQueue = new Queue<InvokeFunctionResult>(new[]
            {
                new InvokeFunctionResult { Result = 0,  Message = "OK", InstanceAddr = "0x1234" }, // Fly: pins
                new InvokeFunctionResult { Result = -4, Error = "exception during call" },          // God: stale pin
                new InvokeFunctionResult { Result = -5, Error = "game-thread dispatch timeout" },   // God: the retry times out
            }),
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2];
        await vm.RunSelectedCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(3, fake.InvokeCallCount);                                    // one retry, no third send
        Assert.Contains("queued", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task DispatchTimeout_on_an_unpinned_invoke_is_reported_and_not_resent()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult { Result = -5, Error = "game-thread dispatch timeout" },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[3];
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.InvokeCallCount);
        Assert.Contains("queued", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task Pin_is_per_class_and_not_shared_across_classes()
    {
        // Two no-arg execs on DIFFERENT classes — a pin for one must not
        // leak into the other.
        var entries = new List<AllFunctionEntry>
        {
            new() { ClassName="ClassA", FuncName="DoA",
                    FunctionFlags=FUNC_Exec, NumParms=0, ParmsSize=0 },
            new() { ClassName="ClassB", FuncName="DoB",
                    FunctionFlags=FUNC_Exec, NumParms=0, ParmsSize=0 },
        };
        var fake = new FakeDumpService
        {
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "OK", InstanceAddr = "0xAAAA",
            },
        };
        var vm = CreateVm(fake);
        vm.SeedForTests(entries);

        // ClassA::DoA — pins ClassA.
        vm.SelectedResult = vm.Results[0];
        Assert.Equal("DoA", vm.SelectedResult.FuncName);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        // ClassB::DoB — different class → must resolve fresh (null), not
        // reuse ClassA's pin.
        vm.SelectedResult = vm.Results[1];
        Assert.Equal("DoB", vm.SelectedResult.FuncName);
        await vm.RunSelectedCommand.ExecuteAsync(null);

        Assert.Null(fake.InstanceAddrHistory[0]); // ClassA: resolve
        Assert.Null(fake.InstanceAddrHistory[1]); // ClassB: resolve (no leak)
    }

    [Fact]
    public async Task Load_clears_stale_pins_from_a_previous_session()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult { Functions = BuildSampleEntries() },
            NextInvokeResult = new InvokeFunctionResult
            {
                Result = 0, Message = "OK", InstanceAddr = "0xCAFE",
            },
        };
        var vm = CreateVm(fake);
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly — resolves (null), then pins 0xCAFE
        await vm.RunSelectedCommand.ExecuteAsync(null);
        Assert.Null(fake.InstanceAddrHistory[0]); // call 1: classname resolution

        // Re-discover (reconnect to a different process) clears pins.
        await vm.LoadCommand.ExecuteAsync(null);

        vm.SelectedResult = vm.Results[2]; // Fly again — pin cleared → resolve fresh
        await vm.RunSelectedCommand.ExecuteAsync(null);

        // Without the Load-clear, call 2 would have reused "0xCAFE"; the
        // null proves the stale pin was dropped.
        Assert.Null(fake.InstanceAddrHistory[1]);
    }

    // ------------------------------------------------------------------
    // Debug Camera state-aware helper. ToggleDebugCamera is a stateful
    // toggle; the helper reads the CheatManager's DebugCameraControllerRef
    // to show ON/OFF and drive deterministic Force On / Force Off.
    // ------------------------------------------------------------------

    private const uint FUNC_Native2 = 0x0000_0400;

    private static List<AllFunctionEntry> DebugCamEntries() => new()
    {
        new() { ClassName="CheatManager", FuncName="ToggleDebugCamera",
                FunctionFlags=FUNC_Exec | FUNC_Native2, NumParms=0, ParmsSize=0 },
        new() { ClassName="CheatManager", FuncName="Fly",
                FunctionFlags=FUNC_Exec | FUNC_Native2, NumParms=0, ParmsSize=0 },
    };

    // The two-hop state read + controller-swap live DLL-side; the VM is a
    // thin bridge over GetDebugCameraStateAsync / SetDebugCameraAsync. These
    // tests assert the VM calls the right pipe op and maps the tri-state
    // (1=ON / 0=OFF / -1=unknown) onto the badge + status.

    [Fact]
    public void DetectsToggleDebugCamera_and_enables_helper()
    {
        var vm = CreateVm(new FakeDumpService());
        vm.SeedForTests(DebugCamEntries());

        Assert.True(vm.HasDebugCameraToggle);
        Assert.Equal("Unknown", vm.DebugCameraState);
    }

    [Fact]
    public void NoToggleDebugCamera_keeps_helper_hidden()
    {
        var vm = CreateVm(new FakeDumpService());
        vm.SeedForTests(BuildSampleEntries()); // no ToggleDebugCamera

        Assert.False(vm.HasDebugCameraToggle);
    }

    [Fact]
    public async Task RefreshState_reads_ON()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 1 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.RefreshDebugCameraStateCommand.ExecuteAsync(null);

        Assert.Equal(1, fake.GetDebugCameraStateCallCount);
        Assert.Equal("ON", vm.DebugCameraState);
        Assert.Contains("ON", vm.StatusText);
    }

    [Fact]
    public async Task RefreshState_reads_OFF()
    {
        var fake = new FakeDumpService { NextDebugCameraState = 0 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.RefreshDebugCameraStateCommand.ExecuteAsync(null);

        Assert.Equal("OFF", vm.DebugCameraState);
    }

    [Fact]
    public async Task RefreshState_unknown_when_dll_returns_minus1()
    {
        var fake = new FakeDumpService { NextDebugCameraState = -1 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.RefreshDebugCameraStateCommand.ExecuteAsync(null);

        Assert.Equal("Unknown", vm.DebugCameraState);
        Assert.Contains("unknown", vm.StatusText);
        // [DEBUGCAM-FORCEON-CDO] -1 is a failed read, never the no-live-CheatManager case, so no advice to enter
        // gameplay.
        Assert.Equal(DebugCameraText.StateUnknownText, vm.StatusText);
    }

    [Fact]
    public async Task ForceOn_whose_toggle_ran_on_the_class_default_object_says_so()
    {
        // [INVOKE-NONSTATIC-ON-CDO] With no live CheatManager (a Shipping build) the toggle runs on its class default
        // object and does nothing, and the line must say so, not only "the game may re-drive the camera". Only an older
        // DLL answers this way: a current one refuses that ON with -17 ([DEBUGCAM-FORCEON-CDO]).
        var fake = new FakeDumpService { SetDebugCameraResult = 0, SetDebugCameraOnTemplate = true };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Contains(DebugCameraText.OnTemplateText, vm.StatusText, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData(false)]
    [InlineData(null)]   // an older DLL
    public async Task ForceOn_control_no_template_note_without_the_verdict(bool? onTemplate)
    {
        var fake = new FakeDumpService { SetDebugCameraResult = 0, SetDebugCameraOnTemplate = onTemplate };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.DoesNotContain(DebugCameraText.OnTemplateText, vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task ForceOn_calls_SetDebugCamera_true_and_reflects_state()
    {
        var fake = new FakeDumpService { SetDebugCameraResult = 1 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal(new[] { true }, fake.SetDebugCameraCalls);
        Assert.Equal("ON", vm.DebugCameraState);
        Assert.Contains("forced ON", vm.StatusText);
    }

    [Fact]
    public async Task ForceOff_calls_SetDebugCamera_false_and_reflects_state()
    {
        var fake = new FakeDumpService { SetDebugCameraResult = 0 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal(new[] { false }, fake.SetDebugCameraCalls);
        Assert.Equal("OFF", vm.DebugCameraState);
        Assert.Contains("forced OFF", vm.StatusText);
    }

    [Fact]
    public async Task ForceOff_warns_when_dll_reports_still_ON()
    {
        // DLL tried the toggle + swap but the camera is still possessing
        // (set_debug_camera returns 1 despite a disable request).
        var fake = new FakeDumpService { SetDebugCameraResult = 1 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal("ON", vm.DebugCameraState);
        Assert.Contains("re-drive", vm.StatusText);
    }

    [Fact]
    public async Task Force_reports_error_when_dll_returns_minus1()
    {
        var fake = new FakeDumpService { SetDebugCameraResult = -1 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal("Unknown", vm.DebugCameraState);
        // [DEBUGCAM-FORCEON-CDO] -1 is a read or a toggle that failed; "no live CheatManager" is -17's, and it never
        // comes back as -1 (that read lands on the class default object and answers 0 or 1).
        Assert.Contains(DebugCameraText.ForceFailed(wantOn: true), vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("no live CheatManager", vm.StatusText);
    }

    [Fact]
    public async Task ForceOn_refused_for_no_live_CheatManager_says_so_and_the_badge_stays_OFF()
    {
        // [DEBUGCAM-FORCEON-CDO] -17: the DLL sent nothing -- no CheatManager is live, and the toggle does nothing on its
        // class default object. It read the camera OFF, so the badge says OFF; read as an unknown code, the line said
        // "the game may re-drive the camera" under an Unknown badge.
        var fake = new FakeDumpService { SetDebugCameraResult = Constants.DebugCameraNoLiveCheatManagerResult };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal(new[] { true }, fake.SetDebugCameraCalls);
        Assert.Contains(DebugCameraText.NoLiveCheatManagerText, vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("re-drive", vm.StatusText, StringComparison.Ordinal);
        Assert.Equal("OFF", vm.DebugCameraState);
    }

    [Fact]
    public async Task Force_reports_a_queued_toggle_as_queued_not_as_a_failure()
    {
        // [W3-DEBUGCAM-QUEUED] -5: the toggle timed out on the game thread and STAYS QUEUED -- it will run. Read as "no
        // live CheatManager", it would invite a second Force ON, which queues a second toggle behind the first.
        // [DBGCAM-QUEUEDON-UNDO-TEXT] The advice not to press again stays, but its reason must hold on every engine: what
        // the second toggle does when it drains depends on the engine (on stock UE 4.18-5.7 nothing, by
        // [DEBUGCAM-QUEUED-OFF-NOESCALATE]'s reading), so "a second toggle would undo the first" is not the reason.
        var fake = new FakeDumpService { SetDebugCameraResult = Constants.DebugCameraToggleQueuedResult };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);

        Assert.Equal("Queued", vm.DebugCameraState);
        Assert.Contains("QUEUED", vm.StatusText);
        Assert.Contains("Do not press Force ON again: the toggle is already queued.", vm.StatusText);
        Assert.DoesNotContain("undo", vm.StatusText);
        Assert.DoesNotContain("no live CheatManager", vm.StatusText);
    }

    [Fact]
    public void Queued_texts_in_en_axaml_are_the_fallbacks_and_promise_no_undo()
    {
        // [DBGCAM-QUEUEDON-UNDO-TEXT] The UI shows en.axaml's copy and a headless test sees only the literal fallback, so
        // both copies are pinned here: the same sentence, and neither queued-ON copy claims the second toggle undoes.
        var axaml = System.IO.File.ReadAllText(
            NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        string En(string key)
        {
            var open = $"x:Key=\"{key}\">";
            int start = axaml.IndexOf(open, System.StringComparison.Ordinal);
            Assert.True(start >= 0, $"{key} is missing from en.axaml");
            start += open.Length;
            int end = axaml.IndexOf("</sys:String>", start, System.StringComparison.Ordinal);
            return System.Net.WebUtility.HtmlDecode(axaml[start..end]);
        }

        Assert.Equal(UE5DumpUI.Helpers.DebugCameraText.Queued(wantOn: true), En(UE5DumpUI.Helpers.DebugCameraText.KeyQueuedOn));
        Assert.Equal(UE5DumpUI.Helpers.DebugCameraText.Queued(wantOn: false), En(UE5DumpUI.Helpers.DebugCameraText.KeyQueuedOff));
        Assert.DoesNotContain("undo", En(UE5DumpUI.Helpers.DebugCameraText.KeyQueuedOn));
        // [DBGCAM-OFF-OVER-QUEUED-ON] the not-sent texts
        Assert.Equal(UE5DumpUI.Helpers.DebugCameraText.Blocked(wantOn: true), En(UE5DumpUI.Helpers.DebugCameraText.KeyBlockedOn));
        Assert.Equal(UE5DumpUI.Helpers.DebugCameraText.Blocked(wantOn: false), En(UE5DumpUI.Helpers.DebugCameraText.KeyBlockedOff));
    }

    [Fact]
    public async Task Force_OFF_queued_does_not_promise_that_it_will_turn_the_camera_off()
    {
        // [DEBUGCAM-QUEUED-OFF-NOESCALATE] (c): a queued OFF drains as a toggle on the original controller's
        // CheatManager, which on stock UE 4.18-5.7 can only enable -- only a COMPLETED OFF's swap back turns it off.
        // So the text must not say it will run, and must ask for Force OFF again once the game responds.
        // Nor may the badge: "Queued" reads as an OFF on its way. The DLL queues an OFF only after reading the
        // camera ON, the toggle has not run, and on stock UE 4.18-5.7 it leaves the camera on -- so the badge reads ON.
        var fake = new FakeDumpService { SetDebugCameraResult = Constants.DebugCameraToggleQueuedResult };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal("ON", vm.DebugCameraState);
        Assert.DoesNotContain("will run", vm.StatusText);
        Assert.DoesNotContain("Do not press Force OFF again", vm.StatusText);
        Assert.Contains("press Force OFF again once the game responds", vm.StatusText);
    }

    // [DBGCAM-OFF-OVER-QUEUED-ON] -6 is a Force the DLL did NOT send, because an earlier one of the other direction is
    // still queued. Read as -5 it would describe a toggle of its own direction as queued; as an unknown code, a refusal.
    // An OFF over a queued ON: the camera is not on yet, the ON will turn it on -- the badge reads Queued, as the ON's did.
    // An ON over a queued OFF: the camera is still on -- the badge reads ON.
    [Theory]
    [InlineData(false, "Queued", "Force OFF was not sent — an earlier Force ON is still queued")]
    [InlineData(true, "ON", "Force ON was not sent — an earlier Force OFF is still queued")]
    public async Task Force_over_an_opposite_queued_toggle_says_it_was_not_sent(bool wantOn, string badge, string says)
    {
        var fake = new FakeDumpService { SetDebugCameraResult = -6 };
        var vm = CreateVm(fake);
        vm.SeedForTests(DebugCamEntries());

        if (wantOn) await vm.ForceDebugCameraOnCommand.ExecuteAsync(null);
        else await vm.ForceDebugCameraOffCommand.ExecuteAsync(null);

        Assert.Equal(badge, vm.DebugCameraState);
        Assert.Contains(says, vm.StatusText);
        Assert.Contains("again once the game responds", vm.StatusText);
        Assert.DoesNotContain("state is now", vm.StatusText);
    }

    [Fact]
    public void CopyDebugCameraScript_raises_RequestDebugCameraCeScript()
    {
        var vm = CreateVm(new FakeDumpService());
        vm.SeedForTests(DebugCamEntries());

        int raised = 0;
        vm.RequestDebugCameraCeScript += () => raised++;

        vm.CopyDebugCameraScriptCommand.Execute(null);

        Assert.Equal(1, raised);
    }

    [Fact]
    public void SeedForTests_filters_and_sorts_outside_the_pipe()
    {
        var fake = new FakeDumpService();
        var vm = CreateVm(fake);

        vm.SeedForTests(BuildSampleEntries());

        Assert.Equal(4, vm.Results.Count);
        Assert.All(vm.Results, r => Assert.True(r.IsExec));
        // Sort order locked
        Assert.Equal("MyGameCheatMgr",   vm.Results[0].ClassName);
        Assert.Equal("PlayerController", vm.Results[1].ClassName);
    }

    [Fact]
    public void IsExec_decoder_matches_FUNC_Exec_bit()
    {
        // Belt-and-braces guard against the wrong bit literal — 0x4 is easily
        // confused for FUNC_Exec (it's actually FUNC_BlueprintAuthorityOnly).
        // UE5 ObjectMacros.h: FUNC_Exec = 0x00000200.
        var exec = new AllFunctionEntry { FunctionFlags = 0x0000_0200 };
        Assert.True(exec.IsExec);

        var nonExec = new AllFunctionEntry { FunctionFlags = 0x0000_0004 };
        Assert.False(nonExec.IsExec);

        var execWithMore = new AllFunctionEntry { FunctionFlags = 0x0400_0200 }; // exec + BlueprintCallable
        Assert.True(execWithMore.IsExec);

        // ShortFlags should include "Exec" when the bit is set
        Assert.Contains("Exec", exec.ShortFlags);
        Assert.DoesNotContain("Exec", nonExec.ShortFlags);
    }

    // ------------------------------------------------------------------
    // Pick #6: UCheatManager stripped-body hint detection.
    //
    // Locks the predicate that decides whether the footer warning shows
    // up. False-negative is the cost mode (silent strip surprise);
    // false-positive is the mild mode (nudge user toward a different
    // verification target). The heuristic prefers covering more
    // subclasses over precision.
    // ------------------------------------------------------------------

    [Theory]
    // Engine class — canonical hit.
    [InlineData("UCheatManager", "",          true)]
    [InlineData("CheatManager",  "",          true)]
    // Game-defined subclass — class name carries the hint.
    [InlineData("MyGameCheatManager", "UCheatManager", true)]
    [InlineData("BP_CheatManager_C",  "CheatManager",  true)]
    // Subclass whose own name doesn't carry "CheatManager" but the
    // SuperName does — covers `class AFooCheats : public UCheatManager`.
    [InlineData("AFooCheats", "UCheatManager", true)]
    // Case-insensitive match — covers `cheatmanager` typos in BPGCs.
    [InlineData("bp_cheatmanager_c", "object", true)]
    // Negative cases — must NOT trigger the hint.
    [InlineData("PlayerController", "Pawn",   false)]
    [InlineData("ACharacter",       "APawn",  false)]
    [InlineData("BP_Player_C",      "ACharacter", false)]
    [InlineData("",                 "",       false)]
    public void IsLikelyUCheatManagerExec_matchesByClassOrSuperName(
        string className, string superName, bool expected)
    {
        var entry = new AllFunctionEntry
        {
            ClassName = className,
            SuperName = superName,
            FuncName  = "DoesNotMatter",
            FunctionFlags = 0x0000_0200,  // exec
        };
        Assert.Equal(expected, ConsoleViewModel.IsLikelyUCheatManagerExec(entry));
    }

    [Fact]
    public void IsLikelyUCheatManagerExec_NullEntry_ReturnsFalse()
    {
        Assert.False(ConsoleViewModel.IsLikelyUCheatManagerExec(null!));
    }

    [Fact]
    public void ShowCheatManagerHint_IsFalse_WhenNoSelection()
    {
        var vm = CreateVm(new FakeDumpService());
        Assert.False(vm.ShowCheatManagerHint);
    }

    [Fact]
    public void ShowCheatManagerHint_IsTrueForUCheatManager()
    {
        var vm = CreateVm(new FakeDumpService());
        vm.SelectedResult = new AllFunctionEntry
        {
            ClassName = "UCheatManager",
            FuncName  = "Fly",
            FunctionFlags = 0x0000_0200,
        };
        Assert.True(vm.ShowCheatManagerHint);
    }

    [Fact]
    public void ShowCheatManagerHint_IsFalseForUnrelatedClass()
    {
        var vm = CreateVm(new FakeDumpService());
        vm.SelectedResult = new AllFunctionEntry
        {
            ClassName = "PlayerController",
            FuncName  = "ClientMessage",
            FunctionFlags = 0x0000_0200,
        };
        Assert.False(vm.ShowCheatManagerHint);
    }

    [Fact]
    public void ShowCheatManagerHint_RefreshesOnSelectionChange()
    {
        // Locks the OnSelectedResultChanged partial — the property must
        // re-evaluate when SelectedResult flips. Without the
        // notification the panel would show a stale hint after the
        // user changes rows.
        var vm = CreateVm(new FakeDumpService());
        var cheatRow = new AllFunctionEntry
        {
            ClassName = "MyGameCheatManager", FuncName = "Fly",
            FunctionFlags = 0x0000_0200,
        };
        var normalRow = new AllFunctionEntry
        {
            ClassName = "PlayerController", FuncName = "Say",
            FunctionFlags = 0x0000_0200,
        };

        int changes = 0;
        vm.PropertyChanged += (_, e) =>
        {
            if (e.PropertyName == nameof(vm.ShowCheatManagerHint)) changes++;
        };

        vm.SelectedResult = cheatRow;
        Assert.True(changes >= 1, "ShowCheatManagerHint must fire PropertyChanged on selection");
        Assert.True(vm.ShowCheatManagerHint);

        vm.SelectedResult = normalRow;
        Assert.True(changes >= 2, "PropertyChanged must fire again on subsequent selection");
        Assert.False(vm.ShowCheatManagerHint);
    }

    // [CONSOLE-CHEATMGR-HINT] The warning's text lives only in en.axaml and the panel binds
    // it with StaticResource; it must name no developer's private note (a "See memory ..."
    // pointer is meaningless to every user). These pin the key, its wording and the binding.

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The Console's tooltips name the parameter dialog by the title the user
    /// sees, not by its C# class.</summary>
    [Theory]
    [InlineData("str.Tip.Con.CommandInput")]
    [InlineData("str.Tip.Con.RunRow")]
    public void Console_tooltips_do_not_name_the_dialog_class(string key)
    {
        var tip = Res.Get(key);
        Assert.False(string.IsNullOrEmpty(tip), key + " is not in en.axaml");
        Assert.DoesNotContain("InvokeParamDialog", tip, StringComparison.Ordinal);
        Assert.Contains("Invoke dialog", tip, StringComparison.Ordinal);
    }

    [Fact]
    public void CheatManagerHint_wording_is_a_Shipping_caveat_without_internal_references()
    {
        var axaml = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        const string open = "x:Key=\"str.Con.CheatManagerHint\">";
        int start = axaml.IndexOf(open, StringComparison.Ordinal);
        Assert.True(start >= 0, "str.Con.CheatManagerHint missing from en.axaml");
        start += open.Length;
        var text = axaml[start..axaml.IndexOf("</sys:String>", start, StringComparison.Ordinal)];

        Assert.Contains("Shipping", text, StringComparison.Ordinal);
        Assert.DoesNotContain("memory", text, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain("feedback_", text, StringComparison.OrdinalIgnoreCase);

        // The cause is a missing instance, not a missing body: a stock 4.27.2 Shipping EXE
        // keeps UCheatManager's bodies (docs/lessons-learned.md, the UCheatManager entry).
        Assert.DoesNotContain("compiled out", text, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain("stripped", text, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public void CheatManagerHint_panel_binds_the_resource_and_the_flag()
    {
        var panel = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/ConsolePanel.axaml"));
        Assert.Contains("IsVisible=\"{Binding ShowCheatManagerHint}\"", panel, StringComparison.Ordinal);
        Assert.Contains("Text=\"{StaticResource str.Con.CheatManagerHint}\"", panel, StringComparison.Ordinal);

        var vm = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/ViewModels/ConsoleViewModel.cs"));
        Assert.DoesNotContain("See memory", vm, StringComparison.Ordinal);
    }

    /// <summary>
    /// The OVER-SWAP control for [FUNCDENOM-2026-08-26]. Two of this panel's three
    /// sentences read as PROVENANCE ("N functions from M classes") and must quote the
    /// CONTRIBUTING count; the third says "N classes scanned", which must keep quoting the
    /// EXAMINED count. A change that swapped all three would be wrong in the opposite
    /// direction, and nothing else would catch it.
    /// </summary>
    [Fact]
    public async Task The_scanned_sentence_keeps_the_examined_count_while_provenance_uses_contributing()
    {
        // 3 examined, 1 contributing — deliberately different, so a sentence quoting the
        // wrong field renders a different string.
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 2, ScannedClasses = 3, ScannedObjects = 500, Limit = 100_000,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="UCheatManager", ClassAddr="0x1000", FuncName="Fly",
                            FunctionFlags=FUNC_Exec },
                    new() { ClassName="UCheatManager", ClassAddr="0x1000", FuncName="God",
                            FunctionFlags=FUNC_Exec },
                },
            },
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        // Exec commands WERE discovered, so this renders the "N classes scanned" sentence,
        // which asks how many were EXAMINED.
        Assert.Contains("3 classes scanned", vm.StatusText);
        Assert.DoesNotContain("1 classes scanned", vm.StatusText);
    }

    /// <summary>
    /// ...and the sibling: when NOTHING was found, the sentence is provenance
    /// ("scanned N functions from M classes") and must quote the CONTRIBUTING count.
    /// </summary>
    [Fact]
    public async Task The_no_exec_sentence_uses_the_contributing_count()
    {
        var fake = new FakeDumpService
        {
            NextListResult = new AllFunctionsResult
            {
                Total = 2, ScannedClasses = 7, ScannedObjects = 500, Limit = 100_000,
                Functions = new List<AllFunctionEntry>
                {
                    new() { ClassName="AThing", ClassAddr="0xA", FuncName="Tick",
                            FunctionFlags=FUNC_BlueprintCallable },
                    new() { ClassName="AThing", ClassAddr="0xA", FuncName="Zzz",
                            FunctionFlags=FUNC_BlueprintCallable },
                },
            },
        };
        var vm = CreateVm(fake);

        await vm.LoadCommand.ExecuteAsync(null);

        Assert.Contains("from 1 classes", vm.StatusText);
        Assert.DoesNotContain("from 7 classes", vm.StatusText);
    }
}
