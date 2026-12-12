using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [LW-SUBSYSTEM-COLLECTION] An owner's subsystem map is a TMap&lt;UClass*, USubsystem*&gt; no property declares. The DLL
/// finds it by shape and publishes it two ways: a Locate step "(SubsystemCollection).Value" shaped like a reflected
/// TMap value step, and a synthetic MapProperty row of the same name at the same offset in the owner's walk.
///
/// <para>The shapes are from PUKEY GODDESS SHOT TRICK: the World holds its map at +0x9F0 and BCS_MainGameSubsystem in
/// slot 38; the GameInstance holds its map at +0x108 and BCS_PlayerProgressSubsystem in slot 7. A pair is 0x18 bytes
/// (key 8, value 8, hash links 8) and the value sits at +8, so slot 38's value is +0x398 and slot 7's is +0xB0.</para>
/// </summary>
public class SubsystemCollectionHopTests
{
    private const string MapField = "(SubsystemCollection)";
    private const string MapStep = MapField + ".Value";
    private const int Stride = 0x18;
    private const int ValueAt = 8;

    private const string World = "0x603BB0A0", MainSub = "0x70001000", OtherSub = "0x70001100",
                         Gi = "0x70002000", ProgSub = "0x70003000";
    private const string MainSubClass = "BCS_MainGameSubsystem";

    private static GWorldPathStep WorldMapStep(int index = 38) => new()
    {
        From = World, To = MainSub, FieldOffset = 0x9F0, FieldName = MapStep, FieldType = "MapProperty",
        InnerType = "ClassProperty → ObjectProperty", ElementIndex = index, ElemStride = Stride,
        ElemValueOffset = ValueAt, ToName = "BCS_MainGameSubsystem_0", ToClass = MainSubClass,
    };

    private static BreadcrumbItem GWorldRoot(string addr = World) => new()
    {
        Address = addr, Label = "GWorld", FieldName = "GWorld", FieldOffset = 0, IsPointerDeref = true,
    };

    private static List<BreadcrumbItem> Spine(params GWorldPathStep[] steps)
    {
        var spine = new List<BreadcrumbItem> { GWorldRoot() };
        foreach (var s in steps) spine.AddRange(LiveWalkerViewModel.PathStepToBreadcrumbs(s));
        return spine;
    }

    // The GameInstance two-hop: World -> OwningGameInstance (a reflected pointer) -> the GI's own map, slot 7.
    private static GWorldPathStep[] GiTwoHop() => new[]
    {
        new GWorldPathStep
        {
            From = World, To = Gi, FieldOffset = 0x1D8, FieldName = "OwningGameInstance",
            FieldType = "ObjectProperty", ToName = "GI_0", ToClass = "BP_GameInstance_C",
        },
        new GWorldPathStep
        {
            From = Gi, To = ProgSub, FieldOffset = 0x108, FieldName = MapStep, FieldType = "MapProperty",
            InnerType = "ClassProperty → ObjectProperty", ElementIndex = 7, ElemStride = Stride,
            ElemValueOffset = ValueAt, ToName = "BCS_PlayerProgressSubsystem_0",
            ToClass = "BCS_PlayerProgressSubsystem",
        },
    };

    private static ContainerElementValue Slot(int index, string value, string valueClass) => new()
    {
        Index = index, KeyPtrAddress = $"0xC{index:X}", KeyPtrName = valueClass, ValuePtrAddress = value,
        ValuePtrName = valueClass + "_0", ValuePtrClassName = valueClass,
    };

    /// <summary>The walk's synthetic row, as walk_instance sends it.</summary>
    private static LiveFieldValue SyntheticMapRow(int offset, params ContainerElementValue[] slots) => new()
    {
        Name = MapField, TypeName = "MapProperty", Offset = offset, Size = 0x50, IsSynthetic = true,
        MapCount = slots.Length, MapKeyType = "ClassProperty", MapValueType = "ObjectProperty",
        MapKeySize = 8, MapValueSize = 8, MapValueOffset = ValueAt, MapStride = Stride,
        MapDataAddr = "0x7FF000000000", MapElements = slots.ToList(),
    };

