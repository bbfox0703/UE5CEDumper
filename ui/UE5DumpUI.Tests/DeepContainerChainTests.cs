using System.Collections.Generic;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Tests for the deeply-nested container reach: the
/// <see cref="ContainerMatch"/> nested-chain model + display path, and the
/// flattened drill path the Live Walker walks to land on a value buried in
/// separately-allocated nested containers.
/// </summary>
public class DeepContainerChainTests
{
    // --- ContainerMatch.DisplayPath / DeepestIntraOffset / IsDeeplyNested ---

    [Fact]
    public void DisplayPath_ShallowMatch_UnchangedShape()
    {
        // A plain 1-level struct-element value (e.g. SaveSlotList[1].GP at +0x4D8).
        var m = new ContainerMatch
        {
            OwnerName    = "BP_LifeSaveData_C",
            FieldName    = "SaveSlotList",
            ElementIndex = 1,
            IntraOffset  = 0x4D8,
            InnerType    = "StructProperty",
        };

        Assert.False(m.IsDeeplyNested);
        Assert.Equal(0x4D8, m.DeepestIntraOffset);
        Assert.Equal("BP_LifeSaveData_C.SaveSlotList[1]+0x4D8", m.DisplayPath);
    }

    [Fact]
    public void DisplayPath_ShallowLeafElement_NoIntraSuffix()
    {
        // A scalar leaf element (the element IS the value) → no +0xK suffix.
        var m = new ContainerMatch
        {
            OwnerName    = "BP_Inventory_C",
            FieldName    = "Gold",
            ElementIndex = 3,
            IntraOffset  = 0,
        };

        Assert.Equal("BP_Inventory_C.Gold[3]", m.DisplayPath);
    }

    [Fact]
    public void DisplayPath_DeeplyNested_SpansFullChain()
    {
        // The SEED chain: SaveSlotList[1].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes[42].
        var m = new ContainerMatch
        {
            OwnerName    = "BP_LifeSaveData_C",
            FieldName    = "SaveSlotList",
            ElementIndex = 1,
            IntraOffset  = 0,        // outermost element is a struct we descended into
            InnerType    = "StructProperty",
            NestedChain  = new List<ContainerHop>
            {
                new() { FieldName = "MsTuneData.MsTunes", ElementIndex = 0, IntraOffset = 0, MapValueSide = true },
                new() { FieldName = "WeaponTuneList",      ElementIndex = 0, IntraOffset = 0 },
                new() { FieldName = "Tunes",               ElementIndex = 42, IntraOffset = 0 },
            },
        };

        Assert.True(m.IsDeeplyNested);
        Assert.Equal(0, m.DeepestIntraOffset);
        Assert.Equal(
            "BP_LifeSaveData_C.SaveSlotList[1].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes[42]",
            m.DisplayPath);
    }

    [Fact]
    public void DisplayPath_DeeplyNested_UsesDeepestIntraOffset()
    {
        // Deepest hop lands inside a struct element at +0x10 (not a leaf element).
        var m = new ContainerMatch
        {
            OwnerName    = "Save",
            FieldName    = "Slots",
            ElementIndex = 2,
            IntraOffset  = 0,
            NestedChain  = new List<ContainerHop>
            {
                new() { FieldName = "Items", ElementIndex = 5, IntraOffset = 0x10 },
            },
        };

        Assert.Equal(0x10, m.DeepestIntraOffset);
        Assert.Equal("Save.Slots[2].Items[5]+0x10", m.DisplayPath);
    }

    [Fact]
    public void DisplayPath_Deepest_NoteFromDeepestHop()
    {
        var m = new ContainerMatch
        {
            OwnerName    = "Save",
            FieldName    = "Slots",
            ElementIndex = 0,
            Note         = "",   // outermost is solid
            NestedChain  = new List<ContainerHop>
            {
                new() { FieldName = "Items", ElementIndex = 9, IntraOffset = 0, Note = "freed" },
            },
        };

        Assert.Equal("Save.Slots[0].Items[9] (freed)", m.DisplayPath);
    }

