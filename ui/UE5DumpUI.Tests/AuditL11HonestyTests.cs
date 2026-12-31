using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Honesty: a report must describe the thing it reports on.
///
/// <para>One theme runs through all of them: <b>a report and the thing it reports on are
/// produced by different code</b>, so they can disagree. A drill-down could print the
/// container's true total over a capped grid; a Cancel button could be bound to an
/// already-cancelled token; a scan's result text could be erased by the refresh the scan
/// itself triggers; a symbol registration that never reached CE could look exactly like one
/// that did; an exporter's collector could accept a narrower set of classes than its own
/// siblings; and the invoke dialog could announce N baked params over values it failed to
/// parse.</para>
///
/// <para>Each fact below fails when its report and its subject come apart — the negative
/// control is named in the comment beside it.</para>
/// </summary>
public class AuditL11HonestyTests
{
    // ══ the DataTable drill is a container path the [CONTAINERCAP] badge covers too ══
    //
    // WalkDataTableRowsAsync fetches a FIXED page of rows (its `limit` default) and the UI
    // never pages, while dtResult.RowCount is the TRUE total the DLL reports. A crumb
    // printing it bare would announce "5000" over a grid holding 64, so a row that had
    // simply not been fetched would read as a row the table does not contain.
    //
    // Negative control: drop the BadgeSuffix calls in NavigateToDataTableContainer /
    // PopulateDataTableRowFields / DataTableFieldPreview -> all three Truncated facts fail.

    // ══ [P1-WALK-UNREADABLE] / [A4-REROOT-STALE-WARNING] -- the walk's own warning survives the re-root ══
    //
    // A re-root (the Go box, every cross-tab handoff, Find Refs' Open) walks and lets UpdateDisplay say the object was
    // freed; the Back hint it sets afterwards (or "" on a first navigation) must not replace that. The report and the
    // thing it reports on are produced by different code, which is this class's theme.

    private static LiveWalkerViewModel WalkerWith(params (string addr, InstanceWalkResult r)[] walks)
    {
        var dump = new StubDumpService();
        foreach (var (addr, r) in walks) dump.RegisterStruct(addr, r);
        return new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
    }

    private static InstanceWalkResult HealthyWalk(string addr) => new()
    {
        Address = addr, Name = "Pawn_0", ClassName = "Actor",
        Fields = new List<LiveFieldValue> { new() { Name = "Health", TypeName = "FloatProperty", Offset = 0x100, Size = 4 } },
    };

    [Fact]
    public async Task ReRoot_OntoAFreedObject_KeepsTheStaleWarning()
    {
        var vm = WalkerWith(("0x2000", new InstanceWalkResult { Address = "0x2000", IsStale = true }));

        await vm.NavigateToAddressCommand.ExecuteAsync("0x2000");

        Assert.Contains("freed/recycled", vm.StatusText);
    }

    [Fact]
    public async Task ReRoot_OntoAFreedObject_KeepsTheWarning_AndTheWayBack()
    {
        var vm = WalkerWith(("0x1000", HealthyWalk("0x1000")),
                            ("0x2000", new InstanceWalkResult { Address = "0x2000", IsStale = true }));
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");

        await vm.NavigateToAddressCommand.ExecuteAsync("0x2000");

        Assert.Contains("freed/recycled", vm.StatusText);
        Assert.Contains("Back returns to", vm.StatusText);
    }

    [Fact]
    public async Task Walk_OfAnUnreadableObject_SaysSo()
    {
        var vm = WalkerWith(("0x3000", new InstanceWalkResult { Address = "0x3000", IsUnreadable = true }));

        await vm.NavigateToAddressCommand.ExecuteAsync("0x3000");

        Assert.Contains("no longer readable", vm.StatusText);
    }

    // [WALK-NULLCLASS-SILENT] A header with a null (or unmapped) ClassPrivate comes back classless and field-less, and the
    // grid goes blank. The status must say why -- and claim neither "freed/recycled" nor
    // an implausible PropertiesSize: the Go box takes any address, which may never have been an object.
    [Fact]
    public async Task Walk_OfAnAddressWithNoUObjectHeader_SaysSo_WithoutClaimingFreed()
    {
        var vm = WalkerWith(("0x4000", new InstanceWalkResult { Address = "0x4000", IsNoHeader = true }));

        await vm.NavigateToAddressCommand.ExecuteAsync("0x4000");

        Assert.Contains("No UObject header", vm.StatusText);
        Assert.DoesNotContain("freed/recycled", vm.StatusText);
        Assert.DoesNotContain("implausible", vm.StatusText);
    }

    // [WALK-NULLCLASS-SILENT] The fill_gaps auto-retry skips all three verdicts, and one log line saying "object is stale
    // or unreadable" for each would be wrong for a no_header walk, which is neither. The log names the verdict it saw.
    [Theory]
    [InlineData("unreadable", "unreadable")]
    [InlineData("no_header", "no UObject header")]
    [InlineData("stale", "stale/recycled")]
    public async Task FillGapsRetrySkip_LogsTheVerdictItSaw(string verdict, string named)
    {
        var dump = new StubDumpService();
        dump.RegisterStruct("0x4000", new InstanceWalkResult
        {
            Address = "0x4000",
            IsUnreadable = verdict == "unreadable", IsNoHeader = verdict == "no_header", IsStale = verdict == "stale",
        });
        var log = new MockLoggingService();
        var vm = new LiveWalkerViewModel(dump, log, new MockPlatformService(Path.GetTempPath()));

        await vm.NavigateToAddressCommand.ExecuteAsync("0x4000");

        Assert.Contains(log.Messages, m => m.Contains($"Skipping fill_gaps auto-retry for 0x4000: {named}", StringComparison.Ordinal));
        Assert.DoesNotContain(log.Messages, m => m.Contains("stale or unreadable", StringComparison.Ordinal));
    }

    [Theory]
    [InlineData("", "", "")]
    [InlineData("W", "", "W")]
    [InlineData("", "H", "H")]
    [InlineData("W", "H", "W  ·  H")]
    public void ComposeReRootStatus_NeverDropsEitherHalf(string walk, string hint, string expected)
        => Assert.Equal(expected, LiveWalkerViewModel.ComposeReRootStatus(walk, hint));

    // ══ [P1-SPARSEDELEGATE-REFS] -- Find References blames the game only after a complete scan ══
    //
    // A sweep that skips a sparse delegate whose bindings the DLL could not read is not complete, so "No references
    // found — likely held by a non-reflected pointer" over it would blame the game for our gap. The same holds for a
    // scan that hit its deadline.

    private sealed class RefsStub : StubDumpService
    {
        public FindReferencesResult Result { get; set; } = new();
        public override Task<FindReferencesResult> FindReferencesToUObjectAsync(
            string addr, int maxResults = 32, CancellationToken ct = default) => Task.FromResult(Result);
    }

    private static LiveWalkerViewModel RefsWalker(FindReferencesResult result)
    {
        var vm = new LiveWalkerViewModel(new RefsStub { Result = result }, new MockLoggingService(),
                                         new MockPlatformService(Path.GetTempPath()));
        vm.CurrentAddress = "0x10000000";
        return vm;
    }

    private static ContainerScanStats RefScan(bool deadline = false, int unlocated = 0, bool skipped = false, bool full = false) => new()
    {
        CapHit = full, Cap = 32,
        ObjectsScanned = 10, ObjectsTotal = 10, DurationMs = 5, DeadlineHit = deadline, SparseUnlocated = unlocated,
        SparseSkipped = skipped,
    };

    [Fact]
    public async Task FindRefs_None_WithTheSparsePassSkipped_DoesNotBlameTheGame()
    {
        // [R7-A-01] A compact-set build: the sparse pass never ran, so "none found" is not a negative.
        var vm = RefsWalker(new FindReferencesResult { Scan = RefScan(skipped: true) });

        await vm.FindReferencesCommand.ExecuteAsync(null);

        Assert.DoesNotContain("non-reflected", vm.StatusText);
        Assert.Contains("sparse-delegate bindings were not read", vm.StatusText);
    }

    [Fact]
    public async Task FindRefs_Found_WithTheSparsePassSkipped_SaysSomeMayBeMissing()
    {
        var vm = RefsWalker(new FindReferencesResult
        {
            References = new List<ReferenceMatch> { new() { OwnerAddress = "0x2000", OwnerName = "Owner", FieldName = "Target" } },
            Scan = RefScan(skipped: true),
        });

        await vm.FindReferencesCommand.ExecuteAsync(null);

        Assert.Contains("sparse-delegate bindings not read", vm.StatusText);
    }

    [Theory]
    [InlineData(false, 0, true)]
    [InlineData(true, 0, false)]
    [InlineData(false, 2, false)]
    [InlineData(true, 2, false)]
    public void NoReferencesStatus_BlamesTheGameOnlyAfterACompleteScan(bool deadline, int unlocated, bool blames)
        => Assert.Equal(blames, LiveWalkerViewModel.NoReferencesStatus(RefScan(deadline, unlocated))
                                    .Contains("non-reflected", StringComparison.Ordinal));

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task FindRefs_SaysAListThatIsFull_AndOnlyThat(bool full)
    {
        // [FERN-REVIEW-REST-2026-12-23] A full list is a prefix. Its cause is the cap: never "retry to continue".
        var vm = RefsWalker(new FindReferencesResult
        {
            References = new List<ReferenceMatch> { new() { OwnerAddress = "0x2000", OwnerName = "Owner", FieldName = "Target" } },
            Scan = RefScan(full: full),
        });

        await vm.FindReferencesCommand.ExecuteAsync(null);

        Assert.Equal(full, vm.StatusText.Contains("full at its limit of 32", StringComparison.Ordinal));
        Assert.Equal(full, vm.ReferencesHeader.Contains("full at its limit of 32", StringComparison.Ordinal));
        Assert.DoesNotContain("DEADLINE", vm.StatusText);
        Assert.Equal(!full, RefScan(full: full).IsComplete);
    }

    [Fact]
    public async Task FindRefs_None_WithUnreadableSparseDelegates_DoesNotBlameTheGame()
    {
        var vm = RefsWalker(new FindReferencesResult { Scan = RefScan(unlocated: 2) });

        await vm.FindReferencesCommand.ExecuteAsync(null);

        Assert.DoesNotContain("non-reflected", vm.StatusText);
        Assert.Contains("2 sparse delegate(s)", vm.StatusText);
    }

