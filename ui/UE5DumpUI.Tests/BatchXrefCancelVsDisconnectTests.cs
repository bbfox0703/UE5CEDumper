using System;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// "Find Funcs cancelled at N/M" only for a real cancel.
///
/// <para>
/// <see cref="PipeClient"/> distinguishes three causes: a CALLER cancel throws an
/// <see cref="OperationCanceledException"/> carrying the caller's own token, a deliberate
/// teardown throws one carrying the client's token, and an unexpected pipe death — game
/// crash, DLL unload — arrives as an <see cref="System.IO.IOException"/>. A batch loop
/// catching <c>OperationCanceledException</c> bare would read every one of those as "you
/// pressed Cancel", with nothing written to the log. The batch loops here take the shape
/// their siblings (Property Search, Instance Finder) use.
/// </para>
/// <para>
/// Both tests below drive the SAME loop with the SAME exception TYPE and differ only in
/// which token it carries — which is precisely the distinction a bare catch cannot
/// make.
/// </para>
/// </summary>
public class BatchXrefCancelVsDisconnectTests
{
    private sealed class NoopLog : ILoggingService
    {
        public List<string> Errors { get; } = new();
        public void Info(string message) { }
        public void Warn(string message) { }
        public void Error(string message) => Errors.Add(message);
        public void Error(string message, Exception ex) => Errors.Add(message);
        public void Debug(string message) { }
        public void Info(string category, string message) { }
        public void Warn(string category, string message) { }
        public void Error(string category, string message) => Errors.Add(message);
        public void Error(string category, string message, Exception ex) => Errors.Add(message);
        public void Debug(string category, string message) { }
        public void StartProcessMirror(string processName) { }
        public void StopProcessMirror() { }
    }

    // ==================================================================
    // Interesting PROPERTIES — batch "Find Funcs" (find_property_xrefs)
    // ==================================================================

    private sealed class XrefDump : StubDumpService
    {
        /// <summary>Runs before each call; lets a test cancel the batch mid-flight.</summary>
        public Action? OnCall { get; set; }
        public Func<FindPropertyXrefsResult>? Throwing { get; set; }
        public int Calls { get; private set; }

        public override Task<FindPropertyXrefsResult> FindPropertyXrefsAsync(
            string propAddr, bool gameOnly = true, int maxResults = 200,
            CancellationToken ct = default)
        {
            Calls++;
            OnCall?.Invoke();
            if (Throwing != null) return Task.FromResult(Throwing());
            return Task.FromResult(new FindPropertyXrefsResult());
        }
    }

    internal static ScoredPropertyRow PropRow(string name) => new()
    {
        Match = new PropertySearchMatch
        {
            ClassName = "BP_Enemy_C", PropName = name, FieldAddr = name == "Mana" ? "0xDEAD0100" : "0xDEAD0000",
        },
        FinalScore = 10, Category = PropertyCategory.Stats,
        KeywordHits = 1, ClassBonus = 0, IsUnusualLocation = false,
    };

    /// <summary>
    /// A pipe-side OCE that is NOT the user's cancel (token-less / another token) must
    /// read as a FAILURE and be logged — never "Find Funcs cancelled at 0/2",
    /// silently.
    /// </summary>
    [Fact]
    public async Task Properties_batch_reports_a_disconnect_as_failed_not_cancelled()
    {
        var log = new NoopLog();
        var dump = new XrefDump
        {
            // Token-less: exactly what a connection-loss OCE looks like to the caller.
            Throwing = () => throw new OperationCanceledException("Pipe disconnected during send"),
        };
        var vm = new InterestingPropertiesViewModel(dump, log);

        await vm.BatchFindFuncsCommand.ExecuteAsync(
            new List<ScoredPropertyRow> { PropRow("Health"), PropRow("Mana") });

        Assert.Contains("failed", vm.StatusText);
        Assert.DoesNotContain("cancelled", vm.StatusText);
        Assert.NotEmpty(log.Errors);   // a disconnect must leave a trace
    }