    [Theory]
    [InlineData(true, "Save.Stock[2].Held[1]")]
    [InlineData(false, "Save.Stock.Key[2].Held[1]")]
    public void DisplayPath_SaysWhenItGoesThroughAKey(bool value, string want)
    {
        var m = new ContainerMatch
        {
            OwnerName = "Save", FieldName = "Stock", FieldType = "MapProperty", ElementIndex = 2, MapValueSide = value,
            NestedChain = new List<ContainerHop> { new() { FieldName = "Held", FieldType = "ArrayProperty", ElementIndex = 1 } },
        };
        Assert.Equal(want, m.DisplayPath);
    }

    // --- Walking to a hit inside a map ---
    //
    // Save.Stock is a TMap<FKey, FItem>: pairs of 40 bytes, the value 16 in. Pair 2 is at Data + 80, its FItem at +96.

    private const string SaveAddr = "0x10000";
    private const string ItemAddr = "0x20060";

    private sealed class MapStub : StubDumpService
    {
        public override Task<GWorldPathResult> FindPathFromGWorldAsync(
            string target, string? objectAddr = null, int maxDepth = 5, CancellationToken ct = default,
            string rootKind = "gworld", bool deep = false, int containerDepth = 1)
            => Task.FromResult(new GWorldPathResult
            {
                Found = true, Status = "ok", RootAddr = "0x9000", RootName = "World", TargetObj = SaveAddr, TargetName = "Save",
                Depth = 1,
                Steps = new List<GWorldPathStep>
                {
                    new() { From = "0x9000", To = SaveAddr, FieldOffset = 0x30, FieldName = "Save", FieldType = "ObjectProperty", ToName = "Save" },
                },
            });
    }