    [Fact]
    public async Task FindRefs_Found_WithUnreadableSparseDelegates_SaysSomeMayBeMissing()
    {
        var vm = RefsWalker(new FindReferencesResult
        {
            References = new List<ReferenceMatch> { new() { OwnerAddress = "0x2000", OwnerName = "Owner", FieldName = "Target" } },
            Scan = RefScan(unlocated: 1),
        });

        await vm.FindReferencesCommand.ExecuteAsync(null);

        Assert.Contains("1 sparse delegate(s) unreadable", vm.StatusText);
    }

    // ══ [A4-LW-DISCONNECT-PARENT] / [A1-DETECT-REPUBLISH] -- ClearOnDisconnect keeps its promise ══
    //
    // Both methods promise "a reconnect never shows the previous game's ...". Live Walker's must clear the Parent
    // button, the References header and the full function list; Detect Player Stats' must not be undone by a run
    // already in flight.

    private sealed class FuncsStub : StubDumpService
    {
        public override Task<List<FunctionInfoModel>> WalkFunctionsAsync(string addr, CancellationToken ct = default)
            => Task.FromResult(new List<FunctionInfoModel> { new() { Name = "ReceiveBeginPlay" } });
    }

    [Fact]
    public async Task LiveWalker_ClearOnDisconnect_LeavesNoParent_NoReferencesHeader_AndNoFunctions()
    {
        var dump = new FuncsStub();
        dump.RegisterStruct("0x1000", new InstanceWalkResult
        {
            Address = "0x1000", Name = "Pawn_0", ClassName = "Pawn", ClassAddr = "0x5000",
            OuterAddr = "0x2000", OuterName = "PersistentLevel", OuterClassName = "Level",
            Fields = new List<LiveFieldValue> { new() { Name = "Health", TypeName = "FloatProperty", Offset = 0x100, Size = 4 } },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");
        Assert.True(vm.HasParent);          // the fixture: a live Parent button...
        Assert.NotEmpty(vm.Functions);      // ...and a loaded function list
        vm.HasReferences = true;
        vm.ReferencesHeader = "References to Pawn_0 (1)";

        vm.ClearOnDisconnect();
        vm.FunctionFilter = "R";            // the next filter edit rebuilds the visible list from the FULL one

        Assert.False(vm.HasParent);
        Assert.Equal("", vm.CurrentOuterAddr);
        Assert.False(vm.HasReferences);
        Assert.Equal("", vm.ReferencesHeader);
        Assert.False(vm.HasFunctions);
        Assert.Empty(vm.Functions);
    }

    [Fact]
    public void LiveWalker_ClearOnDisconnect_LeavesNoStatusLine_AndNoErrorLine()
    {
        // [LW-DISCONNECT-STALE-STATUS] A Find Refs line ("Found 4 reference(s) [scanned ...]") must not outlive the kill
        // of its game and the connect of the next one, quoting a scan of a process that no longer exists above an empty
        // landing view. The panel shows each of these on its own line whenever it is non-empty.
        var vm = new LiveWalkerViewModel(new StubDumpService(), new MockLoggingService(),
                                         new MockPlatformService(Path.GetTempPath()));
        vm.StatusText = "Found 4 reference(s)  [scanned 24516/24516 in 202ms]";
        vm.ErrorMessage = "Refresh timed out after 10s";
        vm.LocateFailureMessage = "Locate in GWorld failed: gone";

        vm.ClearOnDisconnect();

        Assert.Equal("", vm.StatusText);
        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage), $"ErrorMessage survived: '{vm.ErrorMessage}'");
        Assert.Equal("", vm.LocateFailureMessage);
    }

    [Fact]
    public void ClassStruct_ClearOnDisconnect_LeavesNoErrorLine()
    {
        // [CLASSSTRUCT-DISCONNECT-ERROR] The sibling of [LW-DISCONNECT-STALE-STATUS]: ClassStruct's ClearOnDisconnect
        // empties the class view but never its error, and the panel shows that line whenever it is non-empty -- a
        // failed walk of a process that no longer exists, above the next game's empty panel.
        var vm = new ClassStructViewModel(new StubDumpService(), new MockLoggingService(),
                                          new MockPlatformService(Path.GetTempPath()));
        vm.ErrorMessage = "WalkClass timed out after 10s";

        vm.ClearOnDisconnect();

        Assert.False(vm.HasClass);   // the view itself was already cleared
        Assert.True(string.IsNullOrEmpty(vm.ErrorMessage), $"ErrorMessage survived: '{vm.ErrorMessage}'");
    }

    private sealed class GatedBatchStub : StubDumpService
    {
        public TaskCompletionSource<PropertySearchBatchResult> Gate { get; } =
            new(TaskCreationOptions.RunContinuationsAsynchronously);
        public override Task<PropertySearchBatchResult> SearchPropertiesBatchAsync(string[] queries,
            string[]? types = null, bool gameOnly = true, int limitPerQuery = 200, CancellationToken ct = default)
            => Gate.Task;
    }

    [Fact]
    public async Task DetectStats_ARunInFlightAtDisconnect_TouchesNeitherTheRowsNorTheStatus()
    {
        var dump = new GatedBatchStub();
        var vm = new DetectStatsViewModel(dump, new MockLoggingService());
        var run = vm.DetectCommand.ExecuteAsync(null);

        vm.ClearOnDisconnect();
        var reset = vm.StatusText;
        dump.Gate.SetResult(new PropertySearchBatchResult());   // the suspended run resumes, into a new session
        await run;

        Assert.Equal(reset, vm.StatusText);
        Assert.Empty(vm.Results);
        Assert.False(vm.IsBusy);
    }

    [Fact]
    public async Task DetectStats_AFailureAfterDisconnect_DoesNotPrintOverTheReset()
    {
        var dump = new GatedBatchStub();
        var vm = new DetectStatsViewModel(dump, new MockLoggingService());
        var run = vm.DetectCommand.ExecuteAsync(null);

        vm.ClearOnDisconnect();
        var reset = vm.StatusText;
        dump.Gate.SetException(new IOException("pipe broken"));
        await run;

        Assert.Equal(reset, vm.StatusText);
    }

    // ══ [W5-INSTEXPORT-TRUNC] -- Instance Finder's CE XML export says when it was truncated ══
    //
    // GenerateInstanceXml stops at its crash guard and says so through LastExportTruncated. Live Walker's two exports
    // read it, and Instance Finder's must too: a truncated table must not be copied without a word.
    // [CEXML-CAP-60K] The guard is 256 Mi characters of XML, so these run under a lowered one: the fixtures below
    // overshoot it many times over, the real one they would have to build a gigabyte to reach.
    private const int TruncationBudget = 500_000;

    private static (InstanceFinderViewModel vm, MockPlatformService platform) FinderWith(int fieldCount)
    {
        var fields = new List<LiveFieldValue>();
        for (int i = 0; i < fieldCount; i++)
            fields.Add(new LiveFieldValue { Name = $"F{i}", TypeName = "IntProperty", Offset = 0x28 + i * 4, Size = 4 });
        return FinderWithFields(fields);
    }

    private static (InstanceFinderViewModel vm, MockPlatformService platform) FinderWithFields(
        List<LiveFieldValue> fields, Action<StubDumpService>? setup = null)
    {
        var dump = new StubDumpService();
        setup?.Invoke(dump);
        dump.RegisterStruct("0x10000000", new InstanceWalkResult
        {
            Address = "0x10000000", Name = "Big_0", ClassName = "Big", Fields = fields,
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new InstanceFinderViewModel(dump, new MockLoggingService(), platform);
        vm.SelectedInstance = new InstanceResult { Address = "0x10000000", Name = "Big_0", ClassName = "Big" };
        return (vm, platform);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_TruncatedByScalars_SaysSo_AndNamesNoToolbarLever()
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        var (vm, platform) = FinderWith(61_000);   // far past the lowered guard: one entry per int field
        Assert.Equal(61_000, vm.Fields.Count);    // the walk landed

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);                     // it WAS copied...
        Assert.Contains("TRUNCATED", vm.StatusText);                // ...and the status says it is incomplete
        // [INSTEXPORT-TRUNC-ADVICE] [R7-S6] No toolbar setting changes THIS export's entry count: there is no container
        // for the Array Limit to clip, Collapse Pointer Nodes only folds groups and the DropDown Limit only decides
        // whether a dropdown is attached; naming any of them here would be wrong advice. What does work is exporting
        // the part that is needed.
        Assert.DoesNotContain("Array Limit", vm.StatusText);
        Assert.DoesNotContain("Collapse Pointer Nodes", vm.StatusText);
        Assert.DoesNotContain("DropDown Limit", vm.StatusText);
        Assert.DoesNotContain("Drill Depth", vm.StatusText);        // not Live Walker's
        Assert.Contains("Copy CE Field", vm.StatusText);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_TruncatedByAClippedContainer_NamesTheArrayLimit_AndWhatItCosts()
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        // [INSTEXPORT-TRUNC-ADVICE] A container the walk clipped (61,000 of 70,000 elements back): lowering the Array
        // Limit really shrinks the export, and the notice says what that trades away.
        var elems = new List<ArrayElementValue>();
        for (int i = 0; i < 61_000; i++) elems.Add(new ArrayElementValue { Index = i, Value = "0" });
        var (vm, platform) = FinderWithFields(new List<LiveFieldValue>
        {
            new() { Name = "Big", TypeName = "ArrayProperty", Offset = 0x28, Size = 0x10,
                    ArrayCount = 70_000, ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayElements = elems },
            // The guard is checked between fields too, so a field after the one that crosses it is dropped.
            new() { Name = "Tail", TypeName = "IntProperty", Offset = 0x38, Size = 4 },
        });

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("TRUNCATED", vm.StatusText);
        Assert.Contains("Array Limit", vm.StatusText);
        Assert.Contains("Big", vm.StatusText);                       // which container pays for it
        Assert.DoesNotContain("Collapse Pointer Nodes", vm.StatusText);
        Assert.DoesNotContain("DropDown Limit", vm.StatusText);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_TruncatedByCompleteContainersUnderTheLimit_StillNamesTheArrayLimit()
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        // [R7-X8] Every container can come back whole and under the limit (DumperTest's NestedBag, 16,000 pairs at
        // Array Limit 16384), so none is "bound" -- yet the same copy at 8192 is complete, so the notice must not say no
        // toolbar setting shrinks the export. Lowering the limit shrinks every container LONGER than the new limit, not
        // only one sitting at the current one. Four whole 16,000-element arrays: 64,000 entries.
        var fields = new List<LiveFieldValue>();
        foreach (var name in new[] { "PairsA", "PairsB", "PairsC", "PairsD" })
        {
            var elems = new List<ArrayElementValue>();
            for (int i = 0; i < 16_000; i++) elems.Add(new ArrayElementValue { Index = i, Value = "0" });
            fields.Add(new LiveFieldValue { Name = name, TypeName = "ArrayProperty", Offset = 0x28 + fields.Count * 0x10,
                                           Size = 0x10, ArrayCount = 16_000, ArrayInnerType = "IntProperty",
                                           ArrayElemSize = 4, ArrayElements = elems });
        }
        var (vm, platform) = FinderWithFields(fields);
        vm.ArrayLimit = 16_384;   // above every container: none is clipped, none sits at the limit

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("TRUNCATED", vm.StatusText);
        Assert.Contains("lower the Array Limit", vm.StatusText);
        Assert.Contains("PairsA", vm.StatusText);
        Assert.DoesNotContain("no toolbar setting", vm.StatusText);
    }

    // [R7-X8] A truncation driven by scalars, with only a small container beside them. Lowering the
    // limit shrinks that container a little and the export stays truncated, so the advice that does work -- export the
    // part you need -- must still be there.
    private static List<LiveFieldValue> ScalarsPlus(LiveFieldValue extra)
    {
        var fields = new List<LiveFieldValue>();
        for (int i = 0; i < 61_000; i++)
            fields.Add(new LiveFieldValue { Name = $"F{i}", TypeName = "IntProperty", Offset = 0x28 + i * 4, Size = 4 });
        fields.Insert(0, extra);   // first, so it is emitted before the guard trips
        return fields;
    }

    private static List<ArrayElementValue> Elems(int n)
    {
        var elems = new List<ArrayElementValue>();
        for (int i = 0; i < n; i++) elems.Add(new ArrayElementValue { Index = i, Value = "0" });
        return elems;
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_TruncatedByScalarsBesideASmallContainer_StillOffersCopyCeField()
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        var (vm, platform) = FinderWithFields(ScalarsPlus(new LiveFieldValue
        {
            Name = "Tiny", TypeName = "ArrayProperty", Offset = 0x10, Size = 0x10, ArrayCount = 3,
            ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayElements = Elems(3),
        }));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("TRUNCATED", vm.StatusText);
        Assert.Contains("Copy CE Field", vm.StatusText);
    }

    [Theory]
    [InlineData("MulticastSparseDelegateProperty", "")]   // EmitFields never sends it to the array emitter: one entry
    [InlineData("ArrayProperty", "FieldPathProperty")]    // no CE type for the element: one placeholder entry
    public async Task InstanceFinder_CeXmlExport_AContainerEmittedAsOneEntry_IsNoLever(string type, string inner)
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        // [R7-X8] The DLL fills these elements up to the Array Limit, but the export writes
        // the field as a single entry at any limit, so lowering the limit shrinks nothing.
        var (vm, platform) = FinderWithFields(ScalarsPlus(new LiveFieldValue
        {
            Name = "OneEntry", TypeName = type, Offset = 0x10, Size = 0x10, ArrayCount = 5_000,
            ArrayInnerType = inner, ArrayElemSize = 0x20, ArrayElements = Elems(5_000),
        }));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("TRUNCATED", vm.StatusText);
        Assert.DoesNotContain("OneEntry", vm.StatusText);
        Assert.Contains("no toolbar setting", vm.StatusText);
    }