    /// <summary>Negative control: a REAL cancel must still read as a cancel.</summary>
    [Fact]
    public async Task Properties_batch_still_reports_a_real_cancel_as_cancelled()
    {
        var log = new NoopLog();
        var dump = new XrefDump();
        var vm = new InterestingPropertiesViewModel(dump, log);
        dump.OnCall = () => vm.CancelXrefBatchCommand.Execute(null);

        await vm.BatchFindFuncsCommand.ExecuteAsync(
            new List<ScoredPropertyRow> { PropRow("Health"), PropRow("Mana") });

        Assert.Contains("cancelled", vm.StatusText);
        Assert.DoesNotContain("failed", vm.StatusText);
    }

    // ==================================================================
    // Interesting FUNCTIONS — batch "Props" (walk_function_props)
    // ==================================================================

    private sealed class PropsDump : StubDumpService
    {
        public Action? OnCall { get; set; }
        public bool Throw { get; set; }

        public override Task<FunctionPropRefsResult> WalkFunctionPropsAsync(
            string funcAddr, CancellationToken ct = default)
        {
            OnCall?.Invoke();
            if (Throw) throw new OperationCanceledException("Pipe disconnected during send");
            return Task.FromResult(new FunctionPropRefsResult());
        }
    }

    internal static ScoredFunctionRow FuncRow(string name) => new()
    {
        Entry = new AllFunctionEntry
        {
            ClassName = "BP_Enemy_C", FuncName = name, FuncAddr = "0xBEEF0000",
        },
        FinalScore = 10, Category = FunctionCategory.Stats,
        KeywordHits = 1, ClassBonus = 0, FlagBonus = 0,
    };

    [Fact]
    public async Task Functions_props_batch_reports_a_disconnect_as_failed_not_cancelled()
    {
        var log = new NoopLog();
        var vm = new InterestingFunctionsViewModel(new PropsDump { Throw = true }, log);

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(
            new List<ScoredFunctionRow> { FuncRow("GetHealth"), FuncRow("SetHealth") });

        Assert.Contains("failed", vm.StatusText);
        Assert.DoesNotContain("cancelled", vm.StatusText);
        Assert.NotEmpty(log.Errors);
    }

    [Fact]
    public async Task Functions_props_batch_still_reports_a_real_cancel_as_cancelled()
    {
        var log = new NoopLog();
        var dump = new PropsDump();
        var vm = new InterestingFunctionsViewModel(dump, log);
        dump.OnCall = () => vm.CancelXrefBatchCommand.Execute(null);

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(
            new List<ScoredFunctionRow> { FuncRow("GetHealth"), FuncRow("SetHealth") });

        Assert.Contains("cancelled", vm.StatusText);
        Assert.DoesNotContain("failed", vm.StatusText);
    }

    // ==================================================================
    // The disassembler's instruction budget must reach the cell.
    // ==================================================================

    /// <summary>A props walk whose <c>BudgetHit</c> the test controls.</summary>
    private sealed class BudgetPropsDump : StubDumpService
    {
        public bool BudgetHit { get; set; }
        public List<FunctionPropRef> Props { get; } = new();

        public override Task<FunctionPropRefsResult> WalkFunctionPropsAsync(
            string funcAddr, CancellationToken ct = default)
            => Task.FromResult(new FunctionPropRefsResult
            {
                Method = "disasm", BudgetHit = BudgetHit, Props = Props,
            });
    }

    /// <summary>
    /// The native disassembler stops at 8,192 instructions (<c>Denken.cpp</c> <c>kInstrBudget</c>) and
    /// reports it as <c>budget_hit</c>. Truncated, the props list is a PREFIX — so a bare
    /// "0" in the Uses column reads as "this function touches no class fields", which is
    /// the conclusion the user acts on. The same cell-level lie the deadline flag below guards.
    ///
    /// <para><b>The pair is the test.</b> "The marker appears" alone is satisfied by a
    /// marker appended unconditionally, which would make every row look truncated and the
    /// column useless. The control asserts an untruncated walk writes exactly <c>"0"</c>.</para>
    ///
    /// <para>⚠ No live run reaches the truncated branch: no native UFunction on DumperTest
    /// is big enough to trip the budget, so every walk there returns <c>budget_hit=false</c>
    /// — which is also what a hardwired <c>false</c> produces —
    /// <c>[AF7-BUDGET-2026-08-22]</c>.</para>
    /// </summary>
    [Fact]
    public async Task Functions_props_batch_marks_a_budget_truncated_row_partial_in_the_cell()
    {
        var rows = new List<ScoredFunctionRow> { FuncRow("HugeNativeFunc") };
        var vm = new InterestingFunctionsViewModel(
            new BudgetPropsDump { BudgetHit = true }, new NoopLog());

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(rows);

        Assert.NotEqual("0", rows[0].XrefInfo);
        Assert.EndsWith(PartialResultNotice.CellMarker, rows[0].XrefInfo);
    }

