using System.IO;
using System.Linq;
using System.Text.Json.Nodes;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [FIXED-ARRAY-PAST-FIRST-2026-12-23] A property declared as an array (<c>int32 Stats[3]</c>): one row in the Live
/// Walker that opens into a row per value, each value an ordinary field of the object at its own offset wherever a walk
/// is searched, bookmarked or exported.
/// </summary>
public sealed class FixedArrayRowsTests : IDisposable
{
    private const string Pawn = "0x10000", KitClass = "0x7000";
    private readonly string _dir = Path.Combine(Path.GetTempPath(), "UE5CEDumperTests_" + Guid.NewGuid().ToString("N"));

    public void Dispose()
    {
        try { if (Directory.Exists(_dir)) Directory.Delete(_dir, recursive: true); }
        catch { /* a WAL file may linger; best effort */ }
    }

    // ---- the object under test ----
    //
    // int32 Health @0x10; int32 Stats[3] @0x20; FKit Kits[2] @0x30 (8 bytes each); AActor* Slots[2] @0x40;
    // TArray<int32> Bags[2] @0x50; int32 Last @0x70

    private static LiveFieldValue Int(string name, int offset, string value, bool element = false) => new()
    {
        Name = name, TypeName = "IntProperty", Offset = offset, Size = 4, TypedValue = value, HexValue = "00000000",
        IsFixedElement = element,
    };

    private static LiveFieldValue Array(string name, string type, int offset, int size, int count,
                                        params LiveFieldValue[] values) => new()
    {
        Name = name, TypeName = type, Offset = offset, Size = size, FixedCount = count, FixedElements = values.ToList(),
    };

    private static LiveFieldValue Kit(int i) => new()
    {
        Name = $"Kits[{i}]", TypeName = "StructProperty", Offset = 0x30 + 8 * i, Size = 8, StructTypeName = "Kit",
        StructClassAddr = KitClass, StructDataAddr = $"0x{0x10030 + 8 * i:X}", IsFixedElement = true,
    };

    private static LiveFieldValue Slot(int i) => new()
    {
        Name = $"Slots[{i}]", TypeName = "ObjectProperty", Offset = 0x40 + 8 * i, Size = 8, PtrAddress = $"0x{0x40000 + 0x1000 * i:X}",
        PtrName = $"Gun_{i}", PtrClassName = "Gun", IsFixedElement = true,
    };

    private static LiveFieldValue Bag(int i) => new()
    {
        Name = $"Bags[{i}]", TypeName = "ArrayProperty", Offset = 0x50 + 16 * i, Size = 16, ArrayCount = 2,
        ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayDataAddr = $"0x{0x50000 + 0x1000 * i:X}", IsFixedElement = true,
        ArrayElements = new() { new() { Index = 0, Value = "5" }, new() { Index = 1, Value = "6" } },
    };

    private static InstanceWalkResult Walk(string second = "20") => new()
    {
        Address = Pawn, Name = "Pawn_0", ClassName = "Pawn_C", ClassAddr = "0x900",
        Fields = new()
        {
            Int("Health", 0x10, "100"),
            Array("Stats", "IntProperty", 0x20, 4, 3,
                Int("Stats[0]", 0x20, "10", true), Int("Stats[1]", 0x24, second, true), Int("Stats[2]", 0x28, "30", true)),
            Array("Kits", "StructProperty", 0x30, 8, 2, Kit(0), Kit(1)),
            Array("Slots", "ObjectProperty", 0x40, 8, 2, Slot(0), Slot(1)),
            Array("Bags", "ArrayProperty", 0x50, 16, 2, Bag(0), Bag(1)),
            Int("Last", 0x70, "7"),
        },
    };

    private sealed class Dump : StubDumpService
    {
        public override Task<GWorldPathResult> FindPathFromGWorldAsync(string target, string? objectAddr = null,
            int maxDepth = 5, CancellationToken ct = default, string rootKind = "gworld", bool deep = false, int containerDepth = 1)
            => Task.FromResult(new GWorldPathResult
            {
                Found = true, Status = "ok", RootAddr = "0x9000", RootName = "World", TargetObj = Pawn, TargetName = "Pawn_0",
                Depth = 1,
                Steps = new()
                {
                    new() { From = "0x9000", To = Pawn, FieldOffset = 0x30, FieldName = "Pawn", FieldType = "ObjectProperty", ToName = "Pawn_0" },
                },
            });
    }

    private Dump _dump = new();
    private MockPlatformService _platform = new(Path.GetTempPath());

    private async Task<LiveWalkerViewModel> Walker(InstanceWalkResult? walk = null)
    {
        _dump.RegisterStruct(Pawn, walk ?? Walk());
        for (int i = 0; i < 2; i++)
        {
            var kit = $"0x{0x10030 + 8 * i:X}";
            _dump.RegisterStruct(kit, new InstanceWalkResult
            {
                Address = kit, Name = "Kit", ClassName = "Kit",
                Fields = new() { Int("Count", 0, $"{i + 1}"), Int("Price", 4, "9") },
            });
            _dump.RegisterStruct($"0x{0x40000 + 0x1000 * i:X}", new InstanceWalkResult
            {
                Address = $"0x{0x40000 + 0x1000 * i:X}", Name = $"Gun_{i}", ClassName = "Gun",
                Fields = new() { Int("Ammo", 0x18, "12") },
            });
        }
        var vm = new LiveWalkerViewModel(_dump, new MockLoggingService(), _platform);
        await vm.NavigateToAddressCommand.ExecuteAsync(Pawn);
        return vm;
    }

