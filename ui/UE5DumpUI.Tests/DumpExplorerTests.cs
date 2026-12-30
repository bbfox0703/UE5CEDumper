using System.IO;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Covers the Dump Explorer's offline pieces: the JSONL reader's flatten +
/// type-composition, and the ViewModel's live-match split (matched by object
/// PATH, restart-safe) + keyword/category filter + jump handoff.
/// </summary>
public class DumpExplorerTests
{
    private const string PlayerPath = "/Game/BP_Player.BP_Player_C";
    private const string GhostPath  = "/Game/BP_Ghost.BP_Ghost_C";

    // A small, well-formed "Dump All" corpus: meta + 2 classes (one with props
    // and a func) + a summary line. The BP_Player addr differs from the live one
    // to prove matching is by path, not the dump-time address.
    /// <summary>Same fixture as <see cref="SampleJsonl"/> but carrying a pe_hash, so the
    /// build-identity arm of the cross-game gate can be exercised in both directions.</summary>
    private static string SampleJsonlWithHash =>
        SampleJsonl.Replace("\"module\":\"Game.exe\"", "\"module\":\"Game.exe\",\"pe_hash\":\"ABCD1234\"");

    private const string SampleJsonl =
        "{\"kind\":\"meta\",\"ue_version\":505,\"module\":\"Game.exe\",\"object_count\":1000,\"dumped_at\":\"2026-07-10T00:00:00Z\",\"dumper_build\":2034}\n" +
        "{\"kind\":\"class\",\"name\":\"BP_Player_C\",\"addr\":\"0x1000\",\"path\":\"" + PlayerPath + "\",\"meta\":\"BlueprintGeneratedClass\",\"super\":\"Character\",\"props\":[" +
            "{\"name\":\"Health\",\"type\":\"FloatProperty\",\"offset\":128,\"size\":4}," +
            "{\"name\":\"Inventory\",\"type\":\"ArrayProperty\",\"offset\":132,\"size\":16,\"inner_type\":\"ObjectProperty\",\"obj_class\":\"BP_Item_C\"}]," +
            "\"funcs\":[{\"name\":\"TakeDamage\",\"addr\":\"0x2000\",\"return_type\":\"void\",\"num_parms\":1}]}\n" +
        "{\"kind\":\"class\",\"name\":\"BP_Ghost_C\",\"addr\":\"0x3000\",\"path\":\"" + GhostPath + "\",\"meta\":\"BlueprintGeneratedClass\",\"super\":\"Actor\",\"props\":[" +
            "{\"name\":\"Mana\",\"type\":\"FloatProperty\",\"offset\":64,\"size\":4}]}\n" +
        "{\"kind\":\"summary\",\"classes_emitted\":2}\n";

    private static async Task<string> WriteTempAsync(string content)
    {
        var path = Path.Combine(Path.GetTempPath(), $"dumpexpl-{Guid.NewGuid():N}.jsonl");
        await File.WriteAllTextAsync(path, content, TestContext.Current.CancellationToken);
        return path;
    }

    // ---- Reader ----

    // [FIXED-ARRAY-REST-2026-12-23]
    [Fact]
    public async Task Reader_ShowsAFixedArrayWithItsCount()
    {
        var path = await WriteTempAsync(SampleJsonl.Replace("\"props\":[{\"name\":\"Mana\",\"type\":\"FloatProperty\",",
            "\"props\":[{\"name\":\"Kits\",\"type\":\"StructProperty\",\"offset\":80,\"size\":8,\"array_dim\":2,\"struct_type\":\"FKit\"}," +
            "{\"name\":\"Mana\",\"type\":\"FloatProperty\",\"array_dim\":3,"));
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);
            Assert.Equal("FloatProperty[3]", model.Entries.Single(e => e.Name == "Mana").TypeInfo);
            Assert.Equal("StructProperty<FKit>[2]", model.Entries.Single(e => e.Name == "Kits").TypeInfo);
            Assert.Equal("FloatProperty", model.Entries.Single(e => e.Name == "Health").TypeInfo);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_FlattensClassesPropsFuncs_AndMeta()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.Equal(2, model.ClassCount);
            Assert.Equal(3, model.PropertyCount);
            Assert.Equal(1, model.FunctionCount);
            Assert.Equal(6, model.Entries.Count);   // 2 class + 3 prop + 1 func

            Assert.NotNull(model.Meta);
            Assert.Equal(505, model.Meta!.UeVersion);
            Assert.Equal("Game.exe", model.Meta.Module);
            Assert.Equal(1000, model.Meta.ObjectCount);

            var cls = model.Entries.Single(e => e.Kind == DumpEntryKind.Class && e.Name == "BP_Player_C");
            Assert.Equal(": Character", cls.TypeInfo);
            Assert.Equal(PlayerPath, cls.Path);
            Assert.Equal("0x1000", cls.ClassAddr);

            var health = model.Entries.Single(e => e.Kind == DumpEntryKind.Property && e.Name == "Health");
            Assert.Equal("BP_Player_C", health.OwnerClass);
            Assert.Equal("0x80", health.OffsetDisplay);   // 128 -> 0x80

            var inv = model.Entries.Single(e => e.Name == "Inventory");
            Assert.Equal("ArrayProperty<ObjectProperty>:BP_Item_C", inv.TypeInfo);