    /// <summary>The control for the test above: an untruncated walk writes a bare "0".</summary>
    [Fact]
    public async Task Functions_props_batch_leaves_an_untruncated_row_unmarked()
    {
        var rows = new List<ScoredFunctionRow> { FuncRow("SmallNativeFunc") };
        var vm = new InterestingFunctionsViewModel(
            new BudgetPropsDump { BudgetHit = false }, new NoopLog());

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(rows);

        Assert.Equal("0", rows[0].XrefInfo);
        Assert.DoesNotContain(PartialResultNotice.CellMarker, rows[0].XrefInfo);
    }

    // ==================================================================
    // [W3-BATCH-METHOD] a function that was never analysed must not read as "0".
    // ==================================================================

    /// <summary>A props walk whose method tag the test controls, with no props.</summary>
    private sealed class MethodPropsDump : StubDumpService
    {
        public string Method { get; set; } = "bytecode";

        public override Task<FunctionPropRefsResult> WalkFunctionPropsAsync(
            string funcAddr, CancellationToken ct = default)
            => Task.FromResult(new FunctionPropRefsResult { Method = Method });
    }

    /// <summary>
    /// Two of the DLL's four method tags mean nothing was analysed: "none" (the Func offset is
    /// unresolved on this build) and "blueprint_no_script" (refused: disassembling would read the shared
    /// interpreter). A batch that reads Props and BudgetHit and never Method writes a bare "0" for both --
    /// "analysed, touches no class fields", the conclusion the user acts on. The single-function dialog
    /// says "NOTHING was analysed", and the batch row must say no less.
    /// </summary>
    [Theory]
    [InlineData("none")]
    [InlineData("blueprint_no_script")]
    [InlineData("bytecode_unreadable")]   // a Script header whose buffer did not read
    public async Task Functions_props_batch_marks_a_not_analysed_row_as_such(string method)
    {
        var rows = new List<ScoredFunctionRow> { FuncRow("NativeOrEmptyBlueprint") };
        var vm = new InterestingFunctionsViewModel(new MethodPropsDump { Method = method }, new NoopLog());

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(rows);

        Assert.Equal("n/a", rows[0].XrefInfo);
        Assert.Contains("NOT analysed", vm.StatusText);
    }

    /// <summary>The control: an analysed function with no class fields still writes a bare "0".</summary>
    [Theory]
    [InlineData("bytecode")]
    [InlineData("disasm")]
    public async Task Functions_props_batch_keeps_a_real_zero(string method)
    {
        var rows = new List<ScoredFunctionRow> { FuncRow("Analysed") };
        var vm = new InterestingFunctionsViewModel(new MethodPropsDump { Method = method }, new NoopLog());

        await vm.BatchFindFuncPropsCommand.ExecuteAsync(rows);

        Assert.Equal("0", rows[0].XrefInfo);
        Assert.DoesNotContain("NOT analysed", vm.StatusText);
    }

    // ==================================================================
    // The deadline flag must reach the cell and the roll-up.
    // ==================================================================

    private sealed class DeadlineXrefDump : StubDumpService
    {
        public override Task<FindPropertyXrefsResult> FindPropertyXrefsAsync(
            string propAddr, bool gameOnly = true, int maxResults = 200,
            CancellationToken ct = default)
            => Task.FromResult(new FindPropertyXrefsResult
            {
                Scan = new PropertyXrefScanStats { DeadlineHit = true, DurationMs = 30_000 },
            });
    }