    private static LiveFieldValue Row(LiveWalkerViewModel vm, string name) => vm.Fields.Single(f => f.Name == name);
    private static string[] Names(LiveWalkerViewModel vm) => vm.Fields.Select(f => f.Name).ToArray();
    private static readonly string[] Folded = { "Health", "Stats", "Kits", "Slots", "Bags", "Last" };
    private static readonly string[] StatsOpen =
        { "Health", "Stats", "Stats[0]", "Stats[1]", "Stats[2]", "Kits", "Slots", "Bags", "Last" };

    // ---- the reply ----

    private static async Task<List<LiveFieldValue>> Parse(JsonObject field)
    {
        var pipe = new MockPipeClient();
        pipe.SetHandler(_ => new JsonObject
        {
            ["ok"] = true, ["addr"] = Pawn, ["name"] = "Pawn_0", ["class"] = "Pawn_C", ["fields"] = new JsonArray { field },
        });
        var service = new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance);
        return (await service.WalkInstanceAsync(Pawn, ct: TestContext.Current.CancellationToken)).Fields;
    }

    private static JsonObject IntJson(string name, int offset, string value) => new()
    {
        ["name"] = name, ["type"] = "IntProperty", ["offset"] = offset, ["size"] = 4, ["value"] = value, ["hex"] = "0A000000",
    };

    [Fact]
    public async Task TheRowOfAnArray_HoldsItsValuesAndNoneOfItsOwn()
    {
        var f = IntJson("Stats", 0x20, "10");
        f["fixed_count"] = 3;
        f["fixed_elements"] = new JsonArray { IntJson("Stats[0]", 0x20, "10"), IntJson("Stats[1]", 0x24, "20"), IntJson("Stats[2]", 0x28, "30") };

        var row = Assert.Single(await Parse(f));
        Assert.True(row.IsFixedArray);
        Assert.False(row.IsFixedElement);
        Assert.Equal(3, row.FixedCount);
        Assert.Equal("", row.TypedValue);   // the first value's, which its own row has
        Assert.Equal("", row.HexValue);
        Assert.Equal("[3 x IntProperty (4B), fixed] = [10, 20, 30]", row.DisplayValue);
        Assert.Equal(new[] { 0x20, 0x24, 0x28 }, row.FixedElements!.Select(e => e.Offset));
        Assert.All(row.FixedElements!, e => { Assert.True(e.IsFixedElement); Assert.False(e.IsFixedArray); Assert.Null(e.FixedArrayCut); });
    }

    [Fact]
    public async Task AnArrayTheLimitCut_SaysSoOnItsFirstValue()
    {
        var f = IntJson("Stats", 0x20, "10");
        f["fixed_count"] = 9;
        f["fixed_elements"] = new JsonArray { IntJson("Stats[0]", 0x20, "10"), IntJson("Stats[1]", 0x24, "20") };

        var row = Assert.Single(await Parse(f));
        Assert.Equal(("Stats", 2, 9), row.FixedElements![0].FixedArrayCut);
        Assert.Null(row.FixedElements[1].FixedArrayCut);
        Assert.EndsWith("= [10, 20, ...]", row.DisplayValue);
    }

    [Fact]
    public async Task AnOlderDllsRow_IsTheFirstValueAsBefore()
    {
        var row = Assert.Single(await Parse(IntJson("Stats", 0x20, "10")));
        Assert.False(row.IsFixedArray);
        Assert.Equal("10", row.DisplayValue);
    }

    // ---- the helpers ----

    [Fact]
    public void Expand_PutsTheValuesInPlaceOfTheirArray_Once()
    {
        var stats = Walk().Fields[1];
        var health = Int("Health", 0x10, "1");
        var values = new[] { "Health", "Stats[0]", "Stats[1]", "Stats[2]" };
        Assert.Equal(values, FixedArrays.Expand(new List<LiveFieldValue> { health, stats }).Select(f => f.Name));
        // An opened array's values are in the grid beside it.
        var opened = new List<LiveFieldValue> { health, stats };
        opened.AddRange(stats.FixedElements!);
        Assert.Equal(values, FixedArrays.Expand(opened).Select(f => f.Name));
        // A value chosen without its array stays.
        var alone = new List<LiveFieldValue> { stats.FixedElements![1] };
        Assert.Same(alone, FixedArrays.Expand(alone));
        Assert.Equal(new[] { "Stats", "Stats[0]", "Stats[1]", "Stats[2]" },
                     FixedArrays.WithElements(new[] { stats }).Select(f => f.Name));
    }

    // ---- the grid ----

    [Fact]
    public async Task OpeningTheRow_ListsTheValuesBelowIt_AndClosingPutsThemAway()
    {
        var vm = await Walker();
        Assert.Equal(Folded, Names(vm));
        var stats = Row(vm, "Stats");
        Assert.False(stats.IsEditable);
        Assert.Equal("\u25B8", stats.FixedArrayGlyph);

        vm.ToggleFixedArrayCommand.Execute(stats);
        Assert.Equal(StatsOpen, Names(vm));
        Assert.Equal("\u25BE", stats.FixedArrayGlyph);
        var second = Row(vm, "Stats[1]");
        Assert.Equal("0x10024", second.FieldAddress);
        Assert.True(second.IsEditable);

        vm.SelectedField = second;
        vm.ToggleFixedArrayCommand.Execute(stats);
        Assert.Equal(Folded, Names(vm));
        Assert.Same(stats, vm.SelectedField);
    }

    [Fact]
    public async Task TwoOpenArrays_CloseOneByOne()
    {
        var vm = await Walker();
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Kits"));
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        Assert.Equal(new[] { "Health", "Stats", "Kits", "Kits[0]", "Kits[1]", "Slots", "Bags", "Last" }, Names(vm));
    }

    [Fact]
    public async Task ARefresh_KeepsTheRowsAndTakesTheNewValues()
    {
        var vm = await Walker();
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        var rows = vm.Fields.ToList();

        _dump.RegisterStruct(Pawn, Walk(second: "77"));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Equal(rows, vm.Fields);          // the same row objects: the grid did not move
        Assert.Equal("77", Row(vm, "Stats[1]").TypedValue);
        Assert.Contains("[10, 77, 30]", Row(vm, "Stats").DisplayValue);
    }

    [Fact]
    public async Task LeavingAndComingBack_KeepsTheArrayOpen()
    {
        var vm = await Walker();
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Slots"));
        await vm.NavigateToFieldCommand.ExecuteAsync(Row(vm, "Slots[1]"));
        Assert.Equal("Gun_1", vm.CurrentObjectName);
        Assert.Equal(("Slots[1]", 0x48), (vm.Breadcrumbs[^1].FieldName, vm.Breadcrumbs[^1].FieldOffset));
        await vm.GoBackCommand.ExecuteAsync(null);
        Assert.Contains("Slots[1]", Names(vm));
    }

    [Fact]
    public async Task OpeningAnArrayTheLimitCut_SaysHowManyAreHere()
    {
        var vm = await Walker(new InstanceWalkResult
        {
            Address = Pawn, Name = "Pawn_0", ClassName = "Pawn_C",
            Fields = new() { Array("Stats", "IntProperty", 0x20, 4, 100, Int("Stats[0]", 0x20, "10", true), Int("Stats[1]", 0x24, "20", true)) },
        });
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        Assert.Contains("2", vm.StatusText);
        Assert.Contains("100", vm.StatusText);
    }

    [Fact]
    public async Task ASearch_MarksTheValuesOfAnOpenedArray()
    {
        var vm = await Walker();
        vm.SearchText = "Stats[";
        Assert.Equal(0, vm.SearchMatchCount);
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        Assert.Equal(3, vm.SearchMatchCount);
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        Assert.Equal(0, vm.SearchMatchCount);
    }

    // ---- landing on a value ----

    [Theory]
    [InlineData("Stats[2]", 0x28, "Stats[2]", "Pawn_0")]
    [InlineData("Kits[1].Count", 0x38, "Count", "Kits[1] (Kit)")]
    [InlineData("Bags[1][1]", 0, "[1]", "Bags[1]")]
    [InlineData("Health", 0x10, "Health", "Pawn_0")]
    [InlineData("", 0x24, "Stats[1]", "Pawn_0")]      // by offset alone: past the first value it is that value's row
    [InlineData("", 0x26, "Stats[1]", "Pawn_0")]
    [InlineData("", 0x20, "Stats", "Pawn_0")]
    public async Task GoToAField_LandsOnTheValue(string path, int offset, string want, string where)
    {
        var vm = await Walker();
        await vm.NavigateToInstanceFieldAsync(Pawn, offset, path);
        Assert.Equal(want, vm.SelectedField?.Name);
        Assert.Contains(vm.SelectedField, vm.Fields);
        Assert.Equal(where, vm.CurrentObjectName);
        if (path == "Kits[1].Count") Assert.Equal("2", vm.SelectedField!.TypedValue);   // the second kit's, not the first's
    }

    [Fact]
    public async Task GoToAValueTheLimitLeftOut_SelectsItsArray()
    {
        var vm = await Walker();
        await vm.NavigateToInstanceFieldAsync(Pawn, 0x20 + 4 * 7, "Stats[7]");
        Assert.Equal("Stats", vm.SelectedField?.Name);
    }

    // Eight values of which three were loaded, then a field: the bytes of the sixth are the array's, not that field's
    // and not the third value's.
    private static InstanceWalkResult CutWalk() => new()
    {
        Address = Pawn, Name = "Pawn_0", ClassName = "Pawn_C", ClassAddr = "0x900",
        Fields = new()
        {
            Int("Health", 0x10, "100"),
            Array("Stats", "IntProperty", 0x20, 4, 8,
                Int("Stats[0]", 0x20, "10", true), Int("Stats[1]", 0x24, "20", true), Int("Stats[2]", 0x28, "30", true)),
            Int("Last", 0x40, "7"),
        },
    };

    [Theory]
    [InlineData("Stats[5]", 0x34, "Stats", "(drill into Stats[5] manually)")]
    [InlineData("Stats[2]", 0x28, "Stats[2]", "landed on Stats[2]")]
    [InlineData("", 0x34, "Stats", "Located via")]
    [InlineData("", 0x40, "Last", "Located via")]
    public async Task Locate_AValueTheLimitLeftOut_SelectsItsArrayAndDoesNotSayItLanded(string path, int offset, string want, string says)
    {
        var vm = await Walker(CutWalk());
        await vm.LocateInGWorldAsync(Pawn, offset, path, stopAtParent: false, TestContext.Current.CancellationToken);
        Assert.Equal(want, vm.SelectedField?.Name);
        Assert.Contains(says, vm.StatusText);
    }

    [Theory]
    [InlineData(4, "Stats[1]", "landed on")]
    [InlineData(20, "Stats", "drilled 0/1")]
    public async Task AnAddressInsideAnElementsFixedArray_OpensOnTheValue(int intra, string want, string says)
    {
        const string units = "0x60000";
        _dump.RegisterStruct(units, new InstanceWalkResult
        {
            Address = units, Name = "Unit", ClassName = "Unit",
            Fields = new() { Array("Stats", "IntProperty", 0, 4, 8, Int("Stats[0]", 0, "1", true), Int("Stats[1]", 4, "2", true)), Int("Life", 0x20, "9") },
        });
        var walk = CutWalk();
        walk.Fields.Add(new LiveFieldValue
        {
            Name = "Units", TypeName = "ArrayProperty", Offset = 0x50, Size = 16, ArrayCount = 1, ArrayInnerType = "StructProperty",
            ArrayElemSize = 0x24, ArrayElements = new() { new() { Index = 0, Value = "{}" } }, ArrayDataAddr = units, ArrayStructType = "Unit", ArrayStructClassAddr = "0x901",
        });
        var vm = await Walker(walk);
        await vm.LocateContainerInGWorldAsync(new ContainerMatch
        {
            OwnerAddress = Pawn, OwnerName = "Pawn_0", FieldName = "Units", FieldType = "ArrayProperty", ElementIndex = 0,
            ElementSize = 0x24, IntraOffset = intra,
        }, TestContext.Current.CancellationToken);
        Assert.Equal(want, vm.SelectedField?.Name);
        Assert.Contains(says, vm.StatusText);
    }

    [Theory]
    [InlineData("Slots[1]", -1, "Slots[1]")]
    [InlineData("Bags[1]", 1, "[1]")]
    public async Task AReferencesOwner_OpensOnTheValueThatHoldsIt(string field, int element, string want)
    {
        var vm = await Walker();
        await vm.OpenReferenceOwnerCommand.ExecuteAsync(new ReferenceMatch
        {
            OwnerAddress = Pawn, OwnerName = "Pawn_0", OwnerClassName = "Pawn_C", FieldName = field, ElementIndex = element,
            FieldType = element < 0 ? "ObjectProperty" : "ArrayProperty",
        });
        Assert.Equal(want, vm.SelectedField?.Name);
    }

    [Theory]
    [InlineData("Bags[1]", "[1]", "Bags[1]")]
    public async Task AnAddressInsideAValuesContainer_IsReached(string field, string want, string container)
    {
        var vm = await Walker();
        await vm.LocateContainerInGWorldAsync(new ContainerMatch
        {
            OwnerAddress = Pawn, OwnerName = "Pawn_0", FieldName = field, FieldType = "ArrayProperty", ElementIndex = 1, ElementSize = 4,
        }, TestContext.Current.CancellationToken);
        Assert.Equal(want, vm.SelectedField?.Name);
        Assert.Equal(container, vm.Breadcrumbs[^1].FieldName);
    }

    // ---- bookmarks ----

    [Theory]
    [InlineData("Slots[1]", 0x48, "Gun_1")]
    [InlineData("Slots", 0x40, "Gun_0")]     // saved when an array's row was its first value
    public async Task ABookmarkThroughAValue_FindsItAgainAfterARestart(string crumb, int offset, string gun)
    {
        var vm = await Walker();
        _dump.RegisterStruct("0xA8B0", new InstanceWalkResult
        {
            Name = "World", ClassName = "World", Address = "0xA8B0",
            Fields = new() { new() { Name = "Pawn", Offset = 0x30, TypeName = "ObjectProperty", PtrAddress = Pawn } },
        });
        var slot = vm.BookmarkSlots[0];
        slot.SavedClassName = "Gun";
        slot.SavedObjectName = gun;
        slot.SavedAddress = "0xDEAD";
        slot.SavedBreadcrumbs = new List<BreadcrumbItem>
        {
            new() { Address = "0xDEADWORLD", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
            new() { Address = "0xDEADPAWN", Label = "Pawn", FieldName = "Pawn", FieldOffset = 0x30, IsPointerDeref = true, TargetClassName = "Pawn_C" },
            new() { Address = "0xDEAD", Label = crumb, FieldName = crumb, FieldOffset = offset, IsPointerDeref = true, TargetClassName = "Gun" },
        };
        slot.IsOccupied = true;

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);
        Assert.Equal(gun, vm.CurrentObjectName);
    }

    [Fact]
    public async Task ABookmarksSelectedValue_IsListedWhenItOpens()
    {
        var vm = await Walker();
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        vm.SelectedField = Row(vm, "Stats[1]");
        var slot = vm.BookmarkSlots[0];
        vm.SaveBookmarkToSlotCommand.Execute(slot);
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));

        string[] listed = System.Array.Empty<string>();
        vm.RestoreBookmarkView += (_, _, _) => listed = Names(vm);
        await vm.LoadBookmarkCommand.ExecuteAsync(slot);
        Assert.Contains("Stats[1]", listed);
    }

    // ---- exports ----

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task CopyCeXml_HasEveryValueAtItsOffset(bool open)
    {
        var vm = await Walker();
        if (open) vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        await vm.ExportCeXmlCommand.ExecuteAsync(null);
        AssertStats(_platform.LastClipboard, 1);
    }

    [Theory]
    [InlineData("Stats", 1, 1, 1)]
    [InlineData("Stats[1]", 0, 1, 0)]
    public async Task CopyCeField_HasTheValuesChosen(string chosen, int first, int second, int third)
    {
        var vm = await Walker();
        vm.ToggleFixedArrayCommand.Execute(Row(vm, "Stats"));
        vm.SelectedField = Row(vm, chosen);
        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
        var xml = _platform.LastClipboard!;
        Assert.Equal((first, second, third), (Count(xml, "Stats[0]"), Count(xml, "Stats[1]"), Count(xml, "Stats[2]")));
        Assert.Contains("<Address>+24</Address>", xml);
    }

    [Fact]
    public async Task InstanceFindersExport_HasEveryValueToo()
    {
        _dump.RegisterStruct(Pawn, Walk());
        var vm = new InstanceFinderViewModel(_dump, new MockLoggingService(), _platform);
        vm.SelectedInstance = new InstanceResult { Address = Pawn, Name = "Pawn_0", ClassName = "Pawn_C" };
        Assert.Equal(Folded, vm.Fields.Select(f => f.Name));
        await vm.ExportCeXmlCommand.ExecuteAsync(null);
        AssertStats(_platform.LastClipboard, 1);
    }

    private static int Count(string text, string name) => text.Split($"\"{name}\"").Length - 1;

    private static void AssertStats(string? xml, int times)
    {
        Assert.NotNull(xml);
        foreach (var (name, offset) in new[] { ("Stats[0]", "20"), ("Stats[1]", "24"), ("Stats[2]", "28") })
        {
            Assert.Equal(times, Count(xml, name));
            int at = xml.IndexOf($"\"{name}\"", StringComparison.Ordinal);
            var record = xml[at..xml.IndexOf("</CheatEntry>", at, StringComparison.Ordinal)];
            Assert.Contains($"<Address>+{offset}</Address>", record);
            Assert.DoesNotContain("<Offset>", record);   // a value lies in the object: nothing to follow
        }
    }

    [Fact]
    public async Task ACsx_HasEveryValueAtItsOffset()
    {
        var vm = await Walker();
        var csx = await CsxExportService.GenerateCsxAsync(_dump, "Pawn_C", vm.Fields.ToList(), ct: TestContext.Current.CancellationToken);
        foreach (var (name, offset) in new[] { ("Stats[0]", 0x20), ("Stats[1]", 0x24), ("Stats[2]", 0x28), ("Slots[1]", 0x48) })
        {
            var element = Assert.Single(csx.Split('\n'), l => l.Contains($"\"{name}", StringComparison.Ordinal) && l.Contains("<Element", StringComparison.Ordinal));
            Assert.Contains($"Offset=\"{offset}\"", element);
        }
        // The two kits' fields are told apart by the value they are in.
        Assert.Contains("Kits[0]", csx);
        Assert.Contains("Kits[1]", csx);
        Assert.Contains($"Offset=\"{0x38}\"", csx);
    }

    [Fact]
    public void TheLimitWarning_CountsAnArrayCutShort()
    {
        var first = new LiveFieldValue { Name = "Stats[0]", TypeName = "IntProperty", IsFixedElement = true, FixedArrayCut = ("Stats", 1, 99) };
        var row = Array("Stats", "IntProperty", 0x20, 4, 99, first);
        var own = LiveWalkerViewModel.BuildContainerLimitWarning(new[] { row, first }, 64);
        Assert.Equal("⚠ Container element limit (64): Stats (Fixed array: 99 total, 1 loaded)", own);   // once, the array open or not
        var below = LiveWalkerViewModel.BuildContainerLimitWarning(System.Array.Empty<LiveFieldValue>(), 64, nested: new[] { first });
        Assert.Contains("Stats (Fixed array: 99 total, 1 loaded", below);
        Assert.Null(LiveWalkerViewModel.BuildContainerLimitWarning(Walk().Fields, 64));

        // A value that is itself a cut container: once, its array open or not, and by itself where it alone was chosen.
        var bags = Walk().Fields.Single(f => f.Name == "Bags");
        const string both = "⚠ Container element limit (1): Bags[0] (Array: 2 total, 2 loaded), Bags[1] (Array: 2 total, 2 loaded)";
        Assert.Equal(both, LiveWalkerViewModel.BuildContainerLimitWarning(new[] { bags }, 1));
        Assert.Equal(both, LiveWalkerViewModel.BuildContainerLimitWarning(new[] { bags }.Concat(bags.FixedElements!), 1));
        Assert.Contains("Bags[1]", LiveWalkerViewModel.BuildContainerLimitWarning(new[] { bags.FixedElements![1] }, 1));
    }

    [Fact]
    public async Task AStructArrayCutInsideAStruct_IsSaidOnOneRowBelowIt()
    {
        LiveFieldValue Pair(int i, (string, int, int)? cut = null) => new()
        {
            Name = $"Pairs[{i}]", TypeName = "StructProperty", Offset = 0x10 + 8 * i, Size = 8, StructDataAddr = $"0x{0x70010 + 8 * i:X}",
            StructClassAddr = "0x903", StructTypeName = "Pair", IsFixedElement = true, FixedArrayCut = cut,
        };
        _dump.RegisterStruct("0x70000", new InstanceWalkResult
        {
            Address = "0x70000", Name = "Set", ClassName = "Set",
            Fields = new() { Array("Pairs", "StructProperty", 0x10, 8, 9, Pair(0, ("Pairs", 2, 9)), Pair(1)) },
        });
        for (int i = 0; i < 2; i++)
            _dump.RegisterStruct($"0x{0x70010 + 8 * i:X}", new InstanceWalkResult
            {
                Address = $"0x{0x70010 + 8 * i:X}", Name = "Pair", ClassName = "Pair", Fields = new() { Int("A", 0, "1"), Int("B", 4, "2") },
            });
        var set = new LiveFieldValue
        {
            Name = "Set", TypeName = "StructProperty", Offset = 0x80, Size = 72, StructDataAddr = "0x70000", StructClassAddr = "0x902", StructTypeName = "Set",
        };
        var resolved = await CeXmlExportService.ResolveStructFieldsAsync(_dump, new[] { set });
        var rows = Assert.Single(resolved).Value;
        Assert.Equal(new[] { "Pairs[0].A", "Pairs[0].B", "Pairs[1].A", "Pairs[1].B" }, rows.Select(r => r.Name));
        Assert.Equal("Pairs[0].A", Assert.Single(rows, r => r.FixedArrayCut != null).Name);
    }

    [Fact]
    public void AHeaderFromARow_HasTheTypeOfTheValues()
    {
        var kit = new LiveFieldValue { Name = "Kits[0]", TypeName = "StructProperty", Offset = 0x30, Size = 8, StructTypeName = "Kit", IsFixedElement = true };
        Assert.Contains("struct Kit", SdkExportService.MapCppDecl(Array("Kits", "StructProperty", 0x30, 8, 2, kit)).ToString());
        Assert.Contains("int32_t", SdkExportService.MapCppDecl(Walk().Fields.Single(f => f.Name == "Bags")).ToString());
    }

    // ---- snapshots ----

    [Theory]
    [InlineData("Stats[0]", "Stats", "Stats", false)]
    [InlineData("Stats[10]", "Stats[10]", "Stats", true)]
    [InlineData("Kits[0].Mods[2]", "Kits.Mods[2]", "Kits.Mods", true)]
    [InlineData("Health", "Health", "Health", false)]
    [InlineData("Save[0].Tunes", "Save.Tunes", "Save.Tunes", false)]
    [InlineData("Banks[0][0].Tunes", "Banks.Tunes", "Banks.Tunes", false)]
    [InlineData("Banks[0][1].Tunes", "Banks[1].Tunes", "Banks.Tunes", true)]
    [InlineData("Banks[1][0].Tunes", "Banks[1][00].Tunes", "Banks.Tunes", true)]
    [InlineData("Banks[10][0].Tunes", "Banks[10][00].Tunes", "Banks.Tunes", true)]
    public void AValuesName(string name, string join, string property, bool past)
    {
        Assert.Equal(join, FixedArrays.JoinName(name));
        Assert.Equal(property, FixedArrays.PropertyName(name));
        Assert.Equal(past, FixedArrays.IsPastFirst(name));
    }

    private async Task<long> Capture(SnapshotStore store, string label, params (string Name, int Offset, int Value, string? Array)[] fields)
    {
        var ct = TestContext.Current.CancellationToken;
        var o = new SnapshotCapturedObject { Index = 1, Addr = Pawn, Name = "Pawn_0", ClassName = "Pawn_C", OuterClassName = "World", Path = "/Game/M.M:L.Pawn_0" };
        foreach (var (name, offset, value, array) in fields)
        {
            var field = new SnapshotCapturedField { Name = array == null ? name : "", Type = "IntProperty", Hex = Convert.ToHexString(BitConverter.GetBytes(value)), Offset = offset };
            if (array == null) { o.Fields.Add(field); continue; }
            var arr = new SnapshotCapturedArray { Field = array };
            arr.Elements.Add(new SnapshotCapturedArrayElement { Index = 0, Fields = { field } });
            o.Arrays.Add(arr);
        }
        long id = await store.CreateSnapshotAsync(new SnapshotMeta { Label = label, PeHash = "PE", GameSessionId = "S" }, ct);
        await store.WriteChunkAsync(id, new[] { o }, ct);
        await store.FinalizeSnapshotAsync(id, 1, fields.Length, ct);
        return id;
    }

    [Fact]
    public async Task ASnapshotOfAnOlderDll_IsComparedByTheFirstValue()
    {
        var ct = TestContext.Current.CancellationToken;
        var store = new SnapshotStore(new MockPlatformService(_dir));
        long a = await Capture(store, "old", ("Stats", 0x20, 10, null), ("Kits.Count", 0x30, 1, null), ("", 0, 5, "Bags"));
        long b = await Capture(store, "new", ("Stats[0]", 0x20, 20, null), ("Stats[1]", 0x24, 3, null), ("Kits[0].Count", 0x30, 2, null),
                               ("", 0, 6, "Bags[0]"), ("", 0, 7, "Bags[1]"));
        var want = new[] { "Bags[0][0]", "Kits[0].Count", "Stats[0]" };

        var diff = await store.DiffSnapshotsAsync(a, b, new SnapshotDiffFilter(), ct);
        Assert.Equal(want, diff.Changed.Select(r => r.PropName).Order(StringComparer.Ordinal));

        foreach (var mode in new[] { SpcJoinMode.Strict, SpcJoinMode.InSession, SpcJoinMode.Loose })
        {
            var spc = await store.SpcQueryAsync(new SpcQuery
            {
                JoinMode = mode, SnapshotIds = { a, b }, Predicates = { SpcPredicateKind.Any, SpcPredicateKind.Increased },
            }, ct);
            Assert.Equal(want, spc.Rows.Select(r => r.PropName).Order(StringComparer.Ordinal));
            var found = await store.DiscoverChangesAsync(new DiscoveryQuery { JoinMode = mode, SnapshotIds = { a, b } }, ct);
            Assert.Equal(want, found.Rows.Select(r => r.PropName).Order(StringComparer.Ordinal));
        }
    }

    // Two banks of slots, each slot with its tunes: element 1 of the first bank and element 0 of the second are not one.
    [Fact]
    public async Task TwoBanksSlots_AreNotTakenForEachOther()
    {
        var ct = TestContext.Current.CancellationToken;
        var store = new SnapshotStore(new MockPlatformService(_dir));
        long a = await Capture(store, "a", ("", 0, 1, "Banks[0][0].Tunes"), ("", 0, 5, "Banks[0][1].Tunes"), ("", 0, 9, "Banks[1][0].Tunes"));
        long b = await Capture(store, "b", ("", 0, 1, "Banks[0][0].Tunes"), ("", 0, 5, "Banks[0][1].Tunes"), ("", 0, 10, "Banks[1][0].Tunes"));
        var only = new[] { "Banks[1][0].Tunes[0]" };
        var diff = await store.DiffSnapshotsAsync(a, b, new SnapshotDiffFilter(), ct);
        Assert.Equal(only, diff.Changed.Select(r => r.PropName));
        Assert.Equal((0, 0), (diff.AddedCount, diff.RemovedCount));
        var spc = await store.SpcQueryAsync(new SpcQuery
        {
            JoinMode = SpcJoinMode.Strict, SnapshotIds = { a, b }, Predicates = { SpcPredicateKind.Any, SpcPredicateKind.Changed },
        }, ct);
        Assert.Equal(only, spc.Rows.Select(r => r.PropName));
        foreach (var mode in new[] { SpcJoinMode.Strict, SpcJoinMode.Loose })
            Assert.Equal(only, (await store.DiscoverChangesAsync(new DiscoveryQuery { JoinMode = mode, SnapshotIds = { a, b } }, ct)).Rows.Select(r => r.PropName));

        // An older DLL captured the first bank alone, under the property's name.
        long old = await Capture(store, "old", ("", 0, 2, "Banks[0].Tunes"), ("", 0, 6, "Banks[1].Tunes"));
        var both = await store.DiffSnapshotsAsync(old, b, new SnapshotDiffFilter(), ct);
        Assert.Equal(new[] { "Banks[0][0].Tunes[0] 2 1", "Banks[0][1].Tunes[0] 6 5" },
                     both.Changed.Select(r => $"{r.PropName} {r.OldValue} {r.NewValue}").Order(StringComparer.Ordinal));
    }

    [Theory]
    [InlineData("Stats[0]", new[] { "Stats[0]" })]
    [InlineData("stats", new[] { "Stats[0]" })]
    [InlineData("Stats[1]", new string[0])]
    [InlineData("Kits[0].Co", new[] { "Kits[0].Count" })]
    public async Task AFilter_IsOfTheNameShown(string filter, string[] want)
    {
        var store = new SnapshotStore(new MockPlatformService(_dir));
        long a = await Capture(store, "old", ("Stats", 0x20, 10, null), ("Kits.Count", 0x30, 1, null));
        long b = await Capture(store, "new", ("Stats[0]", 0x20, 20, null), ("Stats[1]", 0x24, 3, null), ("Kits[0].Count", 0x30, 2, null));
        var spc = await store.SpcQueryAsync(new SpcQuery
        {
            JoinMode = SpcJoinMode.Strict, SnapshotIds = { a, b }, Predicates = { SpcPredicateKind.Any, SpcPredicateKind.Any }, PropContains = filter,
        }, TestContext.Current.CancellationToken);
        Assert.Equal(want, spc.Rows.Select(r => r.PropName));
    }

    [Fact]
    public void AGroup_KeepsTheManyOfALongArrayAfterTheOtherFields()
    {
        static GroupMatch.Leaf Leaf(int offset, bool past = false) =>
            new() { Offset = offset, DeclaredType = "IntProperty", Hex = new[] { "05000000" }, Num = new double?[] { 5 }, PastFirst = past };
        var slot = new GroupMatch.Slot { Target = 5 };
        Assert.True(GroupMatch.Run(new[] { Leaf(0), Leaf(4, true), Leaf(8, true), Leaf(12) }, new[] { slot, slot }, out var kept, out bool cut, perSlotCap: 3));
        Assert.True(cut);
        Assert.Equal(new[] { 0, 3, 1 }, kept[0]);
    }

    [Theory]
    [InlineData("Stats", 0x20, "Stats[0]")]
    [InlineData("Stats", -1, "Stats[0]")]
    [InlineData("Stats[1]", 0x24, "Stats[1]")]
    public async Task APivotHandedAProperty_TicksItsFirstValue(string prop, int offset, string want)
    {
        var store = new SnapshotStore(new MockPlatformService(_dir));
        await Capture(store, "s", ("Stats[0]", 0x20, 20, null), ("Stats[1]", 0x24, 3, null));
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.PivotForAsync("Pawn_C", prop, offset);
        Assert.Equal(want, Assert.Single(vm.Fields, f => f.IsValue).Name);
        Assert.Contains("Ready", vm.StatusText);
    }

    [Theory]
    [InlineData("Stats", 0x40, "Stats[0]", 0x40)]    // a parent's array and a child's own number of the same name
    [InlineData("Stats", 0x100, "Stats", 0x100)]
    [InlineData("Old[0]", 0x20, "Old", 0x20)]        // captured by an older DLL
    [InlineData("Kits[0].Count", -1, "Kits.Count", 0x30)]
    public async Task APivotHandedAName_TicksTheOneAtItsOffset(string prop, int offset, string want, int at)
    {
        var store = new SnapshotStore(new MockPlatformService(_dir));
        await Capture(store, "s", ("Old", 0x20, 1, null), ("Kits.Count", 0x30, 2, null), ("Stats[0]", 0x40, 20, null), ("Stats", 0x100, 3, null));
        var vm = new ClassPivotViewModel(store, new MockLoggingService());
        await vm.PivotForAsync("Pawn_C", prop, offset);
        var ticked = Assert.Single(vm.Fields, f => f.IsValue);
        Assert.Equal((want, at), (ticked.Name, ticked.Info.Offset));
    }

    [Theory]
    [InlineData("Bags", "'Bags' is captured as the struct array Bags[0] of")]
    [InlineData("Bags[1]", "'Bags[1]' is a struct array of")]
    [InlineData("Bags[1][3].Quantity", "'Bags[1][3].Quantity' is an element of the struct array Bags[1] of")]
    public void APivotHandedAnArray_SaysWhatItIs(string prop, string want)
        => Assert.StartsWith(want, ClassPivotViewModel.ArraysOnlyStatus("Pawn_C", prop, new[] { "Bags[0]", "Bags[1]" }));

    [Theory]
    [InlineData("Bags[1][3].Quantity", "Bags[1]")]
    [InlineData("Bags[1]", "Bags[1]")]
    [InlineData("Bags", "Bags[0]")]
    [InlineData("Bags[10][3].Quantity", "Bags[10]")]
    [InlineData("Cargo[3].Quantity", "Cargo")]
    [InlineData("Other[3].Quantity", "Other")]
    [InlineData("Gold", "Gold")]
    public void APivotHandedAnElement_NamesTheArrayThatWasCaptured(string prop, string want)
        => Assert.Equal(want, ClassPivotViewModel.ArrayFieldOf(prop, new[] { "Bags[0]", "Bags[1]", "Bags[10]", "Cargo" }));

    [Fact]
    public async Task ASnapshotRowOfAValue_HasItsAddress_AndAnArrayElementsRowDoesNot()
    {
        var ct = TestContext.Current.CancellationToken;
        var store = new SnapshotStore(new MockPlatformService(_dir));
        async Task<long> Seed(string label, string hex)
        {
            var o = new SnapshotCapturedObject
            {
                Index = 1, Addr = Pawn, Name = "Pawn_0", ClassName = "Pawn_C", OuterClassName = "World", Path = "/Game/M.M:L.Pawn_0",
            };
            o.Fields.Add(new SnapshotCapturedField { Name = "Stats[1]", Type = "IntProperty", Hex = hex, Offset = 0x24 });
            var arr = new SnapshotCapturedArray { Field = "Bag" };
            arr.Elements.Add(new SnapshotCapturedArrayElement
            {
                Index = 0, Fields = { new SnapshotCapturedField { Name = "V", Type = "IntProperty", Hex = hex } },
            });
            o.Arrays.Add(arr);
            long id = await store.CreateSnapshotAsync(new SnapshotMeta { Label = label, PeHash = "PE", GameSessionId = "S" }, ct);
            await store.WriteChunkAsync(id, new[] { o }, ct);
            await store.FinalizeSnapshotAsync(id, 1, 1, ct);
            return id;
        }
        long a = await Seed("a", "0A000000"), b = await Seed("b", "14000000");

        var diff = await store.DiffSnapshotsAsync(a, b, new SnapshotDiffFilter(), ct);
        var value = Assert.Single(diff.Changed, r => r.PropName == "Stats[1]");
        Assert.False(value.IsArrayElement);
        Assert.Equal(0x24, value.PropOffset);
        Assert.Contains(diff.Changed, r => r.IsArrayElement);

        var spc = await store.SpcQueryAsync(new SpcQuery
        {
            JoinMode = SpcJoinMode.Strict, SnapshotIds = { a, b }, Predicates = { SpcPredicateKind.Any, SpcPredicateKind.Increased },
        }, ct);
        Assert.False(Assert.Single(spc.Rows, r => r.PropName == "Stats[1]").IsArrayElement);
        Assert.Contains(spc.Rows, r => r.IsArrayElement);

        foreach (var ids in new List<long>[] { new() { b }, new() { a, b } })   // one snapshot, and a pair
        {
            var group = await store.GroupMatchAsync(new SnapshotGroupQuery
            {
                Deep = true, SnapshotIds = ids,
                Slots =
                {
                    new() { ScanType = ValueScanType.Exact, Value = "20", DataType = ValueScanDataType.NumericNoByte },
                    new() { ScanType = ValueScanType.Exact, Value = "20", DataType = ValueScanDataType.NumericNoByte },
                },
            }, ct);
            var slots = Assert.Single(group.Candidates).Slots;
            Assert.Contains(slots, s => s.FieldName == "Stats[1]" && !s.IsArrayElement);
            Assert.Contains(slots, s => s.FieldName != "Stats[1]" && s.IsArrayElement);
        }
    }
}