    // ── the path step becomes the two crumbs a reflected TMap value step becomes ──

    [Fact]
    public void PathStepToBreadcrumbs_SubsystemCollectionStep_SplitsInto9F0And398()
    {
        var crumbs = LiveWalkerViewModel.PathStepToBreadcrumbs(WorldMapStep());

        Assert.Equal(2, crumbs.Count);
        var container = crumbs[0];
        Assert.Equal(MapField, container.FieldName);
        Assert.Equal(0x9F0, container.FieldOffset);
        Assert.True(container.IsContainerView);
        Assert.Equal(World, container.Address);

        var element = crumbs[1];
        Assert.Equal("[38].Value", element.FieldName);
        Assert.Equal(0x398, element.FieldOffset);   // 38 * 0x18 + 8
        Assert.True(element.IsPointerDeref);
        Assert.False(element.IsHandleHop);
        Assert.Equal(MainSub, element.Address);
        Assert.Equal(MainSubClass, element.TargetClassName);
    }

    [Fact]
    public void GenerateHierarchicalXml_ThroughSubsystemCollection_ChainsFromGWorld_NoReRoot()
    {
        var spine = Spine(WorldMapStep());

        // A raw pointer chain: nothing in it to re-root at.
        Assert.Same(spine, CeXmlExportService.AnchorAtLastUnchainableHop(spine));

        var xml = CeXmlExportService.GenerateHierarchicalXml(
            "\"Game.exe\"+1000", "GWorld", spine,
            new List<LiveFieldValue> { new() { Name = "Coins", TypeName = "IntProperty", Offset = 0x30, Size = 4 } });

        int map = xml.IndexOf("<Address>+9F0</Address>", StringComparison.Ordinal);
        int slot = xml.IndexOf("<Address>+398</Address>", StringComparison.Ordinal);
        int leaf = xml.IndexOf("<Address>+30</Address>", StringComparison.Ordinal);
        Assert.True(map > 0, xml);
        Assert.True(slot > map, xml);
        Assert.True(leaf > slot, xml);
    }

    [Fact]
    public void GenerateGWorldWalkedSymbolXml_ThroughSubsystemCollection_ReadsPlus9F0ThenPlus398()
    {
        var xml = CeXmlExportService.GenerateGWorldWalkedSymbolXml(
            "MainGame", Spine(WorldMapStep()), useAob: false, aob: "", aobPos: 0, aobLen: 0,
            gworldSlotAddr: "0x7FF61234ABCD");

        int map = xml.IndexOf("readQword(addr + 0x9F0)", StringComparison.Ordinal);
        int slot = xml.IndexOf("readQword(addr + 0x398)", StringComparison.Ordinal);
        Assert.True(map > 0, xml);
        Assert.True(slot > map, xml);
        Assert.Contains("registerSymbol('MainGame', addr, true)", xml);
    }

    [Fact]
    public void GameInstanceTwoHop_ReadsOwningGameInstanceThenPlus108ThenPlusB0()
    {
        var spine = Spine(GiTwoHop());

        Assert.Equal(new[] { "GWorld", "OwningGameInstance", MapField, "[7].Value" },
                     spine.Select(b => b.FieldName).ToArray());
        Assert.Equal(new[] { 0, 0x1D8, 0x108, 0xB0 }, spine.Select(b => b.FieldOffset).ToArray());
        Assert.Same(spine, CeXmlExportService.AnchorAtLastUnchainableHop(spine));

        var lua = CeXmlExportService.GenerateGWorldWalkedSymbolXml(
            "Progress", spine, useAob: false, aob: "", aobPos: 0, aobLen: 0, gworldSlotAddr: "0x10");
        int gi = lua.IndexOf("readQword(addr + 0x1D8)", StringComparison.Ordinal);
        int map = lua.IndexOf("readQword(addr + 0x108)", StringComparison.Ordinal);
        int slot = lua.IndexOf("readQword(addr + 0xB0)", StringComparison.Ordinal);
        Assert.True(gi > 0, lua);
        Assert.True(map > gi, lua);
        Assert.True(slot > map, lua);
    }