    /// <summary>
    /// A sweep that ran out of the DLL's 30 s budget wrote a bare "0" into the cell —
    /// the signal the user reads as "no Blueprint function touches this field, so
    /// freezing it is safe". The single-row dialog on the same DLL call has always
    /// printed "[DEADLINE HIT — partial]", so two UI paths over one call disagreed.
    /// </summary>
    [Fact]
    public async Task Properties_batch_marks_a_timed_out_row_partial_in_the_cell_and_the_summary()
    {
        var rows = new List<ScoredPropertyRow> { PropRow("Health") };
        var vm = new InterestingPropertiesViewModel(new DeadlineXrefDump(), new NoopLog());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        Assert.NotEqual("0", rows[0].XrefInfo);
        Assert.True(Helpers.XrefFormat.IsPartialCell(rows[0].XrefInfo));
        Assert.Contains("deadline", vm.StatusText);
        Assert.Contains("not found YET", vm.StatusText);
    }

    /// <summary>
    /// A partial cell must not be treated as cached on a re-run: re-running it can still
    /// find something, and skipping it would make the partial answer permanent.
    /// </summary>
    [Fact]
    public async Task Properties_batch_rescans_a_partial_row_instead_of_treating_it_as_cached()
    {
        var rows = new List<ScoredPropertyRow> { PropRow("Health") };
        rows[0].XrefInfo = "0" + PartialResultNotice.CellMarker;   // left over from a timed-out run
        var dump = new XrefDump();
        var vm = new InterestingPropertiesViewModel(dump, new NoopLog());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        Assert.Equal(1, dump.Calls);          // re-scanned, not skipped
        Assert.Equal("0", rows[0].XrefInfo);  // ...and the clean result replaced the marker
    }

    // [FIXED-ARRAY-REST-2026-12-23] The values of one array are rows of one property, and a sweep answers for it.
    [Fact]
    public async Task Batch_sweeps_a_property_once_for_all_its_rows()
    {
        ScoredPropertyRow Row(string name, string addr) => new()
        {
            Match = new PropertySearchMatch { ClassName = "Gun", PropName = name, FieldAddr = addr },
            FinalScore = 10, Category = PropertyCategory.Stats, KeywordHits = 1, ClassBonus = 0, IsUnusualLocation = false,
        };
        var dump = new XrefDump();
        var props = new List<ScoredPropertyRow> { Row("Ammo[0]", "0xA0"), Row("Speed", "0xB0"), Row("Ammo[1]", "0xA0") };
        var vm = new InterestingPropertiesViewModel(dump, new NoopLog());
        await vm.BatchFindFuncsCommand.ExecuteAsync(props);
        Assert.Equal(2, dump.Calls);
        Assert.All(props, r => Assert.Equal("0", r.XrefInfo));
        Assert.Contains("0/2 referenced", vm.StatusText);

        var found = props.Select(r => new PropertySearchMatch
            { ClassName = "Gun", PropName = r.PropName, FieldAddr = r.Match.FieldAddr }).ToList();
        found[2].XrefInfo = "2 · A, B";   // one row of Ammo already has the answer, which is the other's too
        var search = new PropertySearchViewModel(dump, new NoopLog());
        await search.BatchFindFuncsCommand.ExecuteAsync(found);
        Assert.Equal(3, dump.Calls);
        Assert.Equal(new[] { "2 · A, B", "0", "2 · A, B" }, found.Select(m => m.XrefInfo));
        Assert.Contains("1 cached", search.StatusText);
    }

    // A row whose scan failed holds no answer: it is scanned again, and its property's other rows with it.
    [Fact]
    public async Task Batch_scans_a_failed_row_again()
    {
        var dump = new XrefDump();
        var props = new List<ScoredPropertyRow> { PropRow("Ammo[0]"), PropRow("Ammo[1]") };
        props[0].XrefInfo = "—";
        await new InterestingPropertiesViewModel(dump, new NoopLog()).BatchFindFuncsCommand.ExecuteAsync(props);
        Assert.Equal(1, dump.Calls);
        Assert.All(props, r => Assert.Equal("0", r.XrefInfo));

        var found = new List<PropertySearchMatch>
        {
            new() { ClassName = "Gun", PropName = "Ammo[0]", FieldAddr = "0xA0", XrefInfo = "—" },
            new() { ClassName = "Gun", PropName = "Ammo[1]", FieldAddr = "0xA0" },
        };
        await new PropertySearchViewModel(dump, new NoopLog()).BatchFindFuncsCommand.ExecuteAsync(found);
        Assert.Equal(2, dump.Calls);
        Assert.All(found, m => Assert.Equal("0", m.XrefInfo));
    }

