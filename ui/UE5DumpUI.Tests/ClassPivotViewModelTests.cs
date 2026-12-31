using System.IO;
using System.Linq;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

public class ClassPivotViewModelTests : IDisposable
{
    private readonly string _tempDir;
    private readonly SnapshotStore _store;

    public ClassPivotViewModelTests()
    {
        _tempDir = Path.Combine(Path.GetTempPath(), $"UE5DumpPivotVm_{Guid.NewGuid():N}");
        Directory.CreateDirectory(_tempDir);
        _store = new SnapshotStore(new MockPlatformService(_tempDir));
        _store.SetActiveGame("G");
    }

    public void Dispose()
    {
        try { if (Directory.Exists(_tempDir)) Directory.Delete(_tempDir, recursive: true); }
        catch { /* best effort */ }
    }

    private static string IntHex(int v) =>
        string.Concat(BitConverter.GetBytes(v).Select(b => b.ToString("X2")));

    private static SnapshotCapturedObject Obj(int idx, string cls, string path,
        params (string name, int val)[] fields)
    {
        var o = new SnapshotCapturedObject
        {
            Index = idx, Addr = $"0x{0x1000 + idx:X}", Name = $"O_{idx}",
            ClassName = cls, OuterClassName = "World", Path = path,
        };
        foreach (var (name, val) in fields)
            o.Fields.Add(new SnapshotCapturedField { Name = name, Type = "IntProperty", Hex = IntHex(val), Offset = 0x10 });
        return o;
    }