    // [R7-S11] A container inside a STRUCT field is resolved at the Array Limit too, and emitted through the resolved
    // struct -- so the status must look past the top-level fields, where the struct has no elements of its own.
    private static List<LiveFieldValue> TuneStruct() => new()
    {
        new() { Name = "Tune", TypeName = "StructProperty", Offset = 0x28, Size = 0x10,
                StructTypeName = "FTuneData", StructDataAddr = "0x5000", StructClassAddr = "0x6000" },
        new() { Name = "Tail", TypeName = "IntProperty", Offset = 0x40, Size = 4 },
    };

    private static Action<StubDumpService> NestedArray(int total, int loaded) => dump =>
    {
        var elems = new List<ArrayElementValue>();
        for (int i = 0; i < loaded; i++) elems.Add(new ArrayElementValue { Index = i, Value = "0" });
        dump.RegisterStruct("0x5000", new InstanceWalkResult
        {
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Tunes", TypeName = "ArrayProperty", Offset = 0, Size = 0x10, ArrayCount = total,
                        ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayElements = elems },
            },
        });
    };

    [Fact]
    public async Task InstanceFinder_CeXmlExport_TruncatedByAContainerInAStruct_NamesTheArrayLimit()
    {
        using var guard = CeXmlExportService.OverrideEmitCharBudgetForTest(TruncationBudget);
        var (vm, platform) = FinderWithFields(TuneStruct(), NestedArray(total: 70_000, loaded: 61_000));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("TRUNCATED", vm.StatusText);
        Assert.Contains("Array Limit", vm.StatusText);
        Assert.Contains("Tunes", vm.StatusText);
        Assert.DoesNotContain("no toolbar setting", vm.StatusText);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_CompleteButAStructsContainerClipped_DisclosesIt()
    {
        var (vm, platform) = FinderWithFields(TuneStruct(), NestedArray(total: 16_390, loaded: 64));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.DoesNotContain("TRUNCATED", vm.StatusText);
        Assert.Contains("Tunes", vm.StatusText);
        Assert.Contains("64 of 16,390", vm.StatusText);
    }

    // [R7-S13] The struct resolve is awaited, and nothing stops the user picking another instance meanwhile. The export
    // snapshots the instance as well as the fields, or A's layout would go out under B's root address and name.
    private sealed class GatedStructStub : StubDumpService
    {
        public readonly TaskCompletionSource Gate = new(TaskCreationOptions.RunContinuationsAsynchronously);
        /// <summary>The address whose walk parks on <see cref="Gate"/>: the struct resolve by default.</summary>
        public string GatedAddr = "0x5000";
        /// <summary>A second, independent parking spot: a walk that must still be running when the first is released.</summary>
        public readonly TaskCompletionSource Gate2 = new(TaskCreationOptions.RunContinuationsAsynchronously);
        public string GatedAddr2 = "";
        public override async Task<InstanceWalkResult> WalkInstanceAsync(string addr, string? classAddr = null,
            int arrayLimit = 64, int previewLimit = 2, bool fillGaps = false, bool lean = false,
            CancellationToken ct = default)
        {
            if (addr == GatedAddr) await Gate.Task;
            if (addr == GatedAddr2) await Gate2.Task;
            return await base.WalkInstanceAsync(addr, classAddr, arrayLimit, previewLimit, fillGaps, lean, ct);
        }
    }

    private static (GatedStructStub dump, InstanceFinderViewModel vm, MockPlatformService platform) AlphaBetaFinder()
    {
        var dump = new GatedStructStub { GatedAddr = "" };
        dump.RegisterStruct("0x10000000", new InstanceWalkResult
        {
            Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha",
            Fields = new List<LiveFieldValue> { new() { Name = "Mine", TypeName = "IntProperty", Offset = 0x28, Size = 4 } },
        });
        dump.RegisterStruct("0x20000000", new InstanceWalkResult
        {
            Address = "0x20000000", Name = "Beta_0", ClassName = "Beta",
            Fields = new List<LiveFieldValue> { new() { Name = "Other", TypeName = "IntProperty", Offset = 0x30, Size = 4 } },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new InstanceFinderViewModel(dump, new MockLoggingService(), platform);
        vm.SelectedInstance = new InstanceResult { Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha" };
        return (dump, vm, platform);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_WhileANewSelectionsWalkIsInFlight_IsRefused()
    {
        // [R7-S14] The other ordering of [R7-S13]: B is picked FIRST and its walk is still running, so Fields still holds
        // A's rows and the button is still live. The export must not send A's layout out under B.
        var (dump, vm, platform) = AlphaBetaFinder();
        dump.GatedAddr = "0x20000000";
        vm.SelectedInstance = new InstanceResult { Address = "0x20000000", Name = "Beta_0", ClassName = "Beta" };
        Assert.True(vm.IsLoadingFields);                               // B's walk is parked

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.Null(platform.LastClipboard);
        Assert.Contains("loaded", vm.StatusText);
        Assert.True(vm.IsLoadingFields);                               // B's walk still owns the loading flag
        dump.Gate.SetResult();
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_AWalkStartedDuringTheExport_KeepsItsLoadingFlag()
    {
        // [R7-S14] The export's finally must not clear IsLoadingFields unconditionally: a walk started DURING the export
        // (the user picked B while the structs resolved) would lose its progress bar while it was still running.
        var (dump, vm, platform) = AlphaBetaFinder();
        vm.SelectedInstance = null;                                     // re-load A with a struct field
        var alpha = new InstanceResult { Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha" };
        dump.RegisterStruct("0x10000000", new InstanceWalkResult
        {
            Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha", Fields = TuneStruct(),
        });
        vm.SelectedInstance = alpha;                                    // A with a struct: the resolve will park
        dump.GatedAddr = "0x5000";
        dump.GatedAddr2 = "0x20000000";

        var export = vm.ExportCeXmlCommand.ExecuteAsync(null);         // parked in the struct resolve
        vm.SelectedInstance = new InstanceResult { Address = "0x20000000", Name = "Beta_0", ClassName = "Beta" };
        dump.Gate.SetResult();                                          // the export finishes...
        await export;

        Assert.NotNull(platform.LastClipboard);
        Assert.True(vm.IsLoadingFields);                                // ...while B's walk is still running
        dump.Gate2.SetResult();
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_WhileTheArrayLimitsReWalkIsInFlight_IsRefused()
    {
        // [R7-S14] ...and for a new Array Limit: Fields is still the old limit's walk, so struct fields would be resolved
        // at one limit and the top level exported at another, and the status would judge "bound" against the wrong one.
        var (dump, vm, platform) = AlphaBetaFinder();
        dump.GatedAddr = "0x10000000";
        vm.ArrayLimit = 64;                                            // re-walks A; parked

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.Null(platform.LastClipboard);
        Assert.Contains("loaded", vm.StatusText);
        dump.Gate.SetResult();
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_ASelectionChangeDuringTheResolve_ExportsTheInstanceClicked()
    {
        var dump = new GatedStructStub();
        dump.RegisterStruct("0x10000000", new InstanceWalkResult
        {
            Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha", Fields = TuneStruct(),
        });
        dump.RegisterStruct("0x20000000", new InstanceWalkResult
        {
            Address = "0x20000000", Name = "Beta_0", ClassName = "Beta",
            Fields = new List<LiveFieldValue> { new() { Name = "Other", TypeName = "IntProperty", Offset = 0x30, Size = 4 } },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new InstanceFinderViewModel(dump, new MockLoggingService(), platform);
        vm.SelectedInstance = new InstanceResult { Address = "0x10000000", Name = "Alpha_0", ClassName = "Alpha" };
        Assert.Equal(2, vm.Fields.Count);

        var export = vm.ExportCeXmlCommand.ExecuteAsync(null);          // parked in the struct resolve
        vm.SelectedInstance = new InstanceResult { Address = "0x20000000", Name = "Beta_0", ClassName = "Beta" };
        dump.Gate.SetResult();
        await export;

        Assert.NotNull(platform.LastClipboard);
        Assert.Contains("Alpha_0", platform.LastClipboard);             // the instance whose layout this is
        Assert.DoesNotContain("Beta_0", platform.LastClipboard);
        Assert.DoesNotContain("20000000", platform.LastClipboard);      // ...on its own root, not B's
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_CompleteButClipped_DisclosesTheClipping()
    {
        // [INSTEXPORT-TRUNC-ADVICE] Under the cap, but a container came back clipped (64 of 16,390): the copy is not the
        // whole container, and the status must say so. Disclosed the way Live Walker does, naming no lever -- the
        // array half is also bound by the DLL's per-fetch cap, which no slider raises.
        var elems = new List<ArrayElementValue>();
        for (int i = 0; i < 64; i++) elems.Add(new ArrayElementValue { Index = i, Value = "0" });
        var (vm, platform) = FinderWithFields(new List<LiveFieldValue>
        {
            new() { Name = "Churn", TypeName = "ArrayProperty", Offset = 0x28, Size = 0x10,
                    ArrayCount = 16_390, ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayElements = elems },
        });

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.DoesNotContain("TRUNCATED", vm.StatusText);
        Assert.Contains("Churn", vm.StatusText);
        Assert.Contains("64 of 16,390", vm.StatusText);
    }

    [Fact]
    public async Task InstanceFinder_CeXmlExport_Complete_AddsNoWarning()
    {
        var (vm, platform) = FinderWith(3);

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.NotNull(platform.LastClipboard);
        Assert.Equal("", vm.StatusText);
    }

    private static LiveWalkerViewModel MakeWalker()
    {
        var vm = new LiveWalkerViewModel(new StubDumpService(), new MockLoggingService(),
                                         new MockPlatformService(Path.GetTempPath()));
        vm.CurrentAddress = "0x10000000";
        return vm;
    }

    private static DataTableWalkResult DataTable(int total, int fetched) => new()
    {
        RowCount = total,
        RowMapOffset = 0x40,
        RowStructAddr = "0x20000000",
        RowStructName = "ItemRow",
        FNameSize = 8,
        Stride = 24,
        Rows = Enumerable.Range(0, fetched)
            .Select(i => new DataTableRowInfo
            {
                SparseIndex = i,
                RowName = $"Row_{i}",
                DataAddr = $"0x{0x30000000 + i * 0x100:X}",
                Fields = new List<LiveFieldValue>(),
            })
            .ToList(),
    };

    private static LiveFieldValue RowMapField(DataTableWalkResult dt) => new()
    {
        Name = "RowMap",
        TypeName = "DataTableRows",
        Offset = dt.RowMapOffset,
        DataTableRowCount = dt.RowCount,
        DataTableStructName = dt.RowStructName,
        DataTableRowStructAddr = dt.RowStructAddr,
        DataTableRowData = dt.Rows,
    };

    [Fact]
    public void V8_DataTableDrill_Truncated_BadgesCrumbHeaderAndStatus()
    {
        var vm = MakeWalker();
        var dt = DataTable(total: 5000, fetched: 64);

        vm.NavigateToDataTableContainer(RowMapField(dt), dt);

        Assert.Contains("showing 64 of 5,000", vm.Breadcrumbs[^1].Label);
        Assert.Contains("showing 64 of 5,000", vm.CurrentObjectName);
        // FixedCap wording, not the Array Limit one: that slider does NOT govern this
        // view, so naming it would be a false statement.
        Assert.Contains("64", vm.StatusText);
        Assert.Contains("5,000", vm.StatusText);
        Assert.DoesNotContain("Array Limit", vm.StatusText);
    }

    [Fact]
    public void V8_DataTableDrill_Complete_SaysNothing()
    {
        var vm = MakeWalker();
        var dt = DataTable(total: 12, fetched: 12);

        vm.NavigateToDataTableContainer(RowMapField(dt), dt);

        Assert.DoesNotContain("showing", vm.Breadcrumbs[^1].Label);
        Assert.DoesNotContain("showing", vm.CurrentObjectName);
        Assert.Equal("", vm.StatusText);
    }

    private sealed class DataTableRewalkStub : StubDumpService
    {
        public int Total { get; set; }
        public override Task<DataTableWalkResult> WalkDataTableRowsAsync(string addr, int offset = 0, int limit = 64,
            CancellationToken ct = default)
            => Task.FromResult(DataTable(Total, fetched: 64));
    }

    [Fact]
    public async Task V8_DataTableRefresh_KeepsItsStatusLine_AndTheCrumbTakesTheNewTotal()
    {
        // [WALK-REFRESH-SCALAR-SHRINK] Refresh re-fetches the rows and re-renders the header; it must also keep the status
        // line and move the crumb (its label, and the ContainerField the exporters read) off the drill's reading.
        var dump = new DataTableRewalkStub { Total = 5000 };
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        vm.CurrentAddress = "0x10000000";
        var dt = DataTable(total: 5000, fetched: 64);
        vm.NavigateToDataTableContainer(RowMapField(dt), dt);
        dump.Total = 5100;

        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Contains("showing 64 of 5,100", vm.CurrentObjectName);
        Assert.Contains("showing 64 of 5,100", vm.Breadcrumbs[^1].Label);
        Assert.Contains("5,100", vm.StatusText);
        Assert.DoesNotContain("Array Limit", vm.StatusText);
        Assert.Equal(5100, vm.Breadcrumbs[^1].ContainerField!.DataTableRowCount);
    }

    [Fact]
    public async Task DataTableRefresh_TheCrumbsRowMapField_KeepsTheShapeADrillGivesIt()
    {
        // [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The RowMap row a drill hands the crumb carries the RowMap's address (the
        // table + RowMapOffset); the field Refresh rebuilds for the same crumb must carry it too, or one crumb's field
        // changes shape on a Refresh.
        var dump = new DataTableRewalkStub { Total = 5000 };
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        vm.CurrentAddress = "0x10000000";
        var dt = DataTable(total: 5000, fetched: 64);
        vm.NavigateToDataTableContainer(LiveWalkerViewModel.SyntheticRowMapField(dt, "0x10000000"), dt);
        Assert.Equal("0x10000040", vm.Breadcrumbs[^1].ContainerField!.FieldAddress);   // the drill's shape

        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Equal("0x10000040", vm.Breadcrumbs[^1].ContainerField!.FieldAddress);
    }

    [Fact]
    public void V8_DataTableDrill_RowsStillRender()
    {
        // Guard against a badge bought by suppressing the view: the rows must still be there.
        var vm = MakeWalker();
        var dt = DataTable(total: 5000, fetched: 64);

        vm.NavigateToDataTableContainer(RowMapField(dt), dt);

        Assert.Equal(64, vm.Fields.Count);
    }

    [Fact]
    public void V8_SyntheticRowMapField_CarriesBadgeBeforeTheClick()
    {
        // The preview row is what the user clicks to drill in, so the cap belongs here too.
        Assert.Contains("showing 64 of 5,000",
            LiveWalkerViewModel.DataTableFieldPreview(DataTable(total: 5000, fetched: 64)));
        Assert.DoesNotContain("showing",
            LiveWalkerViewModel.DataTableFieldPreview(DataTable(total: 12, fetched: 12)));
    }

    // [LEAD-DT-EXPORT-64ROWS] Copy CE XML / CSX of a table export the rows the RowMap field carries, the same fixed
    // page, so the export's limit warning covers tables as well as Array / Map / Set: a 5,000-row table that exports 64
    // rows must say so. The page is not the Array Limit, so the warning does not name the slider for it.

    [Fact]
    public void LeadDtExport64_TheExportWarning_NamesATableCutToItsPage()
    {
        var rowMap = LiveWalkerViewModel.SyntheticRowMapField(DataTable(total: 5000, fetched: 64), "0x1000");

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(new[] { rowMap }, arrayLimit: 128);

        Assert.NotNull(warn);
        Assert.Contains("RowMap (DataTable: 5,000 rows, 64 exported)", warn);
        Assert.DoesNotContain("128", warn);   // a table's page is not the Array Limit
    }

    [Fact]
    public void AColumnOfATableCutToItsFirstValues_IsSaidOnce()
    {
        DataTableRowInfo Entry(string name) => new()
        {
            RowName = name,
            Fields = new()
            {
                new() { Name = "Costs[0]", TypeName = "IntProperty", Size = 4, IsFixedElement = true, FixedArrayCut = ("Costs", 64, 100) },
                new() { Name = "Costs[1]", TypeName = "IntProperty", Offset = 4, Size = 4, IsFixedElement = true },
            },
        };
        var rowMap = LiveWalkerViewModel.SyntheticRowMapField(
            new DataTableWalkResult { RowStructName = "FRow", RowCount = 2, Rows = new() { Entry("A"), Entry("B") } }, "0x1000");

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(new[] { rowMap }, arrayLimit: 128);

        Assert.NotNull(warn);
        Assert.Equal(2, warn!.Split("RowMap.Costs (Fixed array: 100 total, 64 loaded)").Length);
    }

    [Fact]
    public void LeadDtExport64_TheAobFallbackNote_DoesNotReplaceTheLimitWarning()
    {
        // With Use AOB Symbol on and the export re-anchored below GWorld, Copy CE XML and Copy CE Field say "AOB skipped
        // (no GWorld path)"; that note must not replace the limit warning, or a table cut to its page, or a container
        // cut at the Array Limit, says nothing. The two are about different things; both are said.
        var line = LiveWalkerViewModel.ExportStatusExtra("AOB skipped (no GWorld path)", "⚠ RowMap cut");
        Assert.Contains("AOB skipped", line);
        Assert.Contains("RowMap cut", line);
        Assert.Equal(" ⚠ RowMap cut", LiveWalkerViewModel.ExportStatusExtra(null, "⚠ RowMap cut"));
        Assert.Equal("", LiveWalkerViewModel.ExportStatusExtra(null, null));
    }

    [Fact]
    public void LeadDtExport64_AWholeTable_AddsNoWarning()
    {
        var rowMap = LiveWalkerViewModel.SyntheticRowMapField(DataTable(total: 12, fetched: 12), "0x1000");

        Assert.Null(LiveWalkerViewModel.BuildContainerLimitWarning(new[] { rowMap }, arrayLimit: 128));
    }

    [Fact]
    public void LeadDtExport64_ATableBesideAClippedArray_NamesBoth()
    {
        var rowMap = LiveWalkerViewModel.SyntheticRowMapField(DataTable(total: 5000, fetched: 64), "0x1000");
        var arr = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "IntProperty", ArrayCount = 300,
            ArrayElements = Enumerable.Range(0, 128).Select(i => new ArrayElementValue { Index = i }).ToList(),
        };

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(new[] { arr, rowMap }, arrayLimit: 128);

        Assert.Contains("Container element limit (128): Items (Array: 300 total, 128 loaded)", warn);
        Assert.Contains("RowMap (DataTable: 5,000 rows, 64 exported)", warn);
    }

    [Fact]
    public void LeadDtExport64_ElementsTheUserChose_AreNotACut()
    {
        // Copy CE Field on a container view exports the rows or elements selected: fewer than the total by choice.
        var rowMap = LiveWalkerViewModel.SyntheticRowMapField(DataTable(total: 5000, fetched: 64), "0x1000");
        var chosenRows = LiveWalkerViewModel.FilterContainerToElement(rowMap,
            new[] { new LiveFieldValue { Name = "[3] Row_3" } });
        var arr = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "IntProperty", ArrayCount = 300,
            ArrayElements = Enumerable.Range(0, 128).Select(i => new ArrayElementValue { Index = i }).ToList(),
        };
        var chosenElems = LiveWalkerViewModel.FilterContainerToElement(arr,
            new[] { new LiveFieldValue { Name = "[7]" } });

        Assert.Null(LiveWalkerViewModel.BuildContainerLimitWarning(new[] { chosenRows }, 128, elementsChosen: true));
        Assert.Null(LiveWalkerViewModel.BuildContainerLimitWarning(new[] { chosenElems }, 128, elementsChosen: true));
        // Control: the same subsets, read as whole containers, would be reported.
        Assert.NotNull(LiveWalkerViewModel.BuildContainerLimitWarning(new[] { chosenRows }, 128));
    }

    // [CEXPORT-NESTED-TRUNC-NOTE] The warning looks past the fields the export started from: a container cut at the
    // Array Limit inside a struct or pointer target the export walked is reported too.

    private static LiveFieldValue ClippedArray(string name) => new()
    {
        Name = name, TypeName = "ArrayProperty", ArrayInnerType = "IntProperty", ArrayCount = 300,
        ArrayElements = Enumerable.Range(0, 128).Select(i => new ArrayElementValue { Index = i }).ToList(),
    };

    [Fact]
    public void NestedTrunc_AContainerCutInsideAWalkedStruct_IsReported()
    {
        var top = new[] { new LiveFieldValue { Name = "HP", TypeName = "FloatProperty" } };

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(top, 128, nested: new[] { ClippedArray("Slots") });

        Assert.NotNull(warn);
        Assert.Contains("Slots (Array: 300 total, 128 loaded, nested)", warn);
    }

    [Fact]
    public void NestedTrunc_ChosenElements_StillReportACutInsideThem()
    {
        // The selection decides how many elements are exported, not how much of each one's own containers is.
        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(new[] { ClippedArray("Items") }, 128,
            elementsChosen: true, nested: new[] { ClippedArray("Slots") });

        Assert.NotNull(warn);
        Assert.DoesNotContain("Items", warn);
        Assert.Contains("Slots (Array: 300 total, 128 loaded, nested)", warn);
    }

    [Fact]
    public void NestedTrunc_TheSameCutInManyWalkedObjects_IsSaidOnce()
    {
        // The resolver walks each element of a struct array apart, so 128 FSlot elements each holding a cut Items array
        // must not put "Items (...)" into the status line 128 times.
        var nested = Enumerable.Range(0, 128).Select(_ => ClippedArray("Items")).ToArray();

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(Array.Empty<LiveFieldValue>(), 128, nested: nested);

        Assert.NotNull(warn);
        Assert.Contains("Items (Array: 300 total, 128 loaded, nested, in 128 objects)", warn);
        Assert.Single(System.Text.RegularExpressions.Regex.Matches(warn!, "Items \\("));
    }

    [Fact]
    public void NestedTrunc_ManyDifferentCuts_AreCappedAndCounted()
    {
        var nested = Enumerable.Range(0, 8).Select(i => ClippedArray($"A{i}")).ToArray();

        var warn = LiveWalkerViewModel.BuildContainerLimitWarning(Array.Empty<LiveFieldValue>(), 128, nested: nested);

        Assert.NotNull(warn);
        Assert.Contains("A4 (Array", warn);
        Assert.DoesNotContain("A5 (Array", warn);
        Assert.Contains("and 3 more nested", warn);
    }

    [Fact]
    public void V8_ContainerTruncation_FixedCapStatusLine_DoesNotMentionTheSlider()
    {
        var line = ContainerTruncation.FixedCapStatusLine(64, 5000, "rows");
        Assert.Contains("rows", line);
        Assert.Contains((64).ToString("N0"), line);
        Assert.Contains((5000).ToString("N0"), line);
        Assert.DoesNotContain("Array Limit", line);
        Assert.Equal("", ContainerTruncation.FixedCapStatusLine(12, 12, "rows"));
        // A read failure is not a cap — same rule as the other two formatters.
        Assert.Equal("", ContainerTruncation.FixedCapStatusLine(0, 5000, "rows"));
    }

    // ══ the Object Tree's Cancel button cancels a search ══════════════════════════
    //
    // SearchAsync replaces the _loadCts it cancels and hands SearchObjectsAsync a token.
    // Without both, for the whole (full-GObjects-sweep) search the panel's only enabled
    // control would be a Cancel bound to an already-cancelled source.
    //
    // Negative control: drop the `ct` argument at the SearchObjectsAsync call site ->
    // V9_CancelDuringSearch_ActuallyCancels hangs on its own Task.Delay ceiling and fails.

    private sealed class CutSearchStub(bool aborted) : StubDumpService
    {
        public override Task<ObjectListResult> SearchObjectsAsync(
            string query, int limit = 200, bool instancesOnly = false, CancellationToken ct = default)
            => Task.FromResult(new ObjectListResult { Total = 1, Aborted = aborted, Objects = { new UObjectNode { Name = "Player" } } });
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task ObjectSearch_ThatWasCutShort_SaysSo(bool aborted)
    {
        var vm = new ObjectTreeViewModel(new CutSearchStub(aborted), new MockLoggingService(),
                                         new MockPlatformService(Path.GetTempPath())) { SearchText = "Player" };

        await vm.SearchCommand.ExecuteAsync(null);

        Assert.Equal(aborted, vm.StatusText.Contains("SCAN CANCELLED", StringComparison.Ordinal));
        Assert.StartsWith("Found 1", vm.StatusText);
    }

    private sealed class BlockingSearchStub : StubDumpService
    {
        private readonly TaskCompletionSource _entered = new(TaskCreationOptions.RunContinuationsAsynchronously);

        /// <summary>Completes once the VM is actually inside the search round-trip.</summary>
        public Task Entered => _entered.Task;

        /// <summary>True when the VM handed us a token at all (false = a Cancel that cancels nothing).</summary>
        public bool ReceivedCancellableToken { get; private set; }

        public override async Task<ObjectListResult> SearchObjectsAsync(
            string query, int limit = 200, bool instancesOnly = false, CancellationToken ct = default)
        {
            ReceivedCancellableToken = ct.CanBeCanceled;
            _entered.TrySetResult();
            // A real search_objects sweep is long. Wait on the token, with a ceiling so a
            // regression fails the test instead of hanging the suite (working-lessons §2.7:
            // a hang is not a test result).
            await Task.Delay(TimeSpan.FromSeconds(10), ct);
            return new ObjectListResult { Total = 1 };
        }
    }

    [Fact]
    public async Task V9_CancelDuringSearch_ActuallyCancels()
    {
        var stub = new BlockingSearchStub();
        var vm = new ObjectTreeViewModel(stub, new MockLoggingService(),
                                         new MockPlatformService(Path.GetTempPath()))
        {
            SearchText = "Player",
        };

        var search = vm.SearchCommand.ExecuteAsync(null);
        await stub.Entered;

        Assert.True(vm.IsLoading);                     // the Cancel button is visible now
        Assert.True(stub.ReceivedCancellableToken);    // ...and the token is a real one

        vm.CancelLoadCommand.Execute(null);
        await search.WaitAsync(TimeSpan.FromSeconds(5), TestContext.Current.CancellationToken);

        Assert.False(vm.IsLoading);
        Assert.Equal("Search cancelled", vm.StatusText);
        Assert.Null(vm.ErrorMessage);   // a user cancel is not an error
    }

    // ══ Update() must not erase the Extra Scan's own result ═════════════════════════
    //
    // ExtraScanAsync sets ScanResultText, then raises RescanApplied; MainWindowVM's
    // handler re-fetches pointers and calls Update(), which must not blank it milliseconds
    // later. ApplyOverrideAsync and ApplyInvokeTimeoutAsync reach Update() the same way,
    // and the UE-version ComboBox is gated on IsApplyingOverride — NOT IsScanning — so
    // clearing IsScanning there would re-enable CanExtraScan mid-scan.
    //
    // Negative control: reset the scan-state properties at the end of Update() ->
    // V10_Update_DoesNotEraseScanState fails.

    private static PointerPanelViewModel MakePointers()
        => new(new MockPlatformService(Path.GetTempPath()));

    [Fact]
    public void V10_Update_DoesNotEraseScanState()
    {
        var vm = MakePointers();
        vm.Update(new EngineState { UEVersion = 504, ObjectCount = 10 });

        // Stand in for ExtraScanAsync's success path.
        vm.IsScanning = true;
        vm.ScanComplete = true;
        vm.ScanStatusText = "Scan complete — results applied.";
        vm.ScanResultText = "Found: GObjects: 0x14000000";

        // The refresh RescanApplied performs.
        vm.Update(new EngineState { UEVersion = 504, ObjectCount = 20 });

        Assert.True(vm.IsScanning);
        Assert.True(vm.ScanComplete);
        Assert.Equal("Found: GObjects: 0x14000000", vm.ScanResultText);
        Assert.Equal("Scan complete — results applied.", vm.ScanStatusText);
        Assert.Equal(20, vm.TotalObjects);   // ...while still applying the new state
    }

    [Fact]
    public void V10_ResetScanState_IsWhatClears()
    {
        var vm = MakePointers();
        vm.Update(new EngineState { UEVersion = 504, ObjectCount = 10 });
        vm.IsScanning = true;
        vm.ScanComplete = true;
        vm.ScanStatusText = "x";
        vm.ScanResultText = "y";
        vm.CacheStatusText = "z";
        vm.SymbolStatusText = "s";

        vm.ResetScanState();

        Assert.False(vm.IsScanning);
        Assert.False(vm.ScanComplete);
        Assert.Equal("", vm.ScanStatusText);
        Assert.Equal("", vm.ScanResultText);
        Assert.Equal("", vm.CacheStatusText);
        Assert.Equal("", vm.SymbolStatusText);
    }

    [Fact]
    public void V10_Disconnect_ClearsScanStateSoAReconnectShowsNoStaleResult()
    {
        var vm = MakePointers();
        vm.Update(new EngineState { UEVersion = 504, ObjectCount = 10 });
        vm.ScanResultText = "Found: GObjects: 0x14000000";

        vm.ClearOnDisconnect();

        Assert.False(vm.HasData);
        Assert.Equal("", vm.ScanResultText);
    }

    // ══ "Register symbol" must not look identical on success and failure ════════════
    //
    // CreateSymbolScriptAsync's bool must reach the user, not only choose _log.Info vs
    // _log.Warn. Negative control: reduce ReportSymbolRegistration to the two log calls
    // -> both success/failure facts below fail.

    [Fact]
    public void V11_SymbolRegistrationSuccess_ReachesTheUser()
    {
        var vm = MakePointers();
        vm.ReportSymbolRegistration(true, "gworld_addr", "AOB: 48 8B, pos=3, len=7");

        Assert.Contains("gworld_addr", vm.SymbolStatusText);
        Assert.Null(vm.ErrorMessage);
    }

    [Fact]
    public void V11_SymbolRegistrationFailure_ReachesTheUser()
    {
        var vm = MakePointers();
        vm.ReportSymbolRegistration(false, "gengine_addr", "AOB: 48 8B, pos=3, len=7");

        Assert.False(string.IsNullOrEmpty(vm.ErrorMessage));
        Assert.Contains("gengine_addr", vm.ErrorMessage!);
        // ...and it must not ALSO claim success.
        Assert.Equal("", vm.SymbolStatusText);
    }

    [Fact]
    public void V11_SymbolStringsExistInEnAxaml()
    {
        // Res.Get returns "" for a key it cannot find — no throw, no log. The VM has a
        // literal fallback so the message is never invisible, but a missing key would
        // silently downgrade every user's wording, so pin the keys themselves.
        var axaml = FindRepoFile(Path.Combine("ui", "UE5DumpUI", "Resources", "Strings", "en.axaml"));
        Assert.NotNull(axaml);
        var text = File.ReadAllText(axaml!);
        Assert.Contains("x:Key=\"str.Pointers.Symbol.Registered\"", text, StringComparison.Ordinal);
        Assert.Contains("x:Key=\"str.Pointers.Symbol.Failed\"", text, StringComparison.Ordinal);
    }

    /// <summary>Walk up from the test binary to the repo root and resolve a tracked file.
    /// Same shape as SelfTestAdviceTests' helper.</summary>
    private static string? FindRepoFile(string relative)
    {
        var dir = AppContext.BaseDirectory;
        for (int i = 0; i < 8 && dir != null; i++)
        {
            var candidate = Path.Combine(dir, relative);
            if (File.Exists(candidate)) return candidate;
            dir = Path.GetDirectoryName(dir);
        }
        return null;
    }

    [Fact]
    public void V11_FailureThenSuccess_ClearsTheStaleError()
    {
        var vm = MakePointers();
        vm.ReportSymbolRegistration(false, "gworld_addr", "d");
        vm.ReportSymbolRegistration(true, "gworld_addr", "d");

        Assert.Null(vm.ErrorMessage);
        Assert.Contains("gworld_addr", vm.SymbolStatusText);
    }

    // ══ the USMAP collector keeps the Blueprint-generated classes ══════════════════
    //
    // `ClassName is "Class" or "ScriptStruct"` accepts native classes only. On a shipped
    // title that is a few hundred rows against thousands of BlueprintGeneratedClass ones —
    // and Blueprint classes are exactly what a .usmap consumer needs. Both sibling
    // exporters route through the whitelist too.
    //
    // Negative control: use the bare check instead -> the four BPGC-family facts fail.

    private sealed class MetaClassStub : StubDumpService
    {
        private readonly List<UObjectNode> _objects;
        public List<string> Walked { get; } = new();

        public MetaClassStub(params (string name, string meta)[] objs)
        {
            _objects = objs
                .Select((o, i) => new UObjectNode
                {
                    Address = $"0x{0x1000 + i * 0x100:X}",
                    Name = o.name,
                    ClassName = o.meta,
                })
                .ToList();
        }

        public override Task<List<EnumDefinition>> ListEnumsAsync(CancellationToken ct = default)
            => Task.FromResult(new List<EnumDefinition>());

        public override Task<ObjectListResult> GetObjectListAsync(
            int offset, int limit, CancellationToken ct = default, bool includePath = false)
            => Task.FromResult(new ObjectListResult
            {
                Total = _objects.Count,
                Scanned = _objects.Count,
                Objects = offset == 0 ? _objects : new List<UObjectNode>(),
            });

        public override Task<ClassInfoModel> WalkClassAsync(string addr, CancellationToken ct = default)
        {
            var obj = _objects.First(o => o.Address == addr);
            Walked.Add(obj.Name);
            return Task.FromResult(new ClassInfoModel
            {
                Name = obj.Name,
                Fields = new List<FieldInfoModel>(),
            });
        }
    }

    [Fact]
    public async Task W8_UsmapCollector_AcceptsEveryClassLikeMeta()
    {
        var stub = new MetaClassStub(
            ("APlayerCharacter", "Class"),
            ("FItemRow", "ScriptStruct"),
            ("BP_Enemy_C", "BlueprintGeneratedClass"),
            ("ABP_Hero_C", "AnimBlueprintGeneratedClass"),
            ("WBP_HUD_C", "WidgetBlueprintGeneratedClass"),
            ("DynCls", "DynamicClass"),
            // ...and nothing that is NOT class-like:
            ("SomeFunction", "Function"),
            ("EItemKind", "Enum"),
            ("DefaultPawn_0", "APlayerCharacter"));

        await UsmapExportService.GenerateUsmapAsync(stub, ct: TestContext.Current.CancellationToken);

        Assert.Contains("APlayerCharacter", stub.Walked);
        Assert.Contains("FItemRow", stub.Walked);
        Assert.Contains("BP_Enemy_C", stub.Walked);
        Assert.Contains("ABP_Hero_C", stub.Walked);
        Assert.Contains("WBP_HUD_C", stub.Walked);
        Assert.Contains("DynCls", stub.Walked);

        Assert.DoesNotContain("SomeFunction", stub.Walked);
        Assert.DoesNotContain("EItemKind", stub.Walked);
        Assert.DoesNotContain("DefaultPawn_0", stub.Walked);   // an INSTANCE, not a class
    }

    [Fact]
    public async Task W8_UsmapCollector_MatchesTheSdkExporter()
    {
        // The two exporters must agree. A comparison with a hand-written copy of the rule
        // stays green while the SDK exporter's rule moves on (UserDefinedStruct, skipping
        // class-default objects: [SDK-UDS-MISSING]). [USMAP-UDS-MISSING] So both exporters walk
        // the same stub and must walk the same rows -- and the rows that decide it are named.
        var rows = new[]
        {
            ("N_Class", "Class"), ("N_BPGC", "BlueprintGeneratedClass"),
            ("N_ABPGC", "AnimBlueprintGeneratedClass"), ("N_WBPGC", "WidgetBlueprintGeneratedClass"),
            ("N_Dyn", "DynamicClass"), ("N_Struct", "ScriptStruct"), ("S_Uds", "UserDefinedStruct"),
            ("N_Func", "Function"), ("N_Enum", "Enum"), ("N_Pkg", "Package"),
            // A class-default object's row reads its METAclass, so it passes a meta test.
            ("Default__ScriptStruct", "ScriptStruct"), ("Default__Class", "Class"),
            ("Default__UserDefinedStruct", "UserDefinedStruct"),
        };
        var usmap = new MetaClassStub(rows);
        var sdk = new MetaClassStub(rows);

        await UsmapExportService.GenerateUsmapAsync(usmap, ct: TestContext.Current.CancellationToken);
        await SdkExportService.GenerateFullSdkAsync(sdk, ct: TestContext.Current.CancellationToken);

        Assert.Equal(sdk.Walked.OrderBy(n => n, StringComparer.Ordinal),
                     usmap.Walked.OrderBy(n => n, StringComparer.Ordinal));
        Assert.Contains("S_Uds", usmap.Walked);
        Assert.DoesNotContain(usmap.Walked, n => n.StartsWith("Default__", StringComparison.Ordinal));
        Assert.DoesNotContain("N_Func", usmap.Walked);
        Assert.DoesNotContain("N_Enum", usmap.Walked);
    }

    // ══ the baked verify script checks the contract before it writes into the mailbox ══
    //
    // Negative control: delete the AppendContractCheck call -> the ordering fact fails.
    // The clamp's negative control is an unclamped `parmsSize` in the zero loop.

    private static string BakedVerify(int parmsSize, BakedParamValue? ret = null) =>
        BakedScriptGenerator.Generate(
            "APlayerCharacter", "AddMoney", parmsSize,
            new List<BakedParamValue>(), returnParam: ret, verifyReturn: true);

    [Fact]
    public void Y10_VerifyMode_ContractCheckPrecedesTheFirstMailboxWrite()
    {
        var script = BakedVerify(16);

        int check = script.IndexOf("g_mailboxContract", StringComparison.Ordinal);
        int write = script.IndexOf("writeByte(_PD_dbg", StringComparison.Ordinal);

        Assert.True(check >= 0, "verify mode must emit a contract check");
        Assert.True(write >= 0, "verify mode still pre-zeroes the params buffer");
        Assert.True(check < write,
            "the contract check must come BEFORE the first mailbox write — the layout is " +
            "what is in question, so a write cannot come first");
    }

    [Fact]
    public void Y10_VerifyMode_ContractBailUnticksTheRecord()
    {
        // A bail-out that applied nothing must untick, or CE shows a ticked row for a
        // cheat that was never set (CLAUDE.md's CE Lua hygiene rule).
        var script = BakedVerify(16);
        Assert.Contains("memrec.Active = false", script);
        Assert.Contains(CeMailboxLayout.ContractVersion.ToString(), script);
    }

    [Fact]
    public void Y10_NonVerifyMode_TouchesNoMailboxAndNeedsNoCheck()
    {
        // The plain baked script writes nothing to the mailbox itself (the helper does),
        // so it must not carry a check — that would be a new failure mode for a path
        // that never writes to the mailbox.
        var script = BakedScriptGenerator.Generate(
            "APlayerCharacter", "AddMoney", 16, new List<BakedParamValue>());
        Assert.DoesNotContain("writeByte(_PD_dbg", script);
        Assert.DoesNotContain("g_mailboxContract", script);
    }

    [Theory]
    [InlineData(16, 16)]        // ordinary function: unchanged
    [InlineData(1024, 1024)]    // exactly the params region
    [InlineData(4096, 1024)]    // a big by-value struct param: CLAMPED
    public void Y10_PreZeroLoop_NeverWritesPastTheParamsRegion(int parmsSize, int expected)
    {
        var script = BakedVerify(parmsSize);
        Assert.Contains($"for i = 0, {expected} - 1 do writeByte(_PD_dbg + i, 0) end", script);
    }

    // ══ the dump window must contain the return it points at ═══════════════════════
    //
    // Negative control: compute it as `Math.Max(8, Math.Min(parmsSize, 32))` -> the widening
    // facts and the emitted-hint fact fail.

    private static BakedParamValue Ret(string type, int size, int offset) =>
        new(ParamName: "ReturnValue", UeTypeName: type, Size: size, Offset: offset, LiteralText: "");

    [Fact]
    public void Y13_DumpWindow_WidensToCoverTheReturnSlot()
    {
        // FString return at +32, 16 bytes wide: a flat 32 stops one byte short of its first
        // byte, which is the whole hazard.
        Assert.Equal(48, BakedScriptGenerator.ComputeDumpLength(64, Ret("StrProperty", 16, 32)));
    }

    [Fact]
    public void Y13_DumpWindow_KeepsTheOldDefaultWhenNothingNeedsMore()
    {
        Assert.Equal(32, BakedScriptGenerator.ComputeDumpLength(64, Ret("IntProperty", 4, 8)));
        Assert.Equal(32, BakedScriptGenerator.ComputeDumpLength(64, null));
        // Tiny params buffer: the floor of 8.
        Assert.Equal(8, BakedScriptGenerator.ComputeDumpLength(4, null));
    }

    [Fact]
    public void Y13_DumpWindow_ClampsToParmsSizeAndToTheCeiling()
    {
        // Never read past the function's own params buffer (that would render mailbox
        // fields as if they were params).
        Assert.Equal(40, BakedScriptGenerator.ComputeDumpLength(40, Ret("StructProperty", 64, 24)));
        // Never flood CE's Lua Engine.
        Assert.Equal(BakedScriptGenerator.MaxDumpBytes,
            BakedScriptGenerator.ComputeDumpLength(4096, Ret("StructProperty", 512, 1024)));
    }

    [Fact]
    public void Y13_ComplexReturnHint_OnlyClaimsTheDumpWhenItReallyHoldsIt()
    {
        // Covered: the "see After: dump above" wording is true, so keep it.
        var covered = BakedVerify(64, Ret("StrProperty", 16, 32));
        Assert.Contains("see After: dump above", covered);

        // Not covered (return past the 256-byte ceiling): the hint must NOT send the user
        // to a dump that cannot contain the value.
        var beyond = BakedVerify(4096, Ret("StructProperty", 512, 1024));
        Assert.DoesNotContain("see After: dump above", beyond);
        Assert.Contains("past the", beyond);
    }

    // ══ FIRE gates the params it cannot write ═══════════════════════════════════════
    //
    // Ungated, an FText / TArray / TMap / TSet / delegate / layout-less struct param's
    // textbox would be written as a raw int32 over the structure's first pointer field and
    // handed to ProcessEvent. The exported script's helper refuses exactly these, so the
    // FIRE path must too, or one dialog input has two different answers.
    //
    // Negative control: delete the IsUnwritableParam early-return in WriteParam and the
    // two guards in TryValidateScalar -> every fact of this section fails.

    private static byte[] Fire(string type, int size, string text, int bufLen = 32)
    {
        var buf = new byte[bufLen];
        ParamBufferBuilder.WriteParam(buf, 0, type, size, text);
        return buf;
    }

    [Theory]
    [InlineData("ArrayProperty", 16)]
    [InlineData("MapProperty", 80)]
    [InlineData("SetProperty", 80)]
    [InlineData("TextProperty", 24)]
    [InlineData("StructProperty", 12)]
    [InlineData("DelegateProperty", 16)]
    [InlineData("MulticastInlineDelegateProperty", 16)]
    [InlineData("FieldPathProperty", 16)]
    [InlineData("OptionalProperty", 8)]
    public void Y11_UnwritableParam_LeavesTheSlotZeroed(string type, int size)
    {
        // Ungated, 0x11223344 would land on the structure's Data pointer.
        var buf = Fire(type, size, "0x11223344");
        Assert.All(buf, b => Assert.Equal(0, b));
    }

    [Fact]
    public void Y11_ScalarParamsStillWrite()
    {
        // Negative control for the gate itself: it must not swallow the supported types.
        var buf = Fire("IntProperty", 4, "0x11223344");
        Assert.Equal(0x44, buf[0]);
        Assert.Equal(0x11, buf[3]);
    }

    [Theory]
    [InlineData("ArrayProperty")]
    [InlineData("MapProperty")]
    [InlineData("SetProperty")]
    [InlineData("StructProperty")]
    [InlineData("DelegateProperty")]
    public void Y11_EmptyOnlyParam_RefusesATypedValueButAcceptsTheDefault(string type)
    {
        Assert.True(ParamBufferBuilder.TryValidateScalar(type, 16, "0", out _));
        Assert.True(ParamBufferBuilder.TryValidateScalar(type, 16, "", out _));
        Assert.True(ParamBufferBuilder.TryValidateScalar(type, 16, "0x0", out _));

        Assert.False(ParamBufferBuilder.TryValidateScalar(type, 16, "42", out var err));
        Assert.Contains("cannot be built", err);
    }

    [Fact]
    public void Y11_FText_IsRefusedEvenAtItsDefault()
    {
        // Unlike the containers, an all-zero FText is NOT an empty FText — its text-data
        // pointer is null, and a callee that reads it can crash. The exported script's helper
        // refuses it unconditionally; FIRE must give the same answer.
        Assert.False(ParamBufferBuilder.TryValidateScalar("TextProperty", 24, "0", out var err));
        Assert.Contains("FText", err);
        Assert.False(ParamBufferBuilder.TryValidateScalar("TextProperty", 24, "hello", out _));
    }

    [Fact]
    public void Y11_FText_RefusalClaimsOnlyWhatARunCannotFalsify()
    {
        // [FTEXT-REFUSAL-OVERCLAIM] A zeroed FText sent to a body that ignores it returns
        // "ProcessEvent OK" on UE 5.4: copying, passing and destroying it all skip the null. The
        // refusal stays -- a callee that READS it does crash, and the dumper cannot tell which
        // kind it is calling -- but its reason must say "can", never that it always crashes.
        Assert.False(ParamBufferBuilder.TryValidateScalar("TextProperty", 24, "0", out var err));
        Assert.DoesNotContain("crashes the game", err);
        Assert.Contains("a function that reads it can crash the game", err);
    }

    // ── the SUB-FIELD path is gated too ───────────────────────────────────────
    //
    // WriteStructParam forwards each sub-field straight to WriteParam, whose opaque-type
    // guard returns SILENTLY. Gating only the top-level params would let a nested-struct
    // sub-field (FSlateBrush::ImageSize) have its typed value dropped while FIRE still
    // says "ProcessEvent OK", and an out-of-range integer sub-field mask to width.
    //
    // Negative control: delete the TryValidateStructSubFields call in
    // InvokeParamDialog (or make this helper always return true) -> both facts below
    // fail, and Y11_SubField_TypedValueIsDroppedSilently documents why that matters.

    private static readonly DynamicStructField[] BrushLike =
    [
        new("Tint",      "StructProperty", 0,  16),   // opaque nested struct
        new("DrawAs",    "ByteProperty",   16, 1),    // 1-byte, range-checked
        new("ImageSize", "StructProperty", 20, 8),    // opaque nested struct
    ];

    [Fact]
    public void Y11_SubField_OpaqueStructWithATypedValueIsRefusedAndNamed()
    {
        var ok = ParamBufferBuilder.TryValidateStructSubFields(
            BrushLike, ["0", "0", "42"], out var field, out var err);

        Assert.False(ok);
        Assert.Equal("ImageSize", field);          // names the offender, not just "a field"
        Assert.Contains("cannot be built", err);
    }

    [Fact]
    public void Y11_SubField_OutOfRangeIntegerIsRefused()
    {
        // The width rule holds for sub-fields as for top-level params: 9999 into a 1-byte
        // sub-field must be refused, not fired as 15.
        var ok = ParamBufferBuilder.TryValidateStructSubFields(
            BrushLike, ["0", "9999", "0"], out var field, out var err);

        Assert.False(ok);
        Assert.Equal("DrawAs", field);
        Assert.Contains("does not fit", err);
    }

    [Fact]
    public void Y11_SubField_UntouchedDefaultsStillPass()
    {
        // The control: leaving the boxes at their zero default legitimately means
        // "send the zeroed struct", which is safe. Refusing that would break a working
        // case.
        Assert.True(ParamBufferBuilder.TryValidateStructSubFields(
            BrushLike, ["0", "0", "0"], out _, out _));
        Assert.True(ParamBufferBuilder.TryValidateStructSubFields(
            BrushLike, ["", "", ""], out _, out _));
    }

    [Fact]
    public void Y11_SubField_TypedValueIsDroppedSilently_WhichIsWhyTheGateExists()
    {
        // The hazard itself, pinned: WriteStructParam does NOT write an opaque sub-field,
        // and says nothing about it. The buffer staying zero is correct behaviour --
        // writing 42 over a struct's first pointer is the hazard the gate exists for -- so
        // the answer is a refusal, never a write.
        var buf = new byte[32];
        ParamBufferBuilder.WriteStructParam(buf, 0, BrushLike, ["0", "0", "42"]);
        Assert.All(buf, b => Assert.Equal(0, b));
    }

    [Fact]
    public void Y11_StringAndPointerParamsAreStillAccepted()
    {
        // FString has a real builder (InvokeStringParam) and pointers are plain qwords —
        // neither must be caught by the gate.
        Assert.True(ParamBufferBuilder.TryValidateScalar("StrProperty", 16, "hello", out _));
        Assert.True(ParamBufferBuilder.TryValidateScalar("ObjectProperty", 8, "0x7FF612340000", out _));
        Assert.False(ParamBufferBuilder.IsUnwritableParam("StrProperty"));
        Assert.False(ParamBufferBuilder.IsUnwritableParam("ObjectProperty"));
    }

    // ── [P3-INVOKE-STRUCT-FSTRING] a string MEMBER of a struct param ───────────────────
    //
    // A top-level FString goes through InvokeStringParam and the DLL builds it by value. A
    // string SUB-FIELD would take the scalar route instead: TryValidateScalar has no width for a
    // 16-byte StrProperty and passes it, and WriteParam's size-driven default would write the
    // textbox as a raw integer over FString.Data -- a bogus pointer handed to ProcessEvent. The
    // safe shape: refuse a NON-EMPTY member; the all-zero FString {null,0,0} is the valid empty
    // and must still pass. (TryValidateScalar itself keeps accepting strings --
    // Y11_StringAndPointerParamsAreStillAccepted -- because a TOP-LEVEL string is built for real.)

    private static readonly DynamicStructField[] WithLabel =
    [
        new("Id",    "IntProperty", 0, 4),
        new("Label", "StrProperty", 8, 16),
    ];

    [Theory]
    [InlineData("StrProperty")]
    [InlineData("Utf8StrProperty")]
    [InlineData("AnsiStrProperty")]
    public void StructFString_NonEmptyMember_IsRefusedAndNamed(string strType)
    {
        DynamicStructField[] fields = [new("Id", "IntProperty", 0, 4), new("Label", strType, 8, 16)];

        var ok = ParamBufferBuilder.TryValidateStructSubFields(fields, ["7", "hello"], out var field, out var err);

        Assert.False(ok);
        Assert.Equal("Label", field);
        Assert.Contains("string", err, StringComparison.OrdinalIgnoreCase);
    }

    [Theory]
    [InlineData("42")]   // written as int32 42 over FString.Data
    [InlineData("0")]    // the one-character string "0" -- NOT the zero default a number box has
    [InlineData(" ")]    // a string of one space is still a string the user typed
    public void StructFString_AnyTypedTextIsRefused(string text)
    {
        Assert.False(ParamBufferBuilder.TryValidateStructSubFields(WithLabel, ["0", text], out var field, out _));
        Assert.Equal("Label", field);
    }

    [Fact]
    public void StructFString_EmptyMember_StillPasses()
    {
        // The control: an untouched string box (GetDefaultValue gives "") sends the valid
        // empty FString.
        Assert.True(ParamBufferBuilder.TryValidateStructSubFields(WithLabel, ["7", ""], out _, out _));
    }

    // FIRE leaves a string member zeroed and refuses typed text, and Copy AA Script must agree: baked
    // as an 'fstring' row, the helper would build a CE-allocated FString -- into an OUT struct too,
    // where the callee's assignment frees memory UE never allocated. And Copy AA runs FIRE's gate, or
    // a typed TFieldPath / TOptional value would be baked as a raw int32. Both live on the Avalonia
    // window, so they are pinned by reading the source back (the InvokeBoolMaskTests pattern).
    private static string DialogSource()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        string? path = null;
        for (int i = 0; i < 8 && dir is not null && path is null; i++, dir = dir.Parent)
        {
            var c = Path.Combine(dir.FullName, "ui", "UE5DumpUI", "Views", "InvokeParamDialog.cs");
            if (File.Exists(c)) path = c;
        }
        Assert.NotNull(path);
        return File.ReadAllText(path!);
    }

    [Fact]
    public void StructFString_CopyAAScript_SkipsStringMembersToo()
    {
        var src = DialogSource();
        int at = src.IndexOf("internal IReadOnlyList<BakedParamValue> CollectBakedValues()", StringComparison.Ordinal);
        Assert.True(at > 0, "CollectBakedValues not found — re-point this pin");
        int add = src.IndexOf("list.Add(new BakedParamValue(", at, StringComparison.Ordinal);
        Assert.True(add > at);

        // The struct branch's first row add must be preceded by the string-member skip -- the exact
        // statement, not just the predicate's name somewhere.
        Assert.Matches(new System.Text.RegularExpressions.Regex(
            @"(?m)^\s*if \(ParamBufferBuilder\.IsStringType\(sf\.TypeName\)\) continue;\s*$"), src[at..add]);
    }

    [Fact]
    public void CopyAAScript_RunsFiresGate_BeforeGenerating()
    {
        var src = DialogSource();
        int h = src.IndexOf("private async void OnCopyBakedScriptClicked(", StringComparison.Ordinal);
        Assert.True(h > 0, "OnCopyBakedScriptClicked not found — re-point this pin");
        int gen = src.IndexOf("BakedScriptGenerator.Generate(", h, StringComparison.Ordinal);
        Assert.True(gen > h);
        // The call must be a REFUSAL that returns before anything is collected:
        // `if (!TryValidateInputsForInvoke(out var e)) { ... return; }`, ahead of CollectBakedValues().
        var body = src[h..gen];
        var refusal = System.Text.RegularExpressions.Regex.Match(body,
            @"if\s*\(\s*!TryValidateInputsForInvoke\(out var \w+\)\)\s*\{[\s\S]*?\breturn;\s*\}");
        Assert.True(refusal.Success, "the gate is not an if-refusal that returns");
        // The lazy match stops at the FIRST `return; }`. If the refusal lost its return, that would
        // be a later one -- past the collection -- so the block must not reach CollectBakedValues.
        Assert.DoesNotContain("CollectBakedValues", refusal.Value, StringComparison.Ordinal);
        int collect = body.IndexOf("CollectBakedValues()", StringComparison.Ordinal);
        Assert.True(collect > refusal.Index, "the gate runs after the values are collected");

        // ...and the gate is FIRE's shared predicates, not a copied type list.
        int g = src.IndexOf("private bool TryValidateInputsForInvoke(", StringComparison.Ordinal);
        Assert.True(g > 0, "TryValidateInputsForInvoke not found");
        int gEnd = src.IndexOf("\n    }", g, StringComparison.Ordinal);
        var gate = src[g..gEnd];
        Assert.Contains("ParamBufferBuilder.TryValidateStructSubFields(", gate, StringComparison.Ordinal);
        Assert.Contains("ParamBufferBuilder.TryValidateScalar(", gate, StringComparison.Ordinal);
    }

    [Fact]
    public void StructFString_WriteNeverStampsTheTextOverData()
    {
        // Belt and braces behind the gate: the builder itself leaves a string member's 16 bytes
        // zeroed, so a caller that skips validation drops the text instead of sending a pointer.
        var buf = new byte[24];
        ParamBufferBuilder.WriteStructParam(buf, 0, WithLabel, ["0", "42"]);
        Assert.All(buf[8..24], b => Assert.Equal(0, b));
    }

    // ══ "N baked param(s)" must not be reported over params that failed to parse ════
    //
    // Negative control: replace IsUnparsedLiteral's body with `=> false` -> the
    // unparsed-detection facts fail.

    [Theory]
    [InlineData("IntProperty", "not-a-number")]
    [InlineData("FloatProperty", "1,5")]        // thousands separator: rejected, baked 0
    [InlineData("FloatProperty", "NaN")]        // parses as a double, is not a Lua literal
    [InlineData("BoolProperty", "maybe")]
    [InlineData("ObjectProperty", "0xZZZZ")]
    public void Y14_UnparsedInput_IsDetectable(string type, string text)
    {
        Assert.True(BakedScriptGenerator.IsUnparsedLiteral(type, text));
        // ...and the emitted literal really is the 0 fallback the report must disclose.
        Assert.Contains("0", BakedScriptGenerator.RenderLiteral(type, text));
    }

    [Theory]
    [InlineData("IntProperty", "42")]
    [InlineData("IntProperty", "-7")]
    [InlineData("FloatProperty", "1.5")]
    [InlineData("BoolProperty", "true")]
    [InlineData("ObjectProperty", "0x7FF612340000")]
    [InlineData("StrProperty", "anything at all")]   // strings never fail to render
    [InlineData("IntProperty", "")]                  // empty = a deliberate 0, not a failure
    public void Y14_ParsedInput_IsNotFlagged(string type, string text)
    {
        Assert.False(BakedScriptGenerator.IsUnparsedLiteral(type, text));
    }

    [Fact]
    public void Y14_DetectionAgreesWithWhatTheScriptActuallyContains()
    {
        // The hazard is "the report and the reality computed by different code", so pin
        // that the predicate and the emitted script agree.
        var values = new List<BakedParamValue>
        {
            new("Amount", "IntProperty", 4, 0, "42"),
            new("Rate",   "FloatProperty", 4, 4, "1,5"),
        };
        var script = BakedScriptGenerator.Generate("APlayerCharacter", "AddMoney", 8, values);

        Assert.Contains(BakedScriptGenerator.UnparsedMarker, script);
        Assert.False(BakedScriptGenerator.IsUnparsedLiteral(values[0].UeTypeName, values[0].LiteralText));
        Assert.True(BakedScriptGenerator.IsUnparsedLiteral(values[1].UeTypeName, values[1].LiteralText));
    }

    // ══ the baked clipboard fallback is a pasteable CheatEntry, not a bare AA body ══
    //
    // A bare [ENABLE]/[DISABLE] body cannot be pasted into CE's address list; it has to be
    // a CheatEntry with VariableType = Auto Assembler Script. Every other clipboard
    // fallback wraps. The dialog's own handler needs a window, so what is pinned here is
    // that the wrapper survives a real baked script intact — the dialog's call is one
    // line and is listed for live verification.

    [Fact]
    public void Y12_WrappedBakedScript_IsAPasteableCheatEntry()
    {
        var script = BakedScriptGenerator.Generate(
            "APlayerCharacter", "AddMoney", 8,
            new List<BakedParamValue> { new("Amount", "IntProperty", 4, 0, "42") });
        var xml = CheatTableBuilder.WrapAaScriptXml("Invoke (baked): APlayerCharacter::AddMoney", script);

        Assert.Contains("<CheatTable>", xml);
        Assert.Contains("<VariableType>Auto Assembler Script</VariableType>", xml);
        Assert.Contains("APlayerCharacter::AddMoney", xml);
        // The body must survive escaping — a wrapper that mangles the script is worse
        // than no wrapper.
        Assert.Contains("[ENABLE]", xml);
        Assert.Contains("invokeUFunction", xml);
        Assert.DoesNotContain("<AssemblerScript>[ENABLE]\r", xml);   // no CR injected
    }
}