    /// <summary>Negative control: a COMPLETE cell is still cached, so the change above
    /// cannot be "the cache stopped working".</summary>
    [Fact]
    public async Task Properties_batch_still_skips_a_complete_cached_row()
    {
        var rows = new List<ScoredPropertyRow> { PropRow("Health") };
        rows[0].XrefInfo = "2 · A, B";
        var dump = new XrefDump();
        var vm = new InterestingPropertiesViewModel(dump, new NoopLog());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        Assert.Equal(0, dump.Calls);
        Assert.Contains("1 cached", vm.StatusText);
    }

    // ==================================================================
    // Game Class Filter — batch "Find Func" (find_functions_by_class).
    //
    // Another site of the same three hazards: the deadline flag discarded,
    // so a timed-out sweep written as a bare "0", and a pipe death reported
    // as "you cancelled".
    // ==================================================================

    private sealed class NoopPlatform : IPlatformService
    {
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => System.IO.Path.GetTempPath();
        public string GetLogDirectoryPath() => System.IO.Path.GetTempPath();
        public Task<bool> CopyToClipboardAsync(string text) => Task.FromResult(true);
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "TEST";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string a, string b, string c)
            => Task.FromResult<string?>(null);
    }

    private sealed class ClassXrefDump : StubDumpService
    {
        public Action? OnCall { get; set; }
        public bool Throw { get; set; }
        public bool Deadline { get; set; }
        public int Calls { get; private set; }

        public override Task<FindPropertyXrefsResult> FindFunctionsByClassAsync(
            string classAddr, bool gameOnly = true, int maxResults = 200,
            CancellationToken ct = default)
        {
            Calls++;
            OnCall?.Invoke();
            if (Throw) throw new OperationCanceledException("Pipe disconnected during send");
            return Task.FromResult(new FindPropertyXrefsResult
            {
                Scan = Deadline
                    ? new PropertyXrefScanStats { DeadlineHit = true, DurationMs = 30_000 }
                    : new PropertyXrefScanStats { DeadlineHit = false },
            });
        }
    }

    private static GameClassEntry ClassRow(string name) =>
        new() { ClassName = name, ClassAddr = "0xC1A550", SuperName = "Actor", ClassPath = "/Game/" + name };

    private static GameClassFilterViewModel ClassVm(ClassXrefDump dump, NoopLog log)
        => new(dump, log, new NoopPlatform());

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The Classes batch counts its units as classes, as its own confirm
    /// prompt and the Instances batch do.</summary>
    [Fact]
    public async Task ClassFilter_batch_partial_and_cap_clauses_count_classes()
    {
        var partial = ClassVm(new ClassXrefDump { Deadline = true }, new NoopLog());
        await partial.BatchFindFuncCommand.ExecuteAsync(new List<GameClassEntry> { ClassRow("A_C"), ClassRow("B_C") });
        Assert.Contains("2 of 2 classes hit the scan deadline", partial.StatusText);
        Assert.DoesNotContain("rows", partial.StatusText);

        var capped = new GameClassFilterViewModel(new CappedDump(), new NoopLog(), new NoopPlatform());
        await capped.BatchFindFuncCommand.ExecuteAsync(new List<GameClassEntry> { ClassRow("A_C"), ClassRow("B_C") });
        Assert.Contains("2 of 2 classes reached the 200-result cap", capped.StatusText);
        Assert.DoesNotContain("rows", capped.StatusText);
    }

    /// <summary>
    /// A sweep that ran out of the DLL's 30 s budget must not be written as a
    /// bare "0" — that reads as "no function takes this class", the opposite of what a
    /// timeout establishes.
    /// </summary>
    [Fact]
    public async Task ClassFilter_batch_marks_a_deadline_hit_cell_as_partial()
    {
        var rows = new List<GameClassEntry> { ClassRow("BP_Enemy_C") };
        var vm = ClassVm(new ClassXrefDump { Deadline = true }, new NoopLog());

        await vm.BatchFindFuncCommand.ExecuteAsync(rows);

        Assert.NotEqual("0", rows[0].XrefInfo);
        Assert.True(Helpers.XrefFormat.IsPartialCell(rows[0].XrefInfo));
        Assert.Contains("deadline", vm.StatusText);
        Assert.Contains("not found YET", vm.StatusText);
    }

    /// <summary>Negative control: a sweep that FINISHED and found nothing keeps its
    /// clean "0", or the marker would be noise on every row.</summary>
    [Fact]
    public async Task ClassFilter_batch_leaves_a_complete_empty_result_as_a_clean_zero()
    {
        var rows = new List<GameClassEntry> { ClassRow("BP_Enemy_C") };
        var vm = ClassVm(new ClassXrefDump { Deadline = false }, new NoopLog());

        await vm.BatchFindFuncCommand.ExecuteAsync(rows);

        Assert.Equal("0", rows[0].XrefInfo);
        Assert.DoesNotContain("deadline", vm.StatusText);
    }

    /// <summary>A partial cell must be re-scanned, not treated as cached — otherwise
    /// the partial answer is permanent for the session.</summary>
    [Fact]
    public async Task ClassFilter_batch_rescans_a_partial_row()
    {
        var rows = new List<GameClassEntry> { ClassRow("BP_Enemy_C") };
        rows[0].XrefInfo = "0" + PartialResultNotice.CellMarker;
        var dump = new ClassXrefDump();
        var vm = ClassVm(dump, new NoopLog());

        await vm.BatchFindFuncCommand.ExecuteAsync(rows);

        Assert.Equal(1, dump.Calls);
        Assert.Equal("0", rows[0].XrefInfo);
    }

    [Fact]
    public async Task ClassFilter_batch_still_skips_a_complete_cached_row()
    {
        var rows = new List<GameClassEntry> { ClassRow("BP_Enemy_C") };
        rows[0].XrefInfo = "2 · A, B";
        var dump = new ClassXrefDump();
        var vm = ClassVm(dump, new NoopLog());

        await vm.BatchFindFuncCommand.ExecuteAsync(rows);

        Assert.Equal(0, dump.Calls);
        Assert.Contains("1 cached", vm.StatusText);
    }

    /// <summary>A token-less OCE is a pipe death, not the user's Cancel.</summary>
    [Fact]
    public async Task ClassFilter_batch_reports_a_disconnect_as_failed_not_cancelled()
    {
        var log = new NoopLog();
        var vm = ClassVm(new ClassXrefDump { Throw = true }, log);

        await vm.BatchFindFuncCommand.ExecuteAsync(
            new List<GameClassEntry> { ClassRow("A_C"), ClassRow("B_C") });

        Assert.Contains("failed", vm.StatusText);
        Assert.DoesNotContain("cancelled", vm.StatusText);
        Assert.NotEmpty(log.Errors);   // and leaves a trace
    }

    /// <summary>Negative control: a REAL cancel must still read as a cancel.</summary>
    [Fact]
    public async Task ClassFilter_batch_still_reports_a_real_cancel_as_cancelled()
    {
        var dump = new ClassXrefDump();
        var vm = ClassVm(dump, new NoopLog());
        dump.OnCall = () => vm.CancelXrefBatchCommand.Execute(null);

        await vm.BatchFindFuncCommand.ExecuteAsync(
            new List<GameClassEntry> { ClassRow("A_C"), ClassRow("B_C") });

        Assert.Contains("cancelled", vm.StatusText);
        Assert.DoesNotContain("failed", vm.StatusText);
    }

    // ==================================================================
    // [W3-XREF-CAP] a row cut off at the result cap is a lower bound -- its own cause, not the deadline's --
    // at all four batch loops (Property Search and Interesting Properties hit the same 200-result cap).
    // ==================================================================

    private static List<PropertyXrefMatch> Matches(int n)
    {
        var list = new List<PropertyXrefMatch>();
        for (int i = 0; i < n; i++) list.Add(new PropertyXrefMatch { FunctionName = $"Fn{i}" });
        return list;
    }

    private sealed class CappedDump : StubDumpService
    {
        private static FindPropertyXrefsResult Capped() => new()
        {
            Xrefs = Matches(200),
            Scan = new PropertyXrefScanStats { CapHit = true, Cap = 200 },
        };

        public override Task<FindPropertyXrefsResult> FindPropertyXrefsAsync(
            string propAddr, bool gameOnly = true, int maxResults = 200, CancellationToken ct = default)
            => Task.FromResult(Capped());

        public override Task<FindPropertyXrefsResult> FindFunctionsByClassAsync(
            string classAddr, bool gameOnly = true, int maxResults = 200, CancellationToken ct = default)
            => Task.FromResult(Capped());
    }

    private static void AssertCappedCell(string cell, string status)
    {
        Assert.StartsWith("200+ ·", cell);
        Assert.False(Helpers.XrefFormat.IsPartialCell(cell));   // a re-run asks for the same 200: not partial
        Assert.Contains("result cap", status);
        Assert.DoesNotContain("deadline", status);
    }

    [Fact]
    public async Task Properties_batch_marks_a_capped_row_as_a_lower_bound_not_partial()
    {
        var rows = new List<ScoredPropertyRow> { PropRow("Health") };
        var vm = new InterestingPropertiesViewModel(new CappedDump(), new NoopLog());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        AssertCappedCell(rows[0].XrefInfo, vm.StatusText);
    }

    [Fact]
    public async Task PropertySearch_batch_marks_a_capped_row_as_a_lower_bound()
    {
        var rows = new List<PropertySearchMatch>
        {
            new() { ClassName = "BP_Enemy_C", PropName = "Health", FieldAddr = "0xDEAD0000" },
        };
        var vm = new PropertySearchViewModel(new CappedDump(), new NoopLog());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        AssertCappedCell(rows[0].XrefInfo, vm.StatusText);
    }

    [Fact]
    public async Task InstanceFinder_batch_marks_a_capped_class_as_a_lower_bound()
    {
        var rows = new List<InstanceResult>
        {
            new() { Address = "0x1000", Name = "E_0", ClassName = "BP_Enemy_C", ClassAddress = "0xC1A550" },
        };
        var vm = new InstanceFinderViewModel(new CappedDump(), new NoopLog(), new NoopPlatform());

        await vm.BatchFindFuncsCommand.ExecuteAsync(rows);

        AssertCappedCell(rows[0].XrefInfo, vm.StatusText);
    }

    // The question before a long batch counts the classes it will scan, and a failed one is scanned again. With no window
    // to ask in, the answer is no, so nothing may be scanned.
    [Theory]
    [InlineData("—")]
    [InlineData("0 ⚠ partial")]
    public async Task InstanceFinder_batch_asks_first_when_many_classes_are_scanned_again(string cell)
    {
        var rows = Enumerable.Range(0, Constants.XrefBatchWarnThreshold + 1).Select(i => new InstanceResult
        { Address = "0x1000", Name = "E", ClassName = $"C{i}", ClassAddress = $"0xC{i}", XrefInfo = cell }).ToList();

        await new InstanceFinderViewModel(new CappedDump(), new NoopLog(), new NoopPlatform()).BatchFindFuncsCommand.ExecuteAsync(rows);

        Assert.All(rows, r => Assert.Equal(cell, r.XrefInfo));
    }

    [Fact]
    public async Task ClassFilter_batch_marks_a_capped_cell_as_a_lower_bound()
    {
        var rows = new List<GameClassEntry> { ClassRow("BP_Enemy_C") };
        var vm = new GameClassFilterViewModel(new CappedDump(), new NoopLog(), new NoopPlatform());

        await vm.BatchFindFuncCommand.ExecuteAsync(rows);

        AssertCappedCell(rows[0].XrefInfo, vm.StatusText);
    }

    [Fact]
    public async Task Xref_scan_parse_carries_the_cap()
    {
        // cap_hit / cap are new wire keys; a DLL that sends them must be heard at both commands.
        var pipe = new MockPipeClient();
        pipe.SetHandler(req => new System.Text.Json.Nodes.JsonObject
        {
            ["ok"] = true,
            ["scan"] = new System.Text.Json.Nodes.JsonObject
            {
                ["functions_scanned"] = 1, ["cap_hit"] = true, ["cap"] = 200,
            },
            ["xrefs"] = new System.Text.Json.Nodes.JsonArray(),
        });
        var svc = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);
        var ct = TestContext.Current.CancellationToken;

        var byProp  = await svc.FindPropertyXrefsAsync("0x1", true, 200, ct);
        var byClass = await svc.FindFunctionsByClassAsync("0x2", true, 200, ct);

        Assert.True(byProp.Scan!.CapHit);
        Assert.Equal(200, byProp.Scan.Cap);
        Assert.True(byClass.Scan!.CapHit);
        Assert.Equal(200, byClass.Scan.Cap);
    }
}
