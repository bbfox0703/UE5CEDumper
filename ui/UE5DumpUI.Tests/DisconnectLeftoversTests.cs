using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// What one game leaves on screen must not be read as the next one's: an error line, a baseline, and the status of a
/// batch the disconnect ended. Also the two status lines a refresh of the same panel would spoil.
/// </summary>
public class DisconnectLeftoversTests
{
    private static MockPlatformService Platform() => new(System.IO.Path.GetTempPath());

    // ── [POINTERS-DISCONNECT-STALE-ERROR] ───────────────────────────────────────────────────────────────────────

    private sealed class PointersDump : StubDumpService
    {
        public bool FailRead { get; set; }
        public override Task ResetDiagnosticsAsync(CancellationToken ct = default) => Task.CompletedTask;
        public override Task<DiagnosticsResult> GetDiagnosticsAsync(int limit = 25, bool ownCommands = false, CancellationToken ct = default)
            => FailRead ? throw new System.IO.IOException("pipe is broken") : Task.FromResult(new DiagnosticsResult());
    }

    [Fact]
    public void Pointers_a_disconnect_takes_the_error_line_with_it()
    {
        var vm = new PointerPanelViewModel(Platform(), new PointersDump(), new MockLoggingService());
        vm.ErrorMessage = "DLL error: UE 4.17 does not fit this game";

        vm.ClearOnDisconnect();

        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage));
    }

    /// <summary>An Extra Scan sleeps between its polls: its next one finds the pipe gone after the panel was cleared, and
    /// writes that. The next game's session must not start under it.</summary>
    [Fact]
    public void Pointers_a_new_session_starts_without_an_error_written_after_the_disconnect()
    {
        var vm = new PointerPanelViewModel(Platform(), new PointersDump(), new MockLoggingService());
        vm.ClearOnDisconnect();
        vm.ErrorMessage = "Not connected to pipe server";

        vm.ResetScanState();                            // what the main window does for every fresh session

        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage));
    }

    // ── Reset counters: the confirmation outlives the refresh the reset itself runs ──────────────────────────────

    [Fact]
    public async Task Diagnostics_reset_still_says_so_after_its_own_refresh()
    {
        var vm = new PointerPanelViewModel(Platform(), new PointersDump(), new MockLoggingService());

        await vm.ResetDiagnosticsCommand.ExecuteAsync(null);

        Assert.Equal(Res.Get("str.System.Diag.Reset.Done"), vm.DiagStatus);
        await vm.RefreshDiagnosticsCommand.ExecuteAsync(null);   // the user's own Refresh does clear it
        Assert.Equal("", vm.DiagStatus);
    }

    [Fact]
    public async Task Diagnostics_reset_does_not_cover_a_refresh_that_failed()
    {
        var vm = new PointerPanelViewModel(Platform(), new PointersDump { FailRead = true }, new MockLoggingService());

        await vm.ResetDiagnosticsCommand.ExecuteAsync(null);

        Assert.NotEqual(Res.Get("str.System.Diag.Reset.Done"), vm.DiagStatus);
        Assert.NotEqual("", vm.DiagStatus);
    }

    // ── A Live Funcs baseline belongs to the game it was recorded on ─────────────────────────────────────────────

    private sealed class ProfileDump : StubDumpService
    {
        public string Func { get; set; } = "Tick";
        public override Task<PeProfileResult> PeProfileGetAsync(int limit = 200, CancellationToken ct = default)
            => Task.FromResult(new PeProfileResult
            {
                Entries = new() { new PeProfileEntry { ClassName = "APawn", FuncName = Func, Count = 900 } },
                DistinctFuncs = 1, TotalCalls = 900,
            });
    }

    private static EngineState Game(string hash, string module) => new() { PeHash = hash, ModuleName = module };

    private static async Task<(LiveFuncsViewModel Vm, ProfileDump Dump)> WithBaselineOn(EngineState game)
    {
        var dump = new ProfileDump();
        var vm = new LiveFuncsViewModel(dump, new MockLoggingService());
        vm.SetEngineState(game);
        await vm.RefreshCommand.ExecuteAsync(null);
        vm.SetBaselineCommand.Execute(null);
        Assert.True(vm.DiffMode);                       // the precondition
        Assert.StartsWith("Baseline: 1", vm.BaselineStatus);
        vm.ResetOnDisconnect();
        return (vm, dump);
    }

    [Fact]
    public async Task LiveFuncs_another_game_drops_the_baseline_and_says_which_it_was()
    {
        var (vm, _) = await WithBaselineOn(Game("AAAA", "GameA.exe"));

        vm.SetEngineState(Game("BBBB", "GameB.exe"));

        Assert.False(vm.DiffMode);
        Assert.False(vm.BaselineStatusVisible);
        Assert.DoesNotContain("Baseline: 1", vm.BaselineStatus);
        Assert.Contains("another game", vm.StatusText);
    }

    [Theory]
    [InlineData("AAAA", "GameA.exe")]     // the game restarted, or the pipe dropped and came back
    [InlineData("", "GameA.exe")]         // no hash this time: the exe name decides
    public async Task LiveFuncs_the_same_game_keeps_the_baseline(string hash, string module)
    {
        var (vm, _) = await WithBaselineOn(Game("AAAA", "GameA.exe"));

        vm.SetEngineState(Game(hash, module));

        Assert.True(vm.DiffMode);
        Assert.StartsWith("Baseline: 1", vm.BaselineStatus);
    }

    [Fact]
    public async Task LiveFuncs_two_games_with_one_exe_name_are_told_apart_by_their_hash()
    {
        var (vm, _) = await WithBaselineOn(Game("AAAA", "Game-Win64-Shipping.exe"));

        vm.SetEngineState(Game("BBBB", "Game-Win64-Shipping.exe"));

        Assert.False(vm.DiffMode);
    }

    [Fact]
    public async Task LiveFuncs_rows_left_from_another_game_cannot_become_this_games_baseline()
    {
        var dump = new ProfileDump();
        var vm = new LiveFuncsViewModel(dump, new MockLoggingService());
        vm.SetEngineState(Game("AAAA", "GameA.exe"));
        await vm.RefreshCommand.ExecuteAsync(null);
        vm.ResetOnDisconnect();
        vm.SetEngineState(Game("BBBB", "GameB.exe"));
        Assert.Single(vm.Results);                      // the precondition: A's rows are still listed

        vm.SetBaselineCommand.Execute(null);
        Assert.False(vm.DiffMode);
        Assert.Contains("another game", vm.StatusText);

        await vm.RefreshCommand.ExecuteAsync(null);     // B's own rows can
        vm.SetBaselineCommand.Execute(null);
        Assert.True(vm.DiffMode);
    }

    // ── A batch the disconnect ended writes nothing over the emptied panel ───────────────────────────────────────

    /// <summary>Ends the connection inside the first scan. "die": the pipe's own error; "cancel": the call
    /// sees the cancelled token, as PipeClient's does; "answer": the reply had already arrived.</summary>
    private sealed class DroppingDump(string how) : StubDumpService
    {
        public Action? Drop { get; set; }
        private Task<T> Scan<T>(CancellationToken ct) where T : new()
        {
            Drop!();
            if (how == "die") throw new System.IO.IOException("pipe is broken");
            if (how == "cancel") throw new OperationCanceledException(ct);
            return Task.FromResult(new T());
        }
        public override Task<FindPropertyXrefsResult> FindFunctionsByClassAsync(string classAddr, bool gameOnly = true,
            int maxResults = 200, CancellationToken ct = default) => Scan<FindPropertyXrefsResult>(ct);
        public override Task<FindPropertyXrefsResult> FindPropertyXrefsAsync(string propAddr, bool gameOnly = true,
            int maxResults = 200, CancellationToken ct = default) => Scan<FindPropertyXrefsResult>(ct);
        public override Task<FunctionPropRefsResult> WalkFunctionPropsAsync(string funcAddr, CancellationToken ct = default)
            => Scan<FunctionPropRefsResult>(ct);
    }

    public static TheoryData<string, string> Batches()
    {
        var d = new TheoryData<string, string>();
        foreach (var panel in new[] { "classes", "instances", "functions", "properties", "propsearch" })
            foreach (var how in new[] { "cancel", "die", "answer" })
                d.Add(panel, how);
        return d;
    }

    [Theory]
    [MemberData(nameof(Batches))]
    public async Task A_batch_ended_by_a_disconnect_leaves_the_cleared_panel_alone(string panel, string how)
    {
        var dump = new DroppingDump(how);
        var log = new MockLoggingService();
        Func<string?> status;
        Func<Task> run;
        Action clear;
        switch (panel)
        {
            case "classes":
            {
                var vm = new GameClassFilterViewModel(dump, log, Platform());
                var rows = new List<GameClassEntry> { new() { ClassName = "A", ClassAddr = "0x1000" }, new() { ClassName = "B", ClassAddr = "0x2000" } };
                (status, run, clear) = (() => vm.StatusText, () => vm.BatchFindFuncCommand.ExecuteAsync(rows), vm.ClearOnDisconnect);
                break;
            }
            case "instances":
            {
                var vm = new InstanceFinderViewModel(dump, log, Platform());
                var rows = new List<InstanceResult> { new() { ClassName = "A", ClassAddress = "0x1000" }, new() { ClassName = "B", ClassAddress = "0x2000" } };
                (status, run, clear) = (() => vm.StatusText, () => vm.BatchFindFuncsCommand.ExecuteAsync(rows), vm.ClearOnDisconnect);
                break;
            }
            case "functions":
            {
                var vm = new InterestingFunctionsViewModel(dump, log);
                var rows = Enumerable.Range(1, 2).Select(i => BatchXrefCancelVsDisconnectTests.FuncRow("F" + i)).ToList();
                (status, run, clear) = (() => vm.StatusText, () => vm.BatchFindFuncPropsCommand.ExecuteAsync(rows), vm.ClearOnDisconnect);
                break;
            }
            case "properties":
            {
                var vm = new InterestingPropertiesViewModel(dump, log);
                var rows = new List<ScoredPropertyRow> { BatchXrefCancelVsDisconnectTests.PropRow("P"), BatchXrefCancelVsDisconnectTests.PropRow("Q") };
                (status, run, clear) = (() => vm.StatusText, () => vm.BatchFindFuncsCommand.ExecuteAsync(rows), vm.ClearOnDisconnect);
                break;
            }
            default:
            {
                var vm = new PropertySearchViewModel(dump, log);
                var rows = new List<PropertySearchMatch> { new() { PropName = "P", FieldAddr = "0x1000" }, new() { PropName = "Q", FieldAddr = "0x2000" } };
                (status, run, clear) = (() => vm.StatusText, () => vm.BatchFindFuncsCommand.ExecuteAsync(rows), vm.ClearOnDisconnect);
                break;
            }
        }
        string? cleared = null;
        dump.Drop = () => { if (cleared != null) return; clear(); cleared = status(); };

        await run();

        Assert.NotNull(cleared);                        // the disconnect did happen inside the batch
        Assert.Equal(cleared, status());
    }

    // ── A list still being scored when the game goes ─────────────────────────────────────────────────────────────

    private sealed class ListingDump : StubDumpService
    {
        public TaskCompletionSource Reply { get; } = new(TaskCreationOptions.RunContinuationsAsynchronously);
        public bool Fail { get; init; }

        public override async Task<AllFunctionsResult> ListAllFunctionsAsync(
            bool gameOnly = true, int limit = 100000, CancellationToken ct = default)
        {
            await Reply.Task;
            if (Fail) throw new System.IO.IOException("Pipe disconnected");
            return new AllFunctionsResult
            {
                Total = 1, ScannedClasses = 1,
                Functions = new() { new AllFunctionEntry { ClassName = "APawn", FuncName = "SetHealth", FunctionFlags = 0x0400_0200 } },
            };
        }

        public override async Task<PropertySearchBatchResult> SearchPropertiesBatchAsync(
            string[] queries, string[]? types = null, bool gameOnly = true, int limitPerQuery = 200, CancellationToken ct = default)
        {
            await Reply.Task;
            if (Fail) throw new System.IO.IOException("Pipe disconnected");
            return new PropertySearchBatchResult
            {
                Total = 1, ScannedClasses = 1,
                PerQuery = new() { new() { Query = "health", MatchCount = 1,
                    Results = new() { new PropertySearchMatch { ClassName = "APawn", PropName = "Health", PropType = "FloatProperty" } } } },
            };
        }
    }

    /// <summary>The scoring runs after the last reply, on another thread: a disconnect in between clears the panel, and
    /// the rows of the game that is gone must not come back into it.</summary>
    [Theory]
    [InlineData("functions", false)]
    [InlineData("properties", false)]
    [InlineData("console", false)]
    [InlineData("functions", true)]
    [InlineData("properties", true)]
    [InlineData("console", true)]
    public async Task A_load_the_disconnect_overtook_leaves_the_panel_cleared(string panel, bool fails)
    {
        async Task<(int Rows, string Status, string? Error, bool Loading)> Run(bool disconnect)
        {
            var dump = new ListingDump { Fail = fails };
            var log = new MockLoggingService();
            (Func<Task> load, Action clear, Func<(int, string, string?, bool)> shown) = panel switch
            {
                "functions" => Of(new InterestingFunctionsViewModel(dump, log)),
                "properties" => Of2(new InterestingPropertiesViewModel(dump, log)),
                _ => Of3(new ConsoleViewModel(dump, log)),
            };
            var loading = load();
            if (disconnect) clear();
            var cleared = shown();
            dump.Reply.SetResult();
            await loading;
            var after = shown();
            if (disconnect) Assert.Equal(cleared.Item2, after.Item2);
            return after;
        }

        var (rows, _, error, busy) = await Run(disconnect: true);
        Assert.Equal(0, rows);
        Assert.True(string.IsNullOrEmpty(error), error);
        Assert.False(busy);

        var normal = await Run(disconnect: false);      // the control: the same reply without the disconnect is shown
        Assert.Equal(fails ? 0 : 1, normal.Rows);
        Assert.Equal(fails, !string.IsNullOrEmpty(normal.Error));

        static (Func<Task>, Action, Func<(int, string, string?, bool)>) Of(InterestingFunctionsViewModel vm)
            => (() => vm.LoadCommand.ExecuteAsync(null), vm.ClearOnDisconnect, () => (vm.Results.Count, vm.StatusText, vm.ErrorMessage, vm.IsLoading));
        static (Func<Task>, Action, Func<(int, string, string?, bool)>) Of2(InterestingPropertiesViewModel vm)
            => (() => vm.LoadCommand.ExecuteAsync(null), vm.ClearOnDisconnect, () => (vm.Results.Count, vm.StatusText, vm.ErrorMessage, vm.IsLoading));
        static (Func<Task>, Action, Func<(int, string, string?, bool)>) Of3(ConsoleViewModel vm)
            => (() => vm.LoadCommand.ExecuteAsync(null), vm.ClearOnDisconnect, () => (vm.Results.Count, vm.StatusText, vm.ErrorMessage, vm.IsLoading));
    }

    /// <summary>[SELFTEST-OLD-GAME-2026-12-30] The Self-Test verdict and the process figures are about the game they were read
    /// from.</summary>
    [Fact]
    public async Task A_new_session_starts_without_the_last_games_self_test_and_figures()
    {
        var vm = new PointerPanelViewModel(Platform(), new PointersDump(), new MockLoggingService());
        await vm.RefreshDiagnosticsCommand.ExecuteAsync(null);
        Assert.NotEqual("", vm.DiagSummary);
        vm.DiagCommands.Add(new DiagnosticsCommandEntry());
        vm.SelfTestPassed = vm.SelfTestFailed = vm.SelfTestHasResult = true;
        vm.SelfTestResultText = "Add_IntInt(3,4) = 7";

        vm.ClearOnDisconnect();

        Assert.False(vm.SelfTestPassed || vm.SelfTestFailed || vm.SelfTestHasResult);
        Assert.Equal("", vm.SelfTestResultText);
        Assert.Equal("", vm.DiagSummary + vm.DiagProcess + vm.DiagGameThread + vm.DiagStatus);
        Assert.Empty(vm.DiagCommands);
    }

    // ── [VS-DISCONNECT-STALE-ERROR-2026-12-30] ──────────────────────────────────────────────────────────────────

    private sealed class ClassesDump : StubDumpService
    {
        public TaskCompletionSource<ClassListResult> Answer { get; } = new();
        public override Task<ClassListResult> ListClassesAsync(bool gameOnly = true, int limit = 5000, CancellationToken ct = default)
            => Answer.Task;
    }

    [Fact]
    public void ValueSearch_the_next_game_starts_without_the_last_ones_error()
    {
        var vm = new ValueSearchViewModel(new StubDumpService(), new MockLoggingService()) { ErrorMessage = "First Scan failed: pipe" };

        vm.ClearOnDisconnect();
        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage));

        vm.ErrorMessage = "First Scan failed: pipe";       // the running scan's own catch, after the panel was cleared
        vm.SetEngineState(new EngineState());
        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage));
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task GameClasses_a_load_the_disconnect_ended_leaves_nothing_behind(bool failsAfter)
    {
        var dump = new ClassesDump();
        var vm = new GameClassFilterViewModel(dump, new MockLoggingService(), Platform());
        var load = vm.LoadCommand.ExecuteAsync(null);
        if (failsAfter)
        {
            vm.ClearOnDisconnect();
            dump.Answer.SetException(new System.IO.IOException("pipe is broken"));
            await load;
        }
        else
        {
            dump.Answer.SetException(new System.IO.IOException("pipe is broken"));
            await load;
            Assert.False(string.IsNullOrEmpty(vm.ErrorMessage));     // precondition: the load did fail
            vm.ClearOnDisconnect();
        }

        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage));
        Assert.Equal("", vm.StatusText);
        Assert.False(vm.IsLoading);
    }
}