    /// <summary>CE XML keeps the synthetic row: its offset and layout are real, so a table of the World offers the
    /// map as a node like any reflected TMap.</summary>
    [Fact]
    public void GenerateHierarchicalXml_KeepsTheSyntheticMapRow()
    {
        var xml = CeXmlExportService.GenerateHierarchicalXml(
            "\"Game.exe\"+1000", "GWorld", new List<BreadcrumbItem> { GWorldRoot() },
            new List<LiveFieldValue>
            {
                new() { Name = "AuthorityGameMode", TypeName = "ObjectProperty", Offset = 0x158, Size = 8 },
                SyntheticMapRow(0x9F0, Slot(38, MainSub, MainSubClass)),
            });

        Assert.Contains(MapField, xml, StringComparison.Ordinal);
        Assert.Contains("+9F0", xml, StringComparison.Ordinal);
    }

    // ── the walk's synthetic row is what the path's container crumb finds ──

    [Fact]
    public void MatchSpineField_SyntheticSubsystemRow_MatchesPathContainerCrumb()
    {
        var row = SyntheticMapRow(0x9F0, Slot(38, MainSub, MainSubClass));
        var walk = new InstanceWalkResult
        {
            Address = World, ClassName = "World",
            Fields = new()
            {
                new() { Name = "AuthorityGameMode", TypeName = "ObjectProperty", Offset = 0x158, Size = 8 },
                row,
            },
        };
        var containerCrumb = LiveWalkerViewModel.PathStepToBreadcrumbs(WorldMapStep())[0];

        Assert.Same(row, LiveWalkerViewModel.MatchSpineField(walk, containerCrumb));
        Assert.True(row.IsContainerNavigable);
    }

    // ── an element crumb resolves by its index, guarded by the class it reached ──

    private static LiveFieldValue Map(params ContainerElementValue[] slots) => SyntheticMapRow(0x9F0, slots);