            var func = model.Entries.Single(e => e.Kind == DumpEntryKind.Function);
            Assert.Equal("TakeDamage", func.Name);
            Assert.Equal("void (1)", func.TypeInfo);
            Assert.Equal("", func.OffsetDisplay);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_ParsesRealWorldDumpFixture()
    {
        // A sanitized 23-class slice of a real UE4.27 "Dump All"
        // (TestData/sample-dump.jsonl — addresses/pe_hash/module scrubbed, props
        // capped). Guards the reader against real-world property shapes that the
        // hand-crafted samples above don't cover (nested array-of-struct, enum,
        // soft/weak/interface/delegate types, real prop_flags, etc.).
        var path = Path.Combine(AppContext.BaseDirectory, "TestData", "sample-dump.jsonl");
        Assert.True(File.Exists(path), $"fixture not copied to output: {path}");

        var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

        Assert.NotNull(model.Meta);
        Assert.Equal(427, model.Meta!.UeVersion);
        Assert.Equal("SampleGame-Win64-Shipping.exe", model.Meta.Module);

        // Locked counts (regenerating the fixture would flag this).
        Assert.Equal(23, model.ClassCount);
        Assert.Equal(188, model.PropertyCount);
        Assert.Equal(38, model.FunctionCount);
        Assert.Equal(model.ClassCount + model.PropertyCount + model.FunctionCount, model.Entries.Count);
        Assert.Equal(model.ClassCount, model.Entries.Count(e => e.Kind == DumpEntryKind.Class));
        Assert.All(model.Entries, e => Assert.False(string.IsNullOrEmpty(e.Name)));

        // Real-world type composition: nested array-of-struct / struct / enum / object.
        Assert.Equal("ArrayProperty<StructProperty:TemplateSectionPropertyScale>",
            model.Entries.Single(e => e.Name == "PropertyScales" && e.OwnerClass == "TemplateSequenceSection").TypeInfo);
        Assert.Equal("StructProperty<Guid>",
            model.Entries.Single(e => e.Name == "Signature" && e.OwnerClass == "MovieSceneSignedObject").TypeInfo);
        Assert.Equal("EnumProperty(EMovieSceneCompletionMode)",
            model.Entries.Single(e => e.Name == "DefaultCompletionMode" && e.OwnerClass == "MovieSceneSequence").TypeInfo);

        var owner = model.Entries.Single(e => e.Name == "OwnerWidget" && e.OwnerClass == "LifeUIListHelperObject");
        Assert.Equal("ObjectProperty:UserWidget", owner.TypeInfo);
        Assert.Equal("0x28", owner.OffsetDisplay);                 // offset 40
        Assert.Equal("LifeUIListHelperObject", owner.OwningClassName);
    }