    private static LiveWalkerViewModel MapWalker()
    {
        var dump = new MapStub();
        dump.RegisterStruct(SaveAddr, new InstanceWalkResult
        {
            Address = SaveAddr, Name = "Save", ClassName = "BP_Save_C",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Level", TypeName = "IntProperty", Offset = 0, Size = 4 },
                new()
                {
                    Name = "Stock", TypeName = "MapProperty", Offset = 0x40, Size = 80, MapCount = 2,
                    MapKeyType = "StructProperty", MapKeySize = 16, MapKeyStructAddr = "0x5000", MapKeyStructType = "Key",
                    MapValueType = "StructProperty", MapValueSize = 24, MapValueStructAddr = "0x6000", MapValueStructType = "Item",
                    MapDataAddr = "0x20000", MapValueOffset = 16, MapStride = 40,
                    MapElements = new() { new() { Index = 0, Key = "{A}" }, new() { Index = 2, Key = "{B}" } },
                },
            },
        });
        dump.RegisterStruct(ItemAddr, new InstanceWalkResult
        {
            Address = ItemAddr, Name = "Item", ClassName = "Item",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Id", TypeName = "IntProperty", Offset = 0, Size = 4 },
                new() { Name = "Count", TypeName = "IntProperty", Offset = 8, Size = 4 },
                new() { Name = "Price", TypeName = "DoubleProperty", Offset = 16, Size = 8 },
            },
        });
        return new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
    }

    private static ContainerMatch InStock(int intra, bool value, params ContainerHop[] then) => new()
    {
        OwnerAddress = SaveAddr, OwnerName = "Save", FieldName = "Stock", FieldType = "MapProperty", ElementIndex = 2,
        ElementSize = 40, IntraOffset = intra, MapValueSide = value, NestedChain = then.ToList(),
    };

    // The offset of a hit counts from the start of the pair, the rows from the start of the value.
    [Theory]
    [InlineData(16, "Id")]
    [InlineData(24, "Count")]
    [InlineData(32, "Price")]
    [InlineData(35, "Price")]
    public async Task LocateContainer_InAMapsValue_SelectsTheFieldTheAddressIsIn(int intra, string want)
    {
        var vm = MapWalker();
        await vm.LocateContainerInGWorldAsync(InStock(intra, value: true), TestContext.Current.CancellationToken);
        Assert.Equal(want, vm.SelectedField?.Name);
        Assert.Contains("landed on", vm.StatusText);
    }

    [Fact]
    public async Task LocateContainer_InAMapsKey_StopsAtThePairsRow()
    {
        var vm = MapWalker();
        await vm.LocateContainerInGWorldAsync(InStock(8, value: false), TestContext.Current.CancellationToken);
        Assert.Equal("[2] {B}", vm.SelectedField?.Name);
        Assert.Contains("landed on Save.Stock.Key[2]", vm.StatusText);
    }

    [Fact]
    public async Task LocateContainer_ThroughAMapsKey_StopsAtThePairsRowAndSaysWhatIsLeft()
    {
        var vm = MapWalker();
        await vm.LocateContainerInGWorldAsync(InStock(0, value: false, new ContainerHop { FieldName = "Count", FieldType = "ArrayProperty" }), TestContext.Current.CancellationToken);
        Assert.Equal("[2] {B}", vm.SelectedField?.Name);
        Assert.Contains("drilled 0/2", vm.StatusText);
    }

    // The same places, as Value Search and the snapshots write them.
    [Theory]
    [InlineData("Stock.Value[2].Count", "Count")]
    [InlineData("Stock[2].Count", "Count")]
    [InlineData("Stock.Value[2]", "[2] {B}")]
    [InlineData("Stock.Key[2]", "[2] {B}")]
    [InlineData("Stock.Key[2].Count", "[2] {B}")]
    public async Task GoToAFieldOfAMap_SelectsItsRow(string path, string want)
    {
        var vm = MapWalker();
        await vm.NavigateToInstanceFieldAsync(SaveAddr, 0, path);
        Assert.Equal(want, vm.SelectedField?.Name);
    }

    // [VECTOR-IN-STRUCT-NOT-SCANNED-2026-12-23] A vector is a struct and one value: a hit on one selects its own row, and is
    // not opened into X, Y and Z. BP_Trip_C { FTransform Place; TArray<FTransform> Seen; TArray<FRoute> Routes },
    // FRoute { FVector Start; TArray<FVector> Stops; TMap<int64, FVector> ByNumber }.
    [Theory]
    [InlineData("Place.Translation", 0x30, "Place", 0x20)]
    [InlineData("Seen[1].Translation", 0x60, "Translation", 16)]
    [InlineData("Routes[1].Start", 0x70, "Start", 0)]
    [InlineData("Routes[1].Stops[1]", 0, "[1]", 12)]
    [InlineData("Routes[1].ByNumber.Value[2]", 0, "[2] 7", 48)]
    public async Task GoToAVector_SelectsItsRow(string path, int offset, string want, int at)
    {
        static LiveFieldValue Vec(string name, int off) => new()
        { Name = name, TypeName = "StructProperty", Offset = off, Size = 12, StructTypeName = "Vector", StructClassAddr = "0x5000", StructDataAddr = "0x7000" };
        static LiveFieldValue Structs(string name, int off, string data, int size, string type, string cls) => new()
        {
            Name = name, TypeName = "ArrayProperty", Offset = off, Size = 16, ArrayCount = 2, ArrayInnerType = "StructProperty", ArrayStructType = type,
            ArrayStructClassAddr = cls, ArrayElemSize = size, ArrayDataAddr = data, ArrayElements = new() { new() { Index = 0 }, new() { Index = 1 } },
        };
        var dump = new MapStub();
        void At(string addr, string cls, params LiveFieldValue[] f) => dump.RegisterStruct(addr, new InstanceWalkResult { Address = addr, Name = cls, ClassName = cls, Fields = f.ToList() });
        At(SaveAddr, "BP_Trip_C",
            new LiveFieldValue { Name = "Place", TypeName = "StructProperty", Offset = 0x20, Size = 32, StructTypeName = "Transform", StructClassAddr = "0x5100", StructDataAddr = "0x10020" },
            Structs("Seen", 0x60, "0x20000", 32, "Transform", "0x5100"), Structs("Routes", 0x70, "0x30000", 0x90, "Route", "0x5200"));
        At("0x20020", "Transform", new LiveFieldValue { Name = "Turn", TypeName = "FloatProperty", Offset = 0, Size = 4 }, Vec("Translation", 16));
        At("0x30090", "Route", Vec("Start", 0), Structs("Stops", 0x10, "0x40000", 12, "Vector", "0x5000"), new LiveFieldValue
        {
            Name = "ByNumber", TypeName = "MapProperty", Offset = 0x20, Size = 80, MapCount = 1, MapKeyType = "Int64Property", MapKeySize = 8,
            MapValueType = "StructProperty", MapValueSize = 12, MapValueStructAddr = "0x5000", MapValueStructType = "Vector",
            MapDataAddr = "0x50000", MapValueOffset = 8, MapStride = 24, MapElements = new() { new() { Index = 2, Key = "7" } },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        await vm.NavigateToInstanceFieldAsync(SaveAddr, offset, path);
        Assert.Equal((want, at), (vm.SelectedField?.Name, vm.SelectedField?.Offset ?? -1));
    }

    // [OPTIONAL-STRUCT-VALUES-NOT-SCANNED-2026-12-23] A value in a struct an object may have: the row of the optional
    // while it is a member of it, the value's own row past a container. BP_Bag_C { TOptional<FKit> Kit; TArray<FItem>
    // Items }, FKit { int32 Count; TArray<int32> Numbers }, FItem { TOptional<FKit> Pouch }.
    [Theory]
    [InlineData("Kit.Count", 0x20, "Kit", 0x20)]
    [InlineData("Kit.Numbers[1]", 0x28, "[1]", 4)]
    [InlineData("Items[1].Pouch.Count", 0x60, "Count", 0)]
    public async Task GoToAValueInAnOptionalStruct_SelectsItsRow(string path, int offset, string want, int at)
    {
        static LiveFieldValue Kit(string name, int off, string data) => new()
        { Name = name, TypeName = "OptionalProperty", Offset = off, Size = 32, StructTypeName = "Kit", StructClassAddr = "0x5300", StructDataAddr = data };
        var dump = new MapStub();
        void At(string addr, string cls, params LiveFieldValue[] f) => dump.RegisterStruct(addr, new InstanceWalkResult { Address = addr, Name = cls, ClassName = cls, Fields = f.ToList() });
        LiveFieldValue Numbers(string data) => new()
        {
            Name = "Numbers", TypeName = "ArrayProperty", Offset = 8, Size = 16, ArrayCount = 2, ArrayInnerType = "IntProperty", ArrayElemSize = 4,
            ArrayDataAddr = data, ArrayElements = new() { new() { Index = 0, Value = "1" }, new() { Index = 1, Value = "2" } },
        };
        At(SaveAddr, "BP_Bag_C", Kit("Kit", 0x20, "0x10020"), new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", Offset = 0x60, Size = 16, ArrayCount = 2, ArrayInnerType = "StructProperty", ArrayStructType = "Item",
            ArrayStructClassAddr = "0x5400", ArrayElemSize = 32, ArrayDataAddr = "0x20000", ArrayElements = new() { new() { Index = 0 }, new() { Index = 1 } },
        });
        At("0x10020", "Kit", new LiveFieldValue { Name = "Count", TypeName = "IntProperty", Offset = 0, Size = 4 }, Numbers("0x40000"));
        At("0x20020", "Item", Kit("Pouch", 0, "0x20020C"));
        At("0x20020C", "Kit", new LiveFieldValue { Name = "Count", TypeName = "IntProperty", Offset = 0, Size = 4 }, Numbers("0x50000"));
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        await vm.NavigateToInstanceFieldAsync(SaveAddr, offset, path);
        Assert.Equal((want, at), (vm.SelectedField?.Name, vm.SelectedField?.Offset ?? -1));
    }

    // --- LiveWalkerViewModel.BuildContainerDrillPath ---

    [Fact]
    public void BuildDrillPath_ShallowMatch_SingleHop()
    {
        var m = new ContainerMatch
        {
            FieldName    = "SaveSlotList",
            ElementIndex = 1,
            IntraOffset  = 0x4D8,
        };

        var hops = LiveWalkerViewModel.BuildContainerDrillPath(m);

        Assert.Single(hops);
        Assert.Equal(("SaveSlotList", 1, 0x4D8), hops[0]);
    }

    [Fact]
    public void BuildDrillPath_DeeplyNested_OutermostFirstThenChain()
    {
        var m = new ContainerMatch
        {
            FieldName    = "SaveSlotList",
            ElementIndex = 1,
            IntraOffset  = 0,
            NestedChain  = new List<ContainerHop>
            {
                new() { FieldName = "MsTuneData.MsTunes", ElementIndex = 0,  IntraOffset = 0 },
                new() { FieldName = "WeaponTuneList",      ElementIndex = 0,  IntraOffset = 0 },
                new() { FieldName = "Tunes",               ElementIndex = 42, IntraOffset = 0 },
            },
        };

        var hops = LiveWalkerViewModel.BuildContainerDrillPath(m);

        Assert.Equal(4, hops.Count);
        Assert.Equal(("SaveSlotList", 1, 0), hops[0]);
        Assert.Equal(("MsTuneData.MsTunes", 0, 0), hops[1]);
        Assert.Equal(("WeaponTuneList", 0, 0), hops[2]);
        Assert.Equal(("Tunes", 42, 0), hops[3]);   // deepest = the value's element
    }

    // --- LiveWalkerViewModel.TryParseContainerPath (Value Search / SPC 🌍 deep-drill) ---

    [Fact]
    public void TryParseContainerPath_SingleStructArrayInner()
    {
        Assert.True(LiveWalkerViewModel.TryParseContainerPath("SaveSlotList[1].GP", out var segs));
        Assert.Equal(2, segs.Count);
        Assert.Equal(("SaveSlotList", 1), segs[0]);
        Assert.Equal(("GP", -1), segs[1]);
    }

    [Fact]
    public void TryParseContainerPath_LeadingDirectStructThenArray()
    {
        Assert.True(LiveWalkerViewModel.TryParseContainerPath("Save.SaveSlotList[2].MsTuneData.GP2", out var segs));
        Assert.Equal(4, segs.Count);
        Assert.Equal(("Save", -1), segs[0]);          // leading direct struct
        Assert.Equal(("SaveSlotList", 2), segs[1]);
        Assert.Equal(("MsTuneData", -1), segs[2]);
        Assert.Equal(("GP2", -1), segs[3]);
    }

    [Fact]
    public void TryParseContainerPath_LeafArrayElement_IsAContainerPath()
    {
        // A bare leaf-array element ("Items[3]") IS a drillable container path
        // (the element itself is the value) — the multi-"[N]" drill handles it.
        Assert.True(LiveWalkerViewModel.TryParseContainerPath("Items[3]", out var segs));
        Assert.Single(segs);
        Assert.Equal(("Items", 3), segs[0]);
    }

    [Fact]
    public void TryParseContainerPath_DeeplyNested_SEEDRepro()
    {
        Assert.True(LiveWalkerViewModel.TryParseContainerPath(
            "SaveSlotList[0].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes[2]", out var segs));
        Assert.Equal(5, segs.Count);
        Assert.Equal(("SaveSlotList", 0), segs[0]);
        Assert.Equal(("MsTuneData", -1), segs[1]);
        Assert.Equal(("MsTunes", 0), segs[2]);
        Assert.Equal(("WeaponTuneList", 0), segs[3]);
        Assert.Equal(("Tunes", 2), segs[^1]);   // last segment = the value's element
    }

    [Theory]
    [InlineData("Health")]        // plain field — no "[N]"
    [InlineData("")]              // empty
    [InlineData("[0].GP")]        // no name before "["
    [InlineData("Cargo[].GP")]    // empty index
    [InlineData("Cargo[-1]")]     // negative index
    [InlineData("A.[2]")]         // empty segment name before "["
    [InlineData("Stats.Health")]  // dotted plain field — still no "[N]"
    public void TryParseContainerPath_RejectsNonContainerOrMalformed(string name)
    {
        Assert.False(LiveWalkerViewModel.TryParseContainerPath(name, out _));
    }

    [Fact]
    public void TryParseContainerPath_NestedStructPath_DrillsWhenIndexNotRequired()
    {
        // Camera POV fields are nested two struct levels deep with no "[N]".
        // Default (container-only) rejects them; requireIndex:false accepts + parses.
        Assert.False(LiveWalkerViewModel.TryParseContainerPath("CameraCachePrivate.POV.Location", out _));
        Assert.True(LiveWalkerViewModel.TryParseContainerPath(
            "CameraCachePrivate.POV.Location", out var segs, requireIndex: false));
        Assert.Equal(3, segs.Count);
        Assert.Equal(("CameraCachePrivate", -1), segs[0]);
        Assert.Equal(("POV", -1), segs[1]);
        Assert.Equal(("Location", -1), segs[^1]);
        // A single bare field is still NOT a path even with requireIndex:false.
        Assert.False(LiveWalkerViewModel.TryParseContainerPath("Velocity", out _, requireIndex: false));
    }

    // --- LiveWalkerViewModel.FindFieldByOffsetOrContaining (Locate-in-GWorld
    //     scroll-to-field; nested-struct leaves like GAS FGameplayAttributeData) ---

    [Fact]
    public void FindFieldByOffsetOrContaining_ExactOffsetWins()
    {
        var fields = new List<LiveFieldValue>
        {
            new() { Name = "MaximumHealth",      Offset = 0xC8 },
            new() { Name = "CurrentHealth",      Offset = 0x118 },
            new() { Name = "RegenerationHealth", Offset = 0x128 },
        };
        Assert.Equal("CurrentHealth",
            LiveWalkerViewModel.FindFieldByOffsetOrContaining(fields, 0x118)?.Name);
    }

    [Fact]
    public void FindFieldByOffsetOrContaining_NestedStructLeaf_LandsOnContainingField()
    {
        // GAS FGameplayAttributeData: the matched leaf is CurrentHealth.CurrentValue
        // at owner+0x120 — inside the CurrentHealth StructProperty at 0x118, with no
        // top-level row at 0x120 — so it lands on CurrentHealth. A different struct's
        // inner value (MaximumHealth.CurrentValue at 0xD0) lands on MaximumHealth, so
        // distinct slots reach distinct rows, never both the same one (a TQ2 shape).
        var fields = new List<LiveFieldValue>
        {
            new() { Name = "MaximumHealth",         Offset = 0xC8 },
            new() { Name = "FreeReservationHealth", Offset = 0xD8 },
            new() { Name = "CurrentHealth",         Offset = 0x118 },
            new() { Name = "RegenerationHealth",    Offset = 0x128 },
        };
        Assert.Equal("CurrentHealth",
            LiveWalkerViewModel.FindFieldByOffsetOrContaining(fields, 0x120)?.Name);
        Assert.Equal("MaximumHealth",
            LiveWalkerViewModel.FindFieldByOffsetOrContaining(fields, 0xD0)?.Name);
    }

    [Fact]
    public void FindFieldByOffsetOrContaining_OffsetBeforeAnyField_ReturnsNull()
    {
        var fields = new List<LiveFieldValue> { new() { Name = "A", Offset = 0x10 } };
        Assert.Null(LiveWalkerViewModel.FindFieldByOffsetOrContaining(fields, 0x4));
    }
}
