using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// What a same-object, same-layout refresh must still carry across. [W1-CONTAINER-STALE]
/// [P4-CONTAINER-BASE] [P4-PTRCLASS]
///
/// Since [LWREFRESH-2026-08-21] a refresh copies values ONTO the surviving row
/// (<see cref="LiveFieldValue.CopyLiveValuesFrom"/>), and since [P4-OTHER-INSTANCE] only for the
/// same object with the same row layout. Some members can still change between two walks of that
/// same object, and the copy must take them too:
/// <list type="bullet">
/// <item>the map/set element lists, and the stride / value offset that describe them;</item>
/// <item>the container DATA addresses, which move when the container reallocates;</item>
/// <item>a retargeted pointer's class address, which the exporters use as a walk override;</item>
/// <item>and <c>ArrayElements</c>, which is not observable: assigned after <c>ArrayCount</c>, the
/// repaint either does not fire or fires over the old list.</item>
/// </list>
/// The container DRILL has the same staleness hazard without any refresh: element addresses built from
/// whatever the row held when the grid was last walked.
/// Pure VM state — the stub dump service answers every walk, no running game needed.
/// </summary>
public class LiveWalkerRefreshStalenessTests
{
    private const string AddrA = "0x100000";

    private static LiveWalkerViewModel MakeVm(StubDumpService dump)
        => new(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));

    private static InstanceWalkResult Walk(LiveFieldValue container) => new()
    {
        Address = AddrA, Name = "Chest", ClassName = "BP_Chest_C", ClassAddr = "0x900000",
        Fields = new List<LiveFieldValue>
        {
            new() { Name = "Health", TypeName = "FloatProperty", Offset = 0x10, Size = 4, TypedValue = "100" },
            container,
        },
    };

    private static LiveFieldValue ArrayRow(string dataAddr, params string[] values) => new()
    {
        Name = "Slots", TypeName = "ArrayProperty", Offset = 0x40, Size = 16,
        ArrayCount = values.Length, ArrayInnerType = "IntProperty", ArrayElemSize = 4,
        ArrayDataAddr = dataAddr,
        ArrayElements = values.Select((v, i) => new ArrayElementValue { Index = i, Value = v }).ToList(),
    };

    private static LiveFieldValue MapRow(int count, string v0, string dataAddr = "0x700000",
                                         int stride = 24, int valueOffset = 8) => new()
    {
        Name = "Loot", TypeName = "MapProperty", Offset = 0x50, Size = 80,
        MapCount = count, MapKeyType = "IntProperty", MapValueType = "IntProperty",
        MapKeySize = 4, MapValueSize = 4,
        // The DLL publishes the stride and value offset only when the map has elements, and the
        // data address only when its TSparseArray is allocated (Data != 0). This fixture's empty map
        // is a never-allocated one, which publishes neither.
        MapDataAddr = count > 0 ? dataAddr : "",
        MapStride = count > 0 ? stride : 0,
        MapValueOffset = count > 0 ? valueOffset : 0,
        MapElements = count > 0
            ? new List<ContainerElementValue>
              {
                  new() { Index = 0, Key = "1", Value = v0 },
                  new() { Index = 1, Key = "2", Value = "20" },
              }
            : null,
    };

    private static LiveFieldValue SetRow(string e0, int count = 2) => new()
    {
        Name = "Tags", TypeName = "SetProperty", Offset = 0x60, Size = 80,
        SetCount = count, SetElemType = "IntProperty", SetElemSize = 4,
        SetStride = count > 0 ? 12 : 0,
        SetDataAddr = count > 0 ? "0x780000" : "",
        SetElements = count > 0
            ? new List<ContainerElementValue>
              {
                  new() { Index = 0, Key = e0 },
                  new() { Index = 1, Key = "5" },
              }
            : null,
    };

    /// <summary>Counts walks per address, and can GATE the walks of <see cref="AddrA"/> so a test can
    /// move the user while a re-read is in flight (the LiveWalkerNavRaceTests pattern).</summary>
    private sealed class GatedStub : StubDumpService
    {
        public readonly Dictionary<string, int> Walks = new();
        public TaskCompletionSource<InstanceWalkResult>? Gate;

        public TaskCompletionSource<InstanceWalkResult> ArmGate()
            // RunContinuationsAsynchronously: otherwise SetResult resumes the drill INLINE and the
            // interleaving this exists to produce never happens.
            => Gate = new TaskCompletionSource<InstanceWalkResult>(TaskCreationOptions.RunContinuationsAsynchronously);

        public override Task<InstanceWalkResult> WalkInstanceAsync(string addr, string? classAddr = null,
            int arrayLimit = 64, int previewLimit = 2, bool fillGaps = false, bool lean = false,
            CancellationToken ct = default)
        {
            Walks[addr] = Walks.GetValueOrDefault(addr) + 1;
            return Gate != null && addr == AddrA
                ? Gate.Task
                : base.WalkInstanceAsync(addr, classAddr, arrayLimit, previewLimit, fillGaps, lean, ct);
        }
    }

    private static async Task<LiveWalkerViewModel> OnA(StubDumpService dump, InstanceWalkResult first)
    {
        dump.RegisterStruct(AddrA, first);
        var vm = MakeVm(dump);
        await vm.NavigateToAddressCommand.ExecuteAsync(AddrA);
        return vm;
    }

    /// <summary>Every PropertyChanged the row raises, with DisplayValue as it read AT THAT MOMENT —
    /// a repaint that fires before the new data is in place repaints the old text.</summary>
    private static List<(string Prop, string Display)> Track(LiveFieldValue row)
    {
        var seen = new List<(string, string)>();
        row.PropertyChanged += (_, e) => seen.Add((e.PropertyName ?? "", row.DisplayValue));
        return seen;
    }

    private static void AssertRepaintedWithTheNewText(LiveFieldValue row, List<(string Prop, string Display)> seen)
    {
        var display = seen.Where(s => s.Prop == nameof(LiveFieldValue.DisplayValue)).ToList();
        Assert.True(display.Count > 0, "DisplayValue was never raised, so the cell never repainted");
        Assert.Equal(row.DisplayValue, display[^1].Display);
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.ValueTooltip));
    }

    // ── [W1-CONTAINER-STALE] the element lists ─────────────────────────────────

    [Fact]
    public async Task Refresh_MapEntriesChange_TheKeptRowShowsTheNewEntries()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(MapRow(2, "10")));
        var row = vm.Fields[1];
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(MapRow(2, "99")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[1]);   // same object, same layout: the row survives
        // Exporters read this list straight off the row, so this is export data, not just a cell.
        Assert.Equal("99", row.MapElements![0].Value);
        Assert.Contains("1: 99", row.DisplayValue);
        AssertRepaintedWithTheNewText(row, seen);
    }

    [Fact]
    public async Task Refresh_SetElementsChange_TheKeptRowShowsTheNewElements()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(SetRow("3")));
        var row = vm.Fields[1];
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(SetRow("8")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[1]);
        Assert.Equal("8", row.SetElements![0].Key);
        AssertRepaintedWithTheNewText(row, seen);
    }

    [Fact]
    public async Task Refresh_ArrayValuesChange_AtTheSameCount_Repaints()
    {
        // Copying ArrayElements is not enough: an unchanged count raises no notification.
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));
        var row = vm.Fields[1];
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x500000", "1", "2", "7")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Contains("7", row.DisplayValue);
        AssertRepaintedWithTheNewText(row, seen);
    }

    [Fact]
    public async Task Refresh_ArrayGrows_TheRepaintSeesTheNewList_NotTheOldOne()
    {
        // ArrayCount assigned first would fire its notification while the OLD list is still in
        // place, and the later list assignment would raise nothing.
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));
        var row = vm.Fields[1];
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x500000", "1", "2", "3", "4")));
        await vm.RefreshCommand.ExecuteAsync(null);

        AssertRepaintedWithTheNewText(row, seen);
    }

    // ── [P4-CONTAINER-BASE] the data addresses, and the geometry that travels with them ─────

    [Fact]
    public async Task Refresh_ArrayReallocated_TheRowTakesTheNewDataAddress_AndTheDrillUsesIt()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));

        // Grew past Max: reallocated to a new buffer.
        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x600000", "1", "2", "3", "4")));
        await vm.RefreshCommand.ExecuteAsync(null);
        Assert.Equal("0x600000", vm.Fields[1].ArrayDataAddr);

        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);

        // Element [2] at the LIVE buffer. A stale address would put current values next to
        // addresses in the freed allocation, and an inline edit would write into freed heap.
        var e2 = Assert.Single(vm.Fields, f => f.Name == "[2]");
        Assert.Equal("0x600008", e2.FieldAddress);
    }

    [Fact]
    public async Task Refresh_MapGainsItsFirstEntries_TheGeometryAndBaseArriveWithThem()
    {
        // The trap recorded under [W1-CONTAINER-STALE]: stride and value offset are published only
        // when the map HAS elements (and this never-allocated empty map has no data address either).
        // Fresh elements paired with the first walk's zero stride would have no real geometry to be
        // addressed by.
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(MapRow(0, "")));
        var row = vm.Fields[1];
        Assert.False(row.IsContainerNavigable);
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(MapRow(2, "10")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[1]);
        Assert.Equal(24, row.MapStride);
        Assert.Equal(8, row.MapValueOffset);
        Assert.Equal("0x700000", row.MapDataAddr);
        Assert.Equal(2, row.MapElements!.Count);
        // The [] drill button binds to this; without a notification a realized row never shows it.
        Assert.True(row.IsContainerNavigable);
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.IsContainerNavigable));
    }

    // ── [P4-PTRCLASS] ──────────────────────────────────────────────────────────

    [Fact]
    public async Task Refresh_PointerRetargetsToAnotherClass_TheRowTakesTheNewClassAddress()
    {
        static InstanceWalkResult PawnWalk(string ptr, string name, string cls, string clsAddr) => new()
        {
            Address = AddrA, Name = "PC", ClassName = "BP_PC_C", ClassAddr = "0x900000",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Pawn", TypeName = "ObjectProperty", Offset = 0x30, Size = 8,
                        PtrAddress = ptr, PtrName = name, PtrClassName = cls, PtrClassAddr = clsAddr },
            },
        };

        var dump = new StubDumpService();
        var vm = await OnA(dump, PawnWalk("0xAAA000", "Hero", "BP_Hero_C", "0x910000"));
        var row = vm.Fields[0];

        dump.RegisterStruct(AddrA, PawnWalk("0xBBB000", "Car", "BP_Car_C", "0x920000"));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[0]);
        Assert.Equal("0xBBB000", row.PtrAddress);
        // Both exporters pass this to walk_instance as the class override: a stale one would walk
        // the car with the hero's class.
        Assert.Equal("0x920000", row.PtrClassAddr);
    }

    /// <summary>[CEXML-HANDLE-HOP] A TOptional&lt;TWeakObjectPtr&gt; unset at the first walk and set by the next one:
    /// the row is reused, and its handle mark must arrive with the pointer, or a drill through it builds a CE chain
    /// that dereferences an object index.</summary>
    [Fact]
    public async Task Refresh_OptionalGainsAWeakTarget_TheRowTakesTheHandleMark()
    {
        static InstanceWalkResult OptWalk(string ptr, bool viaHandle) => new()
        {
            Address = AddrA, Name = "PC", ClassName = "BP_PC_C", ClassAddr = "0x900000",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "MaybeTarget", TypeName = "OptionalProperty", Offset = 0x30, Size = 12,
                        PtrAddress = ptr, PtrViaHandle = viaHandle },
            },
        };

        var dump = new StubDumpService();
        var vm = await OnA(dump, OptWalk("", false));
        var row = vm.Fields[0];

        dump.RegisterStruct(AddrA, OptWalk("0xBBB000", true));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[0]);
        Assert.Equal("0xBBB000", row.PtrAddress);
        Assert.True(row.PtrViaHandle);
    }

    // ── The drill, with no refresh at all ──────────────────────────────────────

    /// <summary>[A3-PTR-NAV-REPAINT] A pointer that was null at the first walk gains a target on a
    /// same-object refresh: its name repaints (PtrName is observable), but the → button and the Ptr
    /// copy column bind to IsPointerNavigation, which must be raised too, or the row cannot be
    /// drilled. The same rule as the IsContainerNavigable notifications.</summary>
    [Fact]
    public async Task Refresh_PointerGainsATarget_ShowsTheDrillButton()
    {
        static InstanceWalkResult PcWalk(string ptr, string name) => new()
        {
            Address = AddrA, Name = "PC", ClassName = "BP_PC_C", ClassAddr = "0x900000",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Pawn", TypeName = "ObjectProperty", Offset = 0x30, Size = 8,
                        PtrAddress = ptr, PtrName = name, PtrClassName = name.Length > 0 ? "BP_Hero_C" : "" },
            },
        };

        var dump = new StubDumpService();
        var vm = await OnA(dump, PcWalk("", ""));
        var row = vm.Fields[0];
        Assert.False(row.IsPointerNavigation);
        var seen = Track(row);

        dump.RegisterStruct(AddrA, PcWalk("0xAAA000", "Hero"));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[0]);
        Assert.True(row.IsPointerNavigation);
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.IsPointerNavigation));
        // IsStructNavigation is derived from IsPointerNavigation and bound to the {} button.
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.IsStructNavigation));
    }

    [Fact]
    public async Task Drill_AfterTheArrayReallocatedSinceTheWalk_UsesTheLiveBuffer()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));

        // The game reallocated the array after the grid was walked. No refresh.
        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x600000", "1", "2", "9")));

        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);

        var e2 = Assert.Single(vm.Fields, f => f.Name == "[2]");
        Assert.Equal("0x600008", e2.FieldAddress);
        Assert.Equal("9", e2.TypedValue);
    }

    [Fact]
    public async Task Drill_WhenTheReReadFindsNoSuchRow_OpensTheRowAsItWas_AndSaysSo()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));

        // The object no longer answers with that row at all.
        dump.RegisterStruct(AddrA, new InstanceWalkResult
        {
            Address = AddrA, ClassName = "BP_Other_C", Fields = new List<LiveFieldValue>(),
        });

        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);

        var e2 = Assert.Single(vm.Fields, f => f.Name == "[2]");
        Assert.Equal("0x500008", e2.FieldAddress);   // what the row held: nothing fresher was copied
        Assert.Contains("Could not re-read 'Slots'", vm.StatusText);
    }

    /// <summary>The re-read's own gates, one fact per case: each answer matches the row in every
    /// way but one, so only that one check can reject it. Rejected -> open what the row held, and
    /// say so. A weakened gate would copy another object's container onto this row, silently.</summary>
    [Theory]
    [InlineData("class")]     // the slot reused by a sibling class that inherits the same container
    [InlineData("address")]   // the walk answered for another address
    [InlineData("offset")]    // a row of that name, but at another offset
    public async Task Drill_WhenTheReReadAnswersForSomethingElse_OpensTheRowAsItWas(string differs)
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));

        var row = ArrayRow("0x600000", "1", "2", "9");
        if (differs == "offset")
            row = new LiveFieldValue
            {
                Name = "Slots", TypeName = "ArrayProperty", Offset = 0x48, Size = 16,
                ArrayCount = 3, ArrayInnerType = "IntProperty", ArrayElemSize = 4, ArrayDataAddr = "0x600000",
                ArrayElements = new() { new() { Index = 0, Value = "1" }, new() { Index = 1, Value = "2" },
                                        new() { Index = 2, Value = "9" } },
            };
        dump.RegisterStruct(AddrA, new InstanceWalkResult
        {
            Address   = differs == "address" ? "0x200000" : AddrA,
            ClassName = differs == "class" ? "BP_Barrel_C" : "BP_Chest_C",
            ClassAddr = differs == "class" ? "0x950000" : "0x900000",
            Fields = new List<LiveFieldValue> { row },
        });

        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);

        var e2 = Assert.Single(vm.Fields, f => f.Name == "[2]");
        Assert.Equal("0x500008", e2.FieldAddress);
        Assert.NotEqual("9", e2.TypedValue);
        Assert.Contains("Could not re-read 'Slots'", vm.StatusText);
    }

    [Fact]
    public async Task Drill_ContainerEmptiedSinceTheWalk_SaysSo_AndTheRowKeepsItsAddress()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000", "1", "2", "3")));
        var row = vm.Fields[1];
        Assert.Equal("0x100040", row.FieldAddress);
        int crumbs = vm.Breadcrumbs.Count;

        // Emptied in the game; a freshly parsed walk row carries NO FieldAddress (UpdateDisplay
        // stamps it, the parser never does).
        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x600000")));

        await vm.NavigateToContainerCommand.ExecuteAsync(row);

        Assert.Contains("is empty now", vm.StatusText);
        Assert.Equal(crumbs, vm.Breadcrumbs.Count);
        Assert.Same(row, vm.Fields[1]);   // still on the parent grid
        // The re-read must not blank this, and with it the row's Hex and +CE buttons.
        Assert.Equal("0x100040", row.FieldAddress);
    }

    [Fact]
    public async Task Drill_UserMovesDuringTheReRead_IsSuperseded_NotGrafted()
    {
        var dump = new GatedStub();
        var vm = await OnA(dump, Walk(MapRow(2, "10")));
        var gate = dump.ArmGate();

        var drill = vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);
        // The user goes elsewhere while the re-read's round trip is in flight.
        vm.Breadcrumbs.Add(new BreadcrumbItem { Address = "0x200000", Label = "Other", FieldName = "Other" });
        gate.SetResult(Walk(MapRow(2, "10")));
        await drill;

        // Without the post-re-read parent check, the map crumb would be grafted onto "Other" with
        // the old object's offset, and ship into CE XML, CSX and bookmarks.
        Assert.DoesNotContain(vm.Breadcrumbs, b => b.IsContainerView && b.FieldName == "Loot");
        Assert.Equal("Other", vm.Breadcrumbs[^1].Label);
        Assert.Contains("superseded", vm.StatusText);
    }

    [Fact]
    public async Task Refresh_ArrayGainsItsFirstElements_ShowsTheDrillButton()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(ArrayRow("0x500000")));
        var row = vm.Fields[1];
        Assert.False(row.IsContainerNavigable);
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(ArrayRow("0x600000", "1", "2")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[1]);
        Assert.True(row.IsContainerNavigable);
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.IsContainerNavigable));
    }

    [Fact]
    public async Task Refresh_SetGainsItsFirstElements_ShowsTheDrillButton()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(SetRow("", count: 0)));
        var row = vm.Fields[1];
        Assert.False(row.IsContainerNavigable);
        var seen = Track(row);

        dump.RegisterStruct(AddrA, Walk(SetRow("3")));
        await vm.RefreshCommand.ExecuteAsync(null);

        Assert.Same(row, vm.Fields[1]);
        Assert.True(row.IsContainerNavigable);
        Assert.Contains(seen, s => s.Prop == nameof(LiveFieldValue.IsContainerNavigable));
    }

    /// <summary>The Find Refs owner drill: its container row comes from the walk UpdateDisplay is
    /// applying, and the drill is fire-and-forget. A re-read there repeats that walk AND, in a real
    /// pipe, lets the caller's "← Back returns to" hint land first and the drill's truncation notice
    /// overwrite it. The stub answers synchronously, so the ordering itself cannot be observed
    /// here; the walk count can.</summary>
    [Fact]
    public async Task OpenReferenceOwner_AutoDrill_DoesNotReReadTheRowItJustWalked()
    {
        var dump = new GatedStub();
        dump.RegisterStruct("0x1000", new InstanceWalkResult
        {
            Address = "0x1000", Name = "Start", ClassName = "BP_Start_C",
            Fields = new List<LiveFieldValue> { new() { Name = "X", TypeName = "IntProperty", Offset = 8, Size = 4 } },
        });
        dump.RegisterStruct(AddrA, new InstanceWalkResult
        {
            Address = AddrA, Name = "PlayerInventory", ClassName = "BP_Inv_C", ClassAddr = "0x900000",
            Fields = new List<LiveFieldValue>
            {
                new()
                {
                    Name = "Items", TypeName = "ArrayProperty", Offset = 0x40, Size = 16,
                    ArrayCount = 300, ArrayInnerType = "ObjectProperty", ArrayElemSize = 8,
                    ArrayDataAddr = "0x500000",
                    ArrayElements = Enumerable.Range(0, 64)
                        .Select(i => new ArrayElementValue { Index = i, PtrAddress = $"0x{0xA000 + i:X}", PtrName = $"Item{i}" })
                        .ToList(),
                },
            },
        });
        var vm = MakeVm(dump);
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");   // a spine to come back to

        await vm.OpenReferenceOwnerCommand.ExecuteAsync(new ReferenceMatch
        {
            OwnerAddress = AddrA, OwnerName = "PlayerInventory", FieldName = "Items", ElementIndex = 3,
        });

        Assert.Contains(vm.Breadcrumbs, b => b.IsContainerView && b.FieldName == "Items");   // it drilled
        Assert.Equal(1, dump.Walks[AddrA]);                                                  // once, not twice
        Assert.Contains("Back returns to", vm.StatusText);
    }

    [Fact]
    public async Task Drill_AfterTheMapReallocatedSinceTheWalk_UsesTheLiveBuffer()
    {
        var dump = new StubDumpService();
        var vm = await OnA(dump, Walk(MapRow(2, "10", dataAddr: "0x700000")));

        dump.RegisterStruct(AddrA, Walk(MapRow(2, "44", dataAddr: "0x800000")));

        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields[1]);

        // Element [1]'s VALUE: base + 1 * stride(24) + valueOffset(8).
        var e1 = Assert.Single(vm.Fields, f => f.Name.StartsWith("[1]"));
        Assert.Equal("0x800020", e1.FieldAddress);
        var e0 = Assert.Single(vm.Fields, f => f.Name.StartsWith("[0]"));
        Assert.Contains("44", e0.TypedValue);
    }
}