    [Fact]
    public async Task Reader_SkipsMalformedLines()
    {
        var path = await WriteTempAsync(
            SampleJsonl + "{ this is not json }\n" +
            "{\"kind\":\"class\",\"name\":\"BP_Extra_C\",\"path\":\"/Game/X.X_C\",\"meta\":\"Class\"}\n");
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);
            // The corrupt line is skipped; the valid trailing class is kept.
            Assert.Equal(3, model.ClassCount);
            Assert.Contains(model.Entries, e => e.Name == "BP_Extra_C");
        }
        finally { File.Delete(path); }
    }

    // ---- ViewModel ----

    private sealed class FakeDumpService : StubDumpService
    {
        public List<UObjectNode> Objects { get; } = new();

        /// <summary>Live game identity the match gate reads. Defaults to the module the
        /// <see cref="SampleJsonl"/> fixture declares, so the ordinary tests exercise the
        /// same-game path.</summary>
        public EngineState NextState { get; set; } = new() { ModuleName = "Game.exe" };
        /// <summary>Simulate a DLL that cannot report identity (probe throws).</summary>
        public bool FailPointers { get; set; }
        public int PointerCalls { get; private set; }

        public override Task<EngineState> GetPointersAsync(CancellationToken ct = default)
        {
            PointerCalls++;
            if (FailPointers) throw new InvalidOperationException("pipe down");
            return Task.FromResult(NextState);
        }

        public override Task<ObjectListResult> GetObjectListAsync(int offset, int limit, CancellationToken ct = default, bool includePath = false)
        {
            if (offset > 0)
                return Task.FromResult(new ObjectListResult { Total = Objects.Count, Scanned = 0, Objects = new() });
            return Task.FromResult(new ObjectListResult { Total = Objects.Count, Scanned = Objects.Count, Objects = Objects });
        }
    }

    /// <summary>
    /// Records warnings. The cross-game gate's diagnostic line is named verbatim by the
    /// checklist row it closes — it is what someone greps for when a match is refused and
    /// the screen has already scrolled — so it needs pinning, and a logger that discards
    /// everything cannot pin it.
    /// </summary>
    private sealed class NoopLogger : ILoggingService
    {
        public List<string> Warnings { get; } = new();

        public void Info(string m) { }
        public void Warn(string m) { Warnings.Add(m); }
        public void Error(string m) { }
        public void Error(string m, Exception ex) { }
        public void Debug(string m) { }
        public void Info(string c, string m) { }
        public void Warn(string c, string m) { Warnings.Add(m); }
        public void Error(string c, string m) { }
        public void Error(string c, string m, Exception ex) { }
        public void Debug(string c, string m) { }
        public void StartProcessMirror(string p) { }
        public void StopProcessMirror() { }
    }

    private static DumpExplorerViewModel CreateVm(FakeDumpService dump, MockPlatformService platform)
        => CreateVm(dump, platform, out _);

    private static DumpExplorerViewModel CreateVm(FakeDumpService dump, MockPlatformService platform,
                                                  out NoopLogger log)
    {
        log = new NoopLogger();
        return new DumpExplorerViewModel(dump, log, platform);
    }

    private static FakeDumpService LiveGameWithPlayer()
    {
        var dump = new FakeDumpService();
        // Only BP_Player is live — matched by SHORT NAME (get_object_list has no
        // path), at a DIFFERENT address than the dump recorded (proves restart-safe).
        dump.Objects.Add(new UObjectNode
        {
            Address = "0xLIVE111", Name = "BP_Player_C", ClassName = "BlueprintGeneratedClass",
        });
        // A non-class object sharing the name must be ignored (class-like filter).
        dump.Objects.Add(new UObjectNode
        {
            Address = "0xDEAD", Name = "BP_Player_C", ClassName = "Actor",
        });
        return dump;
    }

    [Fact]
    public async Task Vm_LiveMatch_SplitsByClassName_AndJumpsToLiveAddr()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithPlayer(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            string? jumped = null;
            vm.NavigateToLiveWalker += a => jumped = a;

            await vm.LoadFromPathAsync(path);

            // BP_Player class + 2 props + 1 func = 4 matched, all at the live addr.
            Assert.Equal(4, vm.Matched.Count);
            Assert.All(vm.Matched, e => Assert.Equal("0xLIVE111", e.LiveAddr));
            Assert.All(vm.Matched, e => Assert.True(e.IsMatched));

            // BP_Ghost class + Mana prop = 2 unmatched.
            Assert.Equal(2, vm.Unmatched.Count);
            Assert.All(vm.Unmatched, e => Assert.False(e.IsMatched));

            // Jump a matched row -> hands off the CURRENT live address.
            var row = vm.Matched.First(e => e.Kind == DumpEntryKind.Class);
            vm.OpenInLiveWalkerCommand.Execute(row);
            Assert.Equal("0xLIVE111", jumped);
        }
        finally { File.Delete(path); }
    }

    /// <summary>[KEYWORD-BOX-VIEW-KEEP] A search edit that shows the same rows must not swap in
    /// new collections: that throws both grids to their first row and drops the picks.</summary>
    [Fact]
    public async Task Vm_search_edit_showing_the_same_rows_keeps_both_lists_and_the_picks()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithPlayer(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);
            var matched = vm.Matched;
            var unmatched = vm.Unmatched;
            vm.MatchedSelected = matched[1];
            vm.UnmatchedSelected = unmatched[1];
            var pickedM = vm.MatchedSelected;
            var pickedU = vm.UnmatchedSelected;

            vm.SearchText = " ";                  // no term: the same rows

            Assert.Same(matched, vm.Matched);
            Assert.Same(unmatched, vm.Unmatched);
            Assert.Same(pickedM, vm.MatchedSelected);
            Assert.Same(pickedU, vm.UnmatchedSelected);

            // A search that narrows one group rebuilds only that one; its clear asks for Cleared.
            var modes = new List<UE5DumpUI.Helpers.FilterViewRestore>();
            vm.MatchedView.CaptureView = () => new UE5DumpUI.Helpers.FilterViewState(new object[] { pickedM! }, null);
            vm.MatchedView.RestoreView = (_, mode) => modes.Add(mode);
            vm.SearchText = "health";
            vm.SearchText = "";
            Assert.Equal(new[] { UE5DumpUI.Helpers.FilterViewRestore.Narrowed,
                                 UE5DumpUI.Helpers.FilterViewRestore.Cleared }, modes);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_Disconnect_InvalidatesLiveMatch()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithPlayer(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);
            Assert.Equal(4, vm.Matched.Count);   // BP_Player family matched

            // Disconnect: stale LiveAddrs must be cleared so no row offers a jump
            // to a dead address; everything moves to "not in current game".
            vm.SetConnected(false);
            Assert.Empty(vm.Matched);
            Assert.Equal(6, vm.Unmatched.Count);
            Assert.All(vm.Unmatched, e => Assert.False(e.IsMatched));
            Assert.All(vm.Unmatched, e => Assert.Equal("", e.LiveAddr));
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_Filter_ByKeywordAndCategory()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            // Not connected -> everything is "not in current game".
            await vm.LoadFromPathAsync(path);
            Assert.Empty(vm.Matched);
            Assert.Equal(6, vm.Unmatched.Count);

            // Keyword narrows across all kinds at once.
            vm.SearchText = "mana";
            Assert.Single(vm.Unmatched);
            Assert.Equal("Mana", vm.Unmatched[0].Name);

            // Category filter (2 = Property) with no keyword -> only property rows.
            vm.SearchText = "";
            vm.SelectedCategoryIndex = 2;
            Assert.All(vm.Unmatched, e => Assert.Equal(DumpEntryKind.Property, e.Kind));
            Assert.Equal(3, vm.Unmatched.Count);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LoadLastExport_EnabledAfterSetPath_AndLoads()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            Assert.False(vm.LoadLastExportCommand.CanExecute(null));   // nothing exported yet
            Assert.Equal("", vm.LastExportFileName);

            vm.SetLastExportPath(path);   // as MainWindow does after Export ▸ Dump All
            Assert.True(vm.LoadLastExportCommand.CanExecute(null));
            Assert.Equal(Path.GetFileName(path), vm.LastExportFileName);

            await vm.LoadLastExportCommand.ExecuteAsync(null);
            Assert.True(vm.HasFile);
            Assert.Equal(6, vm.Unmatched.Count);   // not connected -> all unmatched
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_FindInstances_RaisesWithOwningClass()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithPlayer(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            string? cls = null;
            vm.NavigateToInstanceFinder += c => cls = c;
            await vm.LoadFromPathAsync(path);

            // A PROPERTY row bridges to instances of its OWNING class, not the prop name.
            var propRow = vm.Matched.First(e => e.Kind == DumpEntryKind.Property);
            vm.FindInstancesCommand.Execute(propRow);
            Assert.Equal("BP_Player_C", cls);
        }
        finally { File.Delete(path); }
    }

    // ---- cross-game identity gate ----
    //
    // The live match joins on bare class NAMES, and every UE title has Object / Actor /
    // Pawn / PlayerController. So loading game A's dump against game B does not fail — it
    // "succeeds" and hands back B's addresses under A's labels. These pin all four arms of
    // the gate; asserting only the refusal would not notice the same-game path regressing
    // into a refusal, which would break the feature's normal use.

    [Fact]
    public async Task Vm_LiveMatch_RefusesWhenTheConnectedGameIsADifferentModule()
    {
        var path = await WriteTempAsync(SampleJsonl);   // meta module = "Game.exe"
        try
        {
            var dump = LiveGameWithPlayer();
            dump.NextState = new EngineState { ModuleName = "OtherGame.exe" };
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()), out var log);
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.False(vm.LiveChecked);
            Assert.Empty(vm.Matched);                       // nothing may be claimed live
            Assert.All(vm.Unmatched, e => Assert.False(e.IsMatched));
            Assert.All(vm.Unmatched, e => Assert.Equal("", e.LiveAddr));
            Assert.Contains("refused", vm.StatusText);
            Assert.Contains("Game.exe", vm.StatusText);     // names BOTH sides
            Assert.Contains("OtherGame.exe", vm.StatusText);

            // The DIAGNOSTIC, not just the screen. The status line is transient — the next
            // action overwrites it — so the log is the only record that survives long enough
            // to explain a refusal after the fact, and it has to name both sides too.
            var refusal = Assert.Single(log.Warnings, w => w.Contains("live match refused"));
            Assert.Contains("'Game.exe'", refusal);
            Assert.Contains("'OtherGame.exe'", refusal);
        }
        finally { File.Delete(path); }
    }

    /// <summary>
    /// The paired control for the assertion above: an ACCEPTED match must not emit the
    /// refusal line. Without this, a diagnostic logged unconditionally would satisfy the
    /// refuse test and be useless in practice — the failure mode of every "the log says X"
    /// check that is written in only one direction.
    /// </summary>
    [Fact]
    public async Task Vm_LiveMatch_Accepted_LogsNoRefusal()
    {
        var path = await WriteTempAsync(SampleJsonlWithHash);
        try
        {
            var dump = LiveGameWithPlayer();
            dump.NextState = new EngineState { ModuleName = "Game.exe", PeHash = "ABCD1234" };
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()), out var log);
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.True(vm.LiveChecked);
            Assert.DoesNotContain(log.Warnings, w => w.Contains("live match refused"));
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_SameModuleAndBuild_MatchesWithNoCaveat()
    {
        var path = await WriteTempAsync(SampleJsonlWithHash);
        try
        {
            var dump = LiveGameWithPlayer();
            dump.NextState = new EngineState { ModuleName = "Game.exe", PeHash = "ABCD1234" };
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.True(vm.LiveChecked);
            Assert.NotEmpty(vm.Matched);
            Assert.DoesNotContain("refused", vm.StatusText);
            Assert.DoesNotContain("Different build", vm.StatusText);
            Assert.DoesNotContain("identity unknown", vm.StatusText);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_SameModuleDifferentBuild_StillMatchesButSaysSo()
    {
        // A dump of THIS game taken before a patch is the feature's normal use, so a
        // pe_hash mismatch must NOT refuse — only warn that offsets may have moved.
        var path = await WriteTempAsync(SampleJsonlWithHash);
        try
        {
            var dump = LiveGameWithPlayer();
            dump.NextState = new EngineState { ModuleName = "Game.exe", PeHash = "99999999" };
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.True(vm.LiveChecked);
            Assert.NotEmpty(vm.Matched);                    // still useful
            Assert.Contains("Different build", vm.StatusText);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_NoPeHashInDump_MatchesButWillNotClaimIdentityWasChecked()
    {
        var path = await WriteTempAsync(SampleJsonl);       // fixture has no pe_hash
        try
        {
            var dump = LiveGameWithPlayer();
            dump.NextState = new EngineState { ModuleName = "Game.exe", PeHash = "ABCD1234" };
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.True(vm.LiveChecked);
            Assert.NotEmpty(vm.Matched);
            Assert.Contains("identity unknown", vm.StatusText);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_IdentityProbeFails_SkipsRatherThanMatchingBlind()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var dump = LiveGameWithPlayer();
            dump.FailPointers = true;
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.False(vm.LiveChecked);
            Assert.Empty(vm.Matched);
            Assert.Contains("identity", vm.StatusText);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_OpenUnmatched_DoesNotJump()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            await vm.LoadFromPathAsync(path);
            string? jumped = null;
            vm.NavigateToLiveWalker += a => jumped = a;

            vm.OpenInLiveWalkerCommand.Execute(vm.Unmatched[0]);
            Assert.Null(jumped);   // no live object -> no handoff
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_PerRowAction_AutoSelectsRow_WithSingleSelectionAcrossGrids()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithPlayer(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            // Nothing selected until an action runs.
            Assert.Null(vm.MatchedSelected);
            Assert.Null(vm.UnmatchedSelected);

            // Jump on a matched row that was NEVER selected first auto-selects it, so the
            // selection survives the tab switch the action triggers.
            var matchedRow = vm.Matched.First(e => e.Kind == DumpEntryKind.Class);
            vm.OpenInLiveWalkerCommand.Execute(matchedRow);
            Assert.Same(matchedRow, vm.MatchedSelected);
            Assert.Null(vm.UnmatchedSelected);

            // Copy path on an unmatched row moves the single selection to the other grid.
            var unmatchedRow = vm.Unmatched.First();
            vm.CopyPathCommand.Execute(unmatchedRow);
            Assert.Same(unmatchedRow, vm.UnmatchedSelected);
            Assert.Null(vm.MatchedSelected);

            // Find instances on a matched property row selects it back in the Matched grid.
            var matchedProp = vm.Matched.First(e => e.Kind == DumpEntryKind.Property);
            vm.FindInstancesCommand.Execute(matchedProp);
            Assert.Same(matchedProp, vm.MatchedSelected);
            Assert.Null(vm.UnmatchedSelected);
        }
        finally { File.Delete(path); }
    }

    // ==================================================================
    // [EXTPR-539-540-2026-10-02] The Explorer reads what Dump All writes: struct lines, enum lines and each
    // function's params. A struct and a class can share a short name, so the live match keys each kind apart
    // (one dictionary for all three would let the last write win); an enumerator has its own
    // label; the category picker reaches every kind; Find Instances is for classes only.
    // ==================================================================

    private const string TypesJsonl =
        "{\"kind\":\"meta\",\"ue_version\":505,\"module\":\"Game.exe\",\"object_count\":1000,\"dumper_build\":3622}\n" +
        "{\"kind\":\"class\",\"name\":\"Foo\",\"addr\":\"0x10\",\"path\":\"/Script/Game.Foo\",\"meta\":\"Class\",\"super\":\"Object\",\"props\":[" +
            "{\"name\":\"Count\",\"type\":\"IntProperty\",\"offset\":40,\"size\":4}]," +
            "\"funcs\":[{\"name\":\"TryOpen\",\"addr\":\"0x20\",\"return_type\":\"BoolProperty\",\"num_parms\":4,\"params\":[" +
                "{\"name\":\"Who\",\"type\":\"ObjectProperty\",\"offset\":0,\"size\":8,\"obj_class\":\"Pawn\"}," +
                "{\"name\":\"Where\",\"type\":\"StructProperty\",\"offset\":8,\"size\":12,\"struct_type\":\"Vector\"}," +
                "{\"name\":\"Hit\",\"type\":\"StructProperty\",\"offset\":24,\"size\":136,\"out\":true,\"struct_type\":\"HitResult\"}," +
                "{\"name\":\"ReturnValue\",\"type\":\"BoolProperty\",\"offset\":160,\"size\":1,\"out\":true,\"ret\":true}]}," +
            "{\"name\":\"Tick\",\"addr\":\"0x28\",\"return_type\":\"\",\"num_parms\":0,\"params\":[]}]}\n" +
        "{\"kind\":\"struct\",\"name\":\"Foo\",\"addr\":\"0x30\",\"path\":\"/Game/Data/Foo.Foo\",\"meta\":\"UserDefinedStruct\",\"super\":\"\",\"props\":[" +
            "{\"name\":\"Amount_2_ABC\",\"type\":\"FloatProperty\",\"offset\":0,\"size\":4}]}\n" +
        "{\"kind\":\"enum\",\"name\":\"EKind\",\"addr\":\"0x40\",\"path\":\"/Script/Game.EKind\",\"entries\":[" +
            "{\"name\":\"EKind::A\",\"value\":0},{\"name\":\"EKind::B\",\"value\":5}]}\n" +
        "{\"kind\":\"summary\",\"classes_emitted\":1,\"structs_emitted\":1,\"enums_emitted\":1}\n";

    private static FakeDumpService LiveGameWithTypes()
    {
        var dump = new FakeDumpService();
        dump.Objects.Add(new UObjectNode { Address = "0xC1", Name = "Foo", ClassName = "Class" });
        dump.Objects.Add(new UObjectNode { Address = "0xD1", Name = "Foo", ClassName = "UserDefinedStruct" });
        dump.Objects.Add(new UObjectNode { Address = "0xE1", Name = "EKind", ClassName = "Enum" });
        return dump;
    }

    [Fact]
    public async Task Reader_ReadsStructAndEnumLines_AsTheirOwnKinds()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.Equal(1, model.ClassCount);
            Assert.Equal(1, model.StructCount);
            Assert.Equal(1, model.EnumCount);
            // class + prop + 2 funcs, struct + member, enum + 2 enumerators
            Assert.Equal(9, model.Entries.Count);

            var st = model.Entries.Single(e => e.Kind == DumpEntryKind.Struct);
            Assert.Equal("Foo", st.Name);
            Assert.Equal("/Game/Data/Foo.Foo", st.Path);
            Assert.Equal("0x30", st.ClassAddr);
            Assert.Equal(DumpEntryKind.Struct, st.OwnerKind);

            var member = model.Entries.Single(e => e.Name == "Amount_2_ABC");
            Assert.Equal(DumpEntryKind.Property, member.Kind);
            Assert.Equal("Foo", member.OwnerClass);
            Assert.Equal(DumpEntryKind.Struct, member.OwnerKind);
            Assert.Equal(DumpEntryKind.Class, model.Entries.Single(e => e.Name == "Count").OwnerKind);

            var en = model.Entries.Single(e => e.Kind == DumpEntryKind.Enum);
            Assert.Equal("EKind", en.Name);
            Assert.Equal("2 entries", en.TypeInfo);
            var b = model.Entries.Single(e => e.Name == "EKind::B");
            Assert.Equal(DumpEntryKind.Enumerator, b.Kind);
            Assert.Equal("EKind", b.OwnerClass);
            Assert.Equal(DumpEntryKind.Enum, b.OwnerKind);
            Assert.Equal("= 5", b.TypeInfo);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_KindLabels_TellAnEnumeratorFromItsEnum()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.Equal("Struct", model.Entries.Single(e => e.Kind == DumpEntryKind.Struct).KindLabel);
            Assert.Equal("Enum", model.Entries.Single(e => e.Kind == DumpEntryKind.Enum).KindLabel);
            Assert.Equal("Enumerator", model.Entries.First(e => e.Kind == DumpEntryKind.Enumerator).KindLabel);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_AFunctionRow_ShowsItsParameters_AndIsFoundByAParameterName()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            var tryOpen = model.Entries.Single(e => e.Name == "TryOpen");
            // The return is the type in front; an out parameter says so.
            Assert.Equal("BoolProperty (ObjectProperty:Pawn Who, StructProperty<Vector> Where, out StructProperty<HitResult> Hit)",
                tryOpen.TypeInfo);
            Assert.Contains("where", tryOpen.Haystack);
            // A function the file says has no parameters reads as such, not as an unknown count.
            Assert.Equal("()", model.Entries.Single(e => e.Name == "Tick").TypeInfo);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_KeysEachKindApart_AClassAndAStructWithOneNameKeepTheirAddresses()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithTypes(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.Empty(vm.Unmatched);
            Assert.All(vm.Matched.Where(e => e.OwnerKind == DumpEntryKind.Class), e => Assert.Equal("0xC1", e.LiveAddr));
            Assert.All(vm.Matched.Where(e => e.OwnerKind == DumpEntryKind.Struct), e => Assert.Equal("0xD1", e.LiveAddr));
            Assert.All(vm.Matched.Where(e => e.OwnerKind == DumpEntryKind.Enum), e => Assert.Equal("0xE1", e.LiveAddr));
            Assert.Equal(2, vm.Matched.Count(e => e.OwnerKind == DumpEntryKind.Struct));
            Assert.Equal(3, vm.Matched.Count(e => e.OwnerKind == DumpEntryKind.Enum));
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_LiveMatch_Status_CountsLiveStructsAndEnums_BesideClasses()
    {
        // The bracketed row count includes struct, enum and member rows, so the type count before it names every kind
        // the match keys on; a class and a struct sharing a short name are two types.
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithTypes(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            await vm.LoadFromPathAsync(path);

            Assert.EndsWith("Live match: 1 class(es), 1 struct(s) and 1 enum(s) in the current game (9 of 9 rows matched).",
                vm.StatusText, StringComparison.Ordinal);
        }
        finally { File.Delete(path); }
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The live match indexes class, struct and enum objects
    /// (<c>LiveTypeKind</c>), so the status shown while that index is built names all three kinds, as the final status
    /// and the Re-check tooltip do.</summary>
    [Fact]
    public async Task Vm_LiveMatch_ProgressStatus_NamesEveryKindTheIndexScans()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithTypes(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            var shown = new System.Collections.Concurrent.ConcurrentQueue<string>();
            vm.PropertyChanged += (_, e) =>
            {
                if (e.PropertyName == nameof(DumpExplorerViewModel.StatusText)) shown.Enqueue(vm.StatusText);
            };
            await vm.LoadFromPathAsync(path);

            var scanning = Assert.Single(shown, s => s.StartsWith("Scanning the live game", StringComparison.Ordinal));
            Assert.Contains("classes, structs and enums", scanning, StringComparison.Ordinal);
        }
        finally { File.Delete(path); }
    }

    [Theory]
    [InlineData(4, DumpEntryKind.Struct, 1)]
    [InlineData(5, DumpEntryKind.Enum, 1)]
    [InlineData(6, DumpEntryKind.Enumerator, 2)]
    public async Task Vm_TheCategoryPicker_ReachesStructsEnumsAndEnumerators(int index, DumpEntryKind kind, int count)
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            await vm.LoadFromPathAsync(path);

            vm.SelectedCategoryIndex = index;

            Assert.Equal(count, vm.Unmatched.Count);
            Assert.All(vm.Unmatched, e => Assert.Equal(kind, e.Kind));
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_FindInstances_OnAStructOrEnumRow_DoesNotNavigate()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(LiveGameWithTypes(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);
            var asked = new List<string>();
            vm.NavigateToInstanceFinder += c => asked.Add(c);
            await vm.LoadFromPathAsync(path);

            vm.FindInstancesCommand.Execute(vm.Matched.Single(e => e.Kind == DumpEntryKind.Struct));
            vm.FindInstancesCommand.Execute(vm.Matched.Single(e => e.Name == "Amount_2_ABC"));
            vm.FindInstancesCommand.Execute(vm.Matched.First(e => e.Kind == DumpEntryKind.Enumerator));
            Assert.Empty(asked);

            vm.FindInstancesCommand.Execute(vm.Matched.Single(e => e.Name == "Count"));
            Assert.Equal(new[] { "Foo" }, asked);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public void FindInstancesTip_NamesTheTabItOpens()
    {
        // FindInstances hands the class to the tab str.Tab.InstanceFinder names; the tip must name that tab.
        var en = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        static string Get(string axaml, string key)
        {
            var m = System.Text.RegularExpressions.Regex.Match(axaml,
                "x:Key=\"" + System.Text.RegularExpressions.Regex.Escape(key) + "\">(.*?)</sys:String>",
                System.Text.RegularExpressions.RegexOptions.Singleline);
            Assert.True(m.Success, key + " is missing from en.axaml");
            return System.Net.WebUtility.HtmlDecode(m.Groups[1].Value);
        }

        var tip = Get(en, "str.Tip.Dump.FindInstances");
        Assert.Contains("the " + Get(en, "str.Tab.InstanceFinder") + " tab", tip, StringComparison.Ordinal);
        Assert.DoesNotContain("Instance Finder", tip, StringComparison.Ordinal);
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] 🔍 Instances hands the owning class to
    /// <see cref="InstanceFinderViewModel.SearchForClassAsync"/>, a class-name match that keeps class default objects and
    /// templates, so neither its tooltip nor the panel's note may promise a live instance of the class.</summary>
    [Fact]
    public void FindInstances_TipAndMetaNote_DescribeAClassNameSearch_NotLiveInstances()
    {
        var tip = Res.Get("str.Tip.Dump.FindInstances");
        Assert.False(string.IsNullOrEmpty(tip), "str.Tip.Dump.FindInstances is not in en.axaml");
        Assert.DoesNotContain("live instance", tip, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("class name contains", tip, StringComparison.Ordinal);
        Assert.Contains("templates", tip, StringComparison.Ordinal);

        // The note's first sentence rightly says the ROWS are not live instances; the button's clause starts at its label.
        var note = Res.Get("str.Dump.MetaNote");
        int at = note.IndexOf(Res.Get("str.Dump.FindInstances"), StringComparison.Ordinal);
        Assert.True(at >= 0, "str.Dump.MetaNote does not name the 🔍 Instances button");
        var clause = note[at..];
        Assert.DoesNotContain("live instance", clause, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("templates", clause, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Vm_Header_CountsStructsAndEnums()
    {
        var path = await WriteTempAsync(TypesJsonl);
        try
        {
            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            await vm.LoadFromPathAsync(path);

            Assert.Contains("1 classes", vm.HeaderText);
            Assert.Contains("1 structs", vm.HeaderText);
            Assert.Contains("1 enums", vm.HeaderText);
        }
        finally { File.Delete(path); }
    }

    // ---- the reader on what Dump All writes ----

    [Fact]
    public async Task Reader_TheSummarysEnumFlags_ReachTheModel_AndNamelessEnumsSaySo()
    {
        // With UEnum::Names never located, every enum line has empty entries; "0 entries" would read as empty enums.
        var jsonl = TypesJsonl
            .Replace("{\"name\":\"EKind::A\",\"value\":0},{\"name\":\"EKind::B\",\"value\":5}", "")
            .Replace("\"enums_emitted\":1}", "\"enums_emitted\":1,\"enums_listed\":true,\"enum_names_failed\":true,\"enums_truncated\":true}");
        var path = await WriteTempAsync(jsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.True(model.EnumNamesFailed);
            Assert.True(model.EnumsTruncated);
            Assert.True(model.EnumsListed);
            Assert.Equal("entries unreadable", model.Entries.Single(e => e.Kind == DumpEntryKind.Enum).TypeInfo);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_AFileWithoutTheFlags_ClaimsNothingAboutIts_Enums()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.Null(model.EnumsListed);
            Assert.False(model.EnumNamesFailed);
            Assert.False(model.EnumsTruncated);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_AFunctionReturningAStructOrAnObject_SaysWhichOne()
    {
        var jsonl = TypesJsonl.Replace(
            "{\"name\":\"Tick\",\"addr\":\"0x28\",\"return_type\":\"\",\"num_parms\":0,\"params\":[]}",
            "{\"name\":\"Trace\",\"addr\":\"0x28\",\"return_type\":\"StructProperty\",\"num_parms\":1,\"params\":[" +
                "{\"name\":\"ReturnValue\",\"type\":\"StructProperty\",\"offset\":0,\"size\":136,\"out\":true,\"ret\":true,\"struct_type\":\"HitResult\"}]}," +
            "{\"name\":\"Owner\",\"addr\":\"0x30\",\"return_type\":\"ObjectProperty\",\"num_parms\":1,\"params\":[" +
                "{\"name\":\"ReturnValue\",\"type\":\"ObjectProperty\",\"offset\":0,\"size\":8,\"out\":true,\"ret\":true,\"obj_class\":\"Actor\"}]}");
        var path = await WriteTempAsync(jsonl);
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            var trace = model.Entries.Single(e => e.Name == "Trace");
            Assert.Equal("StructProperty<HitResult> ()", trace.TypeInfo);
            Assert.Contains("hitresult", trace.Haystack);
            Assert.Equal("ObjectProperty:Actor ()", model.Entries.Single(e => e.Name == "Owner").TypeInfo);
            // A bool return, which carries no detail, keeps its plain form.
            Assert.StartsWith("BoolProperty (", model.Entries.Single(e => e.Name == "TryOpen").TypeInfo);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Reader_DumpAllsObjectIndex_IsRecognised_NotReadAsAClassDump()
    {
        // Dump All writes <name>.objects.jsonl beside the class dump, and the open dialog's *.jsonl lists both.
        var path = await WriteTempAsync(
            "{\"kind\":\"meta\",\"file\":\"objects\",\"module\":\"Game.exe\",\"class_dump\":\"game-dump.jsonl\"}\n" +
            "{\"kind\":\"object\",\"index\":0,\"addr\":\"0x1\",\"name\":\"A\",\"class\":\"Class\",\"outer\":\"\",\"path\":\"/Script/Game.A\"}\n" +
            "{\"kind\":\"summary\",\"objects_written\":1,\"objects_total\":1,\"index_missing\":false}\n");
        try
        {
            var model = await DumpJsonlReader.ReadAsync(path, ct: TestContext.Current.CancellationToken);

            Assert.True(model.IsObjectIndex);
            Assert.Equal("game-dump.jsonl", model.ClassDumpFile);
            Assert.Empty(model.Entries);

            var vm = CreateVm(new FakeDumpService(), new MockPlatformService(Path.GetTempPath()));
            var classDump = await WriteTempAsync(SampleJsonl);
            try { await vm.LoadFromPathAsync(classDump); }
            finally { File.Delete(classDump); }
            Assert.Contains("2 classes", vm.HeaderText);

            await vm.LoadFromPathAsync(path);

            Assert.False(vm.HasFile);
            // The previous file's header and group counts must not stay above the empty grids.
            Assert.DoesNotContain("classes", vm.HeaderText);
            Assert.DoesNotContain("6", vm.UnmatchedHeader);
            Assert.Empty(vm.Unmatched);
        }
        finally { File.Delete(path); }
    }

    // ---- [DUMPEXP-MATCH-FAILED-EMPTY-2026-12-30] a live match that fails leaves the file loaded ----

    private sealed class FailingListDump(Exception fail) : StubDumpService
    {
        public override Task<EngineState> GetPointersAsync(CancellationToken ct = default)
            => Task.FromResult(new EngineState { ModuleName = "Game.exe" });

        public override Task<ObjectListResult> GetObjectListAsync(int offset, int limit, CancellationToken ct = default, bool includePath = false)
            => Task.FromException<ObjectListResult>(fail);
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]      // a disconnect: the pipe client cancels the request with no token
    public async Task Vm_load_whose_live_match_fails_keeps_the_files_rows_and_says_the_match_failed(bool dropped)
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            Exception fail = dropped ? new OperationCanceledException() : new IOException("pipe down");
            var vm = new DumpExplorerViewModel(new FailingListDump(fail), new NoopLogger(), new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);

            await vm.LoadFromPathAsync(path);

            Assert.True(vm.HasFile);
            Assert.Equal(6, vm.Unmatched.Count);
            Assert.DoesNotContain("Load failed", vm.StatusText);
            Assert.StartsWith("The file is loaded", vm.StatusText);
        }
        finally { File.Delete(path); }
    }

    [Fact]
    public async Task Vm_load_whose_identity_probe_fails_keeps_the_files_rows()
    {
        var path = await WriteTempAsync(SampleJsonl);
        try
        {
            var dump = LiveGameWithPlayer();
            dump.FailPointers = true;
            var vm = CreateVm(dump, new MockPlatformService(Path.GetTempPath()));
            vm.SetConnected(true);

            await vm.LoadFromPathAsync(path);

            Assert.Equal(6, vm.Unmatched.Count);
        }
        finally { File.Delete(path); }
    }
}