    [Fact]
    public void ResolveContainerElementHop_Map_ValueByIndex()
    {
        var map = Map(Slot(5, OtherSub, "BCS_Other"), Slot(38, MainSub, MainSubClass));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value");

        Assert.NotNull(hop);
        Assert.Equal(MainSub, hop!.Value.Addr);
        Assert.Equal("", hop.Value.ClassAddr);
        Assert.Equal(38, hop.Value.Index);
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_IndexMoved_TakesUniqueMatch()
    {
        var map = Map(Slot(12, MainSub, MainSubClass), Slot(38, OtherSub, "BCS_Other"));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", MainSubClass);

        Assert.NotNull(hop);
        Assert.Equal(MainSub, hop!.Value.Addr);
        Assert.Equal(12, hop.Value.Index);
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_IndexStillHoldsTheClass_KeepsIndex()
    {
        // Two live objects of the class: the saved index decides, as it did before the guard.
        var map = Map(Slot(12, OtherSub, MainSubClass), Slot(38, MainSub, MainSubClass));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", MainSubClass);

        Assert.NotNull(hop);
        Assert.Equal(MainSub, hop!.Value.Addr);
        Assert.Equal(38, hop.Value.Index);
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_Ambiguous_ReturnsNull()
    {
        var map = Map(Slot(3, MainSub, MainSubClass), Slot(12, "0x70001200", MainSubClass),
                      Slot(38, OtherSub, "BCS_Other"));

        Assert.Null(LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", MainSubClass));
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_NoMatch_ReturnsNull()
    {
        var map = Map(Slot(38, OtherSub, "BCS_Other"));

        Assert.Null(LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", MainSubClass));
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_IndexGone_TakesUniqueMatch()
    {
        var map = Map(Slot(4, MainSub, MainSubClass), Slot(9, OtherSub, "BCS_Other"));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", MainSubClass);

        Assert.NotNull(hop);
        Assert.Equal(MainSub, hop!.Value.Addr);
        Assert.Equal(4, hop.Value.Index);
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_EmptyExpected_KeepsIndex()
    {
        var map = Map(Slot(12, MainSub, MainSubClass), Slot(38, OtherSub, "BCS_Other"));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 38, "[38].Value", "");

        Assert.NotNull(hop);
        Assert.Equal(OtherSub, hop!.Value.Addr);
        Assert.Equal(38, hop.Value.Index);
    }

    // ── a map cut at the walk's element limit: the class search sees only part of it ──

    /// <summary>A reflected TMap&lt;K, UObject*&gt; of 200 pairs, of which the walk lists the first few.</summary>
    private static LiveFieldValue TruncatedMap(params ContainerElementValue[] visible)
    {
        var map = SyntheticMapRow(0x9F0, visible);
        return new LiveFieldValue
        {
            Name = "Registry", TypeName = "MapProperty", Offset = map.Offset, Size = map.Size, MapCount = 200,
            MapKeyType = map.MapKeyType, MapValueType = map.MapValueType, MapKeySize = 8, MapValueSize = 8,
            MapValueOffset = ValueAt, MapStride = Stride, MapDataAddr = map.MapDataAddr, MapElements = map.MapElements,
        };
    }

    /// <summary>The saved slot is past the element limit: the one element of the class the walk lists is no evidence
    /// that it is the saved object, which may still sit in its slot unseen.</summary>
    [Fact]
    public void ResolveContainerElementHop_ClassGuard_SavedIndexPastTheLimit_ReturnsNull()
    {
        var map = TruncatedMap(Slot(3, OtherSub, "BCS_Other"), Slot(10, MainSub, MainSubClass));

        Assert.Null(LiveWalkerViewModel.ResolveContainerElementHop(map, 150, "[150].Value", MainSubClass));
    }

    /// <summary>The saved slot is listed but holds another class: the object may have moved past the limit, so a
    /// listed element of its class is no unique match.</summary>
    [Fact]
    public void ResolveContainerElementHop_ClassGuard_Truncated_SavedSlotHoldsAnotherClass_ReturnsNull()
    {
        var map = TruncatedMap(Slot(3, OtherSub, "BCS_Other"), Slot(10, MainSub, MainSubClass));

        Assert.Null(LiveWalkerViewModel.ResolveContainerElementHop(map, 3, "[3].Value", MainSubClass));
    }

    [Fact]
    public void ResolveContainerElementHop_ClassGuard_Truncated_SavedSlotStillHoldsTheClass_KeepsIndex()
    {
        var map = TruncatedMap(Slot(3, OtherSub, "BCS_Other"), Slot(10, MainSub, MainSubClass));

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 10, "[10].Value", MainSubClass);

        Assert.NotNull(hop);
        Assert.Equal(MainSub, hop!.Value.Addr);
        Assert.Equal(10, hop.Value.Index);
    }

    /// <summary>The guard reads a map's object VALUE classes; a ".Key" crumb reached the key's object, whose class
    /// the values do not carry, so it keeps resolving by its index.</summary>
    [Fact]
    public void ResolveContainerElementHop_KeyCrumb_IsNotGuardedByTheValuesClasses()
    {
        var map = new LiveFieldValue
        {
            Name = "Owners", TypeName = "MapProperty", MapCount = 1, MapKeyType = "ObjectProperty",
            MapValueType = "ObjectProperty", MapKeySize = 8, MapValueSize = 8, MapValueOffset = 8, MapStride = Stride,
            MapElements = new()
            {
                new()
                {
                    Index = 3, KeyPtrAddress = "0x7000AAA0", KeyPtrClassName = "BP_Key_C",
                    ValuePtrAddress = "0x7000BBB0", ValuePtrClassName = "BP_Value_C",
                },
            },
        };

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 3, "[3].Key", "BP_Key_C");

        Assert.NotNull(hop);
        Assert.Equal("0x7000AAA0", hop!.Value.Addr);
        Assert.Equal(3, hop.Value.Index);
    }

    /// <summary>An inline struct value has no object, so no class to check: the crumb resolves to the value's address
    /// in its slot, as before the guard.</summary>
    [Fact]
    public void ResolveContainerElementHop_StructValue_IsNotClassGuarded()
    {
        var map = new LiveFieldValue
        {
            Name = "Tunes", TypeName = "MapProperty", MapCount = 3, MapKeyType = "NameProperty",
            MapValueType = "StructProperty", MapValueStructAddr = "0x5EED0000", MapValueStructType = "FTune",
            MapKeySize = 8, MapValueSize = 0x10, MapValueOffset = 8, MapStride = Stride, MapDataAddr = "0x1000",
        };

        var hop = LiveWalkerViewModel.ResolveContainerElementHop(map, 2, "[2].Value", "Tune");

        Assert.NotNull(hop);
        Assert.Equal("0x1038", hop!.Value.Addr);   // 0x1000 + 2 * 0x18 + 8
        Assert.Equal("0x5EED0000", hop.Value.ClassAddr);
        Assert.Equal(2, hop.Value.Index);
    }

    // ── an owner whose only row is the synthetic one still gets Guess? ──

    private sealed class FillGapsStub : StubDumpService
    {
        public readonly List<bool> FillGapsAsked = new();
        public override Task<InstanceWalkResult> WalkInstanceAsync(string addr, string? classAddr = null,
            int arrayLimit = 64, int previewLimit = 2, bool fillGaps = false, bool lean = false,
            CancellationToken ct = default)
        {
            FillGapsAsked.Add(fillGaps);
            return base.WalkInstanceAsync(addr, classAddr, arrayLimit, previewLimit, fillGaps, lean, ct);
        }
    }

    /// <summary>No UPROPERTY, but a subsystem map: the walk is one synthetic row, which is not a reflected field, so
    /// the owner's bytes are as unexplained as they were without it and Guess? turns on as it would for zero rows.</summary>
    [Fact]
    public async Task Walk_OfAnOwnerWithOnlyTheSyntheticRow_AutoChecksGuess()
    {
        var dump = new FillGapsStub();
        dump.RegisterStruct("0x4000", new InstanceWalkResult
        {
            Address = "0x4000", Name = "Owner_0", ClassName = "BP_Owner_C", PropertiesSize = 0x200,
            Fields = new() { SyntheticMapRow(0x40, Slot(0, MainSub, MainSubClass)) },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        Assert.False(vm.FillGaps);

        await vm.NavigateToAddressCommand.ExecuteAsync("0x4000");

        Assert.True(vm.FillGaps);
        Assert.Contains(true, dump.FillGapsAsked);
    }

    /// <summary>A reflected field beside the synthetic row: the owner is explained, and Guess? stays as the user set
    /// it.</summary>
    [Fact]
    public async Task Walk_OfAnOwnerWithAReflectedFieldAndTheSyntheticRow_LeavesGuessOff()
    {
        var dump = new FillGapsStub();
        dump.RegisterStruct("0x4000", new InstanceWalkResult
        {
            Address = "0x4000", Name = "Owner_0", ClassName = "BP_Owner_C", PropertiesSize = 0x200,
            Fields = new()
            {
                new() { Name = "Coins", TypeName = "IntProperty", Offset = 0x30, Size = 4 },
                SyntheticMapRow(0x40, Slot(0, MainSub, MainSubClass)),
            },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));

        await vm.NavigateToAddressCommand.ExecuteAsync("0x4000");

        Assert.False(vm.FillGaps);
        Assert.DoesNotContain(true, dump.FillGapsAsked);
    }

    // ── a bookmark through the map re-resolves after a restart ──

    private const string LiveWorld = "0xA8B0";   // StubDumpService.WalkWorldAsync's world
    private const string LiveMain = "0x71001000", LiveOther = "0x71001100";

    private static (LiveWalkerViewModel vm, BookmarkSlot slot) BookmarkThroughTheMap(
        params ContainerElementValue[] liveSlots)
    {
        var dump = new StubDumpService();
        dump.RegisterStruct(LiveWorld, new InstanceWalkResult
        {
            Address = LiveWorld, Name = "World", ClassName = "World",
            Fields = new() { SyntheticMapRow(0x9F0, liveSlots) },
        });
        dump.RegisterStruct(LiveMain, new InstanceWalkResult
        {
            Address = LiveMain, Name = "BCS_MainGameSubsystem_0", ClassName = MainSubClass,
            Fields = new() { new() { Name = "Coins", TypeName = "IntProperty", Offset = 0x30, Size = 4, TypedValue = "7" } },
        });
        dump.RegisterStruct(LiveOther, new InstanceWalkResult
        {
            Address = LiveOther, Name = "BCS_Other_0", ClassName = "BCS_Other",
            Fields = new() { new() { Name = "Unrelated", TypeName = "IntProperty", Offset = 0x30, Size = 4 } },
        });

        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        var slot = vm.BookmarkSlots[0];
        slot.SavedClassName = MainSubClass;
        slot.SavedObjectName = "BCS_MainGameSubsystem_0";
        slot.SavedAddress = "0xDEADMAIN";   // the previous session's
        var saved = new List<BreadcrumbItem> { GWorldRoot("0xDEADWORLD") };
        saved.AddRange(LiveWalkerViewModel.PathStepToBreadcrumbs(WorldMapStep()));
        slot.SavedBreadcrumbs = saved;
        slot.SavedSelectedFields = new() { new BookmarkFieldRef("Coins", 0x30) };
        slot.IsOccupied = true;
        return (vm, slot);
    }

    [Fact]
    public async Task LoadBookmark_ThroughTheSubsystemMap_SameIndex_Reresolves()
    {
        var (vm, slot) = BookmarkThroughTheMap(Slot(5, LiveOther, "BCS_Other"), Slot(38, LiveMain, MainSubClass));

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Equal(MainSubClass, vm.CurrentClassName);
        Assert.Equal(LiveMain, vm.Breadcrumbs[^1].Address);
        Assert.Equal("[38].Value", vm.Breadcrumbs[^1].FieldName);
        Assert.Equal(0x398, vm.Breadcrumbs[^1].FieldOffset);
        Assert.DoesNotContain("stale", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>The subsystem sits in another slot after the restart: the class guard finds it, and the element crumb
    /// names the slot it is in now -- a CE export from the restored view must read +0x80, not the old +0x398.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughTheSubsystemMap_IndexMoved_FollowsTheClassAndRenamesTheSlot()
    {
        var (vm, slot) = BookmarkThroughTheMap(Slot(5, LiveMain, MainSubClass), Slot(38, LiveOther, "BCS_Other"));

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Equal(MainSubClass, vm.CurrentClassName);
        var leaf = vm.Breadcrumbs[^1];
        Assert.Equal(LiveMain, leaf.Address);
        Assert.Equal("[5].Value", leaf.FieldName);
        Assert.Equal("[5].Value", leaf.Label);
        Assert.Equal(5 * Stride + ValueAt, leaf.FieldOffset);
        Assert.Equal(MapField, vm.Breadcrumbs[^2].FieldName);
        Assert.Equal(0x9F0, vm.Breadcrumbs[^2].FieldOffset);
        Assert.DoesNotContain("stale", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // ── a bookmark through a map the user's Array Limit cuts short ──

    /// <summary>Lists the World's map up to the walk's element limit, as the DLL does, and records each limit asked
    /// for the World.</summary>
    private sealed class LimitedMapStub : StubDumpService
    {
        private readonly ContainerElementValue[] _slots;
        private readonly int _mapCount;
        public readonly List<int> WorldLimitsAsked = new();

        public LimitedMapStub(int mapCount, params ContainerElementValue[] slots)
        {
            _mapCount = mapCount;
            _slots = slots;
        }

        public override Task<InstanceWalkResult> WalkInstanceAsync(string addr, string? classAddr = null,
            int arrayLimit = 64, int previewLimit = 2, bool fillGaps = false, bool lean = false,
            CancellationToken ct = default)
        {
            if (addr != LiveWorld) return base.WalkInstanceAsync(addr, classAddr, arrayLimit, previewLimit, fillGaps, lean, ct);
            WorldLimitsAsked.Add(arrayLimit);
            var row = SyntheticMapRow(0x9F0, _slots.Take(Math.Min(arrayLimit, 16384)).ToArray());
            row.MapCount = _mapCount;
            return Task.FromResult(new InstanceWalkResult
            {
                Address = LiveWorld, Name = "World", ClassName = "World", Fields = new() { row },
            });
        }
    }

    private static (LiveWalkerViewModel vm, BookmarkSlot slot, LimitedMapStub dump) BookmarkThroughALimitedMap(
        int userLimit, int mapCount, params ContainerElementValue[] liveSlots)
    {
        var dump = new LimitedMapStub(mapCount, liveSlots);
        dump.RegisterStruct(LiveMain, new InstanceWalkResult
        {
            Address = LiveMain, Name = "BCS_MainGameSubsystem_0", ClassName = MainSubClass,
            Fields = new() { new() { Name = "Coins", TypeName = "IntProperty", Offset = 0x30, Size = 4, TypedValue = "7" } },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()))
        {
            ArrayLimit = userLimit,
        };
        var slot = vm.BookmarkSlots[0];
        slot.SavedClassName = MainSubClass;
        slot.SavedObjectName = "BCS_MainGameSubsystem_0";
        slot.SavedAddress = "0xDEADMAIN";
        var saved = new List<BreadcrumbItem> { GWorldRoot("0xDEADWORLD") };
        saved.AddRange(LiveWalkerViewModel.PathStepToBreadcrumbs(WorldMapStep()));
        slot.SavedBreadcrumbs = saved;
        slot.SavedSelectedFields = new() { new BookmarkFieldRef("Coins", 0x30) };
        slot.IsOccupied = true;
        return (vm, slot, dump);
    }

    /// <summary>The subsystem moved to a slot past the user's limit of 2: the class search needs the whole map, so the
    /// re-resolve lists it once in full and follows the class to the slot it is in now.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughAMapCutByTheArrayLimit_IndexMoved_RewalksInFullAndFollowsTheClass()
    {
        var (vm, slot, dump) = BookmarkThroughALimitedMap(2, 5,
            Slot(0, "0x71000000", "BCS_A"), Slot(1, "0x71000100", "BCS_B"), Slot(2, "0x71000200", "BCS_C"),
            Slot(3, LiveOther, "BCS_Other"), Slot(4, LiveMain, MainSubClass));

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Equal(MainSubClass, vm.CurrentClassName);
        var leaf = vm.Breadcrumbs[^1];
        Assert.Equal(LiveMain, leaf.Address);
        Assert.Equal("[4].Value", leaf.FieldName);
        Assert.Equal(4 * Stride + ValueAt, leaf.FieldOffset);
        Assert.DoesNotContain("stale", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.Single(dump.WorldLimitsAsked, l => l >= 5);
    }

    /// <summary>The restored container crumb holds the map the element was found in, so Back onto it lists the slot
    /// the view now stands on rather than the part the user's limit showed.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughAMapCutByTheArrayLimit_ContainerCrumbHoldsTheWholeMap()
    {
        var (vm, slot, _) = BookmarkThroughALimitedMap(2, 5,
            Slot(0, "0x71000000", "BCS_A"), Slot(1, "0x71000100", "BCS_B"), Slot(2, "0x71000200", "BCS_C"),
            Slot(3, LiveOther, "BCS_Other"), Slot(4, LiveMain, MainSubClass));

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        var container = vm.Breadcrumbs[^2];
        Assert.True(container.IsContainerView);
        Assert.NotNull(container.ContainerField);
        Assert.Contains(container.ContainerField!.MapElements!, e => e.Index == 4);
    }

    /// <summary>A map that lists none of its elements was not cut by the limit (its pairs are withheld, as for a
    /// compact set): a bigger limit lists none either, so no second walk is spent on it.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughAMapThatListsNoElements_DoesNotRewalk()
    {
        var (vm, slot, dump) = BookmarkThroughALimitedMap(2, 5);

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Contains("stale", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain(dump.WorldLimitsAsked, l => l > 2);
    }

    /// <summary>A map larger than the walk can list at all: no re-walk can show the whole of it, so the bookmark
    /// reports stale rather than pick the one listed element of the class.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughAMapLargerThanAnyWalkLists_StaysStale()
    {
        var (vm, slot, dump) = BookmarkThroughALimitedMap(2, 16385,
            Slot(0, LiveOther, "BCS_Other"), Slot(1, LiveMain, MainSubClass));

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Contains("stale", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.NotEqual(LiveMain, vm.Breadcrumbs[^1].Address);
        Assert.DoesNotContain(dump.WorldLimitsAsked, l => l > 2);
    }

    // ── a Locate through the map, in the view ──

    private sealed class SubsystemPathStub : StubDumpService
    {
        public override Task<GWorldPathResult> FindPathFromGWorldAsync(
            string target, string? objectAddr = null, int maxDepth = 5, CancellationToken ct = default,
            string rootKind = "gworld", bool deep = false, int containerDepth = 1)
            => Task.FromResult(new GWorldPathResult
            {
                Found = true, Status = "ok", RootAddr = World, RootName = "LV_Bar",
                TargetObj = MainSub, TargetName = "BCS_MainGameSubsystem_0", TargetClass = MainSubClass,
                Depth = 1, Steps = new List<GWorldPathStep> { WorldMapStep() },
            });
    }

    private static (LiveWalkerViewModel vm, MockPlatformService platform, MockLoggingService log) MakeLocateVm()
    {
        var dump = new SubsystemPathStub();
        dump.RegisterStruct(World, new InstanceWalkResult
        {
            Address = World, Name = "LV_Bar", ClassName = "World",
            Fields = new()
            {
                new() { Name = "AuthorityGameMode", TypeName = "ObjectProperty", Offset = 0x158, Size = 8 },
                SyntheticMapRow(0x9F0, Slot(5, OtherSub, "BCS_Other"), Slot(38, MainSub, MainSubClass)),
            },
        });
        dump.RegisterStruct(MainSub, new InstanceWalkResult
        {
            Address = MainSub, Name = "BCS_MainGameSubsystem_0", ClassName = MainSubClass,
            Fields = new() { new() { Name = "Coins", TypeName = "IntProperty", Offset = 0x30, Size = 4 } },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var log = new MockLoggingService();
        return (new LiveWalkerViewModel(dump, log, platform), platform, log);
    }

    [Fact]
    public async Task CopyCeXml_ThroughSubsystemCollection_ChainsFromGWorld_WithoutReanchoring()
    {
        var (vm, platform, log) = MakeLocateVm();
        await vm.LocateInGWorldAsync(MainSub, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        var xml = platform.LastClipboard;
        Assert.True(xml != null, $"export copied nothing - status='{vm.StatusText}' error='{vm.ErrorMessage}'");
        int map = xml!.IndexOf("+9F0", StringComparison.OrdinalIgnoreCase);
        int slot = xml.IndexOf("+398", StringComparison.OrdinalIgnoreCase);
        Assert.True(map > 0, xml);
        Assert.True(slot > map, xml);
        Assert.DoesNotContain(log.Messages, m => m.Contains("re-anchored", StringComparison.Ordinal));
    }

    /// <summary>Back onto the path-built container crumb shows the map's slots, not the World's grid: the crumb finds
    /// the walk's synthetic row by name and offset.</summary>
    [Fact]
    public async Task Back_OntoTheContainerCrumb_ShowsTheSubsystemSlots()
    {
        var (vm, _, _) = MakeLocateVm();
        await vm.LocateInGWorldAsync(MainSub, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);
        Assert.Equal(MainSubClass, vm.CurrentClassName);

        await vm.GoBackCommand.ExecuteAsync(null);

        Assert.Equal(MapField, vm.Breadcrumbs[^1].FieldName);
        Assert.Contains(vm.Fields, f => f.Name.StartsWith("[38] ", StringComparison.Ordinal));
        Assert.Contains(vm.Fields, f => f.Name.StartsWith("[5] ", StringComparison.Ordinal));
        Assert.DoesNotContain(vm.Fields, f => f.Name == "AuthorityGameMode");
    }
}