    private async Task SeedInventoryAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "inv" }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            Obj(1, "BP_Item_C", "/G.M:L.Item_0", ("ItemID", 1), ("Quantity", 10)),
            Obj(2, "BP_Item_C", "/G.M:L.Item_1", ("ItemID", 1), ("Quantity", 20)),
            Obj(3, "BP_Item_C", "/G.M:L.Item_2", ("ItemID", 2), ("Quantity", 5)),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 3, 6, ct);
    }

    /// <summary>[CLASSPIVOT-DT-CONNECT-RACE] Connect, then let the snapshot-list refresh the connect starts, and the
    /// class load it ends with, settle. The refresh runs on the thread pool: a test that went straight on would race it,
    /// and if it landed after a DataTable was picked, its class reload would replace PendingLoad and, with a class still
    /// picked from a snapshot source, clear the table's fields.</summary>
    private static async Task ConnectAsync(ClassPivotViewModel vm, string peHash = "")
    {
        vm.SetEngineState(new EngineState { PeHash = peHash });
        await vm.PendingRefresh!;
        await SettleLoadsAsync(vm);
    }

    /// <summary>[R7-X1] Await until PendingLoad stops changing -- ClassPivotViewModel.SettleLoadsAsync's rule. A load
    /// can start the next one, so a fixed count of awaits races the chain.</summary>
    private static async Task SettleLoadsAsync(ClassPivotViewModel vm)
    {
        for (int i = 0; i < 8; i++)
        {
            var pending = vm.PendingLoad;
            if (pending == null) return;
            await pending;
            if (ReferenceEquals(pending, vm.PendingLoad)) return;
        }
    }

    private ClassPivotViewModel NewVm()
        => new ClassPivotViewModel(_store, new MockLoggingService());

    /// <summary>Thin decorator that counts the heavy list calls, delegating the
    /// rest to a real store — proves the per-snapshot cache avoids re-scanning.</summary>
    private sealed class CountingStore : ISnapshotStore
    {
        private readonly ISnapshotStore _inner;
        public int ClassCalls;
        public int FieldCalls;
        public bool FailList;
        public int ArrayPropsDelayMs;
        public CountingStore(ISnapshotStore inner) => _inner = inner;

        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long s, CancellationToken ct = default)
        { ClassCalls++; return _inner.ListPivotClassesAsync(s, ct); }
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long s, string c, CancellationToken ct = default)
        { FieldCalls++; return _inner.ListPivotFieldsAsync(s, c, ct); }

        public string DatabasePath => _inner.DatabasePath;
        public void SetActiveGame(string? p) => _inner.SetActiveGame(p);
        public Task<long> CreateSnapshotAsync(SnapshotMeta m, CancellationToken ct = default) => _inner.CreateSnapshotAsync(m, ct);
        public Task<int> WriteChunkAsync(long s, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => _inner.WriteChunkAsync(s, o, ct);
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => _inner.BeginCaptureSessionAsync(ct);
        public Task FinalizeSnapshotAsync(long s, int oc, int fc, CancellationToken ct = default) => _inner.FinalizeSnapshotAsync(s, oc, fc, ct);
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => FailList ? throw new IOException("database is locked") : _inner.ListSnapshotsAsync(ct);
        public Task DeleteSnapshotAsync(long s, bool reclaim = false, CancellationToken ct = default) => _inner.DeleteSnapshotAsync(s, reclaim, ct);
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => _inner.DeleteAllSnapshotsAsync(ct);
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => _inner.GetUsageAsync(ct);
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => _inner.DiffSnapshotsAsync(a, b, f, ct);
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => _inner.GroupMatchAsync(q, ct);
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => _inner.SpcQueryAsync(q, ct);
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => _inner.SpcGroupQueryAsync(q, ct);
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => _inner.DiscoverChangesAsync(q, ct);
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => _inner.PivotAsync(q, ct);
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default) => _inner.ListPivotArrayClassesAsync(s, ct);
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default) => _inner.ListPivotArrayFieldsAsync(s, c, ct);
        public async Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default)
        {
            await Task.Delay(ArrayPropsDelayMs, ct);
            return await _inner.ListPivotArrayPropsAsync(s, c, af, ct);
        }
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => _inner.PivotArrayAsync(q, ct);
        public Task<int> EnforceQuotaAsync(long b, CancellationToken ct = default) => _inner.EnforceQuotaAsync(b, ct);
        public HashSet<string> GetClassDenylist(DenylistScope scope) => _inner.GetClassDenylist(scope);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) => _inner.SetClassDenylist(scope, classes);
    }

    [Fact]
    public async Task ASnapshotListThatCannotBeRead_IsReported_AndDropsAnotherGamesList()
    {
        _store.SetActiveGame("A");
        await SeedInventoryAsync();
        var store = new CountingStore(_store);
        var log = new MockLoggingService();
        var vm = new ClassPivotViewModel(store, log);
        vm.SetEngineState(new EngineState { PeHash = "A" });
        await vm.PendingRefresh!;
        await SettleLoadsAsync(vm);
        Assert.Single(vm.Snapshots);
        vm.SelectedClass = vm.Classes.First();
        await SettleLoadsAsync(vm);
        Assert.NotEmpty(vm.Fields);

        // The same game: the list is still this game's, so it stays, and the error is shown.
        store.FailList = true;
        await vm.RefreshAsync();
        Assert.Contains("database is locked", vm.ErrorMessage);
        Assert.Single(vm.Snapshots);
        Assert.NotNull(vm.SelectedSnapshot);

        // Another game: the ids on screen name other snapshots in its database.
        vm.SetEngineState(new EngineState { PeHash = "B" });
        await vm.PendingRefresh!;
        Assert.Contains("database is locked", vm.ErrorMessage);
        Assert.Empty(vm.Snapshots);
        Assert.Null(vm.SelectedSnapshot);
        Assert.Empty(vm.DiscoverPicks);
        await SettleLoadsAsync(vm);
        Assert.Empty(vm.Classes);                // nor its classes and fields
        Assert.Null(vm.SelectedClass);
        Assert.Empty(vm.Fields);

        // A handoff does not call that "no snapshot captured".
        await vm.PivotForAsync("BP_Item_C", null);
        Assert.Contains("database is locked", vm.ErrorMessage);
        Assert.DoesNotContain("No snapshot captured", vm.StatusText);

        // And it recovers, the message included.
        store.FailList = false;
        vm.SetEngineState(new EngineState { PeHash = "A" });
        await vm.PendingRefresh!;
        Assert.Single(vm.Snapshots);
        Assert.Null(vm.ErrorMessage);
    }

    [Fact]
    public async Task ARefreshThatFindsNoSnapshot_LeavesADataTablesFieldsAlone()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First();
        await SettleLoadsAsync(vm);
        var field = vm.Fields.First();
        vm.SelectedSource = "DataTable";
        vm.Fields.Add(field);                    // stands for a row field of the picked table

        await _store.DeleteAllSnapshotsAsync(TestContext.Current.CancellationToken);
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);
        Assert.Empty(vm.Snapshots);
        Assert.Single(vm.Fields);

        vm.SelectedSource = "Snapshot";          // and the classes of the deleted snapshot go when it is left
        await SettleLoadsAsync(vm);
        Assert.Empty(vm.Classes);
    }

    [Fact]
    public async Task ClassList_IsCachedPerSnapshot_NotRescannedOnReselect()
    {
        await SeedInventoryAsync();
        var counting = new CountingStore(_store);
        var vm = new ClassPivotViewModel(counting, new MockLoggingService());
        await vm.RefreshAsync();
        await vm.PendingLoad!;            // first class load for the newest snapshot
        Assert.Equal(1, counting.ClassCalls);

        var snap = vm.SelectedSnapshot!;
        // Re-select the SAME snapshot (force the change handler) → cache hit, no scan.
        vm.SelectedSnapshot = null;
        vm.SelectedSnapshot = snap;
        if (vm.PendingLoad != null) await vm.PendingLoad;
        Assert.Equal(1, counting.ClassCalls);   // still 1 — served from cache
        Assert.Contains(vm.Classes, c => c.ClassName == "BP_Item_C");
    }

    // The class picker is a filter TextBox + ListBox (the AutoCompleteBox oscillated/froze; the
    // ComboBox dropped clicks). Typing the filter narrows the list by substring and must NOT hit
    // the DB. A filter that KEEPS the picked class preserves the selection (so a spurious
    // re-filter post-click can't wipe it); a filter that EXCLUDES it clears the selection.
    [Fact]
    public async Task ClassFilter_NarrowsClasses_NoDbHit_PreservesOrClearsSelection()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "two" }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            Obj(1, "BP_Item_C",  "/G.M:L.Item_0",  ("ItemID", 1)),
            Obj(2, "BP_Other_C", "/G.M:L.Other_0", ("Slot", 3)),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 2, 2, ct);

        var counting = new CountingStore(_store);
        var vm = new ClassPivotViewModel(counting, new MockLoggingService());
        await vm.RefreshAsync();
        await vm.PendingLoad!;   // classes loaded (BP_Item_C, BP_Other_C)
        Assert.Equal(2, vm.Classes.Count);

        // Pick a class → one field load.
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;
        int calls = counting.FieldCalls;
        Assert.Equal(1, calls);

        // Filter that KEEPS the picked class → narrows the list, selection PRESERVED, no new DB hit.
        vm.ClassFilter = "item";
        Assert.Single(vm.Classes);
        Assert.Equal("BP_Item_C", vm.Classes[0].ClassName);
        Assert.Equal("BP_Item_C", vm.SelectedClass?.ClassName);   // survived the filter → kept (no flicker)
        Assert.Equal(calls, counting.FieldCalls);                 // re-select was a cache hit — zero DB

        // Filter that EXCLUDES the picked class → selection cleared, still no DB hit.
        vm.ClassFilter = "other";
        Assert.Single(vm.Classes);
        Assert.Equal("BP_Other_C", vm.Classes[0].ClassName);
        Assert.Null(vm.SelectedClass);
        Assert.Equal(calls, counting.FieldCalls);

        // Clearing the filter restores the full list.
        vm.ClassFilter = "";
        Assert.Equal(2, vm.Classes.Count);
    }

    // Guards against a DB open storm: a SUPERSEDED-but-COMPLETED field load must still populate
    // the (immutable-keyed) cache, so re-selecting that class is a cache hit instead of
    // re-hitting the store. A supersession guard placed BEFORE the cache write would leave the
    // cache empty, and every re-fire would re-open the DB. Uses the GatedStore (its
    // ListPivotFields ignores ct, so a held load completes via SetResult even after it is
    // superseded — exactly the path that must be cached). The cache-hit apply is synchronous, so
    // a miss leaves Fields stale at the assert — deterministic, no delays.
    [Fact]
    public async Task FieldList_SupersededLoad_StillCaches_ReselectServesFromCache()
    {
        var store = new GatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.RefreshAsync();
        await vm.PendingLoad!;   // classes A, B

        var clsA = vm.Classes.First(c => c.ClassName == "A");
        var clsB = vm.Classes.First(c => c.ClassName == "B");

        // Select A (gated, in flight), then B — A becomes the superseded load.
        vm.SelectedClass = clsA;
        var loadA = vm.PendingLoad!;
        await WaitForGate(store, "A");
        vm.SelectedClass = clsB;
        var loadB = vm.PendingLoad!;
        await WaitForGate(store, "B");

        // Complete B (applied), then the SUPERSEDED A. With the cache written before the guard,
        // A's completed result is cached even though its UI apply is skipped.
        store.Gates["B"].SetResult(new[] { Field("BetaField") });
        await loadB;
        store.Gates["A"].SetResult(new[] { Field("AlphaField") });
        await loadA;
        Assert.Equal("BetaField", Assert.Single(vm.Fields).Name);   // A's stale apply was skipped

        // Re-select A: a synchronous CACHE HIT applies A's fields immediately. A cache MISS
        // → async (re)load would leave Fields still reading "BetaField" at this point.
        vm.SelectedClass = clsA;
        Assert.Equal("AlphaField", Assert.Single(vm.Fields).Name);
    }

    [Fact]
    public async Task Refresh_LoadsSnapshotsAndClasses()
    {
        await SeedInventoryAsync();
        var vm = NewVm();

        await vm.RefreshAsync();
        await vm.PendingLoad!;   // class load started by the snapshot selection

        Assert.NotNull(vm.SelectedSnapshot);
        Assert.Contains(vm.Classes, c => c.ClassName == "BP_Item_C");
    }

    [Fact]
    public async Task SelectClass_SuggestsKey_AndPreTicksValues()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;

        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;   // field load + key suggestion

        // ItemID is the best key (int, id-named, partitions 2<3) -> Field mode.
        Assert.Equal("Field", vm.SelectedKeyMode);
        Assert.Equal("ItemID", vm.SelectedKeyField);
        // Quantity is an interesting value field -> pre-ticked; the key is not.
        Assert.True(vm.Fields.First(f => f.Name == "Quantity").IsValue);
        Assert.False(vm.Fields.First(f => f.Name == "ItemID").IsValue);
    }

    [Fact]
    public async Task RunPivot_FieldMode_PopulatesGroups()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;

        Assert.True(vm.CanRunPivot);
        await vm.RunPivotCommand.ExecuteAsync(null);

        Assert.Equal(2, vm.Results.Count);
        var top = vm.Results[0];
        Assert.Equal("1", top.KeyValue);
        Assert.Equal(2, top.Count);
        Assert.Contains("Quantity=", top.ValuesDisplay);
    }

    [Fact]
    public async Task RunPivot_CompositeKey_TickedKeyField_GroupsByTuple()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;

        // Primary key = ItemID (auto-suggested Field mode). Additionally tick Quantity
        // as a key → composite (ItemID · Quantity), so each item row is its own group.
        vm.SelectedKeyMode  = "Field";
        vm.SelectedKeyField = "ItemID";
        vm.Fields.First(f => f.Name == "Quantity").IsKey = true;

        await vm.RunPivotCommand.ExecuteAsync(null);

        Assert.Equal(3, vm.Results.Count);
        Assert.Contains(vm.Results, r => r.KeyValue == "1 · 10");
        Assert.Contains(vm.Results, r => r.KeyValue == "1 · 20");
        Assert.Contains(vm.Results, r => r.KeyValue == "2 · 5");
    }

    // ---- [SNAPDIFF-SHADOWED-PROP] Class Pivot keys a shadowed property name by name AND offset ----
    //
    // Two properties of one name at different offsets must not be one picker entry: folding each instance's rows by
    // name (the last row wins, in no defined order) would make a value or a key either copy's. Each copy is its own
    // field, labelled with its offset in the picker and the results; a name used once keeps its bare label.

    private async Task<ClassPivotViewModel> ShadowedSectionVmAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "shadow" }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            PivotStoreTests.ShotSection(1, "/G.M:L.ShotA", 5),
            PivotStoreTests.ShotSection(2, "/G.M:L.ShotB", 6),
            PivotStoreTests.ShotSection(3, "/G.M:L.ShotC", 7),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 3, 9, ct);

        var vm = NewVm();
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "MovieSceneCinematicShotSection");
        await SettleLoadsAsync(vm);
        foreach (var f in vm.Fields) { f.IsValue = false; f.IsKey = false; }
        return vm;
    }

    [Fact]
    public async Task AShadowedName_IsOnePickerEntryPerCopy_LabelledWithItsOffset()
    {
        var vm = await ShadowedSectionVmAsync();

        // +196 = 0xC4, +296 = 0x128. RowIndex is used once, so its label is its bare name.
        Assert.Equal(new[] { "PrerollTime@+0xC4", "PrerollTime@+0x128", "RowIndex" }, vm.KeyFieldOptions);
    }

    [Fact]
    public async Task AShadowedName_PivotsEachCopyApart_UnderItsOwnLabel()
    {
        var vm = await ShadowedSectionVmAsync();

        // Key on the +196 copy (0 on every instance), project the +296 copy (5 / 6 / 7).
        vm.SelectedKeyMode  = "Field";
        vm.SelectedKeyField = "PrerollTime@+0xC4";
        vm.Fields.Single(f => f.Name == "PrerollTime" && f.DistinctCount == 3).IsValue = true;
        await vm.RunPivotCommand.ExecuteAsync(null);

        var row = Assert.Single(vm.Results);
        Assert.Equal("0", row.KeyValue);
        Assert.Equal(3, row.Count);
        Assert.Equal("PrerollTime@+0x128=⟨3: 5,6,7⟩", row.ValuesDisplay);
    }

    // ---- [PIVOT-HANDOFF-SHADOWED] a handoff names one copy of a shadowed name by its offset ----
    //
    // The picker lists each copy apart (Zed@+0x10 / @+0x20), so the handoffs -- right-click "Pivot this property"
    // (PivotForAsync) and discovery's "Use ->" -- must carry the offset too: the name alone ticks the FIRST copy,
    // whichever one the user picked.

    // ⚠ Not the PrerollTime fixture above: the field load pre-ticks fields by their NAME's interest score, so both
    // PrerollTime copies arrive ticked and no handoff can be seen choosing one. "Zed" scores nothing and is a float
    // (no key candidate, so the class opens in Identity mode): nothing is ticked until a handoff ticks it.
    private static SnapshotCapturedObject ZedHolder(int idx, int zedAt20)
    {
        var o = new SnapshotCapturedObject
        {
            Index = idx, Addr = $"0x{0x3000 + idx:X}", Name = $"Holder{idx}", ClassName = "ShadowHolder",
            OuterClassName = "World", Path = $"/G.M:L.Holder_{idx}",
        };
        o.Fields.Add(new SnapshotCapturedField { Name = "Zed", Type = "FloatProperty", Hex = IntHex(0), Offset = 0x10 });
        o.Fields.Add(new SnapshotCapturedField { Name = "Zed", Type = "FloatProperty", Hex = IntHex(zedAt20), Offset = 0x20 });
        return o;
    }

    private static string[] TickedCopies(ClassPivotViewModel vm, string name)
        => vm.Fields.Where(f => f.Name == name && f.IsValue).Select(f => f.Label).ToArray();

    private async Task SeedZedHoldersAsync(string label, params int[] zedAt20)
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = label }, ct);
        await _store.WriteChunkAsync(id, zedAt20.Select((v, i) => ZedHolder(i + 1, v)).ToArray(), ct);
        await _store.FinalizeSnapshotAsync(id, zedAt20.Length, zedAt20.Length * 2, ct);
    }

    [Fact]
    public async Task PivotForAsync_WithAnOffset_TicksTheCopyAtThatOffset()
    {
        await SeedZedHoldersAsync("shadow", 5, 6, 7);
        var vm = NewVm();

        await vm.PivotForAsync("ShadowHolder", "Zed", 0x20);

        Assert.Equal(new[] { "Zed@+0x20" }, TickedCopies(vm, "Zed"));
        Assert.Contains("Zed@+0x20", vm.StatusText);   // "Ready" names the copy it ticked
    }

    [Fact]
    public async Task PivotForAsync_WithNoOffset_StillTicksTheFirstCopy()
    {
        // The control, and the fixture's own: nothing arrives pre-ticked, and a source with no offset still
        // matches by name alone.
        await SeedZedHoldersAsync("shadow", 5, 6, 7);
        var vm = NewVm();

        await vm.PivotForAsync("ShadowHolder", "Zed");

        Assert.Equal(new[] { "Zed@+0x10" }, TickedCopies(vm, "Zed"));
    }

    [Fact]
    public async Task UseDiscoverCandidate_WithAnOffset_TicksTheCopyAtThatOffset()
    {
        await SeedZedHoldersAsync("shadow", 5, 6, 7);
        var vm = NewVm();
        await vm.RefreshAsync();

        await vm.UseDiscoverCandidateAsync(new DiscoveryCandidate { ClassName = "ShadowHolder", PropName = "Zed", PropOffset = 0x20 });

        Assert.Equal(new[] { "Zed@+0x20" }, TickedCopies(vm, "Zed"));
        Assert.NotEmpty(vm.Results);
        Assert.All(vm.Results, r => Assert.StartsWith("Zed@+0x20=", r.ValuesDisplay, StringComparison.Ordinal));
    }

    [Fact]
    public async Task Discover_OnAShadowedName_CarriesTheOffsetOfTheCopyThatChanged()
    {
        // Only the +0x20 copy moves between the two captures; "Use ->" on the candidate must reach that copy.
        await SeedZedHoldersAsync("before", 5);
        await SeedZedHoldersAsync("after", 9);
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);

        var cand = Assert.Single(vm.DiscoverResults, c => c.PropName == "Zed");
        Assert.Equal(0x20, cand.PropOffset);

        await vm.UseDiscoverCandidateAsync(cand);
        Assert.Equal(new[] { "Zed@+0x20" }, TickedCopies(vm, "Zed"));
    }

    [Fact]
    public void OpenInLiveWalker_RaisesNavigate()
    {
        var vm = NewVm();
        string? nav = null;
        vm.NavigateToInstance += a => nav = a;

        vm.OpenInLiveWalkerCommand.Execute(new PivotResultRow { ObjAddr = "0x7FF600001234" });
        Assert.Equal("0x7FF600001234", nav);

        nav = null;
        vm.OpenInLiveWalkerCommand.Execute(new PivotResultRow { ObjAddr = "" });
        Assert.Null(nav);
    }

    // ---- Concurrency guard: a stale field-load must not clobber the latest ----

    // ISnapshotStore stub whose ListPivotFieldsAsync is gated per class so a test
    // can complete an earlier (superseded) load AFTER a later one.
    private sealed class GatedStore : ISnapshotStore
    {
        // Concurrent because the VM invokes the store off the UI thread
        // (Task.Run), so gates are created on a thread-pool thread.
        public readonly System.Collections.Concurrent.ConcurrentDictionary<string, TaskCompletionSource<IReadOnlyList<PivotFieldInfo>>> Gates = new();

        public string DatabasePath => "";
        public void SetActiveGame(string? peHash) { }
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<SnapshotMeta>>(new[] { new SnapshotMeta { Id = 1, Label = "s" } });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long snapshotId, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[]
            {
                new PivotClassInfo { ClassName = "A", InstanceCount = 2 },
                new PivotClassInfo { ClassName = "B", InstanceCount = 2 },
            });
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long snapshotId, string className, CancellationToken ct = default)
        {
            var tcs = new TaskCompletionSource<IReadOnlyList<PivotFieldInfo>>();
            Gates[className] = tcs;
            return tcs.Task;
        }

        public Task<long> CreateSnapshotAsync(SnapshotMeta meta, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> WriteChunkAsync(long id, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task FinalizeSnapshotAsync(long id, int oc, int fc, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteSnapshotAsync(long id, bool reclaim = false, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> EnforceQuotaAsync(long bytes, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();

        // Per-game, per-tab class denylist. The gated-class pivot test fleet
        // exercises the picker filter via Pivot scope, so back it with a real set.
        public readonly HashSet<string> PivotDenylist = new(StringComparer.Ordinal);
        public HashSet<string> GetClassDenylist(DenylistScope scope) =>
            scope == DenylistScope.Pivot
                ? new HashSet<string>(PivotDenylist, StringComparer.Ordinal)
                : new HashSet<string>(StringComparer.Ordinal);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes)
        {
            if (scope != DenylistScope.Pivot) return;
            PivotDenylist.Clear();
            foreach (var c in classes) PivotDenylist.Add(c);
        }
    }

    private static PivotFieldInfo Field(string name)
        => new() { Name = name, DeclaredType = "IntProperty", DistinctCount = 1, InstanceCount = 2 };

    // ---- DataTable-native (zero-config) pivot source ----

    /// <summary>Fake dump service serving one DataTable list + a 2-row walk.</summary>
    private sealed class DtDumpService : StubDumpService
    {
        public override Task<FindInstancesResult> FindInstancesAsync(
            string className, bool exactMatch = false, int limit = 500, bool newestFirst = false, string nameFilter = "", IReadOnlyList<string>? excludeClasses = null, CancellationToken ct = default)
            => Task.FromResult(new FindInstancesResult
            {
                Instances = new()
                {
                    new InstanceResult { Name = "DT_Items", Address = "0xDA7A", ClassName = "DataTable" },
                    // A non-DataTable instance must be filtered out by the VM.
                    new InstanceResult { Name = "SomeActor", Address = "0xBEEF", ClassName = "Actor" },
                },
            });

        public override Task<DataTableWalkResult> WalkDataTableRowsAsync(
            string addr, int offset = 0, int limit = 64, CancellationToken ct = default)
            => Task.FromResult(new DataTableWalkResult
            {
                RowCount = 2, RowStructName = "FItemRow",
                Rows = new()
                {
                    new DataTableRowInfo { RowName = "Sword", DataAddr = "0x1000",
                        Fields = new() { new LiveFieldValue { Name = "Damage", TypeName = "IntProperty", TypedValue = "50" } } },
                    new DataTableRowInfo { RowName = "Shield", DataAddr = "0x2000",
                        Fields = new() { new LiveFieldValue { Name = "Damage", TypeName = "IntProperty", TypedValue = "0" } } },
                },
            });
    }

    // ---- [CLASSPIVOT-DT-STARTUP-LOG] the DataTable source restored at start-up, before any connection ----

    /// <summary>What the pipe does before Connect: every call throws.</summary>
    private sealed class DisconnectedDump : StubDumpService
    {
        public int FindCalls;
        public override Task<FindInstancesResult> FindInstancesAsync(
            string className, bool exactMatch = false, int limit = 500, bool newestFirst = false, string nameFilter = "", IReadOnlyList<string>? excludeClasses = null, CancellationToken ct = default)
        {
            FindCalls++;
            throw new InvalidOperationException("Pipe not connected");
        }
    }

    [Fact]
    public async Task DataTableSource_RestoredBeforeConnect_AsksNothing_AndShowsNoError()
    {
        // The window restores the last source from the UI options before any game is connected. Choosing "DataTable"
        // then must not list DataTables over a pipe that is not there, nor write the failure to the log and the error
        // line.
        var dump = new DisconnectedDump();
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, dump);

        vm.SelectedSource = "DataTable";
        if (vm.PendingLoad is { } load) await load;

        Assert.Equal(0, dump.FindCalls);
        Assert.Null(vm.ErrorMessage);
    }

    [Fact]
    public async Task DataTableSource_AfterADisconnect_AsksNothing()
    {
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DisconnectedDump());
        await ConnectAsync(vm);
        vm.ClearOnDisconnect();

        vm.SelectedSource = "DataTable";
        if (vm.PendingLoad is { } load) await load;

        Assert.Null(vm.ErrorMessage);
    }

    // ---- [W1-DT-TRUNC] the DataTable Run keeps the truncation notice its load printed ----

    private sealed class TruncatedDtDumpService : StubDumpService
    {
        public override Task<FindInstancesResult> FindInstancesAsync(
            string className, bool exactMatch = false, int limit = 500, bool newestFirst = false, string nameFilter = "", IReadOnlyList<string>? excludeClasses = null, CancellationToken ct = default)
            => Task.FromResult(new FindInstancesResult
            {
                Instances = new() { new InstanceResult { Name = "DT_Big", Address = "0xDA7A", ClassName = "DataTable" } },
            });

        public override Task<DataTableWalkResult> WalkDataTableRowsAsync(
            string addr, int offset = 0, int limit = 64, CancellationToken ct = default)
            => Task.FromResult(new DataTableWalkResult
            {
                RowCount = 500, RowStructName = "FItemRow",   // the table holds 500; the page fetched 2
                Rows = new()
                {
                    new DataTableRowInfo { RowName = "Sword", DataAddr = "0x1000",
                        Fields = new() { new LiveFieldValue { Name = "Damage", TypeName = "IntProperty", TypedValue = "50" } } },
                    new DataTableRowInfo { RowName = "Shield", DataAddr = "0x2000",
                        Fields = new() { new LiveFieldValue { Name = "Damage", TypeName = "IntProperty", TypedValue = "0" } } },
                },
            });
    }

    [Fact]
    public async Task DataTableRun_KeepsTheTruncationNotice_ItsLoadPrinted()
    {
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new TruncatedDtDumpService());
        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";
        await vm.PendingLoad!;
        vm.SelectedDataTable = vm.DataTables[0];
        await vm.PendingLoad!;
        Assert.Contains("showing 2 of 500", vm.StatusText);   // the load says so...

        await vm.RunPivotCommand.ExecuteAsync(null);

        Assert.Contains("showing 2 of 500", vm.StatusText);   // ...and the Run does not overwrite it
    }

    // ---- [P5-PIVOT-FETCHCAP] two caps, two sentences ----

    private static PivotResult Res(int groups, int instances, bool groupCap, int fetchCap)
        => new() { GroupCount = groups, InstanceCount = instances, Truncated = groupCap, FetchCap = fetchCap };

    [Fact]
    public void PivotRunStatus_GroupCapAlone_KeepsItsSentence_AndExactCounts()
    {
        // The control: the group cap is the top N of a COMPLETE input, every count exact. Green both ways.
        var s = ClassPivotViewModel.PivotRunStatus(Res(5_000, 80_000, groupCap: true, fetchCap: 0),
                                                   5_000, "groups", "instances", "identity");
        Assert.Equal("5,000 groups (capped at 5,000) from 80,000 instances · identity", s);
    }

    [Fact]
    public void PivotRunStatus_FetchCap_SaysPrefix_AndStopsCallingTheCountsTotals()
    {
        var s = ClassPivotViewModel.PivotRunStatus(Res(812, 204_800, groupCap: false, fetchCap: 2_000_000),
                                                   5_000, "groups", "instances", "identity");
        Assert.StartsWith("≥ 812 groups", s);
        Assert.Contains("from ≥ 204,800 instances", s);
        Assert.Contains("2,000,000-row fetch cap", s);
        Assert.Contains("not totals", s);
        Assert.Contains("tick only the fields you need", s);
        Assert.DoesNotContain("capped at 5,000", s);   // the GROUP cap did not fire
    }

    [Fact]
    public void PivotRunStatus_BothCaps_ShowBothSentences()
    {
        var s = ClassPivotViewModel.PivotRunStatus(Res(5_000, 2_000_000, groupCap: true, fetchCap: 2_000_000),
                                                   5_000, "groups", "instances", "identity");
        Assert.Contains("capped at 5,000", s);
        Assert.Contains("2,000,000-row fetch cap", s);
    }

    [Fact]
    public async Task DataTableSource_ListsTables_FiltersNonDataTables()
    {
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());

        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";   // empty list → triggers a DataTable refresh
        await vm.PendingLoad!;

        // The Actor instance is filtered; only the DataTable remains.
        Assert.Equal("DT_Items", Assert.Single(vm.DataTables).Name);
        Assert.True(vm.IsDataTableSource);
        Assert.False(vm.IsSnapshotSource);
    }

    [Fact]
    public async Task DataTableSource_SelectTable_LoadsFields_AndRunProjectsRows()
    {
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";
        await vm.PendingLoad!;

        vm.SelectedDataTable = vm.DataTables[0];
        await vm.PendingLoad!;            // walk DataTable → field picker + cached rows

        Assert.Contains(vm.Fields, f => f.Name == "Damage");
        Assert.True(vm.CanRunPivot);

        await vm.RunPivotCommand.ExecuteAsync(null);

        // One row per DataTable row, keyed by RowName, no collisions.
        Assert.Equal(2, vm.Results.Count);
        Assert.Equal(new[] { "Sword", "Shield" }, vm.Results.Select(r => r.KeyValue));
        Assert.All(vm.Results, r => Assert.Equal(1, r.Count));
        Assert.Contains("Damage=50", vm.Results[0].ValuesDisplay);
        Assert.Equal("0x1000", vm.Results[0].ObjAddr);   // CE handoff = row struct addr
    }

    /// <summary>DataTable walk gated per address so a test can complete a stale
    /// (superseded) walk AFTER the selection was cleared.</summary>
    private sealed class GatedDtDumpService : StubDumpService
    {
        public readonly System.Collections.Concurrent.ConcurrentDictionary<string, TaskCompletionSource<DataTableWalkResult>> Gates = new();

        public override Task<FindInstancesResult> FindInstancesAsync(
            string className, bool exactMatch = false, int limit = 500, bool newestFirst = false, string nameFilter = "", IReadOnlyList<string>? excludeClasses = null, CancellationToken ct = default)
            => Task.FromResult(new FindInstancesResult
            {
                Instances = new()
                {
                    new InstanceResult { Name = "DT_A", Address = "0xA", ClassName = "DataTable" },
                    new InstanceResult { Name = "DT_B", Address = "0xB", ClassName = "DataTable" },
                },
            });

        public override Task<DataTableWalkResult> WalkDataTableRowsAsync(
            string addr, int offset = 0, int limit = 64, CancellationToken ct = default)
        {
            var tcs = new TaskCompletionSource<DataTableWalkResult>();
            Gates[addr] = tcs;
            return tcs.Task;
        }
    }

    [Fact]
    public async Task DataTableSource_NullSelection_SupersedesInflightWalk()
    {
        // LoadDataTableFieldsAsync bumps the field-load guard at entry, before the
        // null-selection early-return, so the null path supersedes the in-flight walk:
        // bumped after it, a slow walk for the previously-selected DataTable could
        // complete and repopulate Fields after the selection was cleared.
        var dump = new GatedDtDumpService();
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, dump);
        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";
        await vm.PendingLoad!;   // FindInstances → DataTables populated

        // Select A → gated walk begins (genuinely in flight).
        vm.SelectedDataTable = vm.DataTables.First(d => d.Name == "DT_A");
        var loadA = vm.PendingLoad!;
        await WaitForDtGate(dump, "0xA");

        // Clear the selection → entry-bumped guard supersedes A's walk.
        vm.SelectedDataTable = null;
        if (vm.PendingLoad != null) await vm.PendingLoad;

        // Let the stale A walk finish — it must bail and NOT repopulate Fields.
        dump.Gates["0xA"].SetResult(new DataTableWalkResult
        {
            RowCount = 1, RowStructName = "FRow",
            Rows = new()
            {
                new DataTableRowInfo { RowName = "Stale", DataAddr = "0x1",
                    Fields = new() { new LiveFieldValue { Name = "StaleField", TypeName = "IntProperty", TypedValue = "1" } } },
            },
        });
        await loadA;

        Assert.Empty(vm.Fields);   // stale walk bailed on the entry-bumped guard
    }

    private static async Task WaitForDtGate(GatedDtDumpService dump, string addr)
    {
        for (int i = 0; i < 400 && !dump.Gates.ContainsKey(addr); i++)
            await Task.Delay(5, TestContext.Current.CancellationToken);
    }

    // ---- right-click "Pivot this property" handoff ----

    [Fact]
    public async Task PivotForAsync_SelectsClass_AndTicksProperty()
    {
        await SeedInventoryAsync();
        var vm = NewVm();

        await vm.PivotForAsync("BP_Item_C", "Quantity");

        Assert.Equal("Snapshot", vm.SelectedSource);
        Assert.Equal("BP_Item_C", vm.SelectedClass?.ClassName);
        // ItemID is the auto-suggested key; the handed-off Quantity becomes a value.
        Assert.True(vm.Fields.First(f => f.Name == "Quantity").IsValue);
    }

    [Fact]
    public async Task PivotForAsync_UnknownClass_ReportsAndDoesNotThrow()
    {
        await SeedInventoryAsync();
        var vm = NewVm();

        await vm.PivotForAsync("DoesNotExist", "Whatever");

        Assert.Null(vm.SelectedClass);
        Assert.Contains("not in the selected snapshot", vm.StatusText);
    }

    [Fact]
    public async Task PivotForAsync_UnpivotableProperty_SaysSo_NotReady()
    {
        // The shared helper ticks nothing for a prop that is not a captured numeric field (right-click hands off
        // ANY field: an object, a string, an array), so "Ready" would read like the handoff had worked -- and Run
        // would then pivot the unrelated pre-ticked fields.
        await SeedInventoryAsync();
        var vm = NewVm();

        await vm.PivotForAsync("BP_Item_C", "NotACapturedField");

        Assert.Equal("BP_Item_C", vm.SelectedClass?.ClassName);
        Assert.DoesNotContain("Ready", vm.StatusText);
        Assert.Contains("not a pivotable field", vm.StatusText);
    }

    // ---- a handoff into Identity mode, and onto a struct array ----

    // A class with no good key: no field scores >= 0.5 as one, so the field load opens it in Identity mode with
    // the key picker on its alphabetically FIRST field -- a field that then plays no part in grouping.
    private async Task SeedKeylessClassAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "loot" }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            Obj(1, "BP_Loot_C", "/G.M:L.Loot_0", ("Amount", 5), ("Level", 1)),
            Obj(2, "BP_Loot_C", "/G.M:L.Loot_1", ("Amount", 6), ("Level", 1)),
            Obj(3, "BP_Loot_C", "/G.M:L.Loot_2", ("Amount", 7), ("Level", 1)),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 3, 6, ct);
    }

    [Fact]
    public async Task AKeylessClass_OpensInIdentityMode_KeyedOnItsFirstField()
    {
        // The control -- and the precondition of the next test, kept apart so a fixture
        // that stopped reaching Identity mode fails HERE instead of letting the next test pass for free.
        await SeedKeylessClassAsync();
        var vm = NewVm();

        await vm.PivotForAsync("BP_Loot_C", "");

        Assert.Equal("Identity (object path)", vm.SelectedKeyMode);
        Assert.Equal("Amount", vm.SelectedKeyField);
    }

    [Fact]
    public async Task PivotForAsync_InIdentityMode_TicksAPropThatHappensToBeTheKeyPick()
    {
        // In Identity mode the key picker's field groups nothing, so the handoff must still tick it: skipped under
        // a "Ready", the pivot would leave the handed-off prop out entirely.
        await SeedKeylessClassAsync();
        var vm = NewVm();

        await vm.PivotForAsync("BP_Loot_C", "Amount");

        Assert.True(vm.Fields.First(f => f.Name == "Amount").IsValue);
    }

    [Fact]
    public async Task PivotForAsync_StructArrayField_PointsAtTheSnapshotArraySource()
    {
        // "Only captured numeric fields can be pivoted" is false for a captured struct array: it pivots under
        // the Snapshot Array source, which the scalar field list never shows.
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "ps" }, ct);
        var ps = Obj(9, "PlayerState", "/G.M:L.PlayerState_0", ("Gold", 100));
        var arr = new SnapshotCapturedArray { Field = "Cargo" };
        arr.Elements.Add(MakeSlot(0, "Fuel", 100));
        ps.Arrays.Add(arr);
        await _store.WriteChunkAsync(id, new[] { ps }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
        var vm = NewVm();

        await vm.PivotForAsync("PlayerState", "Cargo");

        Assert.DoesNotContain("Ready", vm.StatusText);
        Assert.Contains("Snapshot Array", vm.StatusText);
    }

    // ---- two more routes into the struct-array redirect ----

    private async Task SeedCargoAsync(string cls, bool withScalar)
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "cargo" }, ct);
        var o = withScalar ? Obj(9, cls, $"/G.M:L.{cls}_0", ("Gold", 100)) : Obj(9, cls, $"/G.M:L.{cls}_0");
        var arr = new SnapshotCapturedArray { Field = "Cargo" };
        arr.Elements.Add(MakeSlot(0, "Fuel", 100));
        o.Arrays.Add(arr);
        await _store.WriteChunkAsync(id, new[] { o }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
    }

    [Fact]
    public async Task PivotForAsync_AStructArrayElementHandoff_PointsAtItsArray()
    {
        // Value Search hands off a struct-array inner value by its display name ("Cargo[0].Fuel", Radar's
        // FieldDisplayName), which matches no array by name -- a name-only match would say "not a pivotable field".
        await SeedCargoAsync("PlayerState", withScalar: true);
        var vm = NewVm();

        await vm.PivotForAsync("PlayerState", "Cargo[0].Fuel");

        Assert.Contains("Snapshot Array", vm.StatusText);
        Assert.Contains("PlayerState → Cargo", vm.StatusText);
    }

    [Fact]
    public async Task PivotForAsync_AClassWithOnlyStructArrays_IsNotCalledMissing()
    {
        // No scalar field means no row in the class list, so the class list alone would say the class "is not in
        // the selected snapshot" -- while its array pivots under Snapshot Array.
        await SeedCargoAsync("CargoHold", withScalar: false);
        var vm = NewVm();

        await vm.PivotForAsync("CargoHold", "Cargo");

        Assert.DoesNotContain("not in the selected snapshot", vm.StatusText);
        Assert.Contains("Snapshot Array", vm.StatusText);
    }

    // ---- the arrays-only branch follows the handed-off prop ----

    private async Task SeedHoldAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "hold" }, ct);
        var o = Obj(9, "CargoHold", "/G.M:L.CargoHold_0");
        foreach (var field in new[] { "Ammo", "Cargo" })   // the store lists arrays by name: Ammo first
        {
            var arr = new SnapshotCapturedArray { Field = field };
            arr.Elements.Add(MakeSlot(0, "Quantity", 100));
            o.Arrays.Add(arr);
        }
        await _store.WriteChunkAsync(id, new[] { o }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
    }

    [Fact]
    public async Task PivotForAsync_ArraysOnlyClass_NamesTheHandedOffArray_NotTheFirst()
    {
        // Value Search hands off ("CargoHold", "Cargo[3].Quantity"). Naming the first array by name, "Ammo",
        // would send the user to the wrong one.
        await SeedHoldAsync();
        var vm = NewVm();

        await vm.PivotForAsync("CargoHold", "Cargo[3].Quantity");

        Assert.Contains("CargoHold → Cargo)", vm.StatusText);
        Assert.DoesNotContain("Ammo", vm.StatusText);
    }

    [Fact]
    public async Task PivotForAsync_ArraysOnlyClass_APropThatIsNoArray_IsCalledNotPivotable()
    {
        // A handed-off scalar that was never captured is told that it is not pivotable itself, not handed the same
        // "pivot them" line.
        await SeedHoldAsync();
        var vm = NewVm();

        await vm.PivotForAsync("CargoHold", "Gold");

        Assert.Contains("'Gold' is not a pivotable field of CargoHold", vm.StatusText);
        Assert.Contains("Snapshot Array", vm.StatusText);   // ...and the class's arrays are still pointed at
    }

    // ---- change-driven discovery (the automatic front-door) ----

    // Seed a before/after pair on one PlayerState: Gold drops, Level is constant.
    private async Task SeedBeforeAfterAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long s1 = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "before" }, ct);
        await _store.WriteChunkAsync(s1, new[]
        {
            Obj(1, "PlayerState", "/G.M:L.PlayerState_0", ("Gold", 100), ("Level", 5)),
        }, ct);
        await _store.FinalizeSnapshotAsync(s1, 1, 2, ct);

        long s2 = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "after" }, ct);
        await _store.WriteChunkAsync(s2, new[]
        {
            Obj(1, "PlayerState", "/G.M:L.PlayerState_0", ("Gold", 50), ("Level", 5)),
        }, ct);
        await _store.FinalizeSnapshotAsync(s2, 1, 2, ct);
    }

    [Fact]
    public async Task RunDiscover_SurfacesChangedTarget_DropsConstant()
    {
        await SeedBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();            // loads snapshots + sets From/To defaults
        Assert.True(vm.CanDiscover);        // two distinct snapshots

        await vm.RunDiscoverCommand.ExecuteAsync(null);

        Assert.Contains(vm.DiscoverResults, c => c.PropName == "Gold");
        Assert.DoesNotContain(vm.DiscoverResults, c => c.PropName == "Level");
    }

    [Fact]
    public async Task UseDiscoverCandidate_PivotsTheChosenTarget()
    {
        await SeedBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        var gold = vm.DiscoverResults.First(c => c.PropName == "Gold");

        await vm.UseDiscoverCandidateAsync(gold);

        Assert.Equal("Snapshot", vm.SelectedSource);
        Assert.Equal("PlayerState", vm.SelectedClass?.ClassName);
        Assert.True(vm.Fields.First(f => f.Name == "Gold").IsValue);
        Assert.NotEmpty(vm.Results);        // pivot auto-ran on the chosen target
    }

    // ---- [W1-DISCOVER-ARRAY] "Use →" on a struct-array element candidate ----
    //
    // Discovery ranks struct-array elements ("Cargo[1].Quantity") beside scalars, but "Use →" looked
    // the rendered name up in the SCALAR field list, which never holds an array row. Both lookups came
    // back null with no branch that said so, and the pivot ran on 0-3 unrelated pre-ticked fields under
    // a status line that read like success.

    /// <summary>One PlayerState with a constant scalar (so the class IS in the scalar list, as in the
    /// recorded case), a "Bags" array that sorts FIRST (so it is the load's auto-pick), and the "Cargo"
    /// array whose second element holds <paramref name="oreQty"/>.</summary>
    private static SnapshotCapturedObject CargoOwner(int oreQty)
    {
        var ps = new SnapshotCapturedObject
        {
            Index = 9, Addr = "0x9000", Name = "PS_9", ClassName = "PlayerState",
            OuterClassName = "World", Path = "/G.M:L.PlayerState_0",
        };
        ps.Fields.Add(new SnapshotCapturedField { Name = "Level", Type = "IntProperty", Hex = IntHex(5), Offset = 0x10 });
        var bags = new SnapshotCapturedArray { Field = "Bags" };
        bags.Elements.Add(MakeSlot(0, "Pouch", 1));
        ps.Arrays.Add(bags);
        var cargo = new SnapshotCapturedArray { Field = "Cargo" };
        cargo.Elements.Add(MakeSlot(0, "Fuel", 100));
        cargo.Elements.Add(MakeSlot(1, "Ore", oreQty));
        ps.Arrays.Add(cargo);
        return ps;
    }

    private async Task SeedCargoBeforeAfterAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long s1 = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "before" }, ct);
        await _store.WriteChunkAsync(s1, new[] { CargoOwner(50) }, ct);
        await _store.FinalizeSnapshotAsync(s1, 1, 4, ct);
        long s2 = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "after" }, ct);
        await _store.WriteChunkAsync(s2, new[] { CargoOwner(40) }, ct);
        await _store.FinalizeSnapshotAsync(s2, 1, 4, ct);
    }

    [Fact]
    public async Task UseDiscoverCandidate_OnAStructArrayElement_PivotsItThroughTheArraySource()
    {
        await SeedCargoBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        var cand = vm.DiscoverResults.First(c => c.PropName == "Cargo[1].Quantity");

        await vm.UseDiscoverCandidateAsync(cand);

        Assert.Equal("Snapshot Array", vm.SelectedSource);
        Assert.Equal("Cargo", vm.SelectedArrayField?.ArrayField);   // the candidate's array, not the auto-pick
        Assert.True(vm.Fields.First(f => f.Name == "Quantity").IsValue);
        Assert.Contains(vm.Results, r => r.KeyValue == "Ore");       // the element that changed
    }

    [Fact]
    public async Task UseDiscoverCandidate_WithAPropNotInTheClass_SaysSoAndRunsNothing()
    {
        // The scalar twin: a lookup that finds nothing must not run a pivot of the pre-ticked fields.
        await SeedBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();

        await vm.UseDiscoverCandidateAsync(new DiscoveryCandidate { ClassName = "PlayerState", PropName = "Ghost" });

        Assert.Empty(vm.Results);
        Assert.Contains("Ghost", vm.StatusText);
    }

    [Fact]
    public async Task UseDiscoverCandidate_OnAnArrayNotInTheSnapshot_SaysSoAndRunsNothing()
    {
        await SeedCargoBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();

        await vm.UseDiscoverCandidateAsync(new DiscoveryCandidate
            { ClassName = "PlayerState", PropName = "Nope[0].Quantity", ArrayField = "Nope", InnerProp = "Quantity" });

        Assert.Empty(vm.Results);
        Assert.Contains("Array 'Nope'", vm.StatusText);
    }

    [Fact]
    public async Task UseDiscoverCandidate_OnAnInnerPropNotCaptured_SaysSoAndRunsNothing()
    {
        await SeedCargoBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();

        await vm.UseDiscoverCandidateAsync(new DiscoveryCandidate
            { ClassName = "PlayerState", PropName = "Cargo[0].Ghost", ArrayField = "Cargo", InnerProp = "Ghost" });

        Assert.Empty(vm.Results);
        Assert.Contains("Cargo[0].Ghost", vm.StatusText);
    }

    [Fact]
    public async Task CanDiscover_RequiresTwoDistinctSnapshots()
    {
        var ct = TestContext.Current.CancellationToken;
        long s1 = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "only" }, ct);
        await _store.WriteChunkAsync(s1, new[]
        {
            Obj(1, "PlayerState", "/G.M:L.PlayerState_0", ("Gold", 100)),
        }, ct);
        await _store.FinalizeSnapshotAsync(s1, 1, 1, ct);

        var vm = NewVm();
        await vm.RefreshAsync();
        // Only one snapshot → From and To resolve to the same → discovery disabled.
        Assert.False(vm.CanDiscover);
    }

    // ---- Snapshot Array source (inner-key pivot) ----

    private async Task SeedCargoAsync()
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "cargo" }, ct);
        var ps = new SnapshotCapturedObject
        {
            Index = 9, Addr = "0x9000", Name = "PS_9", ClassName = "PlayerState",
            OuterClassName = "World", Path = "/G.M:L.PlayerState_0",
        };
        var arr = new SnapshotCapturedArray { Field = "Cargo" };
        arr.Elements.Add(MakeSlot(0, "Fuel", 100));
        arr.Elements.Add(MakeSlot(1, "Ore", 50));
        ps.Arrays.Add(arr);
        await _store.WriteChunkAsync(id, new[] { ps }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
    }

    private static SnapshotCapturedArrayElement MakeSlot(int i, string item, int qty)
    {
        var el = new SnapshotCapturedArrayElement { Index = i, KeyName = "ItemID", KeyValue = item };
        el.Fields.Add(new SnapshotCapturedField { Name = "Quantity", Type = "IntProperty", Hex = IntHex(qty), Offset = 0x8 });
        return el;
    }

    [Fact]
    public async Task ArraySource_LoadsArrayClassFieldsProps_AndPivots()
    {
        await SeedCargoAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;

        vm.SelectedSource = "Snapshot Array";   // reloads class list to array classes
        await vm.PendingLoad!;
        Assert.True(vm.IsArraySource);
        Assert.Contains(vm.Classes, c => c.ClassName == "PlayerState");

        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "PlayerState");
        // [R7-X1] Not two fixed awaits: the array-field load clears SelectedArrayField (which can start a props load)
        // and then auto-selects one (which starts another), so how often PendingLoad is replaced, and when, is not
        // fixed. Under full-suite load a second await can catch the finished FIRST task and run the assertions below
        // before the props arrive. Settle the way the VM's own SettleLoadsAsync does.
        await SettleLoadsAsync(vm);

        var cargo = Assert.Single(vm.ArrayFields);
        Assert.Equal("Cargo", cargo.ArrayField);
        Assert.Equal("ItemID", cargo.InnerKeyName);
        Assert.NotNull(vm.SelectedArrayField);
        Assert.Contains(vm.Fields, f => f.Name == "Quantity");
        Assert.True(vm.CanRunPivot);

        await vm.RunPivotCommand.ExecuteAsync(null);

        // Grouped by inner-key value (ItemID): Fuel + Ore.
        Assert.Equal(2, vm.Results.Count);
        Assert.Contains(vm.Results, r => r.KeyValue == "Fuel");
        Assert.Contains(vm.Results, r => r.KeyValue == "Ore");
    }

    /// <summary>[KEYWORD-BOX-VIEW-KEEP] A result-filter edit that shows the same rows (a space)
    /// must not re-set the grid -- that throws it to its first row and drops the pick.</summary>
    [Fact]
    public async Task ResultFilter_same_rows_keep_the_list_and_the_selection()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;
        await vm.RunPivotCommand.ExecuteAsync(null);
        Assert.True(vm.Results.Count > 1);
        vm.SelectedResult = vm.Results[1];
        var picked = vm.SelectedResult;
        int changes = 0;
        vm.Results.CollectionChanged += (_, _) => changes++;

        vm.ResultFilter = " ";                    // no term: the same rows

        Assert.Equal(0, changes);
        Assert.Same(picked, vm.SelectedResult);

        // A real narrowing hands the View the pick; clearing it asks for Cleared.
        var all = vm.Results.ToList();
        // The group keys here are one character ("1", "2"); a clear only counts from 2+, so
        // narrow on a row's values text instead, checked with the filter's own matcher.
        var term = all.Select(r => r.ValuesDisplay).First(v => v.Trim().Length >= 2 &&
            all.Count(r => UE5DumpUI.Helpers.ObjectTreeFilter.MatchesAllTerms(
                UE5DumpUI.Helpers.ObjectTreeFilter.SplitTerms(v), r.KeyValue, r.ValuesDisplay)) < all.Count);
        var modes = new List<UE5DumpUI.Helpers.FilterViewRestore>();
        vm.ResultsView.CaptureView = () => new UE5DumpUI.Helpers.FilterViewState(new object[] { picked! }, null);
        vm.ResultsView.RestoreView = (_, mode) => modes.Add(mode);
        vm.ResultFilter = term;
        vm.ResultFilter = "";
        Assert.Equal(new[] { UE5DumpUI.Helpers.FilterViewRestore.Narrowed,
                             UE5DumpUI.Helpers.FilterViewRestore.Cleared }, modes);
    }

    [Fact]
    public async Task ResultFilter_FiltersAndRestores()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.PendingLoad!;
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;
        await vm.RunPivotCommand.ExecuteAsync(null);
        int all = vm.Results.Count;
        Assert.True(all > 0);

        vm.ResultFilter = "no-such-token-xyz";   // matches nothing
        Assert.Empty(vm.Results);

        vm.ResultFilter = "";                     // cleared → full set back
        Assert.Equal(all, vm.Results.Count);
    }

    [Fact]
    public async Task LocateResultInGWorld_RaisesEvent_RegardlessOfTheClientGWorldFlag()
    {
        // The command is NOT gated on IsGWorldAvailable. That flag is EngineState.HasGWorld,
        // i.e. "the AOB scan produced a non-zero &GWorld slot address", NOT "a live UWorld
        // exists": the DLL has world-recovery fallbacks that work when the scan did not, so
        // such a gate would disable the button on games where locate works. The DLL
        // answers authoritatively; the client must not pre-refuse.
        //
        // [W1-PIVOT-SESSION] The selection is not the ONLY precondition: the results must also
        // belong to the running launch (the RowHandoffs_* tests below). This test keeps the
        // no-pre-refusal half, under a same-session connect whose EngineState.HasGWorld is false.
        await SeedSessionAsync("G-NEW");
        var vm = await PivotAfterConnectAsync("NEW");
        string? hit = null;
        vm.LocateInGWorld += a => hit = a;
        var row = vm.SelectedResult!;
        Assert.False(string.IsNullOrEmpty(row.ObjAddr));

        Assert.True(vm.CanLocateResultInGWorld);
        vm.LocateResultInGWorldCommand.Execute(row);
        Assert.Equal(row.ObjAddr, hit);

        hit = null;
        vm.LocateResultInGWorldCommand.Execute(row);
        Assert.Equal(row.ObjAddr, hit);            // and repeatable
    }

    // ---- [W1-PIVOT-LOADCTS] a field load must not cancel an in-flight CLASS load ----
    //
    // A _loadCts shared with the class load would let a field load cancel the class load in flight, and nothing restarts
    // it: the picker would keep the previous snapshot's classes. This store's class list for snapshot 2 is GATED and
    // honours its token, as SQLite does.

    private sealed class ClassGatedStore : ISnapshotStore
    {
        public readonly TaskCompletionSource<IReadOnlyList<PivotClassInfo>> Snap2Classes =
            new(TaskCreationOptions.RunContinuationsAsynchronously);

        public string DatabasePath => "";
        public void SetActiveGame(string? peHash) { }
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<SnapshotMeta>>(new[]
            {
                new SnapshotMeta { Id = 2, Label = "new" },
                new SnapshotMeta { Id = 1, Label = "old" },
            });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long snapshotId, CancellationToken ct = default)
            => snapshotId == 2
                ? Snap2Classes.Task.WaitAsync(ct)
                : Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "A", InstanceCount = 2 } });
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long snapshotId, string className, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(new[] { Field("AlphaField") });

        public Task<long> CreateSnapshotAsync(SnapshotMeta meta, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> WriteChunkAsync(long id, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task FinalizeSnapshotAsync(long id, int oc, int fc, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteSnapshotAsync(long id, bool reclaim = false, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> EnforceQuotaAsync(long bytes, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public HashSet<string> GetClassDenylist(DenylistScope scope) => new(StringComparer.Ordinal);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) { }
    }

    [Fact]
    public async Task AFieldLoad_DoesNotCancel_AnInFlightClassLoad()
    {
        var store = new ClassGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.RefreshAsync();                                    // the newest (#2) is selected: its class load is gated
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 1);
        await vm.PendingLoad!;                                      // #1's classes: [A]
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 2);
        var classLoad = vm.PendingLoad!;                            // #2's class load, in flight
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "A");   // picked from the list still shown
        await vm.PendingLoad!;                                      // the field load

        store.Snap2Classes.SetResult(new[] { new PivotClassInfo { ClassName = "C", InstanceCount = 1 } });
        await classLoad;

        Assert.Contains(vm.Classes, c => c.ClassName == "C");       // the field load did not cancel it
    }

    // ---- [PIVOT-ARRAY-LOADID] in Snapshot Array source, a class click must not supersede the class-list load ----
    //
    // An array-field load that took the class list's own counter would let a class picked from the still-visible old list
    // make the NEW snapshot's class load fail its supersession check, and the old list would stay. Snapshot 2's array
    // classes are GATED.

    private sealed class ArrayClassGatedStore : ISnapshotStore
    {
        public readonly TaskCompletionSource<IReadOnlyList<PivotClassInfo>> Snap2ArrayClasses =
            new(TaskCreationOptions.RunContinuationsAsynchronously);

        public string DatabasePath => "";
        public void SetActiveGame(string? peHash) { }
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<SnapshotMeta>>(new[]
            {
                new SnapshotMeta { Id = 2, Label = "new" },
                new SnapshotMeta { Id = 1, Label = "old" },
            });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default)
            => s == 2
                ? Snap2ArrayClasses.Task.WaitAsync(ct)
                : Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "A", InstanceCount = 2 } });
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotArrayFieldInfo>>(new[]
            {
                new PivotArrayFieldInfo { ArrayField = "Items", InnerKeyName = "ItemID", ElementCount = 4 },
            });
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(new[] { Field("Count") });

        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long s, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotClassInfo>>(Array.Empty<PivotClassInfo>());
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long s, string c, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(Array.Empty<PivotFieldInfo>());
        public Task<long> CreateSnapshotAsync(SnapshotMeta meta, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> WriteChunkAsync(long id, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task FinalizeSnapshotAsync(long id, int oc, int fc, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteSnapshotAsync(long id, bool reclaim = false, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> EnforceQuotaAsync(long bytes, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public HashSet<string> GetClassDenylist(DenylistScope scope) => new(StringComparer.Ordinal);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) { }
    }

    [Fact]
    public async Task InArraySource_AClassClick_DoesNotDiscard_TheNewSnapshotsClassList()
    {
        var store = new ArrayClassGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        vm.SelectedSource = "Snapshot Array";                       // no snapshot yet: nothing loads
        await vm.RefreshAsync();                                    // the newest (#2) is selected: its class load is gated
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 1);
        await vm.PendingLoad!;                                      // #1's array classes: [A]
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 2);
        var classLoad = vm.PendingLoad!;                            // #2's class load, in flight
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "A");   // picked from the list still shown
        await vm.PendingLoad!;                                      // the array-field load completes first

        store.Snap2ArrayClasses.SetResult(new[] { new PivotClassInfo { ClassName = "C", InstanceCount = 1 } });
        await classLoad;

        Assert.Contains(vm.Classes, c => c.ClassName == "C");       // #2's list was applied
        Assert.DoesNotContain(vm.Classes, c => c.ClassName == "A"); // and #1's is gone
    }

    // ---- [PIVOT-ARRAY-LOADID] a source or snapshot switch supersedes an array-field load in flight ----
    //
    // The array-field load's own counter is bumped only by the next array-field load, so without the switch superseding
    // it, a slow load for the old class would land after the source moved on: it would refill ArrayFields and auto-pick
    // a field, whose prop load would clear the new source's Fields and list the old array's props for whatever class is
    // now selected. Class A's array fields are GATED here, and so is snapshot 2's array-class list.

    private sealed class ArrayFieldGatedStore : ISnapshotStore
    {
        public readonly TaskCompletionSource<IReadOnlyList<PivotArrayFieldInfo>> ArrayFieldsOfA =
            new(TaskCreationOptions.RunContinuationsAsynchronously);
        public readonly TaskCompletionSource<IReadOnlyList<PivotClassInfo>> Snap2ArrayClasses =
            new(TaskCreationOptions.RunContinuationsAsynchronously);

        public string DatabasePath => "";
        public void SetActiveGame(string? peHash) { }
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<SnapshotMeta>>(new[]
            {
                new SnapshotMeta { Id = 2, Label = "new" },
                new SnapshotMeta { Id = 1, Label = "old" },
            });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default)
            => s == 2
                ? Snap2ArrayClasses.Task.WaitAsync(ct)
                : Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "A", InstanceCount = 2 } });
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default)
            => ArrayFieldsOfA.Task;
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(new[] { Field("Count") });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long s, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "S", InstanceCount = 3 } });
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long s, string c, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(new[] { Field("Health") });

        public Task<long> CreateSnapshotAsync(SnapshotMeta meta, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> WriteChunkAsync(long id, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task FinalizeSnapshotAsync(long id, int oc, int fc, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteSnapshotAsync(long id, bool reclaim = false, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> EnforceQuotaAsync(long bytes, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public HashSet<string> GetClassDenylist(DenylistScope scope) => new(StringComparer.Ordinal);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) { }
    }

    private static readonly PivotArrayFieldInfo[] ItemsArray =
        { new() { ArrayField = "Items", InnerKeyName = "ItemID", ElementCount = 4 } };

    /// <summary>Array source on snapshot #1, class A picked: returns A's array-field load, still gated.</summary>
    private static async Task<Task> PickArrayClassAAsync(ClassPivotViewModel vm)
    {
        vm.SelectedSource = "Snapshot Array";                       // no snapshot yet: nothing loads
        await vm.RefreshAsync();                                    // the newest (#2) is selected: its class load is gated
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 1);
        await SettleLoadsAsync(vm);                                 // #1's array classes: [A]
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "A");
        return vm.PendingLoad!;                                     // A's array fields, in flight
    }

    [Fact]
    public async Task InArraySource_ASwitchToTheScalarSource_SupersedesTheArrayFieldLoadInFlight()
    {
        var store = new ArrayFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        var arrayFieldLoad = await PickArrayClassAAsync(vm);

        vm.SelectedSource = "Snapshot";                             // #1's scalar classes: [S]
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "S");
        await SettleLoadsAsync(vm);                                 // S's fields: [Health]

        store.ArrayFieldsOfA.SetResult(ItemsArray);                 // the old class's array fields land late
        await arrayFieldLoad;
        await SettleLoadsAsync(vm);

        Assert.Empty(vm.ArrayFields);
        Assert.Null(vm.SelectedArrayField);
        Assert.Equal(new[] { "Health" }, vm.Fields.Select(f => f.Name));
    }

    [Fact]
    public async Task InArraySource_ASwitchToTheDataTableSource_SupersedesTheArrayFieldLoadInFlight()
    {
        var store = new ArrayFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService(), null, new DtDumpService());
        var arrayFieldLoad = await PickArrayClassAAsync(vm);

        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";                            // lists the DataTables
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);                                 // the row struct's fields: [Damage]

        store.ArrayFieldsOfA.SetResult(ItemsArray);
        await arrayFieldLoad;
        await SettleLoadsAsync(vm);

        Assert.Empty(vm.ArrayFields);
        Assert.Equal(new[] { "Damage" }, vm.Fields.Select(f => f.Name));
    }

    /// <summary>[CLASSPIVOT-DT-CONNECT-RACE] A class reload that lands while a table is shown changes the class behind
    /// it; the fields on screen are the table's.</summary>
    [Fact]
    public async Task InDataTableSource_AClassReload_LeavesTheTablesFieldsAlone()
    {
        var store = new ArrayFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService(), null, new DtDumpService());
        store.ArrayFieldsOfA.SetResult(ItemsArray);
        await PickArrayClassAAsync(vm);
        await SettleLoadsAsync(vm);
        await ConnectAsync(vm);
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);
        Assert.Equal(new[] { "Damage" }, vm.Fields.Select(f => f.Name));

        await vm.RefreshAsync();                        // lists the scalar classes: A is not one, so it is let go
        await SettleLoadsAsync(vm);

        Assert.Equal(new[] { "Damage" }, vm.Fields.Select(f => f.Name));
        Assert.True(vm.CanRunPivot);
    }

    /// <summary>...and the other way round: a look at Snapshot and back, with the table still picked.</summary>
    [Fact]
    public async Task BackToTheDataTableSource_ATableStillPicked_ShowsItsFields()
    {
        await SeedInventoryAsync();
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        await ConnectAsync(vm, "G");
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);

        vm.SelectedSource = "Snapshot";
        await SettleLoadsAsync(vm);
        Assert.DoesNotContain(vm.Fields, f => f.Name == "Damage");
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);

        Assert.NotNull(vm.SelectedDataTable);
        Assert.Equal(new[] { "Damage" }, vm.Fields.Select(f => f.Name));
        Assert.True(vm.CanRunPivot);
    }

    /// <summary>The table goes with the game; the fields shown under Snapshot are the class's, from the disk.</summary>
    [Fact]
    public async Task ADisconnect_WithATablePickedBehindIt_LeavesTheClassesFieldsAlone()
    {
        await SeedInventoryAsync();
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        await ConnectAsync(vm, "G");
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);
        vm.SelectedSource = "Snapshot";
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First();
        await SettleLoadsAsync(vm);
        var fields = vm.Fields.Select(f => f.Name).ToList();
        Assert.NotEmpty(fields);

        vm.ClearOnDisconnect();
        await SettleLoadsAsync(vm);

        Assert.Null(vm.SelectedDataTable);
        Assert.NotNull(vm.SelectedClass);
        Assert.Equal(fields, vm.Fields.Select(f => f.Name));
    }

    /// <summary>A class list still loading when the source becomes the DataTable one: what follows it is not the
    /// table's.</summary>
    [Fact]
    public async Task AClassListStillLoading_WhenTheDataTableSourceIsPicked_PutsNoClassFieldsThere()
    {
        await SeedInventoryAsync();
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        await ConnectAsync(vm, "G");
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);
        vm.SelectedSource = "Snapshot";
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First();
        await SettleLoadsAsync(vm);

        vm.SelectedSource = "Snapshot Array";       // the first scan for this source: not cached
        var scan = vm.PendingLoad!;
        vm.SelectedSource = "DataTable";
        vm.CancelPendingWork();                     // and it ends without a list
        await scan;
        await SettleLoadsAsync(vm);

        Assert.DoesNotContain(vm.Fields, f => f.Name != "Damage");
    }

    /// <summary>A look at the DataTable source and back: the class is still picked, so its fields are shown again.
    /// </summary>
    [Fact]
    public async Task BackFromTheDataTableSource_AClassStillPicked_ShowsItsFields()
    {
        await SeedInventoryAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First();
        await SettleLoadsAsync(vm);
        var fields = vm.Fields.Select(f => f.Name).ToList();
        Assert.NotEmpty(fields);

        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        Assert.Empty(vm.Fields);
        vm.SelectedSource = "Snapshot";
        await SettleLoadsAsync(vm);

        Assert.NotNull(vm.SelectedClass);
        Assert.Equal(fields, vm.Fields.Select(f => f.Name));
    }

    [Fact]
    public async Task InArraySource_ASnapshotSwitch_SupersedesTheOldSnapshotsArrayFieldLoad()
    {
        var store = new ArrayFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        var arrayFieldLoad = await PickArrayClassAAsync(vm);

        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 2);
        var classLoad = vm.PendingLoad!;                            // #2's array classes, gated

        store.ArrayFieldsOfA.SetResult(ItemsArray);                 // #1's array fields of A land first
        await arrayFieldLoad;
        // Only a prop load the late list started -- SettleLoadsAsync would wait on #2's gated class load.
        if (!ReferenceEquals(vm.PendingLoad, classLoad)) await vm.PendingLoad!;
        Assert.Empty(vm.ArrayFields);                               // never shown under snapshot #2
        Assert.Null(vm.SelectedArrayField);

        store.Snap2ArrayClasses.SetResult(new[] { new PivotClassInfo { ClassName = "C", InstanceCount = 1 } });
        await classLoad;
        Assert.Contains(vm.Classes, c => c.ClassName == "C");       // and #2's class list still applies
    }

    // ---- [PIVOT-ARRAY-LOADID] the SCALAR field load the other way round ----
    //
    // A source switch that bumped only the array-field counter would let a slow scalar field list for the class picked
    // under the Snapshot source land after a switch: under Snapshot Array, with no array class picked, or under DataTable,
    // where Run would then project the scalar class's names against the table's rows. S's fields are GATED here.

    private sealed class ScalarFieldGatedStore : ISnapshotStore
    {
        public readonly TaskCompletionSource<IReadOnlyList<PivotFieldInfo>> FieldsOfS =
            new(TaskCreationOptions.RunContinuationsAsynchronously);

        public string DatabasePath => "";
        public void SetActiveGame(string? peHash) { }
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<SnapshotMeta>>(new[] { new SnapshotMeta { Id = 1, Label = "only" } });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "A", InstanceCount = 2 } });
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotArrayFieldInfo>>(ItemsArray);
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotFieldInfo>>(new[] { Field("Count") });
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long s, CancellationToken ct = default)
            => Task.FromResult<IReadOnlyList<PivotClassInfo>>(new[] { new PivotClassInfo { ClassName = "S", InstanceCount = 3 } });
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long s, string c, CancellationToken ct = default)
            => FieldsOfS.Task;

        public Task<long> CreateSnapshotAsync(SnapshotMeta meta, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> WriteChunkAsync(long id, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task FinalizeSnapshotAsync(long id, int oc, int fc, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteSnapshotAsync(long id, bool reclaim = false, CancellationToken ct = default) => throw new NotImplementedException();
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<int> EnforceQuotaAsync(long bytes, CancellationToken ct = default) => throw new NotImplementedException();
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => throw new NotImplementedException();
        public HashSet<string> GetClassDenylist(DenylistScope scope) => new(StringComparer.Ordinal);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) { }
    }

    /// <summary>Snapshot source on snapshot #1, class S picked: returns S's field load, still gated.</summary>
    private static async Task<Task> PickScalarClassSAsync(ClassPivotViewModel vm)
    {
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);                                 // #1's classes: [S]
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "S");
        return vm.PendingLoad!;                                     // S's fields, in flight
    }

    [Fact]
    public async Task InSnapshotSource_ASwitchToTheArraySource_SupersedesTheScalarFieldLoadInFlight()
    {
        var store = new ScalarFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        var fieldLoad = await PickScalarClassSAsync(vm);

        vm.SelectedSource = "Snapshot Array";                       // #1's array classes: [A], none picked
        await SettleLoadsAsync(vm);

        store.FieldsOfS.SetResult(new[] { Field("Health"), Field("Level") });   // S's fields land late
        await fieldLoad;

        Assert.Empty(vm.Fields);                                    // never shown under the Array source
        Assert.Empty(vm.KeyFieldOptions);
        Assert.DoesNotContain("fields", vm.StatusText);
    }

    [Fact]
    public async Task InSnapshotSource_ASwitchBackToTheDataTableSource_SupersedesTheScalarFieldLoadInFlight()
    {
        // The table is picked FIRST: switching back keeps it and reloads nothing, so no load of its own bumps the
        // counter, and Run stays enabled over whatever lands in Fields.
        var store = new ScalarFieldGatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService(), null, new DtDumpService());
        await vm.RefreshAsync();
        await SettleLoadsAsync(vm);
        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";
        await SettleLoadsAsync(vm);
        vm.SelectedDataTable = vm.DataTables[0];
        await SettleLoadsAsync(vm);
        vm.SelectedSource = "Snapshot";                             // #1's classes: [S]
        await SettleLoadsAsync(vm);
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "S");
        var fieldLoad = vm.PendingLoad!;                            // S's fields, in flight

        vm.SelectedSource = "DataTable";                            // back, before S's fields land
        store.FieldsOfS.SetResult(new[] { Field("Health"), Field("Level") });
        await fieldLoad;

        Assert.DoesNotContain(vm.Fields, f => f.Name is "Health" or "Level");
    }

    // ---- [SNAPDIFF-SHADOWED-PROP] the label is what the picker shows and what the key names ----
    //
    // The shadowed-name fixture's suggested key is RowIndex, used once, whose Label is its Name: keying the suggestion
    // or the pre-tick skip on Name would keep every test there green. Here the best key IS one copy of a shadowed name.

    [Fact]
    public async Task ASuggestedKeyThatIsOneCopyOfAShadowedName_IsNamedByItsLabel_AndOnlyTheOtherCopyIsProjected()
    {
        var store = new ScalarFieldGatedStore();
        store.FieldsOfS.SetResult(new[]
        {
            // 2 distinct values over 4 instances: a real grouping key (0.35 x 0.8 + 0.30 = 0.58).
            new PivotFieldInfo { Name = "Gold", DeclaredType = "IntProperty", DistinctCount = 2, InstanceCount = 4,
                                 Offset = 0x30, Shadowed = true },
            new PivotFieldInfo { Name = "Gold", DeclaredType = "IntProperty", DistinctCount = 1, InstanceCount = 4,
                                 Offset = 0x60, Shadowed = true },
        });
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await PickScalarClassSAsync(vm);
        await SettleLoadsAsync(vm);

        Assert.Equal("Field", vm.SelectedKeyMode);
        Assert.Equal("Gold@+0x30", vm.SelectedKeyField);                       // an entry KeyFieldOptions holds
        Assert.Contains(vm.SelectedKeyField, vm.KeyFieldOptions);
        Assert.False(vm.Fields.Single(f => f.Label == "Gold@+0x30").IsValue);  // the key is not projected
        Assert.True(vm.Fields.Single(f => f.Label == "Gold@+0x60").IsValue);   // CONTROL: Gold is worth projecting
    }

    [Fact]
    public void ThePickerGrid_ShowsAndSortsEachFieldByItsLabel()
    {
        // The Field column is where the two copies are told apart; Name would show two identical rows.
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        string? path = null;
        for (int i = 0; i < 8 && dir is not null && path is null; i++, dir = dir.Parent)
        {
            var candidate = Path.Combine(dir.FullName, "ui/UE5DumpUI/Views/ClassPivotPanel.axaml");
            if (File.Exists(candidate)) path = candidate;
        }
        Assert.NotNull(path);
        var doc = System.Xml.Linq.XDocument.Load(path!);
        var column = Assert.Single(doc.Descendants(), e => e.Name.LocalName == "DataGridTextColumn"
            && (string?)e.Attribute("Header") == "{StaticResource str.Pivot.Col.Field}");
        Assert.Equal("{Binding Label}", (string?)column.Attribute("Binding"));
        Assert.Equal("Label", (string?)column.Attribute("SortMemberPath"));

        // [DISCOVER-SHADOWED-POOL] Discover's candidates: the two copies are two rows, told apart by their label.
        var prop = Assert.Single(doc.Descendants(), e => e.Name.LocalName == "DataGridTextColumn"
            && (string?)e.Attribute("Header") == "{StaticResource str.Pivot.Discover.Col.Prop}");
        Assert.Equal("{Binding PropLabel}", (string?)prop.Attribute("Binding"));
        Assert.Equal("PropLabel", (string?)prop.Attribute("SortMemberPath"));
    }

    // ---- [A4-PIVOT-CROSSGAME-ID] a reconnect to a DIFFERENT game carries neither its pick nor its class list ----
    //
    // Snapshot ids are per-game-DB AUTOINCREMENT: after a reconnect to another game, "#2" names a different snapshot.

    private static EngineState Game(string pe) =>
        new() { PeHash = pe, UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "T" };

    private async Task SeedGameAsync(string pe, int count, string cls)
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame(pe);
        for (int i = 0; i < count; i++)
        {
            long id = await _store.CreateSnapshotAsync(
                new SnapshotMeta { Label = $"{pe}{i}", PeHash = pe, GameSessionId = pe + "-S" }, ct);
            await _store.WriteChunkAsync(id, new[] { Obj(1, cls, "/G.M:L.X_0", ("ItemID", 1)) }, ct);
            await _store.FinalizeSnapshotAsync(id, 1, 1, ct);
        }
    }

    [Fact]
    public async Task ADifferentGame_GetsItsNewestPick_AndNeverTheOtherGamesClassList()
    {
        await SeedGameAsync("A", 2, "BP_A_C");
        await SeedGameAsync("B", 3, "BP_B_C");
        var vm = NewVm();
        vm.SetEngineState(Game("A"));
        await vm.PendingRefresh!;
        await vm.PendingLoad!;
        Assert.Equal(2, vm.SelectedSnapshot!.Id);                   // A's newest -- and its class list is now cached

        vm.SetEngineState(Game("B"));
        await vm.PendingRefresh!;
        await vm.PendingLoad!;

        Assert.Equal(3, vm.SelectedSnapshot!.Id);                   // B's newest, not "B#2" by A's id
        vm.SelectedSnapshot = vm.Snapshots.First(s => s.Id == 2);   // B#2 -- the id A's cache holds a list for
        await vm.PendingLoad!;
        Assert.Contains(vm.Classes, c => c.ClassName == "BP_B_C");
        Assert.DoesNotContain(vm.Classes, c => c.ClassName == "BP_A_C");
    }

    // ---- [W1-PIVOT-SESSION] the row handoffs are gated on the game session ----
    //
    // A result row's ObjAddr is an address in the launch that captured its snapshot, and right after
    // a reconnect Class Pivot's DEFAULT selection is a previous launch's snapshot -- so without the
    // gate, Open in Live Walker, Copy Address and both Locates would hand a dead process's address
    // to the running game.

    private static EngineState Live(string creation) =>
        new() { PeHash = "G", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = creation };

    [Fact]
    public async Task DataTableRows_AreNotWalkedOrLocatedAsObjects_ButKeepCopyAddress()
    {
        // [UI-TEXT-AUDIT-2026-11-18] A DataTable row's ObjAddr is its row struct data, not a UObject: Live Walker and
        // both Locates would walk it as one. Copy Address and HEX keep it, behind the session gate alone.
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        await ConnectAsync(vm);
        vm.SelectedSource = "DataTable";
        await vm.PendingLoad!;
        vm.SelectedDataTable = vm.DataTables[0];
        await vm.PendingLoad!;
        await vm.RunPivotCommand.ExecuteAsync(null);
        var row = vm.Results[0];
        vm.SelectedResult = row;
        string? walked = null, inWorld = null, inEngine = null;
        vm.NavigateToInstance += a => walked = a;
        vm.LocateInGWorld += a => inWorld = a;
        vm.LocateInGameEngine += a => inEngine = a;

        vm.OpenInLiveWalkerCommand.Execute(row);
        vm.LocateResultInGWorldCommand.Execute(row);
        vm.LocateResultInGameEngineCommand.Execute(row);

        Assert.Null(walked);
        Assert.Null(inWorld);
        Assert.Null(inEngine);
        Assert.True(vm.CanUseResultRowActions);   // the control: Copy Address and HEX still take the row
        Assert.False(vm.CanLocateResult);
        Assert.False(vm.CanLocateResultInGWorld);

        // The Open button reads the object gate, and the hint under the grid says which buttons take a DataTable row.
        var panel = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/ClassPivotPanel.axaml"));
        int open = panel.IndexOf("Content=\"{StaticResource str.Pivot.OpenWalker}\"", StringComparison.Ordinal);
        Assert.True(open >= 0, "the Open in Live Walker button is missing from ClassPivotPanel.axaml");
        Assert.Contains("IsEnabled=\"{Binding CanOpenResultObject}\"",
                        panel[open..panel.IndexOf("/>", open, StringComparison.Ordinal)], StringComparison.Ordinal);
        var en = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        const string key = "x:Key=\"str.Pivot.ResultsHint\">";
        int at = en.IndexOf(key, StringComparison.Ordinal);
        Assert.True(at >= 0, "str.Pivot.ResultsHint is missing from en.axaml");
        at += key.Length;
        Assert.Contains("DataTable", en[at..en.IndexOf("</sys:String>", at, StringComparison.Ordinal)],
                        StringComparison.Ordinal);
    }

    private async Task SeedSessionAsync(string session)
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(
            new SnapshotMeta { Label = session, PeHash = "G", GameSessionId = session }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            Obj(1, "BP_Item_C", "/G.M:L.Item_0", ("ItemID", 1), ("Quantity", 10)),
            Obj(2, "BP_Item_C", "/G.M:L.Item_1", ("ItemID", 2), ("Quantity", 20)),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 2, 4, ct);
    }

    /// <summary>Connect to a launch, pivot the default (newest) snapshot and select its first row.</summary>
    private async Task<ClassPivotViewModel> PivotAfterConnectAsync(string liveCreation)
    {
        var vm = NewVm();
        vm.SetEngineState(Live(liveCreation));
        await vm.PendingRefresh!;
        await vm.PendingLoad!;
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "BP_Item_C");
        await vm.PendingLoad!;
        await vm.RunPivotCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[0];
        return vm;
    }

    [Fact]
    public void RowHandoffs_AreDisabled_WithNoLiveSession()
    {
        // Never connected, or disconnected: no row address is known to be live.
        var vm = NewVm();
        vm.SelectedResult = new PivotResultRow { ObjAddr = "0xABC", KeyValue = "K" };

        Assert.False(vm.CanLocateResult);
        Assert.False(vm.CanLocateResultInGWorld);
    }

    [Fact]
    public async Task RowHandoffs_AreDisabled_ForAPreviousLaunchSnapshot()
    {
        await SeedSessionAsync("G-OLD");
        var vm = await PivotAfterConnectAsync("NEW");

        Assert.Equal("G-OLD", vm.SelectedSnapshot!.GameSessionId);   // the post-connect DEFAULT is the old launch
        Assert.False(vm.CanLocateResult);
        Assert.False(vm.CanLocateResultInGWorld);
    }

    [Fact]
    public async Task RowHandoffs_AreEnabled_ForTheCurrentLaunch()
    {
        // The control: results from the running launch keep their handoffs.
        await SeedSessionAsync("G-NEW");
        var vm = await PivotAfterConnectAsync("NEW");

        Assert.True(vm.CanLocateResult);
        Assert.True(vm.CanLocateResultInGWorld);
    }

    [Fact]
    public async Task RowHandoffs_Close_OnDisconnect()
    {
        await SeedSessionAsync("G-NEW");
        var vm = await PivotAfterConnectAsync("NEW");
        Assert.True(vm.CanLocateResult);

        vm.ClearOnDisconnect();

        Assert.False(vm.CanLocateResult);
        Assert.False(vm.CanLocateResultInGWorld);
    }

    [Fact]
    public async Task RowHandoffs_OnDataTableRows_FollowTheLiveWalk_NotTheSnapshotPicker()
    {
        // A DataTable run walks the LIVE process, so its rows belong to the running launch even while
        // the snapshot picker still shows an old one. A gate keyed on the picker would disable them;
        // the gate follows the launch the RESULTS came from.
        await SeedSessionAsync("G-OLD");
        var vm = new ClassPivotViewModel(_store, new MockLoggingService(), null, new DtDumpService());
        vm.SetEngineState(Live("NEW"));
        await vm.PendingRefresh!;
        await vm.PendingLoad!;
        await vm.PendingLoad!;   // and any field load the class load started
        Assert.Equal("G-OLD", vm.SelectedSnapshot!.GameSessionId);

        await ConnectAsync(vm);   // connected: the source lists DataTables
        vm.SelectedSource = "DataTable";
        await vm.PendingLoad!;
        vm.SelectedDataTable = vm.DataTables[0];
        await vm.PendingLoad!;
        await vm.RunPivotCommand.ExecuteAsync(null);
        vm.SelectedResult = vm.Results[0];

        Assert.True(vm.CanUseResultRowActions);
    }

    [Fact]
    public void LocateResultInGWorld_StillRequiresAnAddress()
    {
        // Removing the GWorld gate must not remove the REAL precondition.
        var vm = NewVm();
        string? hit = null;
        vm.LocateInGWorld += a => hit = a;

        vm.LocateResultInGWorldCommand.Execute(new PivotResultRow { ObjAddr = "", KeyValue = "K" });
        Assert.Null(hit);
        vm.LocateResultInGWorldCommand.Execute(null);
        Assert.Null(hit);
    }

    [Fact]
    public void LocateResultInGameEngine_RaisesEvent_NotGatedOnGWorld()
    {
        var vm = NewVm();
        string? hit = null;
        vm.LocateInGameEngine += a => hit = a;
        vm.LocateResultInGameEngineCommand.Execute(new PivotResultRow { ObjAddr = "0xDEF" });
        Assert.Equal("0xDEF", hit);
    }

    [Fact]
    public async Task RapidClassSwitch_StaleLoadDoesNotClobberLatest()
    {
        var store = new GatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.RefreshAsync();        // loads snapshot + classes (classes are immediate)
        await vm.PendingLoad!;

        // Select A (gated load starts), then B (gated load starts), so A is the
        // STALE load and B the newest. The store call runs on a thread-pool
        // thread (Task.Run), so we must wait for A's gate to register BEFORE
        // superseding it with B — otherwise on a slow runner A can be superseded
        // and bail out before it ever reaches the gated store call, leaving no
        // Gates["A"] (the flaky CI failure). Waiting for A's gate first removes
        // the race while keeping the same intent (a genuinely in-flight stale A).
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "A");
        var loadA = vm.PendingLoad!;
        await WaitForGate(store, "A");
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "B");
        var loadB = vm.PendingLoad!;
        await WaitForGate(store, "B");

        // Complete the NEWER load first, then the stale one.
        store.Gates["B"].SetResult(new[] { Field("BetaField") });
        await loadB;
        store.Gates["A"].SetResult(new[] { Field("AlphaField") });
        await loadA;

        // The stale A load must have bailed — Fields shows only B's field.
        Assert.Equal("BetaField", Assert.Single(vm.Fields).Name);
    }

    [Fact]
    public async Task CacheHit_DoesNotLetStaleInflightLoadClobberLatest()
    {
        // The monotonic field-load guard is bumped on the cache-HIT path too: bumped
        // only on a miss, a miss in flight (class A) that completed AFTER a switch to
        // an already-CACHED class (B) would overwrite B's fields with A's.
        var store = new GatedStore();
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.RefreshAsync();
        await vm.PendingLoad!;

        // Load + complete B so its field list is cached in the VM.
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "B");
        var loadB1 = vm.PendingLoad!;
        await WaitForGate(store, "B");
        store.Gates["B"].SetResult(new[] { Field("BetaField") });
        await loadB1;
        Assert.Equal("BetaField", Assert.Single(vm.Fields).Name);

        // Select A (cache miss → gated, in flight), then re-select B (cache hit →
        // applied instantly, no scan). Wait for A's gate so it is genuinely in
        // flight before B supersedes it (slow-runner safety, as in RapidClassSwitch).
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "A");
        var loadA = vm.PendingLoad!;
        await WaitForGate(store, "A");
        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "B");   // cache hit
        if (vm.PendingLoad != null) await vm.PendingLoad;
        Assert.Equal("BetaField", Assert.Single(vm.Fields).Name);       // B from cache

        // Let the stale A load finish — it must bail on the entry-bumped guard and
        // NOT clobber B's cached fields.
        store.Gates["A"].SetResult(new[] { Field("AlphaField") });
        await loadA;
        Assert.Equal("BetaField", Assert.Single(vm.Fields).Name);
    }

    // The store call is deferred to a thread pool (Task.Run), so spin briefly until
    // the gated load has registered its TaskCompletionSource.
    private static async Task WaitForGate(GatedStore store, string cls)
    {
        for (int i = 0; i < 400 && !store.Gates.ContainsKey(cls); i++)
            await Task.Delay(5, TestContext.Current.CancellationToken);
    }

    // ==================================================================
    // A refresh must not discard the user's choices.
    //
    // RefreshAsync rebuilds Snapshots through UiCollection.Reset. Hard-setting
    // SelectedSnapshot to Snapshots[0] and re-ticking the two newest DiscoverPicks
    // after it would silently revert any deliberate pick — and an unguarded bubbled
    // SelectionChanged (Helpers/TabActivation guards it) would make that
    // destructive: an ordinary in-tab ComboBox pick would re-run tab activation,
    // which refreshes, which would reset the very selection just made.
    //
    // Everything asserts BY Id — UiCollection.Reset repopulates with new
    // SnapshotMeta instances, so reference or index comparisons would pass for
    // the wrong reason.
    // ==================================================================

    private async Task<long> SeedLabelledAsync(string label)
    {
        var ct = TestContext.Current.CancellationToken;
        long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = label }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            Obj(1, "BP_Item_C", "/G.M:L.Item_0", ("ItemID", 1), ("Quantity", 10)),
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
        return id;
    }

    [Fact]
    public async Task RefreshAsync_KeepsTheSelectedSnapshot()
    {
        await SeedLabelledAsync("first");
        await SeedLabelledAsync("second");
        await SeedLabelledAsync("third");

        var vm = NewVm();
        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        // Pick something that is NOT the newest — the default would mask the bug.
        var wanted = vm.Snapshots.Last();
        vm.SelectedSnapshot = wanted;
        if (vm.PendingLoad != null) await vm.PendingLoad;
        long wantedId = wanted.Id;

        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        Assert.NotNull(vm.SelectedSnapshot);
        Assert.Equal(wantedId, vm.SelectedSnapshot!.Id);
    }

    [Fact]
    public async Task RefreshAsync_KeepsTheDiscoverPickTicks()
    {
        await SeedLabelledAsync("first");
        await SeedLabelledAsync("second");
        await SeedLabelledAsync("third");

        var vm = NewVm();
        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        // Tick oldest + newest — deliberately NOT the two-newest default.
        foreach (var p in vm.DiscoverPicks) p.IsSelected = false;
        vm.DiscoverPicks.First().IsSelected = true;
        vm.DiscoverPicks.Last().IsSelected  = true;
        var wantedIds = vm.DiscoverPicks.Where(p => p.IsSelected)
                                        .Select(p => p.Id).OrderBy(i => i).ToList();

        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        var actualIds = vm.DiscoverPicks.Where(p => p.IsSelected)
                                        .Select(p => p.Id).OrderBy(i => i).ToList();
        Assert.Equal(wantedIds, actualIds);
    }

    /// <summary>The default must still apply on a FIRST build — preserving a
    /// selection must not turn into "never select anything".</summary>
    [Fact]
    public async Task RefreshAsync_FirstBuild_StillDefaultsToNewestAndTwoNewestTicks()
    {
        await SeedLabelledAsync("first");
        await SeedLabelledAsync("second");
        await SeedLabelledAsync("third");

        var vm = NewVm();
        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        Assert.NotNull(vm.SelectedSnapshot);
        Assert.Equal(vm.Snapshots[0].Id, vm.SelectedSnapshot!.Id);
        Assert.Equal(2, vm.DiscoverPicks.Count(p => p.IsSelected));
        Assert.True(vm.DiscoverPicks[0].IsSelected);
        Assert.True(vm.DiscoverPicks[1].IsSelected);
    }

    /// <summary>A snapshot deleted between refreshes must fall through to the
    /// newest rather than leaving the picker empty.</summary>
    [Fact]
    public async Task RefreshAsync_SelectedSnapshotDeleted_FallsBackToNewest()
    {
        await SeedLabelledAsync("first");
        long doomed = await SeedLabelledAsync("doomed");

        var vm = NewVm();
        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        vm.SelectedSnapshot = vm.Snapshots.First(m => m.Id == doomed);
        if (vm.PendingLoad != null) await vm.PendingLoad;

        await _store.DeleteSnapshotAsync(doomed, false, TestContext.Current.CancellationToken);
        await vm.RefreshAsync();
        if (vm.PendingLoad != null) await vm.PendingLoad;

        Assert.NotNull(vm.SelectedSnapshot);
        Assert.NotEqual(doomed, vm.SelectedSnapshot!.Id);
        Assert.Equal(vm.Snapshots[0].Id, vm.SelectedSnapshot!.Id);
    }

    // ---- [PIVOT-USE-STALE-SNAPSHOT-2026-12-30] "Use" names a snapshot of the list on screen ----

    [Fact]
    public async Task UseDiscoverCandidate_AfterARefresh_PicksTheListsOwnSnapshot()
    {
        await SeedBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        var gold = vm.DiscoverResults.First(c => c.PropName == "Gold");
        await vm.RefreshAsync();                            // the list holds new instances of the same snapshots

        await vm.UseDiscoverCandidateAsync(gold);

        Assert.Contains(vm.Snapshots, s => ReferenceEquals(s, vm.SelectedSnapshot));
        Assert.NotEmpty(vm.Results);
    }

    [Fact]
    public async Task UseDiscoverCandidate_WhoseSnapshotWasDeleted_SaysSoAndRunsNothing()
    {
        await SeedBeforeAfterAsync();
        var vm = NewVm();
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        var gold = vm.DiscoverResults.First(c => c.PropName == "Gold");
        await _store.DeleteSnapshotAsync(2, ct: TestContext.Current.CancellationToken);
        await vm.RefreshAsync();

        await vm.UseDiscoverCandidateAsync(gold);

        Assert.Empty(vm.Results);
        Assert.Equal(1, vm.SelectedSnapshot?.Id);
        Assert.Contains("no longer", vm.StatusText);
    }

    [Fact]
    public async Task UseDiscoverCandidate_WhoseSnapshotWasDeleted_SaysSoAfterAChainOfLoads()
    {
        await SeedCargoBeforeAfterAsync();
        var vm = new ClassPivotViewModel(new CountingStore(_store) { ArrayPropsDelayMs = 200 }, new MockLoggingService());
        await vm.RefreshAsync();
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        var cand = vm.DiscoverResults.First(c => c.PropName == "Cargo[1].Quantity");
        await _store.DeleteSnapshotAsync(2, ct: TestContext.Current.CancellationToken);
        await vm.RefreshAsync();
        vm.SelectedSource = "Snapshot Array";
        await SettleLoadsAsync(vm);

        vm.SelectedClass = vm.Classes.First(c => c.ClassName == "PlayerState");   // its arrays, then the first one's fields
        await vm.UseDiscoverCandidateAsync(cand);
        await SettleLoadsAsync(vm);

        Assert.Contains("no longer", vm.StatusText);
    }

    [Fact]
    public async Task ADifferentGame_TakesDownTheDiscoveredTargets()
    {
        _store.SetActiveGame("A");
        await SeedBeforeAfterAsync();
        await SeedGameAsync("B", 2, "BP_B_C");
        var vm = NewVm();
        vm.SetEngineState(Game("A"));
        await vm.PendingRefresh!;
        await vm.RunDiscoverCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.DiscoverResults);

        vm.SetEngineState(Game("A"));                       // a same-game re-scan keeps them
        await vm.PendingRefresh!;
        Assert.NotEmpty(vm.DiscoverResults);
        vm.SetEngineState(Game("B"));
        await vm.PendingRefresh!;

        Assert.Empty(vm.DiscoverResults);
        Assert.Equal("", vm.DiscoverStatus);
    }

    // ---- [PIVOT-OLD-ROWS-BACK-2026-12-30] rows taken down stay down ----

    [Theory]
    [InlineData("class")]
    [InlineData("source")]
    public async Task AResultFilterTypedAfterTheTargetChanged_DoesNotBringTheOldRowsBack(string what)
    {
        await SeedSessionAsync("G-T");
        var vm = await PivotAfterConnectAsync("T");
        Assert.True(vm.CanUseResultRowActions);
        if (what == "class") vm.SelectedClass = null;
        else vm.SelectedSource = "Snapshot Array";
        if (vm.PendingLoad != null) await vm.PendingLoad;
        Assert.Empty(vm.Results);

        vm.ResultFilter = "1";
        vm.ResultFilter = "";

        Assert.Empty(vm.Results);
        Assert.False(vm.CanUseResultRowActions);
    }
}
